//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------


#include "fearGuiSmacker.h"
#include "ssTags.h"
//#include "itag.strings.h"
//#include "gui.strings.h"
//#include "esCore.h"
#include "soundFx.h"

#include <std.h>
#include "simConsolePlugin.h"
#include <grdFile.h>

#include "simGame.h"


namespace SimGui
{

// statics
HMODULE SmackerCtrl::hSmacker = NULL;
int SmackerCtrl::smackerInstanceCount = 0;
SmackerCtrl::FN_SmackOpen       SmackerCtrl::SmackOpen = NULL;
SmackerCtrl::FN_SmackClose      SmackerCtrl::SmackClose = NULL;
SmackerCtrl::FN_SmackDoFrame    SmackerCtrl::SmackDoFrame = NULL;
SmackerCtrl::FN_SmackNextFrame  SmackerCtrl::SmackNextFrame = NULL;
SmackerCtrl::FN_SmackToBuffer   SmackerCtrl::SmackToBuffer = NULL;
SmackerCtrl::FN_SmackSoundOnOff SmackerCtrl::SmackSoundOnOff = NULL;
SmackerCtrl::FN_SmackWait       SmackerCtrl::SmackWait = NULL;
SmackerCtrl::FN_SmackUseMMX     SmackerCtrl::SmackUseMMX = NULL;
SmackerCtrl::FN_SmackColorTrans SmackerCtrl::SmackColorTrans = NULL;
SmackerCtrl::FN_SmackSoundUseDirectSound SmackerCtrl::SmackSoundUseDirectSound = NULL;
SmackerCtrl::FN_SmackVolumePan  SmackerCtrl::SmackVolumePan = NULL;
SmackerCtrl::FN_SmackGoto       SmackerCtrl::SmackGoto = NULL;
SmackerCtrl::FN_SmackSimulate   SmackerCtrl::SmackSimulate = NULL;


//------------------------------------------------------------------------------
SmackerCtrl::SmackerCtrl()
{
   smk   = NULL;
   bmp   = NULL;
   loop  = false;
   preload = false;
   stretch = false;
   palStart  = 0;
   palColors = 256;
   smkTag= 0;
   movieDoneTag = 0;
   volume = 0.0f;
   paused = false;
}   

int SmackerCtrl::smackerCtrlVersion = 1;
   
//------------------------------------------------------------------------------
// PK0123: this class is the original SimGui::SmackerCtrl (sizeof 0x30c,
// tag ESsm).  Its vtable against ActiveCtrl's overrides slots 0 read, 1
// write, 2 version (the inline below in the header), 5, 7, 8 processEvent, 11/12
// inspect, 13 onAdd, 14 onRemove, 30 onRender, 43 onPreRender, 45 onClose -- and NOT onKeyDown or
// onMouseDown: Tribes. two overrides (post movieDoneTag) have no original body and are left out.
//------------------------------------------------------------------------------

// SmackerCtrl::openSmacker.  As Tribes', except that the volume starts at 0 (the
// image stores 0 into volume; update fades it in) where Tribes set 1.
//@WRITTEN 0x004e372c SmackerCtrl::openSmacker
void SmackerCtrl::openSmacker()
{
   if (smackerInstanceCount == 0)
   {
      hSmacker = LoadLibrary("smackW32.dll");
      if (hSmacker)
      {
         SmackOpen       = (FN_SmackOpen)GetProcAddress( hSmacker, "_SmackOpen@12");
         SmackClose      = (FN_SmackClose)GetProcAddress( hSmacker, "_SmackClose@4");
         SmackDoFrame    = (FN_SmackDoFrame)GetProcAddress( hSmacker, "_SmackDoFrame@4");
         SmackNextFrame  = (FN_SmackNextFrame)GetProcAddress( hSmacker, "_SmackNextFrame@4");
         SmackToBuffer   = (FN_SmackToBuffer)GetProcAddress( hSmacker, "_SmackToBuffer@28");
         SmackSoundOnOff = (FN_SmackSoundOnOff)GetProcAddress( hSmacker, "_SmackSoundOnOff@8");
         SmackWait       = (FN_SmackWait)GetProcAddress( hSmacker, "_SmackWait@4");
         SmackUseMMX     = (FN_SmackUseMMX)GetProcAddress( hSmacker, "_SmackUseMMX@4");
         SmackColorTrans = (FN_SmackColorTrans)GetProcAddress( hSmacker, "_SmackColorTrans@8");
         SmackSoundUseDirectSound = (FN_SmackSoundUseDirectSound)GetProcAddress( hSmacker, "_SmackSoundUseDirectSound@4");
         SmackVolumePan  = (FN_SmackVolumePan)GetProcAddress( hSmacker, "_SmackVolumePan@16"); 
         SmackGoto       = (FN_SmackGoto)GetProcAddress( hSmacker, "_SmackGoto@8"); 
         SmackSimulate   = (FN_SmackSimulate)GetProcAddress( hSmacker, "_SmackSimulate@4"); 

         if (!(SmackOpen      
               && SmackClose     
               && SmackDoFrame   
               && SmackNextFrame 
               && SmackToBuffer  
               && SmackSoundOnOff 
               && SmackWait
               && SmackUseMMX
               && SmackColorTrans
               && SmackSoundUseDirectSound
               && SmackVolumePan
               && SmackGoto
               && SmackSimulate
              ))
            closeSmacker();
         
         SmackUseMMX(2);  // if MMX is available use it
         Sfx::Manager *sfx = Sfx::Manager::find(manager);
         IDirectSound *ds  = sfx ? sfx->getDSound() : NULL;
         if (ds)
            SmackSoundUseDirectSound(ds);
      }
   }
   if (hSmacker)
      smackerInstanceCount++;
   volume = 0.0f;
}

//------------------------------------------------------------------------------
//@WRITTEN 0x004e393c SmackerCtrl::closeSmacker
void SmackerCtrl::closeSmacker()
{
   if (smackerInstanceCount)
      smackerInstanceCount--;
   if (smackerInstanceCount == 0)
   {
      FreeLibrary(hSmacker);
      hSmacker = NULL;   
   }
}   


//------------------------------------------------------------------------------
// SmackerCtrl::update.  The image keeps the volume fade Tribes commented out (toward
// 1 while the window is in the foreground, x0.6 per frame while it is not), and at the end of a
// non-looping movie posts -- only when there is a movie-done tag -- a SimMessageEvent carrying -1
// to this control as the current event, which onSimMessageEvent turns into the tag.
//@WRITTEN 0x004e396c SmackerCtrl::update
void SmackerCtrl::update(GFXSurface *sfc)
{
   if (smk && !finished)
   {
      // smoothly adjust volume up and down, just a nice simple touch
      if (GWMain::foreground)
         volume = volume*0.9f + 0.1f;
      else
         volume = volume*0.6f;
      SmackVolumePan(smk, SMACKTRACKS, 32768*volume, 32768);

      // HANDLE Palette changes
      if (smk->NewPalette)
      {  //do palette stuff
         Resource<GFXPalette> pal = SimGame::get()->getWorld()->getPalette();
         if ((bool)pal)
         {
            char *src = (char*)&smk->Palette[0];
            PALETTEENTRY *dst = &pal->palette[0].color[palStart];
            for (int i = 0; i < palColors; i++, dst++)
            {  
               dst->peRed  = *src++;
               dst->peGreen= *src++;
               dst->peBlue = *src++;
            }
            cBmp.flush(sfc, true);
            SimGame::get()->getWorld()->setPalette(pal, -1);
         }
      }

      // HANDLE frame changes
      if (!SmackWait(smk) && !paused)
      {  // SmackWait returns 0 if it's time to advance a frame
         SmackDoFrame(smk);
         cBmp.set(bmp);
         cBmp.flush(sfc, true);
         
         //loop stuff
         // The original test accepts FrameNum == Frames, or the penultimate
         // frame when SmackerType is zero.
         // Keep the original predicate: ! applies before &, so this means
         // SmackerType == 0 and keeps the original expression.
         if (!loop && ((smk->FrameNum == smk->Frames) || ((!smk->SmackerType & 0x1) && (smk->FrameNum == smk->Frames - 1))))
         {
            finished = true;

            // call up to Delegate here
            if (movieDoneTag)
            {
               SimMessageEvent::post(this, -1);
               return;
            }
            // With no completion message, the code reaches the final
            // SmackNextFrame even though playback is now marked finished.
         }
         SmackNextFrame(smk);
      }
   }
}   


//------------------------------------------------------------------------------
//@WRITTEN 0x004e3be4 SmackerCtrl::open___qqri
void SmackerCtrl::open(int tag)
{
   const char *filename = SimTagDictionary::getString(manager,tag);
   open(filename);
}   

//------------------------------------------------------------------------------
// openSmackerMovie -- the original open(name): a failed SmackOpen posts the -1 message as the control's current event (the update() path).
//@WRITTEN 0x004e3bfc SmackerCtrl::open___qqrpxc
void SmackerCtrl::open(const char *name)
{
   if (smk)
      SmackClose(smk);

   if (hSmacker && name)
   {
      char buffer[1024];
      SimResource::get(manager)->getFullPath(name, buffer);
      smk = SmackOpen(buffer, SMACKTRACKS | SMACKNEEDVOLUME | (preload ? SMACKPRELOADALL : 0), SMACKAUTOEXTRA );
      //smk = SmackOpen(buffer, SMACKTRACKS | SMACKNEEDVOLUME | SMACKSIMULATE | (preload ? SMACKPRELOADALL : 0), SMACKAUTOEXTRA );
      if (smk)
      {
         delete bmp;

         // setup rendering into the GFXBitmap
         bmp = GFXBitmap::create(smk->Width,smk->Height);
         memset((void *)bmp->pBits, 0, bmp->imageSize);      
         cBmp.set(bmp);
         SmackToBuffer(smk, 0,0, bmp->getWidth(), bmp->getHeight(), bmp->pBits, 0);
         SmackSoundOnOff(smk, 1);   // turn sound on if present

         //SmackSimulate(300000);
         translate();
         finished = false;
      }
      else
      {
         SimMessageEvent::post(this, -1);
      }   
   }
}   

//------------------------------------------------------------------------------
// closeMovie
//@WRITTEN 0x004e3dfc SmackerCtrl::close
void SmackerCtrl::close()
{
   if (smk)   
   {
      SmackSoundOnOff(smk, 0);   // turn sound off
      SmackClose(smk);
   }
   smk    = NULL;
   
   finished = true;
}

//------------------------------------------------------------------------------
// buildRemapTable
//@WRITTEN 0x004e3e30 SmackerCtrl::translate
void SmackerCtrl::translate()
{
   if (smk)
   {
      // build translation table
      for (int i=0; i<palColors; i++)
         remap[i] = i+palStart;
      for (int j=palColors; j<256; j++)
         remap[j] = j; //palStart;

      SmackColorTrans(smk, remap);
   }
}   


//------------------------------------------------------------------------------
//@WRITTEN 0x004e3e94 SmackerCtrl::onAdd
bool SmackerCtrl::onAdd()
{
   if (!Parent::onAdd()) return (false);
   openSmacker();
   open(smkTag);
   return (true);
}  

//------------------------------------------------------------------------------ 
//@WRITTEN 0x004e3ec0 SmackerCtrl::onRemove
void SmackerCtrl::onRemove()
{
   delete bmp;
   close();
   closeSmacker();
   Parent::onRemove();
}   

//------------------------------------------------------------------------------
//@WRITTEN 0x004e3f64 SmackerCtrl::onPreRender
void SmackerCtrl::onPreRender()
{
   if (isVisible() && !finished && !paused)
      setUpdate();
}   

//------------------------------------------------------------------------------
// SmackerCtrl::onClose (slot 45).
//@WRITTEN 0x004e3f98 SmackerCtrl::onClose
void SmackerCtrl::onClose()
{
   close();
}
   
//------------------------------------------------------------------------------
//@WRITTEN 0x004e3fa0 SmackerCtrl::onRender
void SmackerCtrl::onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect)
{
   update(sfc);

   if (smk && bmp)
   {
      Box2I box;
      if (stretch)
         box(offset.x, offset.y, offset.x + extent.x, offset.y + extent.y);
      else
         box(offset.x, offset.y, offset.x + bmp->getWidth(), offset.y + bmp->getHeight());
      cBmp.drawBitmap(sfc, box);
   }

   renderChildControls(sfc, offset, updateRect);
}  

//---------------------------------------------------------------------------
// SmackerCtrl::processEvent (slot 8): message events (type 0x401) to
// onSimMessageEvent, everything else to the parent chain (SimSet::processEvent).
//@WRITTEN 0x004e4070 SmackerCtrl::processEvent
bool SmackerCtrl::processEvent(const SimEvent *event)
{
   switch (event->type) {
      onEvent(SimMessageEvent);
   }

   return Parent::processEvent(event);
}

//---------------------------------------------------------------------------
// The image keeps only the -1 message (posted by update at a movie's end and by
// open when a movie cannot be opened) and turns it into the movie-done tag, sent up the responder
// chain from this control.  Tribes' console-command fallback is not in it.  Always handled.
//@WRITTEN 0x004e4088 SmackerCtrl::onSimMessageEvent
bool SmackerCtrl::onSimMessageEvent(const SimMessageEvent *event)
{
   if (event->message == -1 && movieDoneTag)
      Parent::onMessage(this, movieDoneTag);
   return true;
}

//------------------------------------------------------------------------------
// SmackerCtrl::inspectRead (slot 11).  Starsiege's inspector tags (Scripts/
// scripts.vol), not Tribes' fear.strings.h values for the same names: IDITG_SMACK_TAG 400026,
// _LOOP 400027, _MOVIE_DONE_TAG 400059, _PRELOAD 400028, _STRETCH 400031, _PALSTART 400029,
// _PALCOLORS 400030.  The movie tag is NOT stored into smkTag: it is only opened.
//@WRITTEN 0x004e40b0 SmackerCtrl::inspectRead
void SmackerCtrl::inspectRead(Inspect *insp)
{
   Int32 newTag;
   Parent::inspectRead(insp);
   insp->read(IDITG_SMACK_TAG, NULL, NULL, newTag);
   insp->read(IDITG_LOOP, loop);
   insp->read(IDITG_MOVIE_DONE_TAG, NULL, NULL, (long &)movieDoneTag);
   insp->read(IDITG_PRELOAD, preload);
   insp->read(IDITG_STRETCH, stretch);
   insp->read(IDITG_PALSTART, (long &)palStart);
   insp->read(IDITG_PALCOLORS, (long &)palColors);
   if (palStart+palColors > 256)
   {
      palStart  = 0;
      palColors = 256;
   }

   open(newTag);
}

//------------------------------------------------------------------------------
// SmackerCtrl::inspectWrite (slot 12), the same tags.
//@WRITTEN 0x004e41e0 SmackerCtrl::inspectWrite
void SmackerCtrl::inspectWrite(Inspect *insp)
{
   Parent::inspectWrite(insp);
   insp->write(IDITG_SMACK_TAG, true, "IDSMK_*", (Int32)smkTag);
   insp->write(IDITG_LOOP, loop);
   insp->write(IDITG_MOVIE_DONE_TAG, true, "*", (Int32)movieDoneTag);
   insp->write(IDITG_PRELOAD, preload);
   insp->write(IDITG_STRETCH, stretch);
   insp->write(IDITG_PALSTART, (Int32)palStart);
   insp->write(IDITG_PALCOLORS, (Int32)palColors);
}

//------------------------------------------------------------------------------
Persistent::Base::Error SmackerCtrl::write( StreamIO &sio, int version, int user )
{
   sio.write(smkTag);
   sio.write(loop);
   sio.write(movieDoneTag);   
   sio.write(preload);
   sio.write(palStart);
   sio.write(palColors);
   sio.write(stretch);

   return Parent::write(sio, version, user);
}

//------------------------------------------------------------------------------
Persistent::Base::Error SmackerCtrl::read( StreamIO &sio, int version, int user)
{
   sio.read(&smkTag);
   sio.read(&loop);
   if(version >= smackerCtrlVersion)
      sio.read(&movieDoneTag);
   sio.read(&preload);
   sio.read(&palStart);
   sio.read(&palColors);
   sio.read(&stretch);

   return Parent::read(sio, version, user);
}


// 'ESsm', NOT 'FGsm'. The read() field order of the two is identical, so every existing record
// parses unchanged; what changes is which class parses it.
//
// This class is the original SimGui::SmackerCtrl, instruction for instruction -- openSmacker, open,
// close, translate and update all match, including the original build having compiled this file's
// own C precedence bug `(!smk->SmackerType & 0x1)` as a bool test of the type.
//
// Under the old tag this class was registered under a name no original resource ever asks for, so
// Persistent::create() built the SimGui::ESSmacker stand-IN instead. The read() field order of the
// two is identical, so every existing record parses unchanged; what changes is which class parses
// it. This one IS the original SimGui::SmackerCtrl instruction for instruction -- openSmacker, open,
// close, translate and update all match, including the original build having compiled this file's
// own C precedence bug `(!smk->SmackerType & 0x1)` as a bool test of the type.
//
// What the stand-IN LACKED: audio (it opened with flags 0, where this opens
// Smacktracks|smackneedvolume and hands DirectSound to SmackSoundUseDirectSound at openSmacker
// above -- and 45 of the 95 original movies carry an audio track, exactly the briefings, tutorials
// and finales), the original palette algorithm, loop/paused/stretch, and the end-of-movie event.
//
// This change was applied, wrongly backed out, and re-applied the same hour.  The middle step
// is the instructive one and it is recorded so nobody repeats it.
//
// ssEnterMainMenu prints `content=%p campaignCtrl=%p` -- and that line runs before
// enterMainMenuScreen().  It reports what the campaign arm WILL see, not what it got.  On a fresh
// boot the canvas still holds the splash screen, so campaignCtrl=0 is the correct reading and says
// nothing about the menu.  I read it as an "after" result, called it a regression, and bisected --
// to the tag, then to the forced entry, then found it still reproduced with every edit reverted and
// the executable back to its original 3,436,544 bytes.  The difference was never in the binary.
//
// Console-bound and shell-settled are different conditions and the sleep had been covering both
// by accident, so probing sooner changed what the diagnostic caught, run to run.
//
//     baseline, tag 'FGsm'   shell_probe: MENU-OK -- campaign control tag 0x1fd6b present
//     with     tag 'ESsm'    shell_probe: MENU-OK -- campaign control tag 0x1fd6b present
//     gate2 fraglimit        PASS, 20 comparable rows, 0 disagreements
//     intro.gui              ~44-52k of 245,760 panel pixels change per second, and a patch
//                            Outside the panel changes by exactly 0
//
// (The probe itself first reported never-SETTLED on a known-good build, because ssDumpTree prints
// tags in HEX and it was grepping decimal.  Third time in one session that a negative came from the
// reader rather than the thing read -- which is why the baseline is taken before the change now,
// and why the tag constant is copied from ssShellScreens.cpp's own findControlWithTag call.)

}; //namespace GUI
