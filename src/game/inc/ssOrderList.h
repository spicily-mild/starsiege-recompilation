//
// ssOrderList.h -- the AI command-menu order lists, recovered from Starsiege.exe.
//
// Two global name lists back the in-game command menu.  Missions populate them at load time and the
// menu reads them; squadActions.cs alone issues 19 removeGeneralOrder and 7 addSquadOrder calls, so
// these are the most exercised of the commands this tree is missing.
//
// Recovered from four contiguous console handlers and the two routines they share:
//
//    addSquadOrder(<label>, <consoleExecStr>)     -> setNameInList(l, e, false)
//    removeSquadOrder(<label>)                    -> removeNameFromList(l,  false)
//    addGeneralOrder(<label>, <consoleExecStr>)   -> setNameInList(l, e, true)
//    removeGeneralOrder(<label>)                  -> removeNameFromList(l,  true)
//
//    SetNameInList         212 bytes
//    RemoveNameFromList    260 bytes
//    SelectGlobalNameList   52 bytes   (paginates by 9 -- a 9-entry menu page)
//
// The bool selects the list, and true is GENERAL: every one of the six routines picks the first list
// when the flag is set and the second when it is clear, and the two add handlers pass cl=1 from
// addGeneralOrder and cl=0 from addSquadOrder.  That is four independent sites agreeing, which is
// why the polarity is stated rather than guessed.
//
// Each entry is 8 bytes -- two StringTableEntry -- indexed by entry number times eight.
// Both strings go through `stringTable.insert(s, false)` first, so entries are compared by pointer
// Identity afterwards: removeNameFromList interns its argument and then does a pointer compare against
// the stored pointer.  Comparing with strcmp instead would be a different function -- it would
// match a case-variant spelling that the original misses.
//
// The two globals are ordinary Vectors with the same layout this tree's
// Vector<T> already has: element_count at +0, array, and the original code reads exactly
// those two offsets.
//
#ifndef _SSORDERLIST_H_
#define _SSORDERLIST_H_

#include <tVector.h>
#include <stringTable.h>

struct SSOrderEntry
{
   StringTableEntry label;      // what the menu shows
   StringTableEntry execStr;    // what the console runs when it is chosen
};

typedef Vector<SSOrderEntry> SSOrderList;
// The two lists themselves are declared by their one other reader, ssHudMtrCommand.cpp: an extern
// object here would keep main (which includes this through esBasePlugin.h) from emitting Vector<SSOrderEntry>, and
// the original image has that instance in main.


// Replaces any entry with the same label, then appends.
void setNameInList( const char *label, const char *execStr, bool general );

// Removes the entry with this label, if present.
void removeNameFromList( const char *label, bool general );

// The two menu-state globals the original routines touch: an int that a removal
// resets to 0, and a byte that BOTH routines set to 1.  Their consumers are in the
// command-menu code, which is not recovered, so they are named for what is observable -- the index
// a removal invalidates, and the flag every mutation raises -- and not for a purpose not yet read.
extern int  gSSOrderMenuIndex;
extern bool gSSOrderMenuDirty;

#endif
