#include "console.h"
#include "ast.h"
#include "talgorithm.h"
#include "stdio.h"
#include "stdlib.h"
#include "resManager.h"
#include "m_qsort.h"
#include "consoleInternal.h"
#include "streamio.h"
#include "filstrm.h"

AliasDictionary aliasDictionary;
ExprEvalState gEvalState;
StmtNode *statementList;
extern void SetScanBuffer(const char *sb, const char *fn);
extern int CMDparse();
extern void CMD_reset();
extern int gCMDScanOverflow;
#line 18

static char scratchBuffer[16384];   // stable build: was 1024 with no bound in strcat()
// stable build: two chunkers so the in-memory log can be bounded ($Console::logBufferLimit, see trimConsoleLog)
static DataChunker consoleLogChunkers[2];
static int consoleLogChunkerCur = 0;
#define consoleLogChunker (consoleLogChunkers[consoleLogChunkerCur])
#line 21
// Unproven: the engine headers are identical to Tribes' here; kept because every unit before PlayerManager.cpp must
// complete Vector<const char *> (it is the original's instance there) and this does it without changing code.
Vector<const char *> consoleLog;
bool CMDConsole::updateMetrics = false;
static bool logBufferEnabled=true;
// stable build: $Console::logBufferLimit, the most lines the in-memory console log (the ~ console's scroll-back)
// keeps on a client or listen server; 0 = unbounded as in retail 1.000 (0x5D4308) and 1.004, where every console
// line stays in memory for the whole process.  A dedicated server turns the buffer off (main.cpp).
static int logBufferLimit = 10000;
#line 26
int CMDConsole::printLevel = 1;
static FileRWStream consoleLogFile(false);
static const char *defLogFileName = "console.log";
static int consoleLogMode = 0; // default to no logging

//@WRITTEN 0x005e2738 c_cls
static const char *c_cls(CMDConsole *, int, int , const char **)
{
   consoleLogChunkers[0].freeBlocks();   // stable build: both chunkers (trimConsoleLog)
   consoleLogChunkers[1].freeBlocks();
#line 35
   consoleLog.setSize(0);
   return "True";
};

static const char * prependDollar ( const char * name )
{
   if(name[0] != '$'){
      int   len = strlen(name);
      AssertFatal(len < sizeof(scratchBuffer)-2, "CONSOLE: name too long");
      scratchBuffer[0] = '$';
      memcpy(scratchBuffer + 1, name, len + 1);
      name = scratchBuffer;
   }
   return name;
}

extern int executeBlock(StmtNode *block, ExprEvalState *state);

enum Commands
{
   SETLOGMODE  = 1,
};    // CANNOT exceed 99 Commands, SimGame starts at 100!  


class ResourceTypeConsoleScript: public ResourceType
{
  public:   
   ResourceTypeConsoleScript(const char *ext = ".cs") :
	ResourceType( ResourceType::typeof(ext) )  { }
   void* construct(StreamIO *stream,int);
   void destruct(void *p);
};

static ResourceTypeConsoleScript			_rescon(".cs");

//@WRITTEN 0x005e27a4 ResourceTypeConsoleScript::construct
void* ResourceTypeConsoleScript::construct(StreamIO *stream, int size)
{
   ConsoleScript *ret = new ConsoleScript;
   ret->data = new BYTE[size+1];
   stream->read(size, ret->data);
   ret->data[size] = 0; // null terminate the buffer
   ret->size = size;
   return (void*) ret;
}

//@WRITTEN 0x005e27f8 ResourceTypeConsoleScript::destruct
void ResourceTypeConsoleScript::destruct(void *p)
{
   delete (ConsoleScript *) p;
}


CMDConsole* Console = NULL;

//------------------------------------------------------------------------------
// stable build (math-error freeze fix): the game's own _matherr.
// Borland's RTL calls _matherr for every math error (acos/asin outside [-1, 1], sqrt of a negative,
// atan2( 0, 0 ), pow/exp overflow, ...). Retail 1.004 links the RTL default (MATHERR.C in CW32MT.LIB),
// which returns 0 for DOMAIN, SING, OVERFLOW, PLOSS and STACKFAULT, so __matherr (_MATHERR.C) sets errno
// and opens a MODAL box ("acos: DOMAIN error"): the game froze in a 192-AI City run until it was clicked.
// This one keeps the default results (UNDERFLOW flushed to 0, TLOSS ignored, both silent as before; every
// other kind keeps the value the RTL function passed in e->retval and the errno __matherr would set) and
// returns 1 (resolved), so no box ever opens. Each error kind of each function is reported on the console,
// rate-limited: the first MATHERR_FIRST lines, then one every MATHERR_EVERY errors, as
//    MATHERR: <fun> <DOMAIN|SING|...> arg <arg1> count <n> (arg2 <arg2>, returns <retval>)
// Before the console exists the line only goes to gMathErrLastLine (for a debugger), never to a box.
// No switch: a modal box that freezes the game is never wanted. Override mechanism: c0w32 passes the
// EXE's _matherr/_matherrl to _initmatherr (BC5 RTL STARTUP.C, C0NT.ASM), so this definition replaces the
// library's; math.h (BC5.02) declares both as int _RTLENTRY _matherr( struct exception * ).
//------------------------------------------------------------------------------
#include <math.h>
#include <errno.h>

#define MATHERR_FIRST   5
#define MATHERR_EVERY   1000
#define MATHERR_SLOTS   32

struct MathErrSlot
{
   const char     *fun;
   int            type;
   unsigned long  count;
};

static MathErrSlot gMathErrSlots[ MATHERR_SLOTS ];
static char gMathErrLastLine[ 192 ];
static bool gMathErrBusy = false;

static const char *mathErrKind( int type )
{
   switch( type )
   {
      case DOMAIN:     return "DOMAIN";
      case SING:       return "SING";
      case OVERFLOW:   return "OVERFLOW";
      case UNDERFLOW:  return "UNDERFLOW";
      case TLOSS:      return "TLOSS";
      case PLOSS:      return "PLOSS";
#ifndef __clang__   // stable build: MinGW's math.h has no STACKFAULT (the port never reports kind 7)
      case STACKFAULT: return "STACKFAULT";
#endif
   }
   return "UNKNOWN";
}

static void mathErrReport( const char *fun, int type, double arg1, double arg2, double retval )
{
   if( gMathErrBusy )   // an error inside the report itself: counted nowhere, never recursive
      return;
   gMathErrBusy = true;
   if( !fun )
      fun = "?";
   MathErrSlot *slot = &gMathErrSlots[ MATHERR_SLOTS - 1 ];   // the last slot takes the overflow
   for( int i = 0; i < MATHERR_SLOTS; i++ )
   {
      MathErrSlot &s = gMathErrSlots[ i ];
      if( s.count == 0 )
      {
         s.fun = fun;
         s.type = type;
         slot = &s;
         break;
      }
      if( s.type == type && ( s.fun == fun || strcmp( s.fun, fun ) == 0 ) )
      {
         slot = &s;
         break;
      }
   }
   slot->count++;
   if( slot->count <= MATHERR_FIRST || ( slot->count % MATHERR_EVERY ) == 0 )
   {
      sprintf( gMathErrLastLine, "MATHERR: %.32s %s arg %g count %lu (arg2 %g, returns %g)",
               fun, mathErrKind( type ), arg1, slot->count, arg2, retval );
      if( Console )
         Console->printf( "%s", gMathErrLastLine );
   }
   gMathErrBusy = false;
}

#ifdef __clang__
// stable build, clang build: the port's math routines (port/compat/borland_float.c port_matherr, the
// stand-in of Borland's __matherr) call this through port_matherr_log, which port_start_1004 points here, instead
// of the 1.004 modal box (port_error_message). Same filter as _matherr below: UNDERFLOW and TLOSS never get here
// (port_matherr resolves them silently, as the RTL default), the result and errno are already set by port_matherr.
extern "C" void __cdecl ssMathErrLog( int type, const char *name, double arg1, double arg2, double retval )
{
   mathErrReport( name, type, arg1, arg2, retval );
}
#else
extern "C" int _RTLENTRY _matherr( struct exception *e )
{
   if( e->type == UNDERFLOW )   // the RTL default: flush to 0, silent
   {
      e->retval = 0;
      return 1;
   }
   if( e->type == TLOSS )       // the RTL default: ignore, silent
      return 1;
   mathErrReport( e->name, e->type, e->arg1, e->arg2, e->retval );
   errno = ( e->type == OVERFLOW || e->type == SING ) ? ERANGE : EDOM;   // as __matherr sets it after a 0
   return 1;                    // resolved: __matherr returns e->retval and opens no box
}

extern "C" int _RTLENTRY _matherrl( struct _exceptionl *e )
{
   if( e->type == UNDERFLOW )
   {
      e->retval = 0;
      return 1;
   }
   if( e->type == TLOSS )
      return 1;
   mathErrReport( e->name, e->type, (double) e->arg1, (double) e->arg2, (double) e->retval );
   errno = ( e->type == OVERFLOW || e->type == SING ) ? ERANGE : EDOM;
   return 1;
}
#endif

#line 90
//@WRITTEN 0x005e2814 c_sqrt
static const char *c_sqrt(CMDConsole *, int, int argc, const char **argv)
{
   if(argc < 2)
      return "0";
   sprintf(scratchBuffer, "%g", sqrt(atof(argv[1])));
   return scratchBuffer;
}

//@WRITTEN 0x005e2860 c_floor
static const char *c_floor(CMDConsole *, int, int argc, const char **argv)
{
   if(argc < 2)
      return "0";
   sprintf(scratchBuffer, "%d", int(atof(argv[1])));
   return scratchBuffer;
}

//@WRITTEN 0x005e28a0 c_echo
static const char *c_echo(CMDConsole *console, int, int argc, const char **argv)
{
   scratchBuffer[0] = 0;
   for(int i = 1; i < argc; i++)
      strncat(scratchBuffer, argv[i], sizeof(scratchBuffer) - 1 - strlen(scratchBuffer));   // stable build: bounded (was strcat into 1024)

   console->printf("%s", scratchBuffer);
   return "True";
}

//@WRITTEN 0x005e2900 c_dbecho
static const char *c_dbecho(CMDConsole *console, int, int argc, const char **argv)
{
   scratchBuffer[0] = 0;
   if (argc > 1)
   {
      int dblevel =  atoi(argv[1]);
      argc--; argv++;
      for(int i = 1; i < argc; i++)
         strncat(scratchBuffer, argv[i], sizeof(scratchBuffer) - 1 - strlen(scratchBuffer));   // stable build: bounded

      console->dbprintf(dblevel, "%s", scratchBuffer);
   }
   return "True";
}

//@WRITTEN 0x005e297c c_strcat
static const char *c_strcat(CMDConsole *, int, int argc, const char **argv)
{
   scratchBuffer[0] = 0;
   for(int i = 1; i < argc; i++)
      strncat(scratchBuffer, argv[i], sizeof(scratchBuffer) - 1 - strlen(scratchBuffer));   // stable build: bounded

   return scratchBuffer;
}

//@WRITTEN 0x005e29c0 c_quit
static const char *c_quit(CMDConsole *, int, int, const char **)
{
   PostQuitMessage(0);
   return NULL;
}

//@WRITTEN 0x005e29d0 c_exec
static const char *c_exec(CMDConsole *, int, int argc, const char **argv)
{
   if(argc != 2)
   {
      Console->printf("exec(filename);");
      return "False";
   }
   char scriptFileName[512];
   if(strlen(argv[1]) > 500) return "False"; strcpy(scriptFileName, argv[1]);   // stable build: bounded
   if(!strstr(scriptFileName, ".cs") && 
      !strstr(scriptFileName, ".mis") &&
      !strstr(scriptFileName, ".dsc") &&
      !strstr(scriptFileName, ".mac"))
      strcat(scriptFileName, ".cs");

   Resource<ConsoleScript> cs;
   cs = Console->getResourceManager()->load(scriptFileName);
   if(!bool(cs) || cs->size == 0)
   {
      Console->printf("exec: invalid script file %s.", scriptFileName);
      return "False";
   }
   Console->printf("Executing %s.", scriptFileName);
   Console->evaluate((const char *)cs->data, false, scriptFileName);
   cs.purge();
   return "True";
}

//@WRITTEN 0x005e2bbc c_eval
static const char *c_eval(CMDConsole *, int, int argc, const char **argv)
{
   if(argc != 2)
   {
      Console->printf("eval(consoleString);");
      return "False";
   }
   return Console->evaluate(argv[1], false, NULL, gEvalState.privilegeLevel);
}

//@WRITTEN 0x005e2c00 c_export
static const char *c_export(CMDConsole *, int, int argc, const char **argv)
{
   if(argc < 2)
   {
      Console->printf("export(searchString, [fileName], [append]);");
      return "False";
   }
   
   const char *fileName =(argc >= 3) ? argv[2] : NULL;
   bool append = (argc == 4) ? CMDConsole::getBool(argv[3]) : false;
   
   gEvalState.frames[0]->exportVariables(argv[1], fileName, append);
   return "True";
}

//@WRITTEN 0x005e2c68 c_deleteVariables
static const char *c_deleteVariables(CMDConsole *, int, int argc, const char **argv)
{
   if(argc < 2)
   {
      Console->printf("deleteVariables(<wild card function variable string>);");
      return "False";
   }

   gEvalState.frames[0]->deleteVariables(argv[1]);
   return "True";
}

//@WRITTEN 0x005e2ca8 c_exportFunctions
static const char *c_exportFunctions(CMDConsole *, int, int argc, const char **argv)
{
   if(argc < 2)
   {
      Console->printf("exportFunctions(searchString, [fileName], [append]);");
      return "False";
   }
   const char *fileName =(argc >= 3) ? argv[2] : NULL;
   bool append = (argc == 4) ? CMDConsole::getBool(argv[3]) : false;
   
   gEvalState.frames[0]->exportFunctions(argv[1], fileName, append);
   return "True";
}

//@WRITTEN 0x005e2d10 c_deleteFunctions
static const char *c_deleteFunctions(CMDConsole *, int, int argc, const char **argv)
{
   if(argc < 2)
   {
      Console->printf("deleteFunctions(<wild card function name string>);");
      return "False";
   }
   
   gEvalState.frames[0]->deleteFunctions(argv[1]);
   return "True";
}

//@WRITTEN 0x005e2d50 c_trace
static const char *c_trace(CMDConsole *, int, int, const char **)
{
   char buf[2048];
   strcpy(buf, "TRACE: ");

   for(int i = 1; i < gEvalState.frameCount; i++)
   {
      strcat(buf, gEvalState.frames[i]->scopeName);
      if(i != gEvalState.frameCount - 1)
         strcat(buf, "->");
   }
   Console->printf("%s", buf);
   return "True";
}

//@WRITTEN 0x005e2de0 c_debug
static const char *c_debug(CMDConsole *, int, int, const char **)
{
	DebugBreak();
   return "True";
}

CMDConsole::CMDConsole()
{
   Console = this;
   gEvalState.console = this;
   logFileName = NULL;
   newLogFile  = true;

   // Commands
   addCommand(0, "cls",  c_cls);
   addCommand(0, "floor",  c_floor);
   addCommand(0, "sqrt",   c_sqrt);
   addCommand(0, "echo",   c_echo);
   addCommand(0, "dbecho", c_dbecho);
   addCommand(0, "strcat", c_strcat);
   addCommand(0, "quit",   c_quit);
   addCommand(0, "export", c_export);
   addCommand(0, "deleteVariables", c_deleteVariables);
   addCommand(0, "exportFunctions", c_exportFunctions);
   addCommand(0, "deleteFunctions", c_deleteFunctions);
   addCommand(0, "exec",   c_exec);
   addCommand(0, "eval",   c_eval);
   addCommand(0, "debug",  c_debug);
   addCommand(0, "trace",  c_trace);

   // Variables
   addVariable(0, "Console::logBufferEnabled", CMDConsole::Bool, &logBufferEnabled);
   addVariable(0, "Console::logBufferLimit", CMDConsole::Int, &logBufferLimit);   // stable build
#line 298
   addVariable(0, "Console::printLevel", CMDConsole::Int, &CMDConsole::printLevel);
   addVariable(0, "Console::updateMetrics", CMDConsole::Bool, &CMDConsole::updateMetrics);
   addVariable(SETLOGMODE, "Console::logMode", this);

   dataManager = &defaultDataManager;
}

CMDConsole::~CMDConsole()
{
   consoleLogFile.close();
}

CMDConsole* CMDConsole::getLocked()
{
	return Console;
}	

//@WRITTEN 0x005e300c CMDConsole::addDataManager
void CMDConsole::addDataManager(CMDDataManager *dm)
{
   dataManager = dm;
}

void CMDConsole::removeDataManager(CMDDataManager *dm)
{
   if(dataManager == dm)
      dataManager = &defaultDataManager;
}

Vector<const char *> *CMDConsole::getLog()
{
   return &consoleLog;
}

const char *CMDConsole::tabComplete(const char *prevText, int baseLen, bool fForward)
{
   const char *bestMatch = NULL;
   bestMatch = aliasDictionary.tabComplete(prevText, bestMatch, baseLen, fForward);
   bestMatch = gEvalState.frames[0]->tabComplete(prevText, bestMatch, baseLen, fForward);

   return bestMatch;
}

void CMDConsole::exportVariables(const char *varString, Vector<const char *> &varName, Vector<const char *> &value)
{
   gEvalState.frames[0]->exportVariables(varString, varName, value);
}   

//------------------------------------------------------------------------------
void CMDConsole::log(const char *string)
{
   if(!consoleLogMode)
      return;

   if(consoleLogMode == 1)
      consoleLogFile.open(defLogFileName);

   if(consoleLogFile.getStatus() == STRM_OK)
   {
      consoleLogFile.setPosition(consoleLogFile.getSize());
      if (newLogFile)
      {
         SYSTEMTIME sysTime;
         GetLocalTime( &sysTime );

         char buffer[128];
         sprintf(buffer, "-------------------------- %d/%d/%d -- %02d:%02d:%02d -----\r\n",   
               sysTime.wMonth,
               sysTime.wDay,
               sysTime.wYear,
               sysTime.wHour,
               sysTime.wMinute,
               sysTime.wSecond);
         consoleLogFile.write(strlen(buffer), buffer);
         newLogFile = false;
      }
      consoleLogFile.write(strlen(string), string);
      consoleLogFile.write(2, "\r\n");
   }
   if(consoleLogMode == 1)
      consoleLogFile.close();
}

//------------------------------------------------------------------------------
void __cdecl CMDConsole::printf(const char* fmt,...)
{
   if(!printLevel)
      return;

   va_list argptr;
   va_start(argptr, fmt);
   dbprint(1, fmt, argptr);
   va_end(argptr);
}

void __cdecl CMDConsole::dbprintf(int level, const char* fmt,...)
{
   if (!printLevel || printLevel < level)
      return;

   va_list argptr;
   va_start(argptr, fmt);
   dbprint(level, fmt, argptr);
   va_end(argptr);
}

// stable build: once the log holds twice $Console::logBufferLimit lines, the newest logBufferLimit lines are copied
// into the other chunker, the current chunker's blocks are freed and the two swap roles.  The log so never holds more
// than 2 * limit lines (memory bounded), and the copy cost is spread over limit new lines.
static void trimConsoleLog()
{
   int limit = logBufferLimit;
   if(limit <= 0)
      return;
   if(limit > 1000000)
      limit = 1000000;
   if(consoleLog.size() < limit * 2)
      return;
   int first = consoleLog.size() - limit;
   DataChunker &next = consoleLogChunkers[consoleLogChunkerCur ^ 1];
   next.freeBlocks();
   for(int i = 0; i < limit; i++)
   {
      const char *line = consoleLog[first + i];
      char *copy = (char *) next.alloc(strlen(line) + 1);
      strcpy(copy, line);
      consoleLog[i] = copy;
   }
   consoleLog.setSize(limit);
   consoleLogChunker.freeBlocks();
   consoleLogChunkerCur ^= 1;
}

#line 404
void CMDConsole::dbprint(int, const char* fmt, va_list argptr)
{
	char buffer[1024];
   vsnprintf(buffer, sizeof(buffer) - 1, fmt, argptr); buffer[sizeof(buffer) - 1] = 0;   // stable build: bounded

   Vector<CMDConsumer *>::iterator i;
   for(i = consumerList.begin(); i != consumerList.end(); i++)
      (*i)->consoleCallback(this, buffer);

   log(buffer);
   if(logBufferEnabled)
   {
      char *string = (char *) consoleLogChunker.alloc(strlen(buffer) + 1);
      strcpy(string, buffer);
      consoleLog.push_back(string);
      trimConsoleLog();   // stable build: $Console::logBufferLimit
#line 419
   }
}   

//--------------------------------------------------------------------------- 

void CMDConsole::setVariable(const char *name, const char *value)
{
   name = prependDollar(name);
   gEvalState.frames[0]->setVariable(stringTable.insert(name), value);
}

bool CMDConsole::setBoolVariable(const char *varName, bool value)
{
   setVariable(varName, value ? "True" : "False");
   return value;
}

int CMDConsole::setIntVariable(const char *varName, int value)
{
   char scratchBuffer[32];
   sprintf(scratchBuffer, "%d", value);
   setVariable(varName, scratchBuffer);
   return value;
}

float CMDConsole::setFloatVariable(const char *varName, float value)
{
   char scratchBuffer[32];
   sprintf(scratchBuffer, "%f", value);
   setVariable(varName, scratchBuffer);
   return value;
}

//--------------------------------------------------------------------------- 
void CMDConsole::addConsumer(CMDConsumer *consumer)
{
   consumerList.push_back(consumer);
}

const char *CMDConsole::getVariable(const char *name)
{
   name = prependDollar(name);
   return gEvalState.frames[0]->getVariable(stringTable.insert(name));
}

bool CMDConsole::getBoolVariable(const char *varName, bool def)
{
   const char *value = getVariable(varName);
   return *value ? getBool(value) : def;
}

int CMDConsole::getIntVariable(const char *varName, int def)
{
   const char *value = getVariable(varName);
   return *value ? atoi(value) : def;
}

float CMDConsole::getFloatVariable(const char *varName, float def)
{
   const char *value = getVariable(varName);
   return *value ? atof(value) : def;
}

//--------------------------------------------------------------------------- 

bool CMDConsole::addVariable(int id, const char *name, CMDCallback::Callback cb, const char *value)
{
   gEvalState.frames[0]->addVariable(id, name, cb, NULL, Default, NULL, value);
   return true;
}

bool CMDConsole::addVariable(int id, const char *name, CMDCallback *cb, const char *value)
{
   gEvalState.frames[0]->addVariable(id, name, NULL, cb, Default, NULL, value);
   return true;
}

bool CMDConsole::addVariable(int id, const char *name, Type t, void *dp)
{
   gEvalState.frames[0]->addVariable(id, name, NULL, NULL, t, dp, NULL);
   return true;
}

bool CMDConsole::removeVariable(const char *name)
{
   name = stringTable.lookup(prependDollar(name));
   return name!=0 && gEvalState.frames[0]->removeVariable(name);
}

//--------------------------------------------------------------------------- 

//@WRITTEN 0x005e34d4 CMDConsole::addFunction
void CMDConsole::addFunction(StringTableEntry name, VarNode *args, StmtNode *stmts)
{
   name;
   args;
   stmts;
}

void CMDConsole::addCommand(int id,const char *name,CMDCallback::Callback cb,int privilegeLevel)
{
   gEvalState.frames[0]->addCommand(id, stringTable.insert(name), cb, privilegeLevel);
}

void CMDConsole::addCommand(int id,const char *name,CMDCallback* cb,int privilegeLevel)
{
   gEvalState.frames[0]->addCommand(id, stringTable.insert(name), cb, privilegeLevel);
}

// The file name is not interned; a NULL file name is replaced by the script text itself before
// SetScanBuffer.  The statement walk calls execute through vtable slot +4.
//@WRITTEN 0x005e354c CMDConsole::evaluate
const char *CMDConsole::evaluate(const char* string, bool echo, const char *fileName, int privilegeLevel)
{
   if (echo)
   {
      // stable build : bounded like CMDerror (scan.cpp): printf formats into dbprint's 1,024-byte stack buffer,
      // so an echoed text over ~1,000 characters overran it (stock 1.004 fault).  Prompt cut to 64, text to 896: the
      // echo of a longer text is shortened, the text itself is evaluated whole.
      printf("%.64s%.896s", getVariable( "$Console::Prompt" ), string);
#line 536
   }

   statementList = NULL;
   if(!fileName)
      fileName = string;

   SetScanBuffer(string, fileName);
   gEvalState.privilegeLevel = privilegeLevel;
   CMD_reset();
   gCMDScanOverflow = 0;
#line 545
   CMDparse();

   StmtNode *stmts = statementList;
   StmtNode *walk = statementList;
   statementList = NULL;

   // stable build: a token of YYLMAX (4096) or more characters (a long name or string) ended the scan; the
   // statements parsed so far are dropped, not run, and the caller gets an empty string (tested: the retail
   // scanner returned a token the parser could not take and the server faulted, 0xC0000005).
   if(gCMDScanOverflow)
   {
      gCMDScanOverflow = 0;
      printf("script error: a token of 4096 or more characters; the text was not evaluated.");
      delete stmts;
      return "";
   }

   // stable build: nested evaluate() (eval("eval(...)") chains, exec from exec) is bounded.  Each level costs
   // the parser and the eval callback's FuncCallExprNode frame (4 KB of argo/argv, eval.cpp), about 6 KB; stock
   // (1 MB stack: about 170 levels by this arithmetic, not measured) ran out well before 500, so 500 refuses nothing stock handles; with the 32 MB
   // reserve 500 levels cost about 3 MB, and the script call frames (1000, 4.3 MB) that may interleave bring the
   // worst case to about 8 MB, a margin of 4.
   static int evalDepth = 0;
   if(evalDepth >= SCRIPT_MAX_EVAL_NESTING)
   {
      printf("script error: eval nesting limit (%d) reached; not evaluated.", SCRIPT_MAX_EVAL_NESTING);
      delete stmts;
      return "";
   }
   evalDepth++;
#line 551
   while(walk)
   {
      walk->execute(&gEvalState);
      walk = (StmtNode *) walk->getNext();
   }
   evalDepth--;
#line 556
   delete stmts;
   return gEvalState.baseAddr + gEvalState.curIndex;
}

//------------------------------------------------------------------------------
const char *CMDConsole::evaluatef(const char* string, ...)
{
   char buffer[4096];   // stable build: was 512 with no bound
   va_list args;
   va_start(args, string);
   vsnprintf(buffer, sizeof(buffer) - 1, string, args); buffer[sizeof(buffer) - 1] = 0;
   return( evaluate(buffer, false, 0) );
}   

//------------------------------------------------------------------------------
const char *CMDConsole::executef(int argc, ...)
{
   const char *argv[128];

   va_list args;
   va_start(args, argc);
   for(int i = 0; i < argc; i++)
      argv[i] = va_arg(args, const char *);
   va_end(args); for(int j = argc; j < argc + 32 && j < 128; j++) argv[j] = "";   // stable build: as FuncCallExprNode::eval
   return execute(argc, argv);
}   

//------------------------------------------------------------------------------
//@WRITTEN 0x005e3678 CMDConsole::execute
const char *CMDConsole::execute(int argc, const char **argv, int privilegeLevel)
{
   gEvalState.privilegeLevel = privilegeLevel;
   Dictionary::Entry *ent;
   const char *funcName = stringTable.insert(argv[0]);
   ent = gEvalState.frames[0]->lookup(funcName);

   if(!ent)
   {
      gEvalState.alloc(6);
      strcpy(gEvalState.baseAddr + gEvalState.curIndex, "False");
      printf("%s: Unknown command.", argv[0]);
   }
   else if(ent->func && gEvalState.frameCount > SCRIPT_MAX_CALL_FRAMES)
   {
      // stable build: the same call-depth limit as FuncCallExprNode::eval (eval.cpp), so a chain through
      // engine callbacks (execute/executef) is counted too
      gEvalState.alloc(1);
      gEvalState.baseAddr[gEvalState.curIndex] = 0;
      printf("%s: script call depth limit (%d) reached; call ignored.", argv[0], SCRIPT_MAX_CALL_FRAMES);
#line 597
   }
   else if(ent->func)
   {
      FunctionDecl *f = ent->func;
      VarNode *argList;
      int argNum = 1;

      gEvalState.pushFrame(funcName);
      argList = f->args;

      f->refCount++;
      while(argList)
      {
         if(argNum >= argc)
            break;
         gEvalState.frames[gEvalState.frameCount-1]->setVariable(argList->getVarName(), argv[argNum]);
         argList = (VarNode *) argList->getNext();
         argNum++;
      }
      executeBlock(ent->func->stmts, &gEvalState);
      gEvalState.popFrame();
      f->refCount--;
      if(!f->refCount)
         delete f;
   }
   else if(ent->callbackFunc || ent->callbackObj)
   {
      const char *ret;
      if(ent->callbackFunc)
         ret = ent->callbackFunc(this, ent->id, argc, (const char **) argv);
      else
         ret = ent->callbackObj->consoleCallback(this, ent->id, argc, (const char **) argv);
   
      if(!ret)
         ret = "True";

      if(ret)
      {
         gEvalState.alloc(strlen(ret) + 1);
         strcpy(gEvalState.baseAddr + gEvalState.curIndex, ret);
      }
   }
   return gEvalState.baseAddr + gEvalState.curIndex;
}

//------------------------------------------------------------------------------
bool CMDConsole::isFunction(const char *fn)
{
   gEvalState.privilegeLevel = 0;
   const char *string = stringTable.lookup(fn);
   if(!string)
      return false;
   else
      return (gEvalState.frames[0]->lookup(string) != NULL);
}

//------------------------------------------------------------------------------
const char *CMDConsole::consoleCallback(CMDConsole*,int id,int argc, const char *argv[])
{
   switch (id)
   {
      case SETLOGMODE:
         if (argc == 2)
         {
            int newMode = atoi(argv[1]);
            if(newMode != consoleLogMode)
            {
               if(newMode && !consoleLogMode)
                  newLogFile = true;
               if(consoleLogMode == 2)
                  consoleLogFile.close();
               else if(newMode == 2)
                  consoleLogFile.open(defLogFileName);
               consoleLogMode = newMode;
            }
         }
         break;
   }
   return NULL;
}


