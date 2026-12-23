//
// esPalette.h -- ESPalette, recovered from Starsiege.exe.
//
// The third of the four persistent classes a original .mis needs, and the simplest of them all:
//
//    persistent tag   ESpt (0x74705345), class id 0x110
//    original size     0x70, from `push 0x70; call operator_new` in the factory
//    base             SimPalette, which this tree has at Sim/inc/simPalette.h:19
//    object
//    TaggedClass, its
//
// The factory adds no fields: it calls SimPalette's constructor and installs the vtable.
// Slot 0 is SimPalette::read, so ESpt uses the same persisted record.  Its onAdd override assigns
// the client-side world palette object ID; its first-render helper applies the loaded palette.
//
// Compatibility checked before writing this, unlike ESDropPointGroup where I checked afterwards:
//
//     original SimPalette::read      tree, Sim/code/simPalette.cpp:106
//     SimNetObject::read                       Parent::read(sio, a, b)
//     readSTString -> fileName           fileName = sio.readSTString()
//     status check                             status check
//
// Same record, same order, so inheriting the base's persistence produces the same bytes.
//
#ifndef _ESPALETTE_H_
#define _ESPALETTE_H_

#include <simPalette.h>

enum { SS_WORLD_PALETTE_OBJECT_ID = 0x27d };

class ESPalette : public SimPalette
{
   protected:
      typedef SimPalette Parent;

   public:
      DECLARE_PERSISTENT(ESPalette);
      bool onAdd();
      bool processArguments(int argc, const char **argv);
      bool open(const char *file, bool forceLoad = false);
      void applyOwnPaletteToWorld();
};

#endif
