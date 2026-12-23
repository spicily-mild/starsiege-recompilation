//----------------------------------------------------------------------------
//
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//----------------------------------------------------------------------------

#include <windows.h>
#include <sim.h>

#include "simConsolePlugin.h"
#include "LSPlugin.h"
#include "LSEditor.h"
#include "simCanvas.h"
#include "simGame.h"
#include "simTed.h"            // stable build: the LS applies mark the terrain changed
#line 20

int atoi_ex(const char * str);
static bool boolify(const char * val);

//----------------------------------------------------------------------------

//@WRITTEN 0x00604108 LSPlugin::init
void LSPlugin::init()
{
   console->printf("LSPlugin");
   console->addCommand(LSCreate,          "LS::Create",            this);
   console->addCommand(LSRules,           "LS::Rules",             this);
   console->addCommand(LSTextures,        "LS::Textures",          this);
   console->addCommand(LSScript,          "LS::Script",            this);
   console->addCommand(LSApplyTextures,   "LS::ApplyTextures",     this);
   console->addCommand(LSApplyLandScape,  "LS::ApplyLandScape",    this);
   console->addCommand(LSEdit  ,          "LS::Editor",            this);
   
   // new console functions for allowing more console access
#if STARSIEGE_VERSION >= 1004
   console->addCommand(flushTypes,        "LS::flushTypes",        this);
#endif
   console->addCommand(flushTextures,     "LS::flushTextures",     this);
   console->addCommand(addTerrainTexture, "LS::addTerrainTexture", this);
   console->addCommand(addTerrainType,    "LS::addTerrainType",    this);
   console->addCommand(createGridFile,    "LS::createGridFile",    this);
   console->addCommand(flushRules,        "LS::flushRules",        this);
   console->addCommand(addRule,           "LS::addRule",           this);
   console->addCommand(flushCommands,     "LS::flushCommands",     this);
   console->addCommand(addCommand,        "LS::addCommand",        this);
   console->addCommand(parseCommands,     "LS::parseCommands",     this);
}

//----------------------------------------------------------------------------

const char *LSPlugin::consoleCallback(CMDConsole*,int id,int argc,const char *argv[])
{
   LSEditor *pLSE = NULL;
   LSMapper *pLSM = NULL;

   SimManager *mgr = SimGame::get()->getManager( SimGame::SERVER );

   if ( SimObject* obj = mgr->findObject("LandScapeMapper") )
      pLSM = dynamic_cast<LSMapper*>(obj);

   if ( SimObject* obj = mgr->findObject("LandScapeEditor") )
      pLSE = dynamic_cast<LSEditor*>(obj);

   // chek that the landscape mapper exists
   if((id != LSCreate) && !pLSM)
   {
      console->printf("%s", avar("%s: must call LSCreate first", argv[0]));
      return(0);
   }
   
   // pLSM is valid for all but LSCreate
   switch(id)
   {
#if STARSIEGE_VERSION >= 1004
      case flushTypes:
         pLSM->flushTypes();
         break;

#endif
      case flushTextures:
         pLSM->flushTextures();
         break;
         
      case addTerrainType:
      {
         if(argc!=3)
         {
            console->printf("%s", avar("%s: typeTag, description", argv[0]));
            return(0);
         }
         
         if(!pLSM->addTerrainType(toupper(argv[1][0]), argv[2]))
            console->printf("%s", avar("%s: failed to add terrain type", argv[0]));
         
         break;
      }
         
      case addTerrainTexture:
      {
         if(argc != 8)
         {
            console->printf("%s", avar("%s: file, sides, rotate, percent, type, elasticity, friction", argv[0]));
            return(0);
         }
         
         if(strlen(argv[2]) < 4)
         {
            console->printf("%s", avar("%s: sides is the four character terrain type id's", argv[0]));
            return(0);
         }
            
         UInt32 sides = (toupper(argv[2][0]) << 24) | (toupper(argv[2][1]) << 16) |
            (toupper(argv[2][2]) << 8) | toupper(argv[2][3]);
         if(!pLSM->addTerrainTexture(argv[1], sides, (UInt8)(atoi_ex(argv[3])),
            (UInt8)(atoi(argv[4])), argv[5], atof(argv[6]), atof(argv[7])))
            console->printf("%s", avar("%s: failed to add terrain texture", argv[0]));
                        
         break;
      }
        
      case createGridFile:
      {
         if(argc != 3)
         {
            console->printf("%s", avar("%s: gridfile, matlist", argv[0]));
            return(0);
         }
         
         if(!pLSM->createGridFile(argv[1], argv[2]))
            console->printf("%s", avar("%s: failed to create grid file", argv[0]));
            
         break;
      }
      
      case flushRules:
      {
         pLSM->flushRules();
         break;
      }
      
      case addRule:
      {
         // check the num of arguments
         if(argc != 14)
         {
            console->printf("%s", avar("%s: group, altMin, altMax, altMean, altSdev, altWeight, adjWeight, slopeMin, slopeMax, slopeMean, slopeSdev, slopeWeight, adjSlopes", argv[0]));
            return(0);
         }
         
         // get the group figured out: 
         //   needs to be a terrain type that has this group's tag
         RuleInfo rule;
         if(!pLSM->getTerrainTypeIndex((UInt8)toupper(argv[1][0]), rule.groupNum))
         {
            console->printf("%s", avar("%s: cannot add rule to a nonexisting terrain type '%s'", argv[0], argv[1]));
            return(0);
         }
         
         // get the rest of the arguments
         rule.Altitude.min = atof(argv[2]);
         rule.Altitude.max = atof(argv[3]);
         rule.Altitude.mean = atof(argv[4]);
         rule.Altitude.sdev = atof(argv[5]);
         rule.AltWeight = atof(argv[6]);
         rule.adjHeights = boolify(argv[7]) ? 1 : 0;
         
         rule.Slope.min = atof(argv[8]);
         rule.Slope.max = atof(argv[9]);
         rule.Slope.mean = atof(argv[10]);
         rule.Slope.sdev = atof(argv[11]);
         rule.SlopeWeight = atof(argv[12]);
         rule.adjSlopes = boolify(argv[13]) ? 1 : 0;
         
         pLSM->addRule(rule);
         
         break;
      }
      
      case flushCommands:
      {
         pLSM->flushCommands();
         break;
      }
      
      case addCommand:
      {
         if(argc != 2)
         {
            console->printf("%s", avar("%s: command string", argv[0]));
            return(0);
         }
         pLSM->addCommand(argv[1]);
         break;
      }
      
      case parseCommands:
      {
         pLSM->parseCommands();
         break;
      }
         
      case LSCreate:
         if ( pLSM )
         {
            console->printf("LSCreate: LandScapeMapper object already exists");
            break;
         }
			{
            SimTerrain *terrain = NULL;
            SimObject *obj = mgr->findObject( SimTerrainId );
            if ( obj )
               terrain = dynamic_cast<SimTerrain*>(obj);
            if ( !terrain )
            {
               console->printf("LSCreate: Could not find object with SimTerrainId");
               break;
            }

				pLSM = new LSMapper;
			   mgr->addObject(pLSM);
				mgr->assignName(pLSM,"LandScapeMapper");
            pLSM->create( terrain );
 			}
			break;

      case LSRules:
         if ( argc == 2 )
         {
            if ( !pLSM->setRules( argv[1] ) )
               console->printf("%s", avar("LSRules: Could not load rules %s",argv[1]));
         }
         else
            console->printf("LSRules terrain.rules.dat");
         break;

      case LSTextures:
         if ( argc == 3 )
         {
            if ( !pLSM->setTextures( argv[1], argv[2] ) )
               console->printf("%s", avar("LSRules: Could not load texture files %s, %s",argv[1],argv[2]));
         }
         else
            console->printf("LSTextures terrain.dml terrain.grid.dat ");
         break;

      case LSScript:
         if ( argc == 2 )
         {
            if ( !pLSM->setScript( argv[1] ) )
               console->printf("LSScript: execScript(%s) failed", argv[1]);
         }
         else 
            console->printf("LSScript: script.pls");
         break;

      case LSApplyTextures:
         if ( !pLSM->applyTextures() )
            console->printf("LSApplyTextures: error!  Are rules.dat, grid.dat and terrain.dml loaded?");
         else
            SimTed::dataChanged = true;   // stable build: ME::Save writes only a changed terrain (1.004)
#line 263
         // original: no success arm; Starsiege has no TerrainFile to rebuild
         break;

      case LSApplyLandScape:
         if ( !pLSM->applyLandScape() )
            console->printf("LSApplyLandScape: error!  is script.pls loaded?");
         else
            SimTed::dataChanged = true;   // stable build: as LSApplyTextures
#line 269
         // original: no success arm, as above
         break;

      case LSEdit:
         if ( pLSE )
         {
            console->printf("LSDlg: LSEditor object already exists");
            break;
         }
         if ( argc == 2 )
         {
            SimCanvas *sc = dynamic_cast<SimCanvas*>(mgr->findObject(argv[1]));
            if (!sc)
            {
               console->printf("LSDlg: %s SimCanvas not found",argv[1]);
               break;
            }
            pLSE = new LSEditor();
            if ( !pLSE->create( sc, pLSM, pLSM->getLandScape(), false ) )
            {
               console->printf("LSDlg: Trouble initializing LandScape Editor");
               break;
            }
			   mgr->addObject(pLSE);
				mgr->assignName(pLSE,"LandScapeEditor");
         }
         else
            console->printf("LSDlg: SimCanvas");
         break;
   }
   return 0;
}

// helper function to convert normal and hex int's
int atoi_ex(const char * str)
{
   // check for hex
   if((str[0] == '0') && (tolower(str[1]) == 'x'))
   {
      int value = 0;
      sscanf("%x", str, &value);
      return(value);
   }
   return(atoi(str));
}

//@WRITTEN 0x00604b64 boolify
static bool boolify(const char * val)
{
   if(!stricmp(val, "0") || !stricmp(val, "false") || !stricmp(val, "f"))
      return(false);
   return(true);
}
