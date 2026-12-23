#include "persist.h"
#include <filstrm.h>
#include "stringTable.h"
namespace Persistent
{
   //--------------------------------------------------------------------
   // AbstractClass:
   //--------------------------------------------------------------------

char * AbstractClass::convertClassName( char const *rawClassName,
                                                char *className )
{
   // check for class names that are too long
   // and convert to a standard (compiler independent)
   // class name:

#ifdef __clang__
   rawClassName = port_rtti_class_name( rawClassName );   // clang: Borland's name from the Itanium typeid name (plain names unchanged)
#line 17
   AssertFatal( strlen( rawClassName ) < AbstractClass::MaxNameSize,
      "class name too long for persistent class" );
   strcpy( className, rawClassName );
#else
   AssertFatal( strlen( rawClassName ) < AbstractClass::MaxNameSize,
      "class name too long for persistent class" );
   strcpy( className, rawClassName );
#endif
#line 21
   #ifdef _MSC_VER
   char *pos = strstr( className, "class " );
   if( pos )
      strcpy( pos, pos + 6 );
   #endif

   return className;
}

//--------------------------------------------------------------------
// AbstractTaggedClass:
//--------------------------------------------------------------------

AbstractTaggedClass * AbstractTaggedClass::head = 0;
AbstractTaggedClass * AbstractTaggedClass::fastTable[AbstractClass::FastTableSize];

Vector<AbstractTaggedClass::Field> fieldList;

void Base::addField(const char *fieldName, int type, int offset, int count)
{
   AbstractTaggedClass::Field f;
   f.fieldName = stringTable.insert(fieldName);
   f.type = type;
   f.offset = offset;
   f.elementCount = count;
   fieldList.push_back(f);
}

void AbstractTaggedClass::initPersistFields()
{
   AbstractTaggedClass *walk = head;
   while(walk)
   {
      fieldList.setSize(0);
      walk->initFields();
      if(fieldList.size())
      {
         walk->fields = new Field[fieldList.size()];
         walk->numFields = fieldList.size();
         int i;
         for(i = 0; i < walk->numFields;i++)
            walk->fields[i] = fieldList[i];
      }
      walk = walk->next;
   }
}

void AbstractTaggedClass::linkTag()
{
   if(!head)
      for(int i = 0; i < AbstractClass::FastTableSize; i++)
         fastTable[i] = 0;

   if(tag < AbstractClass::FastTableSize && tag > 0)
      fastTable[tag] = this;
   else if(tag2 < AbstractClass::FastTableSize && tag2 > 0)
      fastTable[tag2] = this;

	next = head;
	head = this;
}

// Shipped 0x00573344: the requested name goes through convertClassName into a 128-byte local first
// and THAT is what is compared, case-insensitively, against each registered name.
//@WRITTEN 0x00573344 AbstractTaggedClass::create
void * AbstractTaggedClass::create( const char *className )
{
   // search for registered class with this name and, if found
   // use it to create the object:
   if( strlen( className ) > 100 ) return 0;   // stable build: no class has so long a name
   char mangledName[AbstractClass::MaxNameSize];
   convertClassName( className, mangledName );
   for( const AbstractTaggedClass *cur = head; cur; cur = cur->next )
      if( !stricmp( mangledName, cur->name ) )
         return cur->create();
   return 0;
}

// The DIAG create/read sinks that used to be called from create(int) and Base::load are gone: the
// shipped bodies make no such calls.  The sinks themselves still live in
// fear/code/ssGameClasses.cpp.

//@WRITTEN 0x0057338c AbstractTaggedClass::create
void * AbstractTaggedClass::create( int classTag )
{
   // search for registered class with this tag and, if found
   // use it to create the object:
   if(classTag > 0 && classTag < AbstractClass::FastTableSize)
   {
      if(!fastTable[classTag])
         return NULL;
      return fastTable[classTag]->create();
   }

   for( const AbstractTaggedClass *cur = head; cur; cur = cur->next )
      if( classTag == cur->tag )
         return cur->create();
   return 0;
}

AbstractTaggedClass* AbstractTaggedClass::lookupClass( int tag )
{
   if(tag > 0 && tag < AbstractClass::FastTableSize)
      return fastTable[tag];
   
   for( AbstractTaggedClass *cur = head; cur; cur = cur->next )
	   if (cur->tag == tag)
		   return cur;
	return 0;
}

const char *AbstractTaggedClass::lookupClassName(int tag)
{
   AbstractTaggedClass *aclass = lookupClass(tag);
   if (aclass)
      return aclass->name;
   return NULL;
}

//------------------------------------------------------------------------------
// The shipped 0x0057341c (the only by-name tagged lookup in the image; Base::store 0x00573b62 calls
// it): the raw typeid name goes through convertClassName into a 128-byte local, the list
// from head is walked by next (+0x8c), and a match hands back the REGISTERED name
// (&cur->name, +0x04) and the tag (+0x90).
//@WRITTEN 0x0057341c AbstractTaggedClass::lookupClass
Bool AbstractTaggedClass::lookupClass( char const *rawClassName, int *tag,
                                       char const **className )
{
   char name[AbstractClass::MaxNameSize];
   convertClassName( rawClassName, name );

   for( const AbstractTaggedClass *cur = head; cur; cur = cur->next )
      if( !strcmp( name, cur->name ) )
         {
         *className = cur->name;
         *tag = cur->tag;
         return TRUE;
         }
   return FALSE;
}

//@WRITTEN 0x00573484 AbstractTaggedClass::dumpClasses
void AbstractTaggedClass::dumpClasses()
{
   for( const AbstractTaggedClass *cur = head; cur; cur = cur->next )
      cur->dump();
}

AbstractTaggedClass::AbstractTaggedClass()
{
   fields = NULL;
}

AbstractTaggedClass::~AbstractTaggedClass()
   {
   delete[] fields;

   // unlink from the list of registered classes:
   if(tag < AbstractClass::FastTableSize && tag > 0)
      fastTable[tag] = NULL;
   else if(tag2 < AbstractClass::FastTableSize && tag2 > 0)
      fastTable[tag2] = NULL;

   for( AbstractTaggedClass ** pcur = &head;
        *pcur; pcur = &(*pcur)->next )
      if( *pcur == this )
         {
         *pcur = (*pcur)->next;
         break;
         }
   }

//--------------------------------------------------------------------
// AbstractUntaggedClass:
//--------------------------------------------------------------------

AbstractUntaggedClass * AbstractUntaggedClass::head = 0;

//@WRITTEN 0x00573548 AbstractUntaggedClass::linkTag
void AbstractUntaggedClass::linkTag()
{
	next = head;
	head = this;
}

void * AbstractUntaggedClass::create( StreamIO &stream, int *user )
{
   // search for registered class with this stream and, if found
   // use it to create the object:

   Int32 startPos = stream.getPosition();
   for( const AbstractUntaggedClass *cur = head; cur; cur = cur->next )
      {
      if( cur->idFunc( stream ) )
      {
			*user = cur->user;
         return cur->create();
      }
      stream.setPosition( startPos );
      }
   return 0;
}

//------------------------------------------------------------------------------
// The shipped 0x005735b0 (Base::store 0x00573ca7 calls it): convertClassName into a 128-byte local,
// the list from head walked by next (+0x84), user (+0x8c) compared before the name, a
// match hands back the registered name (&cur->name, +0x04).  The two-argument form above has no
// shipped body; it is kept only because its public is in the presence pin.
//@WRITTEN 0x005735b0 AbstractUntaggedClass::lookupClass
Bool AbstractUntaggedClass::lookupClass( char const *rawClassName,
                                         char const **className, int user )
{
   char name[AbstractClass::MaxNameSize];
   convertClassName( rawClassName, name );

   for( const AbstractUntaggedClass *cur = head; cur; cur = cur->next )
      if( user == cur->user && !strcmp( name, cur->name ) )
         {
         *className = cur->name;
         return TRUE;
         }
   return FALSE;
}

//@WRITTEN 0x00573618 AbstractUntaggedClass::dumpClasses
void AbstractUntaggedClass::dumpClasses()
{
   for( const AbstractUntaggedClass *cur = head; cur; cur = cur->next )
      cur->dump();
}

AbstractUntaggedClass::~AbstractUntaggedClass()
{
   // unlink from the list of registered classes:

   for( AbstractUntaggedClass ** pcur = &head;
        *pcur; pcur = &(*pcur)->next )
      if( *pcur == this )
         {
         *pcur = (*pcur)->next;
         break;
         }
}

//--------------------------------------------------------------------
// Base class:
//--------------------------------------------------------------------

VectorPtr<void*> *Base::dictionary=0;

void  Base::openDictionary()
{
   AssertWarn( !dictionary, "Base::openDictionary:  Dictionary previously open" );
   delete dictionary;
   dictionary = new VectorPtr<void*>;
}

void  Base::closeDictionary()
{
   AssertWarn( dictionary, "Base::closeDictionary:  Dictionary not open" );
   if ( !dictionary ) 
      return;
   dictionary->clear();
   delete dictionary;
   dictionary = NULL;
}

Base * Base::fileLoad( const char *name, Error *err )
{
   FileRStream sio;
   if (sio.open(name))
      return (load(sio, err));   
   return (NULL);
}

Base::Error Base::read( StreamIO &, int version, int user )
{
   version;
   user;
   return Ok;
}

Base::Error Base::write( StreamIO &, int version, int user )
{
   version;
   user;
   return Ok;
}

//@WRITTEN 0x00573760 Base::initPersistFields
void Base::initPersistFields()
{
}

Base::Error Base::fileStore( const char *name, int user ) const
{
   FileWStream sio;
   if (sio.open(name))
      return (store(sio, user));   
   return WriteError;
}


//@WRITTEN 0x005737c0 Base::load
Base* Base::load( StreamIO& stream, Error *err )
{
   // load a persistent object from the stream
	int 		user = USER_DEFAULT;
   Base *   object = 0;
   Int32    startPosition = stream.getPosition();

   *err = Ok;

   // determine the type of the object and attempt to create one:
   // first, assume it's a registered Tagged type and try to open
   // a block object.  

   BlockRStream bs;
   bs.open( stream );
	if (bs.getStatus() != STRM_OK)
		return 0;

   // is it a dictionary object?
   if( bs.getID() == Int32(FOURCC('D','I','C','T')) )
   {
      AssertWarn( dictionary, "Base::load:  Attempt to load dictionary object with no dictionary" );
      int index;
      if( bs.read(&index) && index < dictionary->size() )
         return ( (Base*)(*dictionary)[index] );   // return ptr to dictionary object
      else 
      {
         AssertWarn( 0, "Base::load:  Attempt to load object not in dictionary" );
         *err = IncorrectTypeFound;
         return 0;
      }
   }

   // Is it a PERS type block?

   if( bs.getID() == Int32(FOURCC('P','E','R','S')) )
      {
      // PERS blocks have the class name after the block header:

      short namesize;
      if( !bs.read(&namesize) )
         *err = ReadError;
      if( !*err )
         {
         if( namesize > AbstractClass::MaxNameSize )
            *err = InvalidName;
         }
      if( !*err )
         {
         char name[AbstractClass::MaxNameSize];
         if( !bs.read( (namesize + 1) & (~1), name ) )
            *err = ReadError;
         else
            {
            name[namesize] = 0;
            object = (Base*) create( name );
            }
         }
      }
   else
      {
      // not a PERS block, assume it's a non-PERS block:
      object = (Base*) create( bs.getID() );
      }

   StreamIO *readStream = &bs;   // may not be reading object from block

   // if create failed, it wasn't a block type what we know about.
   // So, assume it's a registered Untagged type and try id functions:
   
   if( !*err && !object )
      {
      // start id function at start of block:
      stream.setPosition(startPosition);
      object = (Base*) create( stream, &user );

      if( object )
         {
			// We didn't use the block stream afterall, gracefully
			// close it so that it doesn't set the real stream position
			// to garbage
         // NOTE: this also, resets the stream start read function at start of block:
			bs.undoOpen();
         //stream.setPosition(startPosition);
         AssertFatal( !dynamic_cast<VersionedBase*>(object),
            "Error:VersionedBase used as base class for non-block class" );
         readStream = &stream;
         }
      else
         {
         // if we haven't identified it yet, we won't:
         *err = UnregisteredClassError;
         }
      }

   // if using a dictionary, add object to dictionary
   if ( dictionary )
      dictionary->push_back( (void*)object );

   if( !*err )
   {
      // read version# (if versioning used):
      int version = object->readVersion( *readStream, err );

      // finally, read the object:
      if( !*err )
      {
         *err = object->read( *readStream, version, user );

         // get rid of object if read failed:
         if( *err )
         {
            delete object;
            object = 0;
         }
      }
   }

   return object;
}

//@WRITTEN 0x005739f4 Base::getClass
AbstractTaggedClass *Base::getClass()
{
   return NULL;
}

//--------------------------------------------------------------------
// get the class name for this object
const char * Base::getClassName() const
{
#ifdef __clang__
   const char * name = port_rtti_class_name(typeid(*this).name());
#else
   const char * name = typeid(*this).name();
#endif
#line 458
   #ifdef _MSC_VER
   char * pos = strstr(name, "class ");
   if(pos)
      name += 6;
   #endif
   
   AssertFatal(strlen(name) < AbstractClass::MaxNameSize,
      "class name too long for persistent class");
      
   return(name);
}

//--------------------------------------------------------------------
// NOTE:  This const-callable function calls two non-const functions,
//  write() and version().  Currently, to get past this without breaking
//  user code, const on this is casted away to call these functions.  At
//  some point, version and write should probably be declared const as
//  well.  DMM 1/20/97
//
// The shipped 0x00573a24 (Ghidra "writePersistentObject").  It does not call getClassName: each
// lookup takes typeid(*this).name() at its own site (0x00573b4b, 0x00573c8f; typeid records
// 0x00701294 / 0x0070129c) and the three-argument lookupClass forms, which
// hand back the REGISTERED name; the PERS header writes that name's length and bytes.
//   0x00573a39  dictionary: an object already in it -> DICT block holding its index
//               (OpenBlockError 1 / WriteError 4 / Ok); else push_back (resize 0x00402830)
//   0x00573b2f  user 0 and a tagged class: block open (1 on failure), PERS -> name length (short)
//               and the even-padded name (4 on failure), writeVersion (slot +0x10), then
//               write(bs, version(), USER_DEFAULT) (slots +0x08, +0x04)
//   0x00573cae  an untagged class for user -> write(stream, version(), user); else
//               UnregisteredClassError (2)
//@WRITTEN 0x00573a24 Base::store
Base::Error Base::store( StreamIO& stream, int user ) const
   {
   // make sure the class was registered and
   // get the class tag and name:

   int tag;
   char const *name;

   // if using dictionary, check to see if object has already been written
   if ( dictionary )
   {
      for( int index=0; index<dictionary->size(); index++ )
         if ( (void *) this == (*dictionary)[index] ) 
         {
            tag = FOURCC('D','I','C','T');
            BlockRWStream bs;
            if( !bs.open( stream, tag, 0, FALSE ) )
               return OpenBlockError;
            if ( !bs.write( index ) )
               return WriteError;
            return Ok;
         }
      dictionary->push_back( (void*)this );
   }

   if( !user && AbstractTaggedClass::lookupClass( typeid(*this).name(), &tag, &name ) )
      {
      // a standard block object:
      // open the block stream:

      BlockRWStream bs;
      if( !bs.open( stream, tag, 0, FALSE ) )
         return OpenBlockError;

      // for PERS tag items, write the class name:

      if( tag == FOURCC('P','E','R','S') )
         {
         if( !bs.write( (short)strlen( name ) ) )
            return WriteError;
         else if( !bs.write( (strlen( name ) + 1) & (~1), name ) )
            return WriteError;
         }

      // write the version # (if versioning used):

      Error err = const_cast<Base *>(this)->writeVersion( bs );

      // write the actual object:

      if( !err )
         err = const_cast<Base *>(this)->write( bs, 
                                                const_cast<Base *>(this)->version(),
                                                USER_DEFAULT );

      return err;
      }
   else if( AbstractUntaggedClass::lookupClass( typeid(*this).name(), &name, user ) )
      {
      // This is an untagged object, so don't write block header 
      // or version numbers!
      return const_cast<Base *>(this)->write( stream, 
                                              const_cast<Base *>(this)->version(),
                                              user );
      }
   else
      {
      // a class we don't know about!
      return UnregisteredClassError;
      }
   }

#pragma argsused  // stream is not used
//@WRITTEN 0x00573cd8 Base::readVersion
int Base::readVersion( StreamIO& stream, Error *err )
{
   // default: don't read & write version; it's always 0
   *err = Ok;
   return 0;
}

#pragma argsused  // stream is not used
//@WRITTEN 0x00573ce0 Base::writeVersion
Base::Error Base::writeVersion( StreamIO& stream )
{
   // default: don't read & write version; it's always 0
   return Ok;
}

//@WRITTEN 0x00573ce4 Base::version
int Base::version() 
{
   // if no version method is provided by the derived class,
   // it will always be 0.
   return 0;
}

//--------------------------------------------------------------------
// VersionedBase class:
//--------------------------------------------------------------------

int VersionedBase::readVersion( StreamIO& stream, Error *err )
{
   *err = Ok;
   int version;
   if( !stream.read(&version) )
      *err = ReadError;
   return version;
}

Base::Error VersionedBase::writeVersion( StreamIO& stream )
{
   if( !stream.write(version()) )
      return WriteError;
   return Ok;
}

}; // namespace Persistent

DataFieldManager dataFieldManager;

void DataFieldManager::registerType(int type, int size, GetDataFunction gdf, SetDataFunction sdf)
{
   fnGetData[type] = gdf;
   fnSetData[type] = sdf;
   typeSizes[type] = size;
}

void DataFieldManager::setData(int type, void *dptr, int index, int argc, const char **argv)
{
   SetDataFunction fn = fnSetData[type];
   fn((void *) (DWORD(dptr) + index * typeSizes[type]),argc, argv);
}

const char *DataFieldManager::getData(int type, void *dptr, int index)
{
   GetDataFunction fn = fnGetData[type];
   return fn((void *) (DWORD(dptr) + index * typeSizes[type]));
}
