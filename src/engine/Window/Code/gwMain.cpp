//--------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//--------------------------------------------------------------------------------


#include "gwMain.h"
#include "gwBase.h"
#include "gwDialog.h"

GWMain* GWMain::pMain;
HINSTANCE GWMain::hInstance;
HINSTANCE GWMain::hPrevInstance;
int GWMain::cmdShow;
LPSTR GWMain::cmdLine;
Vector<const char*> GWMain::processedCmdLine;
int GWMain::exitCode;
MSG GWMain::currentMsg;
DWORD GWMain::processId;
HACCEL GWMain::hAccel;
bool GWMain::foreground;

//----------------------------------------------------------------------------

GWMain::GWMain()
{
	AssertFatal(pMain == 0,
		"GWMain::GWMain: Application main instantiated twice");
   hAccel = 0;
	pMain = this;
	checkFocus = true;
   nonfocusTimeout = 100;
   foreground = false;
	processId = GetCurrentProcessId();
}

GWMain::~GWMain()
{
	pMain = 0;
}


//----------------------------------------------------------------------------

int GWMain::messageLoop()
{
	while (processMessage()) 
	{
		if (checkFocus) 
		{
			HWND window = GetForegroundWindow();
			if (window) 
			{
            DWORD wndProcessId;
            GetWindowThreadProcessId(window, &wndProcessId);
            foreground = (wndProcessId == processId);
            if (!foreground)
			   	// We're in the background, go to sleep until something 
			   	// interesting happens...
               MsgWaitForMultipleObjects(0, NULL, false, nonfocusTimeout, QS_ALLINPUT);
			}
		}
#ifdef __clang__
		port_fpu_set_1004();   // clang: once per frame, as 1.004 re-loads 0x0F7F on every __ftol (a driver may change it)
		onIdle();
#else
		onIdle();
#endif
#line 69
	}
   onExit();
	return exitCode;
}

bool GWMain::processMessage()
{
	while (PeekMessage(&currentMsg, NULL, 0, 0, PM_REMOVE)) {
		// Check for exit.
		if (currentMsg.message == WM_QUIT) {
			exitCode = currentMsg.wParam;
       	return false;
		}
		// Dialog boxes need to have their messages
		// translated differently.
		GWWindow* win = GWMap::getWindow(currentMsg.hwnd);
		if (win && dynamic_cast<GWDialog*>(win))
			if (IsDialogMessage(currentMsg.hwnd,&currentMsg))
				return true;

      if (hAccel && TranslateAccelerator(currentMsg.hwnd,hAccel,&currentMsg))
         return true;

		// Normal translate/dispatch
		TranslateMessage(&currentMsg);
		DispatchMessage(&currentMsg);
   }
	return true;
}


//----------------------------------------------------------------------------
//@WRITTEN 0x00578c74 GWMain::onIdle
void GWMain::onIdle()
{
}


//----------------------------------------------------------------------------
//@WRITTEN 0x00578c78 GWMain::onExit
void GWMain::onExit()
{
}   


//----------------------------------------------------------------------------
int PASCAL WinMain( HINSTANCE hInstance, HINSTANCE hPrevInstance,
	LPSTR lpszCmdLine, int nCmdShow )
{
   // The original WinMain starts with GWWindow::setHInstance and has no floating-point
   // control-word call: an earlier version of this tree added _control87(MCW_EM, MCW_EM) here to mask
   // a STATUS_FLOAT_INVALID_OPERATION in the GL driver at startup.  It is removed (user direction,
   // 2026-10-07): the mask hid whatever feeds the driver the invalid operand, and the original
   // game does not carry it.

   // stable build: declare the process DPI-aware before any window or display query. Unaware,
   // Windows scales every size it reports by the display's scaling: a 3440x1440 screen at 125 %
   // is reported as 2752x1152. SetProcessDPIAware is user32 on Vista and later; looked up at run
   // time (absent on older Windows: no-op).
   {
      typedef BOOL (WINAPI *SetDpiAwareFn)(void);
      HMODULE user32 = GetModuleHandle("user32.dll");
      SetDpiAwareFn setDpiAware = user32 ? (SetDpiAwareFn)GetProcAddress(user32, "SetProcessDPIAware") : NULL;
      if (setDpiAware != NULL)
         setDpiAware();
   }

#ifdef __clang__
	nCmdShow = SW_SHOWDEFAULT;   // clang: 1.004's c0w32 always passes SW_SHOWDEFAULT (0x6d508e push 0xa; STARTUP.C:287); mingw's crtexewin passes STARTUPINFO.wShowWindow
	port_start_1004();   // clang: ucrt invalid-parameter handler, x87 control word 0x0F7F as 1.004 after its first __ftol
	GWWindow::setHInstance(hInstance);
#else
	GWWindow::setHInstance(hInstance);
#endif
#line 125
	GWMain::hInstance = hInstance;
	GWMain::hPrevInstance = hPrevInstance;
	GWMain::cmdShow = nCmdShow;

   // Process the command line...
   //
   GWMain::cmdLine = lpszCmdLine;
   GWMain::processedCmdLine.clear();
   const char* tokCmdLine;

   char* searchLine = new char[strlen(lpszCmdLine) + 1];
   strcpy(searchLine, lpszCmdLine);
   while ((tokCmdLine = strtok(searchLine, " \t")) != NULL) {
      // search the same line...
      searchLine = NULL;

      Int32 strSize = strlen(tokCmdLine) + 1;
      char* cmd = new char[strSize];
      strcpy(cmd, tokCmdLine);

      GWMain::processedCmdLine.push_back(cmd);
   }
   delete [] searchLine;

	if (!GWMain::hPrevInstance)
		GWMain::pMain->initApplication();
	GWMain::pMain->initInstance();
	return GWMain::pMain->messageLoop();
}

//@WRITTEN 0x00578da0 main
#ifdef __clang__
int port_console_main(int argc, const char **argv)   // clang: not the entry; libmingw32's crtexewin main calls WinMain with the loader's hInstance and the raw command line, as c0w32 did in 1.004 (0x57be84); WinMain sets nCmdShow to 1.004's SW_SHOWDEFAULT
#else
int main(int argc, const char **argv)
#endif
#line 157
{
   char commandLine[512];
   int i;

   GWMain::hInstance = GetModuleHandle(argv[0]);
#ifdef __clang__
   port_start_1004();   // clang: ucrt invalid-parameter handler, x87 control word 0x0F7F as 1.004 after its first __ftol
   GWWindow::setHInstance(GWMain::hInstance);
#else
   GWWindow::setHInstance(GWMain::hInstance);
#endif
#line 163
   GWMain::hPrevInstance = 0;
   GWMain::cmdShow = SW_SHOW;

   commandLine[0] = 0;
   for(i = 1; i < argc; i++)
   {
      strcat(commandLine, argv[i]);
      strcat(commandLine, " ");
      GWMain::processedCmdLine.push_back(argv[i]);
   }
   GWMain::cmdLine = commandLine;
   if(!GWMain::hPrevInstance)
      GWMain::pMain->initApplication();
   GWMain::pMain->initInstance();
   return GWMain::pMain->messageLoop();
}

//----------------------------------------------------------------------------

//@WRITTEN 0x00578ea0 GWMain::initApplication
bool GWMain::initApplication()
{
	return true;
}

//@WRITTEN 0x00578ea4 GWMain::initInstance
bool GWMain::initInstance()
{
	return true;
}

