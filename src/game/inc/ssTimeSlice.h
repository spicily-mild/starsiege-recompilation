#ifndef _SSTIMESLICE_H_
#define _SSTIMESLICE_H_

//
// Two small primitives recovered from Starsiege.exe.  See.
//

struct SSTimeSlice
{
   float lastElapsed;   // the interval actually consumed
   float lastSlice;   // when the last slice was taken
   float prevSlice;     // the one before that
};

enum { SS_CODE_INDEX_SIZE = 0x52 };      // 82 bytes, memset to 0xff

// Builds a code -> position reverse index.
//
// This is half of the function, NOT ALL OF IT, and it was recorded as the whole function until a
// caller proved otherwise.  hasEntryWithCode does
//
//      call the lookup ; test the result ; if null, fall back ; load the entry's current ; divide by its maximum
//
// -- it treats the result as an entry pointer.  A function transcribed as `void` cannot be the one
// being called there.  Reading to the end shows it is a LAZY FIND: rebuild the index if
// the dirty flag is set, then look the code up and return the entry.  The build loop below is real
// and correct; it is just the inner half.

// The owner of a code-indexed entry table.  Field offsets are the original ones so the layout can be
// checked against a live object; the entries themselves are opaque here.
struct SSCodeTable
{
   Int32   count;                          // number of entries
   void  **entries;                        // array of entry pointers
   bool    indexDirty;                     // set when the table changed
   UInt8   index[SS_CODE_INDEX_SIZE];      // code -> position, 0xff = absent
};

// the whole function.  Rebuilds the index when indexDirty is set, clears the flag, then
// returns the entry whose code is `code`, or 0.
//
// The sentinel is signed.  The lookup is a signed byte load -- a SIGN-EXTENDED
// byte -- and only -1 is tested for.  That is why the memset fills 0xff rather than 0: as a signed
// byte 0xff IS -1, and position 0 is a legitimate answer that a zero fill could not distinguish
// from absent.  A transcription using an unsigned compare against 0xff would behave identically for
// every reachable input and for the wrong reason.
//

// hasEntryWithCode returns a float ratio (current/max), not a bool; its transcription is Damage::hasEntryWithCode.
// The injected-callback model (ssEntryRatioByCode) had no production caller and is gone.

#endif
