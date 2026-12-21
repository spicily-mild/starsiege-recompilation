#ifndef _SSSUBSYSTEMTOGGLE_H_
#define _SSSUBSYSTEMTOGGLE_H_

class SSShieldRecord;
class SSVehicleCloakRecord;

//
// ssSubsystemToggle.h -- the six shield actions, and the two ways one of them is applied.
//
//   DispatchSubsystemToggleOrRelease   16 B   the two-way switch
//   HandleSubsystemToggleEvent        182 B   apply -- writes the effective state
//   ApplySubsystemReleaseCommand      191 B   queue -- writes the wanted state
//
// The record is the one ssSubsystemEnable.h already lays out, and nothing here re-derives an
// offset it names.  `rec` is the Vehicle's shield record (or the Turret's); every field this cluster touches
// -- the transition start and delta pairs -- already has an entry in
// inc/ssVehicleParts.h's SSShieldRecord, the same 0x60 bytes.
//
// The two halves are the same six actions, one pair per arm, and that correspondence is what
// identifies both functions.  Neither name came from a symbol; the pairing came from putting the
// two jump tables side by side:
//
//     idx  action                    handleSubsystemToggleEvent    applySubsystemReleaseCommand
//     ---  ------------------------  ----------------------------  ----------------------------
//      0   shield                    setEnabledState(!state30)     toggle wantState
//      1   shield+1                  toggle trackFlag              toggle wantTrack,
//                                      unless the target is null     reset transition B
//      2   shield+2                  weight   += value             transA delta += value
//      3   shield+3                  weight    = value             transA start  = value
//      4   shield+4                  angle    += 2pi * value       transB delta += value
//      5   SHIELD_ROTATION_SET       angle     = 2pi * value       transB start  = value
//
// So one half writes the effective state and the other writes the replicated want.  wantState/wantTrack are
// exactly the two bytes packVehicleFlagBytes puts on the wire, and the next two bytes with
// their (start, delta) pairs are exactly the four fields the wire writer resets at
// ssSubsystemEnable.h
// established that reset set from the writer's side, months before this cluster was read, and it
// falls out here from the opposite end without having been consulted.
//
// Which half runs is `local`, the dispatcher's third argument.  Its ONE call site
// (the IDACTION_SHIELD arm) passes
// `ssEventGetManagerOne() == vehicle->manager`, and non-zero selects handleSubsystemToggleEvent.
//
// A consequence worth stating, because it looks like a bug and is not: the caller plays
// IDSFX_SHIELD_ON only when wantState went from clear to set across the call, and wantState is written by
// the queue half alone.  The apply half never touches it.  So the shield-up sound belongs to the
// path that does NOT apply the state directly.  Reproduced, not corrected.
//
// THE action-id guard is asymmetric and both halves carry it identically:
//     if( !rec->typeEntry00 ) return;                 // no shield installed at all
//     if( action != IDACTION_SHIELD && !rec->modEntry04 ) return;
// -- the plain on/off works with the shield alone; the other five need the shieldModulator bound
// as the modulator slot.  ssSubsystemEnable.h's binding triples are what make that slot the modulator.
//

// `local` is a bool in a register, tested for zero.  Declared with the signature
// already externs, so defining it here wires that call site rather than adding a second symbol.
class SimActionEvent;

// Applies the action to the record's effective state.

// Records the action as a wanted state for the ghost writer to replicate.
class SSShieldRecord;


//---------------------------------------------------------------------------------------------
// The four shield-record primitives the apply half reaches.
//
// These belong with ssVehicleParts.cpp, which already owns the other shield-record accessors; when it is
// free, move them,
// together with
// the note on the shield weight getter below.
//
// SSShieldRecord::getCurrentWeight is three
// instructions: it loads 1.0f and subtracts blendHigh.
// It returns 1.0f - blendHigh in st(0). The weight update and HUD renderer
// both consume the result.
// Taking the name at face value and dropping the call would turn advance-by-delta into
// set-to-delta, which is a plausible-looking shield that ignores its own current position.
// The native getter is SSShieldRecord::getCurrentWeight, declared with the record.

// weight = clamp( currentWeight + delta, 0, 1 ), then apply it inverted.
// THE CLAMP'S NaN behaviour is the original one -- see the .cpp; a NaN lands on 0.0f.

// the TWO stores, which inc/ssVehicleClass.h's ssWrapAngleToTurn deliberately omits.
// This is that function's other half and it calls it for the arithmetic.

// angle += delta, wrapped.

#endif
