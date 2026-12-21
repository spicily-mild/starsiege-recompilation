//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------

#include <simTagDictionary.h>
#include "tagDictionary.h"

//------------------------------------------------------------------------------

// for backwards compatability
// The manager argument is ignored; the tag is passed to idToString with the global tag dictionary.
//@WRITTEN 0x0059fd00 SimTagDictionary::getString___qqrp10SimManageri
const char* SimTagDictionary::getString(SimManager *manager, int strId)
{
   manager;
   return tagDictionary.idToString(strId);
}

int SimTagDictionary::getDefine(SimManager *manager, const char *define)
{
   manager;
   const char *searchStr = stringTable.insert(define);
   return tagDictionary.defineToId(searchStr);
}   

//@WRITTEN 0x0059fd24 SimTagDictionary::getDefineString
const char* SimTagDictionary::getDefineString(SimManager *manager, int defId)
{
   manager;
   return tagDictionary.idToDefine(defId);
}   

//--------------------------------------
// prefered interface
// The tag is passed to idToString with the global tag dictionary.
//@WRITTEN 0x0059fd30 SimTagDictionary::getString___qqri
const char* SimTagDictionary::getString(int strId)
{
   return tagDictionary.idToString(strId);
}

int SimTagDictionary::getDefine(const char *define)
{
   const char *searchStr = stringTable.insert(define);
   return tagDictionary.defineToId(searchStr);
}   

const char* SimTagDictionary::getDefineString(int defId)
{
   return tagDictionary.idToDefine(defId);
}   
