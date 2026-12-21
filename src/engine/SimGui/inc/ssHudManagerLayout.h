#ifndef _SSHUDMANAGERLAYOUT_H_
#define _SSHUDMANAGERLAYOUT_H_
#include <ssHudResources.h>

class Vehicle;
namespace SimGui { class HudSimpleText; }

#define SS_HUD_CAMERA_LABEL_COUNT 2
#define SS_HUD_TARGET_CAMERA_LABEL 0
#define SS_HUD_ORBIT_MODE_CAMERA_LABEL 1
#define SS_HUD_SELECT_POPUP_ELEMENT_ID 4

//=================================================================================================
// SimGui::HudManager's OWN 40 bytes.  ESHmControl was 608 bytes against the original 648 because it declared no
// members; these ARE the missing 40.  Every offset and every width below is measured, mostly at the instruction
// level, because a decompiler's field width is its own struct's opinion and this header states widths.  Two sources:
//
//   DATA.  The Borland RTTI descriptor: size 0x288 over the single base SimGui::TSControl (0x260, at +0), so the
//   class's own storage is exactly [0x260, 0x288) = 40 bytes -- the size is not inferred from the fields, the
//   fields are constrained by the size.  Its member list names ONE destructible member, `Vector<Hud::MeterType>`
//   in the meter vector, whose own record gives size 0x10.  The list names only members with a NON-TRIVIAL destructor, so
//   it bounds the first 16 bytes and is silent about the other 24.
//
//   CODE.  The whole compilation unit: 23 functions, every one an override in the class's vtable or reached from
//   one on the same `this`.
//
// The constructor accounts for five of the six dwords: the Vector<T> is a plain default constructor (the
// block size 5 is the tree's VectorDefaultBlockSize); three dwords are stored zero; and two
// two dword stores make a TWO-ELEMENT array, which onWake fills the same way.
//
// The last member is not initialised by the constructor.  That is a property of the original code, recorded rather than
// corrected.
//=================================================================================================


// The element type of the meter vector: Hud::MeterType, a real enum.  Evidence:
//   * The original class record names the element type `Hud::MeterType`.
// * TWO separate template instances with identical code exist: ~Vector<long> and
// ~Vector<Hud::MeterType>.  bcc emits one Vector<T> instantiation per T, so the
//     second instance means a second, distinct 4-byte type.  An enum is exactly that.  (An earlier
//     version typedef'd it to Int32, which folded both original copies into one rebuilt function and
//     made the call token ambiguous.)
// * Width: every access walks the array as dwords and
// addHudElement stores the element id into it.
// The enumerators are the 18 rows of HudManager::ElementTable, named after the class
// Persistent::create is given for the row.  Rows 0, 10, 11 and 17 carry the empty class name and tag 0
// in the table; they are never created, and get neutral names.  The three HudMtrTimer rows (13..15)
// are distinguished by their position only.
namespace Hud
{
enum MeterType
{
   MeterDlgPrefPopUp   = 8,   // "SimGui::HudDlgPrefPopUp"
   MeterNone10         = 10,  // table row 10: unused (tag 0, class "")
   MeterNone11         = 11,  // table row 11: unused (tag 0, class "")
   MeterTimerA         = 13,  // "SimGui::HudMtrTimer"
   MeterNone17         = 17   // table row 17: unused (tag 0, class "")
};
}


//-------------------------------------------------------------------------------------------------
// THE members.  A macro because the class is declared in SimGui/code/simGuiPersTags.cpp beside its
// ~40 sibling persistent-tag classes and does not have a header of its own; putting the recovered
// layout in a .cpp would leave it where no other translation unit could use it.
//
// Names carry the offset as a suffix wherever the ROLE is measured but the original identifier is
// not, which is this tree's existing convention (`orderFlags`, `dropPointIndex` in inc/ssVehicleClass.h).
//-------------------------------------------------------------------------------------------------
#define SS_HUDMANAGER_MEMBERS                                                                     \
   /* The descriptor's ONE destructible member.  addHudElement uses the first dword as            \
      the count and the last as the id array and grows it through ::resize; the                   \
      destructor calls Vector<Hud::MeterType>::~Vector on exactly this member.  This              \
      tree's Vector<T> is {int,int,short,short,T*} = 16 bytes, matching the record's              \
      size 0x10 field for field. */                                                               \
   Vector<Hud::MeterType> m_hudElementIds;                                                      \
                                                                                                  \
   /* A WATCHED OBJECT REFERENCE, not merely a pointer: onRemove calls                            \
      SimObject::clearNotify on it and nulls it, and onDeleteNotify compares the deleted          \
      object against it and tears the HUD down when they match -- the deleteNotify                \
      idiom.  addHudElement copies it into each new element, and onRender reads a byte            \
      of the object through it.  WHAT it points at is NOT established here, so the type           \
      is the base the notify calls demand and no narrower. */                                     \
   Vehicle *m_watchedVehicle;                                                                  \
                                                                                                  \
   /* TWO camera-label controls this class creates and owns.  onWake runs exactly twice           \
      over the array with stride 4, and in each pass does operator_new -> HudSimpleText           \
      ctor -> store -> add to the manager and to the canvas's content control.  The               \
      constructor zeroes the same two dwords in its own 2-iteration loop.  Two                    \
      independent traversals of the same array, which is why this is an array of 2 and            \
      not two unrelated fields. */                                                                \
   SimGui::HudSimpleText *m_cameraLabels[ SS_HUD_CAMERA_LABEL_COUNT ];                            \
                                                                                                  \
   /* A full dword.  setClientCursorVisible treats it as the CACHED cursor state and              \
      returns early when the requested state already equals it;                                   \
      removeDeletableHudElements and onRightMouseDown test `== 1`;                                \
      processCursorVisibilityEvent toggles on `== 0`.  Int32 and not bool: the compare            \
      and the store are both dword-wide. */                                                       \
   Int32 m_cursorVisible;                                                                      \
                                                                                                  \
   /* One byte.  It caches a byte of the watched object and onRender acts on the EDGE --          \
      it only does anything when the two differ.  The three bytes after it are PADDING:           \
      no instruction in the compilation unit touches them and the next member is                  \
      4-aligned.  That padding is the one INFERRED thing in this header. */                       \
   UInt8 m_targetState; \
                                                                                                  \
   /* A FLOAT rather than an int, as the x87 loads of it show: it is compared against             \
      the manager's clock plus the constant 2.0, so it is a TIMESTAMP and the 2.0 is a            \
      two-second hold-off before the state above may go back to zero.  Written as a               \
      dword copy of the clock. */                                                                 \
   float m_targetStateTime;


#endif // _SSHUDMANAGERLAYOUT_H_
