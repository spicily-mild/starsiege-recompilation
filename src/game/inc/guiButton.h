#ifndef _SS_GUI_BUTTON_H_
#define _SS_GUI_BUTTON_H_

#include <simGuiSimpleText.h>
#include <simGuiCanvas.h>
#include <simResource.h>
#include <g_barray.h>
#include <g_font.h>
#include <console.h>
#include <ssTags.h>

// The original button constructor assigns this tag to its five font-name fields.
// GuiChatController assigns this action message to each remote-player button.
// GuiButton::onAdd loads the base frame array and default font from these tags.
// GuiButton's original nine-entry render and appearance mode table.  In
// btn_crnr.pba, modes 2/0/1 use 10x17, 13x21, and 15x27 caps respectively.
#define GUI_BUTTON_MODE_PANEL_SMALL     2
#define GUI_BUTTON_MODE_PANEL_MEDIUM    0
#define GUI_BUTTON_MODE_PANEL_LARGE     1
#define GUI_BUTTON_MODE_MOUNT_SIZE      3
#define GUI_BUTTON_MODE_CHECK_BOX       4
#define GUI_BUTTON_MODE_FOCUSABLE       5
#define GUI_BUTTON_MODE_BITMAP_FRAME    6
#define GUI_BUTTON_MODE_WRAPPED_TEXT    7
#define GUI_BUTTON_MODE_CHECK_BOX_ALT   8
#define GUI_BUTTON_WRAPPED_TEXT_WIDTH_INSET 10
#define GUI_BUTTON_WRAPPED_TEXT_TOP_INSET 5
#define GUI_BUTTON_WRAPPED_TEXT_LINE_BUFFER_SIZE 256
#define GUI_BUTTON_WRAPPED_BORDER_FOCUSED_COLOR 0xec
#define GUI_BUTTON_WRAPPED_BORDER_NORMAL_COLOR 0xee
#define GUI_BUTTON_WRAPPED_CORNER_FOCUSED_FRAME 2
#define GUI_BUTTON_WRAPPED_CORNER_NORMAL_FRAME 1
// Checkbox frames selected from the base bitmap array by the original renderer.
#define GUI_BUTTON_CHECKBOX_DISABLED_UNCHECKED_FRAME 0x12
#define GUI_BUTTON_CHECKBOX_DISABLED_CHECKED_FRAME 0x13
#define GUI_BUTTON_CHECKBOX_IDLE_UNCHECKED_FRAME 0x14
#define GUI_BUTTON_CHECKBOX_FOCUSED_PRESSED_UNCHECKED_FRAME 0x15
#define GUI_BUTTON_CHECKBOX_FOCUSED_UNCHECKED_FRAME 0x16
#define GUI_BUTTON_CHECKBOX_IDLE_CHECKED_FRAME 0x17
#define GUI_BUTTON_CHECKBOX_FOCUSED_PRESSED_CHECKED_FRAME 0x18
#define GUI_BUTTON_CHECKBOX_FOCUSED_CHECKED_FRAME 0x19
#define GUI_BUTTON_CHECKBOX_TEXT_GAP 10
#define GUI_BUTTON_MSG_UNCHECK 3          // onAction tells the sibling buttons of a radio group to clear their check

namespace SimGui
{

class GuiButton : public SimpleText
{
public:
   // PK0122: original GuiButton;
   // constructor. Unrecovered field roles remain explicit below.
   //
   Point2I m_controlBitmapSize;                           // mode 7: extent - 3
   Int32  m_primaryTextXOffset;                          // 0x13: the label's x in the mount-size draw
   Int32  m_secondaryTextXOffset;                          // read; 0x32: the second label's x there
   Resource<GFXBitmapArray> m_mountSizeBitmapArray; // "mount_size.pba", loaded on first draw
   SimTag m_secondaryFontTag;                 // the second label's font tag
   SimTag m_secondaryFontHighlightTag;        // its highlight font tag
   SimTag m_secondaryFontDisabledTag;         // its disabled font tag
   SimTag m_text2Tag;                       // tag resolved into m_text2
   Int32  m_secondaryTextVPosDelta;                          // read; the second label's vertical offset
   Inspect_Str m_text2;                     // the second label
   Resource<GFXFont> m_text2Font;           // loaded from the button's second font tag
   Resource<GFXFont> m_text2FontHL;         // loaded from the highlighted second font tag
   Resource<GFXFont> m_text2FontDisabled;   // loaded from the disabled second font tag
   SimTag m_fontNameTag;                       // inspector FONTNAME_TAG
   Int32  m_unidentifiedWordA;                          // (the constructor leaves it)
   SimTag m_disabledFontNameTag;               // inspector DISABLED_FONTNAME_TAG
   SimTag m_mountSizeTag;
   Int32  m_inspectorTextVerticalOffset;             // read with IDITG_TEXT_V_POS_DELTA
   Inspect_Str m_mountSize;                 // first letter S/M/L/X picks the size frame
   // The RTTI assigns Resource<GFXFont> to both slots. inspectRead reads the
   // normal and disabled font-name tags before loading these resources.
   Resource<GFXFont> m_fontNameResource;
   Resource<GFXFont> m_disabledFontNameResource;
   bool   m_checked;                        // the checked flag; selects checkbox/focusable frames; onAction toggles it
   Resource<GFXFont>        m_wrappedTextFont;         // onAdd loads tag 0x251ec; wrapped text draws with it
   Resource<GFXBitmapArray> m_buttonBitmapArray;          // btn_crnr.pba, tag 0x29818
   Resource<GFXBitmap> m_controlBitmap;
   Resource<GFXBitmap> m_frameBitmap;       // drawBitmapFrame's stretched picture
   Point2I m_frameUpperLeftInset;                         // its upper-left inset
   Point2I m_frameLowerRightInset;                         // its lower-right inset
   SimTag m_frameBitmapArrayTag;               // mode 6 array tag
   SimTag m_controlBitmapTag;                    // mode 7 bitmap tag
   // Frame array: mode 6 draws its state bitmap, and mode 7 draws wrapped-text corners.
   // The original mode-6 producer chain, all three links read out:
   //   read()                      mode 6 moves the dword at 0x2f4 into 0x3fc  (below)
   //   onAdd          calls applyControlStateAppearance(this, state)
   //   applyControlStateAppearance entry 6:
   //         setResourceFromTag(this, tag)   -> populates the bitmap array
   //   drawBitmapFrame then draws bitmap[state] out of the bitmap array
   Resource<GFXBitmapArray> m_frameBitmapArray;
   bool   m_unidentifiedFlagB;
   UInt32 m_displayMode;                          // the mode (onRender's jump table)
   Int32  m_chatEntryClientId;
   Int32  m_unidentifiedWordB;
   bool   m_unidentifiedFlagC;
   GuiButton();
   void setMode( bool on ) { m_checked = on; setUpdate(); }   // Tribes' FGUniversalButton::setMode; the bool is computed before the receiver is loaded
   void drawMultiBitmapPanel(GFXSurface *sfc, Point2I offset);
   void drawMountSizeButton(GFXSurface *sfc, Point2I offset);
   void drawFocusableBitmap(GFXSurface *sfc, Point2I offset);
   Int32 getCheckBoxWidth();
   void applyControlStateAppearance(UInt32 state);
   void setText2Font(Int32 tag);
   void setText2FontHL(Int32 tag);
   void setText2FontDisabled(Int32 tag);
   void setText2Tag(SimTag tag);              // the tag, then the text resolved from it
   void setFontResourceByTag(Int32 tag);
   void setDisabledFontResourceByTag(Int32 tag);
   void setMountSizeTag(SimTag tag);
   void setControlBitmapByTag(Int32 tag, Int32 width, Int32 height);
   void setControlBitmapByName(const char *name, Int32 width, Int32 height);   // defined in ssCampaignScreen.cpp
   const char *getControlBitmapName();                      // defined in ssCampaignScreen.cpp
   void setControlBitmapAndRect( const char *name, Point2I upperLeftInset, Point2I lowerRightInset );   // defined in ssSPMainDelegate.cpp
   void setBitmapArrayFromTag(Int32 tag);
   void setBitmapArrayByName(const char *name);
   void loadBaseBitmapArrayFromTagName(Int32 tag);
   void inspectRead(Inspect *insp);
   void inspectWrite(Inspect *insp);
   Persistent::Base::Error read(StreamIO &sio, int version, int user);
   bool onAdd();
   void onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
   void drawBitmapFrame(GFXSurface *sfc, Point2I offset);
   void drawCheckBoxBitmap(GFXSurface *sfc, Point2I offset);
   void drawWrappedText(GFXSurface *sfc, Point2I offset);
   Persistent::Base::Error write(StreamIO &sio, int version, int user);
   void onAction();
   void onPreRender();
   void onMouseLeave(const Event &event);
   void onMouseEnter(const Event &event);
   DWORD onMessage(SimObject *sender, DWORD msg);
   DECLARE_PERSISTENT(GuiButton);
};

}

#endif
