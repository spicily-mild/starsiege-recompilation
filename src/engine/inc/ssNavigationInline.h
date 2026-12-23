#ifndef _SSNAVIGATIONINLINE_H_
#define _SSNAVIGATIONINLINE_H_

//
// ssNavigationInline.h -- the path query and the Navigation class, the parts of ssNavigation.h that name a template
// instance.
//
// bcc32 -Jg emits every member of a class template the moment the instance is named, even by a pointer
// (borland-pitfalls 27).  Vector<Point2F>, VectorPtr<Navigation::CellLink *>, Vector<SpecialPoint> and the BitVector
// members are named only below, so only a file that runs or builds the pathfinder includes this header; the open list
// and the free functions stay in ssNavigation.h.
//

#include <tvector.h>
#include <tbitvector.h>
#include <simBase.h>
#include <navigation.h>

//===============================================================================================
// THE query.  Layout from processQuery's own loads; SimQuery has no vtable (inc/simBase.h:223 is
// `struct SimQuery { int type; }`), so the type is the first member.
//===============================================================================================

class SSNavPathQuery : public SimQuery
{
public:
   Point2F            start;
   Point2F            end;
   Vector<Point2F>   *result;    // written by processQuery
   SSNavCostFn        costFn;    // copied into Navigation::costFn before the search
};


class SimTerrain;


//===============================================================================================
// Navigation -- the A* pathfinder., base SimObject;
// the member list names three BitVectors and the
// Vector<Navigation::SpecialPoint>. It overrides exactly three slots of
// SimObject: ~Navigation, processEvent and processQuery.
//===============================================================================================
class Navigation : public SimObject
{
   typedef SimObject Parent;

public:
   // The edge record two linked SpecialPoints share (16 B, allocated by linkNavigationNodes).
   struct Edge
   {
      float dist;            // 2-D distance between the two points
      float slope;           // |height difference| / dist, 0 when the points coincide
      Int32 pointA;
      Int32 pointB;
   };

   // The record a grid cell keeps for a SpecialPoint standing in or beside it (16 B, addNavGridNodeAtPoint).
   struct CellLink
   {
      Int32 pointIndex;
      Int16 corner;          // which corner of the cell: 8, 2, 4 or 6
      Int16 cellKey;         // (y >> 6) * 3 + (x >> 6)
      float dist;            // 2-D distance from the point to the cell corner
      float slope;
   };

   // 52 bytes (0x34).  Placement-new'd into the vector by findOrCreatePathNode.
   struct SpecialPoint
   {
      Int32            kind;        // SpKindHalfHeuristic == 99 is the only value anything tests
      float            height;      // terrain height, from SimTerrain::getSurfaceInfo
      float            roughness;   // height-map byte * a constant
      Point2F          pos;         // world position
      CellLink        *cornerLink2; // the four cell-corner links, named for the corner code that
      CellLink        *cornerLink4; //        addNavGridNodeAtPoint is given (separate members: the original
      CellLink        *cornerLink6; //        memberwise copy moves each one on its own); see findOrCreatePathNode
      CellLink        *cornerLink8;
      VectorPtr<Edge*> edges;
   };

   // 28 bytes.  roughness/height are the callback's last two arguments (as a SpecialPoint's are);
   // edgeCost[] are the four per-direction step costs expandPathNodeNeighbours hands it.
   class GridCell
   {
   public:
      float roughness;
      float height;
      float edgeCost[ 4 ];
      VectorPtr<CellLink*> *links;  // allocated on first use; the dtor deletes it
      GridCell() { links = 0; }
   };

   enum
   {
      GridWidth        = 192,
      CellWrap         = 64,
      MaxEntries       = 0x4000,
      SpKindHalfHeuristic = 99,
      QueryType        = SS_NAV_PATH_QUERY_TYPE
   };

   // deletes the cells' link lists and drains the points through updateNavGridNode.
   Navigation();
   virtual ~Navigation();
   virtual bool processEvent( const SimEvent *event );
   virtual bool processQuery( SimQuery *query );

   Vector<Point2F> *findPath( const Point2F *start, const Point2F *end );

   // the pending callees, now written
   Int32 findOrCreatePathNode( Int32 linkTo, Int32 kind, Point2F pos );
   void  expandPathNode( Int32 entry );
   void  expandPathNodeNeighbours( Int32 entry );
   void  updateNavGridNode( Int32 pointIndex );
   float corridorDeviation( float *ioMin, float *ioMax, const Point2I *cell );
   void  nearestPointInCell( const Point2F *p, const Point2I &cell, float *ioBestDistSq, Int32 *outPointIndex );
   CellLink *addNavGridNodeAtPoint( Int32 corner, Int32 pointIndex, const Point2I &cell );
   void  linkNavigationNodes( Int32 a, Int32 b );
   void  removeNavGridNodeAtPoint( Int32 pointIndex, const Point2I &cell );
   void  unlinkNavNodeEdges( Int32 pointIndex, Int32 other );

   // the grid builder (the processEvent arm for event 0x443 calls it) and its callees
   void  buildNavigationGrid();
   void  markGridRectInBitmask( const Point2F &a, const Point2F &b );
   void  createNavGridCells( GridBlock *block );
   GFXBitmap *buildHeightBitmap();              // no caller in the image
   GFXBitmap *buildRoughnessBitmap();           // no caller in the image

public:
   bool           graphBuilt;          // findPath returns NULL when 0
   Int32          builtCount;          // set 0 and printed by buildNavigationGrid
   UInt32         searchTimeTotal;     // accumulated search time (the addend is ZERO, section 5)
   UInt32         searchCount;
   SimTerrain    *terrain;             // dynamic_cast by buildNavigationGrid
   SSNavOpenList  openList;
   GridCell       cells[ 4096 ];       // 64 x 64 wrapping cells
   BitVector      cellSeenWorking;
   BitVector      cellSeenMaster;
   BitVector      pointSeen;
   Vector<SpecialPoint> points;
   SSNavCostFn    costFn;              // supplied by the query
   UInt8          heightMap[ 256 ][ 256 ];   // one byte per grid square, y-major
   Int32          goalPointIndex;
   Point2I        goalGrid;
   Point2F        goalPos;
   Point2F        normal;              // corridor normal (unit)
   float          startCost;           // the start cost the callback returned
   float          corridorOffset;      // so that normal.p + offset == 0 on the start point
};

#endif // _SSNAVIGATIONINLINE_H_
