//------------------------------------------------------------------------------
// Description
//
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------

#ifndef _FEARGUISMACKER_H_
#define _FEARGUISMACKER_H_

#include "simGuiActiveCtrl.h"
#include "chunkedBitmap.h"
#include "inspect.h"
#include "timer.h"

//--------------------------------------
// The Smacker player (smackW32.dll) as the control uses it: the entry points are looked up by name
// at run time (openSmacker), so only the movie record's fields the control reads and the values it
// passes are declared here.  The offsets are those the original code reads.
struct Smack
{
   UInt32 Version;               // 0x00
   UInt32 Width;                 // 0x04  open: the bitmap's width
   UInt32 Height;                // 0x08  open: the bitmap's height
   UInt32 Frames;                // 0x0c  update: the last frame of a movie
   UInt32 unknown10;             // 0x10
   UInt32 SmackerType;           // 0x14  update: bit 0 set for a movie with a ring frame
   UInt32 unknown18[ 20 ];       // 0x18
   UInt32 NewPalette;            // 0x68  update: the frame changed the palette
   UInt8  Palette[ 776 ];        // 0x6c  update: the palette, three bytes a colour
   UInt32 FrameNum;              // 0x374 update: the frame shown
};

// The flags the control passes (the values the original code pushes).
#define SMACKNEEDVOLUME    0x00040L       // SmackOpen: volume control wanted
#define SMACKPRELOADALL    0x00200L       // SmackOpen: the whole movie read into memory
#define SMACKTRACKS        0xfe000L       // SmackOpen, SmackVolumePan: all seven sound tracks
#define SMACKAUTOEXTRA     0xffffffffL    // SmackOpen: the extra buffer the player picks

//--------------------------------------
namespace SimGui
{

class SmackerCtrl : public SimGui::ActiveCtrl
{
private:
   typedef SimGui::ActiveCtrl Parent;

protected:

   //--------------------------------------
   // the player's entry points, loaded by openSmacker
   typedef Smack* (__stdcall *FN_SmackOpen)(const char *name, UInt32 flags, UInt32 extraBuf);
   typedef void   (__stdcall *FN_SmackClose)(Smack *smk);
   typedef UInt32 (__stdcall *FN_SmackDoFrame)(Smack *smk);
   typedef void   (__stdcall *FN_SmackNextFrame)(Smack *smk);
   typedef void   (__stdcall *FN_SmackToBuffer)(Smack *smk, UInt32 left, UInt32 top, UInt32 pitch, UInt32 height, void *buf, UInt32 flags);
   typedef UInt32 (__stdcall *FN_SmackSoundOnOff)(Smack *smk, UInt32 on);
   typedef UInt32 (__stdcall *FN_SmackWait)(Smack *smk);
   typedef UInt32 (__stdcall *FN_SmackUseMMX)(UInt32 flag);
   typedef void   (__stdcall *FN_SmackColorTrans)(Smack *smk, const void *trans);
   typedef UInt32 (__stdcall *FN_SmackSoundUseDirectSound)(void *dsound);
   typedef void   (__stdcall *FN_SmackVolumePan)(Smack *smk, UInt32 trackFlags, UInt32 volume, UInt32 pan);
   typedef UInt32 (__stdcall *FN_SmackGoto)(Smack *smk, UInt32 frame);
   typedef void   (__stdcall *FN_SmackSimulate)(UInt32 sim);

   static HMODULE hSmacker;
   static int smackerInstanceCount;
   static FN_SmackOpen       SmackOpen;
   static FN_SmackClose      SmackClose;
   static FN_SmackDoFrame    SmackDoFrame;
   static FN_SmackNextFrame  SmackNextFrame;
   static FN_SmackToBuffer   SmackToBuffer;
   static FN_SmackSoundOnOff SmackSoundOnOff;
   static FN_SmackWait       SmackWait;
   static FN_SmackUseMMX     SmackUseMMX;
   static FN_SmackColorTrans SmackColorTrans;
   static FN_SmackSoundUseDirectSound SmackSoundUseDirectSound;
   static FN_SmackVolumePan  SmackVolumePan;
   static FN_SmackGoto       SmackGoto;
   static FN_SmackSimulate   SmackSimulate;

   static int smackerCtrlVersion;

   GFXBitmap *bmp;
   ChunkedBitmap cBmp;
   UInt8 remap[256];

   Smack *smk;
   int smkTag;
   bool loop;
   int  movieDoneTag;
   bool preload;
   bool stretch;
   int  palStart;
   int  palColors;
   bool paused;
   bool finished;
   float volume;

   void openSmacker();
   void closeSmacker();
   void update(GFXSurface *sfc);
   void translate();

   bool onSimMessageEvent(const SimMessageEvent *);

public:
   SmackerCtrl();

   virtual bool onAdd();
   virtual void onRemove();

   void open(int tag);
   void open(const char *name);
   void close();

   void setStretch(bool tf) {stretch = tf;}
   void setMovieDoneTag(int tag) {movieDoneTag = tag;}

   void onClose();
   void onPreRender();
   void onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
   bool isPlaying();

   bool processEvent(const SimEvent *event);

   void inspectRead(Inspect *insp);
   void inspectWrite(Inspect *insp);

   DECLARE_PERSISTENT(SmackerCtrl);
   int version();
   Persistent::Base::Error write( StreamIO &sio, int, int );
   Persistent::Base::Error read( StreamIO &sio, int, int );
};


inline int SmackerCtrl::version()
{
   return smackerCtrlVersion;
}

};

#endif
