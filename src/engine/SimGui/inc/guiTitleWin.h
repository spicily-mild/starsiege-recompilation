//
// guiTitleWin.h -- SimGui::GuiTitleWin, the original class behind the 'EStw' tag (sizeof 0x2fc over
// SimpleText's 0x2e0).  It was the
// ESTitleWin stand-in declared in SimGui/code/simGuiPersTags.cpp; it is moved here so that ssGuiTitleWin.cpp can define onRender and drawBitmapAndText.
// The other members are defined in simGuiPersTags.cpp (see its //@WRITTEN markers).
//
#ifndef _SSGUITITLEWIN_H_
#define _SSGUITITLEWIN_H_

#include <simResource.h>
#include <g_barray.h>
#include <g_surfac.h>
#include "simGuiSimpleText.h"

namespace SimGui
{
// GuiTitleWin::m_mode, the eight display modes: the light ones fill 0xf7, the dark ones 0xf9.  Windows 0..3 draw the framed
// title bar (2 and 3 are the title windows), panels 4..7 the rounded (4, 5) or plain (6, 7) panel frame.
enum GuiTitleWinMode
{
   TitleWinLight = 0, TitleWinDark,
   TitleWinLightTitle, TitleWinDarkTitle,
   TitleWinLightRoundedPanel, TitleWinDarkRoundedPanel,
   TitleWinLightPlainPanel, TitleWinDarkPlainPanel
};


// EStw = SimGui::GuiTitleWin (sizeof 0x2fc over SimpleText's 0x2e0).
// The members below are the original layout, from the constructor
// and the bodies that read them (out-of-line definitions after ESSmacker).
//   Resource<GFXBitmapArray>  loaded from m_bitmapArrayTag by loadBitmapArray
//   fill colour               0xf7, or 0xf9 by setModeAndAppearance
//   persisted value           0x1e; read/write/inspect (tag 0x62251); meaning unrecovered
//   bool                      1; set/cleared by setModeAndAppearance; meaning unrecovered
//   bitmap-array tag          0x2981a; written by nothing but the constructor
//   header height             read/write/inspect (tag 0x62251); the panel offset below
//   display mode              2; read/write/inspect (pair list 0x62250, eight modes)
class GuiTitleWin : public SimpleText
{
public:
   Resource<GFXBitmapArray> m_hBitmapArray;
   Int32  m_fillColor;
   Int32  m_edgeInset;
   bool   m_edging;
   Int32  m_bitmapArrayTag;
   Int32  m_headerHeight;                             // header height
   Int32  m_mode;                             // display mode

   GuiTitleWin();
   void drawFramedBitmapForState(GFXSurface *sfc, Point2I offset);
   void setModeAndAppearance(Int32 mode);
   void loadBitmapArray(Int32 tag);
   void layoutPriorityDialog();
   bool onAdd();
   void onWake();
   bool pointInControl(Point2I &parentCoordPoint);
   Persistent::Base::Error write(StreamIO &sio, int version, int user);
   Persistent::Base::Error read(StreamIO &sio, int version, int user);
   void inspectRead(Inspect *insp);
   void inspectWrite(Inspect *insp);


   // modes 0..3 (the windows) draw through drawBitmapAndText, 4..7 (the panels) through
   // drawFramedBitmapForState, then the child controls.  ssGuiTitleWin.cpp.
   void onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
   void drawBitmapAndText(GFXSurface *sfc, Point2I offset);
   DECLARE_PERSISTENT(GuiTitleWin);
};

};

#endif
