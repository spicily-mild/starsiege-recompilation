#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssShellControls.h>
#include <grdFile.h>
#include <ssVehicleClass.h>
#include <ssVehicleQuotaRecord.h>
#include <weaponArray.h>
#include <ssHercQuery.h>
#include <simGuiBitmapCtrl.h>
#include <simGuiTextWrap.h>
#include <ssTeamRelation.h>

SSComponent *findRegistryEntryByKey( Int32 key );

namespace SimGui {

class SSSelectionMountQuery : public SimQuery
{
public:
   Int32 mount;
   SimObject *item;
   SimObject *displaced;
};

//@WRITTEN 0x004ea210 GuiCompList::GuiCompList
GuiCompList::GuiCompList()
 : m_components( 5 )
{
   onSelectedCursorTag = IDCUR_HAND;
   m_slotIndex = SlotMount1;
   cellSize.set( 30, 30 );
   m_notifiedObject = 0;
   m_skinPage = false;
   m_availability = 0;
   m_availabilityGate = false;
   m_selectedCode = 0;
}

//@WRITTEN 0x004ea294 GuiCompList::onAdd
bool GuiCompList::onAdd()
{
   fontNameTagDisabled = IDFNT_FONTIS_10_5;
   if( !Parent::onAdd() )
      return false;
   reloadCellFrames( IDPBA_COMP_LIST_PANE );
   return true;
}

//@WRITTEN 0x004ea2c0 GuiCompList::setNotifiedObject
void GuiCompList::setNotifiedObject( SimObject *object )
{
   if( m_notifiedObject )
      clearNotify( m_notifiedObject );
   m_notifiedObject = object;
   if( m_notifiedObject )
      deleteNotify( m_notifiedObject );
}

//@WRITTEN 0x004ea2f4 SimGui::GuiCompList::onRemove
void GuiCompList::onRemove()
{
   releaseSlotIcons();
   if( m_notifiedObject )
      clearNotify( m_notifiedObject );
   m_notifiedObject = 0;
   Parent::onRemove();
}

//@WRITTEN 0x004ea324 SimGui::GuiCompList::onDeleteNotify
void GuiCompList::onDeleteNotify( SimObject *object )
{
   Parent::onDeleteNotify( object );
   if( m_notifiedObject == object )
      m_notifiedObject = 0;
}

// the frame bitmap array of the tag, loaded through the sim's resource manager.
//@WRITTEN 0x004ea348 GuiCompList::reloadCellFrames
void GuiCompList::reloadCellFrames( Int32 tag )
{
   if( !manager )
      return;
   ResourceManager *resources = SimResource::get(manager);
   if( !resources )
      return;
   const char *name = SimTagDictionary::getString(manager, tag);
   m_cellFrames = resources->load( name, true );
   for( Int32 i = 0; i < 3; i++ )
      m_cellFrames->getBitmap(i)->attribute |= BMA_TRANSPARENT;
}

// Every cell's Component is deleted (its four bitmap resources unlocked, last first) and the list emptied.
//@WRITTEN 0x004ea408 GuiCompList::releaseSlotIcons
void GuiCompList::releaseSlotIcons()
{
   for( Int32 i = 0; i < m_components.size(); i++ )
   {
      delete m_components[ i ];
   }
   numCells = 0;
   m_components.clear();
}

// `ret 8`.  Rebuilds the cell list for slot `slot` (0..7 components, 8..13 weapon mounts, 14 the skin page) and selects
// `selectedCode`.
//@WRITTEN 0x004ea500 GuiCompList::populateSlotIconChoices
void GuiCompList::populateSlotIconChoices( Int32 controllerValue, Int32 slot, Int32 selectedCode, const HardPointDefinition *descriptor )
{
   m_fpuSetControlState( 0x0f7f );
   releaseSlotIcons();
   m_controllerValue = controllerValue;
   m_slotIndex = slot;
   m_selectedCode = selectedCode;
   m_hardPoint = descriptor;
   m_skinPage = false;
   UInt32 restriction = ( static_cast<Vehicle *>( m_notifiedObject ) )->getLoadoutRestrictionMode();
   bool depot = root->getContentControl()->getTag() == IDGUI_WAIT_ROOM;
   switch( m_slotIndex )
   {
      case SlotSpecial1: case SlotSpecial2: case SlotSpecial3: case SlotSpecial4: case SlotSpecial5: case SlotSpecial6: case SlotSpecial7: case SlotSpecial8:
      {
         loadPlaceholderSlotBitmaps( 0 );
         UInt32 allowed = getSlotAllowedItemMask( m_slotIndex );
         VectorPtr<SSComponent *> items( g_ssComponentEntries );
         for( Int32 i = 0; i < items.size(); i++ )
         {
            if( depot && !( items[ i ]->techMask & restriction ) )
               continue;
            if( depot && !items[ i ]->allowed )
               continue;
            if( items[ i ]->typeBit & allowed )
               loadPlaceholderSlotBitmaps( items[ i ]->key );
         }
         break;
      }
      case SlotMount1: case SlotMount2: case SlotMount3: case SlotMount4: case SlotMount5: case SlotMount6:
      {
         loadPlaceholderSlotBitmaps( 0 );
         VectorPtr<SSWeaponTypeDefinition *> types( gSsWeaponTypes );
         for( Int32 i = 0; i < types.size(); i++ )
         {
            if( depot && !( types[ i ]->classMask & restriction ) )
               continue;
            if( depot && !types[ i ]->allowed )
               continue;
            loadPlaceholderSlotBitmaps( types[ i ]->weaponId );
         }
         break;
      }
      case SlotSkinPage:
         setSelected( loadNoWeaponLBitmap() );
         break;
   }
   if( selectedCode )
      selectChoiceByIdOrClear( selectedCode );
   else if( m_slotIndex != SlotSkinPage )
      setSelected( 0 );
   resize( position, extent );
   scrollSelectedIntoView();
}

// Selects the cell whose component id is `id`, else clears the selection.
//@WRITTEN 0x004ea70c GuiCompList::selectChoiceByIdOrClear
void GuiCompList::selectChoiceByIdOrClear( Int32 id )
{
   for( Int32 i = 0; i < m_components.size(); i++ )
   {
      if( m_components[ i ]->id == id )
      {
         setSelected( i );
         return;
      }
   }
   setSelected( -1 );
}

// The component types slot `slot` accepts, less the types of what the
// vehicle's other seven slots already carry.
//@WRITTEN 0x004ea744 GuiCompList::getSlotAllowedItemMask
UInt32 GuiCompList::getSlotAllowedItemMask( Int32 slot )
{
   MountPoint *rec = static_cast<Vehicle *>( m_notifiedObject )->mountSlotAt( slot );
   UInt32 mask = rec->desc->allowedComponentTypes;
   for( Int32 i = 0; i < 8; i++ )
   {
      if( i != slot )
      {
         MountPoint *other = static_cast<Vehicle *>( m_notifiedObject )->mountSlotAt( i );
         // mountSlotAt(i) returns 0 past the vehicle's mount count (a flyer has under 8): memstar InvalidParentPartCrashCatcher, 1.003 0x4ea7aa.
         if( other && other->code )
#line 192
         {
            SSComponent *comp = findRegistryEntryByKey( other->code );
            // Stable build: no registry entry for the code (invalid damage part for an internal mount, e.g. a flyer in the
            // vehicle lab) leaves the mask alone (memstar ExeFixes.cpp:1013-1044, InvalidParentPartCrashCatcher/InvalidPartFixFix).
            if( !comp )
               continue;
#line 194
            mask &= ~comp->typeBit;
            if( comp->typeBit & 0x10000 )
               mask &= ~0x40000;
            if( comp->typeBit & 0x40000 )
               mask &= ~0x10000;
         }
      }
   }
   return mask;
}

// How many of `item` the depot can still offer for this cell: the availability record's count (one more for the
// item already selected when the record is not gated), else 0 when the controller's value is below the item's tech level, else -1.
//@WRITTEN 0x004ea7ec GuiCompList::getSlotIconIndex
Int32 GuiCompList::getSlotIconIndex( const SSComponent *item )
{
   if( m_availability )
   {
      Int32 count = m_availability->m_componentQuota[ item->key ];
      if( !m_availabilityGate && item->key == m_selectedCode )
         count++;
      return count;
   }
   else
   {
      if( m_controllerValue && m_controllerValue < item->maxAgg )
         return 0;
      else
         return -1;
   }
}

//@WRITTEN 0x004ea838 GuiCompList::getSlotBitmapIndex
Int32 GuiCompList::getSlotBitmapIndex( const SSWeaponTypeDefinition *type )
{
   if( m_availability )
   {
      Int32 count = m_availability->m_weaponQuota[ type->weaponId ];
      if( !m_availabilityGate && type->weaponId == m_selectedCode )
         count++;
      return count;
   }
   else
   {
      if( m_controllerValue && m_controllerValue < type->techLevel )
         return 0;
      else
         return -1;
   }
}

//@WRITTEN 0x004ea880 GuiCompList::moveComponentQuota
bool GuiCompList::moveComponentQuota( Int32 newId, Int32 oldId )
{
   if( newId == oldId )
      return false;
   bool changed = false;
   if( newId )
   {
      --m_availability->m_componentQuota[newId];                       // the decrement and the zero test are separate reads
      if( m_availability->m_componentQuota[newId] == 0 )
         changed = true;
   }
   if( oldId )
   {
      if( m_availability->m_componentQuota[oldId] == 0 )
         changed = true;
      ++m_availability->m_componentQuota[oldId];
   }
   return changed;
}

//@WRITTEN 0x004ea8d4 GuiCompList::moveWeaponQuota
bool GuiCompList::moveWeaponQuota( Int32 newId, Int32 oldId )
{
   if( newId == oldId )
      return false;
   bool changed = false;
   if( newId )
   {
      --m_availability->m_weaponQuota[newId];                       // the decrement and the zero test are separate reads
      if( m_availability->m_weaponQuota[newId] == 0 )
         changed = true;
   }
   if( oldId )
   {
      if( m_availability->m_weaponQuota[oldId] == 0 )
         changed = true;
      ++m_availability->m_weaponQuota[oldId];
   }
   return changed;
}

// The skin page's cells: the placeholder first, then one per skin bitmap `skins\<def tag>_*.bmp` that is 8 bit and no
// larger than the placeholder.  Returns the index of the cell whose file is the shape's current skin texture (0 when none).
//@WRITTEN 0x004ea91c GuiCompList::loadNoWeaponLBitmap
Int32 GuiCompList::loadNoWeaponLBitmap()
{
   m_skinPage = true;
   Int32 current = 0;
   Component *cell = new Component;
   SSTargetQueryReply query;
   query.type = SS_QUERY_TARGET;
   query.teamMask = 0;
   query.definitionBase = 0;
   query.displayText = 0;
   m_notifiedObject->processQuery( &query );
   ESShapeInstance *shape = static_cast<ESShapeInstance *>( query.shapeInstance );
   char baseName[ 256 ];
   char activeName[ 256 ];
   shape->shapeCopyBaseWildcardTextureName( baseName );
   shape->shapeCopyWildcardTextureName( activeName );
   cell->smallIcon = SimResource::loadByName( manager, baseName, true );
   if( !bool( cell->smallIcon ) )
      cell->smallIcon = SimResource::loadByName( manager, "no_weapon_l.bmp", true );
   cell->largeIcon = SimResource::loadByName( manager, baseName, true );
   if( !bool( cell->largeIcon ) )
      cell->largeIcon = SimResource::loadByName( manager, "no_weapon_l.bmp", true );
   GFXBitmap *placeholder = cell->smallIcon;
   Vector<Component *> *cells = &m_components;
   cells->increment();
   cells->last() = cell;

   WIN32_FIND_DATA find;
   char pattern[ 128 ];
   sprintf( pattern, "skins\\%s_*.bmp", static_cast<Vehicle *>( m_notifiedObject )->vehicleDefinition->tag );
   HANDLE search = FindFirstFile( pattern, &find );
   if( search != INVALID_HANDLE_VALUE )
   {
      do
      {
         char path[ 256 ];
         sprintf( path, "skins\\%s", find.cFileName );
         Resource<GFXBitmap> skin( SimResource::loadByName( manager, path, true ) );
         if( bool( skin ) && skin->bitDepth == 8 && placeholder->width >= skin->width && placeholder->height >= skin->height )
         {
            skin->paletteIndex = 8;
            Component *skinCell = new Component;
            skinCell->secondLabel = stringTable.insert( find.cFileName, true );
            skinCell->smallIcon = skin;
            skinCell->largeIcon = skin;
            if( stricmp( activeName, path ) == 0 )
               current = m_components.size();
            Vector<Component *> *skinCells = &m_components;
            skinCells->increment();
            skinCells->last() = skinCell;
         }
      } while( FindNextFile( search, &find ) );
   }
   setCellCount( m_components.size() );
   return current;
}

// Builds the cell for item `code` (0 = the slot's "empty" placeholder) and appends it: the item's icon file names,
// labels and numbers come from the component registry (slots 0..7) or the weapon table (8..13); a cell is made only when the
// availability test passes.  The list's cell count and extent follow (the inline setCellCount).
//@WRITTEN 0x004eadd8 GuiCompList::loadPlaceholderSlotBitmaps
void GuiCompList::loadPlaceholderSlotBitmaps( Int32 code )
{
   const char *smallA = 0;
   const char *smallB = 0;
   const char *largeA = 0;
   const char *largeB = 0;
   Int32 tag1 = 0;
   Int32 tag2 = 0;
   bool found = false;
   bool oversize = false;
   Int32 techLevel = 0;
   Int32 classMask = TechCommon;
   Int32 sizeClass = 0;
   Int32 optionalInfo = 0;
   float combatValue = 0.0f;
   float mass = 0.0f;

   switch( m_slotIndex )
   {
      case SlotSpecial1: case SlotSpecial2: case SlotSpecial3: case SlotSpecial4: case SlotSpecial5: case SlotSpecial6: case SlotSpecial7: case SlotSpecial8:
      {
      if( code == 0 )
      {
         MountPoint *slot = static_cast<Vehicle *>( m_notifiedObject )->mountSlotAt( m_slotIndex );
         switch( slot->desc->allowedComponentTypes )
         {
            case CompTypeReactor:
               smallA = "no_reactor_s.bmp";
               largeA = "no_reactor_l.bmp";
               break;
            case CompTypeEngine:
               smallA = "no_engine_s.bmp";
               largeA = "no_engine_l.bmp";
               break;
            case CompTypeComputer:
               smallA = "no_computer_s.bmp";
               largeA = "no_computer_l.bmp";
               break;
            case CompTypeArmor:
               smallA = "no_armor_s.bmp";
               largeA = "no_armor_l.bmp";
               break;
            case CompTypeShield:
               smallA = "no_component_s.bmp";
               largeA = "no_component_l.bmp";
               break;
            default:
               smallA = "no_special_s.bmp";
               largeA = "no_special_l.bmp";
               break;
         }
         found = true;
         tag1 = IDSTR_NONE;
         tag2 = IDSTR_NONE;
         smallB = 0;
         largeB = 0;
         techLevel = 0;
         combatValue = 0;
         mass = 0;
         classMask = TechCommon;
         sizeClass = 0;
      }
      else
      {
         SSComponent *item = findRegistryEntryByKey( code );
         if( item && getSlotIconIndex( item ) )
         {
            found = true;
            tag1 = item->firstLabelTag;
            tag2 = item->secondLabelTag;
            smallA = item->smallIconA;
            smallB = item->smallIconB;
            largeA = item->largeIconA;
            largeB = item->largeIconB;
            techLevel = item->maxAgg;
            combatValue = item->flatSum;
            classMask = item->techMask;
            sizeClass = item->sizeCode;
            optionalInfo = item->optionalInfo;
            mass = item->scaleFlag ? item->scaledSum * static_cast<Vehicle *>( m_notifiedObject )->vehicleDefinition->maxMass
                                      : item->scaledSum;
            if( static_cast<Vehicle *>( m_notifiedObject )->mountSlotAt( m_slotIndex )->desc->sizeClass < item->sizeCode )
               oversize = true;
         }
      }
      break;
      }
      case SlotMount1: case SlotMount2: case SlotMount3: case SlotMount4: case SlotMount5: case SlotMount6:
      {
      if( code == 0 )
      {
         found = true;
         tag1 = IDSTR_NONE;
         tag2 = IDSTR_NONE;
         smallA = "no_weapon_s.bmp";
         smallB = 0;
         largeA = "no_weapon_l.bmp";
         largeB = 0;
         techLevel = 0;
         combatValue = 0;
         mass = 0;
         classMask = TechCommon;
         sizeClass = 0;
      }
      else
      {
         SSWeaponTypeDefinition *weapon = findGlobalTypeById( code );
         if( weapon && getSlotBitmapIndex( weapon ) &&
             ( weapon->weaponId >= 100 || weapon->weaponId == m_hardPoint->special ) &&
             ( m_hardPoint->restAngleKind == 4 || weapon->modelName[ 0 ] ) )
         {
            found = true;
            tag1 = weapon->shortNameTag;
            tag2 = weapon->longNameTag;
            smallA = weapon->smallBmp;
            smallB = weapon->smallDisabledBmp;
            largeA = weapon->largeBmp;
            largeB = weapon->largeDisabledBmp;
            techLevel = weapon->techLevel;
            combatValue = weapon->combatValue;
            mass = weapon->mass;
            optionalInfo = weapon->optionalInfo;
            classMask = weapon->classMask;
            sizeClass = weapon->sizeClass;
            if( m_hardPoint->sizeClass < weapon->sizeClass )
               oversize = true;
         }
      }
      break;
      }
   }

   if( found )
   {
      Component *cell = new Component;
      cell->id = code;
      cell->techLevel = techLevel;
      cell->combatValue = combatValue;
      cell->mass = mass;
      cell->classMask = classMask;
      cell->sizeClass = sizeClass;
      cell->optionalInfo = optionalInfo;
      if( smallA && *smallA )
         cell->smallIcon = SimResource::loadByName( manager, smallA, true );
      if( smallB && *smallB )
         cell->smallIconB = SimResource::loadByName( manager, smallB, true );
      if( largeA && *largeA )
         cell->largeIcon = SimResource::loadByName( manager, largeA, true );
      if( largeB && *largeB )
         cell->largeIconB = SimResource::loadByName( manager, largeB, true );
      if( bool( cell->largeIcon ) )
         cell->largeIcon->attribute |= BMA_TRANSPARENT;
      if( bool( cell->largeIconB ) )
         cell->largeIconB->attribute |= BMA_TRANSPARENT;
      if( tag1 )
      {
         StringTableEntry text = SimTagDictionary::getString( tag1 );
         if( text )
            cell->firstLabel = stringTable.insert( text, true );
      }
      if( tag2 )
      {
         StringTableEntry text = SimTagDictionary::getString( tag2 );
         if( text )
            cell->secondLabel = stringTable.insert( text, true );
      }
      cell->oversize = oversize;
      Vector<Component *> *cells = &m_components;
      cells->increment();
      cells->last() = cell;
   }
   setCellCount( m_components.size() );
}

//@WRITTEN 0x004eb4a4 GuiCompList::selectedChoiceIdOrZero
Int32 GuiCompList::selectedChoiceIdOrZero()
{
   if( selected < 0 || selected >= m_components.size() )
      return 0;
   return m_components[selected]->id;
}

//@WRITTEN 0x004eb4c8 GuiCompList::drawCell
void GuiCompList::drawCell( GFXSurface *sfc, Int32 idx, Point2I pos )
{
   Point2I iconAt( pos.x + 2, pos.y + 1 );
   if( m_skinPage )
   {
      Point2I size( cellSize.x - 3, cellSize.y - 3 );
      if( m_components[idx]->oversize )
      {
         if( bool(m_components[idx]->smallIconB) )
            sfc->drawBitmap2d( m_components[idx]->smallIconB, &iconAt, &size, GFX_FLIP_NONE );
      }
      else
      {
         if( bool(m_components[idx]->smallIcon) )
            sfc->drawBitmap2d( m_components[idx]->smallIcon, &iconAt, &size, GFX_FLIP_NONE );
      }
   }
   else
   {
      if( m_components[idx]->oversize )
      {
         if( bool(m_components[idx]->smallIconB) )
            sfc->drawBitmap2d( m_components[idx]->smallIconB, &iconAt, GFX_FLIP_NONE );
      }
      else
      {
         if( bool(m_components[idx]->smallIcon) )
            sfc->drawBitmap2d( m_components[idx]->smallIcon, &iconAt, GFX_FLIP_NONE );
      }
   }
   bool oversize = m_components[idx]->oversize;
   RectI frame( pos.x + 1, pos.y, pos.x + cellSize.x - 3, pos.y + cellSize.y - 2 );
   Int32 color = idx == selected ? 0xec : ( oversize ? 0xf3 : 0xee );
   sfc->drawRect2d( &frame, color );
   Point2I top( pos.x, pos.y + 3 );
   Point2I bottom( pos.x, pos.y + cellSize.y - 3 );
   sfc->drawLine2d( &top, &bottom, color );
   top.x = bottom.x = pos.x + cellSize.x - 2;
   sfc->drawLine2d( &top, &bottom, color );
   GFXBitmap *corner;
   if( idx == selected )
      corner = m_cellFrames->getBitmap( 2 );
   else
      corner = m_cellFrames->getBitmap( oversize ? 0 : 1 );
   sfc->drawBitmap2d( corner, &pos, GFX_FLIP_NONE );
   Point2I at( pos.x + cellSize.x - 1 - corner->width, pos.y );
   sfc->drawBitmap2d( corner, &at, GFX_FLIP_X );
   at.set( pos.x, pos.y + cellSize.y - 1 - corner->height );
   sfc->drawBitmap2d( corner, &at, GFX_FLIP_Y );
   at.x = pos.x + cellSize.x - 1 - corner->width;
   sfc->drawBitmap2d( corner, &at, GFX_FLIP_XY );
   const char *label = m_components[idx]->firstLabel;
   Resource<GFXFont> &fontRes = oversize ? hFontDisabled : hFont;
   GFXFont *font = fontRes;
   if( label && *label && font )
   {
      Point2I textAt( pos.x + ((cellSize.x - font->getStrWidth(label)) >> 1), pos.y + cellSize.y - font->getHeight() - textVPosDelta );
      sfc->drawText_p( font, &textAt, label );
   }
   if( m_availability && idx > 0 )
   {
      Int32 key = m_components[idx]->id;
      Int32 count = -1;
      // The consecutive case labels fold into the original range tests (slots 0-7 components, 8-13 weapons).
      switch( m_slotIndex )
      {
         case SlotSpecial1: case SlotSpecial2: case SlotSpecial3: case SlotSpecial4: case SlotSpecial5: case SlotSpecial6: case SlotSpecial7: case SlotSpecial8:
            count = getSlotIconIndex( findRegistryEntryByKey(key) );
            break;
         case SlotMount1: case SlotMount2: case SlotMount3: case SlotMount4: case SlotMount5: case SlotMount6:
            count = getSlotBitmapIndex( findGlobalTypeById(key) );
            break;
      }
      if( count > 0 )
      {
         char buf[10];
         sprintf( buf, "%d", count );
         Point2I countAt( pos.x + cellSize.x - 6 - font->getStrWidth(buf), pos.y );
         sfc->drawText_p( font, &countAt, buf );
      }
   }
}

//@WRITTEN 0x004ebb2c SimGui::GuiCompList::write
Persistent::Base::Error GuiCompList::write( StreamIO &sio, int version, int user )
{
   sio.write( sizeof( cellSize ), &cellSize );
   return Parent::write( sio, version, user );
}

//@WRITTEN 0x004ebb64 SimGui::GuiCompList::read
Persistent::Base::Error GuiCompList::read( StreamIO &sio, int version, int user )
{
   sio.read( sizeof( cellSize ), &cellSize );
   return Parent::read( sio, version, user );
}

//@WRITTEN 0x004ebb9c SimGui::GuiCompList::inspectWrite
void GuiCompList::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_ENUMERATE_LIST, cellSize );
   insp->write( IDITG_SBAR_DYNAMIC, m_availabilityGate );
}

//@WRITTEN 0x004ebc00 SimGui::GuiCompList::inspectRead
void GuiCompList::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   insp->read( IDITG_ENUMERATE_LIST, cellSize );
   insp->read( IDITG_SBAR_DYNAMIC, m_availabilityGate );
}

//@WRITTEN 0x004ebc60 SimGui::GuiCompList::setSelected
void GuiCompList::setSelected( Int32 index )
{
   Parent::setSelected( index );
   bool oldIsComponent = false;
   SSComponent *oldComponent = 0;
   SSWeaponTypeDefinition *oldWeapon = 0;
   if( selected < 0 )
   {
      switch( m_slotIndex )
      {
         case SlotSpecial1: case SlotSpecial2: case SlotSpecial3: case SlotSpecial4: case SlotSpecial5: case SlotSpecial6: case SlotSpecial7: case SlotSpecial8:
            oldIsComponent = true;
            {
               MountPoint *slot = static_cast<Vehicle *>( m_notifiedObject )->mountSlotAt( m_slotIndex );
               oldComponent = findRegistryEntryByKey( slot->code );
            }
            break;
         case SlotMount1: case SlotMount2: case SlotMount3: case SlotMount4: case SlotMount5: case SlotMount6:
            oldIsComponent = false;
            {
               WeaponArray *weapons = static_cast<Vehicle *>( m_notifiedObject )->weaponArray;
               Weapon *mounted = weapons->mountedItem( m_slotIndex - SlotMount1 );
               oldWeapon = mounted->typeDefinition;
            }
            break;
         case SlotSkinPage:
            Parent::setSelected( 0 );
            break;
      }
   }
   bool oversize = false;
   if( selected != -1 )
      oversize = m_components[ selected ]->oversize;
   Control *content = root->getContentControl();
   BitmapCtrl *preview = dynamic_cast<BitmapCtrl *>( content->findControlWithTag( IDVCZ_COMP_DISPLAY ) );
   if( preview )
   {
      if( selected != -1 )
      {
         if( oversize )
         {
            if( bool( m_components[ selected ]->largeIconB ) )
               preview->setBitmap( m_components[ selected ]->largeIconB );
         }
         else
         {
            if( bool( m_components[ selected ]->largeIcon ) )
            {
               preview->setBitmap( m_components[ selected ]->largeIcon );
               preview->setTransparent( m_slotIndex != SlotSkinPage );
            }
         }
      }
      else
      {
         if( oldIsComponent )
         {
            if( oldComponent->largeIconA && *oldComponent->largeIconA )
               preview->setBitmap( SimResource::loadByName( manager, oldComponent->largeIconA, true ) );
         }
         else
         {
            if( oldWeapon->largeBmp && *oldWeapon->largeBmp )
               preview->setBitmap( SimResource::loadByName( manager, oldWeapon->largeBmp, true ) );
         }
         preview->setTransparent( true );
      }
   }
   ActiveCtrl *accept = dynamic_cast<ActiveCtrl *>( content->findControlWithTag( IDVCZ_COMP_INSTALL ) );
   if( preview )
      accept->active = !oversize;
   TextWrap *name = dynamic_cast<TextWrap *>( content->findControlWithTag( IDVCZ_COMP_TD_NAME ) );
   if( selected != -1 )
   {
      const char *label = m_components[ selected ]->secondLabel;
      if( name )
      {
         name->setText( label ? label : SimTagDictionary::getString( manager, IDSTR_DEFAULT ) );
         name->enable( !oversize );
      }
   }
   else
   {
      if( oldIsComponent )
         name->setText( SimTagDictionary::getString( manager, oldComponent->secondLabelTag ) );
      else
         name->setText( SimTagDictionary::getString( manager, oldWeapon->longNameTag ) );
      name->enable( true );
   }
   GuiStatusDisp *stat;
   bool showStats = m_slotIndex != SlotSkinPage && ( selected == -1 || m_components[ selected ]->id != 0 );
   stat = dynamic_cast<GuiStatusDisp *>( content->findControlWithTag( IDVCZ_COMP_TD_TECH_LEVEL ) );
   if( stat )
   {
      if( selected != -1 )
         stat->setStatBarValueImmediate( 0, m_components[ selected ]->techLevel );
      else if( oldIsComponent )
         stat->setStatBarValueImmediate( 0, oldComponent->maxAgg );
      else
         stat->setStatBarValueImmediate( 0, oldWeapon->techLevel );
      stat->setEnabled( !oversize ); stat->setUpdate(); stat->setShown( showStats ); stat->setUpdate();
   }
   stat = dynamic_cast<GuiStatusDisp *>( content->findControlWithTag( IDVCZ_COMP_TD_MASS ) );
   if( stat )
   {
      if( selected != -1 )
         stat->setStatBarValue( 0, m_components[ selected ]->mass );
      else if( oldIsComponent )
         stat->setStatBarValue( 0, oldComponent->scaledSum );
      else
         stat->setStatBarValue( 0, oldWeapon->mass );
      stat->setEnabled( !oversize ); stat->setUpdate(); stat->setShown( showStats ); stat->setUpdate();
   }
   stat = dynamic_cast<GuiStatusDisp *>( content->findControlWithTag( IDVCZ_COMP_TD_COMBATVALUE ) );
   if( stat )
   {
      if( selected != -1 )
         stat->setStatBarValueImmediate( 0, (Int32)m_components[ selected ]->combatValue );
      else if( oldIsComponent )
         stat->setStatBarValue( 0, oldComponent->flatSum );
      else
         stat->setStatBarValue( 0, oldWeapon->combatValue );
      stat->setEnabled( !oversize ); stat->setUpdate(); stat->setShown( showStats ); stat->setUpdate();
   }
   SimpleText *label = dynamic_cast<SimpleText *>( content->findControlWithTag( IDVCZ_TD_TECHBASE ) );
   if( label )
   {
      label->setVisible( showStats );
      if( showStats )
      {
         Int32 mask;
         if( selected != -1 )
            mask = m_components[ selected ]->classMask;
         else if( oldIsComponent )
            mask = oldComponent->techMask;
         else
            mask = oldWeapon->classMask;
         label->setFont( oversize ? IDFNT_LUCIDA_8_5 : IDFNT_LUCIDA_8_3 );
         switch( mask )
         {
            case TechCybrid: label->setText( SimTagDictionary::getString( IDSTR_CYBRID ) ); break;
            case TechHuman: label->setText( SimTagDictionary::getString( IDSTR_HUMAN ) ); break;
            case TechAdvanced: label->setText( SimTagDictionary::getString( IDSTR_ADVANCED ) ); break;
            case TechCommon: label->setText( SimTagDictionary::getString( IDSTR_COMMON ) ); break;
         }
      }
   }
   label = dynamic_cast<SimpleText *>( content->findControlWithTag( IDVCZ_TD_TECHBASE_LBL ) );
   if( label )
   {
      label->setFont( oversize ? IDFNT_LUCIDA_8_5 : IDFNT_LUCIDA_8_3 );
      label->setVisible( showStats );
   }
   label = dynamic_cast<SimpleText *>( content->findControlWithTag( IDVCZ_TD_MOUNTSIZE ) );
   if( label )
   {
      label->setVisible( showStats );
      if( showStats )
      {
         Int32 value;
         if( selected != -1 )
            value = m_components[ selected ]->sizeClass;
         else if( oldIsComponent )
            value = oldComponent->sizeCode;
         else
            value = oldWeapon->sizeClass;
         label->setFont( oversize ? IDFNT_LUCIDA_8_5 : IDFNT_LUCIDA_8_3 );
         switch( value )
         {
            case MountSmall: label->setText( SimTagDictionary::getString( IDSTR_SMALL ) ); break;
            case MountMedium: label->setText( SimTagDictionary::getString( IDSTR_MEDIUM ) ); break;
            case MountLarge: label->setText( SimTagDictionary::getString( IDSTR_LARGE ) ); break;
            case MountXLarge: label->setText( SimTagDictionary::getString( IDSTR_XLARGE ) ); break;
         }
      }
   }
   label = dynamic_cast<SimpleText *>( content->findControlWithTag( IDVCZ_TD_MOUNTSIZE_LBL ) );
   if( label )
   {
      label->setFont( oversize ? IDFNT_LUCIDA_8_5 : IDFNT_LUCIDA_8_3 );
      label->setVisible( showStats );
   }
   GuiTextFormat *extra = dynamic_cast<GuiTextFormat *>( content->findControlWithTag( IDVCZ_TD_RICH_MORE_INFO ) );
   if( extra )
   {
      extra->setVisible( showStats );
      if( showStats )
      {
         const char *text;
         if( selected != -1 )
            text = SimTagDictionary::getString( m_components[ selected ]->optionalInfo );
         else if( oldIsComponent )
            text = SimTagDictionary::getString( oldComponent->optionalInfo );
         else
            text = SimTagDictionary::getString( oldWeapon->optionalInfo );
         extra->setVisible( text != 0 );
         if( text )
         {
            extra->setFont( 0, oversize ? IDFNT_LUCIDA_8_5 : IDFNT_LUCIDA_8_3 );
            extra->formatControlString( text, extra->getExtent().x, false, true );
         }
      }
   }
   if( selected != -1 )
   {
      switch( m_slotIndex )
      {
         case SlotSpecial1: case SlotSpecial2: case SlotSpecial3: case SlotSpecial4: case SlotSpecial5: case SlotSpecial6: case SlotSpecial7: case SlotSpecial8:
            if( m_notifiedObject )
            {
               Int32 id = selectedChoiceIdOrZero();
               if( oversize ) id = 0;
               if( m_availability && m_availabilityGate )
               {
                  static_cast<Vehicle *>( m_notifiedObject )->setLoadoutSlotItem( m_slotIndex, id );
                  bool moved = false;
                  moved = moveComponentQuota( id, m_selectedCode );
                  if( moved )
                  {
                     Int32 oldCode = m_selectedCode;
                     populateSlotIconChoices( m_controllerValue, m_slotIndex, id, m_hardPoint );
                     m_selectedCode = oldCode;
                  }
               }
               else
                  static_cast<Vehicle *>( m_notifiedObject )->setLoadoutSlotItem( m_slotIndex, id );
            }
            break;
         case SlotMount1: case SlotMount2: case SlotMount3: case SlotMount4: case SlotMount5: case SlotMount6:
         {
            SSSelectionMountQuery query;
            query.type = SS_QUERY_WEAPON_ARRAY;
            query.mount = m_slotIndex - SlotMount1;
            Int32 id = selectedChoiceIdOrZero();
            if( oversize ) id = 0;
            if( m_notifiedObject )
            {
               query.item = id ? new Weapon( id ) : 0;
               query.displaced = 0;
               if( query.item ) manager->addObject( query.item );
               m_notifiedObject->processQuery( &query );
               if( query.displaced ) manager->deleteObject( query.displaced );
               if( m_availability && m_availabilityGate )
               {
                  bool moved = false;
                  moved = moveWeaponQuota( id, m_selectedCode );
                  if( moved )
                  {
                     Int32 oldCode = m_selectedCode;
                     populateSlotIconChoices( m_controllerValue, m_slotIndex, id, m_hardPoint );
                     m_selectedCode = oldCode;
                  }
               }
            }
            break;
         }
         case SlotSkinPage:
         {
            SSTargetQueryReply query;
            query.type = SS_QUERY_TARGET;
            query.teamMask = 0;
            query.definitionBase = 0;
            query.displayText = 0;
            if( m_notifiedObject ) m_notifiedObject->processQuery( &query );
            ESShapeInstance *shape = static_cast<ESShapeInstance *>( query.shapeInstance );
            const char *skin = m_components[ selected ]->secondLabel;
            if( skin )
            {
               char path[ 256 ];
               sprintf( path, "skins\\%s", skin );
               shape->loadSkinMaterials( path, SimResource::get( manager ) );
            }
            else
            {
               shape->loadSkinMaterials( 0, SimResource::get( manager ) );
               shape->selectSkinMaterialsRecursive();
               Vehicle *vehicle = static_cast<Vehicle *>( m_notifiedObject );
               delete [] static_cast<char *>( vehicle->skinName );
               vehicle->skinName = 0;
            }
            break;
         }
      }
      name = dynamic_cast<TextWrap *>( content->findControlWithTag( IDVCZ_COMP_ERROR ) );
      if( name )
      {
         if( oversize ) name->setText( SimTagDictionary::getString( manager,
            m_controllerValue && m_components[ selected ]->techLevel > m_controllerValue ? IDSTR_ERR_EXCEED_TECH : IDSTR_ERR_EXCEED_HP ) );
         else name->setText( "" );
      }
      GuiVehCustController *controller = dynamic_cast<GuiVehCustController *>( content->findControlWithTag( IDVCZ_CONTROLLER ) );
      if( controller ) controller->updateVehicleStatsDisplay();
   }
}


} // namespace SimGui
