#ifndef _SSCDROMINFO_H_
#define _SSCDROMINFO_H_

//
// ssCdRomInfo.h -- the CD-ROM state record (0x16 bytes), and its reader.
//
// Readers and writers in the image: read fills it; GuiCanvas::onDeviceChange rereads it on
// a media change and loops on a prompt until the disc is back; setRedbookMusicMode stores the wanted
// mode and tests the found mask; selectMainMenuTab clears the mode.
//
// The reader takes the record's address as `this` but addresses all but one field absolutely,
// and reaches only oemInstall through the pointer.
//

#include <types.h>

class SimManager;

// SSCdRomInfo::mode, the disc the game wants (a mask: bit 0 the first label, bit 1 the second).
enum SSCdDisc { CdDiscFirst = 1, CdDiscSecond = 2, CdDiscEither = 3 };

class SSCdRomInfo
{
public:
   DWORD       mode;           // the disc the game wants: 1 and 2 are the two volume labels, 3 either
   DWORD       foundMask;      // which of those discs a CD-ROM drive holds (bit 0 label 1, bit 1 label 2)
   const char *path;
   const char *label1;
   const char *label2;         // volume label of disc 2 (tag 0x200e9)
   bool        promptLatched;  // the insert-disc prompt is up
   bool        oemInstall;     // the registry says InstallType is OEM: either disc stands for both

   // The original constructor stores mode, foundMask and path from the initialiser list and then
   // runs these two resets.
   void forgetDrive()
   {
      foundMask = 0;
      promptLatched = false;
      oemInstall = false;
   }
   void forgetDisc()
   {
      mode = 0;
      label1 = 0;
      label2 = 0;
   }

   SSCdRomInfo() : mode( 0 ), foundMask( 0 ), path( 0 )
   {
      forgetDrive();
      forgetDisc();
   }

   bool read( SimManager *manager );   // true when a drive holds a game disc
   bool isOnDrive( UInt32 driveMask ); // the game disc's drive letter is the one the mask's top bit names
};

extern SSCdRomInfo g_ssCdRom;          // defined in main.cpp

#endif
