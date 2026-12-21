//
// ssInputBindList.cpp -- the key-binding list of the input-configuration screen:
// the event text helpers and the binding-list control's callees.  Split from ssInputConfigDelegate.cpp: the key-name table and
// the text buffers are this module's data, not the delegate's.
//
#include <grdFile.h>
#include "ssActionCoordinator.h"
#include "simConsolePlugin.h"
#include "simInputPlugin.h"
#include "ssInputBindList.h"
#include "ssGuiScrollWrappers.h"

namespace SimGui
{

static char g_inputModifierText[ 80 ];

static char g_inputEntryText[ 256 ];

struct InputKeyName
{
   const char *name;
   Int32       tag;
};
// The list's columns by their header (m_columns[ n ].index and the sort column).
enum InputBindColumn { BindColAction = 0, BindColDevice, BindColBinding, BindColAdvanced };

static Int32 g_actionSortColumn = 0;
static bool g_actionSortInc = true;

static InputKeyName g_inputKeyNames[ 222 ] =
{
   {0,0}, {0,IDADN_DIK_ESCAPE}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,IDADN_DIK_BACK}, {0,IDADN_DIK_TAB}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,IDADN_DIK_RETURN}, {0,IDADN_DIK_LCONTROL},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,IDADN_DIK_APOSTROPHE}, {0,0},
   {0,IDADN_DIK_LSHIFT}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,IDADN_DIK_COMMA}, {0,IDADN_DIK_PERIOD}, {0,0},
   {0,IDADN_DIK_RSHIFT}, {0,IDADN_DIK_MULTIPLY}, {0,IDADN_DIK_LMENU}, {0,IDADN_DIK_SPACE}, {0,IDADN_DIK_CAPITAL}, {0,IDADN_DIK_F1},
   {0,IDADN_DIK_F2}, {0,IDADN_DIK_F3}, {0,IDADN_DIK_F4}, {0,IDADN_DIK_F5}, {0,IDADN_DIK_F6}, {0,IDADN_DIK_F7},
   {0,IDADN_DIK_F8}, {0,IDADN_DIK_F9}, {0,IDADN_DIK_F10}, {0,IDADN_DIK_NUMLOCK}, {0,IDADN_DIK_SCROLL}, {0,IDADN_DIK_NUMPAD7},
   {0,IDADN_DIK_NUMPAD8}, {0,IDADN_DIK_NUMPAD9}, {0,IDADN_DIK_SUBTRACT}, {0,IDADN_DIK_NUMPAD4}, {0,IDADN_DIK_NUMPAD5}, {0,IDADN_DIK_NUMPAD6},
   {0,IDADN_DIK_ADD}, {0,IDADN_DIK_NUMPAD1}, {0,IDADN_DIK_NUMPAD2}, {0,IDADN_DIK_NUMPAD3}, {0,IDADN_DIK_NUMPAD0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,IDADN_DIK_F11}, {0,IDADN_DIK_F12}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,IDADN_DIK_F13}, {0,IDADN_DIK_F14},
   {0,IDADN_DIK_F15}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,IDADN_DIK_NUMPADEQUALS}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,IDADN_DIK_STOP},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,IDADN_DIK_NUMPADENTER}, {0,IDADN_DIK_RCONTROL}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,IDADN_DIK_NUMPADCOMMA},
   {0,0}, {0,IDADN_DIK_DIVIDE}, {0,0}, {0,IDADN_DIK_SYSRQ}, {0,IDADN_DIK_RMENU}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,IDADN_DIK_HOME}, {0,IDADN_DIK_UP}, {0,IDADN_DIK_PRIOR}, {0,0}, {0,IDADN_DIK_LEFT},
   {0,0}, {0,IDADN_DIK_RIGHT}, {0,0}, {0,IDADN_DIK_END}, {0,IDADN_DIK_DOWN}, {0,IDADN_DIK_NEXT},
   {0,IDADN_DIK_INSERT}, {0,IDADN_DIK_DELETE}, {0,0}, {0,0}, {0,0}, {0,0},
   {0,0}, {0,0}, {0,0}, {0,IDADN_DIK_LWIN}, {0,IDADN_DIK_RWIN}, {0,IDADN_DIK_APPS},
};

// m_qsort's comparator for the binding rows: a row that is the break half of a make/break pair goes last; the
// rest by the sort column's key, ties by the other keys in turn; the direction reverses the sense.
//@ 0x0050655c
static int __cdecl compareActionRows( const void *a, const void *b )
{
   const InputBinding *left = (const InputBinding *) a;
   const InputBinding *right = (const InputBinding *) b;
   bool leftHidden = left->extraDataA && left->event.action == SI_BREAK;
   bool rightHidden = right->extraDataA && right->event.action == SI_BREAK;
   if( leftHidden && rightHidden )
      return 0;
   if( leftHidden )
      return 1;
   if( rightHidden )
      return -1;
   bool equal = false;
   bool less = true;
   switch( g_actionSortColumn )
   {
      case BindColAction:
      {
         int order = stricmp( (const char *) left->extraDataB, (const char *) right->extraDataB );
         if( order == 0 )
            equal = true;
         else
            less = order < 0;
         break;
      }
      case BindColDevice:
         if( left->event.deviceType == right->event.deviceType )
         {
            if( left->event.deviceInst == right->event.deviceInst )
               equal = true;
            else
               less = left->event.deviceInst < right->event.deviceInst;
         }
         else
            less = left->event.deviceType < right->event.deviceType;
         break;
      case BindColBinding:
      case BindColAdvanced:
         if( left->event.objType == right->event.objType )
         {
            if( left->event.modifier == right->event.modifier )
            {
               if( left->event.objInst == right->event.objInst )
               {
                  if( left->event.action == right->event.action )
                     equal = true;
                  else
                     less = left->event.action < right->event.action;
               }
               else
               {
                  if( left->event.deviceType == SI_KEYBOARD && right->event.deviceType == SI_KEYBOARD )
                  {
                     if( g_inputKeyNames[ left->event.objInst ].name || g_inputKeyNames[ right->event.objInst ].name )
                     {
                        if( g_inputKeyNames[ left->event.objInst ].name && g_inputKeyNames[ right->event.objInst ].name )
                           less = strcmp( g_inputKeyNames[ left->event.objInst ].name, g_inputKeyNames[ right->event.objInst ].name ) < 0;
                        else
                           less = g_inputKeyNames[ left->event.objInst ].name == 0;
                     }
                     else if( !DIKCodeList[ left->event.objInst ].lower || !DIKCodeList[ right->event.objInst ].lower )
                        less = left->event.objInst < right->event.objInst;
                     else
                        less = DIKCodeList[ left->event.objInst ].lower < DIKCodeList[ right->event.objInst ].lower;
                  }
                  else
                     less = left->event.objInst < right->event.objInst;
               }
            }
            else
               less = left->event.modifier < right->event.modifier;
         }
         else
            less = left->event.objType < right->event.objType;
         break;
   }
   if( equal )
   {
      int order = stricmp( (const char *) left->extraDataB, (const char *) right->extraDataB );
      equal = order == 0;
      less = order < 0;
   }
   if( equal )
   {
      if( left->event.deviceType == right->event.deviceType )
      {
         if( left->event.deviceInst == right->event.deviceInst )
            equal = true;
         else
            less = left->event.deviceInst < right->event.deviceInst;
      }
      else
         less = left->event.deviceType < right->event.deviceType;
   }
   if( equal )
   {
      if( left->event.objType == right->event.objType )
      {
         if( left->event.modifier == right->event.modifier )
         {
            if( left->event.objInst == right->event.objInst )
               less = left->event.action <= right->event.action;
            else
            {
               if( left->event.deviceType == SI_KEYBOARD && right->event.deviceType == SI_KEYBOARD )
               {
                  if( g_inputKeyNames[ left->event.objInst ].name || g_inputKeyNames[ right->event.objInst ].name )
                  {
                     if( g_inputKeyNames[ left->event.objInst ].name && g_inputKeyNames[ right->event.objInst ].name )
                        less = strcmp( g_inputKeyNames[ left->event.objInst ].name, g_inputKeyNames[ right->event.objInst ].name ) < 0;
                     else
                        less = g_inputKeyNames[ left->event.objInst ].name == 0;
                  }
                  else if( !DIKCodeList[ left->event.objInst ].lower || !DIKCodeList[ right->event.objInst ].lower )
                     less = left->event.objInst < right->event.objInst;
                  else
                     less = DIKCodeList[ left->event.objInst ].lower < DIKCodeList[ right->event.objInst ].lower;
               }
               else
                  less = left->event.objInst < right->event.objInst;
            }
         }
         else
            less = left->event.modifier < right->event.modifier;
      }
      else
         less = left->event.objType < right->event.objType;
   }
   if( less )
      return g_actionSortInc ? -1 : 1;
   return g_actionSortInc ? 1 : -1;
}


// Eight columns (the first one fixed), the highlight and disabled fonts, the tag and message 0x234df and the
// "$client::GFLAction" preference prefix.
//@ 0x005069a8
GuiActionList::GuiActionList()
{
   m_numColumns = 8;
   m_fixed.set( 1, 0 );
   fontNameTagHL = IDFNT_LUCIDA_9_1;
   fontNameTagDisabled = IDFNT_LUCIDA_9_2;
   m_rows = 0;
   m_prefPrefix = "$client::GFLAction";
   tag = IDICC_ACTION_LIST;
   message = IDICC_ACTION_LIST;
   m_group = 0;
   m_sortInc = false;
   m_exitGroup = 0;
}

// The base list, the key names (once), the four column headings and widths, the saved sort, the action maps.
//@ 0x00506a40
bool GuiActionList::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   if( !g_inputKeyNames[ 1 ].name )
   {
      for( int i = 0; i < 222; i++ )
      {
         if( g_inputKeyNames[ i ].tag )
            g_inputKeyNames[ i ].name = SimTagDictionary::getString( g_inputKeyNames[ i ].tag );
      }
   }
   strcpy( m_columns[ 0 ].name, SimTagDictionary::getString( IDSTR_AL_ACTION ) );
   setColumnRange( 0, 0x1e, 300 );
   setColumnWidth( 0, Console->getIntVariable( "$client::GFLAction0", 200 ) );
   strcpy( m_columns[ 1 ].name, SimTagDictionary::getString( IDSTR_AL_DEVICE ) );
   setColumnRange( 1, 0x1e, 300 );
   setColumnWidth( 1, Console->getIntVariable( "$client::GFLAction1", 0x46 ) );
   strcpy( m_columns[ 2 ].name, SimTagDictionary::getString( IDSTR_AL_BINDING ) );
   setColumnRange( 2, 0x1e, 300 );
   setColumnWidth( 2, Console->getIntVariable( "$client::GFLAction2", 0x7d ) );
   strcpy( m_columns[ 3 ].name, SimTagDictionary::getString( IDSTR_ADVANCED ) );
   setColumnRange( 3, 0x1e, 500 );
   setColumnWidth( 3, Console->getIntVariable( "$client::GFLAction3", 300 ) );
   m_numColumns = 4;
   m_sortColumn = Console->getIntVariable( "$client::GFLActionSort", 0 );
   if( m_numColumns <= m_sortColumn )
      m_sortColumn = 0;
   m_sortInc = Console->getBoolVariable( "$client::GFLActionSortInc", true );
   sortEntries();
   loadColumnOrder();
   loadActionMaps();
   return true;
}

// The selected group's rows sorted (the pairs re-linked after, the rows having moved).
//@ 0x00506ca0
void GuiActionList::sortEntries()
{
   g_actionSortColumn = m_sortColumn;
   g_actionSortInc = m_sortInc;
   if( m_group )
   {
      if( m_group->map->size() > 1 )
      {
         m_qsort( &m_group->map->map[ 0 ], m_group->map->size(), sizeof( InputBinding ), compareActionRows );
         linkMakeBreakBindings( m_group );
      }
   }
}

//@ 0x00506cf8
void GuiActionList::onRemove()
{
   Parent::onRemove();
}

//@WRITTEN 0x00506d00 SimGui::formatEntryCount
// The device name of an input event ("Joystick 2"), or just the name for the first instance.
const char *formatEntryCount( const SimInputEvent *event )
{
   if( event->deviceInst )
   {
      switch( event->deviceType )
      {
         case SI_MOUSE:
            sprintf( g_inputEntryText, "%s %d", SimTagDictionary::getString( IDSTR_IC_MOUSE ), event->deviceInst + 1 );
            return g_inputEntryText;
         case SI_POINTER:
            sprintf( g_inputEntryText, "%s %d", SimTagDictionary::getString( IDSTR_IC_POINTER ), event->deviceInst + 1 );
            return g_inputEntryText;
         case SI_KEYBOARD:
            sprintf( g_inputEntryText, "%s %d", SimTagDictionary::getString( IDSTR_IC_KEYBOARD ), event->deviceInst + 1 );
            return g_inputEntryText;
         case SI_JOYSTICK:
            sprintf( g_inputEntryText, "%s %d", SimTagDictionary::getString( IDSTR_IC_JOYSTICK ), event->deviceInst + 1 );
            return g_inputEntryText;
         default:
            sprintf( g_inputEntryText, "%s %d", SimTagDictionary::getString( IDSTR_IC_DEVICE ), event->deviceInst + 1 );
            return g_inputEntryText;
      }
   }
   switch( event->deviceType )
   {
      case SI_MOUSE:
         return SimTagDictionary::getString( IDSTR_IC_MOUSE );
      case SI_POINTER:
         return SimTagDictionary::getString( IDSTR_IC_POINTER );
      case SI_KEYBOARD:
         return SimTagDictionary::getString( IDSTR_IC_KEYBOARD );
      case SI_JOYSTICK:
         return SimTagDictionary::getString( IDSTR_IC_JOYSTICK );
      default:
         return SimTagDictionary::getString( IDSTR_IC_DEVICE );
   }
}

//@WRITTEN 0x00506e4c SimGui::formatEntryText
// What an input event is, after its device: "Key: Alt+A", "Button 3", "Joystick axis X" and so on, by object type, with
// the object's instance number when it has one.
const char *formatEntryText( const SimInputEvent *event )
{
   if( event->objType == SI_KEY )
   {
      buildModifierDescription( event );
      sprintf( g_inputEntryText, "%s: %s", SimTagDictionary::getString( IDSTR_IC_KEY ), g_inputModifierText );
      return g_inputEntryText;
   }
   if( event->objType == SI_BUTTON )
   {
      sprintf( g_inputEntryText, "%s: %d", SimTagDictionary::getString( IDSTR_IC_BUTTON ), event->objInst + 1 );
      return g_inputEntryText;
   }
   if( event->objInst )
   {
      switch( event->objType )
      {
         case SI_POV:
            sprintf( g_inputEntryText, "%s %d", SimTagDictionary::getString( IDSTR_IC_POV ), event->objInst + 1 );
            return g_inputEntryText;
         case SI_XPOV:
            sprintf( g_inputEntryText, "%s %d: X", SimTagDictionary::getString( IDSTR_IC_POV ), event->objInst + 1 );
            return g_inputEntryText;
         case SI_YPOV:
            sprintf( g_inputEntryText, "%s %d: Y", SimTagDictionary::getString( IDSTR_IC_POV ), event->objInst + 1 );
            return g_inputEntryText;
         case SI_UPOV:
            sprintf( g_inputEntryText, "%s %d: %s", SimTagDictionary::getString( IDSTR_IC_POV ), event->objInst + 1, SimTagDictionary::getString( IDSTR_IC_UP ) );
            return g_inputEntryText;
         case SI_DPOV:
            sprintf( g_inputEntryText, "%s %d: %s", SimTagDictionary::getString( IDSTR_IC_POV ), event->objInst + 1, SimTagDictionary::getString( IDSTR_IC_DOWN ) );
            return g_inputEntryText;
         case SI_LPOV:
            sprintf( g_inputEntryText, "%s %d: %s", SimTagDictionary::getString( IDSTR_IC_POV ), event->objInst + 1, SimTagDictionary::getString( IDSTR_IC_LEFT ) );
            return g_inputEntryText;
         case SI_RPOV:
            sprintf( g_inputEntryText, "%s %d: %s", SimTagDictionary::getString( IDSTR_IC_POV ), event->objInst + 1, SimTagDictionary::getString( IDSTR_IC_RIGHT ) );
            return g_inputEntryText;
         case SI_XAXIS:
            sprintf( g_inputEntryText, "%s %d: X", SimTagDictionary::getString( IDSTR_IC_AXIS ), event->objInst + 1 );
            return g_inputEntryText;
         case SI_YAXIS:
            sprintf( g_inputEntryText, "%s %d: Y", SimTagDictionary::getString( IDSTR_IC_AXIS ), event->objInst + 1 );
            return g_inputEntryText;
         case SI_ZAXIS:
            sprintf( g_inputEntryText, "%s %d: Z", SimTagDictionary::getString( IDSTR_IC_AXIS ), event->objInst + 1 );
            return g_inputEntryText;
         case SI_RXAXIS:
            sprintf( g_inputEntryText, "%s %d: X", SimTagDictionary::getString( IDSTR_IC_ROT_AXIS ), event->objInst + 1 );
            return g_inputEntryText;
         case SI_RYAXIS:
            sprintf( g_inputEntryText, "%s %d: Y", SimTagDictionary::getString( IDSTR_IC_ROT_AXIS ), event->objInst + 1 );
            return g_inputEntryText;
         case SI_RZAXIS:
            sprintf( g_inputEntryText, "%s %d: Z", SimTagDictionary::getString( IDSTR_IC_ROT_AXIS ), event->objInst + 1 );
            return g_inputEntryText;
         case SI_SLIDER:
            sprintf( g_inputEntryText, "%s %d", SimTagDictionary::getString( IDSTR_IC_SLIDER ), event->objInst + 1 );
            return g_inputEntryText;
         default:
            sprintf( g_inputEntryText, "%s %d", SimTagDictionary::getString( IDSTR_IC_UNKNOWN ), event->objInst + 1 );
            return g_inputEntryText;
      }
   }
   else
   {
      switch( event->objType )
      {
         case SI_POV:
            sprintf( g_inputEntryText, "%s", SimTagDictionary::getString( IDSTR_IC_POV ) );
            return g_inputEntryText;
         case SI_XPOV:
            sprintf( g_inputEntryText, "%s: X", SimTagDictionary::getString( IDSTR_IC_POV ) );
            return g_inputEntryText;
         case SI_YPOV:
            sprintf( g_inputEntryText, "%s: Y", SimTagDictionary::getString( IDSTR_IC_POV ) );
            return g_inputEntryText;
         case SI_UPOV:
            sprintf( g_inputEntryText, "%s: %s", SimTagDictionary::getString( IDSTR_IC_POV ), SimTagDictionary::getString( IDSTR_IC_UP ) );
            return g_inputEntryText;
         case SI_DPOV:
            sprintf( g_inputEntryText, "%s: %s", SimTagDictionary::getString( IDSTR_IC_POV ), SimTagDictionary::getString( IDSTR_IC_DOWN ) );
            return g_inputEntryText;
         case SI_LPOV:
            sprintf( g_inputEntryText, "%s: %s", SimTagDictionary::getString( IDSTR_IC_POV ), SimTagDictionary::getString( IDSTR_IC_LEFT ) );
            return g_inputEntryText;
         case SI_RPOV:
            sprintf( g_inputEntryText, "%s: %s", SimTagDictionary::getString( IDSTR_IC_POV ), SimTagDictionary::getString( IDSTR_IC_RIGHT ) );
            return g_inputEntryText;
         case SI_XAXIS:
            sprintf( g_inputEntryText, "%s: X", SimTagDictionary::getString( IDSTR_IC_AXIS ) );
            return g_inputEntryText;
         case SI_YAXIS:
            sprintf( g_inputEntryText, "%s: Y", SimTagDictionary::getString( IDSTR_IC_AXIS ) );
            return g_inputEntryText;
         case SI_ZAXIS:
            sprintf( g_inputEntryText, "%s: Z", SimTagDictionary::getString( IDSTR_IC_AXIS ) );
            return g_inputEntryText;
         case SI_RXAXIS:
            sprintf( g_inputEntryText, "%s: X", SimTagDictionary::getString( IDSTR_IC_ROT_AXIS ) );
            return g_inputEntryText;
         case SI_RYAXIS:
            sprintf( g_inputEntryText, "%s: Y", SimTagDictionary::getString( IDSTR_IC_ROT_AXIS ) );
            return g_inputEntryText;
         case SI_RZAXIS:
            sprintf( g_inputEntryText, "%s: Z", SimTagDictionary::getString( IDSTR_IC_ROT_AXIS ) );
            return g_inputEntryText;
         case SI_SLIDER:
            sprintf( g_inputEntryText, "%s 1", SimTagDictionary::getString( IDSTR_IC_SLIDER ) );
            return g_inputEntryText;
         default:
            sprintf( g_inputEntryText, "%s 1", SimTagDictionary::getString( IDSTR_IC_UNKNOWN ) );
            return g_inputEntryText;
      }
   }
}

// What the Advanced column shows: for an axis, the flags it carries (flipped, centered, dead zone, squared,
// cubed, scale) joined by ", "; for a button, the value it makes or breaks with (a make/break pair shows both).
//@ 0x00507464
const char *GuiActionList::formatEntryStats( InputBinding *row )
{
   if( !isBindableActionRow( &row->event ) )
   {
      if( row->extraDataA )
      {
         if( row->event.action == SI_MAKE )
            sprintf( g_inputEntryText, "%s: %.1f, %s: %.1f", SimTagDictionary::getString( IDSTR_IC_MAKE ), row->action.fValue,
                     SimTagDictionary::getString( IDSTR_IC_BREAK ), ( (InputBinding *) row->extraDataA )->action.fValue );
         else
            return 0;
      }
      else if( row->flags & SimActionFlagValue )
      {
         if( row->event.action == SI_MAKE )
            sprintf( g_inputEntryText, "%s: %.1f", SimTagDictionary::getString( IDSTR_IC_VALUE ), row->action.fValue );
         else
            sprintf( g_inputEntryText, "%s: %.1f", SimTagDictionary::getString( IDSTR_IC_VALUE ), row->action.fValue );
      }
      else
         return 0;
      return g_inputEntryText;
   }
   else
   {
      g_inputEntryText[ 0 ] = 0;
      if( row->flags & SimActionFlagFlip )
      {
         if( g_inputEntryText[ 0 ] )
            strcat( g_inputEntryText, ", " );
         strcat( g_inputEntryText, SimTagDictionary::getString( IDSTR_IC_FLIPPED ) );
      }
      if( row->flags & SimActionFlagCenter )
      {
         if( g_inputEntryText[ 0 ] )
            strcat( g_inputEntryText, ", " );
         strcat( g_inputEntryText, SimTagDictionary::getString( IDSTR_IC_CENTERED ) );
      }
      if( row->flags & SimActionFlagDeadZone )
      {
         if( g_inputEntryText[ 0 ] )
            strcat( g_inputEntryText, ", " );
         char text[ 80 ];
         sprintf( text, "%s: %.1f", SimTagDictionary::getString( IDSTR_IC_DEADZONE ), row->action.deadZone );
         strcat( g_inputEntryText, text );
      }
      if( row->flags & SimActionFlagSquare )
      {
         if( g_inputEntryText[ 0 ] )
            strcat( g_inputEntryText, ", " );
         strcat( g_inputEntryText, SimTagDictionary::getString( IDSTR_IC_SQUARED ) );
      }
      if( row->flags & SimActionFlagCube )
      {
         if( g_inputEntryText[ 0 ] )
            strcat( g_inputEntryText, ", " );
         strcat( g_inputEntryText, SimTagDictionary::getString( IDSTR_IC_CUBED ) );
      }
      if( row->flags & SimActionFlagScale )
      {
         if( g_inputEntryText[ 0 ] )
            strcat( g_inputEntryText, ", " );
         char text[ 80 ];
         sprintf( text, "%s: %.1f", SimTagDictionary::getString( IDSTR_IC_SCALE ), row->action.scale );
         strcat( g_inputEntryText, text );
      }
   }
   return g_inputEntryText;
}

// One cell: the selected row in the highlight font, the column's id picking what it shows (the row's text, the
// device, the binding, the advanced values), then the list's own cell drawing.
//@ 0x005076e0
void GuiActionList::drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row )
{
   if( m_group )
   {
      GFXFont *font = ( row == m_selected ) ? hFontHL : hFontDisabled;
      InputBinding *binding = &m_group->map->map[ row ];
      const char *cell = 0;
      switch( m_columns[ column ].index )
      {
         case BindColAction:
            cell = (const char *) binding->extraDataB;
            break;
         case BindColDevice:
            cell = formatEntryCount( &binding->event );
            break;
         case BindColBinding:
            cell = formatEntryText( &binding->event );
            break;
         case BindColAdvanced:
            cell = formatEntryStats( binding );
            break;
      }
      if( cell && *cell )
      {
         Point2I at( 4, ( ( m_rowHeight - font->getHeight() ) >> 1 ) - 3 );
         at += offset;
         sfc->drawText_p( font, &at, cell );
      }
      Parent::drawEntry( sfc, column, offset, row );
   }
}

//@WRITTEN 0x00507800 SimGui::buildModifierDescription
// The modifier names of a keyboard event ("Alt", "Shift", "Ctrl", in that order) and then the key's name, into the shared
// modifier buffer; a key without a name contributes its unshifted character.
void buildModifierDescription( const SimInputEvent *event )
{
   g_inputModifierText[ 0 ] = 0;
   if( event->modifier & SI_ALT )
      strcat( g_inputModifierText, SimTagDictionary::getString( IDADN_DIK_MODIFIER_ALT ) );
   if( event->modifier & SI_SHIFT )
      strcat( g_inputModifierText, SimTagDictionary::getString( IDADN_DIK_MODIFIER_SHIFT ) );
   if( event->modifier & SI_CTRL )
      strcat( g_inputModifierText, SimTagDictionary::getString( IDADN_DIK_MODIFIER_CTRL ) );
   if( g_inputKeyNames[ event->objInst ].name )
      strcat( g_inputModifierText, g_inputKeyNames[ event->objInst ].name );
   else
   {
      int length = strlen( g_inputModifierText );
      g_inputModifierText[ length++ ] = DIKCodeList[ event->objInst ].lower;
      g_inputModifierText[ length ] = 0;
   }
}

// The list does nothing on wake; the scroll list that makes it
// (GuiActionScrollList::onWake) fills it.
//@ 0x005078b0
void GuiActionList::onWake()
{
}

//@WRITTEN 0x005078b4 SimGui::GuiActionList::selectBindingRowByAction
void GuiActionList::selectBindingRowByAction( Int32 action )
{
   m_group = 0;
   m_rows = 0;
   for( int i = 0; i < m_groups.size(); i++ )
   {
      if( action == m_groups[ i ]->action )
      {
         m_group = m_groups[ i ];
         if( m_group == m_exitGroup )
         {
            ActionCoordinator *coordinator = findHudObject( manager );
            if( coordinator )
               coordinator->unmapExitBinding();
            linkMakeBreakBindings( m_group );
         }
         m_rows = m_groups[ i ]->rowCount;
      }
   }
   sortEntries();
   setSelected( 0 );
}

//@WRITTEN 0x0050794c SimGui::GuiActionList::writeActionMapScript
// One "newActionMap( <name> );" line, the map's bindings and a blank line per group that has a map loaded.
void GuiActionList::writeActionMapScript( FileWStream &stream )
{
   for( int i = 0; i < m_groups.size(); i++ )
   {
      if( m_groups[ i ]->map.operator bool() )
      {
         char line[ 256 ];
         sprintf( line, "newActionMap( %s", m_groups[ i ]->name );
         line[ strlen( line ) - 4 ] = 0;
         strcat( line, " );\r\n" );
         size_t length = strlen( line );
         stream.write( length, line );
         SimInputPlugin::writeActionMap( stream, m_groups[ i ]->map );
         stream.write( 4, "\r\n\r\n" );
      }
   }
}

// One group per registry record: the record's action map is loaded (written first from its script when the
// file is missing), the make/break rows paired, and the group of the "General" map remembered as the exit group.
//@ 0x00507a2c
void GuiActionList::loadActionMaps()
{
   for( int i = 0; i < gSSIcActions.size(); i++ )
   {
      Category *group = new Category;
      group->name = gSSIcActions[ i ]->sae;
      group->map = SimResource::get( manager )->load( group->name, true );
      if( !(bool) group->map )
      {
         char text[ 256 ];
         sprintf( text, "newActionMap( %s", group->name );
         text[ strlen( text ) - 4 ] = 0;
         strcat( text, " );" );
         Console->evaluate( text, true );
         group->map = SimResource::get( manager )->load( group->name, true );
      }
      group->rowCount = 0;
      group->action = (Int32) gSSIcActions[ i ]->name;
      if( (bool) group->map )
         linkMakeBreakBindings( group );
      if( stricmp( (const char *) group->action, SimTagDictionary::getString( IDMAP_ACTION_GENERAL ) ) == 0 )
         m_exitGroup = group;
      m_groups.push_back( group );
   }
}

//@WRITTEN 0x00507bd8 SimGui::GuiActionList::bindActionRowText
// Gives a row its display text: the action's name, or the name of the registry entry the row's modifiers select.
void GuiActionList::bindActionRowText( InputBinding *row )
{
   row->extraDataB = (void *) SimTagDictionary::getString( row->action.action );
   SSIcActionMapType *record = findMapType( row->action.action );
   if( record )
   {
      float scale = 0;
      if( row->extraDataA )
         scale = ( (InputBinding *) row->extraDataA )->action.fValue;
      int index = findDuplicateBindingInRow( record, row, row->extraDataA != 0, scale );
      if( index >= 0 )
      {
         if( isBindableActionRow( &row->event ) )
         {
            const char *text = record->axial[ index ].moreInfoDesc;
            if( text )
               row->extraDataB = (void *) text;
         }
         else
         {
            const char *text = record->buttons[ index ].moreInfoDesc;
            if( text )
               row->extraDataB = (void *) text;
         }
      }
   }
}

//@WRITTEN 0x00507c58 SimGui::GuiActionList::removeSelectedBinding
// Removes the selected row's binding (and its make/break partner, if it has one) from the group's action map.
void GuiActionList::removeSelectedBinding()
{
   int row = m_selected;
   if( m_selected + 1 >= m_rows )
      m_selected--;

   SimActionMap *map = m_group->map;
   InputBinding *node = &map->map[ row ];
   SimInputEvent event;
   if( node->extraDataA )
   {
      event = ( (InputBinding *) node->extraDataA )->event;
      map->unmapEvent( &event );
   }
   event = node->event;
   map->unmapEvent( &event );
   m_group->rowCount--;
   m_rows--;
   linkMakeBreakBindings( m_group );
   setSelected( m_selected );
}

//@WRITTEN 0x00507e00 SimGui::GuiActionList::getSelectedBindingRecord
InputBinding *GuiActionList::getSelectedBindingRecord()
{
   if( m_selected < 0 || m_selected >= m_rows )
      return 0;
   return &m_group->map->map[ m_selected ];
}

//@WRITTEN 0x00507e38 SimGui::GuiActionList::getGroupAction
Int32 GuiActionList::getGroupAction()
{
   return m_group->action;
}

//@WRITTEN 0x00507e44 SimGui::GuiActionList::rebindInputEvent
// Maps a captured binding into the current group's action map (and its break half for an axis), first unmapping whatever
// else is bound to the same input, then reselects the new row.
void GuiActionList::rebindInputEvent( InputBinding *binding, bool axis, float scale )
{
   if( binding->event.deviceType == SI_KEYBOARD )
   {
      if( binding->event.modifier & SI_SHIFT )
         binding->event.modifier |= SI_SHIFT;
      if( binding->event.modifier & SI_CTRL )
         binding->event.modifier |= SI_CTRL;
      if( binding->event.modifier & SI_ALT )
         binding->event.modifier |= SI_ALT;
   }

   Vector<InputBindingConflict> conflicts( 5 );
   if( findConflictingBinding( &binding->event, &conflicts ) )
   {
      for( int i = 0; i < conflicts.size(); i++ )
      {
         conflicts[ i ].group->map->unmapEvent( &conflicts[ i ].event );
         if( conflicts[ i ].event.action == SI_MAKE )
         {
            conflicts[ i ].event.action = SI_BREAK;
            conflicts[ i ].group->map->unmapEvent( &conflicts[ i ].event );
         }
      }
   }

   m_group->map->mapEvent( &binding->event, &binding->action, binding->flags );
   if( axis )
   {
      binding->event.action = SI_BREAK;
      binding->action.fValue = scale;
      m_group->map->mapEvent( &binding->event, &binding->action, binding->flags );
      binding->event.action = SI_MAKE;
   }

   linkMakeBreakBindings( m_group );
   m_rows = m_group->rowCount;
   sortEntries();
   InputBinding *match = m_group->map->findMatch( &binding->event );
   setSelected( 0 );
   for( int i = 0; i < m_group->map->map.size(); i++ )
   {
      if( match == &m_group->map->map[ i ] )
      {
         setSelected( i );
         break;
      }
   }
   scrollSelectionIntoView();
}

//@WRITTEN 0x00508010 SimGui::isBindableActionRow
// A captured event can be bound unless it is a plain button (2) or one of the POV directions and the key
// (6..10); the axes, the combined POV and anything unknown can.
bool isBindableActionRow( const SimInputEvent *row )
{
   switch( row->objType )
   {
      case SI_BUTTON:
      case SI_UPOV:
      case SI_DPOV:
      case SI_LPOV:
      case SI_RPOV:
      case SI_KEY:
         return false;
   }
   return true;
}

//@WRITTEN 0x00508028 SimGui::GuiActionList::linkMakeBreakBindings
// Pairs every make binding of the group's map with the break binding of the same input (extraDataA of each points at the
// other), counting a pair as one row, then names every row that has no text yet.
void GuiActionList::linkMakeBreakBindings( Category *group )
{
   SimActionMap *map = group->map;
   int count = map->map.size();
   group->rowCount = count;
   int i;
   for( i = 0; i < count; i++ )
      map->map[ i ].extraDataA = 0;

   for( i = 0; i < count; i++ )
   {
      if( map->map[ i ].extraDataA )
         continue;
      if( isBindableActionRow( &map->map[ i ].event ) )
         continue;
      if( map->map[ i ].event.action != SI_MAKE )
         continue;
      for( int j = 0; j < count; j++ )
      {
         if( j == i )
            continue;
         if( map->map[ j ].extraDataA )
            continue;
         if( isBindableActionRow( &map->map[ i ].event ) )
            continue;
         if( map->map[ j ].event.action != SI_BREAK )
            continue;
         if( SimActionMap::isMakeBreakPair( &map->map[ i ].event, &map->map[ j ].event ) &&
             SimActionMap::compareModifiers( &map->map[ i ].event, &map->map[ j ].event ) )
         {
            map->map[ i ].extraDataA = &map->map[ j ];
            map->map[ j ].extraDataA = &map->map[ i ];
            group->rowCount--;
         }
      }
   }

   for( i = 0; i < map->map.size(); i++ )
   {
      if( !map->map[ i ].extraDataB )
         bindActionRowText( &map->map[ i ] );
   }
}

//@WRITTEN 0x00508228 SimGui::GuiActionList::copyBindingFromMatchedAction
// Appends to `found` the binding of the group's action map that `event` matches, with the group it was found in.
void GuiActionList::copyBindingFromMatchedAction( Category *group, Vector<InputBindingConflict> *found, const SimInputEvent *event )
{
   InputBindingConflict conflict;
   InputBinding *match = group->map->findMatch( event, false );
   if( match )
   {
      conflict.groupAction = group->action;
      conflict.action = match->action.action;
      conflict.group = group;
      conflict.event = match->event;
      found->push_back( conflict );
   }
}

//@WRITTEN 0x0050838c SimGui::GuiActionList::findConflictingBinding
// Collects into `found` every binding of the selected group and of the exit group that `event` is already bound to; a POV
// direction also looks for the events of its paired direction (the axis it moves, or both halves of a make/break pair).
bool GuiActionList::findConflictingBinding( const SimInputEvent *event, Vector<InputBindingConflict> *found )
{
   found->clear();
   bool pair = false;
   bool second = false;
   SimInputEvent first = *event;
   SimInputEvent other = *event;
   switch( event->objType )
   {
      case SI_UPOV:
      case SI_DPOV:
         pair = true;
         first.action = SI_MOVE;
         first.objType = SI_YPOV;
         break;
      case SI_LPOV:
      case SI_RPOV:
         pair = true;
         first.action = SI_MOVE;
         first.objType = SI_XPOV;
         break;
      case SI_YPOV:
         pair = true;
         first.action = SI_MAKE;
         first.objType = SI_UPOV;
         second = true;
         other.action = SI_MAKE;
         other.objType = SI_DPOV;
         break;
      case SI_XPOV:
         pair = true;
         first.action = SI_MAKE;
         first.objType = SI_LPOV;
         second = true;
         other.action = SI_MAKE;
         other.objType = SI_RPOV;
         break;
   }

   InputBindingConflict conflict;       // never used; the original frame keeps it (a default-built event inside)
   if( m_exitGroup == m_group )
   {
      for( int i = 0; i < m_groups.size(); i++ )
      {
         copyBindingFromMatchedAction( m_groups[ i ], found, event );
         if( pair )
         {
            copyBindingFromMatchedAction( m_groups[ i ], found, &first );
            if( second )
               copyBindingFromMatchedAction( m_groups[ i ], found, &other );
         }
      }
   }
   else
   {
      copyBindingFromMatchedAction( m_group, found, event );
      if( pair )
      {
         copyBindingFromMatchedAction( m_group, found, &first );
         if( second )
            copyBindingFromMatchedAction( m_group, found, &other );
      }
      copyBindingFromMatchedAction( m_exitGroup, found, event );
      if( pair )
      {
         copyBindingFromMatchedAction( m_exitGroup, found, &first );
         if( second )
            copyBindingFromMatchedAction( m_exitGroup, found, &other );
      }
   }
   return found->size() != 0;
}

//@WRITTEN 0x0050869c SimGui::findDuplicateBindingInRow
int findDuplicateBindingInRow( SSIcActionMapType *record, SimActionMap::Node *row, bool hasAxis, float scale )
{
   int found = -1;
   int count;
   int i;
   // Stable build (memstar ExeFixes.cpp:1048): an action without a map type has no entries to match.
   if( !record )
      return -1;
#line 941
   if( isBindableActionRow( &row->event ) )
   {
      count = record->axial.size();
      if( count > 1 )
      {
         for( i = 0; i < count; i++ )
         {
            SSIcAxialEntry *entry = &record->axial[ i ];
            if( (bool) row->action.flags.test( SimActionFlagFlip ) == entry->axisFlipped &&
                (bool) row->action.flags.test( SimActionFlagCenter ) == entry->centered &&
                (bool) row->action.flags.test( SimActionFlagSquare ) == ( entry->rangeType == 1 ) &&
                (bool) row->action.flags.test( SimActionFlagCube ) == ( entry->rangeType == 2 ) )
            {
               found = i;
               break;
            }
         }
      }
   }
   else
   {
      if( row->event.action != SI_MAKE )
         return -1;
      count = record->buttons.size();
      if( count > 1 )
      {
         for( i = 0; i < count; i++ )
         {
            SSIcButtonEntry *entry = &record->buttons[ i ];
            if( entry->makeBreakPaired == hasAxis && row->action.fValue == entry->makeValue )
            {
               if( !hasAxis || scale == entry->breakValue )
               {
                  found = i;
                  break;
               }
            }
         }
      }
   }
   return found;
}

// (slot 44).  The action list is made and handed to the scroll list.
//@WRITTEN 0x005087f4 SimGui::GuiActionScrollList::onWake
void GuiActionScrollList::onWake()
{
   GuiActionList *list = new GuiActionList;
   manager->addObject( list );
   replaceChildObject( list );
}

};
