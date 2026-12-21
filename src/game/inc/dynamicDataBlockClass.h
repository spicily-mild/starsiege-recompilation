#ifndef _SS_DYNAMIC_DATA_BLOCK_CLASS_H_
#define _SS_DYNAMIC_DATA_BLOCK_CLASS_H_

#include <PERSIST.H>
#include <types.h>

// Shared class-schema nodes owned by DynamicDataPlugin's original global list
// at and referenced by campaign blocks' registeredClass field.
struct DynamicDataBlockClass
{
   const char *className;
   Int32 dbmClass;
   Int32 fieldTableSize;
   Persistent::AbstractTaggedClass::Field *fieldTable;
   DynamicDataBlockClass *nextClass;
};


#endif
