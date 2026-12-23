#ifndef _SSGUIHEADANIMATE_H_
#define _SSGUIHEADANIMATE_H_

//
// guiHeadAnimate.h -- SimGui::GuiHeadAnimate, the Smacker control that plays the talking head (the character on
// the briefing and tutorial pages).  sizeof 0x338,
// base SimGui::SmackerCtrl (sizeof 0x30c).  The original table overrides read/write/inspect/onAdd/setVisible/
// onPreRender/onRender/onAction/onMouseDown on top of SmackerCtrl's; only the members below are written so far.
//
// The movie is cut into segments played in turn (the seek frames 1, 0x34, 0x65 and 0x86 are the ends of the
// segments); a movie of fewer than 0x86 frames is refused and the control shows a still bitmap instead.
//

#include "fearGuiSmacker.h"
#include "resManager.h"
#include "simGuiBase.h"

class GFXBitmap;
class GFXBitmapArray;
class GFXSurface;
class Inspect;

namespace SimGui
{

class GuiHeadAnimate : public SimGui::SmackerCtrl
{
   typedef SimGui::SmackerCtrl Parent;

   bool m_seekToEnd;                      // onPreRender jumps the movie to its last segment
   Resource<GFXBitmap> m_ghostPilot;      // Ghostpilot_cybrid.bmp / Ghostpilot_human.bmp (onAdd)
   Int32 m_mode;
   Int32 m_pendingSegment;                // the segment to start next; -1 when none
   Int32 m_phase;                         // the frame the current segment ends the previous one on
   SimTime m_segmentDelay;
   SimTime m_segmentStart;                // the manager's time when the segment was started
   Resource<GFXBitmapArray> m_frames;     // bitmap array loaded by tag in onAdd
   Resource<GFXBitmap> m_still;           // the picture shown when the movie cannot be played
   Int32 m_hideBorder;                    // streamed and inspected; when set the border is not drawn
   bool m_pressed;                        // set by onAction and cleared by the message 3 the siblings answer with: the pressed look

   void applyWorldPalette();
   void drawBorder( GFXSurface *sfc, Point2I offset );

public:
   GuiHeadAnimate();

   void setMovieFromTag( Int32 tag );
   void loadSmackerMovie( const char *name );
   void setSeekToEnd( bool seek );

   // Overrides, by vtable slot
   bool onAdd();
   void onMouseDown( const SimGui::Event &event );
   void onAction();
   void onMouseEnter( const SimGui::Event &event );
   DWORD onMessage( SimObject *sender, DWORD msg );
   void setVisible( bool visState );
   void onPreRender();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );

   DECLARE_PERSISTENT( GuiHeadAnimate );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
};

}; // namespace SimGui

#endif
