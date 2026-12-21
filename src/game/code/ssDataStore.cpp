//
// ssDataStore.cpp -- the Database object's key/value store, and the three console commands that
// reach it.  Recovered from Starsiege.exe.
//
// A per-object scripting side-table: missions attach arbitrary named values to a SimObject id and
// read them back later.
//
//    LookupDataStoreManager   12 bytes   manager->findObject(0x280)
//    Database::Database       48         id = 640, then 256 buckets cleared
//    FindDataStoreEntry       80
//    SetDataStoreValue       364
//    RemoveDataStoreEntry    172
//    Database::onDeleteNotify 100
//    DataStoreValueOrEmpty    20
//    DatabasePlugin::init
//    DatabasePlugin::consoleCallback
//
// The table is a chained hash.  findDataStoreEntry masks the object id to a byte and indexes
// the table, then follows each entry's next link until it runs out -- so 256 buckets keyed on the
// LOW BYTE of the object id, with the full id re-checked on each entry because the mask is lossy.
// Reading the trailing region as a flat array of 256 values (which the class comment used to say,
// on the strength of the 0x44c size alone) would have been a different data structure entirely.
//
// The three commands are registered by their own plugin, not by the server table -- which is why
// dataStore never turned up in the server-command survey and had no address recorded for it:
//
//    id 0  dataStore(objectId, key, value)    argc == 4, returns "True"
//    id 1  dataRetrieve(objectId, key)        argc == 3, returns the value
//    id 2  dataRelease(objectId, key)         argc == 3, returns "True"
//
// The two usage strings for ids 1 and 2 both read "dataStore: objectId key" -- the original code
// copy-pasted the first one and never corrected the name.  Reproduced verbatim; a "corrected"
// message would be a difference from the original for no gain.
#include <grdFile.h>                 // its default-argument literals (.dtb .dtf .sae) open the unit's string pool
#include <simAction.h>
#include <stdlib.h>
#include <string.h>

#include <simBase.h>
#include <simGame.h>
#include <console.h>
#include <forceScopeHandler.h>
#include <databasePlugin.h>


//---------------------------------------------------------------------------------------------
// The console commands, owned by DatabasePlugin (inc/ssDatabasePlugin.h), EarthSiegeGame::init's 23rd plugin.
//
// lookupDataStoreManager.  `manager->findObject( 0x280 )` through the vtable.
// untyped and unchecked: the callers use the result without a null test.
//@WRITTEN 0x00410478 lookupDataStoreManager
static Database *lookupDataStore( SimManager *manager )
{
   return (Database *) manager->findObject( (SimObjectId) SimDatabaseObjectId );
}

//---------------------------------------------------------------------------------------------
// Database -- 0x44c bytes.  The id is stored before the table is cleared.
Database::Database()
{
   id = SimDatabaseObjectId;

   for( int i = 0; i < TableSize; i++ )
      table[i] = NULL;
}


//---------------------------------------------------------------------------------------------
Database::~Database()
{
   // Stable build: every bucket's chain is released; the original frees only table[0]'s.
   for( int i = 0; i < TableSize; i++ )
#line 75
   {
      Entry *e = table[i];
      table[i] = NULL;
      while( e )
      {
         delete [] e->key;
         delete [] e->value;
         Entry *dead = e;
         e = e->next;
         delete dead;
      }
#line 81
   }
}

//---------------------------------------------------------------------------------------------
// findDataStoreEntry.
//
//     entry = db->table[objectId & 0xff];
//     while (entry)
//     {
//         if (entry->objectId == objectId && strcmp(entry->key, key) == 0) return entry;
//         entry = entry->next;
//     }
//     return 0;
//
// The inlined comparison is a byte-at-a-time strcmp unrolled two characters per iteration, which is
// what Borland emits for `strcmp(a,b) == 0` at -O2; it is not a case-insensitive or length-limited
// compare.  Keys are therefore matched exactly, unlike the order lists a few files over, which
// compare interned pointers after a case-folding intern.
Database::Entry *Database::find( int objectId, const char *key )
{
   Entry *e;
   for( e = table[ objectId & 0xff ]; e; e = e->next )
   {
      if( e->objectId == objectId && strcmp( e->key, key ) == 0 )
         break;
   }

   return e;
}

//---------------------------------------------------------------------------------------------
// setDataStoreValue.
//
// An existing entry whose value equals the new one is left alone (the inline strcmp, value first,
// neither tested for null); otherwise its value is replaced.  A new entry first takes a delete
// notification on its object (an id that resolves to nothing stores nothing), then is linked at the
// head of its bucket.  Both strings are copied with the engine's inline strnew.
void Database::set( int objectId, const char *key, const char *value )
{
   Entry *e = find( objectId, key );
   if( e )
   {
      if( strcmp( value, e->value ) == 0 )
         return;

      delete [] e->value;
      e->value = strnew( value );
      return;
   }

   if( objectId )
   {
      SimObject *obj = manager->findObject( (SimObjectId) objectId );
      if( !obj )
         return;
      deleteNotify( obj );
   }

   int bucket = objectId & 0xff;
   e = new Entry;
   e->objectId = objectId;
   e->key = strnew( key );
   e->value = strnew( value );
   e->next = table[ bucket ];
   table[ bucket ] = e;
}

//---------------------------------------------------------------------------------------------
// removeDataStoreEntry.  Unlinks the entry, frees both strings, and -- when the
// object id is non-zero -- looks the object up through the manager (`db->manager->findObject`) to
// drop the delete notification it took when the entry was created.
//
//@ 0x004106d0
void Database::release( int objectId, const char *key )
{
   int bucket = objectId & 0xff;
   Entry *e = table[ bucket ];
   Entry *prev = NULL;
   for( ; e; prev = e, e = e->next )
   {
      if( e->objectId != objectId || strcmp( e->key, key ) != 0 )
         continue;

      if( e->objectId )
         clearNotify( manager->findObject( (SimObjectId) objectId ) );

      delete [] e->key;
      delete [] e->value;

      if( prev )
         prev->next = e->next;
      else
         table[ bucket ] = e->next;

      delete e;
      return;
   }
}

//---------------------------------------------------------------------------------------------
// Database::onDeleteNotify.  Purges every entry belonging to the departing object.
//
//     id = object->id;                            ; SimObject::id
//     walk table[id & 0xff], unlinking each entry whose objectId matches
//
// It looks in ONE bucket, not the whole table -- correct, because the bucket is a pure function of
// the id.
void Database::onDeleteNotify( SimObject *object )
{
   int     objectId = (int) object->getId();
   Entry  *prev     = 0;
   int     bucket   = objectId & 0xff;

   for( Entry *e = table[ bucket ]; e; )
   {
      if( e->objectId == objectId )
      {
         delete [] e->key;
         delete [] e->value;

         if( prev )
            prev->next = e->next;
         else
            table[ bucket ] = e->next;

         Entry *dead = e;
         e = e->next;
         delete dead;
         continue;
      }
      prev = e;
      e = e->next;
   }
}

//---------------------------------------------------------------------------------------------
// dataStoreValueOrEmpty.
//
//     e = find(...);  return e ? e->value : "";
//
// It returns the empty string on a miss, not a null pointer, so a script reading an
// unset key gets "" and not a crash.
const char *Database::get( int objectId, const char *key )
{
   Entry *e = find( objectId, key );
   return e ? e->value : "";
}

// The plugin's init: print the class name on the console, then register the three commands
// with ids 0, 1, 2 and the plugin itself as the callback.
//@WRITTEN 0x004107f4 DatabasePlugin::init
void DatabasePlugin::init()
{
   console->printf( "DatabasePlugin" );
   console->addCommand( DataStore,    "dataStore",    this, 0 );
   console->addCommand( DataRetrieve, "dataRetrieve", this, 0 );
   console->addCommand( DataRelease,  "dataRelease",  this, 0 );
}

// ONE callback for all three ids.  Every path that is not dataRetrieve's success returns the
// literal "True": the usage-error arms break out to it, and so does an unknown id.  The usage
// message goes to the console the callback was handed (a register argument), and the usage strings for ids 1 and 2 both say
// "dataStore", as in the original.
//@WRITTEN 0x00410848 DatabasePlugin::consoleCallback
const char *DatabasePlugin::consoleCallback( CMDConsole *con, int id, int argc, const char *argv[] )
{
   switch( id )
   {
      case DataStore:
         if( argc != 4 )
            con->printf( "dataStore: objectId key value" );
         else
            lookupDataStore( manager )->set( atoi( argv[ 1 ] ), argv[ 2 ], argv[ 3 ] );
         break;

      case DataRetrieve:
      {
         if( argc != 3 )
         {
            con->printf( "dataStore: objectId key" );
            break;
         }
         const char *objectId = argv[ 1 ];
         return lookupDataStore( manager )->get( atol( objectId ), argv[ 2 ] );
      }

      case DataRelease:
         if( argc != 3 )
            con->printf( "dataStore: objectId key" );
         else
         {
            const char *objectId = argv[ 1 ];
            lookupDataStore( manager )->release( atol( objectId ), argv[ 2 ] );
         }
         break;
   }

   return "True";
}
