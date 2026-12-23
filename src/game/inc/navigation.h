#ifndef _SSNAVIGATION_H_
#define _SSNAVIGATION_H_

#include <types.h>
#include <m_point.h>

class GridBlock;
class GFXBitmap;

//
// navigation.h -- Navigation::findPath and Navigation::processQuery
// (59 bytes). The class record: sizeof 0x9c0d0.
// Object layout, as findPath reads it (639,184 bytes; anything not listed is unread):
//
//     UInt8 graph-built flag; UInt32 accumulated search time (the addend is a literal zero);
//     UInt32 search count; open list (below): heap[0x4000], then the entries;
//     cell grid, 4096 cells of 28 bytes; each cell has a Vector<Link*> of the points in it
//     BitVector, expanded cells (working copy, master copy);
//     BitVector, one bit per SpecialPoint; Vector<SpecialPoint>, 52 bytes each;
//     cost callback; goal point index, goal grid,
//     goal world position, corridor normal, start cost, corridor offset
//
// The world grid is 192 wide (worldToGridCoords: g = (ftol(w) * 192 + 0x480000) / 0xc000);
// the cell lookup wraps at 64 and is transcribed literally.
//
// The cost callback is called as f( -1, a link dword pair and a special point dword pair ), all four
// stack arguments floats. The stats line prints "search time = %d~, avg = %d~, space = %4.1f%%"
// through Console->printf. Query type 0x442 stays a literal and is not registered.
enum { SS_NAV_PATH_QUERY_TYPE = 0x442 };


// The open list: a 1-based binary heap of entry indices (0x4000 slots) and the 24-byte entry pool
// they name, read from the original.
class SSNavOpenEntry
{
public:
   Int32   parent;        // entry index of the previous step, -1 at the root
   float   f;             // g + h: the heap key
   float   g;
   Point2I grid;          // grid cell (x, y)
   Int16   edxWord;       // the arrival direction code 1..8 for a cell, 0 for a point
   Int16   pointIndex;    // SpecialPoint index, or -1 for "this entry is a bare grid cell"

   SSNavOpenEntry() {}    // an empty out-of-line ctor the array's vector-new calls
};

class SSNavOpenList
{
public:
   Int32 count;                          // heap element count (1-based heap)
   Int32 nextFree;                       // next unused entry
   Int32 heap[ 16384 ];                 // entry indices
   SSNavOpenEntry entries[ 16384 ];

   void reset() { nextFree = count = 0; }
   void push( Int32 edxWord, Int32 parentEntry,
                        const Point2I *grid, float h, float g, Int32 pointIndex );
   bool navPopNearestFromHeap( Int32 *entryOut );
   void navHeapSiftDown( Int32 i );
};

// A full pool (0x3fff) is a silent no-op.


// Refuses to pop on the same 0x3fff sentinel the push tests.

// Octile distance on the 256-unit grid.
float navOctileDistance( const Point2I *a, const Point2I *b );


typedef float ( __fastcall *SSNavCostFn )( Int32 mode, float a, float b, float c, float d );

// A 2-D Euclidean distance, halved when `kind` is SpKindHalfHeuristic.
// A free function: slot 1 at both call sites is a bare Point2F*.
float navHeuristicToGoal( const Point2F *pos, const Point2F *goal, Int32 kind );

#endif
