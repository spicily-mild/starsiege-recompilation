#ifndef _MISSIONOBJECTLIST_H_
#define _MISSIONOBJECTLIST_H_

#include "simGuiTextList.h"
#include "simGuiTextEdit.h"
#include "simGuiTestButton.h"
#include "simGuiTestCheck.h"
#include "simGuiTestRadial.h"
#include "simGuiScrollCtrl.h"

//------------------------------------------------------------------

class METextList : public SimGui::TextList
{
   typedef SimGui::TextList Parent;
public:
   void setCellSize( Point2I & size ){ cellSize = size; }
   void getCellSize( Point2I & size ){ size = cellSize; }
   bool onAdd();
   void onPreRender(void);
   bool becomeFirstResponder();
   DECLARE_PERSISTENT(METextList);
};

//------------------------------------------------------------------

class MEButton : public SimGui::TestButton
{
   typedef SimGui::TestButton Parent;
public:
   bool onAdd();
   bool becomeFirstResponder();
   DECLARE_PERSISTENT(MEButton);
};

//------------------------------------------------------------------

class MEPopup : public SimGui::SimpleText
{
   typedef SimGui::SimpleText Parent;
   struct Entry
   {
      char buf[256];
      int id;
   };

   Vector<Entry> entries;
   int selIndex;
   int width;
   METextList *tl;
   static bool consoleFunctionsAdded;
public:
   bool onAdd();
   bool becomeFirstResponder();

   void addEntry(const char *buf, int id);
   void onRender(GFXSurface *sfc, Point2I offset, const Box2I & box);
   void onAction();
   void clear();

   int getSelected();
   void setSelected(int id);
   void popupWillClose();
   const char *getScriptValue();

   DECLARE_PERSISTENT(MEPopup);
};

class MEPopupBkgnd : public SimGui::Control
{
   typedef SimGui::Control Parent;
   MEPopup *popup;
public:
   void setPopup(MEPopup *popup);
   void onDeleteNotify(SimObject *obj);
   void onMouseDown(const SimGui::Event &event);
   DWORD onMessage(SimObject *, DWORD msg);
};

//------------------------------------------------------------------

class MEPopupButton : public MEPopup
{
      typedef MEPopup Parent;
      bool  mCurrent;

   public:
      MEPopupButton() : mCurrent( false ){}
      void setCurrent( bool b ){ mCurrent = b; }
      bool isCurrent(){ return( mCurrent ); }
      void makeCurrent();
      void onRightMouseDown( const SimGui::Event & event );
      void onRightMouseUp( const SimGui::Event & event );
      void onRightAction();
      void onAction();
      bool onAdd();
      void onRender(GFXSurface *sfc, Point2I offset, const Box2I & box);
      DECLARE_PERSISTENT(MEPopupButton);
};

//------------------------------------------------------------------

class MECheck : public SimGui::TestCheck
{
   typedef SimGui::TestCheck Parent;
public:
   bool onAdd();
   bool becomeFirstResponder();
   DECLARE_PERSISTENT(MECheck);

};

//------------------------------------------------------------------

class MERadio : public SimGui::TestRadial
{
   typedef SimGui::TestRadial Parent;
public:
   bool onAdd();
   bool becomeFirstResponder();
   DECLARE_PERSISTENT(MERadio);

};

//------------------------------------------------------------------

class METextEdit : public SimGui::TextEdit
{
   typedef SimGui::TextEdit Parent;
public:
   bool onAdd();
   void onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
   void onKeyDown(const SimGui::Event &event);
   DECLARE_PERSISTENT(METextEdit);
};

//------------------------------------------------------------------

class MEInspectTagList : public SimGui::Control
{
   typedef SimGui::Control Parent;
   bool locked;
public:
   enum
   {
      MaxWidth = 120,
      MaxNameLen = 256,
   };

   struct Entry
   {
      char name[MaxNameLen + 1];
      int y;
      int strWidth;
      SimGui::Control *ectrl;
      const char *getValue();
   };

   Vector<Entry> entries;
   Resource<GFXFont> font;

   bool onAdd();
   void addDescription(int y, const char *tagStr, const char *stbuf, int type);
   MEPopup *addComboBox(int y, const char *tagStr);
   void addDesFinished();

   void reset(bool in_locked);
   virtual void onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);

   DECLARE_PERSISTENT(MEInspectTagList);
};

//------------------------------------------------------------------

class MEObjectList : public SimGui::ArrayCtrl
{
   typedef SimGui::ArrayCtrl Parent;
   Resource<GFXFont> hFont;
   Resource<GFXFont> hSelFont;
   MEInspectTagList *itl;

   struct DOEntry
   {
      int level;
      SimObject *object;
      bool lastInGroup;
      int parentIndex;
      DOEntry(int in_level, SimObject *in_object, bool in_last, int in_pi)
         { level = in_level; object = in_object; lastInGroup = in_last; parentIndex = in_pi; }
   };

   Vector<DOEntry> displayObjects;
   Resource<GFXBitmapArray> bma;
   Resource<GFXBitmapArray> selbma;
   Inspect inspector;
   struct GroupEntry
   {
      SimGroup *group;
      int displayWorld;
   };

   Vector<GroupEntry> displayGroups;
   SimObject *inspectObject;

   enum
   {
      SingleSelect = 0,
      GroupRecurse = 1,
   };
   int selMode;

	enum BitmapIndices
	{
		BmpNone = -1,
		BmpChildAbove,
		BmpChildBelow,
		BmpChildBetween,

		BmpParentOpen,
		BmpParentOpenAbove,
		BmpParentOpenBelow,
		BmpParentOpenBetween,

		BmpParentClosed,
		BmpParentClosedAbove,
		BmpParentClosedBelow,
		BmpParentClosedBetween,

		BmpParentContinue,

		BmpCount,
	};

public:
   MEObjectList();
   ~MEObjectList();
   bool onAdd();
   void onWake();

	bool becomeFirstResponder() { return FALSE; }
   void onMouseDown(const SimGui::Event &event);

   void addDisplayGroup(int world, SimGroup *group);
   void buildObjectDisplayList(SimGroup *, int, int);
   void onPreRender();
   void onRenderCell(GFXSurface *sfc, Point2I offset, Point2I cell, bool selected, bool mouseOver);
   void inspect(SimObject *);
   int addInspectComboBox(int y, int tagDes, MEPopup **tl);
   int addInspectControl(int y, int tagDes, const char *buf, int type);

   void apply();
   void onDeleteNotify(SimObject *object);

   void setSelMode(int mode) { selMode = mode; }
   void clearSelection();
   void selectObject(int world, const char *object);
   void unselectObject(int world, const char *object);
   void expandToObject(int world, const char *object);
   void selectObject(SimObject *object);
   void unselectObject(SimObject *object);
   void clearDisplayGroups();

   DECLARE_PERSISTENT(MEObjectList);
};

#endif
