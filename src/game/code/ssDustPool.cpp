//--------------------------------------------------------------------------------------------
// DustManager -- the pool of dust / debris effect images.  The whole class is
// in this one TU: the constructor, destructor, onAdd / onRemove, the pool sweep and its
// predicate (994 calls), the flush (releaseAllPooledEffects) and the pool records.
//
// This file used to carry a second, different `class DustManager` (a 0x494-byte pad and a
// block array) next to a 76-byte SS_STUB_CLASS in ssGameClasses.cpp, and the link script refused
// to force it for that reason.  Both are gone: the one declaration is inc/ssDustManager.h, laid
// out from the RTTI record, the constructor and the methods below.
//
// The sweep walks 15 pool blocks; for each, it advances every live entry's timer and moves the
// expired ones onto the block's reaped list.  The predicate is the timer, and its
// only `false` exit is expiry, so `false` means reap.
//--------------------------------------------------------------------------------------------

#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <grdFile.h>             // its default-argument literals .dtb .dtf open the string pool,
#include <simAction.h>
#include <memory.h>
#include "dustManager.h"
#include <ssFxDetail.h>
#include <simEvDcl.h>
#include <ts_RenderContext.h>
#include <ts_camera.h>
#include <ts_light.h>
#include <m_dot.h>
#include <ssRandomScale.h>

// updateAndReapEntries reads the frame delta out of the SimTimerEvent the timer set posts.

// Original byte table: ten 15-entry material rows, the shape slot to load for each material and kind.
static const UInt8 sDustShapeByMaterial[ 150 ] = {
   5,10,5,5,5,5,5,5,5,5,5,5,10,5,5,
   6,3,6,6,6,6,6,6,6,6,6,6,3,6,6,
   6,3,6,6,6,6,6,6,6,6,6,6,3,6,6,
   4,9,4,4,4,4,4,4,4,4,4,4,9,4,4,
   5,10,5,5,5,5,5,5,5,5,5,5,5,5,5,
   7,3,7,7,7,7,7,7,7,7,7,7,7,7,7,
   1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
   2,8,2,2,2,2,2,2,2,2,2,2,8,2,2,
   2,8,2,2,2,2,2,2,2,2,2,2,8,2,2,
   2,8,2,2,2,2,2,2,2,2,2,2,8,2,2
};

// The original image has 34,424 zero bytes here, after the table and before onAdd's data.
static UInt8 sUnknownData_ssDustPool[ 34424 ] = { 0 };

//--------------------------------------------------------------------------------------------
// DustManager itself.
//--------------------------------------------------------------------------------------------
//@WRITTEN 0x0045cec4 DustManager::DustManager
DustManager::DustManager()
{
   containerMask = 0;
   id = DustManagerId;
}

//@WRITTEN 0x0045cf18 DustManager::~DustManager
DustManager::~DustManager()
{
}

//@WRITTEN 0x0045cf60 resolveEffectSubsystem
DustManager* resolveEffectSubsystem(SimManager* manager)
{
   return static_cast<DustManager*>(manager->findObject(DustManagerId));
}

// The dust shapes, slot by slot (slot 0 and slot 10 are never loaded).
//@WRITTEN 0x0045cf6c DustManager::onAdd
bool DustManager::onAdd()
{
   char* shapeNames[] = {
      0,
      "fx_dust_bl.dts",  "fx_dust_br.dts",  "fx_dust_gr.dts",  "fx_dust_or.dts",  "fx_dust_yl.dts",
      "fx_dust_lbl.dts", "fx_dust_lgr.dts", "fx_dust_dbr.dts", "fx_dust_dor.dts", "fx_dust_dyl.dts"
   };

   if (Parent::onAdd()) {
      resourceManager = SimResource::get(manager);
      for (int i = DUST_FIRST_LOADED_SHAPE; i < DUST_LOADED_SHAPE_LIMIT; i++)
         shapes[i] = resourceManager->load(shapeNames[i], true);

      memset(blocks, 0, sizeof(blocks));
      addToSet(SimRenderSetId);
      addToSet(SimTimerSetId);
      return true;
   }
   return false;
}

//@WRITTEN 0x0045d038 DustManager::onRemove
void DustManager::onRemove()
{
   releaseAllPooledEffects();
   Parent::onRemove();
}

//@WRITTEN 0x0045d04c DustManager::allocateEffectPoolBlock
void DustManager::allocateEffectPoolBlock(int kind)
{
   PoolBlock* pBlock = new PoolBlock;

   for (int i = 0; i < DUST_ENTRIES_PER_BLOCK; i++) {
      if (pBlock->tailReaped == 0) {
         pBlock->headReaped = pBlock->tailReaped = new PoolEntry;
      } else {
         pBlock->tailReaped->next = new PoolEntry;
         pBlock->tailReaped->next->prev = pBlock->tailReaped;
         pBlock->tailReaped = pBlock->tailReaped->next;
      }
   }

   blocks[kind] = pBlock;
}

//@WRITTEN 0x0045d0f0 DustManager::spawnPooledEffect
void DustManager::spawnPooledEffect( const Point3F *position, UInt32 effectKey, float unused )
{
   const Int32 kind = effectKey & 0xff;
   Resource<TS::Shape> shape;
   const Int32 material = ( (Int32) effectKey & 0xff00 ) >> 8;
   shape = shapes[ sDustShapeByMaterial[ material * 15 + kind ] ];
   if( (bool) shape )
   {
      if( !blocks[ kind ] )
         allocateEffectPoolBlock( kind );
      PoolBlock *block = blocks[ kind ];
      PoolEntry *entry;
      if( block->headReaped )
      {
         entry = block->headReaped;
         block->headReaped = block->headReaped->next;
         if( !block->headReaped )
            block->tailReaped = 0;
         if( !entry->image.shape )
         {
            entry->image.transform.identity();
            entry->image.shape = new TS::ShapeInstance( shape, *resourceManager );
            entry->image.thread = entry->image.shape->CreateThread();
            entry->image.thread->setTimeScale( (float)( 0.8L * entry->image.thread->getSequence().fDuration ) );
         }
         if( block->headLive )
            block->headLive->prev = entry;
         entry->next = block->headLive;
         entry->prev = 0;
         block->headLive = entry;
         if( !block->tailLive )
            block->tailLive = entry;
         entry->image.transform.p = *position;
         entry->lifetime = random.getInt() * SS_RANDOM_UNIT_F * 0.2f + 0.75f;
         entry->delay = 0.25f;
         entry->image.thread->SetPosition( 0.0f );
         entry->image.shape->setAlphaAlways( true, 1.0f );
         entry->animating = true;
      }
   }
}

// The declarations stand at the top, C style: the frame is radius, lights, firstLight (zeroed
// first), context in a register.  radius holds the detail level until it becomes the squared cull distance; ambient and the
// camera position are declared and then assigned (one register per copy); the block is read once into a local.
//@WRITTEN 0x0045d330 DustManager::collectNearbyFxImages
bool DustManager::collectNearbyFxImages( SimRenderQueryImage *query )
{
   float radius;
   TSRenderContext *context;
   TS::SceneLighting *lights;
   TS::Light *firstLight = 0;
   context = query->renderContext;
   lights = context->getLights();
   manager->findObject( SimRootContainerId );
   ColorF ambient;
   ambient = lights->getAmbientIntensity();
   ColorF intensity;
   if( lights->size() > 0 )
   {
      firstLight = ( *lights )[ 0 ];
      intensity.set( firstLight->fLight.fRed, firstLight->fLight.fGreen, firstLight->fLight.fBlue );
   }
   query->count = 0;
   Point3F cameraPosition;
   cameraPosition = context->getCamera()->getTCW().p;
   radius = ssFxSmokeDustDetail;
   if( radius >= 0.3f )
   {
      radius *= 1500.0f;
      radius *= radius;
      for( int i = 0; i < DUST_POOL_BLOCKS && query->count < SimRenderQueryImage::MaxImage; ++i )
      {
         PoolBlock *block = blocks[ i ];
         if( block )
         {
            PoolEntry *entry = block->headLive;
            while( entry && query->count < SimRenderQueryImage::MaxImage )
            {
               Point3F distance;
               distance = entry->image.transform.p - cameraPosition;
               if( !( m_asm_dot3( &distance, &distance ) >= radius ) )
               {
                  entry->image.faceCamera( *context, true );
                  entry->image.setSortValue( context->getCamera() );
                  query->image[ query->count++ ] = &entry->image;
               }
               entry = entry->next;
            }
         }
      }
   }
   lights->setAmbientIntensity( ambient );
   if( firstLight )
      firstLight->setIntensity( intensity );
   return true;
}

//--------------------------------------------------------------------------------------------
// updatePooledEffectNode -- the sweep's predicate.
//
// `this` is in a register and is never read.  The prologue copies the entry pointer, and every memory reference
// in the body is off the entry -- or off the frame delta argument.  It is a member only by
// its mangled name, `@DustManager@updatePooledEffectNode$qqrp9PoolEntryf`: __fastcall, this in
// a register, the PoolEntry* in a second, the float on the stack, the callee pops 4.
//
// THE ONE `false` exit is expiry, which is what lets updateAndReapEntries above read a false
// return as "reap this entry".  Three things happen on the way there and they are in this order:
//
//   0x45d58d   delay > 0      -> delay -= dt, return true.  The lifetime is NOT touched while the
//                               delay is running, which is what makes the two fields a delay and a
//                               lifetime rather than two timers.
//   0x45d59e   lifetime -= dt; <= 0 -> return false.
//              increase.  The old time is saved to a stack slot before the call and compared with
//              strict greater-than after it, so the flag survives only a strict increase.
//   0x45d5e0   lifetime < 0.4 -> arm the target's fade.
//
// THE 0.4 threshold and the multiplier are the same number.  0x45d638 is 0.4f (cd cc cc 3e) and
// The pool constant is an 80-bit constant that is 1/0.4f to the bit -- so the original TBYTE load and multiply is
// Borland folding a divide BY 0.4f into a reciprocal multiply at extended precision, not a
// separate magic number.  Written as the divide it came from; the generated code is checked
// against the original bytes rather than assumed.
//--------------------------------------------------------------------------------------------
//@WRITTEN 0x0045d584 DustManager::updatePooledEffectNode
bool DustManager::updatePooledEffectNode(PoolEntry* in_pEntry, float in_dt)
{
   if (in_pEntry->delay <= 0.0f) {
      if ((in_pEntry->lifetime -= in_dt) > 0.0f) {
         if (in_pEntry->animating) {
            float before = in_pEntry->image.thread->getPosition();

            in_pEntry->image.thread->AdvanceTime(in_dt);
            if (in_pEntry->image.thread->getPosition() <= before)
               in_pEntry->animating = false;
         }

         if (in_pEntry->lifetime < DUST_FADE_TIME)
            in_pEntry->image.shape->setAlphaAlways(true, in_pEntry->lifetime / DUST_FADE_TIME);

         return true;
      } else
         return false;
   } else {
      in_pEntry->delay -= in_dt;
      return true;
   }
}

//@WRITTEN 0x0045d648 DustManager::updateAndReapEntries
bool DustManager::updateAndReapEntries(const SimTimerEvent* event)
{
   for (int i = 0; i < 15; i++) {
      PoolBlock* pBlock = blocks[i];

      if (pBlock != 0) {
         PoolEntry* pEntry = pBlock->headLive;

         while (pEntry != 0) {
            PoolEntry* pNext = pEntry->next;

            if (updatePooledEffectNode(pEntry, event->timerInterval) == false) {
               // Unlink from the live list.
               if (pEntry->prev != 0) {
                  if (pEntry == pBlock->tailLive)
                     pBlock->tailLive = pBlock->tailLive->prev;

                  pEntry->prev->next = pEntry->next;
               } else {
                  if (pEntry == pBlock->tailLive)
                     pBlock->tailLive = 0;

                  pBlock->headLive = pEntry->next;
               }

               if (pEntry->next != 0)
                  pEntry->next->prev = pEntry->prev;

               //-----------------------------------------------------------------------------
               // Append to the reaped list. Two details are reproduced rather than tidied,
               // because the instruction stream has them: the tail advances via `tailReaped =
               // tailReaped->next` instead of `= pEntry`, and `prev` is then read back OUT of
               // tailReaped -- which by that point is pEntry, so prev points at the entry
               // itself.
               //-----------------------------------------------------------------------------
               if (pBlock->tailReaped != 0) {
                  pBlock->tailReaped->next = pEntry;
                  pBlock->tailReaped       = pBlock->tailReaped->next;
               } else {
                  pBlock->tailReaped = pEntry;
                  pBlock->headReaped = pEntry;
               }

               pEntry->next = 0;
               pEntry->prev = pBlock->tailReaped;
            }

            pEntry = pNext;
         }
      }

   }

   return true;
}

//@WRITTEN 0x0045d750 DustManager::processQuery
bool DustManager::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      case SimRenderQueryImageType:
         return collectNearbyFxImages( static_cast<SimRenderQueryImage *>( query ) );
   }
   return false;
}

//@WRITTEN 0x0045d764 DustManager::processEvent
bool DustManager::processEvent(const SimEvent* event)
{
   switch (event->type) {
      case SimTimerEventType:
         return updateAndReapEntries(static_cast<const SimTimerEvent*>(event));
   }
   return false;
}

// Console `flushDustManager`, scene changes: drop every pooled record and forget the blocks.
//@WRITTEN 0x0045d778 DustManager::releaseAllPooledEffects
void DustManager::releaseAllPooledEffects()
{
   for (int i = 0; i < DUST_POOL_BLOCKS; i++)
      if (blocks[i])
         delete blocks[i];

   memset(blocks, 0, sizeof(blocks));
}

//--------------------------------------------------------------------------------------------
// The pool records.  A PoolEntry builds its fxRenderImage inline and parks it as a translucent
// image; destroying one tears down the shape instance and the animation thread it owns.
//--------------------------------------------------------------------------------------------
//@WRITTEN 0x0045d7b8 PoolEntry::PoolEntry
PoolEntry::PoolEntry()
   : animating(false)
{
   lifetime = 0.0f;
   next = 0;
   prev = 0;
   image.itype = SimRenderImage::Translucent;
   image.shape = 0;
   image.thread = 0;
}

//@WRITTEN 0x0045d840 PoolEntry::~PoolEntry
PoolEntry::~PoolEntry()
{
   if (image.shape) {
      if (image.thread)
         image.shape->DestroyThread(image.thread);
      delete image.shape;
   }
}

//@WRITTEN 0x0045d880 PoolBlock::PoolBlock
PoolBlock::PoolBlock()
{
   headReaped = 0;
   tailReaped = 0;
   headLive = 0;
   tailLive = 0;
}

// Both lists are walked head to tail and every record deleted: the live list first.
//@WRITTEN 0x0045d894 PoolBlock::~PoolBlock
PoolBlock::~PoolBlock()
{
   PoolEntry* pEntry;
   while (headLive) {
      pEntry = headLive;
      headLive = headLive->next;
      delete pEntry;
   }
   while (headReaped) {
      pEntry = headReaped;
      headReaped = headReaped->next;
      delete pEntry;
   }
}

IMPLEMENT_PERSISTENT_TAG(DustManager, DustManagerId);

