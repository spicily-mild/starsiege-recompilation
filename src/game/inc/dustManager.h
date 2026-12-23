//--------------------------------------------------------------------------------------------
// DustManager -- the client world's pool of short-lived dust / debris effect images.
//
// RTTI descriptor, sizeof 0x4fc, base SimContainer.  Its constructor
// stores object id 0x28e, which is also its persistent tag.  The class owns:
//
//   The resource manager of its world, looked up in onAdd
//   A Random (0x3fc bytes) -- constructed with the default seed 0x8377
//   fifteen PoolBlock pointers, one per effect kind (zeroed in onAdd and after a flush)
//   eleven Resource<TS::Shape> handles; onAdd loads slots 1..9 from the fx_dust_*.dts table
//
// Every PoolBlock holds two lists of PoolEntry records, each of which wraps an fxRenderImage.
// A block is built with 50 entries on the reaped (free) list; a live entry is swept by
// updateAndReapEntries on every SimTimerEvent and moved back to the reaped list when it expires.
//--------------------------------------------------------------------------------------------

#ifndef _SSDUSTMANAGER_H_
#define _SSDUSTMANAGER_H_

#include <simBase.h>
#include <simContainer.h>
#include <simResource.h>
#include <simRenderGrp.h>
#include <fxRenderImage.h>
#include <m_random.h>
#include <ts.h>
#include <PERSIST.H>

#ifdef __BORLANDC__
#pragma option -a4
#endif
#ifdef _MSC_VER
#pragma pack(push,4)
#endif

#define DustManagerId                 0x28e      // object id and persistent tag
#define DUST_POOL_BLOCKS              15         // PoolBlock pointers
#define DUST_SHAPE_SLOTS              11         // Resource<TS::Shape> handles
#define DUST_FIRST_LOADED_SHAPE       1          // onAdd loads slots 1..9 (slot 0 and 10 stay empty)
#define DUST_LOADED_SHAPE_LIMIT       10
#define DUST_ENTRIES_PER_BLOCK        50         // 0x32 records built by allocateEffectPoolBlock
#define DUST_FADE_TIME                0.4f       // lifetime under which an entry's shape fades out

//--------------------------------------------------------------------------------------------
// One pooled effect.  `image` is an fxRenderImage constructed inline; its shape
// instance and animation thread are the ones the sweep fades and advances.  The two lifetimes
// count down in game seconds: `delay` first, then `lifetime`.
//--------------------------------------------------------------------------------------------
class PoolEntry
{
public:
   bool           animating;                 // cleared when the thread stops advancing
   fxRenderImage  image;
   float          lifetime;                  // counts down; <= 0 reaps the entry
   float          delay;                     // counts down first, lifetime untouched
   PoolEntry     *next;
   PoolEntry     *prev;

   PoolEntry();
   ~PoolEntry();
};

//--------------------------------------------------------------------------------------------
// Four pointers exactly -- the constructor zeroes all four and nothing
// else.  Two head/tail pairs: the live list is swept, the reaped list is appended to.
//--------------------------------------------------------------------------------------------
class PoolBlock
{
public:
   PoolEntry *headReaped;
   PoolEntry *tailReaped;
   PoolEntry *headLive;
   PoolEntry *tailLive;

   PoolBlock();
   ~PoolBlock();
};

class DustManager : public SimContainer
{
   typedef SimContainer Parent;

   ResourceManager   *resourceManager;
   Random             random;
public:
   PoolBlock         *blocks[DUST_POOL_BLOCKS];          // indexed by effect kind

private:
   Resource<TS::Shape> shapes[DUST_SHAPE_SLOTS];

public:
   DECLARE_PERSISTENT(DustManager);

   DustManager();
   ~DustManager();

   bool onAdd();
   void onRemove();
   bool processEvent(const SimEvent *event);
   bool processQuery(SimQuery *query);
   bool collectNearbyFxImages(SimRenderQueryImage *query);
   void spawnPooledEffect(const Point3F *position, UInt32 effectKey, float unused);

   void allocateEffectPoolBlock(int kind);
   bool updatePooledEffectNode(PoolEntry *entry, float dt);
   bool updateAndReapEntries(const SimTimerEvent *event);
   void releaseAllPooledEffects();
};

// The world's DustManager (object 0x28e), or NULL.
DustManager *resolveEffectSubsystem(SimManager *manager);

#ifdef __BORLANDC__
#pragma option -a.
#endif
#ifdef _MSC_VER
#pragma pack(pop)
#endif

#endif
