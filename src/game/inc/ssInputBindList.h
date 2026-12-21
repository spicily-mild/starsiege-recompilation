//
// ssInputBindList.h -- the binding-list control and the input-event text helpers of the input-configuration screen.
//
#ifndef _SSINPUTBINDLIST_H_
#define _SSINPUTBINDLIST_H_

#include <ssShellControls.h>
#include <simAction.h>
#include <simInput.h>
#include <filstrm.h>
#include <tVector.h>
#include "inputConfigDelegate.h"

namespace SimGui
{

class GuiActionList;


struct InputBindingConflict;

// SimGui::GuiActionList (sizeof 0x378, tag 'Gsal'): the binding-list control of inputconfig.gui (tag 0x234df), a
// GuiFancyList of four columns (action, device, binding, advanced).  Its groups are the registry's action maps, one per action
// record, loaded by onAdd.  The ctor is defined with this module's code; the persistence registration stays in simGuiPersTags.cpp.
class GuiActionList : public GuiFancyList
{
   typedef GuiFancyList Parent;
public:
   // One action's group of rows: the action map (a locked resource), the number of rows still shown (a make/break pair
   // is one), the action tag and the group's display name.  extraDataA of a node is its make/break partner.  Nested:
   // the type descriptor names "Vector<SimGui::GuiActionList::Category *>".
   struct Category
   {
      Resource<SimActionMap> map;
      Int32              rowCount;
      Int32              action;
      const char        *name;
   };

   Category         *m_exitGroup;     // the group of the "General" map (the exit binding lives there)
   Vector<Category *> m_groups;       // one per registry record
   Category         *m_group;         // the group selectBindingRowByAction chose

   DECLARE_PERSISTENT( GuiActionList );                    // tag 'Gsal'
   GuiActionList();
   bool onAdd();
   void sortEntries();
   void onRemove();
   void onWake();
   void drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row );
   const char *formatEntryStats( InputBinding *row );
   void loadActionMaps();
   InputBinding *getSelectedBindingRecord();
   void selectBindingRowByAction( Int32 action );
   void linkMakeBreakBindings( Category *group );
   void removeSelectedBinding();
   void rebindInputEvent( InputBinding *binding, bool axis, float scale );
   void writeActionMapScript( FileWStream &stream );
   void bindActionRowText( InputBinding *row );
   bool findConflictingBinding( const SimInputEvent *event, Vector<InputBindingConflict> *found );
   void copyBindingFromMatchedAction( Category *group, Vector<InputBindingConflict> *found, const SimInputEvent *event );
   Int32 getGroupAction();
};

// A binding that conflicts with one being made: findConflictingBinding fills a Vector of these (0x3c bytes).
struct InputBindingConflict
{
   Int32                    groupAction;  // the action tag of the group the binding is in
   Int32                    action;       // the action tag of the conflicting binding
   GuiActionList::Category *group;        // the group the conflicting binding is in
   SimInputEvent            event;
};

// The text a binding row shows for an input event: its device and object number ("Joystick 1, "), then what it is
// ("Button 3") -- both into one shared static buffer.
const char *formatEntryCount( const SimInputEvent *event );
const char *formatEntryText( const SimInputEvent *event );
void buildModifierDescription( const SimInputEvent *event );

// a captured event can be bound unless it is a plain button or one of the POV directions and the key.
bool isBindableActionRow( const SimInputEvent *row );

// the index of the registry entry whose modifiers (or, for a button, device and value) match the row, or -1.
int findDuplicateBindingInRow( SSIcActionMapType *record, SimActionMap::Node *row, bool hasAxis, float scale );

};

#endif
