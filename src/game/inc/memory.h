//---------------------------------------------------------------------------

// $Workfile:   memory.h  $
// $Version$
// $Revission$
// $Date:   01 Nov 1994 14:28:26  $
// $Log:   N:\arena\code\base\vcs\memory.h_v  $
//	

//---------------------------------------------------------------------------

#ifndef _MEMORY_H_
#define _MEMORY_H_

#include <windows.h>
#include "types.h"

//---------------------------------------------------------------------------
// The original allocator is a cache-line bucket heap: the pool is carved
// into 32-byte lines, every block has a MemoryHeader out of a reserved header array, and free
// blocks sit on 25 power-of-two buckets.  Layout:
// headerBase, buckets, headerFreeList, numCommittedHeaders,
// numUsedHeaders, lock.

struct CacheLine;

struct MemoryHeader
{
   MemoryHeader *next;
   MemoryHeader *prev;
   CacheLine *ptr;
   int size; // in cache lines
   MemoryHeader *nextInBucket;
   MemoryHeader *prevInBucket;
   int flags;
   int pad;
};

struct CacheLine
{
   MemoryHeader *header;
   int fill[7];
};

//---------------------------------------------------------------------------

class Memory
{
	friend class MemoryIterator;

   enum {
      Allocated = 1,
      Array = 2,
      BucketCount = 25,
   };
   MemoryHeader *headerBase;
   MemoryHeader *buckets[BucketCount]; // max of 8-meg bucket

   MemoryHeader *headerFreeList;

   int            numCommittedHeaders;
   int            numUsedHeaders;
	CRITICAL_SECTION lock;
   static bool initialized;
public:
   void           bucketize(MemoryHeader *);
   void           removeFromBucket(MemoryHeader *);
   MemoryHeader*  newHeader();
   void           freeHeader(MemoryHeader *);
	void 				init();
	void*				alloc(int size, bool array);
	void* 			realloc(void* mem,int size);
	void				free(void *mem, bool array);
   void           allocChunk(DWORD size);

   bool           isValidPtr(void *ptr)
   {
      if (!initialized)
         return false;
      MemoryHeader *h = ((CacheLine *) (DWORD(ptr) - 4))->header;
      return h >= headerBase && h < headerBase + numUsedHeaders && (h->flags & Allocated);
   }
   bool           isValidHeader(const MemoryHeader *h)
   {
      return h >= headerBase && h < headerBase + numUsedHeaders;
   }
};

//---------------------------------------------------------------------------
// functions.

extern Memory	Malloc;


//---------------------------------------------------------------------------

class MemoryIterator
{
	Memory*			memory;
	MemoryHeader*	header;
   int            index;

public:
	MemoryIterator(Memory& m = Malloc) : memory(&m), index(0)
   {
      header = m.numUsedHeaders ? m.headerBase : 0;
   }

	MemoryHeader*	current() { return header; }
	MemoryHeader*	next()
   {
      if (++index >= memory->numUsedHeaders)
         return header = 0;
      return header = memory->headerBase + index;
   }
	MemoryHeader*	operator()() { return next(); }
};

#endif
