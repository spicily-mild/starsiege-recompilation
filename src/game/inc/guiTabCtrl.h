#ifndef _SSGUITABCTRL_H_
#define _SSGUITABCTRL_H_


//
// SimGui::GuiTabCtrl ('GTcl', original) as this tree names it, GuiTabCtrl.  The class used to be declared inside simGuiPersTags.cpp; it
// is a header so WaitRoomDelegate::onNewContentControl (ssWaitRoomDelegate.cpp) can cast to it and call setPanelFlagAndStamp.  Members are defined in
// simGuiPersTags.cpp.
//
#include <simResource.h>
#include <g_barray.h>
#include <inspect.h>
#include "simGuiSimpleText.h"
#include "ssTags.h"

namespace SimGui
{
   // PK0136. GuiTabCtrl IS SimGui::GuiTabCtrl (sizeof 0x35c),
   // so its members now sit at the original offsets. Evidence: the constructor writes
   // 0x2e0 (1), 0x2e4/0x2e8 (0), 0x2ec (0x222de), 0x344 (-4), 0x348, 0x34c, 0x350, 0x354..0x357;
   // another routine writes 0x358; setDisplayNameFromTag strncpy's 0x4f bytes to 0x2f0 and
   // zeroes 0x33f; tpcDtorCount 22 decodes Resource<GFXBitmapArray> at 0x2e4 and 0x2e8.  read
   // stores 0x2ec, 0x2e0 (through a temporary) and 0x350, discarding its other nine
   // values; the stream consumed is the same twelve dwords the stand-in read into m_r[12].
   class GuiTabCtrl : public SimpleText
   {
   public:
      Int32                    m_displayMode;   // setPanelDisplayMode's argument
      Resource<GFXBitmapArray> m_tabFrames;     // tpcDtMembers; the tab body, by display mode (IDPBA_TAB* 0x29828 / 0x29829)
      Resource<GFXBitmapArray> m_iconFrames;    // tpcDtMembers; the label bitmaps from m_bitmapTag
      Int32                    m_nameTag;       // the label's tag (inspect range 0x1fbd0..0x222df)
      char                     m_name[ 80 ];    // strncpy 0x4f, then NUL-terminated
      Int32                    m_reservedBeforeGap;           // never read
      Int32                    m_nameLineGap;           // ctor -4
      bool                     m_wasActive;           // ctor 0
      Int32                    m_reservedAfterActive;           // ctor 0
      Int32                    m_bitmapTag;     // the IDPBA_TAB* bitmap-array tag
      bool                     m_selected;      // set by onAction, cleared by 0x22665
      bool                     m_disabled;           // ctor 0
      bool                     m_panelFlag;           // ctor 0; stores its argument
      bool                     m_panelFlagShown;
      SimTime                  m_panelFlagTime;           // stores; onPreRender subtracts it as a float
      DECLARE_PERSISTENT(GuiTabCtrl);
      GuiTabCtrl();
      Persistent::Base::Error write(StreamIO &sio, int version, int user);
      Persistent::Base::Error read(StreamIO &sio, int version, int user);
      void setPanelDisplayMode(Int32 mode);
      void setDisplayNameFromTag(const char *name);
      void reloadTabFramesFromTag(Int32 tag);
      void reloadIconFramesFromTag(Int32 tag);
      bool onAdd();
      void onPreRender();
      bool pointInControl(Point2I &pt);
      void onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
      void setPanelFlagAndStamp(bool flag);                                  // called by WaitRoomDelegate::onNewContentControl
      void inspectRead(Inspect *insp);
      void inspectWrite(Inspect *insp);

      // Round 12C.  GuiTabCtrl::onAction -- vtable slot 54 (
      // the slot OptionsDelegate's focus helper calls): tell the sibling tabs, tell the
      // parent, mark this one selected, then the plain ActiveCtrl::onAction, whose
      // message (the tab's tag, 0x23155 for general) walks the responder chain to the delegate.
      // The parent is read unchecked; a tab always has one.
      // Original has it out of line: defined at the end of simGuiPersTags.cpp.
      void onAction();

      // GuiTabCtrl::onMessage (responder thunk): 0x22665 deselects;
      // Every message is swallowed (returns msg, never forwards).  So the sibling broadcast above
      // stops at the other tabs.
      DWORD onMessage(SimObject *, DWORD msg);
   };

}  // namespace SimGui

#endif
