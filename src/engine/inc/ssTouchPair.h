#ifndef _SSTOUCHPAIR_H_
#define _SSTOUCHPAIR_H_

#include <types.h>

// One element of a touch list: the other object's id and its type word.  The Vehicle's list and the
// StaticShape's tracked-object list are the same Vector<Targeteur> instantiation in the original image
// (one ~Vector, one resize, called from both owners), so they share this one element type.
class Targeteur
{
public:
   Int32 id;      // SimObject id
   Int32 type;    // the object's type word

   Targeteur() {}
   Targeteur( Int32 _id, Int32 _type ) { id = _id; type = _type; }
};

#endif //_SSTOUCHPAIR_H_
