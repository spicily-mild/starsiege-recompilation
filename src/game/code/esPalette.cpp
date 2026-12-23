//
// esPalette.cpp -- ESPalette, recovered from Starsiege.exe .
// See inc/esPalette.h for why there is no constructor body and no read/write here.
//
// Without this the loader reports `tag=ESpt UNREGISTERED` for
// Multiplayer/ctf_balance_of_power.mis -- and an unregistered tag does not skip one record, it
// desynchronises every record after it, because the loader cannot know a record's length without
// the class that reads it.
//
#include <FearDcl.h>
#include <simPalette.h>
#include <esPalette.h>
#include <simGame.h>
#include <simWorld.h>
#include <simResource.h>
#include <stringTable.h>

//---------------------------------------------------------------------------------------------
// The persistent registration.
//
// TAGS, not TAG: the FOURCC identifies the class in a FILE, the persist tag identifies it on the
// WIRE.
//
// SimPalette, the base, is already declared the same way:
//     IMPLEMENT_PERSISTENT_TAGS( SimPalette, FOURCC('S','p','p','l'), SimPalettePersTag )
// so this makes the subclass consistent with it rather than inventing a pattern.
IMPLEMENT_PERSISTENT_TAGS( ESPalette, FOURCC( 'E', 'S', 'p', 't' ), ESPalettePersTag );

//@WRITTEN 0x004bf64c ESPalette::onAdd
bool ESPalette::onAdd()
{
   if (!Parent::onAdd())
      return false;
   if (manager != SimGame::get()->getManager(SimGame::SERVER))
      manager->assignId(this, SS_WORLD_PALETTE_OBJECT_ID);
   return true;
}

// SimPalette::processArguments's argument-count test, without the forceLoad spelling; the base's open is called outright.
//@ 0x004bf688
bool ESPalette::processArguments(int argc, const char **argv)
{
   if (argc == 1)
      return SimPalette::open(argv[0], false);
   return true;
}

// SimPalette::open, answering true whenever there is a manager.
//@ 0x004bf698
bool ESPalette::open(const char *file, bool /*forceLoad*/)
{
   if (manager)
   {
      if (fileName != file)
         fileName = stringTable.insert(file);
      palette = SimResource::get(manager)->load(fileName);
      return true;
   }
   return false;
}

//@WRITTEN 0x004bf708 ESPalette::applyOwnPaletteToWorld
void ESPalette::applyOwnPaletteToWorld()
{
   if (bool(palette))
      SimGame::get()->getWorld()->setPalette(palette, 0);
}

