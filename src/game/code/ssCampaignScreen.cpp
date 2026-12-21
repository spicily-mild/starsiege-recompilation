#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "simGuiDelegate.h"
#include <grdFile.h>
#include "simGuiTextEdit.h"
#include "ssShellControls.h"
#include "guiButton.h"
#include "guiProfilePack.h"
#include "ssCampaignSquadState.h"
#include "profileDelegate.h"

namespace SimGui { void playPreDebriefCinematic( SimManager *manager, SimGui::Canvas *canvas ); }

#define CAMPAIGN_DIRECTORY_PATTERN "campaign\\*"
#define CAMPAIGN_FACE_PATH_FORMAT "faces\\%s"
#define CAMPAIGN_LOGO_PATH_FORMAT "logos\\%s"
#define CAMPAIGN_ERROR_VARIABLE "Dlg::Error"


#define CAMPAIGN_LOGO_PREVIEW_SIZE 0x4a


namespace SimGui
{


//@WRITTEN 0x00532758 SimGui::ProfileDelegate::ProfileDelegate
ProfileDelegate::ProfileDelegate()
{
}

// An explicit (empty) destructor: the original one stores both vtable pointers before SimObject's destructor, as a
// source-level body does (an implicit one has no such stores).
//@WRITTEN 0x00532788 SimGui::ProfileDelegate::~ProfileDelegate
ProfileDelegate::~ProfileDelegate()
{
}

//@WRITTEN 0x005327bc SimGui::ProfileDelegate::onAdd
bool ProfileDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   return true;
}

// The campaign combo: every subdirectory of campaign\ (the directory name is the campaign), those that start with the Human sort key
// first, then those that start with the Cybrid one, then the rest in directory order; the Human campaign selected.
//@WRITTEN 0x005327f8 SimGui::ProfileDelegate::onNewContentControl
void ProfileDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( TagCampaignCombo ) );
   GuiTextList *list = combo->getContentTextList();
   Vector<const char *> human( 5 );
   Vector<const char *> cybrid( 5 );
   WIN32_FIND_DATAA fd;
   HANDLE h = FindFirstFileA( CAMPAIGN_DIRECTORY_PATTERN, &fd );
   const char *keys[ 2 ];
   Int32 keyLengths[ 2 ];
   keys[ 0 ] = SimTagDictionary::getString( IDADN_CAMPAIGN_SORT_KEY_HUMAN );
   keys[ 1 ] = SimTagDictionary::getString( IDADN_CAMPAIGN_SORT_KEY_CYBRID );
   keyLengths[ 0 ] = strlen( keys[ 0 ] );
   keyLengths[ 1 ] = strlen( keys[ 1 ] );
   if( h != INVALID_HANDLE_VALUE )
   {
      do
      {
         if( ( (BYTE) fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) && fd.cFileName[ 0 ] != '.' )
         {
            if( strnicmp( fd.cFileName, keys[ 1 ], keyLengths[ 1 ] ) == 0 )
            {
               const char *entry = stringTable.insert( fd.cFileName, true );
               cybrid.push_back( entry );
            }
            else if( strnicmp( fd.cFileName, keys[ 0 ], keyLengths[ 0 ] ) == 0 )
            {
               const char *entry = stringTable.insert( fd.cFileName, true );
               human.push_back( entry );
            }
            else
               list->addEntryBack( fd.cFileName );
         }
      } while( FindNextFileA( h, &fd ) );
      FindClose( h );
   }
   for( Int32 i = cybrid.size() - 1; i >= 0; i-- )
      list->addEntryFront( cybrid[ i ] );
   for( Int32 j = human.size() - 1; j >= 0; j-- )
      list->addEntryFront( human[ j ] );

   Int32 defaultIndex = list->findEntry( SimTagDictionary::getString( IDADN_DEFAULT_CAMPAIGN_MISSION ) );
   if( defaultIndex >= 0 )
   {
      list->setSelectedIndex( defaultIndex );
      combo->updateTextFromListSelection();
   }
   selectCampaignScreenTab( 0 );
}

// The tabs: exactly the one named is shown.
static DWORD gCampaignScreenTabs[ 2 ] = { ProfileDelegate::TagFaceTab, ProfileDelegate::TagLogoTab };

//@WRITTEN 0x00532a18 SimGui::ProfileDelegate::selectCampaignScreenTab
void ProfileDelegate::selectCampaignScreenTab( DWORD tag )
{
   for( Int32 i = 0; i < 2; i++ )
      m_canvas->getContentControl()->findControlWithTag( gCampaignScreenTabs[ i ] )->setVisible( tag == gCampaignScreenTabs[ i ] );
   m_canvas->rebuildTabList();
}

//@WRITTEN 0x00532a64 SimGui::ProfileDelegate::onMessage
DWORD ProfileDelegate::onMessage( SimObject *sender, DWORD msg )
{
   Control *content = m_canvas->getContentControl();
   switch( msg )
   {
      case TagCampaignCombo:
      {
         GuiComboBox *combo = static_cast<GuiComboBox *>( content->findControlWithTag( TagCampaignCombo ) );
         const char *selected = combo->getContentTextList()->getSelectedText();
         if( !selected )
            return msg;
         const char *cybridKey = SimTagDictionary::getString( IDADN_CAMPAIGN_SORT_KEY_CYBRID );
         bool twoColumn = strnicmp( selected, cybridKey, strlen( cybridKey ) ) != 0;
         static_cast<GuiProfilePack *>( content->findControlWithTag( TagFacePicker ) )->setTwoColumnMode( twoColumn );
         static_cast<GuiProfilePack *>( content->findControlWithTag( TagLogoPicker ) )->setTwoColumnMode( twoColumn );
         return msg;
      }
      case TagFacePreview:
      {
         selectCampaignScreenTab( TagFaceTab );
         GuiProfilePack *picker = static_cast<GuiProfilePack *>( content->findControlWithTag( TagFacePicker ) );
         GuiButton *preview = static_cast<GuiButton *>( content->findControlWithTag( TagFacePreview ) );
         if( preview->getControlBitmapName() )
            picker->selectCellByName( preview->getControlBitmapName() );
         else if( picker->getSelectedCellName() )
            preview->setControlBitmapByName( picker->getSelectedCellName(), 0, 0 );
         return msg;
      }
      case TagLogoPreview:
      {
         selectCampaignScreenTab( TagLogoTab );
         GuiProfilePack *picker = static_cast<GuiProfilePack *>( content->findControlWithTag( TagLogoPicker ) );
         GuiButton *preview = static_cast<GuiButton *>( content->findControlWithTag( TagLogoPreview ) );
         if( preview->getControlBitmapName() )
            picker->selectCellByName( preview->getControlBitmapName() );
         else if( picker->getSelectedCellName() )
            preview->setControlBitmapByName( picker->getSelectedCellName(), CAMPAIGN_LOGO_PREVIEW_SIZE, CAMPAIGN_LOGO_PREVIEW_SIZE );
         return msg;
      }
      case TagFacePicker:
      {
         GuiButton *faceTab = static_cast<GuiButton *>( content->findControlWithTag( TagFaceTab ) );
         GuiButton *logoTab = static_cast<GuiButton *>( content->findControlWithTag( TagLogoTab ) );
         if( !faceTab->isVisible() && !logoTab->isVisible() )
            return msg;
         GuiProfilePack *picker = static_cast<GuiProfilePack *>( content->findControlWithTag( TagFacePicker ) );
         GuiButton *preview = static_cast<GuiButton *>( content->findControlWithTag( TagFacePreview ) );
         if( picker->getSelectedCellName() )
            preview->setControlBitmapByName( picker->getSelectedCellName(), 0, 0 );
         return msg;
      }
      case TagLogoPicker:
      {
         GuiButton *faceTab = static_cast<GuiButton *>( content->findControlWithTag( TagFaceTab ) );
         GuiButton *logoTab = static_cast<GuiButton *>( content->findControlWithTag( TagLogoTab ) );
         if( !faceTab->isVisible() && !logoTab->isVisible() )
            return msg;
         GuiProfilePack *picker = static_cast<GuiProfilePack *>( content->findControlWithTag( TagLogoPicker ) );
         GuiButton *preview = static_cast<GuiButton *>( content->findControlWithTag( TagLogoPreview ) );
         if( picker->getSelectedCellName() )
            preview->setControlBitmapByName( picker->getSelectedCellName(), CAMPAIGN_LOGO_PREVIEW_SIZE, CAMPAIGN_LOGO_PREVIEW_SIZE );
         return msg;
      }
      case TagStartNewGame:
      {
         GuiButton *facePreview = static_cast<GuiButton *>( content->findControlWithTag( TagFacePreview ) );
         GuiButton *logoPreview = static_cast<GuiButton *>( content->findControlWithTag( TagLogoPreview ) );
         TextEdit *nameEdit = static_cast<TextEdit *>( content->findControlWithTag( TagNameEdit ) );
         TextEdit *squadEdit = static_cast<TextEdit *>( content->findControlWithTag( TagSquadNameEdit ) );
         GuiComboBox *combo = static_cast<GuiComboBox *>( content->findControlWithTag( TagCampaignCombo ) );
         const char *faceName = facePreview->getControlBitmapName();
         const char *logoName = logoPreview->getControlBitmapName();
         const char *campaign = combo->getContentTextList()->getSelectedText();
         char name[ 256 ];
         char squad[ 256 ];
         char faceBuffer[ 256 ];
         char logoBuffer[ 256 ];
         nameEdit->getText( name );
         squadEdit->getText( squad );

         Int32 error = 0;
         if( !campaign )
            error = IDSTR_ERROR_CAMPAIGN_REQUIRED;
         if( !logoName )
            error = IDSTR_ERROR_LOGO_REQUIRED;
         if( !faceName )
            error = IDSTR_ERROR_FACE_REQUIRED;
         bool squadHasText = false;
         const char *c;
         for( c = squad; *c; )
         {
            if( *c++ != ' ' )
            {
               squadHasText = true;
               break;
            }
         }
         if( !squadHasText )
            error = IDSTR_ERROR_SQUAD_REQUIRED;
         bool nameHasText = false;
         for( c = name; *c; )
         {
            if( *c++ != ' ' )
            {
               nameHasText = true;
               break;
            }
         }
         if( !nameHasText )
            error = IDSTR_ERROR_NAME_REQUIRED;
         if( !error )
         {
            sprintf( faceBuffer, CAMPAIGN_FACE_PATH_FORMAT, faceName );
            sprintf( logoBuffer, CAMPAIGN_LOGO_PATH_FORMAT, logoName );
            if( gCampaignRoster.loadCampaignScript( campaign, name, faceBuffer, squad, logoBuffer, false ) )
            {
               gCampaignRoster.installLoadedCampaign();
               playPreDebriefCinematic( manager, m_canvas );
            }
            else
               error = IDSTR_ERROR_CAMPAIGN_INVALID;
         }
         if( error )
         {
            Console->setVariable( CAMPAIGN_ERROR_VARIABLE, SimTagDictionary::getString( manager, error ) );
            m_canvas->onMessage( 0, IDDLG_ERROR );
         }
         return msg;
      }
   }
   return Parent::onMessage( sender, msg );
}

} // namespace SimGui


// ProfileDelegate is registered under the name "SimGui::ProfileDelegate", tag 'DGpf', from outside the
// namespace, as ssHostDelegate.cpp does.
// Registered in ssDelegateRegistrations.cpp, with the shell's other delegates.

