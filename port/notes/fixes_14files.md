# Clang fixes in 14 modules (itrlighting, simGuiEditCtrl, ssGuiCtrlSmall, esBasePlugin, simTerrain, simSky,
# ssNavigation, servcmd, simTreeView, MissionEditor, grdBlock, GRAM.CPP, MDFmem, ssFlyerMovement)

Line numbers matter for Borland: AssertISV/AssertFatal expand __LINE__ in the release build. Guarded edits were made
line-neutral with port/lnedit.py (replaces one line by an #ifdef __clang__ / #else original / #endif block, deletes as many
blank lines nearby, and checks every later Assert line keeps its number). simGuiEditCtrl.cpp has no Assert or
assert-wrapping macro, so it grew 27 lines. MDFmem.cpp grew 5 lines; its `#line 539` block was checked with cpp in
both branches: the asserts land on 539, 581, 582, 585, 608, 609, 612 as before.

Neutral edits (no guard): typename (itrlighting 180, 194); SimGui:: on the 5 GuiHiddenButton definitions; implicit int
made `int` (simTreeView 276, GRAM.CPP 1111 CMDparse); same-type lvalue casts dropped (simSky 285-286 `(float)float`,
grdBlock 140 `((char*)src) +=` with src a char*&). 1.004 SimSky::inspectRead (0x584E4C) passes the members' addresses,
so Borland wrote into the members: the dropped cast keeps that meaning.

Guarded edits: named temporaries for non-const reference parameters that the callee does not write (fillStrip,
GWEditBox::createWin, drawNut, moveSelection); servcmd iostream.h (unused); MDFmem #line file name "code\\MDFmem.cpp"
(the 1.004 exe holds code\MDFmem.cpp, one backslash); esBasePlugin BitSet32 through printf varargs passed as
(unsigned int); ssNavigation local `using Navigation::CellWrap` -> local enum of the same value; ssFlyerMovement
`if( cos > 0 )` (address of the RTL cos, always true) -> `if( true )`.

Meaning differs though it compiles:
- esBasePlugin heapCheck: Borland heapcheck() checks the Borland RTL heap; the clang branch uses MSVCRT _heapchk()
  (_HEAPOK -2, _HEAPEMPTY -1, worse values are a bad heap). Different heap, different implementation.
- esBasePlugin 2071: "GetTeam: Object %i does not exist" passes no argument (1.004 bug, left as is; prints stack junk).
- stringTable.cpp also uses heapcheck()/_HEAPCORRUPT (inside AssertFatal); a compat heapcheck in port/compat/alloc.h
  would serve both.
