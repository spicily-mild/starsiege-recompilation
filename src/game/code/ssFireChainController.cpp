#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssGuiSummaryControls.h>
#include <guiButton.h>
#include <ssVehicleClass.h>
#include <weaponArray.h>
#include <grdFile.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

#define FIRECHAIN_LINE_COLOR       0xf6    // the matrix's rules
#define FIRECHAIN_HEADER_HEIGHT    0x27    // the title row and the group-number row together
#define FIRECHAIN_TITLE_HEIGHT     0x14
#define FIRECHAIN_ROW_HEIGHT       0x15    // one mount
#define FIRECHAIN_GROUP_WIDTH      0x19    // one weapon-group column
#define FIRECHAIN_GROUPS_WIDTH     0x4c    // the three together and the rule
#define FIRECHAIN_NAMES_WIDTH      0x4b

namespace SimGui
{

//@ 0x004fe560
GuiFireChainController::GuiFireChainController()
{
   columns = 3;
   m_vehicle = 0;
   m_header[ 0 ] = 0;
   m_trailingValue = -3;
}

// The array's cell and spacing sizes, then the base's onAdd; the matrix's title ("GROUPS") and font; and, unless
// $Gui::NoAutoCreate, the 6 x 3 grid of check boxes (tags IDFCC_BUTTON_0.., hidden, in the unchecked appearance, the tag also their message).
//@ 0x004fe5a8
bool GuiFireChainController::onAdd()
{
   spacing.set( 0x5e, 0x2b );
   cellSize.set( 0x19, 0x15 );
   if( !Parent::onAdd() )
      return false;
   const char *title = SimTagDictionary::getString( manager, IDSTR_GROUP );
   if( title )
      strcpy( m_header, title );
   font = SimResource::loadByTag( manager, IDFNT_FONTIS_12_4, true );
   if( Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
      return true;
   Int32 tag = IDFCC_BUTTON_0;
   Point2I at( 0, 0 );
   for( Int32 i = 0; i < 18; i++ )
   {
      GuiButton *cell = new GuiButton;
      manager->addObject( cell );
      setGridCellObject( cell, at );
      cell->setVisible( false );
      cell->applyControlStateAppearance( 5 );
      cell->setTag( tag );
      cell->message = tag;
      tag++;
      at.x++;
      if( at.x == 3 )
      {
         at.x = 0;
         at.y++;
      }
   }
   return true;
}

// drop the bound vehicle, then the base's.
//@ 0x004fe710
void GuiFireChainController::onRemove()
{
   if( m_vehicle )
      clearNotify( m_vehicle );
   m_vehicle = 0;
   Parent::onRemove();
}

//@ 0x004fe738
void GuiFireChainController::onDeleteNotify( SimObject *object )
{
   if( object == m_vehicle )
      m_vehicle = 0;
   Parent::onDeleteNotify( object );
}

// Points the weapon-group matrix at `vehicle` (re-registering the delete notification) and fills the 6 x 3 grid of check boxes:
// one row per mount, one column per weapon group, a row shown only for a mount that holds a weapon.
//@WRITTEN 0x004fe750 GuiFireChainController::bindVehicleToWeaponGroupMatrix
void GuiFireChainController::bindVehicleToWeaponGroupMatrix( Vehicle *vehicle )
{
   if( m_vehicle )
      clearNotify( m_vehicle );
   m_vehicle = vehicle;
   if( !m_vehicle )
      return;

   deleteNotify( m_vehicle );
   WeaponArray *weaponArray = m_vehicle->weaponArray;
   if( !weaponArray )
      return;

   Int32 cellCount = weaponArray->mounts.size() * 3;
   Int32 tag = IDFCC_BUTTON_0;
   Int32 mountIndex = 0;
   Weapon *weapon = weaponArray->itemAt( mountIndex );
   for( Int32 i = 0; i < 18; i++ )
   {
      GuiButton *cell = dynamic_cast<GuiButton *>( findControlWithTag( tag ) );
      if( cell )
      {
         cell->setVisible( i < cellCount && weapon );
         if( cell->isVisible() )
         {
            cell->m_checked = weaponArray->getWeaponGroup( i % 3 )->getSlot( mountIndex );
            cell->setUpdate();
         }
      }
      if( i % 3 == 2 )
      {
         mountIndex++;
         weapon = weaponArray->mountedItem( mountIndex );
      }
      tag++;
   }
   root->rebuildTabList();
}

// The reverse: the shown check boxes become the vehicle's weapon-group membership bytes.
//@WRITTEN 0x004fe8c8 GuiFireChainController::applyWeaponGroupMatrixFromUi
void GuiFireChainController::applyWeaponGroupMatrixFromUi()
{
   if( !m_vehicle )
      return;
   WeaponArray *weaponArray = m_vehicle->weaponArray;
   if( !weaponArray )
      return;
   Int32 tag = IDFCC_BUTTON_0;
   Int32 mountIndex = 0;
   for( Int32 i = 0; i < 18; i++ )
   {
      GuiButton *cell = dynamic_cast<GuiButton *>( findControlWithTag( tag ) );
      if( cell && cell->isVisible() )
         weaponArray->getWeaponGroup( i % 3 )->setSlot( mountIndex, cell->m_checked );
      if( i % 3 == 2 )
         mountIndex++;
      tag++;
   }
}

// The weapon-group matrix's frame: a rule under the title row and one under every mount, the group columns' dividers, then the
// title over the first column, the group numbers over the other three and each mount's weapon name down the left.
// One counter serves the three loops (a callee-saved register in the original, which spills `this`); the names column width is a local (the same register, after the loops).
//@ 0x004fe990
void GuiFireChainController::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   Int32 mountCount = 0;
   if( m_vehicle )
   {
      WeaponArray *mountArray = m_vehicle->weaponArray;
      if( mountArray )
         mountCount = mountArray->mounts.size();
   }
   Point2I from( 0, FIRECHAIN_HEADER_HEIGHT );
   Point2I to( extent.x - 1, from.y );
   from += offset;
   to += offset;
   sfc->drawLine2d( &from, &to, FIRECHAIN_LINE_COLOR );
   to.x -= FIRECHAIN_GROUPS_WIDTH;
   Int32 i;
   for( i = 1; i < mountCount; i++ )
   {
      from.y += FIRECHAIN_ROW_HEIGHT;
      to.y += FIRECHAIN_ROW_HEIGHT;
      sfc->drawLine2d( &from, &to, FIRECHAIN_LINE_COLOR );
   }
   to.x = extent.x + offset.x - 1;
   from.y += FIRECHAIN_ROW_HEIGHT;
   to.y += FIRECHAIN_ROW_HEIGHT;
   sfc->drawLine2d( &from, &to, FIRECHAIN_LINE_COLOR );
   from.x = to.x;
   from.y = offset.y;
   sfc->drawLine2d( &from, &to, FIRECHAIN_LINE_COLOR );
   from.y += FIRECHAIN_TITLE_HEIGHT;
   for( i = 0; i < 2; i++ )
   {
      from.x -= FIRECHAIN_GROUP_WIDTH;
      to.x -= FIRECHAIN_GROUP_WIDTH;
      sfc->drawLine2d( &from, &to, FIRECHAIN_LINE_COLOR );
   }
   from.y = offset.y;
   from.x -= FIRECHAIN_GROUP_WIDTH;
   to.x -= FIRECHAIN_GROUP_WIDTH;
   sfc->drawLine2d( &from, &to, FIRECHAIN_LINE_COLOR );

   if( (bool) font )
   {
      Point2I at;
      Int32 namesWidth = FIRECHAIN_NAMES_WIDTH;
      at.x = ( ( namesWidth - font->getStrWidth( m_header ) ) >> 1 ) + from.x;
      at.y = ( FIRECHAIN_TITLE_HEIGHT - font->getHeight() ) >> 1;
      at.y += m_trailingValue + offset.y;
      sfc->drawText_p( font, &at, m_header );
      at.y += FIRECHAIN_TITLE_HEIGHT;
      at.x = extent.x - 1 - namesWidth + offset.x;
      at.x += ( FIRECHAIN_GROUP_WIDTH - font->getStrWidth( "3" ) ) >> 1;
      sfc->drawText_p( font, &at, "1" );
      at.x += FIRECHAIN_GROUP_WIDTH;
      sfc->drawText_p( font, &at, "2" );
      at.x += FIRECHAIN_GROUP_WIDTH;
      sfc->drawText_p( font, &at, "3" );
      if( m_vehicle )
      {
         WeaponArray *weaponArray = m_vehicle->weaponArray;
         if( weaponArray )
         {
            at.x = offset.x + 4;
            at.y = ( ( FIRECHAIN_ROW_HEIGHT - font->getHeight() ) >> 1 ) + ( m_trailingValue + offset.y ) + FIRECHAIN_HEADER_HEIGHT + 1;
            for( i = 0; i < weaponArray->mounts.size(); i++ )
            {
               Weapon *weapon = weaponArray->itemAt( i );
               if( weapon )
               {
                  SSWeaponTypeDefinition *definition = findGlobalTypeById( weapon->typeId );
                  if( definition )
                     sfc->drawText_p( font, &at, SimTagDictionary::getString( manager, definition->shortNameTag ) );
               }
               at.y += FIRECHAIN_ROW_HEIGHT;
            }
         }
      }
   }
   Parent::onRender( sfc, offset, updateRect );
}

// The write twin of read below: eight reserved zero dwords, then GuiActiveArray's write.
//@ 0x004fed78
Persistent::Base::Error GuiFireChainController::write( StreamIO &sio, int version, int user )
{
   Int32 zero = 0;
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   return Parent::write( sio, version, user );
}

// Eight discarded dwords, then GuiActiveArray's read.
//@ 0x004fee38
Persistent::Base::Error GuiFireChainController::read( StreamIO &sio, int version, int user )
{
   Int32 discard;
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   return Parent::read( sio, version, user );
}

//@ 0x004feedc
void GuiFireChainController::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
}

//@ 0x004feee4
void GuiFireChainController::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
}

}  // namespace SimGui
