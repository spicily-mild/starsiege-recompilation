//
// ssSquadCommand.cpp -- the squad command parser and its two helpers: the module that starts at the
// header-static series (armor-first, then the chat-flood wrappers), split from ssSquadOrder.cpp.
//
#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssChatFlood.h>
#include <ssCampaignSquadState.h>
#include <simGame.h>
#include <simSetIterator.h>
#include <ssVehicleOrder.h>
#include <netGhostManager.h>
#include <ssTeamRelation.h>
#include <ssOnAddInit.h>
#include <FearPlayerPSC.h>
#include <BayesNet.h>
#include <ssAreaDetach.h>
#include <ssSelection.h>
#include <ssSetWalk.h>

extern SSFormationTable gSSFormations;   // defined below


// Already in the image (build/link/rebuilt.map), declared here with their tree signatures.
struct SSHcSetTargetOps;
struct SSHcSetTargetInputs;
struct SSSetTargetActions;

// The vehicle's order list is the typed member Vehicle::orderList (VectorPtr<Vehicle::Order *>: a count,
// a size and the data).
typedef VectorPtr<Vehicle::Order *> SSOrderList;

//=============================================================================================
// The global object vector's appender (HercPlugin::consoleCallback's
// localNavIgnoreObject and localNavIgnoreEverything, push the object they looked up).
// The original body is Vector<>::push_back on a Vector global. The rebuild's stand-in is the POD
// SSAiGlobalObjectVector (aiManeuverFiring.cpp defines it, because a real Vector global would run a constructor
// the image does not have: its block size stays 0), so THIS file, which never includes that POD's header,
// declares the same symbol with the type it has in the original source.
//=============================================================================================
extern VectorPtr<VehicleDefinition *> gSsVehicleDefinitions;
extern VectorPtr<SimObject *> gSSAiTrackedObjects;       // defined in aiManeuverFiring.cpp

//---------------------------------------------------------------------------------------------
// Which count names the formation: -1 for an untargetable object, the touch list's
// attacker count for a 0x200-typed one (a vehicle), the order list's size for a 0x1000-typed one, else 0.  The
// type word is RE-READ for each test (three loads).
//---------------------------------------------------------------------------------------------


//=============================================================================================
//@WRITTEN 0x004ab458 lookupSquadCommandByName
Int32 lookupSquadCommandByName( const char *name )
{
   // read from the image (tmp/r12b/squadtab.py): {char*, code} x 17.
   static const struct { const char *name; UInt32 code; } table[ 17 ] =
   {
      { "Clear", SquadCommandClear },
      { "Attack", SquadCommandAttack },
      { "Guard", SquadCommandGuard },
      { "Formation", SquadCommandFormation },
      { "Speed", SquadCommandSpeed },
      { "Retreat", SquadCommandRetreat },
      { "Rotation", SquadCommandRotation },
      { "MakeLeader", SquadCommandMakeLeader },
      { "HoldFire", SquadCommandHoldFire },
      { "HoldPosition", SquadCommandHoldPosition },
      { "Cloak", SquadCommandCloak },
      { "UseActiveRadar", SquadCommandUseActiveRadar },
      { "ShutDown", SquadCommandShutDown },
      { "Height", SquadCommandHeight },
      { "FlyThrough", SquadCommandFlyThrough },
      { "ZigZag", SquadCommandZigZag },
      { "Acknowledge", SquadCommandAcknowledge }
   };


   for( Int32 i = 0; i < 17; i++ )
      if( stricmp( table[ i ].name, name ) == 0 )
         return (Int32) table[ i ].code;
   return -1;
}

//=============================================================================================
// The switch on lookupSquadCommandByName's code:
// the eight codes 0x200, 0x400, 0x04000000, 0x08000000, 0x10000000, 0x20000000,
// 0x40000000 and 0x80000000 share ONE arm; -1 (unknown) and any other value take the
// default, the console message.
//
// Every event is the 0x464 record (built inline on the stack: SimEvent base, type,
// then the speak flag, the code and three argument dwords) handed to the recipient's processEvent.
// What the arms put in the three dwords, read from the stores:
//     arm            speak          arg1               arg2                arg3
//     Clear  1       squadMate      0                  0                   0
//     Attack 2       squadMate      target id / 0      0                   0
//     Guard  4 (6 args)  squadMate  0                  &Point3F (stack)    0
//     Guard  4 (else)    squadMate  target id          0                   0
//     Formation 8    squadMate      tgt id/primary id  formation index     0     (no set walk)
//     Speed  0x10    0              (char) squadMate   0                   low 0 / medium 1 / high 2
//     Retreat 0x20   squadMate      target id or 0     0                   0
//     Rotation 0x40  squadMate      tgt id/primary id  formation index     0     (no set walk)
//     Height 0x80    0              (char) squadMate   atol( argv[3] )     atol( argv[4] )
//     FlyThrough 0x100   0          (char) squadMate   0                   (char) '1'|'t'|'T'
//     shared         squadMate      0                  (char) true|on|set  0
// "set walk": a primary that is a SimSet gets one event per member through the
// inline SimSetIterator (a count and entries of 8 bytes; `*itr` is the last entry dereferenced).
// Formation and Rotation instead replace the primary by the set's first member when that member is a
// Vehicle, reading objects[0] whatever the count.
//=============================================================================================
// ssPostSquadOrder (inline) is declared in inc/ssSquadOrder.h, shared with Turret's resolveOrderTargets.

// Formation / Rotation: the set's first member, if it is a Vehicle, stands for the set.
static inline SimObject *squadLeaderOf( SimObject *primary )
{
   SimSet *s = dynamic_cast<SimSet *>( primary );
   if( s != 0 )
   {
      SimObject *first = (*s)[ 0 ];
      Vehicle *v = dynamic_cast<Vehicle *>( first );
      if( v != 0 )
         primary = v;
   }
   return primary;
}



//---------------------------------------------------------------------------------------------
// resolveLocalPlayerSquadObject (159 B): id -1 or no saved game -> 0; the server
// manager; "PlayerSquad\player" cast to Vehicle; its owner stream's ghost manager
// resolves the id; a removed object (SimObject flags & 3) -> 0.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ab48c resolveLocalPlayerSquadObject
static SimObject *resolveLocalPlayerSquadObject( Int32 id )
{
   if( id == -1 || !gCampaignRoster.saveGameLoaded )
      return 0;
   SimManager *mgr = SimGame::get()->getManager( SimGame::SERVER );
   if( mgr == 0 )
      return 0;
   Vehicle *v = dynamic_cast<Vehicle *>( mgr->findObject( "PlayerSquad\\player" ) );
   if( v == 0 )
      return 0;
   SimNetObject *t = v->ownerPsc->getOwner()->getGhostManager()->resolveGhostParent( id );
   if( t == 0 || t->isRemoved() )
      return 0;
   return t;
}

// Match (2026-12-02): the cut.  The in-loop post parameters tie at one weight and enter the 31-entry table in
// loop-pass order (reference/BCC32-ALLOCATOR.md, "Large functions"); the original Attack and Guard object arms keep
// their work inside `if( target != 0 || none )` / `if( target != 0 )` (one halving more), so Speed's loop posts get the
// registers and Attack's are homed.  Then Rotation's `( v = dynamic_cast .. ) != 0` and FlyThrough's `char c`.
//@WRITTEN 0x004ab52c parseSquadOrder
void parseSquadOrder( CMDConsole *console, int argc, const char *argv[], bool squadMate )
{
   SimManager *mgr = SimGame::get()->getManager( SimGame::SERVER );   const char *given[ 8 ]; if( argc < 8 ) { for( int i = 0; i < 8; i++ ) given[ i ] = i < argc ? argv[ i ] : ""; argv = given; }   // stable build: 1.004 reads argv[ 3 ] to [ 5 ] without asking argc; a value left out is empty text (off, 0), not what the array held
   SimObject  *primary = mgr->findObject( argv[ 1 ] );
   if( primary == 0 || primary == (SimObject *) mgr )
      return;

   const UInt32 code  = (UInt32) lookupSquadCommandByName( argv[ 2 ] );

   switch( code )
   {
   //------------------------------------------------------------------------------------------
   case SquadCommandClear:
   {
      SimSet *pSet = dynamic_cast<SimSet *>( primary );
      if( pSet != 0 )
      {
         for( SimSetIterator itr( pSet ); *itr; ++itr )
            ssPostSquadOrder( squadMate, *itr, code, 0, 0, 0 );
         return;
      }
      ssPostSquadOrder( squadMate, primary, code, 0, 0, 0 );
      return;
   }

   //------------------------------------------------------------------------------------------
   case SquadCommandAttack:
   {
      SimObject *target = 0;
      bool       none   = false;
      if( squadMate )
      {
         target = resolveLocalPlayerSquadObject( atoi( argv[ 3 ] ) );
         if( target != 0 )
         {
            Vehicle *v = dynamic_cast<Vehicle *>( target );
            if( v != 0 )
            {
               // the team-hostility test, inlined (bitMaskToIndex and
               // the row), on the PRIMARY's and the target vehicle's team masks.
               if( !teamsHostile( (UInt8) ( (Vehicle *) primary )->team, (UInt8) v->team ) )                               // the inline predicate: materialises its bool, tests it
               {
                  ( (Vehicle *) primary )->maybePostRandomChatMessage( 0x24, 2, 1.0f, 2.0f, 0 );
                  return;
               }
            }
            ( (Vehicle *) primary )->maybePostRandomChatMessage( 6, 2, 1.0f, 2.0f, 0 );
         }
         else
            ( (Vehicle *) primary )->maybePostRandomChatMessage( 0x24, 2, 1.0f, 2.0f, 0 );
      }
      else if( strcmp( argv[ 3 ], "0" ) == 0 )
         none = true;
      else
         target = mgr->findObject( argv[ 3 ] );

      if( primary == target && primary->getGroup() != target )
         return;
      if( target != 0 || none )
      {
         SimSet *pSet = dynamic_cast<SimSet *>( primary );
         SimSet *tSet = dynamic_cast<SimSet *>( target );

         if( pSet != 0 )
         {
            for( SimSetIterator itr( pSet ); *itr; ++itr )
            {
               if( tSet != 0 )
               {
                  // The target set is walked from the last member down; the end is re-read each pass.
                  for( SimSet::iterator q = tSet->end() - 1; q != tSet->begin() - 1; q-- )
                     ssPostSquadOrder( squadMate, *itr, code, (*q)->getId(), 0, 0 );
               }
               else
                  ssPostSquadOrder( squadMate, *itr, code,
                                    none ? 0 : target->getId(), 0, 0 );
            }
            return;
         }

         if( tSet != 0 )
         {
            for( SimSet::iterator q = tSet->end() - 1; q != tSet->begin() - 1; q-- )
               ssPostSquadOrder( squadMate, primary, code, (*q)->getId(), 0, 0 );
            return;
         }

         ssPostSquadOrder( squadMate, primary, code,
                           none ? 0 : target->getId(), 0, 0 );
         return;
      }
      return;
   }

   //------------------------------------------------------------------------------------------
   case SquadCommandGuard:
   {
      if( argc == 6 )
      {
         // A POINT: three atof results to floats, then the Point3F; the event carries its address.
         Point3F p( atof( argv[ 3 ] ), atof( argv[ 4 ] ), atof( argv[ 5 ] ) );

         SimSet *pSet = dynamic_cast<SimSet *>( primary );
         if( pSet != 0 )
         {
            for( SimSetIterator itr( pSet ); *itr; ++itr )
               ssPostSquadOrder( squadMate, *itr, code, 0, (Int32) &p, 0 );
            return;
         }
         ssPostSquadOrder( squadMate, primary, code, 0, (Int32) &p, 0 );
         return;
      }

      // AN object.
      SimObject *target;
      if( squadMate )
         target = resolveLocalPlayerSquadObject( atoi( argv[ 3 ] ) );
      else
         target = mgr->findObject( argv[ 3 ] );
      if( primary == target && primary->getGroup() != target )
         return;
      if( target != 0 )
      {
         SimSet *pSet = dynamic_cast<SimSet *>( primary );
         if( pSet != 0 )
         {
            for( SimSetIterator itr( pSet ); *itr; ++itr )
               ssPostSquadOrder( squadMate, *itr, code, target->getId(), 0, 0 );
            return;
         }
         ssPostSquadOrder( squadMate, primary, code, target->getId(), 0, 0 );
      }
      return;
   }
   break;

   //------------------------------------------------------------------------------------------
   case SquadCommandFormation:
   {
      {                                                               // Formation / Rotation: the set's first member, if a Vehicle, stands for the set -- in line, on the arm's own `primary` register
         SimSet *leaderSet;
         if( ( leaderSet = dynamic_cast<SimSet *>( primary ) ) != 0 )
         {
            Vehicle *v;
            if( ( v = dynamic_cast<Vehicle *>( (*leaderSet)[ 0 ] ) ) != 0 )
               primary = v;
         }
      }
      Int32 index = -1;
      if( argc > 3 )
      {
         for( Int32 i = 0; i < gSSFormations.size(); i++ )            // count re-read
            if( stricmp( argv[ 3 ], gSSFormations[ i ].name ) == 0 )
            {
               index = i;
               break;
            }
         if( index == -1 )
            return;
      }
      else
      {
         ssPostSquadOrder( squadMate, primary, code, 0, 0, 0 );
         return;
      }

      SimObject *target = 0;
      if( argc == 5 )
      {
         target = mgr->findObject( argv[ 4 ] );
         ssPostSquadOrder( squadMate, primary, code, target->getId(), index, 0 );
         return;                                                      // (no null test: as in the original)
      }
      ssPostSquadOrder( squadMate, primary, code, primary->getId(), index, 0 );
      return;
   }

   //------------------------------------------------------------------------------------------
   case SquadCommandRotation:
   {
      {                                                               // Formation / Rotation: the set's first member, if a Vehicle, stands for the set -- in line, on the arm's own `primary` register
         SimSet *leaderSet;
         if( ( leaderSet = dynamic_cast<SimSet *>( primary ) ) != 0 )
         {
            Vehicle *v;
            if( ( v = dynamic_cast<Vehicle *>( (*leaderSet)[ 0 ] ) ) != 0 )
               primary = v;
         }
      }
      // The local is never initialised: no match leaves it as the frame held it, and the LAST
      // match wins (no break).  Both as in the original.
      Int32 index;
      for( Int32 i = 0; i < gSSFormations.size(); i++ )               // count re-read
         if( stricmp( argv[ 3 ], gSSFormations[ i ].name ) == 0 )
            index = i;

      SimObject *target = 0;
      if( argc == 5 )
      {
         target = mgr->findObject( argv[ 4 ] );
         ssPostSquadOrder( squadMate, primary, code, target->getId(), index, 0 );
         return;
      }
      ssPostSquadOrder( squadMate, primary, code, primary->getId(), index, 0 );
      return;
   }

   //------------------------------------------------------------------------------------------
   case SquadCommandSpeed:
   {
      Int32 speed = 0;
      if( stricmp( argv[ 3 ], "low" ) == 0 )
         speed = 0;
      else if( stricmp( argv[ 3 ], "medium" ) == 0 )
         speed = 1;
      else if( stricmp( argv[ 3 ], "high" ) == 0 )
         speed = 2;

      SimSet *pSet = dynamic_cast<SimSet *>( primary );
      if( pSet != 0 )
      {
         for( SimSetIterator itr( pSet ); *itr; ++itr )
            ssPostSquadOrder( 0, *itr, code, squadMate, 0, speed );
         return;
      }
      ssPostSquadOrder( 0, primary, code, squadMate, 0, speed );
      return;
   }

   //------------------------------------------------------------------------------------------
   case SquadCommandHeight:
   {
      if( argc != 5 )
         return;
      Int32 lo = atoi( argv[ 3 ] );
      Int32 hi = atoi( argv[ 4 ] );
      SimSet *pSet = dynamic_cast<SimSet *>( primary );
      if( pSet != 0 )
      {
         for( SimSetIterator itr( pSet ); *itr; ++itr )
            ssPostSquadOrder( 0, *itr, code, squadMate, lo, hi );
         return;
      }
      ssPostSquadOrder( 0, primary, code, squadMate, lo, hi );
      return;
   }

   //------------------------------------------------------------------------------------------
   case SquadCommandFlyThrough:
   {
      if( argc != 4 )
         return;
      char c = argv[ 3 ][ 0 ];
      bool on = ( c == '1' || c == 't' || c == 'T' );
      SimSet *pSet = dynamic_cast<SimSet *>( primary );
      if( pSet != 0 )
      {
         for( SimSetIterator itr( pSet ); *itr; ++itr )
            ssPostSquadOrder( 0, *itr, code, squadMate, 0,
                              on );
         return;
      }
      ssPostSquadOrder( 0, primary, code, squadMate, 0,
                        on );
      return;
   }

   //------------------------------------------------------------------------------------------
   case SquadCommandRetreat:
   {
      if( argc > 3 )
      {
         SimObject *target = mgr->findObject( argv[ 3 ] );
         SimSet *pSet = dynamic_cast<SimSet *>( primary );
         if( pSet != 0 )
         {
            for( SimSetIterator itr( pSet ); *itr; ++itr )
               ssPostSquadOrder( squadMate, *itr, code,
                                 target ? target->getId() : 0, 0, 0 );
            return;
         }
         ssPostSquadOrder( squadMate, primary, code,
                           target ? target->getId() : 0, 0, 0 );
         return;
      }
      ssPostSquadOrder( squadMate, primary, code, 0, 0, 0 );              // no set walk
      return;
   }

   //------------------------------------------------------------------------------------------
   // the commands that take an on/off argument.
   case SquadCommandZigZag:
   case SquadCommandAcknowledge:
   case SquadCommandMakeLeader:
   case SquadCommandHoldFire:
   case SquadCommandHoldPosition:
   case SquadCommandCloak:
   case SquadCommandUseActiveRadar:
   case SquadCommandShutDown:
   {
      // ALL three stricmps run (`|`, not `||`); NO argc test guards argv[3].
      bool on = ( ( stricmp( argv[ 3 ], "true" ) == 0 ) |
                  ( stricmp( argv[ 3 ], "on" ) == 0 ) |
                  ( stricmp( argv[ 3 ], "set" ) == 0 ) ) != 0;
      SimSet *pSet = dynamic_cast<SimSet *>( primary );
      if( pSet != 0 )
      {
         for( SimSetIterator itr( pSet ); *itr; ++itr )
            ssPostSquadOrder( squadMate, *itr, code, 0, on, 0 );
         return;
      }
      ssPostSquadOrder( squadMate, primary, code, 0, on, 0 );
      return;
   }

   //------------------------------------------------------------------------------------------
   default:
      // The original message prints argv[1], the object, not the order name.
      console->printf( "parseOrder: unknown order: %s", argv[ 1 ] );
      return;
   }
}

//=============================================================================================
// The rest of the module, in address order: the object-event dispatcher and its arms,
// the order records.  Merged from aiOrderChatter.cpp and ssSquadOrder.cpp.
//=============================================================================================

static bool detachAndClearAttachment( Vehicle *self, SSObjectEvent * /*ev*/ );
static bool handleAttachEventWithChatter( Vehicle *self, SSObjectEvent *ev );
static bool postDeferredCallbackRecord( Vehicle *self, SSObjectEvent *ev );
static bool postRandomAcknowledgeChatter( Vehicle *self, SSObjectEvent * /*ev*/ );
static bool runCallbackOverSet( Vehicle *self, SSObjectEvent *ev );


// Placed elsewhere; restated with their definitions' exact parameter lists.
struct SSHcSetTargetOps;
struct SSHcSetTargetInputs;
struct SSSetTargetActions;
void  esPlaceNavMarker( Vehicle *vehicle, bool attachToSet, bool useGivenZ, Point2F at );
extern Random ssGameRandom;                                                     // Random::getInt is called as a member
extern bool gSquawkEnabled;


#define SSCA_RAND_SCALE  ( 1.0f / 4294967296.0f )

SSFormationTable gSSFormations;                                      // (the newFormation arm in ssDatPlugin.cpp appends to it)

//---------------------------------------------------------------------------------------------
// at its original arity: the object and nothing else, byte-exact. The server manager is
// asked HERE, as in the original (SimGame::get getManager(1)), rather than handed
// in; the state-flag bit-0 test is BitSet32::test converted to a bool, as in the original.  ssHercObject.cpp
// calls this one; the
// three-argument ssRunSpawnHookOnAuthoritativeSide above stays for its tests.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ad4e0 Vehicle::runSpawnHookIfAuthoritative
void Vehicle::runSpawnHookIfAuthoritative()
{
   // The two casts of `this` are kept: a Vehicle * local here adds four bytes to the original body.
   if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
   {
      bool bit0 = vehicleStateFlags.test( SS_VEHICLE_STATE_LOCALLY_OWNED );
      if( bit0 )
         notifyLastAttachedObject( 0 );
   }
}


//=============================================================================================
//  7.  applyTaskCommandToController
//
//  Vehicle::processEvent's 0x454 arm.
//
// The receiver is not the vehicle.  The callee's `this` is the vehicle's task owner object, and the event
// is passed through untouched.  A transcription that passes the vehicle compiles, links and runs, and
// drives the wrong object.
//
//  Always returns true.
//=============================================================================================
//@WRITTEN 0x004ad520 Vehicle::applyTaskCommandToController
bool Vehicle::applyTaskCommandToController( TaskCommandEvent *ev )
{

   taskController->applyTaskCommandEvent( ev );
   return true;
}


//=============================================================================================
//  4.  notifyDetachAndDeleteObject
//
//  Vehicle::processEvent's 0x455 arm.  Formats two ids as decimal strings, calls the mission
//  trigger function with them, notifies, and deletes.
//
//  The trigger call is cdecl, not __fastcall, and its arguments are therefore right to left.  The
//  proof is in the callee: it takes an object out of its first stack argument, and the object is the LAST of the five
//  pushes.  Mixing this up with the __fastcall rule the rest of this file uses is the trap; both
//  conventions occur in this one 96-byte function.
//
//  Always returns true.
//=============================================================================================
bool Vehicle::notifyDetachAndDeleteObject( SSObjectEvent *ev )
{

   // Twelve bytes of stack locals, used as one itoa buffer.
   char attachedIdText[ 12 ];

   // The first buffer, idString, is a field of the object, not a local.  So the vehicle carries a scratch string and the routine writes its
   // own SimObjectId into it in base 10.
   itoa( getId(), idString, 10 );

   // The event's first payload field -- read here as an INT id where pullOff below reads the
   // same field as a BYTE part code.  Two event classes, one offset; that is why this file does
   // not declare one event struct.
   itoa( ev->partCode, attachedIdText, 10 );

   // Five cdecl arguments; the buffer is passed by address.
   //
   // The first string argument is the address of a char* slot, not a string: it is one of the thirteen
   // slots fnResolve frees and hands to fnLookup by address; the next argument is the itoa buffer above.
   callVehicleScript( this, 3,
                        &scriptOnArrived,
                        idString,
                        attachedIdText );

   // The notify call takes TWO
   // arguments and no more.  ssSpawnHooks.cpp defines at this arity, marked there;
   // the callee dispatches the Vehicle::Order execute virtual itself.  (inc/ssAreaDetach.h's "unlinkable" account predates it.)
   notifyLastAttachedObject( ev->partCode );
   deleteAttachedObject();

   return true;
}


//=============================================================================================
//  6.  notifyThenDeleteAttachedObject
//
//  Vehicle::processEvent's 0x467 arm.  notifyDetachAndDeleteObject's tail with id 0 and no
//  trigger call.  The two functions share their last eleven bytes' shape but not their bytes:
//  The two are separate entries: the first ends in its own return, so this is not a fallthrough.
//
//  The event is ignored.  The argument register is overwritten with zero before it is used, so the
//  `ev` parameter is genuinely unread -- which is worth stating because the obvious "fix" is to
//  pass ev->[0x20] as the notify argument, as its sibling does.
//
//  Always returns true.
//=============================================================================================
bool Vehicle::notifyThenDeleteAttachedObject( void * /*ev*/ )
{
   // The zero is the second argument,
   // not a third.  Same two-argument entry as at the sibling above.
   notifyLastAttachedObject( 0 );
   deleteAttachedObject();
   return true;
}


//---------------------------------------------------------------------------------------------
// handleObjectEventWithChatter.
// Vehicle::processEvent's 0x464 arm.  The event's code is a single-bit value, so the original code is a
// signed compare tree; 0x80000000 falls in the `< 4` subtree (the compare is signed).
//---------------------------------------------------------------------------------------------

//@WRITTEN 0x004ad5a8 Vehicle::handleObjectEventWithChatter
bool Vehicle::handleObjectEventWithChatter( SSObjectEvent *ev )
{
   // A type word with bit 0x4000 set means "handle nothing".
   const BitSet32 typeBits = ssTypeSet();
   if( ( typeBits & SSDestroyedVehicleObjectType ) != 0 )
      return false;

   // The chatter runs before the dispatch.  The first-word test is the
   // event's first word after its type/flags, read as a dword (SimEvent::time's bits).
   if( (UInt8) ev->partCode != 0
       && ev->eventCode != SquadCommandAcknowledge
       && !( ev->eventCode == SquadCommandAttack
             && *(Int32 *) &ev->time == 0 ) ) // integer compare against 0 (not a float compare), as the original does
      {
      maybePostRandomChatMessage( SS_CHAT_OBJECT_EVENT_ID, 4,
                                           SS_AREA_CHAT_PROB_OBJEV, 0, 0 );
      }

   // Each arm returns its callee's result.
   switch( ev->eventCode )
      {
      case SquadCommandClear:        return detachAndClearAttachment( this, ev );
      case SquadCommandAttack:    return queueCallbackForOtherObject( ev );
      case SquadCommandGuard:     return postDeferredCallbackRecord( this, ev );
      case SquadCommandFormation:      return runCallbackOverSet( this, ev );
      case SquadCommandSpeed:       return setChatterSubjectAndTaskTarget( ev );
      case SquadCommandRotation:  return runCallbackOverSetMembers( ev );
      case SquadCommandRetreat:            return handleAttachEventWithChatter( this, ev );
      case SquadCommandMakeLeader:  return reorderChildrenAndNotify( ev );
      case SquadCommandHoldFire:  return acknowledgeTargetOrderWithChatter( ev );
      case SquadCommandHoldPosition:        return setHoldPositionOrder( ev );
      case SquadCommandCloak:   return setChatterEffectFlag( ev );
      case SquadCommandUseActiveRadar:     return setChatterEffectFlagPair( ev );
      case SquadCommandShutDown:         return acknowledgeOrderWithChatter( ev );
      case SquadCommandZigZag:         return setZigZagOrderFlag( ev );
      case SquadCommandAcknowledge:  return postRandomAcknowledgeChatter( this, ev );
      }

   return false;
}

//---------------------------------------------------------------------------------------------
// detachAndClearAttachment (code 1).  The order count is zeroed, not freed:
// storing 0 to the order count drops every queued order record without deleting it -- original, kept.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ad770 detachAndClearAttachment
static bool detachAndClearAttachment( Vehicle *self, SSObjectEvent * /*ev*/ )
{
   self->orderList.clear();
   self->setTrackedTarget( 0 );
   self->taskController->clearTaskTargetAndPushPrevious();
   self->deleteAttachedObject();
   return true;
}

//---------------------------------------------------------------------------------------------
// handleObjectEventWithChatter's code-2 arm.  An order at oneself is refused (false);
// otherwise two orderFlags bits are cleared, a 0x1c-byte OrderAttack is built with BOTH vtable writes,
// and handed to runGuardedCallback.  The three stores after the allocation are outside its null
// test, as in the original.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ad79c Vehicle::queueCallbackForOtherObject
bool Vehicle::queueCallbackForOtherObject( SSObjectEvent *ev )
{
   const IssueOrderEvent *order = (const IssueOrderEvent *) ev;
   if( order->targetId == getId() )
      return false;

   orderFlags.set( SquadCommandHoldPosition, false );
   orderFlags.set( SquadCommandHoldFire, false );

   queueAttackOrder( this, order->targetId );
   return true;
}

//---------------------------------------------------------------------------------------------
// postDeferredCallbackRecord (code 4).  An OrderGuard with the point
// the event's point, or {0,0,0} when that pointer is null -- two textually separate branches, same record.
// The field stores after `operator new` are outside its null test (as in the original); the flag word
// is zeroed in the constructor and again after it, then OR'd with 0 (a no-op, omitted).
//---------------------------------------------------------------------------------------------
// The guard order record built from the event, one inline expansion per arm (the original arm holds two textually
// separate copies, one for a null payload and one for a given point).
static inline void queueGuardOrder( Vehicle *owner, Int32 id, const Point3F &at )
{
   Vehicle::OrderGuard *o = new Vehicle::OrderGuard;
   o->kind = 4;
   o->targetId  = id;
   o->point     = at;
   o->lastGroupId = 0;
   o->memberIndex = 0;
   o->chatterFlags = 0;
   o->chatterFlags.set( 0 );
   owner->runGuardedCallback( o );
}

//@WRITTEN 0x004ad808 postDeferredCallbackRecord
static bool postDeferredCallbackRecord( Vehicle *self, SSObjectEvent *ev )
{
   if( ev->payload == 0 )
      queueGuardOrder( self, ev->targetId, Point3F( 0.0f, 0.0f, 0.0f ) );
   else
   {
      const Point3F *src = (const Point3F *) ev->payload;
      queueGuardOrder( self, ev->targetId, *src );
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// The OrderFormation post both walks and the not-marked arm of the member walk expand in place: the
// original frames spill the four values (target, id, formation, slot) to the stack as an inline
// function's parameters, so the source had a small inline function and this is it.
//---------------------------------------------------------------------------------------------
static inline void issueFormation( Vehicle *target, Int32 id, Int32 form, Int32 slot )
{
   Vehicle::OrderFormation *o = new Vehicle::OrderFormation;
   o->kind = 8;
   o->targetId  = id;
   o->formation = form;
   o->slot      = slot;
   target->runGuardedCallback( o );
}

//---------------------------------------------------------------------------------------------
// runCallbackOverSet (code 8).
//   event speak flag set -> chatter id 10, weight 2, p 1.0, scale 2.0
//   marker bit 0x04000000 of orderFlags CLEAR:
//       event arg2 set  -> true, nothing else
//       else            -> OrderFormation {target id, formation, slot} on SELF
//   marker SET: walk self's containing set (SimSetIterator, recursive); every Vehicle member
//       with type bit 0x200 that is not self gets OrderFormation {event arg1, event arg2, n}, n = 1, 2..
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ad910 runCallbackOverSet
static bool runCallbackOverSet( Vehicle *self, SSObjectEvent *ev )
{
   if( (UInt8) ev->partCode != 0 )
      self->maybePostRandomChatMessage( 10, 2, 1.0f, 2.0f, 0 );

   if( !self->orderFlags.test( SquadCommandMakeLeader ) )
   {
      if( ev->payload != 0 )
         return true;

      issueFormation( self, self->formationTargetId,
                          self->formationIndex,
                          self->formationSlot );
      return true;
   }

   Int32 n = 1;
   for( SimSetIterator itr( (SimSet *) self->getGroup() ); *itr; ++itr )
   {
      Vehicle *h = dynamic_cast<Vehicle *>( *itr );
      if( h == 0 )
         continue;
      const BitSet32 hType = h->ssTypeSet();
      if( ( hType & SimVehicleObjectType ) == 0 )
         continue;
      if( self->getId() == h->getId() )
         continue;

      issueFormation( h, ev->targetId, (Int32) ev->payload, n );
      n++;
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// Always TRUE.
//
// The only arm of the seven that reads the event's third argument, and the only one that writes through the
// Controller.  Both stores are unconditional in the vehicle's case and guarded in the
// controller's:
//
//
// The controller is not null-CHECKED.  Its pointer is dereferenced immediately with no test, so a vehicle
// whose controller is null faults in the original
// binary.  Reproduced, not corrected: this project's rule is to implement the routine and not to
// suppress a symptom, and a guard here would silently diverge from the original on the one input
// that distinguishes them.
//---------------------------------------------------------------------------------------------
bool Vehicle::setChatterSubjectAndTaskTarget( SSObjectEvent *ev )
{
   gaitMode = ev->value;
   taskController->setThrottleIndexUnlessTargeted( gaitMode );

   return true;
}

//---------------------------------------------------------------------------------------------
// handleAttachEventWithChatter (code 0x20).  Chatter id 0xc; then an
// OrderRetreat {event arg1, 0, the point from arg2 or zeros} on self.
//---------------------------------------------------------------------------------------------
// The retreat order record built from the event: the owner, the target id and the optional point.  Expanded inline
// into the one arm that builds it: the owner is copied into its own register first.
static inline void queueRetreatOrder( Vehicle *owner, Int32 id, const Point3F *src )
{
   Vehicle::OrderRetreat *o = new Vehicle::OrderRetreat;
   o->kind = 0x20;
   o->targetId  = id;
   o->sourceId   = 0;
   if( src != 0 )
      o->point = *src;
   else
      o->point.set( 0.0f, 0.0f, 0.0f );

   owner->runGuardedCallback( o );
}

//@WRITTEN 0x004adaf4 handleAttachEventWithChatter
static bool handleAttachEventWithChatter( Vehicle *self, SSObjectEvent *ev )
{
   if( (UInt8) ev->partCode != 0 )
      self->maybePostRandomChatMessage( 0x0c, 2, 1.0f, 2.0f, 0 );

   queueRetreatOrder( self, ev->targetId, (const Point3F *) ev->payload );
   return true;
}

//---------------------------------------------------------------------------------------------
// runCallbackOverSetMembers (code 0x40).  The member walk with
// no chatter and no marker test.
//---------------------------------------------------------------------------------------------
// A Vehicle member, not a free function over a Vehicle *: `this` is counted once more than a first
// parameter named `self` (4.00 against 3.00 in the allocator's table), which puts it above the
// counter (3.01).  The id test is the `if` around the post here, where the twin's is a
// third `continue`.
//@WRITTEN 0x004adb90 ssRunCallbackOverSetMembers
bool Vehicle::runCallbackOverSetMembers( SSObjectEvent *ev )
{
   Int32 n = 1;
   for( SimSetIterator itr( (SimSet *) getGroup() ); *itr; ++itr )
   {
      Vehicle *h = dynamic_cast<Vehicle *>( *itr );
      if( h == 0 )
         continue;
      const BitSet32 hType = h->ssTypeSet();
      if( ( hType & SimVehicleObjectType ) == 0 )
         continue;
      if( getId() != h->getId() )
      {
         issueFormation( h, ev->targetId, (Int32) ev->payload, n );
         n++;
      }
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// reorderChildrenAndNotify.  The dead compare-and-select is SSSetWalk::operator++.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004adcbc Vehicle::reorderChildrenAndNotify
bool Vehicle::reorderChildrenAndNotify( SSObjectEvent *ev )
{
   for( SSSetWalk walk( (SimSet *) getGroup() ); *walk; ++walk )
   {
      Vehicle *h = dynamic_cast<Vehicle *>( *walk );
      if( h )
         h->orderFlags &= ~SquadCommandMakeLeader;
   }

   ( (SimSet *) getGroup() )->reOrder( this, ( (SimSet *) getGroup() )->front() );   // the group re-read, SimSet::reOrder

   orderFlags.set( SquadCommandMakeLeader, ev->payload != 0 );

   if( (Int32) ev->payload )
   {
      ::itoa( getId(), idString, 10 );
      callVehicleScript( this, 2,
                           (char **) &scriptOnNewLeader,
                           idString );
   }

   return true;
}

//---------------------------------------------------------------------------------------------
// acknowledgeTargetOrderWithChatter (code 0x08000000).  The flag write is
// outside the event's speak gate.
//---------------------------------------------------------------------------------------------
// A Vehicle member, not a free function over a Vehicle *: as a free function the vehicle and the
// event take each other's registers (that was patched with a dead `(void) self;`).
//@WRITTEN 0x004addf4 Vehicle::acknowledgeTargetOrderWithChatter
bool Vehicle::acknowledgeTargetOrderWithChatter( SSObjectEvent *ev )
{
   if( (UInt8) ev->partCode != 0 )
   {
      if( ev->payload != 0 )
         maybePostRandomChatMessage( 0x11, 1, 1.0f, 2.0f, 0 );
      else
         maybePostRandomChatMessage( 0x12, 2, 1.0f, 2.0f, 0 );
   }

   orderFlags.set( 0x08000000u, ev->payload != 0 );
   return true;
}

//---------------------------------------------------------------------------------------------
// Always TRUE.   bit 28 of the orderFlags word.
// Always TRUE.   bit  9 of the orderFlags word.
//
// The two are the same forty-eight bytes with one immediate changed, which is itself the evidence
// that the shape above is the shape and not a coincidence of one function.  Note that BOTH take
// their truth from the event's arg2 and neither reads its speak flag -- unlike the two acknowledge arms below,
// which read both.
//---------------------------------------------------------------------------------------------
bool Vehicle::setHoldPositionOrder( SSObjectEvent *ev )
{
   orderFlags.set( SquadCommandHoldPosition, ev->payload != 0 );

   return true;
}

//---------------------------------------------------------------------------------------------
// setChatterEffectFlag (code 0x20000000).  Bit 0x20000000 of orderFlags, then
// Vehicle::setEffectFlagAndPlay( self, arg2 != 0 ).
//---------------------------------------------------------------------------------------------
bool Vehicle::setChatterEffectFlag( SSObjectEvent *ev )
{
   orderFlags.set( 0x20000000u, ev->payload != 0 );

   setEffectFlagAndPlay( ev->payload != 0 );   // re-read, then
   return true;
}

//---------------------------------------------------------------------------------------------
// Always TRUE.
//
// Two words, two bits, and the event's arg2 IS RE-read between them. The original code loads it
// twice, once for each half,
// rather than keeping the first test.
//
//     bit 0x40000000
//     bit 0x00000800
//---------------------------------------------------------------------------------------------
bool Vehicle::setChatterEffectFlagPair( SSObjectEvent *ev )
{
   orderFlags.set( 0x40000000u, ev->payload != 0 );
   statusFlags.set( 0x00000800u, ev->payload != 0 );

   return true;
}

//---------------------------------------------------------------------------------------------
// acknowledgeOrderWithChatter (code 0x80000000).  Chatter 0x14 (p 1.0) or 0x15
// (p 0.67, imm 0x3f2b851f); bit 0x80000000 of orderFlags and bit 0x10 of the status word follow arg2; then
// the reactor-latch virtual is called with the inverted test.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004adf50 Vehicle::acknowledgeOrderWithChatter
bool Vehicle::acknowledgeOrderWithChatter( SSObjectEvent *ev )
{
   if( (UInt8) ev->partCode != 0 )
   {
      if( ev->payload != 0 )
         maybePostRandomChatMessage( 0x14, 1, 1.0f, 2.0f, 0 );
      else
      {
         maybePostRandomChatMessage( 0x15, 1, 0.67f, 2.0f, 0 );
      }
   }

   orderFlags.set( 0x80000000u, ev->payload != 0 );
   statusFlags.set( 0x00000010u, ev->payload != 0 );

   setReactorLatch( ev->payload == 0 );
   return true;
}

bool Vehicle::setZigZagOrderFlag( SSObjectEvent *ev )
{
   orderFlags.set( SquadCommandZigZag, ev->payload != 0 );

   return true;
}

//---------------------------------------------------------------------------------------------
// postRandomAcknowledgeChatter (code 0x400).  Never reads its event: the register is
// overwritten with the id before the call and the vehicle is kept from entry.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ae040 postRandomAcknowledgeChatter
static bool postRandomAcknowledgeChatter( Vehicle *self, SSObjectEvent * /*ev*/ )
{
   self->maybePostRandomChatMessage( 2, 4, 1.0f, 1.0f, 0 );
   return true;
}

//---------------------------------------------------------------------------------------------
// If the vehicle is already inside a callback, nothing happens -- the record is not
// queued and not freed (the original leak, kept).  Otherwise: mark, own, accept, execute(0), unmark.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ae060 Vehicle::runGuardedCallback
void Vehicle::runGuardedCallback( Vehicle::Order *order )
{
   if( inOrderCallback != 0 )
      return;
   inOrderCallback = 1;
   order->owner = this;
   if( order->accept() )
      order->execute( 0 );
   inOrderCallback = 0;
}

//---------------------------------------------------------------------------------------------
// Free the newest order (plain delete), drop the count if positive, then if any
// order is left re-run the newest one's execute(0) under the guard, restoring the guard's OLD
// value afterwards (not zero).
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ae098 Vehicle::popOwnerCommandEntry
void Vehicle::popOwnerCommandEntry()
{
   if( orderList.size() != 0 )
   {
      ::operator delete( orderList.last() );
      orderList.pop_back();                                 // decrement while positive
   }
   if( orderList.size() != 0 )
   {
      UInt8 saved = inOrderCallback;
      inOrderCallback = 1;
      Vehicle::Order *&top = orderList.last();
      top->execute( 0 );
      inOrderCallback = saved;
   }
}

//---------------------------------------------------------------------------------------------
// Delete one queued order and take it out of the vehicle's order list: scan for the
// record, free it with plain operator delete (the order classes have no destructor), memmove the tail
// down and drop the count.  Same erase as Vehicle::OrderRetreat::accept.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ae10c vehicleDeleteOrder
static void vehicleDeleteOrder( Vehicle *vehicle, Vehicle::Order *order )
{
   VectorPtr<Vehicle::Order *>::iterator p = vehicle->orderList.begin();
   while( p != vehicle->orderList.end() )
   {
      if( *p == order )
      {
         ::operator delete( order );
         vehicle->orderList.erase( p );
         return;
      }
      p++;
   }
}

//---------------------------------------------------------------------------------------------
// OrderFormation::accept and OrderGuard::accept are byte-identical: append self to the owner's
// order list, return true.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ae184 Vehicle::OrderFormation::accept
bool Vehicle::OrderFormation::accept()
{
   Vehicle::Order *queued = this;                              // the original body reads the owner from the incoming register
   owner->orderList.push_back( queued );
   return true;
}

//---------------------------------------------------------------------------------------------
// OrderFormation::execute.  Latch the order into the owner, drop the
// tracked target, resolve the target id; an unresolved/untargetable target or a "handle
// nothing" owner pops the order; otherwise steer the task to the formation slot.
// The formation record is ssFormationAt(formation).
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ae1b4 Vehicle::OrderFormation::execute
void Vehicle::OrderFormation::execute( Int32 /*arg*/ )
{

   owner->formationIndex = formation;
   owner->formationSlot = slot;
   owner->formationTargetId = targetId;

   owner->setTrackedTarget( 0 );

   SimObject *found = owner->getManager()->findObject( (SimObjectId) targetId );
   if( targetId == 0
       // test on the by-value copy
       || ( found != 0 && !BitSet32( found->type ).test( SSTargetableObjectType ) ) )
      found = 0;

   if( targetId == 0 || found == 0
       || BitSet32( owner->type ).test( SSDestroyedVehicleObjectType ) )
   {
      owner->popOwnerCommandEntry();
      return;
   }

   owner->taskController->assignAiWaypointOrPathTarget( found,
                                   &gSSFormations[ formation ], slot );
   owner->taskController->setTaskTargetMode( ManeuverFormation );
   owner->deleteAttachedObject();
}

//---------------------------------------------------------------------------------------------
// The fifth order record's accept and execute (see ssVehicleOrder.h).  accept is
// byte-identical to the other three.  execute drops the tracked target and resolves the target id as OrderFormation's does; an
// unresolved or untargetable target, or a destroyed owner, pops the order, else the task is aimed at the object with the heading
// of its transform turned by the formation slot's heading offset (formation index held as a float); then the order is popped.
//---------------------------------------------------------------------------------------------
//@ 0x004ae284
bool Vehicle::OrderAlignHeading::accept()
{
   Vehicle::Order *queued = this;                              // the original body reads the owner from the incoming register
   owner->orderList.push_back( queued );
   return true;
}

//@ 0x004ae2b4
void Vehicle::OrderAlignHeading::execute( Int32 /*arg*/ )
{
   owner->setTrackedTarget( 0 );

   SimObject *found = owner->getManager()->findObject( (SimObjectId) targetId );
   if( targetId == 0
       || ( found != 0 && !BitSet32( found->type ).test( SSTargetableObjectType ) ) )
      found = 0;

   if( targetId == 0 || found == 0
       || BitSet32( owner->type ).test( SSDestroyedVehicleObjectType ) )
   {
      owner->popOwnerCommandEntry();
      return;
   }

   owner->taskController->setAiTargetObjectAtHeading( found, 0,
                                 gSSFormations[ (Int32) formation ].heading[ slot ] );
   owner->popOwnerCommandEntry();
}

//@WRITTEN 0x004ae36c Vehicle::OrderGuard::accept
bool Vehicle::OrderGuard::accept()
{
   Vehicle::Order *queued = this;                              // the original body reads the owner from the incoming register
   owner->orderList.push_back( queued );
   return true;
}

//---------------------------------------------------------------------------------------------
// OrderGuard::execute.  `arg` is the id of the object the event came from.
//   targetId == 0: a guard-a-point order.  Unless the task is already cycling members (or this event is
//       the one the last order answered), pick a fresh cookie, steer the task to the point, say so once
//       and drop a nav marker there.
//   targetId != 0: resolve it.  A group is cycled member by member, nearest first; anything else is the
//       target itself.  An empty or missing target pops the order.
// The tick count the point branch stores in memberIndex is the payload the task keeps with the point.
//---------------------------------------------------------------------------------------------
enum SSCaGuardFlag { GuardChatterSaid = 0x1 };                       // OrderGuard::chatterFlags
enum SSCaGuardChatter
{
   ChatGuardGroupOrdered = 8,                                         // the target is a new group
   ChatGuardPointOrdered = 14,                                        // a new point to guard
   ChatGuardNextTarget   = 16                                         // the event matches the current target
};

extern "C" __declspec(dllimport) unsigned long __stdcall GetTickCount( void );

//@WRITTEN 0x004ae39c Vehicle::OrderGuard::execute
void Vehicle::OrderGuard::execute( Int32 arg )
{
   owner->setTrackedTarget( 0 );

   if( targetId == 0 )
   {
      if( owner->taskController->stamps.taskType != SSAiTaskOwner::AiTaskCyclingMembers
          && ( arg == 0 || arg != memberIndex ) )
      {
         memberIndex = GetTickCount();
         owner->taskController->retargetTaskToPoint( &point, owner->gaitMode, memberIndex );
         owner->taskController->flags.active = 1;
         if( !chatterFlags.test( GuardChatterSaid ) )
            owner->maybePostRandomChatMessage( ChatGuardPointOrdered, 2, 1.0f, 2.0f, 0 );
         esPlaceNavMarker( owner, false, false, Point2F( point.x, point.y ) );
         chatterFlags.set( GuardChatterSaid );
      }
      else if( owner->taskController->stamps.taskType == SSAiTaskOwner::AiTaskCyclingMembers && arg == memberIndex )
         owner->maybePostRandomChatMessage( ChatGuardNextTarget, 2, 1.0f, 2.0f, 0 );
      return;
   }

   SimObject *target = owner->getManager()->findObject( (SimObjectId) targetId );
   if( target == 0 || BitSet32( owner->type ).test( SSDestroyedVehicleObjectType ) )
   {
      lastGroupId = 0;
      memberIndex = 0;
      vehicleDeleteOrder( owner, this );
      return;
   }

   SimSet *group = dynamic_cast<SimSet *>( target );
   if( group != 0 )
   {
      if( group->size() == 0 )
      {
         lastGroupId = 0;
         memberIndex = 0;
         vehicleDeleteOrder( owner, this );
         return;
      }

      if( group->getId() != lastGroupId )
      {
         if( !chatterFlags.test( GuardChatterSaid ) )
            owner->maybePostRandomChatMessage( ChatGuardGroupOrdered, 2, 0.67f, 2.0f, 0 );
         chatterFlags.set( GuardChatterSaid );
         lastGroupId = group->getId();
         memberIndex = owner->findNearestSetMember( group );
         if( memberIndex == -1 )
         {
            lastGroupId = 0;
            memberIndex = 0;
            vehicleDeleteOrder( owner, this );
            return;
         }
         target = (*group)[ memberIndex ];
      }
      else if( owner->taskController->stamps.taskType == SSAiTaskOwner::AiTaskCyclingMembers )
      {
         memberIndex++;
         memberIndex = memberIndex % group->size();
         target = (*group)[ memberIndex ];
         owner->maybePostRandomChatMessage( ChatGuardNextTarget, 1, 1.0f, 2.0f, 0 );
      }
      else
         target = (*group)[ memberIndex ];
   }
   else if( arg != 0 && arg == target->getId() )
   {
      owner->maybePostRandomChatMessage( ChatGuardNextTarget, 1, 1.0f, 2.0f, 0 );
      return;
   }

   owner->taskController->setTargetObject( target, &Point3F( 0.0f, 0.0f, 0.0f ), target->getId() );

   {
      SSAiTaskOwner *task = owner->taskController;
      Int32 gait = owner->gaitMode;
      if( task->targetBlock.target == 0 )
         task->nav.throttleIndex = gait;
   }
   UInt8 active = ( group == 0 );
   owner->taskController->flags.active = active;
   owner->deleteAttachedObject();
}


//---------------------------------------------------------------------------------------------
// Drop the ONE existing Attack order this one supersedes, then append.
//
// The scan start is read once AND THE END IS RE-READ every
// PASS.  An entry matches when it is kind 2 and either names the same
// target, or this order names NO target and the entry names the vehicle's current tracked target.
// The first match is freed with plain operator delete (no destructor: the class has none), the
// tail is memmove'd down, the count drops only if positive, and the scan stops.  Returns true.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ae69c Vehicle::OrderAttack::accept
bool Vehicle::OrderAttack::accept()
{
   for( SSOrderList::iterator it = owner->orderList.begin();
        it != owner->orderList.end(); it++ )
   {
      Vehicle::OrderAttack *e = (Vehicle::OrderAttack *) *it;
      if( e->kind == 2 )
      {
         if( e->targetId == targetId
             || ( targetId == 0
                  && owner->trackedTarget != 0
                  && e->targetId == owner->trackedTarget->getId() ) )
         {
            ::operator delete( (void *) e );
            owner->orderList.erase( it );
            break;
         }
      }
   }

   Vehicle::Order *thisOrder = this;                                  // push_back( this ): the const T& binds a temporary
   owner->orderList.push_back( thisOrder );
   return true;
}

//---------------------------------------------------------------------------------------------
// Vehicle::OrderAttack's execute.  Every statement of the body is below,
// including the last call, updateAiStateFromNetwork.
//
// The lookup is called before the id is tested.
// The formation scan keeps the last match, and index 0 -- found OR not found -- forces slot 0.
// The sprintf buffer is 8 bytes, as in the original.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ae784 Vehicle::OrderAttack::execute
void Vehicle::OrderAttack::execute( Int32 arg )
{

   SimManager *mgr    = owner->getManager();
   SimObject  *target = mgr->findObject( (SimObjectId) targetId );

   if( targetId == 0
       || ( target != 0 && !target->getType().test( SSTargetableObjectType ) ) )
      target = 0;

   owner->setTrackedTarget( target );

   if( targetId == 0 || target == 0
       || owner->getType().test( SSDestroyedVehicleObjectType )
       || ( owner->vehicleDefinition->isArtillery != 0
            && owner->getPrimaryPartThreshold() == 0.0f ) )
   {
      owner->popOwnerCommandEntry();                                  // one call for both exits
      return;
   }

   char  name[ 8 ];
   Int32 found = 0;
   Int32 slot = owner->targetSlotIndex();
   sprintf( name, "Att%i", (int) getAttachmentTargetId( target ) );

   for( Int32 i = 0; i < gSSFormations.size(); i++ )                  // count re-read
      if( stricmp( name, gSSFormations[ i ].name ) == 0 )
         found = i;
   if( found == 0 )
      slot = 0;

   float   newHeading;
   Point3F pt = gSSFormations[ found ].point[ slot ];
   newHeading = 0;
   if( pt.x != 0.0f || pt.y != 0.0f )
      newHeading = m_atan( pt.x, pt.y );

   if( owner->getId() != arg || newHeading != heading )
   {
      heading = newHeading;
      owner->taskController->setOrbitTarget( target,
                              owner->getId(), heading, 120.0f );
   }

   owner->updateAiStateFromNetwork();
}


//---------------------------------------------------------------------------------------------
// updateAiStateFromNetwork.  Alias checked and refused: defined_vas
// credits it to ssAiStateNet.cpp:133, which quotes five of its instructions to type its callee and
// is not a body.
//
//     the target-going-away bit clear -> return
//     mode differs from the task's -> setTaskTargetMode( task, mode ); deleteAttachedObject()
//     DeltaTimer::reset on BOTH arms
//
// It is DeltaTimer::reset (ssSubsystemState.cpp:91: the
// rebuilt engine body is 0 differing bytes).
//
// The mode arm is restored. P4 declined it because ssAiStateNet.obj carried three names nothing
// defined; ssAiStateNet.cpp now defines them (the two slots as
// index dispatchers), so the module's closure is the cluster's and places with it at R2. The task
// pointer is RE-READ after the call, as in the original.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004ae960 Vehicle::updateAiStateFromNetwork
void Vehicle::updateAiStateFromNetwork()
{
   if( trackedTarget == 0 )
      return;
   if( !trackedTarget->getType().test( SSTargetableObjectType ) )
      return;
   if( taskController->targetBlock.target == 0 )
      return;

   const Int32 mode = aiEvaluateStateNetwork();
   SSAiTaskOwner *task = taskController;
   if( mode != task->stateBlock.state )
   {
      task->setTaskTargetMode( mode );
      deleteAttachedObject();
   }
   aiStateTimer.reset();
}

//=================================================================================================
// findNearestSetMember.  Walks the set, asks every member for its transform (query 0x401) and keeps
// the index of the one nearest the vehicle's position among those that answer, or -1 when none does.  The search
// starts from 1,000,000.0f (0x49742400).  Used by the patrol command (Flyer::pickPatrolDestination).
//=================================================================================================
//@WRITTEN 0x004ae9c8 Vehicle::findNearestSetMember
Int32 Vehicle::findNearestSetMember( SimSet *set )
{
   Int32 nearest = -1;
   Int32 index = 0;
   float best = 1000000.0f;

   for( SimSetIterator itr( set ); *itr; ++itr )
   {
      SimObjectTransformQuery query;

      if( ( *itr )->processQuery( &query ) )
      {
         const float length = m_dist( query.tmat.p, getTransform().p );
         if( best > length )
         {
            best = length;
            nearest = index;
         }
      }
      index++;
   }

   return nearest;
}

//---------------------------------------------------------------------------------------------
// The index after `current` whose member carries type bit 0x10000, wrapping round the set; -1 when the walk
// comes back to `current` without one. The vehicle is not read. Nothing refers to it.
//---------------------------------------------------------------------------------------------
//@ 0x004aeae0
Int32 Vehicle::nextSetMember( SimSet *set, Int32 current )
{
   Int32 index = ( current + 1 ) % set->size();

   while( index != current )
   {
      if( ( *set )[ index ]->getType().test( SSTargetableObjectType ) )
         return index;
      index = ( index + 1 ) % set->size();
   }
   return -1;
}

//---------------------------------------------------------------------------------------------
// OrderRetreat::accept.  Supersede the first queued kind-0x20 order whose
// id field is ZERO (the new order's own id is not compared), then append. Scan start read once,
// end re-read each pass; plain operator delete; memmove the tail; count-- only if positive.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004aeb38 Vehicle::OrderRetreat::accept
bool Vehicle::OrderRetreat::accept()
{
   VectorPtr<Vehicle::Order *>::iterator p = owner->orderList.begin();
   while( p != owner->orderList.end() )
   {
      Vehicle::Order *e = *p;
      if( e->kind == SquadCommandRetreat )
         if( ( (Vehicle::OrderRetreat *) e )->targetId == 0 )
         {
            ::operator delete( e );
            owner->orderList.erase( p );                       // memmove the tail, count-- only if positive
            break;
         }
      p++;
   }
   owner->orderList.push_back( this );
   return true;
}

//---------------------------------------------------------------------------------------------
// OrderRetreat::execute.  Remember the id of what the owner was tracking and drop
// the tracking, then resolve the order's target.
//   a missing target or a destroyed owner pops the order (the group fields cleared, as OrderGuard does);
//   a group target is cycled member by member, nearest first, and the task is aimed at the member;
//   with no target (or none left) the order runs AWAY: the point is the owner's position plus 100 units
//       along the direction from the remembered object to the owner, or along a random direction when
//       nothing was tracked.  A remembered object that has gone (or is not targetable any more) drops
//       the order without freeing its list slot, as in the original.
// `arg` is not used.
//---------------------------------------------------------------------------------------------
enum SSCaRetreatPoint { RetreatDistance = 100 };                      // the length the retreat direction is scaled to

void Vehicle::OrderRetreat::execute( Int32 /*arg*/ )
{
   if( owner->trackedTarget != 0 )
      sourceId = owner->trackedTarget->getId();
   owner->setTrackedTarget( 0 );

   SimObject *target = owner->getManager()->findObject( (SimObjectId) targetId );
   if( target == 0 || BitSet32( owner->type ).test( SSDestroyedVehicleObjectType ) )
   {
      lastGroupId = 0;
      memberIndex = 0;
      vehicleDeleteOrder( owner, this );
      return;
   }

   if( target != 0 && targetId != 0 )
   {
      SimSet *group = dynamic_cast<SimSet *>( target );
      if( group->size() == 0 )
      {
         lastGroupId = 0;
         memberIndex = 0;
         vehicleDeleteOrder( owner, this );
         return;
      }

      if( group->getId() != lastGroupId )
      {
         lastGroupId = group->getId();
         memberIndex = owner->findNearestSetMember( group );
         if( memberIndex == -1 )
         {
            lastGroupId = 0;
            memberIndex = 0;
            vehicleDeleteOrder( owner, this );
            return;
         }
         target = (*group)[ memberIndex ];
      }
      else if( owner->taskController->stamps.taskType == SSAiTaskOwner::AiTaskCyclingMembers )
      {
         memberIndex++;
         memberIndex = memberIndex % group->size();
         target = (*group)[ memberIndex ];
      }
      else
         target = (*group)[ memberIndex ];

      owner->taskController->setTargetObject( target, &point, 0 );
      {
         SSAiTaskOwner *task = owner->taskController;
         if( task->targetBlock.target == 0 )
            task->nav.throttleIndex = ThrottleHigh;
      }
      owner->deleteAttachedObject();
   }

   if( target == 0 || targetId == 0 || BitSet32( owner->type ).test( SSDestroyedVehicleObjectType ) )
   {
      if( sourceId != 0 )
      {
         target = owner->getManager()->findObject( (SimObjectId) sourceId );
         if( target == 0 || !BitSet32( target->type ).test( SSTargetableObjectType ) )
         {
            owner->orderList.pop_back();
            ::operator delete( this );
            return;
         }
         point = owner->transform.p;
         point -= ( (SimMovement *) target )->transform.p;
      }
      else
         point.set( (UInt32) ssGameRandom.getInt() * SSCA_RAND_SCALE,
                    (UInt32) ssGameRandom.getInt() * SSCA_RAND_SCALE,
                    (UInt32) ssGameRandom.getInt() * SSCA_RAND_SCALE );

      point.normalize( RetreatDistance );
      point += owner->transform.p;
      owner->taskController->setAiTargetPointClearingObject( (const float *) &point, 0 );
      {
         SSAiTaskOwner *task = owner->taskController;
         if( task->targetBlock.target == 0 )
            task->nav.throttleIndex = ThrottleHigh;
      }
      owner->deleteAttachedObject();
   }
}

//---------------------------------------------------------------------------------------------
// E5.
//
// The guard byte is set to 1 around the notify call and cleared to 0 after it.  The note that used to sit here
// claimed two independent sources for that reading; the evidence was overstated.  The original constructor is
// read store by store above and agrees on all five members, so the conclusion stands on the image.
//
// The second register is a real argument and it reaches the virtual: nothing between the entry and the call
// touches it, and under the original -pr convention it is the callee's second argument, so whatever the caller
// put there is handed to the receiver.  Two callers make that deliberate rather than accidental:
// notifyThenDeleteAttachedObject zeroes it immediately before the call, which is pointless for a dead
// register, and notifyDetachAndDeleteObject sets it from the other object's field.  Dropping the parameter
// would compile and would hand the receiver a different value.
//
// The guard is not decoration and it is genuinely read: runGuardedCallback opens with a test of the guard byte
// and returns if it is set, so a callback arriving while the guard is set is dropped.
//
// And the clear is unconditional, which is an asymmetry worth recording.  popOwnerCommandEntry contains this
// exact sequence with one difference: it saves the guard first and restores it.  This routine writes 0, so
// calling it from inside an already-guarded region leaves the region unguarded on return.  The original code
// does that; it is reproduced, not corrected.
//---------------------------------------------------------------------------------------------
// Takes the two arguments `obj` and `arg`, as all its callers do.
//
// The original body itself, byte-exact.  The earlier three-argument model (injected notify, null tests) had no caller
// and is gone.  Reads: count test, guard 1, the last order's execute virtual with the second argument, guard 0.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004aef48 Vehicle::notifyLastAttachedObject
void Vehicle::notifyLastAttachedObject( Int32 arg )
{
   Vehicle *owner = this;
   if( owner->orderList.size() )
   {
      owner->inOrderCallback = 1;
      owner->orderList.last()->execute( arg );
      owner->inOrderCallback = 0;
   }
}


//---------------------------------------------------------------------------------------------
// forEachSelectedObject: a vehicle holding the selection marker hands
// it to the first peer in its group that is vehicle-like and does not already hold it, by posting
// the 0x464 order record (marker bit as the code, flag2c = 1) through, then stops.
//
// The record is built in place with only the fields the original site writes (type, code, argument):
// speak, targetId and argument2 keep whatever the frame held, and the handler reads only argument.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004aef84 Vehicle::forEachSelectedObject
void Vehicle::forEachSelectedObject()
{
   if( orderFlags.test( SS_SELECTION_MARKER ) && getGroup()->size() != 0 )
   {
      for( SimSetIterator itr( getGroup() ); *itr; ++itr )
      {
         SimObject *member = *itr;

         if( member->getType() & SS_OBJECT_IS_VEHICLE_LIKE
             && !( (Vehicle *) member )->orderFlags.test( SS_SELECTION_MARKER ) )
         {
            IssueOrderEvent ev( SS_SELECTION_MARKER, 1 );
            ( (Vehicle *) member )->reorderChildrenAndNotify( (SSObjectEvent *) &ev );
            return;
         }
      }
   }
}

//---------------------------------------------------------------------------------------------
// The pool holds the double 0.6.
// It answers whether the object is
// RETREATING: its speed output above 0.6, or the LAST order in its order vector (ssSquadOrder.cpp:78)
// has kind 0x20 (OrderRetreat):
//     speed output > 0.6 -> 1
//     last order's kind == 0x20 -> 1, else 0
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004af0a0 ssSSIsRetreating4AF0A0
bool Vehicle::isRetreating()
{
   Vehicle *vehicle = this;
   return (double) vehicle->netRetreat > 0.6
          || ( vehicle->orderList.size() != 0
               && vehicle->orderList.last()->kind == 0x20 );
}
