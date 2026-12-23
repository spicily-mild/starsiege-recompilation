// ssVehicleDefInline.h -- the parts of ssVehicleDefClasses.h that name a template instance.
//
// bcc32 -Jg emits every member of a class template the moment the instance is named, even by a pointer or a typedef
// (borland-pitfalls 27).  VectorPtr< Vector<int> * > is 18 members, so it lives here and only a file that builds or
// walks the region tables includes this header.
#ifndef _SSVEHICLEDEFINLINE_H_
#define _SSVEHICLEDEFINLINE_H_

#include <ssVehicleDefClasses.h>

class SSRegionNodeIndexLists : public VectorPtr< Vector<int> * >
{
public:
};

#endif
