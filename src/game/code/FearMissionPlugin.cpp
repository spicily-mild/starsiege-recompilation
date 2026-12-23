#include "sim.h"
#include "simEvDcl.h"
#include "simConsolePlugin.h"
#include "simGame.h"
#include "fearmissionplugin.h"
#include "FearMissionEditor.h"
#include "simterrain.h"
#if STARSIEGE_VERSION >= 1004
#include "simTed.h"            // 1.004: Save reads SimTed::dataChanged
#endif
#include "filstrm.h"           // stable build: ME::Save writes the mission through a FileWStream
#line 11
#include <process.h>

bool isWriteable(const char * file);
static bool boolify(const char * str);
static bool storeMissionFile(SimObject * obj, const char * target);
#line 15

void FearMissionPlugin::init()
{
   console->printf( "FearMissionPlugin" );
   
   // add the commands
   console->addCommand( Create,              "ME::Create",                 this );
   console->addCommand( RegisterType,        "ME::RegisterType",           this );
   console->addCommand( SetGrabMask,         "ME::SetGrabMask",            this );
   console->addCommand( SetPlaceMask,        "ME::SetPlaceMask",           this );
   console->addCommand( SetDefaultPlaceMask, "ME::SetDefaultPlaceMask",    this );
   console->addCommand( GetConsoleOptions,   "ME::GetConsoleOptions",      this );
   console->addCommand( ObjectToCamera,      "ME::ObjectToCamera",         this );   
   console->addCommand( CameraToObject,      "ME::CameraToObject",         this );
   console->addCommand( ObjectToSC,          "ME::ObjectToSC",             this );
   console->addCommand( CreateObject,        "ME::CreateObject",           this );
   
   console->addCommand( onSelected,          "ME::onSelected",             this );
   console->addCommand( onUnselected,        "ME::onUnselected",           this );
   console->addCommand( onSelectionCleared,  "ME::onSelectionCleared",     this );
   console->addCommand( onUseTerrainGrid,    "ME::onUseTerrainGrid",       this );

   console->addCommand( DeleteSelection,     "ME::DeleteSelection",        this );   
   console->addCommand( CopySelection,       "ME::CopySelection",          this );
   console->addCommand( CutSelection,        "ME::CutSelection",           this );
   console->addCommand( PasteSelection,      "ME::PasteSelection",         this );
   console->addCommand( PasteFile,           "ME::PasteFile",              this );
   console->addCommand( DuplicateSelection,  "ME::DuplicateSelection",     this );
   console->addCommand( CreateGroup,         "ME::CreateGroup",            this );
   console->addCommand( DropSelection,       "ME::DropSelection",          this );
   
   console->addCommand( PlaceBookmark,       "ME::PlaceBookmark",          this );
   console->addCommand( GotoBookmark,        "ME::GotoBookmark",           this );

   console->addCommand( Undo,                "ME::Undo",                   this );
   console->addCommand( Redo,                "ME::Redo",                   this );
   console->addCommand( Save,                "ME::Save",                   this );
   console->addCommand( MissionLight,        "ME::MissionLight",           this );
   console->addCommand( RebuildCommandMap,   "ME::RebuildCommandMap",      this );
}

//----------------------------------------------------------------

static char ME_Success[] = "true";
static char ME_Failure[] = "false";

//@WRITTEN 0x00568b38 FearMissionPlugin::consoleCallback
const char * FearMissionPlugin::consoleCallback( CMDConsole *, int id, int argc, const char * argv[] )
{
   SimManager * clientManager = SimGame::get()->getManager( SimGame::CLIENT );
   SimManager * serverManager = SimGame::get()->getManager( SimGame::SERVER );
   
   FearMissionEditor * me = NULL;
   
   // get the missioneditor
   if( SimObject * obj = clientManager->findObject( "MissionEditor" ) )
      me = dynamic_cast<FearMissionEditor *>( obj );
   
   // check for the editor object
   if(id != Create)
   {
      if(!me)
      {
         console->printf( "%s: Must call ME::Create first", argv[0] );
         return(ME_Failure);
      }
   }
   
   // look at the command
   switch( id )
   {
      case Create:
      {
         if( argc > 1 )
         {
            // check for the missioneditor
            if(me)
               me->deleteObject();
            
            // grab the canvas
            SimGui::Canvas * sc = dynamic_cast< SimGui::Canvas * >( manager->findObject( argv[1] ) );
            if(!sc)
            {
               console->printf( "%s: can't find parent canvas [%s]", argv[0], argv[1] );
               break;
            }
         
            me = new FearMissionEditor();
            clientManager->addObject(me, "MissionEditor");
            clientManager->assignId(me, SimMissionEditorId);
            
            // set the manager and canvas for the missioneditor
            me->setManager(serverManager);
            me->setCanvas(sc);

            // need to get rid of the missioneditor on deletion of server, so
            // add it to an object that is always in the server...
            SimObject * notifyObj = serverManager->findObject("ConsoleScheduler");
            if(notifyObj)
               me->deleteNotify(notifyObj);
            
            // init the missionEditor
            if(!me->init())
               console->printf( "%s: failed to initialize MissionEditor", argv[0] );
               
            return(ME_Success);
         }
         else
            console->printf( "%s: simCanvasName", argv[0] );
            
         break;
      }
      
      case RegisterType:
      {
         if( argc >= 3 )
         {
            // check for bitmap names
            if( !me->addTypeInfo( argv[1], atoi(argv[2]),
               ( argc > 3 ) ? argv[3] : NULL,
               ( argc > 4 ) ? argv[4] : NULL ) )
               console->printf( "%s: failed to add type [%s]", argv[0], argv[1] );
            else
               return(ME_Success);
         }
         else
            console->printf( "%s: ClassDescription, BitPos, <BmpSelected>, <BmpUnselected>", argv[0] );

         break;
      }
      
      case SetGrabMask:
      {
         if( argc == 2 )
         {
            me->setGrabMask( atoi( argv[1] ) );   
            return(ME_Success);
         }
         else
            console->printf( "%s: grab mask", argv[0] );
            
         break;
      }
      
      case SetPlaceMask:
      {
         if( argc >= 2 )
         {
            if( argc == 2 )
            {
               me->removeTypeInfo( argv[1] );
               return(ME_Success);
            }
            else
            {
               FearMissionEditor::TypeInfo * dest = me->getTypeInfo( argv[1] );
               if( !dest )
               {
                  console->printf( "%s: improper type [%s]", argv[0], argv[1] );
                  break;
               }
               dest->mPlaceMask = atoi( argv[2] );
               return(ME_Success);
            }
         }
         else
            console->printf( "%s: ObjectType <mask>", argv[0] );
            
         break;
      }
      
      case SetDefaultPlaceMask:
      {
         if( argc == 2 )
         {
            me->setDefPlaceMask( atoi( argv[1] ) );   
            return(ME_Success);
         }
         else
            console->printf( "%s: placement mask", argv[0] );
            
         break;
      }
      
      case GetConsoleOptions:
      {
         me->getConsoleOptions();
         return(ME_Success);
      }

      case ObjectToCamera:
      case CameraToObject:
      case ObjectToSC:
      {
         int objId = atoi( console->getVariable( "ME::InspectObject" ) );
         SimObject * obj = me->getObject( static_cast< UINT >( objId ) );

         if( !obj )
         {
            console->printf( "%s: failed to get inspect object", argv[0] );
            break;         
         }

         switch( id )
         {
            case ObjectToCamera:
            {
               if( obj->isLocked() )
               {
                  console->printf("%s: object is locked", argv[0]);
                  break;
               }
                  
               TMat3F objMat;
               me->saveInfo( obj );
               me->getTransform( obj, objMat );
               objMat.p.set( 0.f, 0.f, 0.f );
               me->setTransform( obj, objMat );
               me->onDrop( obj, FearMissionEditor::DropAtCamera );
               break;
            }
            case CameraToObject:
            {
               SimObject * cam = me->getCamera();
               if( !cam )
               {
                  console->printf( "%s: failed to get camera", argv[0] );
                  break;
               }
               
               TMat3F camMat;
               TMat3F objMat;
               
               me->getTransform( obj, objMat );
               me->getTransform( cam, camMat );
               me->saveInfo( cam );
               
               // move her
               camMat.p = objMat.p;
               camMat.flags |= TMat3F::Matrix_HasTranslation;
               if( !me->setTransform( cam, camMat ) )
               {
                  console->printf( "%s: failed to move camera", argv[0] );
                  break;
               }
               
               return(ME_Success);
            }
            case ObjectToSC:
            {
               if( obj->isLocked() )
               {
                  console->printf("%s: object is locked", argv[0]);
                  break;
               }

               TMat3F objMat;
               me->saveInfo( obj );
               me->getTransform( obj, objMat );
               objMat.p.set( 0.f, 0.f, 0.f );
               me->setTransform( obj, objMat );
               me->onDrop( obj, FearMissionEditor::DropToScreenCenter );
               return(ME_Success);
            }
         }
         
         break;
      }
 
      case CreateObject:
      {
         serverManager->lock();
            
         if ( argc >= 3 )
         {
            // find a name to use
            char strname[255];
            int count = 1;
            do 
            {
               // stable build: the name part is bounded (strname is 255 bytes;
               //  a count needs at most 11), stock had no bound
               sprintf(strname, "%.200s%d", argv[1], count);
#line 296
               count++;
            }
            while( serverManager->findObject( strname ) );
            
            // must have mission editor for this command
            if( me )
            {
   				Persistent::Base * obj = reinterpret_cast< Persistent::Base* >
	   				( Persistent::create( argv[2] ) );
               SimObject *simObj;
               if( obj )
               {
                  simObj = dynamic_cast<SimObject *>( obj );
                  if(simObj)
                  {
                     if(!serverManager->addObject( simObj ))
                     {
                        // stable build: stock 'break'ed past the unlock below and
                        //  left the server manager locked (addObject has already
                        //  queued the object's deletion)
#line 313
                        console->printf("ME::CreateObject: failed on addObject");
                        serverManager->unlock();
                        return("0");
#line 315
                     }
                     
                     serverManager->assignName( simObj, strname );
                     
                     if( !simObj->processArguments( argc - 3, argv + 3 ) )
                     {
                        simObj->deleteObject();
                        console->printf("ME::CreateObject: failed argument list");
                     }
                     else
                     {
                        // add to the mission editor
                        if( !me->addObject( simObj ) )
                           simObj->deleteObject();

                        // grab the centroid for 'DropToSelectedObj'
                        me->mSelection.calcCentroid();
                                                      
                        // make this the only selection
                        console->evaluatef( "MissionObjectList::ClearSelection();" );
                        console->evaluatef( "MissionObjectList::SelectObject( %d, %d );", 
                           me->getWorldId( simObj ), simObj->getId() );

                        // move the item where we want it...
                        me->onDrop( simObj, me->mDropType );

                        // re-select to get inspect...   
                        console->evaluatef( "MissionObjectList::Inspect( %d, %d );", 
                           me->getWorldId( simObj ), simObj->getId() );
                        
                        // check if should drop to ground
                        if( me->mFlags.test( FearMissionEditor::DropToGround ) )
                           me->dropObjectDown( simObj );

                        serverManager->unlock();
                        return(avar("%d", simObj->getId()));
                     }
                  }
                  else
                  {
                     // stable build: a class that is no SimObject cannot be placed;
                     //  stock said nothing.  The object is not deleted: Persistent::Base
                     //  has no virtual destructor, so a delete here would skip the
                     //  class's own destructor; the small leak is the safe choice
                     console->printf("ME::CreateObject: class %s is not a SimObject", argv[2]);
#line 352
                  }
               }
               else
                  console->printf("%s", avar("ME::CreateObject: Unable to instantiate object of class type: %s",argv[2]));
            }
            else
               console->printf("ME::CreateObject:  Must call MissionCreate first");
         }
         else
            console->printf("ME::CreateObject objtypename className arglist");

         serverManager->unlock();
         return("0");
      }
      
      case onSelected:
      {
         // ignores worldid...
         if( argc == 3 )
         {
            me->mSelection.addObject( me->getObject( atoi( argv[2] ) ) );
            return(ME_Success);
         }
         else
            console->printf( "%s: WorldId, ObjId", argv[0] );
            
         break;
      }

      case onUnselected:
      {
         // ignores worldid...
         if( argc == 3 )
         {
            me->mSelection.removeObject( me->getObject( atoi( argv[2] ) ) );
            return(ME_Success);
         }
         else
            console->printf( "%s: WorldId, ObjId", argv[0] );
            
         break;
      }
      
      case onSelectionCleared:
      {
         me->mSelection.clearSet();
         return(ME_Success);
      }
      
      case onUseTerrainGrid:
      {
         if( me->getManager() )
         {
            SimObject * obj = me->getManager()->findObject( SimTerrainId );
            if( obj )
            {
               SimTerrain * stObj = dynamic_cast< SimTerrain * >( obj );
               if( stObj )
               {
                  float granularity = 1 << stObj->getGridFile()->getScale();
                  console->setVariable( "ME::XGridSnap", avar( "%5.3f", granularity ) );
                  console->setVariable( "ME::YGridSnap", avar( "%5.3f", granularity ) );
                  return(ME_Success);
               }
            }
            console->printf( "%s: failed to get SimTerrain object", argv[0] );
         }
         else
            console->printf( "%s: failed to get manager", argv[0] );
            
         break;
      }

      case DeleteSelection:
      {
         me->deleteSelection();
         return(ME_Success);
      }
         
      case CopySelection:
      {
         me->copySelection();
         return(ME_Success);
      }
      
      case PasteFile:
      {
         if(argc != 2)
            break;
            
         me->pasteFile(argv[1]);
         return(ME_Success);
      }
         
      case CutSelection:
      {
         me->copySelection();
         me->deleteSelection();
         return(ME_Success);
      }
         
      case PasteSelection:
      {
         me->pasteSelection();
         return(ME_Success);
      }
         
      case DuplicateSelection:
      {
         me->copySelection();
         me->pasteSelection();
         return(ME_Success);
      }

      case DropSelection:
      {  
         me->dropSelection();
         return(ME_Success);
      }      
      case CreateGroup:
      {
         SimGroup * sg = new SimGroup;
         serverManager->addObject( sg );
         serverManager->assignName( sg, "SimGroup" );
         if( !me->addObject( sg ) )
            delete sg;
         else
            return(ME_Success);
            
         break;
      }

      case PlaceBookmark:
      {
         if( argc == 2 )
         {
            int num = atoi( argv[1] );
            if( num >= 0 && num <= 9 )
            {
               me->placeBookmark( num );
               return(ME_Success);
            }
         }
         console->printf( "%s: Invalid bookmark [%d] use [0-9]", argv[0], atoi( argv[1] ) );
         break;
      }
      
      case GotoBookmark:
      {
         if( argc == 2 )
         {
            int num = atoi( argv[1] );
            if( num >= 0 && num <= 9 )
            {
               me->gotoBookmark( num );
               return(ME_Success);
            }
         }

         console->printf( "%s: Invalid bookmark [%d] use [0-9]", argv[0], atoi( argv[1] ) );
         
         break;
      }

      case Undo:
      {
         me->restoreInfo();
         return(ME_Success);
      }
         
      case Redo:
         break;
         
      case Save:
      {
         char * missionName = const_cast<char*>(console->getVariable( "$server::Mission" ));
         if( missionName && strlen( missionName ) )
         {
            // remove any base\\...
            char * baseName = strrchr(missionName, '\\');
            baseName ? baseName++ : baseName = missionName;

            // the mission file name, with the extension the original game appends
            char nameBuf[MAX_FILE];
            strcpy(nameBuf, baseName);
            strcat(nameBuf, ".mis");

            // get the full path of the mission file
            ResourceManager * rm = SimResource::get(serverManager);
            char fileBuf[MAX_FILE];
            rm->getFullPath(nameBuf, fileBuf);

            // check the files
            if(!isWriteable(console->getVariable("$Ted::currFile")) ||
               !isWriteable(fileBuf))
            {
               console->printf("Failed to save mission - terrain and mission files need write access");
               break;
            }

            // save ted
            // stable build: the result of saveTerrain is kept (it returns "True" when the
            //  volume was written, and prints the failure itself); the 1.004 "changed" flag is
            //  cleared only after a terrain save that succeeded, and ME::Save answers "false"
            //  when the terrain failed, as it does for the mission
            bool terrainSaved = true;
#line 553
#if STARSIEGE_VERSION >= 1004
            if( SimTed::dataChanged )           // 1.004: only a changed terrain
#endif
            {
               const char * res = console->evaluate( "saveTerrain(\"terrain\",$Ted::currFile);", true );
               terrainSaved = res && !stricmp( res, "True" );
#if STARSIEGE_VERSION >= 1004
               if( terrainSaved )
                  SimTed::dataChanged = false;
#endif
            }
#line 557

            // save med
            SimObject * obj = serverManager->findObject( "MissionGroup" );
            if( obj )
            {
               // stable build: written to NAME.mis.tmp, the old file kept as NAME.mis.bak,
               //  then renamed over the target (storeMissionFile); a failure leaves the old
               //  .mis as it was and prints one line
               bool failed = !storeMissionFile( obj, fileBuf );
               if( !failed && terrainSaved )
#line 566
                  return( ME_Success );
               return( "false" );
            }
            else
               console->printf( "%s: failed to save mission '%s'", argv[0], missionName );
         }
         else
            console->printf( "%s: missionName not found", argv[0] );

         break;
      }

      case MissionLight:
      {
         bool quick = false;
         if(argc == 2)
            quick = boolify(argv[1]);

         Console->evaluatef( "Ted::relight(%s);", quick ? "true" : "false" );
         break;
      }

      case RebuildCommandMap:
      {
         if(argc != 1)
            break;
            
         me->rebuildCommandMap();
         return(ME_Success);
      }
   }
   
   return("false");
}

//-----------------------------------------------------------------
// helper functions
bool isWriteable(const char * file)
{
   // returns 0xffffffff if not a file
   DWORD fa = GetFileAttributes(file);
   if(fa == 0xffffffff || !(fa & FILE_ATTRIBUTE_READONLY))
      return(true);
   return(false);
}

//------------------------------------------------------------------------------
// stable build: ME::Save's safe mission write.  Stock fileStore()d straight into
//  the .mis, so a crash, a full disk or a write error left a truncated mission and
//  no copy.  The bytes written are the same (same store() into a file stream, same
//  dictionary); they go to TARGET.tmp in the same folder, are flushed, the old file
//  is copied to TARGET.bak (one generation, replaced each time), and the .tmp is
//  renamed over the target.  Any failure deletes the .tmp, leaves the target as it
//  was and prints one console line.  Returns true when the target was replaced.
static bool storeMissionFile(SimObject * obj, const char * target)
{
   char tmpName[MAX_FILE + 8];
   char bakName[MAX_FILE + 8];
   if( !target || strlen( target ) + 4 >= MAX_FILE )
   {
      Console->printf( "ME::Save: the mission file name is too long; nothing was written" );
      return( false );
   }
   sprintf( tmpName, "%s.tmp", target );
   sprintf( bakName, "%s.bak", target );

   bool ok;
   {
      FileWStream sio;
      if( !sio.open( tmpName ) )
      {
         Console->printf( "ME::Save: could not create '%s'; the mission file was not changed", tmpName );
         return( false );
      }
      Persistent::Base::openDictionary();
      ok = obj->store( sio, 0 ) == Persistent::Base::Ok && sio.getStatus() == STRM_OK;
      Persistent::Base::closeDictionary();
      if( ok && !sio.flush() )
         ok = false;
      sio.close();
      if( sio.getStatus() != STRM_CLOSED )
         ok = false;
   }
   if( !ok )
   {
      DeleteFile( tmpName );
      Console->printf( "ME::Save: writing '%s' failed (disk full or write error); the mission file was not changed", tmpName );
      return( false );
   }

   if( GetFileAttributes( target ) != 0xffffffff &&
       !CopyFile( target, bakName, FALSE ) )
   {
      DeleteFile( tmpName );
      Console->printf( "ME::Save: could not copy the old mission file to '%s'; the mission file was not changed", bakName );
      return( false );
   }

   if( !MoveFileEx( tmpName, target, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) )
   {
      // MoveFileEx is missing on Windows 9x: delete and rename there (the .bak holds the old file)
      bool done = false;
      if( GetLastError() == ERROR_CALL_NOT_IMPLEMENTED &&
          DeleteFile( target ) && MoveFile( tmpName, target ) )
         done = true;
      if( !done )
      {
         DeleteFile( tmpName );
         Console->printf( "ME::Save: could not replace '%s' with the new mission (the old one is in '%s')", target, bakName );
         return( false );
      }
   }
   return( true );
}

#line 612
static bool boolify(const char * str)
{
   if(!str)
      return(false);
      
   if(!stricmp(str, "true") || !stricmp(str, "1"))
      return(true);
      
   return(false);
}

