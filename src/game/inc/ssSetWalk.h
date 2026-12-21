#ifndef _SSSETWALK_H_
#define _SSSETWALK_H_

#include <simBase.h>

// A walk over one set's own members (not its subsets: that is SimSetIterator, which is called).
// Its dereference yields 0 at end().  Original only as inline code, in HercPlugin::consoleCallback,
// ESBasePlugin::consoleCallback and the reorder routine: the object keeps a copy of the set and the
// iterator, and ++ evaluates the dereference again.  The name is ours; neither Tribes nor this
// engine has such a class.
class SSSetWalk
{
   SimSet           *set;
   SimSet::iterator  it;

  public:
   SSSetWalk( SimSet *in_set ) { set = in_set; it = in_set->begin(); }
   SimObject *operator*()      { return ( it == set->end() ) ? 0 : *it; }
   SimObject *operator++()     { return ( set->end() == ++it ) ? 0 : *it; }
};

#endif
