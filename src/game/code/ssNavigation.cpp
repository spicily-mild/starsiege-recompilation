//
// ssNavigation.cpp -- the Navigation class (A* pathfinder): the open list, the heuristics, the
// search, path-node expansion and the terrain grid.
//

#include <ssNavigationInline.h>
#include <ssAngles.h>
#include <simTerrain.h>
#include <simAction.h>
#include <g_bitmap.h>
#include <simEv.h>
#include <console.h>
#include <string.h>
#include <math.h>
#include <new.h>
#include <m_base.h>

// A value above any the grids hold: the seed of a running minimum.
#define SS_NAV_FAR   999999.0f

// Single-precision square root (m_sqrt_RealF, not the fast approximation m_sqrtf_RealF).
static inline float squareRoot( float v )
{
   return m_sqrt_RealF( v );
}

// fabs as `(v > 0.0f) ? v : -v`: an unordered compare takes the negate arm.
static inline float floatAbs( float v )
{
   return ( v > 0.0f ) ? v : -v;
}

// `|a - b| < 1e-5` as a bool-returning inline of two float parameters: the difference is formed
// again in each arm.
static inline bool nearlyEqual( float a, float b )
{
   return ( ( a - b ) > 0.0f ? ( a - b ) : -( a - b ) ) < 0.00001f;
}

// Two world points within 1e-5 of each other on both axes (findOrCreatePathNode's lookup of an existing point).
static inline bool samePoint( const Point2F &a, const Point2F &b )
{
   return nearlyEqual( a.x, b.x ) && nearlyEqual( a.y, b.y );
}

// The same shape as nearlyEqual with the 0.01 step tolerance.
static inline bool sameStep( float a, float b )
{
   return ( ( a - b ) > 0.0f ? ( a - b ) : -( a - b ) ) < 0.01f;
}

// A macro, not floatAbs: the slope code repeats the subtraction in both arms instead of
// passing it to an inline's parameter.
#define NAV_ABS( v ) ( ( v ) > 0.0f ? ( v ) : -( v ) )

#define NAV_CELL_RC( r, c ) ( cells[ ( ( r ) % CellWrap ) * CellWrap + ( ( c ) % CellWrap ) ] )
#define NAV_CELL_AT( g ) ( cells[ ( ( (g).y + 0x80 ) % CellWrap ) * CellWrap + ( ( (g).x + 0x80 ) % CellWrap ) ] )

// The cell a grid coordinate falls in, as an inline function of a reference.
static inline Navigation::GridCell &gridCellAt( Navigation::GridCell *cells, const Point2I &g )
{
#ifdef __clang__
   enum { CellWrap = Navigation::CellWrap };
#else
   using Navigation::CellWrap;
#endif
#line 63
   return NAV_CELL_AT( g );
}
// The centre of a grid cell in world units: the exact inverse of worldToGridCoords (multiply before the divide).
static inline Point2F gridToWorld( const Point2I &g )
{
   return Point2F( (float) ( ( g.x * 0xc000 ) / Navigation::GridWidth - 0x6000 ),
                   (float) ( ( g.y * 0xc000 ) / Navigation::GridWidth - 0x6000 ) );
}
// The search's elapsed time. The original build adds it to the running total, but every value it
// can take is zero.
static inline UInt32 elapsedTime()
{
   return 0;
}

// World to grid: g = (ftol(w) * 192 + 0x480000) / 0xc000 on each axis; findPath's reconstruction
// inverts it.
//@WRITTEN 0x00485a70 worldToGridCoords
static Point2I *worldToGridCoords( const Point2F *world, Point2I *grid )
{
   return &grid->set( ( (Int32) world->x * Navigation::GridWidth + 0x480000 ) / 0xc000,
                      ( (Int32) world->y * Navigation::GridWidth + 0x480000 ) / 0xc000 );
}


// Pushes an entry on the open list (a 1-based binary min-heap keyed by f = g + h) and sifts it
// up. Two forms matter together: the grid cell is one struct assignment, and the sift-up's
// tolerance test is the unit's sameStep inline, not a named float and bool.
//@WRITTEN 0x00485ac0 pathOpenListPush
void SSNavOpenList::push( Int32 edxWord, Int32 parentEntry,
                        const Point2I *grid, float h, float g, Int32 pointIndex )
{
   // A full pool is a silent no-op: it does not grow or report, and the caller's node never
   // enters the search. SSNavOpenList::navPopNearestFromHeap tests the same 0x3fff sentinel.
   if( nextFree == 0x3fff )
      return;

   const Int32 e = nextFree;

   SSNavOpenEntry *const E = &entries[ nextFree++ ];

   E->edxWord = (Int16) edxWord;

   // f = g + h is the heap key; g alone is what the node remembers.
   E->f = g + h;
   E->g = g;                                                 // a raw dword copy

   // The grid cell arrives by pointer and is copied out as two Int32.
   E->grid = *grid;

   E->parent = parentEntry;
   E->pointIndex = (Int16) pointIndex;

   // Sift up. The heap is 1-based: slot 0 is never touched, and the new element starts at the
   // incremented count.
   count += 1;

   Int32       i = count;

   while( i > 1 )
   {
      // A signed division, not a shift.
      const Int32 p = i / 2;
      const float pk = entries[ heap[ p ] ].f;

      // The predicate is not `<`: strictly greater, or within 0.01f. Near-equal nodes therefore
      // order by insertion.
      if( !( pk > E->f ) && !sameStep( pk, E->f ) )
         break;

      heap[ i ] = heap[ p ];
      i = p;
   }

   heap[ i ] = e;
}


// Sifts a 1-based heap slot down. It recurses (a tail call the compiler does not turn into a
// jump): the depth is log2 of the heap count, at most 14 frames, and a loop would be a different
// function. The heap is 1-based, so slot count is valid.
//@WRITTEN 0x00485bb0 siftDownByDepthKey
void SSNavOpenList::navHeapSiftDown( Int32 i )
{
   Int32 best = i;
   Int32 l = i;

   // The left child is compared only when it is within the heap. A NaN key keeps the parent.
   l += l;
   if( l <= count
       && entries[ heap[ l ] ].f < entries[ heap[ i ] ].f )
      best = l;
   else
      best = i;

   // The right child is compared against the winner so far, not against i.
   Int32 r = l + 1;

   if( r <= count
       && entries[ heap[ r ] ].f < entries[ heap[ best ] ].f )
      best = r;

   if( best != i )
   {
      Int32 t = heap[ i ];                         // a three-step swap

      heap[ i ]    = heap[ best ];
      heap[ best ] = t;

      navHeapSiftDown( best );
   }
}


// Pops the nearest entry's index off the open list; false when the heap is empty or the entry
// pool is full.
//@WRITTEN 0x00485c30 popNearestFromHeap
bool SSNavOpenList::navPopNearestFromHeap( Int32 *entryOut )
{
   if( count == 0 )
      return false;

   // A full entry pool refuses to pop (the same 0x3fff sentinel SSNavOpenList::push tests): the
   // search stops making progress, which is how findPath's `ok = false` arm is reached.
   if( nextFree == 0x3fff )
      return false;

   *entryOut = heap[ 1 ];

   // The old count indexes the read: `heap[1] = heap[count--]`, not `heap[--count]`.
   heap[ 1 ] = heap[ count-- ];

   navHeapSiftDown( 1 );

   return true;
}


// The A* heuristic: octile distance on an 8-connected grid whose straight step is 256 units and
// diagonal step 362 (about 256 * sqrt(2)). Returns a float.
//@WRITTEN 0x00485c64 navOctileDistance
float navOctileDistance( const Point2I *a, const Point2I *b )
{
   const Int32 ex = a->x - b->x;
   const Int32 dx = ( ex > 0 ) ? ex : -ex;

   const Int32 ey = a->y - b->y;
   const Int32 dy = ( ey > 0 ) ? ey : -ey;

   // Min and max are computed with two separate compares of the same pair, not one compare and
   // a swap.
   const Int32 lo = ( dx < dy ) ? dx : dy;
   const Int32 hi = ( dx > dy ) ? dx : dy;

   return (float) lo * 362.0f + (float) ( hi - lo ) * 256.0f;
}

// 2-D distance between two points, each difference reloaded rather than squared.
static inline float navDistance2D( const Point2F *a, const Point2F *b )
{
   return squareRoot( ( a->x - b->x ) * ( a->x - b->x ) + ( a->y - b->y ) * ( a->y - b->y ) );
}

// The straight-line distance to the goal; kind 0x63 halves it.
//@WRITTEN 0x00485ccc navHeuristicToGoal
float navHeuristicToGoal( const Point2F *pos, const Point2F *goal, Int32 kind )
{
   if( kind == Navigation::SpKindHalfHeuristic )
      return navDistance2D( pos, goal ) * 0.5f;

   return navDistance2D( pos, goal );
}


// A* over two node kinds. Open-list entries either name a SpecialPoint (pointIndex >= 0) or a
// bare grid cell (pointIndex == -1), with separate "already expanded" bit vectors and separate
// expansion functions. The search ends the moment a popped entry's SpecialPoint is the goal's.
// Returns the route as a new vector of points, or 0 when the graph is not built or no route is
// found.
//@WRITTEN 0x00485d48 Navigation::findPath
Vector<Point2F> *Navigation::findPath( const Point2F *start, const Point2F *end )
{
   if( !graphBuilt )
      return 0;

   const Int32 startPoint = findOrCreatePathNode( -2, 0, *start );
   goalPointIndex = findOrCreatePathNode( -2, 0, *end );

   goalPos = *end;

   Point2I endGrid;
   Point2I startGrid;

   worldToGridCoords( end, &endGrid );
   goalGrid = endGrid;
   worldToGridCoords( start, &startGrid );

   // Nudge the lesser of the two one step towards the greater, per axis.
   if( startGrid.x > goalGrid.x )
      goalGrid.x++;
   else if( goalGrid.x > startGrid.x )
      startGrid.x++;

   if( startGrid.y > goalGrid.y )
      goalGrid.y++;
   else if( goalGrid.y > startGrid.y )
      startGrid.y++;

   // The perpendicular of (goal - start), in grid units, normalised in place.
   normal = Point2F( -( (float) goalGrid.y - (float) startGrid.y ), (float) goalGrid.x - (float) startGrid.x );

   normal.normalize();

   // The corridor's plane constant about the start point: n . start + d == 0.
   corridorOffset = -( (float) startGrid.x * normal.x + (float) startGrid.y * normal.y );

   // The goal's cell, and in it the goal SpecialPoint's link record. The loop does not handle
   // "not found": `link` starts at 0 and is dereferenced unconditionally, so an empty cell vector
   // faults and a non-empty one with no match uses the last element. A guard would be a
   // different function.
   GridCell *goalCell = &gridCellAt( cells, goalGrid );
   CellLink *link = 0;
   {
      Int32 i = 0;

      while( i < goalCell->links->size() )
      {
         link = (*goalCell->links)[ i ];
         if( link->pointIndex == goalPointIndex )
            break;
         i++;
      }
   }

   // The cost callback, called with -1 and the link's and the goal point's terrain values.
   startCost = costFn( -1, link->slope, link->dist, points[ goalPointIndex ].height, points[ goalPointIndex ].roughness );

   // The point-seen bits are sized to the SpecialPoint count and cleared.
   pointSeen.setSize( points.size() );
   pointSeen.zero();

   // The working cell bits are re-established from the master copy for every search.
   cellSeenWorking = cellSeenMaster;

   // Reset the heap and seed it with the start.
   openList.reset();

   openList.push( 0, -1, &startGrid, 0.0f, startCost, startPoint );

   // The search.
   Int32 entry;
   bool  ok    = true;

   for(;;)
   {
      if( !openList.navPopNearestFromHeap( &entry ) )
      {
         ok = false;
         break;
      }

      {
         const SSNavOpenEntry &e = openList.entries[ entry ];
         if( e.pointIndex != -1 )
         {
            // A special point; the index is signed.
            if( e.pointIndex == goalPointIndex )
               break;                                        // Found; ok stays true

            if( !pointSeen.test( e.pointIndex ) )
            {
               pointSeen.set( e.pointIndex );
               expandPathNode( entry );
            }
         }
         else
         {
            // A bare grid cell; the bit key is gridY * 192 + gridX, over the working cell bit
            // vector.
            const Int32 key = e.grid.y * GridWidth + e.grid.x;

            if( !cellSeenWorking.test( key ) )
            {
               cellSeenWorking.set( key );
               expandPathNodeNeighbours( entry );
            }
         }
      }
   }

   // The route.
   Vector<Point2F> *path = 0;
   if( ok )
   {
      path = new Vector<Point2F>( 5 );

      // The walk starts at the goal's world position and the direction accumulator at zero.
      Point2F cur = *end;
      Point2F dir( 0.0f, 0.0f );

      while( entry != -1 )
      {
         const SSNavOpenEntry &e = openList.entries[ entry ];
         Point2F pt;

         if( e.pointIndex != -1 )
         {
            // The special point's own position.
            pt = points[ e.pointIndex ].pos;
         }
         else
         {
            // The cell's centre, by the exact inverse of worldToGridCoords: multiply before the
            // divide.
            pt = gridToWorld( e.grid );
         }

         // The step from the point already held to this one.
         Point2F d = pt - cur;

         // Collinearity filter: emit the held point unless both components of the step match the
         // previous step to within 0.01. An unordered (NaN) step counts as "flat" and suppresses
         // the point.
         if( !( sameStep( d.x, dir.x ) && sameStep( d.y, dir.y ) ) )
         {
            // The route is built backwards.
            path->push_front( cur );

            dir = d;
         }

         cur = pt;

         entry = e.parent;
      }
   }

   // Both endpoints are updated whether or not a route was found.
   updateNavGridNode( goalPointIndex );
   updateNavGridNode( startPoint );

   // The stats line; `elapsed` is always zero.
   {
      const UInt32 elapsed = elapsedTime();

      searchTimeTotal += elapsed;
      searchCount++;

      // 6.1035156e-05f is exactly 1/16384, the entry pool size.
      Console->printf( "search time = %d~, avg = %d~, space = %4.1f%%",
                       elapsed,
                       searchTimeTotal / searchCount,
                       (float) openList.nextFree * 6.1035156e-05f * 100.0f );
   }

   return path;
}


// The arm taken when the popped entry names a SpecialPoint. The entry's arrival direction code
// decides which of the point's four cell-corner links is not pushed back; each other corner
// enters the open list as a bare grid cell, then every edge of the point except the one back to
// the previous point enters it as a point.
//@WRITTEN 0x004864e8 Navigation::expandPathNode
void Navigation::expandPathNode( Int32 entryIndex )
{
   SSNavOpenEntry *entry = &openList.entries[ entryIndex ];
   float g = entry->g;
   Int32 dir = entry->edxWord;
   SpecialPoint *sp = &points[ entry->pointIndex ];
   Point2I grid;

   worldToGridCoords( &sp->pos, &grid );

   if( dir != 8 )
   {
      Point2I n( grid.x, grid.y );
      GridCell *c = &NAV_CELL_AT( n );

      openList.push( 0, entryIndex, &n, navOctileDistance( &n, &goalGrid ),
                         costFn( -1, sp->cornerLink8->slope, sp->cornerLink8->dist, c->height, c->roughness ) + g, -1 );
   }

   if( dir != 2 )
   {
      Point2I n( grid.x, grid.y + 1 );
      GridCell *c = &NAV_CELL_AT( n );

      openList.push( 0, entryIndex, &n, navOctileDistance( &n, &goalGrid ),
                         costFn( -1, sp->cornerLink2->slope, sp->cornerLink2->dist, c->height, c->roughness ) + g, -1 );
   }

   if( dir != 4 )
   {
      Point2I n( grid.x + 1, grid.y + 1 );
      GridCell *c = &NAV_CELL_AT( n );

      openList.push( 0, entryIndex, &n, navOctileDistance( &n, &goalGrid ),
                         costFn( -1, sp->cornerLink4->slope, sp->cornerLink4->dist, c->height, c->roughness ) + g, -1 );
   }

   if( dir != 6 )
   {
      Point2I n( grid.x + 1, grid.y );
      GridCell *c = &NAV_CELL_AT( n );

      openList.push( 0, entryIndex, &n, navOctileDistance( &n, &goalGrid ),
                         costFn( -1, sp->cornerLink6->slope, sp->cornerLink6->dist, c->height, c->roughness ) + g, -1 );
   }

   // The point the search came from: the previous entry's point index.
   Int32 fromPoint = openList.entries[ entry->parent ].pointIndex;

   for( Int32 i = 0; i < sp->edges.size(); i++ )
   {
      Edge *edge = sp->edges[ i ];

      if( edge->pointA == fromPoint || fromPoint == edge->pointB )
         continue;

      Int32 other;
      if( edge->pointA == entry->pointIndex )
         other = edge->pointB;
      else
         other = edge->pointA;
      SpecialPoint *op = &points[ other ];

      openList.push( 0, entryIndex, &grid, navHeuristicToGoal( &op->pos, &goalPos, op->kind ),
                         costFn( op->kind, edge->slope, edge->dist, op->height, op->roughness ) + g, other );
   }
}


// Returns the squared deviation of `cell` from the corridor centreline and folds it into a
// running min/max pair. The `else` is load-bearing: a deviation that raises the max can never
// also lower the min on the same call.
//@WRITTEN 0x004868c4 Navigation::corridorDeviation
float Navigation::corridorDeviation( float *ioMin, float *ioMax, const Point2I *cell )
{
   // The signed ints widened to float, held as a Point2F.
   Point2F p( (float) cell->x, (float) cell->y );

   const float d = normal.x * p.x + normal.y * p.y + corridorOffset;

   // p - d*normal: the nearest point on the centreline.
   Point2F q( p.x - d * normal.x, p.y - d * normal.y );

   // Each difference reloaded rather than squared.
   const float dev = ( p.x - q.x ) * ( p.x - q.x ) + ( p.y - q.y ) * ( p.y - q.y );

   if( dev > *ioMax )
      *ioMax = dev;
   else if( dev < *ioMin )
      *ioMin = dev;

   return dev;
}


// The arm taken when the popped entry is a bare grid cell. Eight neighbour cells are scored
// against the corridor (corridorDeviation folds each squared deviation into one min/max pair);
// each neighbour except the one the search arrived from is pushed with h = octile distance +
// (deviation - min) * (10 / (max - min)) and g = the step cost + the entry's g. Then every
// SpecialPoint linked to this cell (and to the cell's key) other than the previous point is
// pushed as a point.
//@WRITTEN 0x00486978 Navigation::expandPathNodeNeighbours
void Navigation::expandPathNodeNeighbours( Int32 entryIndex )
{
   SSNavOpenEntry *entry = &openList.entries[ entryIndex ];
   Point2I *cellGrid = &entry->grid;
   GridCell *cell = &NAV_CELL_AT( *cellGrid );
   float g = entry->g;
   Int32 dir = entry->edxWord;
   float lo = 9999999.0f;
   float hi = 0.0f;

   Point2I n0( cellGrid->x - 1, cellGrid->y );
   float d0 = corridorDeviation( &lo, &hi, &n0 );
   Point2I n1( cellGrid->x, cellGrid->y + 1 );
   float d1 = corridorDeviation( &lo, &hi, &n1 );
   Point2I n2( cellGrid->x + 1, cellGrid->y );
   float d2 = corridorDeviation( &lo, &hi, &n2 );
   Point2I n3( cellGrid->x, cellGrid->y - 1 );
   float d3 = corridorDeviation( &lo, &hi, &n3 );
   Point2I n4( cellGrid->x - 1, cellGrid->y - 1 );
   float d4 = corridorDeviation( &lo, &hi, &n4 );
   Point2I n5( cellGrid->x - 1, cellGrid->y + 1 );
   float d5 = corridorDeviation( &lo, &hi, &n5 );
   Point2I n6( cellGrid->x + 1, cellGrid->y - 1 );
   float d6 = corridorDeviation( &lo, &hi, &n6 );
   Point2I n7( cellGrid->x + 1, cellGrid->y + 1 );
   float d7 = corridorDeviation( &lo, &hi, &n7 );

   float scale = 10.0f / ( hi - lo );

   if( dir != 5 )
   {
      GridCell *c = &NAV_CELL_AT( n0 );
      openList.push( 1, entryIndex, &n0, navOctileDistance( &n0, &goalGrid ) + ( d0 - lo ) * scale,
                         costFn( -1, cell->edgeCost[ 0 ], 256.0f, c->height, c->roughness ) + g, -1 );
   }

   if( dir != 7 )
   {
      GridCell *c = &NAV_CELL_AT( n1 );
      openList.push( 3, entryIndex, &n1, navOctileDistance( &n1, &goalGrid ) + ( d1 - lo ) * scale,
                         costFn( -1, cell->edgeCost[ 2 ], 256.0f, c->height, c->roughness ) + g, -1 );
   }

   if( dir != 1 )
   {
      GridCell *c = &NAV_CELL_AT( n2 );
      openList.push( 5, entryIndex, &n2, navOctileDistance( &n2, &goalGrid ) + ( d2 - lo ) * scale,
                         costFn( -1, c->edgeCost[ 0 ], 256.0f, c->height, c->roughness ) + g, -1 );
   }

   if( dir != 3 )
   {
      GridCell *c = &NAV_CELL_AT( n3 );
      openList.push( 7, entryIndex, &n3, navOctileDistance( &n3, &goalGrid ) + ( d3 - lo ) * scale,
                         costFn( -1, c->edgeCost[ 2 ], 256.0f, c->height, c->roughness ) + g, -1 );
   }

   if( dir != 2 )
   {
      GridCell *c = &NAV_CELL_AT( n6 );
      openList.push( 6, entryIndex, &n6, navOctileDistance( &n6, &goalGrid ) + ( d6 - lo ) * scale,
                         costFn( -1, c->edgeCost[ 1 ], 362.0f, c->height, c->roughness ) + g, -1 );
   }

   if( dir != 4 )
   {
      GridCell *c = &NAV_CELL_AT( n4 );
      openList.push( 8, entryIndex, &n4, navOctileDistance( &n4, &goalGrid ) + ( d4 - lo ) * scale,
                         costFn( -1, c->edgeCost[ 3 ], 362.0f, c->height, c->roughness ) + g, -1 );
   }

   if( dir != 6 )
   {
      GridCell *c = &NAV_CELL_AT( n5 );
      openList.push( 2, entryIndex, &n5, navOctileDistance( &n5, &goalGrid ) + ( d5 - lo ) * scale,
                         costFn( -1, cell->edgeCost[ 1 ], 362.0f, c->height, c->roughness ) + g, -1 );
   }

   if( dir != 8 )
   {
      GridCell *c = &NAV_CELL_AT( n7 );
      openList.push( 4, entryIndex, &n7, navOctileDistance( &n7, &goalGrid ) + ( d7 - lo ) * scale,
                         costFn( -1, cell->edgeCost[ 3 ], 362.0f, c->height, c->roughness ) + g, -1 );
   }

   // The SpecialPoints linked to this cell.
   if( cell->links )
   {
      Int32 fromPoint = openList.entries[ entry->parent ].pointIndex;
      Int32 key = ( cellGrid->y >> 6 ) * 3 + ( cellGrid->x >> 6 );

      for( Int32 i = 0; i < cell->links->size(); i++ )
      {
         CellLink *link = (*cell->links)[ i ];

         if( link->pointIndex != fromPoint && link->cellKey == key )
         {
            SpecialPoint *sp = &points[ link->pointIndex ];
            float extra = 0.0f;

            if( link->pointIndex == goalPointIndex )
               extra = -startCost;

            openList.push( link->corner, entryIndex, cellGrid,
                               navHeuristicToGoal( &sp->pos, &goalPos, sp->kind ),
                               costFn( sp->kind, link->slope, link->dist, sp->height, sp->roughness )
                               + ( extra + g ), link->pointIndex );
         }
      }
   }
}


// 2-D distance from a point to a cell corner; the corner arrives by value (addNavGridNodeAtPoint
// copies it).
static inline float pointDistance( const Point2F &a, Point2F b )
{
   return squareRoot( ( a.x - b.x ) * ( a.x - b.x ) + ( a.y - b.y ) * ( a.y - b.y ) );
}

static inline Int32 keyOfCell( const Point2I &cell )
{
   return ( cell.y >> 6 ) * 3 + ( cell.x >> 6 );
}

//@WRITTEN 0x004872f8 Navigation::Navigation
Navigation::Navigation() : points( 5 )
{
   id = 0x267;
   graphBuilt = false;
   searchTimeTotal = 0;
   searchCount = 0;
   openList.reset();
}


// Message 0x443 (a SimMessageEvent) asks for the grid to be built.
//@WRITTEN 0x004873c0 Navigation::processEvent
bool Navigation::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimMessageEventType:
         if( ( (const SimMessageEvent *) event )->message == 0x443 )
            buildNavigationGrid();
         break;

      default:
         return false;
   }

   return true;
}


// The query supplies the cost function, stored before the search. The answer is whether a route
// came back; the route goes to the query whether or not it is null and is not freed here: the
// caller owns it.
//@WRITTEN 0x004873e4 Navigation::processQuery
bool Navigation::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      case QueryType:
      {
         SSNavPathQuery *q = (SSNavPathQuery *) query;

         costFn = q->costFn;
         q->result = findPath( &q->start, &q->end );
         return q->result != 0;
      }
   }

   return false;
}


// Builds the link between SpecialPoint `pointIndex` and the cell corner `cell` (corner code 8, 2,
// 4 or 6) and appends it to the cell's link list, creating the list on first use.
//@WRITTEN 0x00487420 Navigation::addNavGridNodeAtPoint
Navigation::CellLink *Navigation::addNavGridNodeAtPoint( Int32 corner, Int32 pointIndex, const Point2I &cell )
{
   SpecialPoint *sp = &points[ pointIndex ];
   GridCell *c = &NAV_CELL_AT( cell );

   CellLink *link = new CellLink;

   link->pointIndex = pointIndex;
   link->cellKey = keyOfCell( cell );

   float dist = pointDistance( sp->pos, gridToWorld( cell ) );
   link->dist = dist;

   if( dist > 0.00001f )
      link->slope = NAV_ABS( sp->height - c->height ) / link->dist;
   else
      link->slope = 0.0f;

   link->corner = corner;

   if( !c->links )
      c->links = new VectorPtr<CellLink*>;

   c->links->push_back( link );

   return link;
}


// Joins two SpecialPoints with a new Edge held by BOTH points' edge lists.
//@WRITTEN 0x004875f4 Navigation::linkNavigationNodes
void Navigation::linkNavigationNodes( Int32 a, Int32 b )
{
   SpecialPoint *pa = &points[ a ];
   SpecialPoint *pb = &points[ b ];

   Edge *edge = new Edge;
   Point2F *ap = &pa->pos;
   Point2F *bp = &pb->pos;

   float dist = squareRoot( ( ap->x - bp->x ) * ( ap->x - bp->x ) + ( ap->y - bp->y ) * ( ap->y - bp->y ) );
   edge->dist = dist;

   if( dist > 0.00001f )
      edge->slope = NAV_ABS( pa->height - pb->height ) / edge->dist;
   else
      edge->slope = 0.0f;

   edge->pointA = a;
   edge->pointB = b;

   pa->edges.push_back( edge );
   pb->edges.push_back( edge );
}


// An accumulator across calls: writes (*ioBestDistSq, *outPointIndex) only when a special point
// in `cell` beats the incoming *ioBestDistSq. findOrCreatePathNode sweeps four cells through one
// pair of out-parameters. The cell key is an arithmetic shift.
//@WRITTEN 0x00487720 Navigation::nearestPointInCell
void Navigation::nearestPointInCell( const Point2F *p, const Point2I &cell, float *ioBestDistSq,
                                     Int32 *outPointIndex )
{
   // A signed `%`; the link vector is a pointer, and null is empty.
   GridCell *c = &NAV_CELL_AT( cell );

   if( c->links == 0 )
      return;

   // (y >> 6) * 3 + (x >> 6).
   const Int32 key = ( cell.y >> 6 ) * 3 + ( cell.x >> 6 );
   VectorPtr<CellLink*> *links = c->links;

   for( Int32 i = 0; i < links->size(); ++i )
   {
      // The cell key is a signed 16-bit value.
      if( (*links)[ i ]->cellKey != key )
         continue;

      {
         const Int32 pi = (*links)[ i ]->pointIndex;
         const Point2F &at = points[ pi ].pos;

         // Differences reloaded rather than squared.
         const float d2 = ( p->x - at.x ) * ( p->x - at.x ) + ( p->y - at.y ) * ( p->y - at.y );

         if( d2 < *ioBestDistSq )
         {
            *ioBestDistSq  = d2;
            *outPointIndex = pi;
         }
      }
   }
}


// Returns the SpecialPoint index at `pos`, creating the point when none lies within 1e-5 of it.  A new point
// is linked to `linkTo` (an index), or to the nearest point of the four cells around it when `linkTo` is -2,
// or to nothing when -1.  Returns -1 when the graph is not built.
//@WRITTEN 0x0048781c Navigation::findOrCreatePathNode
Int32 Navigation::findOrCreatePathNode( Int32 linkTo, Int32 kind, Point2F pos )
{
   if( !graphBuilt )
      return -1;

   Point2I g;
   worldToGridCoords( &pos, &g );

   GridCell *cell = &NAV_CELL_AT( g );

   if( cell->links )
   {
      for( Int32 i = 0; i < cell->links->size(); i++ )
      {
         if( samePoint( pos, points[ (*cell->links)[ i ]->pointIndex ].pos ) )
            return (*cell->links)[ i ]->pointIndex;
      }
   }

   CollisionSurface info;
   terrain->getSurfaceInfo( Point2F( pos.x, pos.y ), &info );

   Int32 index = points.size();
   points.increment();
   SpecialPoint *sp = &points.last();

   new( sp ) SpecialPoint;
   sp->kind = kind;
   sp->pos = pos;
   sp->height = info.position.z;

   // The height-map square: (world + 24576) / 49152 * 255, plus 0x200, wrapped to 256.
   Point2I square( ( (Int32) ( ( pos.x + 24576.0f ) * ( 1.0L / 49152.0L ) * 255.0f ) + 0x200 ) % 256,
                   ( (Int32) ( ( pos.y + 24576.0f ) * ( 1.0L / 49152.0L ) * 255.0f ) + 0x200 ) % 256 );
   sp->roughness = heightMap[ square.y ][ square.x ] * ( 1.0L / 255.0L );

   if( linkTo == -2 )
   {
      float best = SS_NAV_FAR;
      Int32 bestIndex = -1;

      nearestPointInCell( &pos, g, &best, &bestIndex );
      nearestPointInCell( &pos, Point2I( g.x, g.y + 1 ), &best, &bestIndex );
      nearestPointInCell( &pos, Point2I( g.x + 1, g.y + 1 ), &best, &bestIndex );
      nearestPointInCell( &pos, Point2I( g.x + 1, g.y ), &best, &bestIndex );

      if( bestIndex != -1 )
         linkNavigationNodes( index, bestIndex );
   }
   else if( linkTo != -1 )
      linkNavigationNodes( index, linkTo );

   sp->cornerLink8 = addNavGridNodeAtPoint( 8, index, Point2I( g.x, g.y ) );
   sp->cornerLink2 = addNavGridNodeAtPoint( 2, index, Point2I( g.x, g.y + 1 ) );
   sp->cornerLink4 = addNavGridNodeAtPoint( 4, index, Point2I( g.x + 1, g.y + 1 ) );
   sp->cornerLink6 = addNavGridNodeAtPoint( 6, index, Point2I( g.x + 1, g.y ) );

   return index;
}


// Drops every link to SpecialPoint `pointIndex` from the cell `cell` falls in (the links are not freed here).
//@WRITTEN 0x00487ce0 Navigation::removeNavGridNodeAtPoint
void Navigation::removeNavGridNodeAtPoint( Int32 pointIndex, const Point2I &cell )
{
   GridCell *c = &NAV_CELL_AT( cell );

   if( c->links )
   {
      VectorPtr<CellLink*> *v = c->links;
      for( CellLink **q = v->begin(); q < v->end(); )
      {
         if( (*q)->pointIndex == pointIndex )
            v->erase( q );
         else
            q++;
      }
   }
}


// Drops from SpecialPoint `fromPoint`'s edge list every edge that names `pointIndex` (not freed here).
//@WRITTEN 0x00487d94 Navigation::unlinkNavNodeEdges
void Navigation::unlinkNavNodeEdges( Int32 pointIndex, Int32 fromPoint )
{
   SpecialPoint *sp = &points[ fromPoint ];

   for( Edge **q = sp->edges.begin(); q < sp->edges.end(); )
   {
      if( pointIndex == (*q)->pointA || pointIndex == (*q)->pointB )
         sp->edges.erase( q );
      else
         q++;
   }
}


// Removes SpecialPoint `pointIndex`: its four cell-corner links, every edge it owns, and the slot
// itself (the last point is moved into the hole and every edge and corner link that named the
// last index is re-pointed). As in the original, after the move the edge vector of the slot that now
// holds the moved point is destroyed, not the vacated last slot's.
//@WRITTEN 0x00487e24 Navigation::updateNavGridNode
void Navigation::updateNavGridNode( Int32 pointIndex )
{
   SpecialPoint *sp = &points[ pointIndex ];
   Point2I grid;

   worldToGridCoords( &sp->pos, &grid );

   removeNavGridNodeAtPoint( pointIndex, grid );
   delete sp->cornerLink8;
   removeNavGridNodeAtPoint( pointIndex, Point2I( grid.x, grid.y + 1 ) );
   delete sp->cornerLink2;
   removeNavGridNodeAtPoint( pointIndex, Point2I( grid.x + 1, grid.y + 1 ) );
   delete sp->cornerLink4;
   removeNavGridNodeAtPoint( pointIndex, Point2I( grid.x + 1, grid.y ) );
   delete sp->cornerLink6;

   while( sp->edges.size() )
   {
      Int32 k = sp->edges.size() - 1;

      if( pointIndex == sp->edges[ k ]->pointA )
         unlinkNavNodeEdges( pointIndex, sp->edges[ k ]->pointB );
      else
         unlinkNavNodeEdges( pointIndex, sp->edges[ k ]->pointA );

      delete sp->edges[ k ];
      sp->edges.erase( &sp->edges[ k ] );
   }

   if( pointIndex != points.size() - 1 )
   {
      Int32 last = points.size() - 1;
      SpecialPoint *dst = &points[ pointIndex ];

      *dst = points[ last ];

      sp->cornerLink8->pointIndex = pointIndex;
      sp->cornerLink2->pointIndex = pointIndex;
      sp->cornerLink4->pointIndex = pointIndex;
      sp->cornerLink6->pointIndex = pointIndex;

      for( Int32 i = 0; i < sp->edges.size(); i++ )
      {
         if( sp->edges[ i ]->pointA == last )
            sp->edges[ i ]->pointA = pointIndex;
         else
            sp->edges[ i ]->pointB = pointIndex;
      }
   }

   ( &sp->edges )->~VectorPtr<Edge*>();
   points.decrement();
}


//@WRITTEN 0x00488110 Navigation::~Navigation
Navigation::~Navigation()
{
   while( points.size() )
      updateNavGridNode( points.size() - 1 );

   for( Int32 i = 0; i < 0x1000; i++ )
      delete cells[ i ].links;
}


// Sets, in cellSeenMaster, every bit (y * 192 + x) of the grid rectangle spanned by two world points.
//@WRITTEN 0x004881bc Navigation::markGridRectInBitmask
void Navigation::markGridRectInBitmask( const Point2F &a, const Point2F &b )
{
   Point2I lo;
   Point2I hi;

   worldToGridCoords( &a, &lo );
   worldToGridCoords( &b, &hi );

   for( Int32 y = lo.y; y <= hi.y; y++ )
      for( Int32 x = lo.x; x <= hi.x; x++ )
         cellSeenMaster.set( y * GridWidth + x );
}


// Event 0x443. Finds the terrain, rebuilds the 64 x 64 cell table (highest ground per cell, the
// four step costs to the next cells), runs createNavGridCells, clears the seen-mask, then seeds
// the point graph: a 40-point ring of radius 4096, a 5 x 5 lattice (pitch 16 from 64), a 5 x 5
// lattice (pitch 256 from -640), each linked to its neighbours; points 25..34 are removed again
// and the rectangle (-24575,-4096)..(-8192,4096) is marked in cellSeenMaster.
// The clearing, ring and node loops count with the function's `a`; each lattice's inner loop has
// its own counter (kept for the register allocation).
//@WRITTEN 0x00488224 Navigation::buildNavigationGrid
void Navigation::buildNavigationGrid()
{
   terrain = dynamic_cast<SimTerrain *>( manager->findObject( 8 ) );

   if( terrain )
   {
      GridBlock *block = terrain->getGridFile()->getBlock( Point2I( 0, 0 ) );
      Int32 a;

      for( a = 0; a < 0x1000; a++ )
      {
         GridCell *c = &cells[ a ];

         c->height = 0;
         c->roughness = 0;
         if( c->links )
            delete c->links;
         c->links = 0;
      }

      for( Int32 y = 0; y < 256; y++ )
         for( Int32 x = 0; x < 256; x++ )
         {
            float h = block->getHeight( 0, Point2I( x, y ) )->height;
            Int32 k = ( y >> 2 ) * CellWrap + ( x >> 2 );

            if( cells[ k ].height < h )
               cells[ k ].height = h;
         }

      float stepOrtho = 0.00390625f;
      float stepDiag  = 0.0027624310459941626f;

      for( Int32 gy = 0; gy < CellWrap; gy++ )
         for( Int32 gx = 0; gx < CellWrap; gx++ )
         {
            GridCell *c = &NAV_CELL_RC( gy + 0x80, gx + 0x80 );
            float h0 = c->height;
            float step;

            step = ( h0 - NAV_CELL_RC( gy + 0x80, gx + 0x7f ).height ) * stepOrtho;
            c->edgeCost[ 0 ] = NAV_ABS( step );
            step = ( h0 - NAV_CELL_RC( gy + 0x81, gx + 0x7f ).height ) * stepDiag;
            c->edgeCost[ 1 ] = NAV_ABS( step );
            step = ( h0 - NAV_CELL_RC( gy + 0x81, gx + 0x80 ).height ) * stepOrtho;
            c->edgeCost[ 2 ] = NAV_ABS( step );
            step = ( h0 - NAV_CELL_RC( gy + 0x81, gx + 0x81 ).height ) * stepDiag;
            c->edgeCost[ 3 ] = NAV_ABS( step );
         }

      createNavGridCells( block );

      cellSeenMaster.setSize( 0x9000 );
      cellSeenMaster.zero();

      graphBuilt = true;
      builtCount = 0;
      Console->printf( "nav build time = %d cycles", builtCount );

      points.clear();

      Int32 prev = -1;
      float ringCount = 40.0f;
      float angle = 0.0f;
      Int32 b;

      for( a = 0; (float) a < ringCount; a++ )
      {
         Point2F p( cos( angle * 2.0f * M_PI ) * 4096.0f,
                    sin( angle * 2.0f * M_PI ) * 4096.0f );

         prev = findOrCreatePathNode( prev, SpKindHalfHeuristic, p );
         angle += 1.0f / ringCount;
      }

      Int32 fine[ 5 ][ 5 ];
      Int32 c;

      for( c = 0; c < 5; c++ )
         for( Int32 i = 0; i < 5; i++ )
            fine[ i ][ c ] = findOrCreatePathNode( -1, SpKindHalfHeuristic,
                                                     Point2F( (float) ( i * 16 + 0x40 ), (float) ( c * 16 + 0x40 ) ) );

      for( Int32 y = 0; y < 5; y++ )
         for( Int32 x = 0; x < 5; x++ )
         {
            if( x > 0 )
               linkNavigationNodes( fine[ x ][ y ], fine[ x - 1 ][ y ] );
            if( x < 4 )
               linkNavigationNodes( fine[ x ][ y ], fine[ x + 1 ][ y ] );
            if( y > 0 )
               linkNavigationNodes( fine[ x ][ y ], fine[ x ][ y - 1 ] );
            if( y < 4 )
               linkNavigationNodes( fine[ x ][ y ], fine[ x ][ y + 1 ] );
         }

      Int32 coarse[ 5 ][ 5 ];

      for( b = 0; b < 5; b++ )
         for( Int32 i = 0; i < 5; i++ )
            coarse[ i ][ b ] = findOrCreatePathNode( -1, SpKindHalfHeuristic,
                                                     Point2F( (float) ( i * 256 - 640 ), (float) ( b * 256 - 640 ) ) );

      for( Int32 y = 0; y < 5; y++ )
         for( Int32 x = 0; x < 5; x++ )
         {
            if( x > 0 )
               linkNavigationNodes( coarse[ x ][ y ], coarse[ x - 1 ][ y ] );
            if( x < 4 )
               linkNavigationNodes( coarse[ x ][ y ], coarse[ x + 1 ][ y ] );
            if( y > 0 )
               linkNavigationNodes( coarse[ x ][ y ], coarse[ x ][ y - 1 ] );
            if( y < 4 )
               linkNavigationNodes( coarse[ x ][ y ], coarse[ x ][ y + 1 ] );
         }

      for( a = 0x19; a < 0x23; a++ )
         updateNavGridNode( a );

      markGridRectInBitmask( Point2F( -24575.0f, -4096.0f ), Point2F( -8192.0f, 4096.0f ) );
   }
}


// Reads the block's 256 x 256 height map, splits every row and every column into monotone runs
// normalised to 0..1 (one gradient array per axis), sums the products into each cell's roughness,
// and stores 255 * product per height-map square into heightMap.
// As in the original, the first loop stores the height into heights[ (y << 8) + x ] where `y` is never
// assigned in this function, so the index is garbage unless that value happens to be 0.
//@WRITTEN 0x0048898c Navigation::createNavGridCells
void Navigation::createNavGridCells( GridBlock *block )
{
   Point2F grad[ 65536 ];
   GridBlock::Height heights[ 65536 ];
   Int32 y;

   for( Int32 r = 0; r < 256; r++ )
      for( Int32 x = 0; x < 256; x++ )
         heights[ ( y << 8 ) + x ] = *block->getHeight( 0, Point2I( x, r ) );

   for( y = 0; y < 256; y++ )
   {
      float prev = heights[ y * 256 + 255 ].height;
      float cur;
      bool rising = false;
      bool falling = false;
      Int32 start = 0;

      for( Int32 x = 0; x < 256; x++ )
      {
         grad[ y * 256 + x ].x = 0;

         float next;
         if( x == 255 )
            next = heights[ y * 256 ].height;
         else
            next = heights[ y * 256 + x + 1 ].height;

         cur = heights[ y * 256 + x ].height;

         if( !rising && !falling )
         {
            if( prev > cur )
            {
               falling = true;
               rising = false;
            }
            else if( prev < cur )
            {
               falling = false;
               rising = true;
            }
         }

         if( rising && ( next < cur || x == 255 ) )
         {
            for( Int32 k = start; k <= x; k++ )
               grad[ y * 256 + k ].x = ( heights[ y * 256 + k ].height - prev ) / ( cur - prev );

            rising = false;
            falling = true;
            start = x + 1;
            prev = cur;
         }
         else if( falling && ( next > cur || x == 255 ) )
         {
            for( Int32 k = start; k <= x; k++ )
               grad[ y * 256 + k ].x = ( heights[ y * 256 + k ].height - cur ) / ( prev - cur );

            rising = true;
            falling = false;
            start = x + 1;
            prev = cur;
         }
      }
   }

   for( Int32 x = 0; x < 256; x++ )
   {
      float prev = heights[ 255 * 256 + x ].height;
      float cur;
      bool rising = false;
      bool falling = false;
      Int32 start = 0;

      for( Int32 row = 0; row < 256; row++ )
      {
         grad[ row * 256 + x ].y = 0;

         float next;
         if( row == 255 )
            next = heights[ x ].height;
         else
            next = heights[ ( row + 1 ) * 256 + x ].height;

         cur = heights[ row * 256 + x ].height;

         if( !rising && !falling )
         {
            if( prev > cur )
            {
               falling = true;
               rising = false;
            }
            else if( prev < cur )
            {
               falling = false;
               rising = true;
            }
         }

         if( rising && ( next < cur || row == 255 ) )
         {
            for( Int32 k = start; k <= row; k++ )
               grad[ k * 256 + x ].y = ( heights[ k * 256 + x ].height - prev ) / ( cur - prev );

            rising = false;
            falling = true;
            start = row + 1;
            prev = cur;
         }
         else if( falling && ( next > cur || row == 255 ) )
         {
            for( Int32 k = start; k <= row; k++ )
               grad[ k * 256 + x ].y = ( heights[ k * 256 + x ].height - cur ) / ( prev - cur );

            rising = true;
            falling = false;
            start = row + 1;
            prev = cur;
         }
      }
   }

   for( Int32 i = 0; i < 0x1000; i++ )
      cells[ i ].roughness = 0;

   for( y = 0; y < 256; y++ )
      for( Int32 col = 0; col < 256; col++ )
      {
         Int32 k = ( y >> 2 ) * CellWrap + ( col >> 2 );

         cells[ k ].roughness += grad[ y * 256 + col ].y * grad[ y * 256 + col ].x * 0.0625f;
      }

   for( Int32 n = 0; n < 0x10000; n++ )
   {
      float product = grad[ n ].y * grad[ n ].x;

      heightMap[ 0 ][ n ] = (UInt8) ( 255.0f * product );
   }
}


// A 64 x 64 8-bit picture of the cell heights, rows flipped, 0x40 + (15 - level). Nothing in the
// image calls it.
//@WRITTEN 0x00488dd4 Navigation::buildHeightBitmap
GFXBitmap *Navigation::buildHeightBitmap()
{
   float lo = SS_NAV_FAR;
   float hi = -lo;

   for( Int32 i = 0; i < 0x1000; i++ )
   {
      float v = cells[ i ].height;

      lo = ( lo < v ) ? lo : v;
      hi = ( hi > v ) ? hi : v;
   }

   GFXBitmap *bm = GFXBitmap::create( 0x40, 0x40, 8 );
   float scale = 1.0f / ( hi - lo );
   Int32 k = 0;

   for( Int32 y = 0x3f; y >= 0; y-- )
      for( Int32 x = 0; x < 0x40; x++ )
      {
         float n = ( cells[ k++ ].height - lo ) * scale;

         bm->pBits[ y * 0x40 + x ] = (UInt8) ( 0xf - (UInt8) ( 15.0f * n ) + 0x40 );
      }

   bm->pPalette = 0;
   return bm;
}


// The same picture over the cell roughness values. Nothing in the image calls it.
//@WRITTEN 0x00488ed8 Navigation::buildRoughnessBitmap
GFXBitmap *Navigation::buildRoughnessBitmap()
{
   float lo = SS_NAV_FAR;
   float hi = -lo;

   for( Int32 i = 0; i < 0x1000; i++ )
   {
      float v = cells[ i ].roughness;

      lo = ( lo < v ) ? lo : v;
      hi = ( hi > v ) ? hi : v;
   }

   GFXBitmap *bm = GFXBitmap::create( 0x40, 0x40, 8 );
   float scale = 1.0f / ( hi - lo );
   Int32 k = 0;

   for( Int32 y = 0x3f; y >= 0; y-- )
      for( Int32 x = 0; x < 0x40; x++ )
      {
         float n = ( cells[ k++ ].roughness - lo ) * scale;

         bm->pBits[ y * 0x40 + x ] = (UInt8) ( 0xf - (UInt8) ( 15.0f * n ) + 0x40 );
      }

   bm->pPalette = 0;
   return bm;
}
