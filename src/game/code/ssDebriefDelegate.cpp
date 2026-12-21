#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "debriefDelegate.h"
#include "ssCampaignSquadState.h"
#include "ssMissionBriefState.h"
#include "ssMissionStatistics.h"
#include "ssMissionVolumes.h"
#include "ssVehicleClass.h"
#include "weaponArray.h"
#include "ssConnectRequest.h"
#include "guiTextWrap.h"
#include "ssShellControls.h"
#include "simGuiBulletSimpleText.h"
#include <grdFile.h>

extern void startShellMusic();
extern "C" VehicleDefinition *ssVehicleDefRecord( Int32 in_id );
namespace SimGui { extern void playPreDebriefCinematic( SimManager *manager, SimGui::Canvas *canvas ); }

#define DEBRIEF_SOUND_PRIORITY 1.0f
#define DEBRIEF_CAMPAIGN_ALL_COMPLETED "ALL_COMPLETED"
#define DEBRIEF_CHASSIS_COUNT 0x40
#define DEBRIEF_COMPONENT_COUNT 0x400
#define DEBRIEF_WEAPON_COUNT 0x100
#define DEBRIEF_FLAG_COUNT 0x20


// The layout of the report, in pixels.
#define DEBRIEF_STATUS_SAMPLE "COMPLETED"          // the widest status: its width is the width of the status column
#define DEBRIEF_STATUS_PAD 6                      // added to the sample's width and height for the status column
#define DEBRIEF_RULE_HEIGHT 2                     // the rule under a title
#define DEBRIEF_RULE_COLOR 0xf1                   // its palette colour
#define DEBRIEF_INDENT 0xf
#define DEBRIEF_SECTION_GAP 10
#define DEBRIEF_RIGHT_MARGIN 10                   // between a row's text and the list's right edge
#define DEBRIEF_ROW_PAD 5
#define DEBRIEF_ROW_OVERLAP 4
#define DEBRIEF_LINE_LENGTH 1024                 // the longest line of the report, without its terminator


namespace SimGui
{

//@WRITTEN 0x00544d20 SimGui::DebriefDelegate::DebriefDelegate
DebriefDelegate::DebriefDelegate()
{
   m_missionSucceeded = false;
   m_soundHandle = 0;
}

}


namespace SimGui
{

// The cursor is kept on; when the success sound has run out the shell music takes over.
//@WRITTEN 0x00544d90 SimGui::DebriefDelegate::preRender
void DebriefDelegate::preRender()
{
   if( !m_canvas->isCursorON() )
      Console->evaluate( "clientCursorOn();", true, 0, 0 );
   if( m_soundHandle )
   {
      Sfx::Manager *sfx = Sfx::Manager::find( manager );
      if( sfx )
      {
         sfx->selectHandle( m_soundHandle );
         if( sfx->isDone() )
         {
            m_soundHandle = 0;
            startShellMusic();
         }
      }
   }
}

// The success sound is stopped and the shell music returns.
//@WRITTEN 0x00544df4 SimGui::DebriefDelegate::onRemove
void DebriefDelegate::onRemove()
{
   if( m_soundHandle )
   {
      Sfx::Manager::Stop( manager, m_soundHandle );
      m_soundHandle = 0;
      startShellMusic();
   }
   Parent::onRemove();
}

// The screen's three buttons.  Leaving clears both campaign copies and goes to the main menu.  Accepting the result advances the
// campaign to the next mission the briefing named (its date, cinematic and scramble flag included) and plays the cinematic that
// precedes it.  Retrying restores the campaign from the copy made before the mission.
//@WRITTEN 0x00544e3c SimGui::DebriefDelegate::onMessage
DWORD DebriefDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case MsgToMainMenu:
         flushMissionBrief();
         resolveCurrentMissionPath( manager );
         gCampaignRoster.clear();
         gCampaignScreenRoster.clear();
         m_canvas->onMessage( this, IDGUI_MAIN_MENU );
         return 0;
      case MsgContinue:
         gCampaignRoster.dirty = 1;
         gCampaignRoster.campaign->unidentifiedTailWord = gCampaignRoster.campaign->curDate;
         gCampaignRoster.campaign->curDate = gSsCurrentMissionBrief->dateOnMissionEnd;
         gCampaignRoster.campaign->curMission = gSsCurrentMissionBrief->nextMission;
         gCampaignRoster.campaign->scrambleNextMission = gSsCurrentMissionBrief->scrambleNextMission;
         gCampaignRoster.campaign->cinematicRec = gSsCurrentMissionBrief->endCinematicRec;
         gCampaignRoster.campaign->cinematicSmk = gSsCurrentMissionBrief->endCinematicSmk;
         flushMissionBrief();
         resolveCurrentMissionPath( manager );
         gCampaignScreenRoster.clear();
         gCampaignRoster.exportMissionVariables();
         gCampaignRoster.compactSquadSlots();
         playPreDebriefCinematic( manager, m_canvas );
         return 0;
      case MsgRetry:
         flushMissionBrief();
         resolveCurrentMissionPath( manager );
         gCampaignRoster.clear();
         gCampaignRoster.copyFrom( &gCampaignScreenRoster );
         gCampaignRoster.installLoadedCampaign();
         gCampaignScreenRoster.clear();
         playPreDebriefCinematic( manager, m_canvas );
         return 0;
   }
   return Parent::onMessage( sender, msg );
}

// Works out what the debriefing's inventory columns hold.  A campaign that keeps a per-planet inventory has the five records cleared;
// the stock is the campaign's inventory plus its alternate one; for every component, weapon and chassis whose tech level the campaign
// has reached, what the planet gained during the mission is told apart by whether the squad already owned the kind.  Then the
// squad's new vehicles are loaded beside the old ones and every chassis, component and weapon that is new on them is taken out of
// the planet's (or else the stash's) count and added to the squad's taken record; a pilot who has joined is flagged.
//@WRITTEN 0x00544f74 SimGui::DebriefDelegate::resolveVehicleDefsForLoadout
void DebriefDelegate::resolveVehicleDefsForLoadout()
{
   if( !gCampaignRoster.campaign->usePlanetInv )
      return;

   m_recoveredPilots.clearQuotas();
   m_squadTaken.clearQuotas();
   m_gainedNewType.clearQuotas();
   m_gainedKnownType.clearQuotas();
   m_stockTotal.clearQuotas();

   SaveGame::Inventory *planet = gCampaignRoster.campaign->findPlanetByName( gSsCurrentMissionBrief->planet );
   SaveGame::Inventory *stash = &gCampaignRoster.stashVehicleQuota;
   SaveGame::Inventory *oldStash = &gCampaignScreenRoster.stashVehicleQuota;
   SaveGame::Inventory *oldPlanet = gCampaignScreenRoster.campaign->findPlanetByName( gSsCurrentMissionBrief->planet );
   SaveGame::Inventory *inventory = &gCampaignRoster.campaign->inventory;
   SaveGame::Inventory *alternate = &gCampaignRoster.campaign->alternateInventory;

   for( Int32 i = 0; i < DEBRIEF_COMPONENT_COUNT; i++ )
   {
      m_stockTotal.m_componentQuota[ i ] = inventory->m_componentQuota[ i ] + alternate->m_componentQuota[ i ];
      SSComponent *component = findRegistryEntryByKey( i );
      if( component && component->maxAgg <= gCampaignRoster.campaign->techLevel )
      {
         Int32 gain = planet->m_componentQuota[ i ] - inventory->m_componentQuota[ i ] - oldPlanet->m_componentQuota[ i ];
         if( gain > 0 )
         {
            if( oldPlanet->m_componentQuota[ i ] > 0 || oldStash->m_componentQuota[ i ] > 0 )
               m_gainedKnownType.m_componentQuota[ i ] = gain;
            else
               m_gainedNewType.m_componentQuota[ i ] = gain;
         }
         gain = stash->m_componentQuota[ i ] - alternate->m_componentQuota[ i ] - oldStash->m_componentQuota[ i ];
         if( gain > 0 )
         {
            if( oldPlanet->m_componentQuota[ i ] > 0 || oldStash->m_componentQuota[ i ] > 0 )
               m_gainedKnownType.m_componentQuota[ i ] += gain;
            else
               m_gainedNewType.m_componentQuota[ i ] += gain;
         }
      }
   }
   for( Int32 w = 0; w < DEBRIEF_WEAPON_COUNT; w++ )
   {
      m_stockTotal.m_weaponQuota[ w ] = inventory->m_weaponQuota[ w ] + alternate->m_weaponQuota[ w ];
      SSWeaponTypeDefinition *weapon = findGlobalTypeById( w );
      if( weapon && weapon->techLevel <= gCampaignRoster.campaign->techLevel )
      {
         Int32 gain = planet->m_weaponQuota[ w ] - inventory->m_weaponQuota[ w ] - oldPlanet->m_weaponQuota[ w ];
         if( gain > 0 )
         {
            if( oldPlanet->m_weaponQuota[ w ] > 0 || oldStash->m_weaponQuota[ w ] > 0 )
               m_gainedKnownType.m_weaponQuota[ w ] = gain;
            else
               m_gainedNewType.m_weaponQuota[ w ] = gain;
         }
         gain = stash->m_weaponQuota[ w ] - alternate->m_weaponQuota[ w ] - oldStash->m_weaponQuota[ w ];
         if( gain > 0 )
         {
            if( oldPlanet->m_weaponQuota[ w ] > 0 || oldStash->m_weaponQuota[ w ] > 0 )
               m_gainedKnownType.m_weaponQuota[ w ] += gain;
            else
               m_gainedNewType.m_weaponQuota[ w ] += gain;
         }
      }
   }

   alternate->clearQuotas();
   inventory->clearQuotas();

   Int32 slot;
   for( slot = 0; slot < DEBRIEF_CHASSIS_COUNT; slot++ )
   {
      if( stash->m_chassisQuota[ slot ] > oldStash->m_chassisQuota[ slot ] )
      {
         if( oldStash->m_chassisQuota[ slot ] > 0 || oldPlanet->m_chassisQuota[ slot ] > 0 )
            m_gainedKnownType.m_chassisQuota[ slot ] = stash->m_chassisQuota[ slot ] - oldStash->m_chassisQuota[ slot ];
         else
            m_gainedNewType.m_chassisQuota[ slot ] = stash->m_chassisQuota[ slot ] - oldStash->m_chassisQuota[ slot ];
      }
      VehicleDefinition *definition = ssVehicleDefRecord( slot );
      if( definition && definition->techLevel <= gCampaignRoster.campaign->techLevel && planet->m_chassisQuota[ slot ] > oldPlanet->m_chassisQuota[ slot ] )
      {
         if( oldStash->m_chassisQuota[ slot ] > 0 || oldPlanet->m_chassisQuota[ slot ] > 0 )
            m_gainedKnownType.m_chassisQuota[ slot ] += planet->m_chassisQuota[ slot ] - oldPlanet->m_chassisQuota[ slot ];
         else
            m_gainedNewType.m_chassisQuota[ slot ] += planet->m_chassisQuota[ slot ] - oldPlanet->m_chassisQuota[ slot ];
      }
   }

   for( slot = 0; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
   {
      SSCampaignVehicleSnapshot *snapshot = &gCampaignScreenRoster.vehicles[ slot ];
      if( snapshot->length > 0 && snapshot->data )
      {
         Vehicle *vehicle = static_cast<Vehicle *>( loadPersistentFromMemory( snapshot->length, snapshot->data ) );
         Vehicle *before;
         snapshot = &gCampaignRoster.vehicles[ slot ];
         if( !( snapshot->length > 0 && snapshot->data ) )
         {
            before = 0;
            CampaignState *pilot = gCampaignScreenRoster.getPilot( slot );
            pilot->active = 0;
            if( planet->m_chassisQuota[ vehicle->definitionId ] > 0 )
               planet->m_chassisQuota[ vehicle->definitionId ]--;
            else if( stash->m_chassisQuota[ vehicle->definitionId ] > 0 )
               stash->m_chassisQuota[ vehicle->definitionId ]--;
            m_squadTaken.m_quotaFlags[ pilot->recordId ] = 1;
            m_squadTaken.m_chassisQuota[ vehicle->definitionId ]++;
         }
         else
            before = static_cast<Vehicle *>( loadPersistentFromMemory( snapshot->length, snapshot->data ) );
         VehicleDefinition *definition = ssVehicleDefRecord( vehicle->definitionId );
         Int32 mountCount = definition->mountPointDefinitions.size();
         for( Int32 mount = 0; mount < mountCount; mount++ )
         {
            SSComponent *component = findRegistryEntryByKey( vehicle->mountState.mountCodes[ mount ] );
            if( component && ( !before || !findRegistryEntryByKey( before->mountState.mountCodes[ mount ] ) ) )
            {
               if( planet->m_componentQuota[ component->key ] > 0 )
                  planet->m_componentQuota[ component->key ]--;
               else if( stash->m_componentQuota[ component->key ] > 0 )
                  stash->m_componentQuota[ component->key ]--;
               m_squadTaken.m_componentQuota[ component->key ]++;
            }
         }
         WeaponArray *array = vehicle->weaponArray;
         SSMountTypeList weapons = array->typeList;
         SSMountTypeList oldWeapons;
         if( before )
         {
            array = before->weaponArray;
            oldWeapons = array->typeList;
         }
         Int32 type = 0;
         for( Int32 j = 0; j < weapons.bytes[ 0 ]; j++ )
         {
            type = weapons.bytes[ 1 + j ];
            if( type && ( !before || !oldWeapons.bytes[ 1 + j ] ) )
            {
               if( planet->m_weaponQuota[ type ] > 0 )
                  planet->m_weaponQuota[ type ]--;
               else if( stash->m_weaponQuota[ type ] > 0 )
                  stash->m_weaponQuota[ type ]--;
               m_squadTaken.m_weaponQuota[ type ]++;
            }
         }
         delete vehicle;
         if( before )
            delete before;
      }
   }

   for( Int32 f = 0; f < DEBRIEF_FLAG_COUNT; f++ )
   {
      if( planet->m_quotaFlags[ f ] && !oldPlanet->m_quotaFlags[ f ] )
      {
         CampaignState *pilot = gCampaignRoster.findCampaignEntryByField( f );
         if( pilot && pilot->active )
            m_recoveredPilots.m_quotaFlags[ f ] = 1;
      }
   }
}

// The debriefing starts: the canvas is found, the briefing loaded, and the success of the mission read from the objectives.
// Every objective that is not ignored, completed or failed becomes the undecided status.  A successful mission stocks the
// campaign's copy (a mission without salvage takes the copy made before it), starts the success sound and works out what the
// squad took and gained; the pilots are credited once.
//@WRITTEN 0x00545678 SimGui::DebriefDelegate::onAdd
bool DebriefDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   Console->evaluate( "cdAudioFadeStop();", false, 0, 0 );
   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   ensureMissionBriefLoaded();
   m_missionSucceeded = stricmp( Console->evaluate( "missionObjStatus();", true, 0, 0 ), DEBRIEF_CAMPAIGN_ALL_COMPLETED ) == 0;

   Int32 i;
   for( i = 0; i < gSsPrimaryObjectives.size(); i++ )
   {
      const char *status = gSsPrimaryObjectives[ i ]->status;
      if( stricmp( status, SimTagDictionary::getString( IDSTR_OBJ_IGNORE ) ) )
         if( stricmp( status, SimTagDictionary::getString( IDSTR_OBJ_COMPLETED ) ) )
            if( stricmp( status, SimTagDictionary::getString( IDSTR_OBJ_FAILED ) ) )
               gSsPrimaryObjectives[ i ]->status = SimTagDictionary::getString( IDSTR_OBJ_INCOMPLETE );
   }
   for( i = 0; i < gSsSecondaryObjectives.size(); i++ )
   {
      const char *status = gSsSecondaryObjectives[ i ]->status;
      if( stricmp( status, SimTagDictionary::getString( IDSTR_OBJ_IGNORE ) ) )
         if( stricmp( status, SimTagDictionary::getString( IDSTR_OBJ_COMPLETED ) ) )
            if( stricmp( status, SimTagDictionary::getString( IDSTR_OBJ_FAILED ) ) )
               gSsSecondaryObjectives[ i ]->status = SimTagDictionary::getString( IDSTR_OBJ_INCOMPLETE );
   }

   if( !m_missionSucceeded )
   {
      startShellMusic();
      return true;
   }

   if( !gSsCurrentMissionBrief->allowSalvage )
   {
      gCampaignRoster.stashVehicleQuota.copyQuotasFrom( &gCampaignScreenRoster.stashVehicleQuota );
      for( i = 0; i < SS_CAMPAIGN_PLANET_COUNT; i++ )
         gCampaignRoster.campaign->planets[ i ].copyQuotasFrom( &gCampaignScreenRoster.campaign->planets[ i ] );
   }

   if( gSsCurrentMissionBrief->successWavFile && !gSsCurrentMissionBrief->unidentifiedControlFlag )
   {
      Console->evaluate( "cdAudioFadeStop();", false, 0, 0 );
      Sfx::Manager *sfx = Sfx::Manager::find( manager );
      m_soundHandle = sfx->play( gSsCurrentMissionBrief->successWavFile, DEBRIEF_SOUND_PRIORITY, sfx->findProfile( IDPRF_2D ) );
   }
   else
      startShellMusic();

   resolveVehicleDefsForLoadout();

   if( !gSsCurrentMissionBrief->unidentifiedControlFlag )
   {
      for( i = 0; i < SS_CAMPAIGN_SQUAD_SLOT_COUNT; i++ )
      {
         if( gCampaignRoster.pilots[ i ] )
         {
            gCampaignRoster.pilots[ i ]->combatDrops++;
            gCampaignRoster.pilots[ i ]->awardPilotCombatScore();
         }
      }
   }
   gSsCurrentMissionBrief->unidentifiedControlFlag = 1;
   return true;
}


// The report's controls are made by five routines that only the debriefing uses.  Each makes a
// control, puts it in the manager (which owns it) and in the list the report is built in, and gives
// it the size and position it was told.

// A wrapped paragraph of the report: the control grows to the height its text needs (and five more for the resize), then is put back.
//@WRITTEN 0x005458e8 SimGui::DebriefDelegate::createTextWrapControl
void DebriefDelegate::createTextWrapControl( Int32 fontTag, const char *text, Control *list, Point2I *position, Point2I *extent )
{
   GuiTextWrap *wrap = new GuiTextWrap;
   manager->addObject( wrap );
   wrap->setFont( fontTag );
   wrap->setFontDisabled( fontTag );
   wrap->resize( *position, *extent );
   wrap->setText( text && *text ? text : " " );
   wrap->setVisible( true );
   wrap->active = false;
   list->addObject( wrap );
   extent->y = wrap->getMinYExtent() + DEBRIEF_ROW_PAD;
   wrap->resize( *position, *extent );
   extent->y -= DEBRIEF_ROW_PAD;
}

// One line of text in the font given (the same for its highlighted and disabled looks), at the alignment given.
//@WRITTEN 0x00545a10 SimGui::DebriefDelegate::createSimpleTextControl
void DebriefDelegate::createSimpleTextControl( Int32 fontTag, const char *text, Control *list, Point2I *position, Point2I *extent, Int32 alignment )
{
   SimpleText *line = new SimpleText;
   manager->addObject( line );
   line->setFont( fontTag );
   line->setFontHL( fontTag );
   line->setFontDisabled( fontTag );
   line->setText( text && *text ? text : " " );
   line->setVisible( true );
   line->resize( *position, *extent );
   line->alignment = static_cast<SimpleText::AlignmentType>( alignment );
   list->addObject( line );
}

// A filled rule across the report: an opaque control of one palette colour.
//@WRITTEN 0x00545ac4 SimGui::DebriefDelegate::createAndAddControl
void DebriefDelegate::createAndAddControl( Point2I *position, Point2I *extent, Control *list )
{
   Control *rule = new Control;
   rule->mbOpaque = true;
   rule->fillColor = DEBRIEF_RULE_COLOR;
   rule->resize( *position, *extent );
   rule->setVisible( true );
   manager->addObject( rule );
   list->addObject( rule );
}

// The debriefing text of the mission, set in the formatted-text control with the font given for both its font slots; the control is as
// high as its text, and two more.
//@WRITTEN 0x00545b30 SimGui::DebriefDelegate::createTextFormatControl
void DebriefDelegate::createTextFormatControl( Int32 fontTag, const char *text, Control *list, Point2I *position, Point2I *extent )
{
   GuiTextFormat *format = new GuiTextFormat;
   manager->addObject( format );
   format->setFont( 0, fontTag );
   format->setFont( 1, fontTag );
   format->resize( *position, *extent );
   format->formatControlString( text && *text ? text : " ", extent->x );
   format->setVisible( true );
   list->addObject( format );
   extent->y = format->getHeight() + DEBRIEF_RULE_HEIGHT;
   format->resize( *position, *extent );
}

// A heading of the report: one line of text with a bullet beside it.
//@WRITTEN 0x00545c0c SimGui::DebriefDelegate::createAndAddTextLabel
void DebriefDelegate::createAndAddTextLabel( Int32 fontTag, const char *text, Control *list, Point2I *position, Point2I *extent )
{
   BulletSimpleText *label = new BulletSimpleText;
   manager->addObject( label );
   label->setFont( fontTag );
   label->setFontHL( fontTag );
   label->setFontDisabled( fontTag );
   label->setText( text && *text ? text : " " );
   label->setVisible( true );
   label->resize( *position, *extent );
   list->addObject( label );
}

// The screen's controls are made when its content control arrives.  The two buttons that belong to the other outcome are hidden, the
// outcome text is set, and (unless a script made the controls itself) the report is built in a new list inside the scroll area:
// the objectives with their status, the debriefing text, and for a successful mission the advancements (technology level and rank), the
// new technology, the salvage and reinforcements, the casualties and the lost equipment, and the damage done and taken.
//@WRITTEN 0x00545cb4 SimGui::DebriefDelegate::onNewContentControl
void DebriefDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   Resource<GFXFont> bodyFont;
   Resource<GFXFont> titleFont;
   Resource<GFXFont> headingFont;
   Point2I statusExtent;
   Point2I extent;
   Point2I position;
   bool advancementStarted;
   GuiScrollCtrl *scroll;
   SimpleText *outcome;
   ActiveCtrl *button;
   bool headingStarted;
   Int32 i;
   const char *heading;
   SSMissionBriefObjectiveBlock **objective;
   Int32 statusFont;
   Int32 secondaryFont;
   char line[ DEBRIEF_LINE_LENGTH + 1 ];

   button = dynamic_cast<ActiveCtrl *>( newGui->findControlWithTag( IDDBF_BTN_REPLAY ) );
   if( button )
   {
      button->setVisible( !m_missionSucceeded );
      button->active = !m_missionSucceeded;
   }
   button = dynamic_cast<ActiveCtrl *>( newGui->findControlWithTag( IDDBF_BTN_CONTINUE ) );
   if( button )
   {
      button->setVisible( m_missionSucceeded );
      button->active = m_missionSucceeded;
   }
   outcome = dynamic_cast<SimpleText *>( newGui->findControlWithTag( IDDBF_TXT_OUTCOME ) );
   if( outcome )
      outcome->setText( SimTagDictionary::getString( m_missionSucceeded ? IDSTR_MISSION_SUCCESSFUL : IDSTR_MISSION_FAILED ) );

   if( Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
      return;

   bodyFont = SimResource::loadByTag( manager, IDFNT_LUCIDA_10_3, true );
   headingFont = SimResource::loadByTag( manager, IDFNT_FONTIS_12_3, true );
   titleFont = SimResource::loadByTag( manager, IDFNT_FONTIS_14_3, true );

   scroll = dynamic_cast<GuiScrollCtrl *>( newGui->findControlWithTag( IDDBF_SCROLL ) );
   Control *list = new Control;
   manager->addObject( list );
   scroll->addObject( list );
   list->position.set( 0, 0 );
   list->extent.x = scroll->getScrollContentCtrl()->extent.x;

   // The objectives: a heading, a rule, and for each primary objective that is not ignored its status (in a column as wide as the
   // widest status) beside its text; then the same for the secondary objectives, under a heading of their own.
   statusExtent.set( bodyFont->getStrWidth( DEBRIEF_STATUS_SAMPLE ) + DEBRIEF_STATUS_PAD, bodyFont->getHeight() + DEBRIEF_STATUS_PAD );
   position.set( 0, 0 );
   heading = SimTagDictionary::getString( manager, IDSTR_OBJECTIVES );
   extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
   createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
   position.y += extent.y;
   extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
   createAndAddControl( &position, &extent, list );
   position.y += extent.y + DEBRIEF_INDENT;
   heading = SimTagDictionary::getString( manager, IDSTR_PRIMARY );
   position.x += DEBRIEF_INDENT;
   position.y -= DEBRIEF_INDENT;
   extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
   createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
   position.x += DEBRIEF_SECTION_GAP;
   position.y += extent.y;
   for( objective = gSsPrimaryObjectives.begin(); objective < gSsPrimaryObjectives.end(); objective++ )
   {
      if( stricmp( ( *objective )->status, SimTagDictionary::getString( manager, IDSTR_OBJ_IGNORE ) ) )
      {
         strcpy( line, ( *objective )->status );
         strupr( line );
         extent = statusExtent;
         if( !stricmp( line, SimTagDictionary::getString( manager, IDSTR_OBJ_COMPLETED ) ) )
            statusFont = IDFNT_LUCIDA_10_3;
         else if( !stricmp( line, SimTagDictionary::getString( manager, IDSTR_OBJ_ACTIVE ) ) || !stricmp( line, SimTagDictionary::getString( manager, IDSTR_OBJ_INCOMPLETE ) ) )
            statusFont = IDFNT_LUCIDA_10_1;
         else
            statusFont = IDFNT_LUCIDA_10_6;
         createSimpleTextControl( statusFont, line, list, &position, &extent, 1 );
         position.x += statusExtent.x + DEBRIEF_SECTION_GAP;
         position.y -= DEBRIEF_ROW_OVERLAP;
         extent.set( list->extent.x - position.x - DEBRIEF_INDENT, bodyFont->getHeight() + DEBRIEF_ROW_PAD );
         createTextWrapControl( IDFNT_LUCIDA_10_3, ( *objective )->shortTxt, list, &position, &extent );
         position.x -= statusExtent.x + DEBRIEF_SECTION_GAP;
         position.y += extent.y;
      }
   }

   headingStarted = false;
   position.x = 0;
   for( Int32 secondary = 0; secondary < gSsSecondaryObjectives.size(); secondary++ )
   {
      if( stricmp( gSsSecondaryObjectives[ secondary ]->status, SimTagDictionary::getString( IDSTR_OBJ_IGNORE ) ) )
      {
         headingStarted = true;
         break;
      }
   }
   if( headingStarted )
   {
      heading = SimTagDictionary::getString( manager, IDSTR_SECONDARY );
      position.x += DEBRIEF_INDENT;
      extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
      createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
      position.x += DEBRIEF_SECTION_GAP;
      position.y += extent.y;
      headingStarted = false;
      for( objective = gSsSecondaryObjectives.begin(); objective < gSsSecondaryObjectives.end(); objective++ )
      {
         if( stricmp( ( *objective )->status, SimTagDictionary::getString( manager, IDSTR_OBJ_IGNORE ) ) )
         {
            strcpy( line, ( *objective )->status );
            strupr( line );
            extent = statusExtent;
            if( !stricmp( line, SimTagDictionary::getString( manager, IDSTR_OBJ_COMPLETED ) ) )
               secondaryFont = IDFNT_LUCIDA_10_3;
            else if( !stricmp( line, SimTagDictionary::getString( manager, IDSTR_OBJ_ACTIVE ) ) || !stricmp( line, SimTagDictionary::getString( manager, IDSTR_OBJ_INCOMPLETE ) ) )
               secondaryFont = IDFNT_LUCIDA_10_1;
            else
               secondaryFont = IDFNT_LUCIDA_10_6;
            createSimpleTextControl( secondaryFont, line, list, &position, &extent, 1 );
            position.x += statusExtent.x + DEBRIEF_SECTION_GAP;
            position.y -= DEBRIEF_ROW_OVERLAP;
            extent.set( list->extent.x - position.x - DEBRIEF_INDENT, bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createTextWrapControl( IDFNT_LUCIDA_10_3, ( *objective )->shortTxt, list, &position, &extent );
            position.x -= statusExtent.x + DEBRIEF_SECTION_GAP;
            position.y += extent.y;
         }
      }
      position.x = 0;
   }

   // The debriefing text of the mission: the success text of a mission that succeeded, the other of one that failed.
   if( gSsCurrentMissionBrief )
   {
      heading = SimTagDictionary::getString( manager, IDSTR_DEBRIEFING );
      position.y += DEBRIEF_SECTION_GAP;
      extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
      createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
      position.y += extent.y;
      extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
      createAndAddControl( &position, &extent, list );
      position.y += extent.y;
      extent.set( list->extent.x - position.x - DEBRIEF_RIGHT_MARGIN, titleFont->getHeight() );
      createTextFormatControl( IDFNT_LUCIDA_10_3, m_missionSucceeded ? gSsCurrentMissionBrief->successDescRichText : gSsCurrentMissionBrief->failDescRichText, list, &position, &extent );
      position.y += extent.y;
      position.x = 0;
   }

   // A successful mission goes on: what the campaign gained, then what it lost.
   if( m_missionSucceeded )
   {
      SSWeaponTypeDefinition *weapon;
      SSComponent *component;
      VehicleDefinition *vehicle;
      advancementStarted = false;
      if( gCampaignRoster.campaign->techLevel > gCampaignScreenRoster.campaign->techLevel )
      {
         advancementStarted = true;
         heading = SimTagDictionary::getString( manager, IDSTR_ADVANCEMENTS );
         position.y += DEBRIEF_SECTION_GAP;
         extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
         createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
         position.y += extent.y;
         extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
         createAndAddControl( &position, &extent, list );
         position.x += DEBRIEF_INDENT;
         position.y += extent.y + extent.y;
         heading = SimTagDictionary::getString( manager, IDSTR_TECHNOLOGY );
         extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
         createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
         position.x += DEBRIEF_INDENT;
         position.y += extent.y;
         extent.set( list->extent.x - position.x - DEBRIEF_RIGHT_MARGIN, titleFont->getHeight() );
         sprintf( line, SimTagDictionary::getString( manager, IDSTR_TECH_ADVANCEMENT ), gCampaignRoster.campaign->techLevel );
         createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
         position.y += extent.y;
         position.x = 0;
      }
      Int32 unusedCount;   // the salvage and reinforcement loops reset it and nothing reads it (original stores 0 to its slot)
      for( i = 0; i < SS_CAMPAIGN_SQUAD_SLOT_COUNT; i++ )
      {
         if( gCampaignRoster.pilots[ i ] )
         {
            const char *rank = gCampaignRoster.pilots[ i ]->pilotRankLabel();
            if( stricmp( rank, gCampaignScreenRoster.pilots[ i ]->pilotRankLabel() ) )
            {
               if( !advancementStarted )
               {
                  advancementStarted = true;
                  heading = SimTagDictionary::getString( manager, IDSTR_ADVANCEMENTS );
                  position.y += DEBRIEF_SECTION_GAP;
                  extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
                  createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
                  position.y += extent.y;
                  extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
                  createAndAddControl( &position, &extent, list );
                  position.y += extent.y + extent.y;
               }
               if( !headingStarted )
               {
                  headingStarted = true;
                  heading = SimTagDictionary::getString( manager, IDSTR_RANK );
                  position.x += DEBRIEF_INDENT;
                  extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
                  createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
                  position.x += DEBRIEF_INDENT;
                  position.y += extent.y;
               }
               extent.set( list->extent.x - position.x - DEBRIEF_RIGHT_MARGIN, titleFont->getHeight() );
               sprintf( line, SimTagDictionary::getString( manager, IDSTR_REP_ADVANCEMENT ), gCampaignRoster.pilots[ i ]->name, gCampaignRoster.pilots[ i ]->pilotRankLabel() );
               createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
               position.y += extent.y - DEBRIEF_ROW_OVERLAP;
            }
         }
      }

      position.x = 0;
      headingStarted = false;

      advancementStarted = false;
      for( i = 0; i < DEBRIEF_WEAPON_COUNT; i++ )
      {
         if( m_gainedNewType.m_weaponQuota[ i ] && ( weapon = findGlobalTypeById( i ) ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_NEW_TECHNOLOGY );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
               position.y += extent.y + DEBRIEF_ROW_PAD;
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_WEAPONS );
               position.x += DEBRIEF_INDENT;
               position.y -= DEBRIEF_ROW_PAD;
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, weapon->longNameTag ), m_gainedNewType.m_weaponQuota[ i ] );
            extent.set( bodyFont->getStrWidth( line ), bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y;
         }
      }
      if( headingStarted )
      {
         headingStarted = false;
         position = Point2I( 0, position.y + DEBRIEF_ROW_PAD );
      }

      for( i = 0; i < DEBRIEF_COMPONENT_COUNT; i++ )
      {
         if( m_gainedNewType.m_componentQuota[ i ] && ( component = findRegistryEntryByKey( i ) ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_NEW_TECHNOLOGY );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
               position.y += extent.y + DEBRIEF_ROW_PAD;
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_COMPONENTS );
               position.x += DEBRIEF_INDENT;
               position.y -= DEBRIEF_ROW_PAD;
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, component->secondLabelTag ), m_gainedNewType.m_componentQuota[ i ] );
            extent.set( bodyFont->getStrWidth( line ), bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y;
         }
      }
      if( headingStarted )
      {
         headingStarted = false;
         position = Point2I( 0, position.y + DEBRIEF_ROW_PAD );
      }

      for( i = 0; i < DEBRIEF_CHASSIS_COUNT; i++ )
      {
         if( m_gainedNewType.m_chassisQuota[ i ] && ( vehicle = ssVehicleDefRecord( i ) ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_NEW_TECHNOLOGY );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
               position.y += extent.y + DEBRIEF_ROW_PAD;
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_VEHICLES );
               position.x += DEBRIEF_INDENT;
               position.y -= DEBRIEF_ROW_PAD;
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, vehicle->displayNameTag ), m_gainedNewType.m_chassisQuota[ i ] );
            extent.set( bodyFont->getStrWidth( line ), bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y;
         }
      }
      if( headingStarted )
         position = Point2I( 0, position.y + DEBRIEF_ROW_PAD );
      headingStarted = false;

      advancementStarted = false;
      for( i = 0, unusedCount = 0; i < DEBRIEF_WEAPON_COUNT; i++ )
      {
         if( m_stockTotal.m_weaponQuota[ i ] && ( weapon = findGlobalTypeById( i ) ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_FIELD_SALVAGE );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
               position.y += extent.y + DEBRIEF_ROW_PAD;
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_WEAPONS );
               position += Point2I( DEBRIEF_INDENT, -DEBRIEF_ROW_PAD );
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, weapon->longNameTag ), m_stockTotal.m_weaponQuota[ i ] );
            extent.set( bodyFont->getStrWidth( line ), bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y;
         }
      }
      if( headingStarted )
      {
         headingStarted = false;
         position = Point2I( 0, position.y + DEBRIEF_ROW_PAD );
      }

      for( i = 0, unusedCount = 0; i < DEBRIEF_COMPONENT_COUNT; i++ )
      {
         if( m_stockTotal.m_componentQuota[ i ] && ( component = findRegistryEntryByKey( i ) ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_FIELD_SALVAGE );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
               position.y += extent.y + DEBRIEF_ROW_PAD;
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_COMPONENTS );
               position += Point2I( DEBRIEF_INDENT, -DEBRIEF_ROW_PAD );
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, component->secondLabelTag ), m_stockTotal.m_componentQuota[ i ] );
            extent.set( bodyFont->getStrWidth( line ), bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y;
         }
      }
      if( headingStarted )
      {
         headingStarted = false;
         position.set( 0, position.y + DEBRIEF_ROW_PAD );
      }

      for( i = 0, unusedCount = 0; i < DEBRIEF_CHASSIS_COUNT; i++ )
      {
         if( m_stockTotal.m_chassisQuota[ i ] && ( vehicle = ssVehicleDefRecord( i ) ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_FIELD_SALVAGE );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
               position.y += extent.y + DEBRIEF_ROW_PAD;
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_VEHICLES );
               position += Point2I( DEBRIEF_INDENT, -DEBRIEF_ROW_PAD );
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, vehicle->displayNameTag ), m_stockTotal.m_chassisQuota[ i ] );
            extent.set( bodyFont->getStrWidth( line ), bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y;
         }
      }
      if( headingStarted )
      {
         headingStarted = false;
         position.set( 0, position.y + DEBRIEF_ROW_PAD );
      }

      advancementStarted = false;
      for( i = 0, unusedCount = 0; i < DEBRIEF_WEAPON_COUNT; i++ )
      {
         if( m_gainedKnownType.m_weaponQuota[ i ] && ( weapon = findGlobalTypeById( i ) ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_REINFORCEMENTS );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
               position.y += extent.y + DEBRIEF_ROW_PAD;
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_WEAPONS );
               position += Point2I( DEBRIEF_INDENT, -DEBRIEF_ROW_PAD );
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, weapon->longNameTag ), m_gainedKnownType.m_weaponQuota[ i ] );
            extent.set( bodyFont->getStrWidth( line ), bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y;
         }
      }
      if( headingStarted )
      {
         headingStarted = false;
         position = Point2I( 0, position.y + DEBRIEF_ROW_PAD );
      }

      for( i = 0, unusedCount = 0; i < DEBRIEF_COMPONENT_COUNT; i++ )
      {
         if( m_gainedKnownType.m_componentQuota[ i ] && ( component = findRegistryEntryByKey( i ) ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_REINFORCEMENTS );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
               position.y += extent.y + DEBRIEF_ROW_PAD;
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_COMPONENTS );
               position += Point2I( DEBRIEF_INDENT, -DEBRIEF_ROW_PAD );
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, component->secondLabelTag ), m_gainedKnownType.m_componentQuota[ i ] );
            extent.set( bodyFont->getStrWidth( line ), bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y;
         }
      }
      if( headingStarted )
      {
         headingStarted = false;
         position.set( 0, position.y + DEBRIEF_ROW_PAD );
      }

      for( i = 0, unusedCount = 0; i < DEBRIEF_CHASSIS_COUNT; i++ )
      {
         if( m_gainedKnownType.m_chassisQuota[ i ] && ( vehicle = ssVehicleDefRecord( i ) ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_REINFORCEMENTS );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
               position.y += extent.y + DEBRIEF_ROW_PAD;
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_VEHICLES );
               position += Point2I( DEBRIEF_INDENT, -DEBRIEF_ROW_PAD );
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, vehicle->displayNameTag ), m_gainedKnownType.m_chassisQuota[ i ] );
            extent.set( bodyFont->getStrWidth( line ), bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y;
         }
      }
      if( headingStarted )
      {
         headingStarted = false;
         position.set( 0, position.y + DEBRIEF_ROW_PAD );
      }


      // The pilots who were lost.
      advancementStarted = false;
      CampaignState *lostPilot;
      for( i = 0; i < SS_CAMPAIGN_SQUAD_SLOT_COUNT; i++ )
      {
         if( !gCampaignRoster.pilots[ i ] && ( lostPilot = gCampaignScreenRoster.pilots[ i ] ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_CASUALTIES );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_PILOTS );
               position.x += DEBRIEF_INDENT;
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            strcpy( line, lostPilot->name );
            extent.set( titleFont->getStrWidth( line ), titleFont->getHeight() );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y - DEBRIEF_ROW_OVERLAP;
         }
      }
      if( headingStarted )
      {
         headingStarted = false;
         position = Point2I( 0, position.y + DEBRIEF_ROW_PAD );
      }

      for( i = 0; i < DEBRIEF_WEAPON_COUNT; i++ )
      {
         if( m_squadTaken.m_weaponQuota[ i ] && ( weapon = findGlobalTypeById( i ) ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_CASUALTIES );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_WEAPONS );
               position.x += DEBRIEF_INDENT;
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, weapon->longNameTag ), m_squadTaken.m_weaponQuota[ i ] );
            extent.set( bodyFont->getStrWidth( line ), bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y - DEBRIEF_ROW_OVERLAP;
         }
      }
      if( headingStarted )
      {
         headingStarted = false;
         position = Point2I( 0, position.y + DEBRIEF_ROW_PAD );
      }

      for( i = 0; i < DEBRIEF_COMPONENT_COUNT; i++ )
      {
         if( m_squadTaken.m_componentQuota[ i ] && ( component = findRegistryEntryByKey( i ) ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_CASUALTIES );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_COMPONENTS );
               position.x += DEBRIEF_INDENT;
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, component->secondLabelTag ), m_squadTaken.m_componentQuota[ i ] );
            extent.set( bodyFont->getStrWidth( line ), bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y - DEBRIEF_ROW_OVERLAP;
         }
      }
      if( headingStarted )
      {
         headingStarted = false;
         position = Point2I( 0, position.y + DEBRIEF_ROW_PAD );
      }

      for( i = 0; i < DEBRIEF_CHASSIS_COUNT; i++ )
      {
         if( m_squadTaken.m_chassisQuota[ i ] && ( vehicle = ssVehicleDefRecord( i ) ) != 0 )
         {
            if( !advancementStarted )
            {
               advancementStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_CASUALTIES );
               position.y += DEBRIEF_SECTION_GAP;
               extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
               createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
               position.y += extent.y;
               extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
               createAndAddControl( &position, &extent, list );
            }
            if( !headingStarted )
            {
               headingStarted = true;
               heading = SimTagDictionary::getString( manager, IDSTR_VEHICLES );
               position.x += DEBRIEF_INDENT;
               extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
               createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
               position.x += DEBRIEF_INDENT;
               position.y += extent.y;
            }
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, vehicle->displayNameTag ), m_squadTaken.m_chassisQuota[ i ] );
            extent.set( bodyFont->getStrWidth( line ), bodyFont->getHeight() + DEBRIEF_ROW_PAD );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.y += extent.y - DEBRIEF_ROW_OVERLAP;
         }
      }
      if( headingStarted )
         position = Point2I( 0, position.y + DEBRIEF_ROW_PAD );


      // The damage done and taken: the allies' and the other side's counts of what was destroyed.
      MissionStatistics *statistics = &gMissionStatistics;
      if( statistics->friendlyDestroyed.size() || statistics->hostileDestroyed.size() )
      {
         heading = SimTagDictionary::getString( manager, IDSTR_DAMAGE );
         position.y += DEBRIEF_SECTION_GAP;
         extent.set( titleFont->getStrWidth( heading ), titleFont->getHeight() );
         createSimpleTextControl( IDFNT_FONTIS_14_3, heading, list, &position, &extent, 0 );
         position.y += extent.y;
         extent.set( list->extent.x - position.x, DEBRIEF_RULE_HEIGHT );
         createAndAddControl( &position, &extent, list );
         position.y += extent.y + DEBRIEF_INDENT;
      }
      if( statistics->hostileDestroyed.size() )
      {
         heading = SimTagDictionary::getString( manager, IDSTR_ENEMIES_DESTROYED );
         position.x += DEBRIEF_INDENT;
         position.y -= DEBRIEF_INDENT;
         extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
         createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
         position.y += extent.y;
         for( Int32 j = 0; j < statistics->hostileDestroyed.size(); j++ )
         {
            position.x += DEBRIEF_INDENT;
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, statistics->hostileDestroyed[ j ].definitionTag ), statistics->hostileDestroyed[ j ].count );
            extent.set( titleFont->getStrWidth( line ), titleFont->getHeight() );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.x -= DEBRIEF_INDENT;
            position.y += extent.y - DEBRIEF_ROW_OVERLAP;
         }
         position.x -= DEBRIEF_INDENT;
      }
      if( statistics->friendlyDestroyed.size() )
      {
         heading = SimTagDictionary::getString( manager, IDSTR_FRIENDLIES_DESTROYED );
         position.x += DEBRIEF_INDENT;
         extent.set( headingFont->getStrWidth( heading ), headingFont->getHeight() );
         createAndAddTextLabel( IDFNT_FONTIS_12_3, heading, list, &position, &extent );
         position.y += extent.y;
         for( Int32 k = 0; k < statistics->friendlyDestroyed.size(); k++ )
         {
            position.x += DEBRIEF_INDENT;
            sprintf( line, "%s [%d]", SimTagDictionary::getString( manager, statistics->friendlyDestroyed[ k ].definitionTag ), statistics->friendlyDestroyed[ k ].count );
            extent.set( titleFont->getStrWidth( line ), titleFont->getHeight() );
            createSimpleTextControl( IDFNT_LUCIDA_10_3, line, list, &position, &extent, 0 );
            position.x -= DEBRIEF_INDENT;
            position.y += extent.y - DEBRIEF_ROW_OVERLAP;
         }
         position.x -= DEBRIEF_INDENT;
      }
   }

   list->extent.y = position.y + DEBRIEF_ROW_PAD;
   list->resize( list->position, list->extent );
   m_canvas->rebuildTabList();
}

} // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

