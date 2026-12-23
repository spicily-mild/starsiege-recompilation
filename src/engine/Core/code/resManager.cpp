//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------

#include <base.h>
#include <streams.h>
#include <stdlib.h>
#include <stdio.h>
#include "ResManager.h"
#include "coreRes.h"
#include <string.h>
#include <console.h>   // stable build
#line 17

extern int gfxResTypes;
int forcelink = gfxResTypes;

ResourceManager* ResourceManager::sm_pManager = NULL;
static char sgCurExeDir[1024];
static int sgCurExeDirStrLen;

ResourceType *ResourceType::typeList = NULL;
ResourceType *ResourceType::find(DWORD type)
{
   for(ResourceType *walk = typeList; walk; walk = walk->nextType)
      if(type == walk->type)
         return walk;
   return NULL;
}

//------------------------------------------------------------------------------
ResourceObject::ResourceObject() 
{
   next = prev = 0;
   timeout   = GetTickCount();
   lockCount = 0;
   resource  = NULL;
}

void ResourceObject::construct(StreamIO *stream, int size)
{
   // Stable build: a resource object without a type (unknown file extension) used to call through a NULL type and
   // crash; return with resource still NULL (destruct() already tolerates this).  Same guard as memstar's
   // resourceObjectConstruct (ExeFixes.cpp:1527), which tests the type pointer (1.004 0x57205c in fn 0x572050).
#line 45
   AssertFatal(type, "ResourceObject::construct: NULL resource object type.");
   if(!type)
      return;
#line 46
   AssertFatal(!resource, "ResourceObject::construct: NON-NULL resource data pointer.");
   resource = type->construct( stream, size );
}

void ResourceObject::destruct()
{
   if(!type)
      return;

   // If the resource was not loaded because of an error, the resource
   // pointer will be NULL
   if (resource) {
      type->destruct( resource );
      resource = NULL;   
   }
}

// stable build (same leak in retail 1.000 setSearchPath 0x560E6C / freeResource 0x5616E0):
// lock() of a loose disk file (File flag) reads it into a new[] buffer and hands out that pointer with no count, and
// SoundBuffer::load (soundFXBuffer.cpp:583-609: waveData, format) keeps it for the life of the sound buffer.
// setSearchPath turns every File object into Added; one whose file is not found again was freed through freeResource,
// which deletes the buffer only for File objects, so the buffer was lost, and a new buffer was read when the file came
// back into the path. Freeing it there instead would leave a holder with a freed pointer. Such an object (Added, with a
// lock buffer; freeResource, from setSearchPath or purge) is now kept here, out of the resource list and the dictionary (no
// lookup or file listing sees it), and searchPath takes it back when the same file (same path, name, directory, size and
// bytes: lockOrphanSame) is found again, as a
// File object that stayed in the path keeps its buffer. So a buffer is read once per file, not once per path change.
// The objects are freed with their manager. Chained by nextEntry (unused outside the dictionary).
static ResourceObject *s_lockOrphans = NULL;
#line 62

//------------------------------------------------------------------------------
DWORD ResourceType::typeof( const char *name )
{
   DWORD type = INVALID_ID;

   char *d = (char*)&type;
   const char *s = strrchr( name, '.' );
   if(s++) 
   {
      int l = 0;
      while(*s && l < 4)
      {
         *d++ = (char)tolower(*s++);
         l++;
      }
   }
   return (type);
}

//------------------------------------------------------------------------------
//------------------------------------------------------------------------------

ResourceManager::ResourceManager()
{
   writeablePath[0] = 0;
   outsideSearchEnable = true;
   volumeList = NULL;
   resourceList.nextResource = NULL;
   resourceList.next = resourceList.prev = NULL;
   timeoutList.nextResource = NULL;
   timeoutList.next = timeoutList.prev = NULL;
   sgCurExeDir[0] = '\0';
   GetCurrentDirectory(1024, sgCurExeDir);
   sgCurExeDirStrLen = strlen(sgCurExeDir);
}

//------------------------------------------------------------------------------
ResourceManager::~ResourceManager()
{
   purge(true);
   // volume list should be gone.

   for(ResourceObject *walk = resourceList.nextResource; walk; walk = walk->nextResource)
      walk->destruct();
   
   while(resourceList.nextResource)
      freeResource(resourceList.nextResource);

   // stable build: this manager's kept lock buffers go with it
   for(ResourceObject **ow = &s_lockOrphans; *ow; )
   {
      ResourceObject *o = *ow;
      if(o->rm != this)
      {
         ow = &o->nextEntry;
         continue;
      }
      *ow = o->nextEntry;
      delete[] o->lockedData;
      delete o;
   }
#line 110
}

//------------------------------------------------------------------------------
//@WRITTEN 0x0056f00c ResourceManager::setOutsideSearch
void ResourceManager::setOutsideSearch(bool enable)
{
   outsideSearchEnable = enable;
}

bool ResourceManager::isValidWriteFileName(const char *fn)
{
   if(!writeablePath[0])
      return true;

   // first find the path to this file
   static char buf[1024];
   strncpy(buf, fn, 1023);
   for(int i = 0; buf[i]; ++i)
      if(buf[i] == '/')
         buf[i] = '\\';
   buf[1023] = 0;
   
   char *divider = strrchr(buf, '\\');
   char *path;
   if(!divider)
   {
      path = ".";
   }
   else
   {
      path = buf;
      *divider = 0;
      
      // if the path isn't relative, make it so
      if (!strnicmp(path, sgCurExeDir, sgCurExeDirStrLen))
      {
         path = &path[sgCurExeDirStrLen];
         if (*path == '\\')
            path++;
         if (*path == '\0')
            path = ".";   
      }
   }
 
   // now loop through the writeable path.
   char *start = writeablePath;
   int pathLen = strlen(path);
   while(start && *start)
   {
      if (!strnicmp(start, path, pathLen))
      {
         if (start[pathLen] == ';' || start[pathLen] == '\0')
         {
            // because path must match one of the 
            // specified paths exactly
            return true;
         }
      }
      start = strchr(start, ';');
      if (start)
         start++;
   }
   return false;
}

void ResourceManager::setWriteablePath(const char *path)
{
   strcpy(writeablePath, path);
}

//------------------------------------------------------------------------------
static const char *buildPath(StringTableEntry path, StringTableEntry file)
{
   static char buf[1024];
   if(path)
      sprintf(buf, "%s\\%s", path, file);
   else
      strcpy(buf, file);
   return buf;
}

//------------------------------------------------------------------------------
static void getPaths(const char *fullPath, StringTableEntry &path, StringTableEntry &fileName)
{
   static char buf[1024];
   char *ptr = (char *) strrchr(fullPath, '\\');
   if(!ptr)
   {
      path = NULL;
      fileName = stringTable.insert(fullPath);
   }
   else
   {
      int len = ptr - fullPath;
      strncpy(buf, fullPath, len);
      buf[len] = 0;
      fileName = stringTable.insert(ptr + 1);
      path = stringTable.insert(buf);
   }
}

//------------------------------------------------------------------------------
// The (name, path) refcount walk,
// the exact dictionary lookup, the two refusals (not found; typed or not a plain File), the
// VolumeEntry fill and the per-item registration loop over VolumeRStream::openVolume's directory.
// Nothing else: the original routine has no diagnostics, does not test openVolume's result or the
// item count, and has no second volume-format path.  The " VOL" archives (every *.ted.vol and
// Terrain/*.Sim.vol) are indexed by VolumeRStream::openVolume itself, which accepts both " VOL" and "PVOL".
//@WRITTEN 0x0056f1f8 ResourceManager::addVolume
bool ResourceManager::addVolume(const char *volumeName)
{
   StringTableEntry path, fileName;
   getPaths(volumeName, path, fileName);
   for(VolumeEntry *walk = volumeList; walk;walk = walk->nextVolume)
   {
      if(walk->name == fileName && walk->path == path)
      {
         walk->volRefCount++;
         return true;
      }
   }
   ResourceObject *volObject = dictionary.find(path, fileName);
   if(!volObject)
      return false; // not in current search path
   if(volObject->type || volObject->flags != ResourceObject::File)
      return false; // a typed resource is not a volume

   VolumeEntry *newVol = new VolumeEntry;
   newVol->nextVolume = volumeList;
   volumeList = newVol;

   newVol->volRefCount = 1;
   newVol->fileSize = volObject->fileSize;
   newVol->name = fileName;
   newVol->path = path;
   newVol->filePath = volObject->filePath;
   newVol->hFile = INVALID_HANDLE_VALUE;
   newVol->baseAddr = NULL;

   // now open the volume and add all its resources to the dictionary
   VolumeRStream vrs;
   if(!vrs.openVolume(buildPath(newVol->filePath, newVol->name)))
      Console->printf("%s is damaged or no volume", newVol->name);   // stable build
#line 252

   VolumeStream::VolumeItemVector::iterator i;
   for(i = vrs.volumeItems.begin(); i != vrs.volumeItems.end(); i++)
   {
      if(!i->string)
         continue;
      StringTableEntry rpath, rfile;
      getPaths(i->string, rpath, rfile);

      ResourceObject *ro = createResource(rpath, rfile, newVol->filePath, newVol->name);
      // just force in these flags: any existing resource object
      // will be mapped newly into this volume
      // which is ok.

      if(i->compressType == STRM_COMPRESS_RLE)
         ro->flags = ResourceObject::VolumeBlock | ResourceObject::RLECompressed;
      else if(i->compressType == STRM_COMPRESS_LZH)
         ro->flags = ResourceObject::VolumeBlock | ResourceObject::LZHCompressed;
      else
         ro->flags = ResourceObject::VolumeBlock;

      ro->volume = newVol;
      ro->fileSize = i->size;
      ro->fileOffset = sizeof(BlockStream::Header) + i->blockOffset;
      dictionary.pushBehind(ro, ResourceObject::File);
   }
   vrs.closeVolume();
   return true;
}

//------------------------------------------------------------------------------
void ResourceManager::removeVolume(const char *volumeName)
{
   StringTableEntry vpath, vfile;
   getPaths(volumeName, vpath, vfile);

   VolumeEntry **walk;
   for(walk = &volumeList; *walk;walk = &((*walk)->nextVolume))
   {
      if((*walk)->name == vfile && (*walk)->path == vpath)
         break;
   }
   VolumeEntry *temp = *walk;
   if(!temp)
      return;
   if(!--temp->volRefCount) {
      if(temp->baseAddr)
      {
         UnmapViewOfFile(temp->baseAddr);
         CloseHandle(temp->hFileMap);
         CloseHandle(temp->hFile);
      }
      *walk = temp->nextVolume;

      // loop through all the resources, removing ones that
      // were owned by this volume and detaching ones that are loaded

      ResourceObject *rwalk = resourceList.nextResource;
      ResourceObject *rtemp;

      while(rwalk != NULL) {
         if(rwalk->volume == temp) {
            if(rwalk->resource) {
               rwalk->volume = NULL;
               rwalk->flags = ResourceObject::Added;
               // review note (d): lockedData points into the view unmapped above; a later lock() would return it
               rwalk->lockedData = NULL;
               // stable build: the detached object goes behind, not the next one (NULL after the last)
#line 317
               dictionary.pushBehind(rwalk, ResourceObject::File | ResourceObject::VolumeBlock);
#line 317
               rwalk = rwalk->nextResource;
#line 319
            }
            else {
               rtemp = rwalk;
               rwalk = rwalk->nextResource;
               rtemp->unlink();
               dictionary.remove(rtemp);
               freeResource(rtemp);
            }
         }
         else {
            rwalk = rwalk->nextResource;
         }
      }
      delete temp;
   }
}

//------------------------------------------------------------------------------
// stable build: true when the file of a kept object (s_lockOrphans) holds the same bytes as its lock
// buffer (fileSize bytes long: searchPath does not change fileSize while lockedData is set).
static bool lockOrphanSame(ResourceObject *o)
{
   HANDLE h = CreateFile(buildPath(o->filePath, o->fileName), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, NULL);
   if(h == INVALID_HANDLE_VALUE)
      return false;
   bool same = false;
   DWORD size = GetFileSize(h, NULL);
   if(o->fileSize >= 0 && size == (DWORD)o->fileSize)
   {
      BYTE *b = new BYTE[size + 1];
      DWORD got = 0;
      if(ReadFile(h, b, size, &got, NULL) && got == size && memcmp(b, o->lockedData, size) == 0)
         same = true;
      delete[] b;
   }
   CloseHandle(h);
   return same;
#line 334
}

//------------------------------------------------------------------------------
void ResourceManager::searchPath(const char* basePath, char curPath[])
{
   char buf[1024];
   if(curPath[0])
      sprintf(buf, "%s\\%s\\*", basePath, curPath);
   else
      sprintf(buf, "%s\\*", basePath);
   
   int curPathLen = strlen(curPath);
   WIN32_FIND_DATA findData;

   HANDLE hFind = FindFirstFile( buf, &findData );
   while(hFind != INVALID_HANDLE_VALUE)
   {
      if(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
      {
         // recursively search directories.
         if(findData.cFileName[0] != '.')
         {
            if(curPath[0])
               strcat(curPath, "\\");
            strcat(curPath, findData.cFileName);
            searchPath(basePath, curPath);
            curPath[curPathLen] = 0;
         }
      }
      else
      {
         // it's a file!
         StringTableEntry filePath, virtPath, fileName;

         if(curPath[0])
         {
            sprintf(buf, "%s\\%s", basePath, curPath);
            filePath = stringTable.insert(buf);
            virtPath = stringTable.insert(curPath);
         }
         else
         {
            filePath = stringTable.insert(basePath);
            virtPath = NULL;
         }
         fileName = stringTable.insert(findData.cFileName);
         ResourceObject *ro = NULL;
         // stable build: the same file back in the path takes its kept object and lock buffer back
         // (see s_lockOrphans) only when its bytes on disk are the buffer's; a file changed meanwhile gets a new object and
         // is read again, as in retail (review: delete a vehicle file, save another of the same size and name).
         if(s_lockOrphans && !dictionary.find(virtPath, fileName, filePath, fileName))
         {
            for(ResourceObject **ow = &s_lockOrphans; *ow; ow = &(*ow)->nextEntry)
            {
               ResourceObject *o = *ow;
               if(o->rm == this && o->path == virtPath && o->name == fileName && o->filePath == filePath &&
                  o->fileName == fileName && o->fileSize == (int)findData.nFileSizeLow && lockOrphanSame(o))
               {
                  *ow = o->nextEntry;
                  o->nextResource = resourceList.nextResource;
                  resourceList.nextResource = o;
                  o->prevResource = &resourceList;
                  if(o->nextResource)
                     o->nextResource->prevResource = o;
                  dictionary.insert(o, virtPath, fileName);
                  ro = o;
                  break;
               }
            }
         }
         if(!ro)
            ro = createResource(virtPath, fileName, filePath, fileName);
#line 381
         dictionary.pushBehind(ro, ResourceObject::File);

         ro->flags = ResourceObject::File;
         ro->fileOffset = 0;
         // stable build: a File object with a lock buffer keeps fileSize = the buffer's length (lock()
         // set it), so lockOrphanSame never reads past the buffer, and getSize matches the data lock() returns (retail
         // took the new disk size, and a caller copying getSize bytes from the old buffer read past it).
         if(!ro->lockedData)
            ro->fileSize = findData.nFileSizeLow;
#line 386
         ro->volume = NULL;
      }
      if(!FindNextFile(hFind, &findData))
      {
         FindClose(hFind);
         hFind = INVALID_HANDLE_VALUE;
      }
   }
}

//------------------------------------------------------------------------------
void ResourceManager::setSearchPath(const char *path)
{
   char buf[2048];
   char buf2[2048];
   strcpy(buf, path);
   char *walk = buf;
   char *temp;

   for(ResourceObject *pwalk = resourceList.nextResource; pwalk; pwalk = pwalk->nextResource)
   {
      // detach all the files.
      if(pwalk->flags & ResourceObject::File)
      {
         pwalk->flags = ResourceObject::Added;
         dictionary.pushBehind(pwalk, ResourceObject::File | ResourceObject::VolumeBlock);
      }
   }

   do {
      temp = strchr(walk, ';');
      if(temp)
         *temp++ = 0;
      buf2[0] = 0;
      // scan for: backslash at start, '.' and ':'
      // '.' is valid as the first character only.
      // walk must also have at least one character.

      if(*walk && (outsideSearchEnable || (walk[0] != '\\' && !strchr(walk+1, '.') && !strchr(walk, ':'))))
         searchPath(walk, buf2);
      walk = temp;
   } while(temp);

   ResourceObject *rwalk = resourceList.nextResource, *rtemp;

   // unlink all the added baddies that aren't loaded.
   while(rwalk != NULL)
   {
      if((rwalk->flags & ResourceObject::Added) && !rwalk->resource)
      {
         rwalk->unlink();
         dictionary.remove(rwalk);
         rtemp = rwalk->nextResource;
         freeResource(rwalk);   // stable build: keeps a lock buffer of a file gone from the path (s_lockOrphans)
         rwalk = rtemp;
      }
      else
         rwalk = rwalk->nextResource;
   }
}

//------------------------------------------------------------------------------

int ResourceManager::getSize(const char *fileName)
{
   ResourceObject *ro = find(fileName);
   if(!ro)
      return 0;
   else
      return ro->fileSize;
}

//------------------------------------------------------------------------------
const char* ResourceManager::getFullPath(const char* fileName, char *path)
{
   AssertFatal(fileName, "ResourceManager::getFullPath: fileName is NULL");
   AssertFatal(path, "ResourceManager::getFullPath: path is NULL");
   ResourceObject *obj = find(fileName);
   if(!obj)
      strcpy(path, fileName);
   else
      sprintf(path, "%s\\%s", obj->filePath, fileName);
   return path;
}   

//------------------------------------------------------------------------------
const char* ResourceManager::getPathOf(const char* fileName)
{
   AssertFatal(fileName, "ResourceManager::getFullPath: fileName is NULL");
   ResourceObject *obj = find(fileName);
   if(!obj)
      return NULL;
   else
      return obj->filePath;
}   

//------------------------------------------------------------------------------

void* ResourceManager::lock(const char *fileName)
{
   ResourceObject *obj = find(fileName);
   if(!obj)
      return NULL;
   if(!obj->lockedData)
   {
      if(obj->flags & ResourceObject::VolumeBlock)
      {
         VolumeEntry *v = obj->volume;
         if(!v->baseAddr)
         {
            v->hFile = CreateFile(buildPath(v->filePath, v->name),  GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            if(v->hFile == INVALID_HANDLE_VALUE)
               return NULL;
            // Stable build: remember the mapped size (the mapping covers the whole file, size from GetFileSize once
            // at map time) so lock() can refuse a block that lies past the end of the view.
            DWORD mapSize = GetFileSize(v->hFile, NULL);
            v->fileSize = (int)mapSize;
            v->hFileMap = CreateFileMapping(v->hFile, NULL, PAGE_READONLY, 0, mapSize, NULL);
            // Stable build: CreateFileMapping returns NULL (not INVALID_HANDLE_VALUE) on failure, and a failed
            // MapViewOfFile left baseAddr NULL so the caller got the bare file offset as a "pointer" and crashed
            // reading it (memstar resourceLockCheck, ExeFixes.cpp:1588; 1.004 0x5c3283 in SoundBuffer::openWav's
            // twin).  Abort the lock instead; a plain NULL test, no __try probe.
            if(v->hFileMap == NULL || v->hFileMap == INVALID_HANDLE_VALUE)
#line 501
            {
               CloseHandle(v->hFile);
               v->hFile = INVALID_HANDLE_VALUE;
               v->hFileMap = NULL;
               return NULL;
#line 504
            }
            v->baseAddr = (BYTE *) MapViewOfFile(v->hFileMap, FILE_MAP_READ, 0,0,0);
            if(!v->baseAddr)
            {
               CloseHandle(v->hFileMap);
               CloseHandle(v->hFile);
               v->hFileMap = NULL;
               v->hFile = INVALID_HANDLE_VALUE;
               return NULL;
            }
         }
         // Stable build: a block whose offset+size lies past the mapped view (truncated volume, bad directory) would
         // hand the caller a pointer into unmapped memory; fail the lock like a failed mapping does (NULL).  The
         // view and handles stay as they are, other blocks of the volume are still valid.
         const bool packed = (obj->flags & (ResourceObject::RLECompressed | ResourceObject::LZHCompressed)) != 0;
         if(obj->fileOffset < 0 || obj->fileSize < 0 ||
            (!packed && (unsigned)obj->fileOffset + (unsigned)obj->fileSize > (unsigned)v->fileSize))
            return NULL;
         // review note (c): for an RLE/LZH block obj->fileSize is the LOGICAL (the test above skips packed blocks) (uncompressed) size, which says nothing
         // about where the stored block ends.  Bound every block by its on-disk size: the block header 8 bytes before
         // the data holds it.  The test is permissive by design (header start + stored size, so it accepts the size
         // counting the header or not); it only refuses a block that runs past the view.
         if(packed)
         {
            const int hdr = (int)sizeof(BlockStream::Header);
            if(obj->fileOffset < hdr || obj->fileOffset > v->fileSize)
               return NULL;
            BlockStream::Header bh;
            memcpy(&bh, v->baseAddr + obj->fileOffset - hdr, sizeof(bh));
            if(bh.size < 0 || (unsigned)(obj->fileOffset - hdr) + (unsigned)bh.size > (unsigned)v->fileSize)
               return NULL;
#line 506
         }
         obj->lockedData = (void *) (v->baseAddr + obj->fileOffset);
      }
      else if(obj->flags & ResourceObject::File)
      {
         FileRStream sio(buildPath(obj->filePath, obj->fileName));
         obj->fileSize = sio.getSize();
         BYTE *ret = new BYTE[obj->fileSize];
         sio.read(sio.getSize(), ret);
         obj->lockedData = (void *) ret;
      }
   }
   return obj->lockedData;
}

//------------------------------------------------------------------------------
void ResourceManager::unlock(ResourceObject *obj, int msDelay)
{
   if (!obj) return;
   AssertFatal(obj->lockCount > 0, "ResourceManager::unlock: lock count is zero.");
   //set the timeout to the max requested 
   if (--obj->lockCount == 0)
   {
      // Stable build: an object without a type (unknown extension) has no ResourceType to ask; use RES_DEFAULT_TIMEOUT
      // (5 minutes, resManager.h, the value every ResourceType starts with) instead of reading through the NULL type.
      msDelay = msDelay ? msDelay : (obj->type ? obj->type->getTimeoutDelay() : RES_DEFAULT_TIMEOUT);
#line 530
      obj->timeout = max(obj->timeout, (int)GetTickCount()+msDelay );   
      obj->linkAfter(&timeoutList);
   }
}

//------------------------------------------------------------------------------
// gets the crc of the file, ignores the stream type
bool ResourceManager::getCrc(const char * fileName, UInt32 & crcVal, const UInt32 crcInitialVal )
{
   ResourceObject * obj = find(fileName);
   if(!obj) 
      return(false);

   // check if in a volume
   if(obj->flags & (ResourceObject::VolumeBlock | ResourceObject::File))
   {
      FileRStream sio(buildPath(obj->filePath, obj->fileName));

      // read in the info         
      sio.setPosition(obj->fileOffset);
      BYTE * data = new BYTE[obj->fileSize];
      sio.read(obj->fileSize, data);
      
      // get the crc value
      crcVal = CRC::calculate(data, obj->fileSize, crcInitialVal);
      
      delete [] data;
         
      return(true);
   }
   
   return(false);
}

//------------------------------------------------------------------------------

ResourceObject* ResourceManager::load(const char *fileName, bool block)
{
   block;
   ResourceObject *obj = find(fileName);
   if(!obj)
      return NULL;
   
   obj->lockCount++;
   obj->unlink(); // remove from timeout list
   if(!obj->resource)
   {
      // Stable build: a typeless object can never be constructed; construct() now returns with resource NULL, which
      // handed the caller a locked object whose every unlock/purge touched the NULL type.  Fail the load instead
      // (Resource<T> accepts a NULL object).  construct()'s own guard stays as a second line of defence.
      if(!obj->type)
      {
         obj->lockCount--;
         return NULL;
      }
#line 577
      if(obj->flags & (ResourceObject::File | ResourceObject::VolumeBlock))
      {
         FileRStream sio(buildPath(obj->filePath, obj->fileName));
         // stable build: the load reads the file's size on disk as retail did; only the
         // object's fileSize stays the lock buffer's length while it has one (see searchPath)
         int loadSize = obj->fileSize;
#line 580
         if(obj->flags & ResourceObject::File)
         {
            loadSize = sio.getSize();
            if(!obj->lockedData)
               obj->fileSize = loadSize;
         }
#line 582

         sio.setPosition(obj->fileOffset);
         if(obj->flags & ResourceObject::RLECompressed)
         {
            RLERStream strm(sio);
            obj->construct( &strm, loadSize );
         }
         else if(obj->flags & ResourceObject::LZHCompressed)
         {
            LZHRStream strm(sio);
            obj->construct( &strm, loadSize );
         }
         else
            obj->construct( &sio, loadSize );
         return obj;
      }
      else
      {
         obj->lockCount--;
         return NULL;
      }
   }
   return obj;
}


//------------------------------------------------------------------------------
ResourceObject* ResourceManager::find(const char *fileName)
{
   if(!fileName)
      return NULL;
   StringTableEntry path, file;
   getPaths(fileName, path, file);
   return dictionary.find(path, file);
}


//------------------------------------------------------------------------------
// Add resource constructed outside the manager

bool ResourceManager::add(DWORD resType, const char* name, void *resource,
   bool extraLock)
{
   resType;
   StringTableEntry path, file;
   getPaths(name, path, file);

   ResourceObject* obj = dictionary.find(path, file);
   if (obj && obj->resource)
      // Resource already exists?
      return false;

   if (!obj)
   {
      obj = createResource(path, file, NULL, NULL);
      if(!obj->type)
      {
         freeResource(obj);
         return false;
      }
   }
   // review note (e): an existing dictionary entry without a type (unknown extension) would adopt the resource,
   // but ResourceObject::destruct() returns early without a type, so purge never freed it: refuse it, as for a new
   // typeless entry above (the caller keeps ownership of its resource).
   else if(!obj->type)
      return false;
#line 643
   dictionary.pushBehind(obj, ResourceObject::File | ResourceObject::VolumeBlock);
   obj->resource = resource;
   obj->lockCount = extraLock ? 2 : 1;
   unlock(obj);
   return true;
}

//------------------------------------------------------------------------------

// Walks the timeout list ONCE: there is no outer do/while(found) re-scan, so
// an object relinked behind the cursor while freeing is not revisited in this call.
//@WRITTEN 0x0056fc2c ResourceManager::purge
void ResourceManager::purge( bool force )
{
   int time = GetTickCount();
   ResourceObject *obj = timeoutList.getNext();
   while(obj)
   {
      ResourceObject *temp = obj;
      obj = obj->next;
      if(force || temp->timeout < time)
      {
         temp->unlink();
         temp->destruct();
         if(temp->flags & ResourceObject::Added)
            freeResource(temp);
      }
   }
}

//------------------------------------------------------------------------------

void ResourceManager::purge( ResourceObject *obj )
{
   AssertFatal(obj->lockCount == 0, "ResourceManager::purge: handle lock count is not ZERO.")
   obj->unlink();
   obj->destruct();   
}   

//------------------------------------------------------------------------------
ResourceObject* ResourceManager::findMatch(const char *expression, const char ** fn, ResourceObject *start)
{
   if(!start)
      start = resourceList.nextResource;
   else
      start = start->nextResource;
   while(start)
   {
      const char *fname = buildPath(start->path, start->name);
      if(FindMatch::isMatch(expression, fname, false))
      {
         *fn = fname;
         return start;
      }
      start = start->nextResource;
   }
   return NULL;
}

int ResourceManager::findMatches( FindMatch *pFM )
{
   static char buffer[16384];
   int bufl = 0;
   ResourceObject *walk;
   for(walk = resourceList.nextResource; walk && !pFM->isFull(); walk = walk->nextResource)
   {
      const char *fpath = buildPath(walk->path, walk->name);
      if(bufl + strlen(fpath) >= 16380)
         return pFM->numMatches();
      strcpy(buffer + bufl, fpath);
      if(pFM->findMatch(buffer + bufl))
         bufl += strlen(fpath) + 1;
   }
   return ( pFM->numMatches() );
}

//------------------------------------------------------------------------------
bool ResourceManager::findFile(const char *name)
{
   return (bool) find(name);
}

//------------------------------------------------------------------------------
ResourceObject *ResourceManager::createResource(StringTableEntry path, StringTableEntry file, StringTableEntry filePath, StringTableEntry fileName)
{
   ResourceObject *newRO = dictionary.find(path, file, filePath, fileName);
   if(newRO)
      return newRO;
      
   newRO = new ResourceObject;
   newRO->path = path;
   newRO->name = file;
   newRO->type = ResourceType::find(ResourceType::typeof(newRO->name));
   newRO->lockCount = 0;
   newRO->resource = NULL;
   newRO->lockedData = NULL;
   newRO->flags = ResourceObject::Added;
   newRO->next = newRO->prev = NULL;
   newRO->nextResource = resourceList.nextResource;
   resourceList.nextResource = newRO;
   newRO->prevResource = &resourceList;
   if(newRO->nextResource)
      newRO->nextResource->prevResource = newRO;
   dictionary.insert(newRO, path, file);
   newRO->fileSize = newRO->fileOffset = 0;
   newRO->filePath = filePath;
   newRO->fileName = fileName;
   newRO->timeout = GetTickCount();
   newRO->rm = this;
   newRO->volume = NULL;

   return newRO;
}

//------------------------------------------------------------------------------
void ResourceManager::freeResource(ResourceObject *ro)
{
   ro->destruct();
   ro->unlink();
   if((ro->flags & ResourceObject::Added) && ro->lockedData)
   {
      // stable build (review: here, not only in setSearchPath, so purge() of such an object is
      // covered too): an Added object with a lock buffer is a former File object (setSearchPath turned it Added; removeVolume
      // clears lockedData of the objects it turns Added, createResource and add start with none). Its buffer may still be
      // held (no lock count), so the object is kept on s_lockOrphans instead of losing the buffer as retail did.
      if(ro->prevResource)
         ro->prevResource->nextResource = ro->nextResource;
      if(ro->nextResource)
         ro->nextResource->prevResource = ro->prevResource;
      ro->prevResource = ro->nextResource = NULL;
      dictionary.remove(ro);
      ro->flags = 0;
      ro->nextEntry = s_lockOrphans;
      s_lockOrphans = ro;
      return;
   }
#line 762
   if((ro->flags & ResourceObject::File) && ro->lockedData)
      delete[] ro->lockedData;
   if(ro->prevResource)
      ro->prevResource->nextResource = ro->nextResource;
   if(ro->nextResource)
      ro->nextResource->prevResource = ro->prevResource;
   dictionary.remove(ro);
   delete ro;
}


static ResourceTypeRawData       _resDat(".dat");
static ResourceTypeStaticRawData _resSDt(".sdt");

//------------------------------------------------------------------------------
// simple crc function - generates lookup table on first call
UInt32 CRC::calculate(void * buffer, int len, UInt32 crcVal )
{
   static bool    tableValid = false;
   static UInt32  table[256];
   
   // check if need to generate the crc table
   if(!tableValid)
   {
      UInt32 val;
   
      for(int i = 0; i < 256; i++)
      {
         val = i;
         for(int j = 0; j < 8; j++)
         {
            if(val & 0x01)
               val = 0xedb88320 ^ (val >> 1);
            else
               val = val >> 1;
         }
         table[i] = val;
      }
      
      tableValid = true;
   }
   
   // now calculate the crc
   char * buf = (char*)buffer;
   for(int i = 0; i < len; i++)
      crcVal = table[(crcVal ^ buf[i]) & 0xff] ^ (crcVal >> 8);
   return(crcVal);
}
