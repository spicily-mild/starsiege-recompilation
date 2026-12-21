//
// ssTickTargetGate.h -- the three inline tests and the target-gate block of the original vehicle tick, written
// the way they compile.
#ifndef _SSTICKTARGETGATE_H_
#define _SSTICKTARGETGATE_H_

//---------------------------------------------------------------------------------------------
// The three tests the original vehicle code inlines, written the way it compiled.
//
// SS_VEH_ON_SERVER: `SimGame::get()->getManager( 1 ) == obj->manager`
// at every site, re-evaluated each time.  (ssEventIsManagerOne is the same expression out of line.)
//
// The flag words are BitSet32s: a direct test is one bool conversion of BitSet32::test (it returns
// UInt32), and a test through a bool accessor converts a second time -- the shape of
// against the other call sites.
//---------------------------------------------------------------------------------------------
// A macro, not an inline bool function: a bool-returning inline adds a conversion,
// and the original sites branch straight off the compare.
#define SS_VEH_ON_SERVER( v ) \
   ( ( v )->getManager() == SimGame::get()->getManager( SimGame::SERVER ) )

#define SSSS_ORDER_SPEAK   1
#define SSSS_ORDER_CODE    2
#define SSSS_ORDER_TARGET  0

//---------------------------------------------------------------------------------------------
// Block 1 of advanceNetObjectSubsystems, as its own function: the original
// code is inline in the tick; it is split out only so suite p4SubsysSensor can drive it on a
// fixture (the six blocks after it read ~40 more vehicle fields). Same order, same reads. This is
// the H5 self-order: a tracked target whose type word lacks 0x10000, on the server with [0x5d8] &
// 1, posts the 0x464 Attack record with targetId 0 to the vehicle itself.
//---------------------------------------------------------------------------------------------
#define SS_TICK_TARGET_GATE( vehicle ) \
   /*------------------------------------------------------------------------------------------ */ \
   /* BLOCK 1 -- THE TARGET GATE.  Same predicate as updateSensorState's order-event */ \
   /* gate, and the same [ebp-4] spill of the type word that nothing reads back. */ \
   /*------------------------------------------------------------------------------------------ */ \
   { \
   /* The type word is copied to [ebp-4] (a BitSet32 by value) and tested there. */ \
      if( ( vehicle )->trackedTarget != 0 && \
          !( vehicle )->trackedTarget->getType().test( SSTargetableObjectType ) ) \
      { \
         if( SS_VEH_ON_SERVER( vehicle ) && \
             vehicle->isLocallyOwned() ) \
         { \
            ssPostSquadOrder( SSSS_ORDER_SPEAK, ( vehicle ), SSSS_ORDER_CODE, \
                              SSSS_ORDER_TARGET, 0, 0 ); \
         } \
         else \
         { \
   /* THE MANAGER TEST AGAIN, and this time the MATCH takes the damage arm: */ \
   /* a server vehicle that failed the `& 1` test above lands here and falls into */ \
   /* updateDamageStateAndEffects. */ \
            if( SS_VEH_ON_SERVER( vehicle ) || \
                !( vehicle )->vehicleStateFlags.test( 1 ) || \
                !( vehicle )->computerRecord.exceedsAutoThreshold() ) \
               ( vehicle )->setTrackedTarget( 0 ); \
            else \
               vehicle->updateSensorContactsAndEffects( 1 ); \
         } \
      } \
      else \
      { \
   /* NO VALID TARGET.  A deferred sensor refresh, consumed once. */ \
         if( ( vehicle )->sensorRefreshPending != 0 ) \
         { \
            vehicle->updateSensorContactsAndEffects( 1 ); \
            ( vehicle )->sensorRefreshPending = 0;                         /* AFTER the call, not before */ \
         } \
      } \
   }

#endif
