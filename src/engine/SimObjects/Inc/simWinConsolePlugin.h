#ifndef _H_SIMWINCONSOLEPLUGIN
#define _H_SIMWINCONSOLEPLUGIN

#define MAX_CMDS 10

class SimWinConsolePlugin: public SimConsolePlugin, public CMDConsumer
{
   bool winConsoleEnabled;

   HANDLE stdOut;
   HANDLE stdIn;
   HANDLE stdErr;
   char inbuf[512];
   int  inpos;
   bool lineOutput;
   char curTabComplete[512];
   int  tabCompleteStart;
   char rgCmds[MAX_CMDS][512];
   int  iCmdIndex;

   // stable build: write replaces 1.004's printf (a vsprintf into a static 512-byte buffer); outChar is the
   // bounded key echo
   enum { OutBufSize = 256 };
   void write(const char *s);
   void outChar(char *outbuf, int &outpos, char c);
#line 22

public:
   SimWinConsolePlugin();
	void init();
	void endFrame();
	const char *consoleCallback(CMDConsole*,int id,int argc,const char *argv[]);
   void consoleCallback(CMDConsole *, const char *consoleLine);
};

#endif
