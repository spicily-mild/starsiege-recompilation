//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------

#include <sim.h>
#include <SimInput.h>
#include <SimInputDevice.h>
#include <simConsolePlugin.h>
#include <SimInputPlugin.h>
#include <SimTagDictionary.h>
#include <simAction.h>
#include <simResource.h>
#include <simGame.h>

#define IM_NAME          "InputManager"
#define ECHO_FILTER_NAME "InputEcho"

static char mapName[256] = {0,};

enum CallbackID
{
   NewInput,
   ListDevices,
   GetDeviceInfo,
   SaveDeviceInfo,
   Open,
   Close,
   Capture,
   Release,
   Activate,
   Deactivate,
   EditActionMap,
   NewActionMap,
   BindAction,
   BindCommand,
   Bind,
   SaveActionMap,
   Unbind,
   DefineKey,
};



//----------------------------------------------------------------------------
struct PairDef
{
   char *name;
   BYTE  type;
};

static BYTE getPairType( PairDef *table, const char *str );

// defineKey's key-name table, {name, DIK code}.  The original lookup (getPairType)
// returns the terminator's type, 0xff, for a name it does not hold.  The entries were
// EXTRACTED from the image by tools/extract_name_table.py, not transcribed from a scancode chart.
static PairDef KeyNames[] =
{
   { "KEY_ESCAPE", 0x01 },
   { "KEY_1", 0x02 },
   { "KEY_2", 0x03 },
   { "KEY_3", 0x04 },
   { "KEY_4", 0x05 },
   { "KEY_5", 0x06 },
   { "KEY_6", 0x07 },
   { "KEY_7", 0x08 },
   { "KEY_8", 0x09 },
   { "KEY_9", 0x0a },
   { "KEY_0", 0x0b },
   { "KEY_MINUS", 0x0c },
   { "KEY_EQUALS", 0x0d },
   { "KEY_BACK", 0x0e },
   { "KEY_TAB", 0x0f },
   { "KEY_Q", 0x10 },
   { "KEY_W", 0x11 },
   { "KEY_E", 0x12 },
   { "KEY_R", 0x13 },
   { "KEY_T", 0x14 },
   { "KEY_Y", 0x15 },
   { "KEY_U", 0x16 },
   { "KEY_I", 0x17 },
   { "KEY_O", 0x18 },
   { "KEY_P", 0x19 },
   { "KEY_LBRACKET", 0x1a },
   { "KEY_RBRACKET", 0x1b },
   { "KEY_RETURN", 0x1c },
   { "KEY_LCONTROL", 0x1d },
   { "KEY_A", 0x1e },
   { "KEY_S", 0x1f },
   { "KEY_D", 0x20 },
   { "KEY_F", 0x21 },
   { "KEY_G", 0x22 },
   { "KEY_H", 0x23 },
   { "KEY_J", 0x24 },
   { "KEY_K", 0x25 },
   { "KEY_L", 0x26 },
   { "KEY_SEMICOLON", 0x27 },
   { "KEY_APOSTROPHE", 0x28 },
   { "KEY_GRAVE", 0x29 },
   { "KEY_LSHIFT", 0x2a },
   { "KEY_BACKSLASH", 0x2b },
   { "KEY_Z", 0x2c },
   { "KEY_X", 0x2d },
   { "KEY_C", 0x2e },
   { "KEY_V", 0x2f },
   { "KEY_B", 0x30 },
   { "KEY_N", 0x31 },
   { "KEY_M", 0x32 },
   { "KEY_COMMA", 0x33 },
   { "KEY_PERIOD", 0x34 },
   { "KEY_SLASH", 0x35 },
   { "KEY_RSHIFT", 0x36 },
   { "KEY_MULTIPLY", 0x37 },
   { "KEY_LMENU", 0x38 },
   { "KEY_SPACE", 0x39 },
   { "KEY_CAPITAL", 0x3a },
   { "KEY_F1", 0x3b },
   { "KEY_F2", 0x3c },
   { "KEY_F3", 0x3d },
   { "KEY_F4", 0x3e },
   { "KEY_F5", 0x3f },
   { "KEY_F6", 0x40 },
   { "KEY_F7", 0x41 },
   { "KEY_F8", 0x42 },
   { "KEY_F9", 0x43 },
   { "KEY_F10", 0x44 },
   { "KEY_NUMLOCK", 0x45 },
   { "KEY_SCROLL", 0x46 },
   { "KEY_NUMPAD7", 0x47 },
   { "KEY_NUMPAD8", 0x48 },
   { "KEY_NUMPAD9", 0x49 },
   { "KEY_SUBTRACT", 0x4a },
   { "KEY_NUMPAD4", 0x4b },
   { "KEY_NUMPAD5", 0x4c },
   { "KEY_NUMPAD6", 0x4d },
   { "KEY_ADD", 0x4e },
   { "KEY_NUMPAD1", 0x4f },
   { "KEY_NUMPAD2", 0x50 },
   { "KEY_NUMPAD3", 0x51 },
   { "KEY_NUMPAD0", 0x52 },
   { "KEY_DECIMAL", 0x53 },
   { "KEY_F11", 0x57 },
   { "KEY_F12", 0x58 },
   { "KEY_F13", 0x64 },
   { "KEY_F14", 0x65 },
   { "KEY_F15", 0x66 },
   { "KEY_KANA", 0x70 },
   { "KEY_CONVERT", 0x79 },
   { "KEY_NOCONVERT", 0x7b },
   { "KEY_YEN", 0x7d },
   { "KEY_NUMPADEQUALS", 0x8d },
   { "KEY_CIRCUMFLEX", 0x90 },
   { "KEY_AT", 0x91 },
   { "KEY_COLON", 0x92 },
   { "KEY_UNDERLINE", 0x93 },
   { "KEY_KANJI", 0x94 },
   { "KEY_STOP", 0x95 },
   { "KEY_AX", 0x96 },
   { "KEY_UNLABELED", 0x97 },
   { "KEY_NUMPADENTER", 0x9c },
   { "KEY_RCONTROL", 0x9d },
   { "KEY_NUMPADCOMMA", 0xb3 },
   { "KEY_DIVIDE", 0xb5 },
   { "KEY_SYSRQ", 0xb7 },
   { "KEY_RMENU", 0xb8 },
   { "KEY_HOME", 0xc7 },
   { "KEY_UP", 0xc8 },
   { "KEY_PRIOR", 0xc9 },
   { "KEY_LEFT", 0xcb },
   { "KEY_RIGHT", 0xcd },
   { "KEY_END", 0xcf },
   { "KEY_DOWN", 0xd0 },
   { "KEY_NEXT", 0xd1 },
   { "KEY_INSERT", 0xd2 },
   { "KEY_DELETE", 0xd3 },
   { "KEY_LWIN", 0xdb },
   { "KEY_RWIN", 0xdc },
   { "KEY_APPS", 0xdd },
   { 0, 0xff }  // terminator; 0xff is the original not-found sentinel
};


//------------------------------------------------------------------------------
// A file static the original module emits ahead of init().  A key
// argument is one literal character, or a hex code read by sscanf("%x") when it is longer;
// an empty string is 0.  Its two original callers are a key-table
// case of consoleCallback that this tree does not have yet.
//@WRITTEN 0x005aac4c getKeyCode
static BYTE getKeyCode(const char *str)
{
   if (!str[0])
      return (0);
   if (str[1])
   {
      int code = 0;
      sscanf(str, "%x", &code);
      return (code);
   }
   return (str[0]);
}


//------------------------------------------------------------------------------
void SimInputPlugin::init()
{
   console->printf("SimInputPlugin");
   console->addCommand(NewInput,             "newInputManager",      this);
   console->addCommand(ListDevices,          "listInputDevices",     this);
   console->addCommand(GetDeviceInfo,        "getInputDeviceInfo",     this);
   console->addCommand(GetDeviceInfo,        "getInputDeviceInfo",     this);
   console->addCommand(SaveDeviceInfo,       "saveInputDeviceInfo",     this);
   console->addCommand(Open,                 "inputOpen",     this);
   console->addCommand(Close,                "inputClose",     this);
   console->addCommand(Capture,              "inputCapture",     this);
   console->addCommand(Release,              "inputRelease",     this);
   console->addCommand(Activate,             "inputActivate",     this);
   console->addCommand(Deactivate,           "inputDeactivate",     this);
   console->addCommand(EditActionMap,          "editActionMap", this );
   console->addCommand(NewActionMap,          "newActionMap", this );
   console->addCommand(BindAction,             "bindAction", this );
   console->addCommand(BindCommand,          "bindCommand", this );
   console->addCommand(Bind,                  "bind", this );
   console->addCommand(SaveActionMap,          "saveActionMap", this );
   console->addCommand(Unbind,                 "unbind", this );
   console->addCommand(DefineKey,              "defineKey", this );
}


//----------------------------------------------------------------------------
//@WRITTEN 0x005aae20 SimInputPlugin::startFrame
void SimInputPlugin::startFrame()
{
}

//@WRITTEN 0x005aae24 SimInputPlugin::endFrame
void SimInputPlugin::endFrame()
{
}

SimInputManager* SimInputPlugin::getInput(bool msg)
{
   SimInputManager *im = dynamic_cast<SimInputManager*>(manager->findObject(SimInputManagerId));
   if (!im && msg)
      CMDConsole::getLocked()->printf("Error: must 'newInputManager' first.");
   return (im);
}   


//------------------------------------------------------------------------------
//@WRITTEN 0x005aae88 addExtension
static void addExtension(char *name, char *ext)
{
   char *period = strrchr(name, '.');
   if (period)
   {
      if (stricmp(period, ext) != 0)
         strcat(name, ext);
   }
   else
      strcat(name, ext);
}   


//------------------------------------------------------------------------------
//@WRITTEN 0x005aaec8 writeString
static void writeString(StreamIO &s, const char *str)
{
   s.write(strlen(str), str);
}   


//----------------------------------------------------------------------------
//@WRITTEN 0x005aaee4 SimInputPlugin::consoleCallback
const char *SimInputPlugin::consoleCallback(CMDConsole *, int id,int argc,const char *argv[])
{
   argv;
   if (!manager) return "False";
   switch(id) 
   {
      //--------------------------------------
      case NewInput:
         if (argc == 1 )
         {
            SimInputManager *im = getInput(false);
            if (!im)
            {
               im = new SimInputManager;
               if (im)
               {
                  manager->addObject(im, IM_NAME);
                  return (0);
               }
            }
         }
         else
            console->printf("newInputManager");
         return "False";

      //--------------------------------------
      case Open:
         if (argc == 1 )
         {
            SimInputManager *im = getInput(false);
            if (!im)
               return "False";

            if( im->open() )  return (0);
            else              CMDConsole::getLocked()->printf("Error opening SimInputManager");
         }
         else
            console->printf("inputOpen");
         return "False";

      //--------------------------------------
      case Close:
         if (argc == 1 )
         {
            SimInputManager *im = getInput(false);
            if (!im)
               return "False";

            im->close();
            return (0);
         }
         else
            console->printf("inputClose");
         return "False";
            
      //--------------------------------------
      case ListDevices:
         if (argc == 1)
         {
            SimInputManager *im = getInput(false);
            if (!im)
               return "False";
            
            SimSet::iterator i = im->begin();
            for (; i != im->end() ; i++)
            {
               SimInputDevice *id = dynamic_cast<SimInputDevice*>(*i);
               if (id)
                  console->printf("  %s - %s (%s%s)",
                     id->getDeviceName(),
                     id->getProductName(),
                     (id->isActive() ? "active" : "deactivated"),
                     (id->isCaptured() ? "/captured" : "")
                     );
            }
            console->printf("done.");
         }
         else
            console->printf("inputListDevices");
         return "False";

      //--------------------------------------
      case GetDeviceInfo:
         if (argc == 2)
         {
            SimInputManager *im = getInput(false);
            if (!im)
               return "False";
            
            SimSet::iterator i = im->begin();
            for (; i != im->end() ; i++)
            {
               SimInputDevice *id = dynamic_cast<SimInputDevice*>(*i);
               if (id && stricmp(argv[1], id->getDeviceName())==0)
               {
                  console->printf("Device Name: %s", id->getDeviceName());
                  console->printf("Long Name: %s", id->getProductName());
                  console->printf("  type, name");
                  int i=0;
                  const SimInputDevice::ObjInfo *devObj = id->getObject(i);
                  while (devObj)
                  {
                     switch (devObj->objType)
                     {
                        case SI_UNKNOWN:  console->printf("  unknown unknown%d", devObj->objInst); break;
                        case SI_BUTTON:   console->printf("  button button%d", devObj->objInst); break;
                        case SI_POV:      console->printf("  pov pov%d", devObj->objInst); break;
                        case SI_XAXIS:    console->printf("  axis xAxis%d", devObj->objInst); break;
                        case SI_YAXIS:    console->printf("  axis yAxis%d", devObj->objInst); break;
                        case SI_ZAXIS:    console->printf("  axis zAxis%d", devObj->objInst); break;
                        case SI_RXAXIS:    console->printf("  axis RxAxis%d", devObj->objInst); break;
                        case SI_RYAXIS:    console->printf("  axis RyAxis%d", devObj->objInst); break;
                        case SI_RZAXIS:    console->printf("  axis RzAxis%d", devObj->objInst); break;
                        case SI_SLIDER:    console->printf("  slider slider%d", devObj->objInst); break;
                        case SI_KEY:   
                           {
                              const DIKCode *dik = SimInputManager::getDIK_STRUCT(devObj->objInst);
                              if (dik)
                              {
                                 if (dik->name)
                                    console->printf("  key %s", dik->name); 
                                 else if (dik->lower)
                                    console->printf("  key %c", dik->lower); 
                              }
                              else
                                 console->printf("  key unknown");
                           }
                           break;
                     }
                     devObj = id->getObject(++i);
                  }
                  return (0);   
               }
            }
            console->printf("unknown device: %s", argv[1]);
         }
         else
            console->printf("getInputDeviceInfo deviceName");
         return "False";

      //--------------------------------------
      case SaveDeviceInfo: 
         if (argc == 2)
         {
            SimInputManager *im = getInput(false);
            if (!im)
               return "False";
            FileWStream stream;
            if (!stream.open(argv[1]))
               return ("False");

            SimSet::iterator i = im->begin();
            for (; i != im->end() ; i++)
            {
               char buffer[1024];
               SimInputDevice *id = dynamic_cast<SimInputDevice*>(*i);
               if (!id)
                  continue;

               sprintf(buffer, "Device Name: %s\r\nLong Name:   %s\r\n", id->getDeviceName(), id->getProductName());
               writeString(stream,buffer);
               writeString(stream,"  Type    Name\r\n");
               writeString(stream,"  ---------------------\r\n");

               int i=0;
               const SimInputDevice::ObjInfo *devObj = id->getObject(i);
               while (devObj)
               {
                  switch (devObj->objType)
                  {
                     case SI_UNKNOWN:  sprintf(buffer,"  unknown unknown%d\r\n", devObj->objInst); break;
                     case SI_BUTTON:   sprintf(buffer,"  button  button%d\r\n", devObj->objInst); break;
                     case SI_POV:      sprintf(buffer,"  pov     povx%d\r\n"
                                                      "  pov     povy%d\r\n", devObj->objInst, devObj->objInst); break;
                     case SI_XAXIS:    sprintf(buffer,"  axis    xAxis%d\r\n", devObj->objInst); break;
                     case SI_YAXIS:    sprintf(buffer,"  axis    yAxis%d\r\n", devObj->objInst); break;
                     case SI_ZAXIS:    sprintf(buffer,"  axis    zAxis%d\r\n", devObj->objInst); break;
                     case SI_RXAXIS:   sprintf(buffer,"  axis    RxAxis%d\r\n", devObj->objInst); break;
                     case SI_RYAXIS:   sprintf(buffer,"  axis    RyAxis%d\r\n", devObj->objInst); break;
                     case SI_RZAXIS:   sprintf(buffer,"  axis    RzAxis%d\r\n", devObj->objInst); break;
                     case SI_SLIDER:   sprintf(buffer,"  slider  slider%d\r\n", devObj->objInst); break;
                     case SI_KEY:   
                        {
                           const DIKCode *dik = SimInputManager::getDIK_STRUCT(devObj->objInst);
                           if (dik)
                           {
                              if (dik->name)
                                 sprintf(buffer,"  key    \"%s\"\r\n", dik->name); 
                              else if (dik->lower)
                                 sprintf(buffer,"  key    \"%c\"\r\n", dik->lower); 
                           }
                           else
                              strcpy(buffer, "  key    Unknown\r\n");
                        }
                        break;
                  }
                  writeString(stream,buffer);
                  devObj = id->getObject(++i);
               }
               writeString(stream,"\r\n");
            }
         }
         else
            Console->printf("saveInputDeviceInfo( filename );");
         break;

      //--------------------------------------
      case Capture:
         if (argc == 1)
         {
            SimInputManager *im = getInput(false);
            if (!im)
               return "False";
            im->capture();
         }
         else
            console->printf("inputCapture");
         return "False";

      //--------------------------------------
      case Release:
         if (argc == 1)
         {
            SimInputManager *im = getInput(false);
            if (!im)
               return "False";
            im->release();
         }
         else
            console->printf("inputRelease");
         return "False";


      //--------------------------------------
      case Activate:
         if (argc == 2)
         {
            SimInputManager *im = getInput(false);
            if (!im)
               return "False";
            
            if (stricmp(argv[1], "all") == 0)
            {
               im->activate(SI_ANY, SI_ANY);
               return (0);
            }

            SimSet::iterator i = im->begin();
            for (; i != im->end() ; i++)
            {
               SimInputDevice *id = dynamic_cast<SimInputDevice*>(*i);
               if (id && stricmp(argv[1], id->getDeviceName())==0)
               {
                  id->activate();
                  return (0);
               }
            }
            console->printf("unknown device: %s", argv[1]);
         }
         console->printf("inputActivate {[all/joystick/mouse/keyboard/device][0-n]}");
         return "False";

      //--------------------------------------
      case Deactivate:
         if (argc == 2)
         {
            SimInputManager *im = getInput(false);
            if (!im)
               return "False";
            
            SimSet::iterator i = im->begin();
            for (; i != im->end() ; i++)
            {
               SimInputDevice *id = dynamic_cast<SimInputDevice*>(*i);
               if (id && stricmp(argv[1], id->getDeviceName())==0)
               {
                  id->deactivate();
                  return (0);
               }
            }
            console->printf("unknown device: %s", argv[1]);
         }
         console->printf("inputDeactivate {[joystick/mouse/keyboard/device][0-n]}");
         return "False";

      //--------------------------------------
      case Bind:
      {
         if (argc > 4)
         {
            Resource<SimActionMap> hMap = SimResource::get( manager )->load( SimGameActionMapName );
            if (!(bool)hMap)
            {
               console->printf( "bind error: No SimGame action map!!");
               return 0;
            }
            argc--; argv++;
            int to = 0;
            for (; to < argc; to++)
               if (stricmp(argv[to], "to") == 0)
                  break;
            SimInputEvent event;
            SimActionEvent action;
            BitSet32 flags;
            if (parseSimInputEvent( to, argv, &event ))
            {
               to++;
               action.consoleCommand = new char[strlen(argv[to]) + 1];
               strcpy(action.consoleCommand, argv[to]);
               hMap->mapEvent( &event, &action, flags );
            }
            else
               console->printf( "bind event TO command - error: malformed 'Device section'." );
         }
         else
         {
            console->printf( "bind keyboard[0-n] [make, break] {ctrl, alt, shift} {ascii, keyName}");
            console->printf( "bind joystick[0-n] [make, break] {ctrl, alt, shift} button[0-n]");
            console->printf( "bind joystick[0-n] move[x,y,z,r,u,v] ");
            console->printf( "bind mouse[0-n] [make, break] {ctrl, alt, shift} button[0-n]");
            console->printf( "bind mouse[0-n] move[x,y,z,r,u,v] ");
         }
         return "False";
      }
      case Unbind:
      {
         SimInputEvent event;
         if (argc > 3)
         {
            Resource<SimActionMap> hMap = SimResource::get( manager )->load( SimGameActionMapName );
            if ((bool)hMap)
            {
               if (parseSimInputEvent( 3, ++argv, &event ))
               {
                  hMap->unmapEvent( &event );
                  return "true";
               }
               console->printf( "unbind: parse error" );
            }
            else
               console->printf( "unbind error: no SimGame action map" );
         }
         else
         {
            console->printf( "unbind keyboard[0-n] [make, break] {ctrl, alt, shift} {ascii, key}");
            console->printf( "unbind joystick[0-n] [make, break] {ctrl, alt, shift} button[0-N]");
            console->printf( "unbind joystick[0-n] move[x,y,z,r,u,v] ");
            console->printf( "unbind mouse[0-n]    [make, break] {ctrl, alt, shift} button[0-N]");
            console->printf( "unbind mouse[0-n]    move[x,y,z,r,u,v] ");
         }
         return "false";
      }
      case BindCommand:
      {
         if (argc > 4)
         {
            Resource<SimActionMap> hMap = SimResource::get( manager )->load( mapName );
            if (!(bool)hMap)
            {
               console->printf( "bindAction error: must call 'editActionMap' or 'newActionMap' first. (%s)", mapName );
               return 0;
            }
            argc--; argv++;
            int to = 0;
            for (; to < argc; to++)
               if (stricmp(argv[to], "to") == 0)
                  break;
            SimInputEvent event;
            SimActionEvent action;
            BitSet32 flags;
            if (parseSimInputEvent( to, argv, &event ))
            {
               to++;
               action.consoleCommand = new char[strlen(argv[to]) + 1];
               strcpy(action.consoleCommand, argv[to]);
               hMap->mapEvent( &event, &action, flags );
            }
            else
               console->printf( "bindCommand event TO command - error: malformed 'Device section'." );
         }
         else
         {
            console->printf( "bindCommand keyboard[0-n] [make, break] {ctrl, alt, shift} {ascii, keyName}");
            console->printf( "bindCommand joystick[0-n] [make, break] {ctrl, alt, shift} button[0-n]");
            console->printf( "bindCommand joystick[0-n] move[x,y,z,r,u,v] ");
            console->printf( "bindCommand mouse[0-n] [make, break] {ctrl, alt, shift} button[0-n]");
            console->printf( "bindCommand mouse[0-n] move[x,y,z,r,u,v] ");
         }
         return "False";
      }
      case BindAction:
      {
         int _argc = argc;
         const char **_argv = argv;
         if (argc > 4)
         {
            Resource<SimActionMap> hMap = SimResource::get( manager )->load( mapName );
            if (!(bool)hMap)
            {
               console->printf( "bindAction error: must call 'editActionMap' or 'newActionMap' first. (%s)", mapName );
               return 0;
            }

            argc--; argv++;
            int to = 0;
            for (; to < argc; to++)
               if (stricmp(argv[to], "to") == 0)
                  break;

            SimInputEvent event;
            SimActionEvent action;
            BitSet32 flags;
            if (parseSimInputEvent( to, argv, &event ))
            {
               to++;
               if(parseSimActionEvent( argc - to, &argv[ to ], &action, &flags ))
                  hMap->mapEvent( &event, &action, flags );
               else
               {
                  char buf[256] = "-->bindAction ";
                  for (int i=0; i<_argc; i++)
                  {
                     strncat(buf, _argv[i], sizeof(buf) - 2 - strlen(buf));   // stable build: bounded
                     strcat(buf, " "); if (strlen(buf) > sizeof(buf) - 3) break;
                  }

                  console->printf( "bindAction event TO action - error: malformed 'TO section'." );
                  console->printf( "%s", buf );
                  return 0;
               }
            }
            else
            {
               char buf[256] = "-->bindAction ";
               for (int i=0; i<_argc; i++)
               {
                  strncat(buf, _argv[i], sizeof(buf) - 2 - strlen(buf));   // stable build: bounded
                  strcat(buf, " "); if (strlen(buf) > sizeof(buf) - 3) break;
               }

               console->printf( "bindAction event TO action - error: malformed 'Device section'." );
               console->printf( "%s", buf );
               return 0;
            }
         }
         else
         {
            console->printf( "bindAction keyboard[0-n] [make, break] {ctrl, alt, shift} {ascii, keyName}");
            console->printf( "bindAction joystick[0-n] [make, break] {ctrl, alt, shift} button[0-n]");
            console->printf( "bindAction joystick[0-n] move[x,y,z,r,u,v] ");
            console->printf( "bindAction mouse[0-n] [make, break] {ctrl, alt, shift} button[0-n]");
            console->printf( "bindAction mouse[0-n] move[x,y,z,r,u,v] ");
         }
         return "False";
      }

      //--------------------------------------
      case EditActionMap:
      {
         if (argc == 2)
         {
            strncpy(mapName, argv[1], 240); mapName[240] = 0;   // stable build: bounded
            addExtension(mapName, ".sae");
            ResourceManager *rm = SimResource::get( manager );
            ResourceObject *obj = rm->find( mapName );
            if ( !obj  ||  !obj->resource )
                rm->add( ResourceType::typeof( ".sae" ), mapName, new SimActionMap );
         }
         else
            mapName[0] = 0;
         return "False";
      }


      //--------------------------------------
      case NewActionMap:
      {
         if (argc == 2)
         {
            strncpy(mapName, argv[1], 240); mapName[240] = 0;   // stable build: bounded
            addExtension(mapName, ".sae");
            ResourceManager *rm = SimResource::get( manager );
            ResourceObject *obj = rm->find( mapName );
            if ( !obj  ||  !obj->resource )
                rm->add( ResourceType::typeof( ".sae" ), mapName, new SimActionMap , true);
            else
               static_cast<SimActionMap*>(obj->resource)->clear();
         }
         else
            mapName[0] = 0;
         return "False";
      }

      //--------------------------------------
      case SaveActionMap:
      {
         if (argc > 2)
         {
            FileWStream s;
            char file[256];
            char name[256];
            strncpy(file, argv[1], 240); file[240] = 0;   // stable build: bounded
            addExtension(file, ".cs");
            Resource<SimActionMap> hTemp;
            for (int i=2; i<argc; i++)
            {
               if (s.getStatus() == STRM_CLOSED)
                  if ( !s.open(file) )
                  {
                     console->printf("%s", avar("Error creating file '%s'", file));
                     return (0);   
                  }

               strncpy(name, argv[i], 240); name[240] = 0;
               addExtension(name, ".sae");
               hTemp = SimResource::get( manager )->load( name );
               if ((bool)hTemp)
               {
                  sprintf(file,"NewActionMap(\"%s\");\n", name);
                  s.write(strlen(file), file);
                  writeActionMap(s, hTemp);
               }
               else
                  console->printf("%s", avar("Unknown map '%s'", name));
            }   
         }
         else
            console->printf("saveactionMap filename.cs mapname1 {mapname2 ...}");
         return "False";
      }

      //--------------------------------------
      case DefineKey:
      {
         if (argc == 5)
         {
            BYTE key = getPairType( KeyNames, argv[1] );
            if (key == 0xff)
            {
               console->printf( "%s", avar( "defineKey: unknown key '%s'", argv[1] ) );
               return "False";
            }
            DIKCodeList[key].lower = getKeyCode( argv[2] );
            DIKCodeList[key].upper = getKeyCode( argv[3] );
            if (argv[4][0])
               DIKCodeList[key].name = (char *) stringTable.insert( argv[4], false );
            else
               DIKCodeList[key].name = 0;
         }
         else
         {
            console->printf( "defineKey expected 4 parameters" );
            console->printf( "defineKey key lowercase_ascii uppercase_ascii str_name" );
         }
         return "False";
      }

   }
   return (0);
}




static PairDef DeviceTypes[] = 
{
   { "keyboard",  SI_KEYBOARD },
   { "mouse",     SI_MOUSE },
   { "joystick",  SI_JOYSTICK },
   { "device",    SI_DEVICE },
   { 0,           0 }
};

static PairDef ActionTypes[] =
{
   { "make",      SI_MAKE },
   { "break",     SI_BREAK },
   { "move",      SI_MOVE },
   { 0,           0 }
};   

static PairDef ObjTypes[] =
{
   { "xaxis",     SI_XAXIS },
   { "yaxis",     SI_YAXIS },
   { "zaxis",     SI_ZAXIS },
   { "rxaxis",    SI_RXAXIS },
   { "ryaxis",    SI_RYAXIS },
   { "rzaxis",    SI_RZAXIS },
   { "slider",    SI_SLIDER },
   { "pov",       SI_POV },
   { "xpov",      SI_XPOV },
   { "ypov",      SI_YPOV },
   { "upov",      SI_UPOV },
   { "dpov",      SI_DPOV },
   { "lpov",      SI_LPOV },
   { "rpov",      SI_RPOV },
   { "button",    SI_BUTTON },
   { "key",       SI_KEY },
   { 0,           0 }
};   

static PairDef ModifierTypes[] =
{
   { "shift",     SI_SHIFT },
   { "control",   SI_CTRL },
   { "alt",       SI_ALT },
   { "l_shift",   SI_LSHIFT },
   { "r_shift",   SI_RSHIFT },
   { "l_control", SI_LCTRL },
   { "r_control", SI_RCTRL },
   { "l_alt",     SI_LALT },
   { "r_alt",     SI_RALT },
   { 0,           0 }
};   

//------------------------------------------------------------------------------
// The lookup is an EXACT, case-blind match (stricmp), not
// the drop's prefix match (strnicmp over the table name's length).  The device and object
// lookups that carry an instance number strip it first (getTypeName).
//@WRITTEN 0x005acab8 getPairType
static BYTE getPairType( PairDef *table, const char *str )
{
   for(;table->name; table++)
      if (stricmp( str, table->name ) == 0)
         break;
   return (table->type);
}


//------------------------------------------------------------------------------
// Copies the argument into a 128-byte static buffer,
// and cuts the trailing decimal digits
// off, so "joystick1" looks up as "joystick".  Returns the buffer.
//@WRITTEN 0x005acae0 getTypeName
static char* getTypeName( const char *str )
{
   static char buffer[128];
   strcpy(buffer, str);
   char *end = buffer + strlen(str);
   do {
      end--;
   }while (*end >= '0' && *end <= '9');
   end++;
   *end = 0;
   return (buffer);
}


//------------------------------------------------------------------------------
static char* getPairStr( PairDef *table, BYTE type )
{
   for(;table->name; table++)
      if (table->type == type)
         break;
   return (table->name);
}   


//------------------------------------------------------------------------------
//@WRITTEN 0x005acb48 getInst
static BYTE getInst( const char *str )
{
   const char *end = str+strlen(str);
   do {
      end--;
   }while (*end >= '0' && *end <= '9');
   end++;
   return (*end ? atoi(end) : 0);
}   


//------------------------------------------------------------------------------
//@WRITTEN 0x005acb7c getModifiers
static void getModifiers( int &argc, const char **&argv, SimInputEvent *event )
{
   event->modifier = 0;
   for (;argc; argc--, argv++)
   {
      BYTE val = getPairType(ModifierTypes, *argv);
      if (!val)
         break;
      event->modifier |= val;   
   }
}   


//------------------------------------------------------------------------------
static void getModifiers( char *buffer, BYTE flags )
{
   PairDef *table = ModifierTypes;
   for(;table->name; table++)
      if ( (flags & table->type) == table->type)
      {
         strcat(buffer, avar("%s, ", table->name));
         flags &= ~table->type;
      }
}   

char *SimInputPlugin::buildConsoleCommand(int argc, const char **argv)
{
   int dstlen = 0;
   int i;
   for(i = 0; i < argc; i++)
      dstlen += strlen(argv[i]);
   char *comstr = new char[dstlen + 1];
   char *ret = comstr;
   ret[0] = 0;

   for(i = 0; i < argc; i++)
   {
      if(strchr(argv[i], ' '))
      {
         strcat(comstr, "\"");
         strcat(comstr, argv[i]);
         strcat(comstr, "\" ");
      }
      else
      {
         strcat(comstr, argv[i]);
         strcat(comstr, " ");
      }
   }
   return ret;
}

//------------------------------------------------------------------------------
bool SimInputPlugin::parseSimInputEvent(int argc, const char *argv[], SimInputEvent *event)
{
   // argument format:
   // bindAction keyboard[0-n] [make, break] {ctrl, alt, shift} {ascii, keyName}
   // bindAction joystick[0-n] [make, break] {ctrl, alt, shift} button[0-n]
   // bindAction joystick[0-n] move[x,y,z,r,u,v] 
   // bindAction mouse[0-n] [make, break] {ctrl, alt, shift} button[0-n]
   // bindAction mouse[0-n] move[x,y,z,r,u,v] 

   if (!argc) return (false);

   // get device type/inst
   event->deviceType = getPairType(DeviceTypes, getTypeName(*argv));
   event->deviceInst = getInst(*argv);
   argc--; argv++;
   if (!argc || event->deviceType == 0) return (false);

   // get action
   event->action = getPairType(ActionTypes, *argv);
   if (event->action == SI_MAKE || event->action == SI_BREAK)
   {
      argc--; 
      argv++;
   }
   if (!argc) return (false);

   // get modifier keys
   getModifiers(argc, argv, event);
   
   // check if we want an event from this modifier key
   if( !argc ) 
   {
      // has to be keyboard - make or break
      if( ( event->deviceType != SI_KEYBOARD ) || 
         ( ( event->action != SI_MAKE ) && 
         ( event->action != SI_BREAK ) ) )
         return( false );
      
      // check if we are wanting the control/alt/shift key's bound
      // -- individual r/l[key] are grabbed through the getDIK_CODE below
      switch( event->modifier )
      {
         case SI_SHIFT:
         case SI_ALT:
         case SI_CTRL:
         
            // set as a key and as an invalid entry into the 
            // keyboard list 
            event->objType = SI_KEY;
            event->objInst = 0;
            
            return( true );
            
         default:
            return( false );
      }
   }

   // process button, key or axis
   switch ( event->action )
   {
      case SI_MAKE:
      case SI_BREAK:
         if (strnicmp("button", *argv, 6) == 0)
         {  // was a button
            event->objType = SI_BUTTON;
            event->objInst = getInst(*argv);
         }
         else if (strlen(*argv) >= 4 && strnicmp("pov", *argv+1, 3) == 0)
         {  // was POV button
            event->objType = getPairType(ObjTypes, getTypeName(*argv));
            event->objInst = getInst(*argv);
         }
         else 
         {  // was a key
            event->objType = SI_KEY;
            if (strlen(*argv) == 1)
            {  // ascii key
               event->objInst = SimInputManager::getDIK_CODE( **argv );
               if (!event->objInst)
                  return (false);
            }
            else
            {  // string key name
               event->objInst = SimInputManager::getDIK_CODE( *argv );
               if (!event->objInst)
                  return (false);
            }
         }
         break;

      case SI_MOVE:
      default:
         {
            // must have been an object and not an action
            event->action  = SI_MOVE;
            event->objType = getPairType(ObjTypes, getTypeName(*argv));
            event->objInst = getInst(*argv);
            if (!event->objType)
               return (false);
         }
         break;
   }
   return (true);
}   


//------------------------------------------------------------------------------
static struct ActionFlagDef
{
    char  *name;
    Int32  flag;
}ActionFlag[] = 
{
    { "None",     SimActionFlagNone },
    { "Value",    SimActionFlagValue },
    { "Flip",     SimActionFlagFlip },
    { "Center",   SimActionFlagCenter },
    { "Square",   SimActionFlagSquare },
    { "Cube",     SimActionFlagCube },
    { "DeadZone", SimActionFlagDeadZone },
    { "Scale",    SimActionFlagScale }
};
#define NUM_ACTION_FLAGS ( sizeof(ActionFlag)/sizeof(ActionFlagDef) )


//------------------------------------------------------------------------------
bool SimInputPlugin::parseSimActionEvent(int argc, const char *argv[], SimActionEvent *action, BitSet32 *flags)
{
   if (!argc) return (false);

   action->action = atoi(*argv);
   if (!action->action) return (false);
   argc--; argv++;

   flags->clear();
   action->fValue = 0.0f;
   action->deadZone = 0.0f;
   action->scale = 1.0f;

   if (argc)
   {
      if (sscanf(*argv, "%f", &action->fValue))
      {
         flags->set(SimActionFlagValue);
         argc--; argv++;
      }
   }
   
   for (; argc; argc--, argv++)
   {
      int i;
      for (i=0; i<NUM_ACTION_FLAGS; i++)
      {
         if (stricmp(*argv, ActionFlag[i].name) == 0)
         {
            flags->set( ActionFlag[i].flag );

            // An extra argument for these guys
            if (ActionFlag[i].flag == SimActionFlagDeadZone) 
            {
               if (!--argc)
                  return false;

               float f = float(atof(*++argv));
               f = min (f, 1.f);

               action->deadZone = max(f, 0.0f);
            }
            else if (ActionFlag[i].flag == SimActionFlagScale) 
            {
               if (!--argc)
                  return false;

               float f = float(atof(*++argv));
               f = min (f, 1.f);

               action->scale = max(f, 0.0f);
            }

            break;
         }
      }
      if (i==NUM_ACTION_FLAGS)
         return (false);
   }

   return (true);
}   


extern void expandEscape(char *dest, const char *src);

//------------------------------------------------------------------------------
bool SimInputPlugin::writeActionMap(StreamIO &s, SimActionMap *actionMap)
{
   SimActionMap::Map::iterator i = actionMap->map.begin();
   for (; i != actionMap->map.end(); i++)
   {
      static char buffer[65536 + 2560];   // stable build: the whole command, avar() stops at 1023

      if(i->action.consoleCommand)
         strcpy(buffer, "bindCommand(");
      else
         strcpy(buffer, "bindAction(");
      strcat(buffer, avar("%s%d, ",
          getPairStr(DeviceTypes, i->event.deviceType),
          i->event.deviceInst) );

      if (i->event.action == SI_MAKE || i->event.action == SI_BREAK)
      {
         //ISA key
         strcat(buffer, avar("%s, ", getPairStr(ActionTypes, i->event.action)) );
         getModifiers(buffer, i->event.modifier);
         if (i->event.objType == SI_KEY)
         {
            // check for a modifier
            if( i->event.objInst )
            {
               const DIKCode *code = SimInputManager::getDIK_STRUCT(i->event.objInst);
               if (code->name)
                  strcat(buffer, avar("\"%s\", ", code->name ));
               else
               {
                  // check for backslash
                  if(code->lower == '\\')
                     strcat(buffer,"\"\\\\\", ");
                  else
                     strcat(buffer, avar("\"%c\", ", code->lower ));
               }
            }
         }
         else
         {
            // ISA button
            strcat( buffer, avar("%s%d, ",
               getPairStr(ObjTypes, i->event.objType),
               i->event.objInst ) );
         }
      }
      else
      {
            // ISA move object
            strcat( buffer, avar("%s%d, ",
               getPairStr(ObjTypes, i->event.objType),
               i->event.objInst ) );
      }

      strcat(buffer, "TO, ");
      if(i->action.consoleCommand)
      {
         static char tbuf[65536];   // stable build: was 1024, a letter may take 4 places
         tbuf[0] = 0; if (strlen(i->action.consoleCommand) < 16000) expandEscape(tbuf, i->action.consoleCommand);
         strcat(buffer, "\""); strcat(buffer, tbuf); strcat(buffer, "\"");
      }
      else
      {      
         strcat(buffer, SimTagDictionary::getDefineString(i->action.action));

         BitSet32 flags = i->flags;
         if (flags.test(SimActionFlagValue))
            strcat(buffer, avar(", %f", i->action.fValue));

         for (int n=0; n<NUM_ACTION_FLAGS; n++)
            if (flags.test(ActionFlag[n].flag) && !flags.test(SimActionFlagValue)) {
               strcat(buffer, avar(", %s", ActionFlag[n].name));
               if (ActionFlag[n].flag == SimActionFlagScale)
                  strcat(buffer, avar(", %f", i->action.scale));
               else
                  if (ActionFlag[n].flag == SimActionFlagDeadZone)
                     strcat(buffer, avar(", %f", i->action.deadZone));
            }
      }
      strcat(buffer, ");\r\n");
      s.write( strlen(buffer), buffer );
   }      
   return (true);
}   
