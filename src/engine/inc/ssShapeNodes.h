#ifndef _SSSHAPENODES_H_
#define _SSSHAPENODES_H_

#include <tVector.h>
#include <ssVehicleDefClasses.h>
#include <ssDamage.h>

namespace TS { class Shape; }

//
// The shape-node runtime.
//
// Free of the owning object, as ssLoadout.cpp is free of the vehicle instance: the arrays and
// counts are passed in.  That is what makes it testable now rather than after the owner exists.
//


// first non--1 face material among objects attached to node, or -1.
Int32 shapeNodeFirstMaterialIndex( const TS::Shape *shape, Int32 node );

//---------------------------------------------------------------------------------------------
// M4's substrate leaves -- the four functions the damage chain needed that this tree did not have.
//
// None of the six functions in the chain contains a single indirect call, so the static closure is
// the whole closure -- which is why a list this short can be trusted.
//---------------------------------------------------------------------------------------------



// Writes three floats and returns the destination.  The switch is on the mount's
// descriptor->restAngleKind (read unconditionally, as in the original), and the three non-default arms are
// exact multiples of pi.
class SSMount;
class EulerF;



//---------------------------------------------------------------------------------------------
// The damage region tables.
//---------------------------------------------------------------------------------------------
enum { SS_DAMAGE_NAME_WIDTH = 32, SS_DAMAGE_NAME_TABLE_ROWS = 55 };
extern char g_ssDamageRegionNames[ SS_DAMAGE_NAME_TABLE_ROWS ][ SS_DAMAGE_NAME_WIDTH ];

enum SSChassisRegionWindow
{
   SS_HERC_REGION_FIRST = 0,    SS_HERC_REGION_LAST = 12,
   SS_TANK_REGION_FIRST = 13,   SS_TANK_REGION_LAST = 35,
   SS_FLYER_REGION_FIRST = 36,  SS_FLYER_REGION_LAST = 50,
   SS_HERC_EXCLUDED_DETAIL_COUNT = 2,
   SS_TANK_EXCLUDED_DETAIL_COUNT = 1,
   SS_FLYER_EXCLUDED_DETAIL_COUNT = 1
};


// Resolve a node name to an index, or -1.  The original lookup is findNode; binding it
// to TS::Shape::findNode is exact, since that scans 10-byte records whose first Int16 is the name
// index and TS::Shape::Node is five Int16 with fName first.
typedef Int32 ( *SSNodeLookup )( void *ctx, const char *name );


// The two containers filled here, at obj->[0x180] and obj->[0x184].
class SSDamageRegionTables
{
public:
   Vector<Vector<int> *> regions;    // [0x180] -- one positional list per damage region
   Vector<Vector<int> *> aux;        // [0x184] -- dense groups of Aux_<letter><digit>
   Int32                   firstRegion;  // [0x660]
   Int32                   regionCount;  // [0x664]

   SSDamageRegionTables() : regions( 5 ), aux( 5 ), firstRegion( 0 ), regionCount( 0 ) {}
};


//---------------------------------------------------------------------------------------------
// resizeNodeArrayForShape is Vehicle::resizeNodeArrayForShape (inc/ssVehicleClass.h): it sizes the
// vehicle's mount-point slot Vector to the definition's mount-point count and installs the default component codes.

#endif
