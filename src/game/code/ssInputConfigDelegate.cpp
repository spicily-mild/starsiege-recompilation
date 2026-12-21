#include "simAction.h"
#include "grdFile.h"           // only for its default-argument literals ".dtb", ".dtf": the string pool has them here
#include "guiButton.h"
#include "guiTextEdit.h"
#include "guiTextWrap.h"
#include "ssActionCoordinator.h"
#include "ssInputBindList.h"

enum InputWizardPage               // m_action: the page of the input wizard dialog, named by the controls it shows
{
   WizardPageAction = 0,           // IDICC_LST_ACTIONS
   WizardPageDetect = 1,           // waits for the input to bind (IDICC_BTN_PNL_DETECT_AGAIN returns here)
   WizardPageHat = 2,              // IDICC_BTN_HAT_MAKE
   WizardPageConflict = 3,         // buildInputConflictMessage
   WizardPageValues = 4,           // IDICC_EDT_MAKE / IDICC_EDT_BREAK
   WizardPageScale = 5             // IDICC_EDT_SCALE
};

enum { CurveSquare = 1, CurveCube = 2 };   // entry->curve, SimActionFlagSquare / SimActionFlagCube

// Declared as setResourceSearchPath (the tree spells it loadModule).
void loadModule( const char *in_pName );
// Defined in simGuiPersTags.cpp.
bool validateShellFileName( const char *name, SimGui::Canvas *canvas );

namespace SimGui
{


// Mouse travel accumulated across axis events, in counts; a capture needs 150 on either axis.
static int g_inputMouseAccumX = 0;
static int g_inputMouseAccumY = 0;

static Int32 g_inputConfigStepTags[ 7 ] = { IDICC_PNL_ADD, IDICC_PNL_DETECT, IDICC_PNL_CONFIRM_MULT_DETECT, IDICC_PNL_ACCEPT, IDICC_PNL_MAKE_ADVANCED, IDICC_PNL_AXIS_ADVANCED, 0 };


//@WRITTEN 0x0054a3a0 SimGui::InputConfigDelegate::InputConfigDelegate
InputConfigDelegate::InputConfigDelegate()
 : m_axisEvents( 5 )
{
   m_canvas = 0;
   m_mapType = 0;
   m_newBinding = true;
   m_bindingsChanged = false;
   m_exitConfirmPending = false;
}


//@WRITTEN 0x0054a484 SimGui::InputConfigDelegate::populateInputConfigList
void InputConfigDelegate::populateInputConfigList()
{
   GuiComboBox *combo = (GuiComboBox *) m_canvas->getContentControl()->findControlWithTag( IDICC_CBX_ACTION_MAP_TYPE );
   GuiTextList *list = combo->getContentTextList();
   for( int i = 0; i < gSSIcActions.size(); i++ )
      list->addEntryBack( gSSIcActions[ i ]->name );
   list->sortListEntries();
   int index = list->findEntry( SimTagDictionary::getString( IDMAP_ACTION_VEHICLE ) );
   if( index < 0 )
      index = 0;
   list->setSelectedIndex( index );
   combo->updateTextFromListSelection();
}

//@WRITTEN 0x0054a4fc SimGui::InputConfigDelegate::refreshInputConfigButtons
void InputConfigDelegate::refreshInputConfigButtons()
{
   Control *content = m_canvas->getContentControl();
   GuiActionList *bindings = (GuiActionList *) content->findControlWithTag( IDICC_ACTION_LIST );
   if( bindings )
   {
      InputBinding *row = bindings->getSelectedBindingRecord();
      bool enable = row != 0;
      if( enable && row->action.action == IDACTION_EXIT_SIM )
         enable = false;
      ActiveCtrl *buttonA = (ActiveCtrl *) content->findControlWithTag( IDICC_BTN_DELETE );
      buttonA->active = enable;
      buttonA->setUpdate();
      ActiveCtrl *buttonB = (ActiveCtrl *) content->findControlWithTag( IDICC_BTN_EDIT );
      buttonB->active = enable;
      buttonB->setUpdate();
   }
}

//@WRITTEN 0x0054a568 SimGui::InputConfigDelegate::applyListSelectionToScriptField
void InputConfigDelegate::applyListSelectionToScriptField()
{
   GuiComboBox *combo = (GuiComboBox *) m_canvas->getContentControl()->findControlWithTag( IDICC_CBX_ACTION_MAP_TYPE );
   GuiTextList *list = combo->getContentTextList();
   GuiActionList *bindings = (GuiActionList *) m_canvas->getContentControl()->findControlWithTag( IDICC_ACTION_LIST );
   if( bindings && list->getSelectedText() )
      bindings->selectBindingRowByAction( (Int32) stringTable.insert( list->getSelectedText(), true ) );
}

//@WRITTEN 0x0054a5cc SimGui::InputConfigDelegate::onMessage
DWORD InputConfigDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case IDICC_GRP_ACTION_CHECKBOXES:
      {
         GuiButton *button = dynamic_cast<GuiButton *>( sender );
         if( button )
            readInputModifierFlagsFromDialog( button->m_chatEntryClientId );
         return 0;
      }

      case IDICC_LST_KEY_MAPS:
      {
         GuiTextList *list = dynamic_cast<GuiTextList *>( m_canvas->getTopDialog()->findControlWithTag( IDICC_LST_KEY_MAPS ) );
         GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( m_canvas->getTopDialog()->findControlWithTag( IDICC_EDT_SAVE ) );
         edit->setText( list->getSelectedText() );
         return 0;
      }

      case IDICC_BTN_SAVE_ACCEPT:
      {
         char text[ 84 ];
         GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( m_canvas->getTopDialog()->findControlWithTag( IDICC_EDT_SAVE ) );
         edit->getText( text );
         char *name = text;
         for( ; *name; name++ )
         {
            if( !isspace( *name ) )
               break;
         }
         if( !*name )
         {
            Console->setVariable( "Dlg::Error", SimTagDictionary::getString( manager, IDSTR_KEYMAP_SAVE_BAD_NAME ) );
            m_canvas->onMessage( 0, IDDLG_ERROR );
            return 0;
         }
         if( validateShellFileName( name, m_canvas ) )
         {
            char path[ 128 ];
            sprintf( path, "keyMaps\\%s", name );
            if( GetFileAttributes( path ) != 0xffffffff )
            {
               Console->setVariable( "Dlg::Confirm", SimTagDictionary::getString( manager, IDSTR_KEYMAP_SAVE_CONFIRM ) );
               m_canvas->onMessage( 0, IDDLG_CONFIRM );
            }
            else
               readDialogTextInput();
         }
         return 0;
      }

      case IDICC_BTN_DELETE:
      {
         GuiActionList *bindings = (GuiActionList *) m_canvas->getContentControl()->findControlWithTag( IDICC_ACTION_LIST );
         if( bindings )
         {
            bindings->removeSelectedBinding();
            m_bindingsChanged = true;
         }
         break;
      }

      case IDICC_BTN_EDIT:
      {
         GuiActionList *bindings = (GuiActionList *) m_canvas->getContentControl()->findControlWithTag( IDICC_ACTION_LIST );
         if( !bindings )
            break;
         InputBinding *row = bindings->getSelectedBindingRecord();
         m_binding.action = row->action;
         m_binding.event = row->event;
         m_binding.flags = row->flags;
         m_selected = row;
         m_hasAxis = row->extraDataA != 0;
         m_axisScale = m_hasAxis ? ( (InputBinding *) row->extraDataA )->action.fValue : 0.0f;
         m_action = 3;
         m_newBinding = false;
         m_canvas->onMessage( 0, IDDLG_INPUT_WIZARD );
         return 0;
      }

      case IDICC_BTN_ADD:
         m_action = 0;
         m_selected = 0;
         m_binding.flags.clear();
         m_newBinding = true;
         m_axisScale = 0;
         m_canvas->onMessage( 0, IDDLG_INPUT_WIZARD );
         return 0;

      case IDICC_BTN_PNL_CONTINUE:
         handleInputConfigDialogAction( m_action );
         switch( m_action )
         {
            case WizardPageConflict:
               if( isBindableActionRow( &m_binding.event ) )
                  m_action = WizardPageScale;
               else
                  m_action = WizardPageValues;
               break;
            default:
               m_action++;
         }
         rebuildInputConfigList( m_action );
         return 0;

      case IDICC_BTN_PNL_BACK:
      case IDICC_BTN_PNL_DETECT_AGAIN:
         switch( m_action )
         {
            case WizardPageConflict:
               m_action = WizardPageDetect;
               break;
            case WizardPageScale:
               m_action = WizardPageConflict;
               break;
            default:
               m_action--;
         }
         rebuildInputConfigList( m_action );
         return 0;

      case IDICC_BTN_SAVE:
         m_canvas->onMessage( 0, IDDLG_KEYMAP_SAVE );
         return 0;

      case IDICC_BTN_EXIT:
         if( m_bindingsChanged )
         {
            m_exitConfirmPending = true;
            Console->setVariable( "$Dlg::Confirm", SimTagDictionary::getString( IDSTR_WARN_CFG_CHANGE ) );
            m_canvas->onMessage( 0, IDDLG_CONFIRM );
            return 0;
         }
         returnFromInputConfig();
         return 0;

      case IDICC_CBX_ACTION_MAP_TYPE:
         applyListSelectionToScriptField();
         break;

      case IDICC_BTN_HAT_MAKE:
      {
         GuiButton *button = dynamic_cast<GuiButton *>( m_canvas->getTopDialog()->findControlWithTag( IDICC_BTN_HAT_AXIS ) );
         button->m_checked = 0;
         button->setUpdate();
         buildInputConflictMessage( &m_binding.event );
         return 0;
      }

      case IDICC_BTN_HAT_AXIS:
      {
         GuiButton *button = dynamic_cast<GuiButton *>( m_canvas->getTopDialog()->findControlWithTag( IDICC_BTN_HAT_MAKE ) );
         button->m_checked = 0;
         button->setUpdate();
         buildInputConflictMessage( &m_second );
         return 0;
      }

      case IDICC_BTN_PNL_ACCEPT:
         if( handleInputConfigDialogAction( m_action ) )
         {
            GuiActionList *bindings = (GuiActionList *) m_canvas->getContentControl()->findControlWithTag( IDICC_ACTION_LIST );
            if( !bindings )
               return 0;
            if( m_selected )
            {
               bindings->removeSelectedBinding();
               m_selected = 0;
            }
            bindings->rebindInputEvent( &m_binding, m_hasAxis, m_axisScale );
            m_bindingsChanged = true;
            m_canvas->onMessage( this, IDDLG_CANCEL );
         }
         return 0;
   }

   refreshInputConfigButtons();
   return Responder::onMessage( sender, msg );
}

//@WRITTEN 0x0054aba0 SimGui::InputConfigDelegate::returnFromInputConfig
void InputConfigDelegate::returnFromInputConfig()
{
   bool fromSim = Console->getBoolVariable( "$Gui::InputConfigFromSim", false );
   if( fromSim )
   {
      Console->evaluate( "GoToSimRes();", false, 0, 0 );
      Console->setBoolVariable( "$Gui::ResumeNoFade", true );
      const char *config = Console->getVariable( "$Gui::ModifyInputConfig" );
      Console->setVariable( "$client::InputConfig", config );
      Console->evaluate( "exec(strcat(\"keymaps\\\\\", $client::InputConfig));", true, 0, 0 );
      ( (ActionCoordinator *) manager->findObject( ActionCoordinatorId ) )->returnToPlayScreen();
   }
   else
      m_canvas->onMessage( 0, IDGUI_OPTIONS );
}

//@WRITTEN 0x0054ac3c SimGui::InputConfigDelegate::readDialogTextInput
void InputConfigDelegate::readDialogTextInput()
{
   char name[ 128 ];
   GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( m_canvas->getTopDialog()->findControlWithTag( IDICC_EDT_SAVE ) );
   edit->getText( name );
   int length = strlen( name );
   if( length < 3 || stricmp( name + length - 3, ".cs" ) != 0 )
      strcat( name, ".cs" );
   Console->setVariable( "$Gui::ModifyInputConfig", name );

   char path[ 128 ];
   sprintf( path, "keyMaps\\%s", name );
   FileWStream out( true );
   if( !out.open( path ) )
   {
      Console->setVariable( "Dlg::Error", SimTagDictionary::getString( manager, IDSTR_KEYMAP_SAVE_FAIL ) );
      m_canvas->onMessage( 0, IDDLG_ERROR );
      return;
   }

   GuiActionList *bindings = (GuiActionList *) m_canvas->getContentControl()->findControlWithTag( IDICC_ACTION_LIST );
   if( !bindings )
      return;
   bindings->writeActionMapScript( out );
   out.close();
   loadModule( Console->getVariable( "$consoleWorld::appendedSearchPath" ) );
   m_bindingsChanged = false;
   m_canvas->onMessage( 0, IDDLG_OK );
}

//@WRITTEN 0x0054add0 SimGui::InputConfigDelegate::preRender
void InputConfigDelegate::preRender()
{
   if( Console->getBoolVariable( "$Gui::DelayedSave", false ) )
   {
      Console->setBoolVariable( "$Gui::DelayedSave", false );
      readDialogTextInput();
   }
   if( Console->getBoolVariable( "$Gui::DelayedWizard", false ) )
   {
      Console->setBoolVariable( "$Gui::DelayedWizard", false );
      rebuildInputConfigList( m_action );
   }
}

//@WRITTEN 0x0054ae34 SimGui::InputConfigDelegate::processQuery
bool InputConfigDelegate::processQuery( SimQuery *query )
{
   if( query->type == SimInputPriorityQueryType )
      return onSimInputPriorityQuery( static_cast<SimInputPriorityQuery *>( query ) );
   return Parent::processQuery( query );
}

//@WRITTEN 0x0054ae50 SimGui::InputConfigDelegate::processEvent
bool InputConfigDelegate::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      onEvent( SimInputEvent );
      default:
         return Parent::processEvent( event );
   }
}

//@WRITTEN 0x0054ae68 SimGui::InputConfigDelegate::onSimInputEvent
bool InputConfigDelegate::onSimInputEvent( const SimInputEvent *event )
{
   switch( event->deviceType )
   {
      case SI_MOUSE:
      case SI_KEYBOARD:
         if( event->deviceInst )
            return true;
   }

   switch( event->objType )
   {
      case SI_POV:
      case SI_XPOV:
      case SI_YPOV:
         return true;

      case SI_XAXIS:
      case SI_YAXIS:
      case SI_ZAXIS:
      case SI_RXAXIS:
      case SI_RYAXIS:
      case SI_RZAXIS:
      case SI_SLIDER:
         if( event->deviceType == SI_MOUSE )
         {
            if( event->objType == SI_XAXIS )
               g_inputMouseAccumX += (int)fabs( event->fValue );
            else if( event->objType == SI_YAXIS )
               g_inputMouseAccumY += (int)fabs( event->fValue );

            if( g_inputMouseAccumX < 150 && g_inputMouseAccumY < 150 )
               return false;

            g_inputMouseAccumX = 0;
            g_inputMouseAccumY = 0;
            break;
         }
         else
         {
            // The dead band between 0.2 and 0.8 is ignored.
            if( event->fValue > 0.2f && event->fValue < 0.8f )
               return true;

            bool seen = false;
            for( int i = 0; i < m_axisEvents.size(); i++ )
            {

               if( m_axisEvents[i].deviceType == event->deviceType && m_axisEvents[i].deviceInst == event->deviceInst &&
                   m_axisEvents[i].objInst == event->objInst && m_axisEvents[i].objType == event->objType )
               {
                  if( m_axisEvents[i].fValue < 0.2f && event->fValue > 0.8f )
                  {
                     seen = true;
                     break;
                  }
                  else if( m_axisEvents[i].fValue > 0.8f && event->fValue < 0.2f )
                  {
                     seen = true;
                     break;
                  }
                  else
                     return true;
               }
            }

            if( !seen )
            {
               m_axisEvents.push_back( *event );
               return true;
            }
         }
         break;

      case SI_KEY:
         if( event->action == SI_BREAK )
            return true;

         switch( event->objInst )
         {
            case DIK_ESCAPE:     // escape
            case DIK_LCONTROL:     // left control
            case DIK_GRAVE:
            case DIK_LSHIFT:     // left shift
            case DIK_RSHIFT:     // right shift
            case DIK_LMENU:     // left alt
            case DIK_RCONTROL:     // right control
            case DIK_RMENU:     // right alt
               return true;
         }
         break;
   }

   m_binding.event = *event;
   m_binding.event.fValue = 0;

   handleInputConfigDialogAction( m_action );

   SSIcActionMapType *record = findMapType( m_binding.action.action );
   bool bound = record ? record->axial.size() != 0 : false;

   if( isBindableActionRow( &m_binding.event ) && !bound )
   {
      Console->setVariable( "$Dlg::Error", SimTagDictionary::getString( IDSTR_ERR_NO_AXIS_INPUT ) );
      m_canvas->onMessage( 0, IDDLG_ERROR );
      return true;
   }

   switch( event->objType )
   {
      case SI_UPOV:
      case SI_DPOV:
      case SI_LPOV:
      case SI_RPOV:
         rebuildInputConfigList( bound ? 2 : 3 );
         break;

      default:
         rebuildInputConfigList( 3 );
         break;
   }

   return true;
}


//@WRITTEN 0x0054b1d8 SimGui::InputConfigDelegate::rebuildInputConfigList
// Shows the dialog page for step `mode` of the binding wizard (the control tags of the seven steps are in the table,
// one visible at a time) and fills the page's controls from the binding being edited.
void InputConfigDelegate::rebuildInputConfigList( WORD mode )
{
   Control *dialog = m_canvas->getTopDialog();
   if( dialog && dialog->getTag() == IDDLG_INPUT_WIZARD )
   {
      m_action = mode;
      for( int i = 0; i < 7; i++ )
      {
         if( g_inputConfigStepTags[ i ] )
         {
            Control *step = dialog->findControlWithTag( g_inputConfigStepTags[ i ] );
            step->setVisible( i == m_action );
            step->setUpdate();
         }
      }
      m_canvas->resetMouse();
      m_canvas->rebuildTabList();
      m_canvas->tabNext();

      switch( m_action )
      {
         case WizardPageAction:
         {
            GuiTextList *list = dynamic_cast<GuiTextList *>( dialog->findControlWithTag( IDICC_LST_ACTIONS ) );
            GuiActionList *bindings = (GuiActionList *) m_canvas->getContentControl()->findControlWithTag( IDICC_ACTION_LIST );
            if( bindings )
            {
               SSIcActionRecord *record = findActionByName( (const char *) bindings->getGroupAction() );
               int count = record->allowed.size();
               for( int i = 0; i < count; i++ )
                  list->addEntryBackTag( record->allowed[ i ] );
               list->sortListEntries();
               list->setSelectedIndex( 0 );
            }
            break;
         }

         case WizardPageDetect:
            m_newBinding = m_selected == 0;
            m_axisEvents.setSize( 0 );
            addToSet( SimInputConsumerSetId );
            break;

         case WizardPageHat:
         {
            char text[ 256 ];
            GuiButton *button = dynamic_cast<GuiButton *>( dialog->findControlWithTag( IDICC_BTN_HAT_MAKE ) );
            sprintf( text, "%s, ", formatEntryCount( &m_binding.event ) );
            strcat( text, formatEntryText( &m_binding.event ) );
            button->setText( text );
            button->onAction();
            buildInputConflictMessage( &m_binding.event );

            button = dynamic_cast<GuiButton *>( dialog->findControlWithTag( IDICC_BTN_HAT_AXIS ) );
            m_second = m_binding.event;
            switch( m_binding.event.objType )
            {
               case SI_UPOV:
               case SI_DPOV:
                  m_second.action = SI_MOVE;
                  m_second.objType = SI_YPOV;
                  break;
               case SI_LPOV:
               case SI_RPOV:
                  m_second.action = SI_MOVE;
                  m_second.objType = SI_XPOV;
                  break;
            }
            sprintf( text, "%s, ", formatEntryCount( &m_second ) );
            strcat( text, formatEntryText( &m_second ) );
            strcat( text, " " );
            strcat( text, SimTagDictionary::getString( IDSTR_IC_AXIS ) );
            button->setText( text );
            break;
         }

         case WizardPageConflict:
         {
            char text[ 512 ];
            char heading[ 512 ];
            isBindableActionRow( &m_binding.event );
            GuiTextWrap *title = dynamic_cast<GuiTextWrap *>( dialog->findControlWithTag( IDSTR_IC_ASK_ACCEPT ) );
            sprintf( text, SimTagDictionary::getString( m_selected == 0 ? IDSTR_IC_ASK_ACCEPT : IDSTR_IC_ASK_EDIT_ACCEPT ), SimTagDictionary::getString( m_binding.action.action ) );
            title->setText( text );

            SimpleText *countText = dynamic_cast<SimpleText *>( dialog->findControlWithTag( IDICC_TXT_DEVICE ) );
            countText->setText( formatEntryCount( &m_binding.event ) );
            SimpleText *entryText = dynamic_cast<SimpleText *>( dialog->findControlWithTag( IDICC_TXT_OBJ ) );
            entryText->setText( formatEntryText( &m_binding.event ) );

            m_mapType = findMapType( m_binding.action.action );
            int pages;
            // Stable build (memstar ExeFixes.cpp:1048 keymap editor fix): an action with no registered map type (a
            // bindCommand() keybind) leaves m_mapType 0; it then has no page buttons.
            if( !m_mapType )
               pages = 0;
            else if( isBindableActionRow( &m_binding.event ) )
#line 581
               pages = m_mapType->axial.size();
            else
               pages = m_mapType->buttons.size();

            GuiTextWrap *pageText = dynamic_cast<GuiTextWrap *>( dialog->findControlWithTag( IDSTR_IC_ASK_MULT_ACTION ) );
            pageText->setVisible( pages != 1 );
            if( pageText->isVisible() )
            {
               sprintf( heading, SimTagDictionary::getString( IDSTR_IC_ASK_MULT_ACTION ), SimTagDictionary::getString( m_binding.action.action ) );
               pageText->setText( heading );
               createPageButtons( dialog, pages );
               title->position.y = 0x18;
               countText->position.y = 0x39;
               entryText->position.y = 0x48;
            }
            else
            {
               createPageButtons( dialog, 0 );
               title->position.y = 0x7c;
               countText->position.y = 0x9d;
               entryText->position.y = 0xac;
            }

            if( m_newBinding )
            {
               m_newBinding = false;
               readInputModifierFlagsFromDialog( 0 );
            }
            else
               refreshInputBindingRows( m_mapType );
            buildInputConflictMessage( &m_binding.event );
            break;
         }

         case WizardPageValues:
         {
            char text[ 80 ];
            SimpleText *label = dynamic_cast<SimpleText *>( dialog->findControlWithTag( IDSTR_IC_MAKE ) );
            label->setVisible( m_hasAxis );
            label->setUpdate();
            label = dynamic_cast<SimpleText *>( dialog->findControlWithTag( IDSTR_IC_BREAK ) );
            label->setVisible( m_hasAxis );
            label->setUpdate();
            label = dynamic_cast<SimpleText *>( dialog->findControlWithTag( IDSTR_IC_VALUE ) );
            label->setVisible( !m_hasAxis );
            label->setUpdate();

            GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( dialog->findControlWithTag( IDICC_EDT_MAKE ) );
            sprintf( text, "%.1f", m_binding.action.fValue );
            edit->setText( text );
            edit = dynamic_cast<GuiTextEdit *>( dialog->findControlWithTag( IDICC_EDT_BREAK ) );
            edit->setVisible( m_hasAxis );
            edit->setUpdate();
            if( m_hasAxis )
            {
               sprintf( text, "%.1f", m_axisScale );
               edit->setText( text );
            }
            break;
         }

         case WizardPageScale:
         {
            char text[ 80 ];
            GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( dialog->findControlWithTag( IDICC_EDT_SCALE ) );
            sprintf( text, "%.1f", m_binding.action.scale );
            edit->setText( text );
            edit = dynamic_cast<GuiTextEdit *>( dialog->findControlWithTag( IDICC_EDT_DEADZONE ) );
            sprintf( text, "%.1f", m_binding.action.deadZone );
            edit->setText( text );

            GuiButton *button = dynamic_cast<GuiButton *>( dialog->findControlWithTag( IDICC_BTN_CENTERED ) );
            bool center = m_binding.flags.test( SimActionFlagCenter );
            button->m_checked = center;
            button->setUpdate();
            button = dynamic_cast<GuiButton *>( dialog->findControlWithTag( IDICC_BTN_FLIPPED ) );
            bool flip = m_binding.flags.test( SimActionFlagFlip );
            button->m_checked = flip;
            button->setUpdate();
            button = dynamic_cast<GuiButton *>( dialog->findControlWithTag( IDICC_BTN_LINEAR ) );
            bool linear = !( m_binding.flags.test( SimActionFlagSquare ) || m_binding.flags.test( SimActionFlagCube ) );
            button->m_checked = linear;
            button->setUpdate();
            button->m_unidentifiedFlagC = true;
            button = dynamic_cast<GuiButton *>( dialog->findControlWithTag( IDICC_BTN_SQUARED ) );
            bool square = m_binding.flags.test( SimActionFlagSquare );
            button->m_checked = square;
            button->setUpdate();
            button->m_unidentifiedFlagC = true;
            button = dynamic_cast<GuiButton *>( dialog->findControlWithTag( IDICC_BTN_CUBED ) );
            bool cube = m_binding.flags.test( SimActionFlagCube );
            button->m_checked = cube;
            button->setUpdate();
            button->m_unidentifiedFlagC = true;
            break;
         }
      }
   }
}

//@WRITTEN 0x0054bcbc SimGui::InputConfigDelegate::readInputModifierFlagsFromDialog
// Loads the binding's flags, dead zone and scale from row `row` of the map type's registry entries (the axial entries
// for an event that can be bound to an axis, the button entries otherwise).
void InputConfigDelegate::readInputModifierFlagsFromDialog( Int32 row )
{
   Control *dialog = m_canvas->getTopDialog();
   if( !dialog || dialog->getTag() != IDDLG_INPUT_WIZARD )
      return;
   // Stable build (memstar ExeFixes.cpp:1066): no map type for the action (bindCommand() keybind): nothing to read.
   if( !m_mapType )
#line 688
      return;
   if( isBindableActionRow( &m_binding.event ) )
   {
      SSIcAxialEntry *entry = &m_mapType->axial[ row ];
      m_binding.flags.clear();
      if( entry->axisFlipped )
         m_binding.flags.set( SimActionFlagFlip );
      if( entry->centered )
         m_binding.flags.set( SimActionFlagCenter );
      m_binding.action.deadZone = 0;
      if( entry->deadzone != 0 )
      {
         m_binding.flags.set( SimActionFlagDeadZone );
         m_binding.action.deadZone = entry->deadzone;
      }
      m_binding.action.scale = 1.0f;
      if( entry->scale != 0 )
      {
         m_binding.flags.set( SimActionFlagScale );
         m_binding.action.scale = entry->scale;
      }
      switch( entry->rangeType )
      {
         case CurveSquare:
            m_binding.flags.set( SimActionFlagSquare );
            break;
         case CurveCube:
            m_binding.flags.set( SimActionFlagCube );
            break;
      }
      m_binding.action.fValue = 0;
      m_hasAxis = false;
      return;
   }
   SSIcButtonEntry *entry = &m_mapType->buttons[ row ];
   m_binding.flags.clear();
   m_binding.flags.set( SimActionFlagValue );
   m_hasAxis = entry->makeBreakPaired;
   m_axisScale = entry->breakValue;
   m_binding.action.fValue = entry->makeValue;
   m_binding.action.scale = 1.0f;
   m_binding.action.deadZone = 0;
}

//@WRITTEN 0x0054bde0 SimGui::InputConfigDelegate::refreshInputBindingRows
// Checks the page button whose registry entry matches the binding being edited and clears the rest.
void InputConfigDelegate::refreshInputBindingRows( SSIcActionMapType *record )
{
   Control *dialog = m_canvas->getTopDialog();
   if( dialog && dialog->getTag() == IDDLG_INPUT_WIZARD )
   {
      Control *pages = dialog->findControlWithTag( IDICC_GRP_ACTION_CHECKBOXES );
      int match = findDuplicateBindingInRow( record, &m_binding, m_hasAxis, m_axisScale );
      int index = 0;
      for( Control::iterator i = pages->begin(); i < pages->end(); i++, index++ )
      {
         GuiButton *button = (GuiButton *) *i;
         bool checked = index == match;   // a named bool keeps the comparison result in the original register
         button->m_checked = checked;
         button->setUpdate();
      }
   }
}

//@WRITTEN 0x0054be64 SimGui::InputConfigDelegate::createPageButtons
// Makes the page container hold `count` check-box buttons (adding any that are missing), titles the first `count` with the
// registry entries' texts and hides the rest, stacks them top to bottom and centres the column on the widest check box.
void InputConfigDelegate::createPageButtons( Control *dialog, Int32 count )
{
   Control *pages = dialog->findControlWithTag( IDICC_GRP_ACTION_CHECKBOXES );
   pages->position.x = 0;
   pages->extent.x = pages->getParent()->extent.x;
   pages->resize( pages->position, pages->extent );

   for( int missing = count - pages->size(); missing > 0; missing-- )
   {
      GuiButton *button = new GuiButton;
      manager->addObject( button );
      button->applyControlStateAppearance( GUI_BUTTON_MODE_CHECK_BOX_ALT );
      button->m_unidentifiedFlagC = true;
      pages->addObject( button );
   }

   Point2I pos( 0, 0 );
   int index = 0;
   int widest = 0;
   for( Control::iterator i = pages->begin(); i < pages->end(); i++, index++ )
   {
      GuiButton *button = (GuiButton *) *i;
      button->position = pos;
      pos.y += button->extent.y + 5;
      button->extent.x = pages->extent.x;
      button->m_chatEntryClientId = index;
      button->message = IDICC_GRP_ACTION_CHECKBOXES;
      button->m_checked = index == 0;
      button->setUpdate();
      if( index < count )
      {
         button->setVisible( true );
         if( isBindableActionRow( &m_binding.event ) )
            button->setText( m_mapType->axial[ index ].moreInfoDesc );
         else
            button->setText( m_mapType->buttons[ index ].moreInfoDesc );
         int width = button->getCheckBoxWidth();
         if( width > widest )
            widest = width;
      }
      else
         button->setVisible( false );
   }

   pos.x = ( pages->extent.x - widest ) / 2;
   for( Control::iterator i = pages->begin(); i < pages->end(); i++, index++ )
   {
      GuiButton *button = (GuiButton *) *i;
      button->position.x = pos.x;
      button->resize( button->position, button->extent );
      button->setUpdate();
   }
   pages->setUpdate();
}

//@WRITTEN 0x0054c08c SimGui::InputConfigDelegate::handleInputConfigDialogAction
bool InputConfigDelegate::handleInputConfigDialogAction( short action )
{
   Control *dialog = m_canvas->getTopDialog();
   if( !dialog || dialog->getTag() != IDDLG_INPUT_WIZARD )
      return false;

   switch( action )
   {
      case WizardPageAction:
      {
         GuiTextList *list = dynamic_cast<GuiTextList *>( dialog->findControlWithTag( IDICC_LST_ACTIONS ) );
         m_binding.action.action = list->getSelectedStdTag();
         return true;
      }

      case WizardPageDetect:
         removeFromSet( SimInputConsumerSetId );
         return true;

      case WizardPageHat:
      {
         GuiButton *button = dynamic_cast<GuiButton *>( dialog->findControlWithTag( IDICC_BTN_HAT_MAKE ) );
         if( !button->m_checked )
            m_binding.event = m_second;
         return true;
      }

      case WizardPageValues:
      {
         char text[ 80 ];
         float value;
         GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( dialog->findControlWithTag( IDICC_EDT_MAKE ) );
         edit->getText( text );
         if( !validateNumericFieldOrError( text, IDICC_EDT_MAKE, &value ) )
            return false;
         m_binding.action.fValue = value;
         m_binding.flags.set( SimActionFlagValue, m_hasAxis || m_binding.action.fValue != 0.0f );
         if( m_hasAxis )
         {
            edit = dynamic_cast<GuiTextEdit *>( dialog->findControlWithTag( IDICC_EDT_BREAK ) );
            edit->getText( text );
            if( !validateNumericFieldOrError( text, IDICC_EDT_BREAK, &value ) )
               return false;
            m_axisScale = value;
         }
         return true;
      }

      case WizardPageScale:
      {
         char text[ 80 ];
         float value;
         GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( dialog->findControlWithTag( IDICC_EDT_SCALE ) );
         edit->getText( text );
         if( !validateNumericFieldOrError( text, IDICC_EDT_SCALE, &value ) )
            return false;
         m_binding.action.scale = value;
         m_binding.flags.set( SimActionFlagScale, m_binding.action.scale != 1.0f );
         edit = dynamic_cast<GuiTextEdit *>( dialog->findControlWithTag( IDICC_EDT_DEADZONE ) );
         edit->getText( text );
         if( !validateNumericFieldOrError( text, IDICC_EDT_DEADZONE, &value ) )
            return false;
         m_binding.action.deadZone = value;
         m_binding.flags.set( SimActionFlagDeadZone, m_binding.action.deadZone != 0.0f );
         GuiButton *button = dynamic_cast<GuiButton *>( dialog->findControlWithTag( IDICC_BTN_CENTERED ) );
         m_binding.flags.set( SimActionFlagCenter, button->m_checked );
         button = dynamic_cast<GuiButton *>( dialog->findControlWithTag( IDICC_BTN_FLIPPED ) );
         m_binding.flags.set( SimActionFlagFlip, button->m_checked );
         button = dynamic_cast<GuiButton *>( dialog->findControlWithTag( IDICC_BTN_SQUARED ) );
         m_binding.flags.set( SimActionFlagSquare, button->m_checked );
         button = dynamic_cast<GuiButton *>( dialog->findControlWithTag( IDICC_BTN_CUBED ) );
         m_binding.flags.set( SimActionFlagCube, button->m_checked );
         break;
      }
   }
   return true;
}

//@WRITTEN 0x0054c588 SimGui::InputConfigDelegate::validateNumericFieldOrError
bool InputConfigDelegate::validateNumericFieldOrError( const char *text, Int32 tag, float *value )
{
   if( sscanf( text, "%f", value ) == 0 )
   {
      switch( tag )
      {
         case IDICC_EDT_MAKE:
            Console->setVariable( "$Dlg::Error", SimTagDictionary::getString( IDSTR_IC_ERR_MAKE_FIELD ) );
            break;
         case IDICC_EDT_BREAK:
            Console->setVariable( "$Dlg::Error", SimTagDictionary::getString( IDSTR_IC_ERR_BREAK_FIELD ) );
            break;
         case IDICC_EDT_DEADZONE:
            Console->setVariable( "$Dlg::Error", SimTagDictionary::getString( IDSTR_IC_ERR_DEADZONE_FIELD ) );
            break;
         case IDICC_EDT_SCALE:
            Console->setVariable( "$Dlg::Error", SimTagDictionary::getString( IDSTR_IC_ERR_SCALE_FIELD ) );
            break;
      }
      m_canvas->onMessage( this, IDDLG_ERROR );
      return false;
   }
   return true;
}

//@WRITTEN 0x0054c654 SimGui::InputConfigDelegate::buildInputConflictMessage
// Names every binding the captured input would displace in $Dlg::InputConflict and raises the confirmation dialog.
void InputConfigDelegate::buildInputConflictMessage( SimInputEvent *input )
{
   Control *dialog = m_canvas->getTopDialog();
   if( !dialog || dialog->getTag() != IDDLG_INPUT_WIZARD )
      return;

   GuiActionList *bindings = (GuiActionList *) m_canvas->getContentControl()->findControlWithTag( IDICC_ACTION_LIST );
   if( !bindings )
      return;

   Vector<InputBindingConflict> found( 5 );
   if( bindings->findConflictingBinding( input, &found ) )
   {
      if( found.size() == 1 && found[ 0 ].action == m_binding.action.action )
         return;

      char message[ 1024 ];
      strcpy( message, SimTagDictionary::getString( IDSTR_IC_WARN_CONFLICT ) );
      for( int i = 0; i < found.size(); i++ )
      {
         char line[ 256 ];
         const char *actionName = SimTagDictionary::getString( found[ i ].action );
         sprintf( line, SimTagDictionary::getString( IDSTR_IC_WARN_CONFLICT_MID ), actionName, found[ i ].groupAction );
         strcat( message, line );
      }
      strcat( message, SimTagDictionary::getString( IDSTR_IC_WARN_CONFLICT_END ) );
      Console->setVariable( "$Dlg::InputConflict", message );
      m_canvas->onMessage( 0, IDDLG_INPUT_CONFLICT );
   }
}

//@WRITTEN 0x0054c7c0 SimGui::InputConfigDelegate::onAdd
bool InputConfigDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   return true;
}

// The original takes newGui's address and drops it: the parameter is homed at entry (pushed and stored at entry)
// and never read.  bcc32 marks a parameter so only for an address or reference that is evaluated and dropped
// (reference/BCC32-ALLOCATOR.md, "Every address node"); which statement the studio had is not known, so it is written as the plain one
// (maintainer's ruling, 2026-12-09).  MapViewDelegate::onNewContentControl is the same case.
//@WRITTEN 0x0054c7fc SimGui::InputConfigDelegate::onNewContentControl
void InputConfigDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   &newGui;                 // see above: the address taken, nothing else
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   populateInputConfigList();
   applyListSelectionToScriptField();
   refreshInputConfigButtons();
}

//@WRITTEN 0x0054c830 SimGui::InputConfigDelegate::onDialogPush
void InputConfigDelegate::onDialogPush( Control *oldTopGui, Control *dialogGui, Int32 message )
{
   if( dialogGui->getTag() == IDDLG_KEYMAP_SAVE )
   {
      GuiTextList *list = dynamic_cast<GuiTextList *>( dialogGui->findControlWithTag( IDICC_LST_KEY_MAPS ) );
      if( list )
      {
         WIN32_FIND_DATA found;
         HANDLE find = FindFirstFile( "KeyMaps\\*.cs", &found );
         if( find != INVALID_HANDLE_VALUE )
         {
            do
            {
               if( found.cFileName[ 0 ] != '_' )
                  list->addEntryBack( found.cFileName );
            } while( FindNextFile( find, &found ) );
         }
      }
      GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( dialogGui->findControlWithTag( IDICC_EDT_SAVE ) );
      edit->setText( Console->getVariable( "$Gui::ModifyInputConfig" ) );
   }
   else if( dialogGui->getTag() == IDDLG_INPUT_WIZARD )
      Console->setBoolVariable( "$Gui::DelayedWizard", true );
}

//@WRITTEN 0x0054c93c SimGui::InputConfigDelegate::onDialogPop
Int32 InputConfigDelegate::onDialogPop( Control *dialogGui, Int32 message )
{
   if( dialogGui->getTag() == IDDLG_CONFIRM && message == IDDLG_OK )
   {
      if( m_exitConfirmPending )
         returnFromInputConfig();
      else
         Console->setBoolVariable( "$Gui::DelayedSave", true );
      return 0;
   }

   m_exitConfirmPending = false;
   if( dialogGui->getTag() == IDDLG_ERROR )
   {
      TextWrap *text = dynamic_cast<TextWrap *>( dialogGui->findControlWithTag( IDERD_TXT ) );
      if( strcmp( text->getText(), SimTagDictionary::getString( IDSTR_ERR_NO_AXIS_INPUT ) ) == 0 )
         Console->setBoolVariable( "$Gui::DelayedWizard", true );
   }
   return 0;
}

};

// InputConfigDelegate is registered under the name "SimGui::InputConfigDelegate", tag 'DGic', from
// outside the namespace, as ssWaitRoomDelegate.cpp explains.
// Registered in ssDelegateRegistrations.cpp, with the shell's other delegates.

