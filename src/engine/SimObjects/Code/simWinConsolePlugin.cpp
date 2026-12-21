#include "simConsolePlugin.h"
#include "simWinConsolePlugin.h"
#include <stdio.h>
#include "gwmain.h"
#include "simConsoleEvent.h"

enum CallbackID
{
   WinConsoleEnabled = 0,
   DedicatedServer = 1,
};

SimWinConsolePlugin::SimWinConsolePlugin()
{
   for (int iIndex = 0; iIndex < MAX_CMDS; iIndex ++)
      rgCmds[iIndex][0] = '\0';

   iCmdIndex         = 0;
   winConsoleEnabled = false;
}

// stable build: the text is written as it is, with no format buffer.  1.004 formatted every console line, the
// prompt and the typed text with vsprintf into a static 512-byte buffer; a console line can be up to 1023 characters
// (CMDConsole::dbprint), and a chat line a client sends is printed on the server at up to about 650, so a long line
// was written past the buffer.  Now a line of any length is shown whole.
void SimWinConsolePlugin::write(const char *s)
#line 23
{
#line 25
   DWORD bytes;
   WriteFile(stdOut, s, strlen(s), &bytes, NULL);
#line 30
   FlushFileBuffers( stdOut );
}

// stable build: one character into the key echo buffer, written out when it is full (1.004 had no bound: a
// recalled command near 512 characters, or 20 backspaces, ran past the 256 bytes)
void SimWinConsolePlugin::outChar(char *outbuf, int &outpos, char c)
{
   if(outpos >= OutBufSize - 1)
   {
      outbuf[outpos] = 0;
      write(outbuf);
      outpos = 0;
   }
   outbuf[outpos++] = c;
}
#line 32


void SimWinConsolePlugin::init()
{
   STARTUPINFO si;

   si.cb = sizeof(si);
   si.lpReserved = NULL;

   GetStartupInfo(&si);
   
   inpos = 0;
   lineOutput = false;
   
   console->addVariable(WinConsoleEnabled, "WinConsoleEnabled", this, "false");
   console->addVariable(DedicatedServer, "dedicated", this);
   console->addConsumer(this);
}

void SimWinConsolePlugin::consoleCallback(CMDConsole *, const char *consoleLine)
{
   if(winConsoleEnabled)
   {
      inbuf[inpos] = 0;
      if(lineOutput)
      {
         write(consoleLine);
         write("\n");
      }
#line 58
      else
      {
         // 1.004 formatted "\r line \n prompt inbuf" into 512 bytes (stable build: see write)
         write("\r");
         write(consoleLine);
         write("\n");
         write(console->getVariable("Console::Prompt"));
         write(inbuf);
      }
#line 60
   }
}

const char *SimWinConsolePlugin::consoleCallback(CMDConsole *, int id, int argc, const char **argv)
{
   argc;
   argv;

   if(id == WinConsoleEnabled)
   {
      winConsoleEnabled = console->getBoolVariable("WinConsoleEnabled");
   
      if(winConsoleEnabled)
      {
         AllocConsole();
         const char *title = CMDConsole::getLocked()->getVariable("Console::WindowTitle");
         if (title && *title)
            SetConsoleTitle(title);
         stdOut = GetStdHandle(STD_OUTPUT_HANDLE);
         stdIn  = GetStdHandle(STD_INPUT_HANDLE);
         stdErr = GetStdHandle(STD_ERROR_HANDLE);

         write(console->getVariable("Console::Prompt"));
      }
   } 
   else if(id == DedicatedServer)
   {
      GWMain::pMain->checkFocus = !console->getBoolVariable("dedicated");
   }
   return 0;
}

void SimWinConsolePlugin::endFrame()
{
   if(winConsoleEnabled)
   {
      DWORD numEvents;
      GetNumberOfConsoleInputEvents(stdIn, &numEvents);
      if(numEvents)
      {
         INPUT_RECORD rec[20];
         char outbuf[OutBufSize];
         int outpos = 0;

         ReadConsoleInput(stdIn, rec, 20, &numEvents);
         DWORD i;
         for(i = 0; i < numEvents; i++)
         {
            if(rec[i].EventType == KEY_EVENT)
            {
               KEY_EVENT_RECORD *ke = &(rec[i].Event.KeyEvent);
               if(ke->bKeyDown)
               {
                  switch (ke->uChar.AsciiChar)
                  {
                     // If no ASCII char, check if it's a handled virtual key
                     case 0:
                        switch (ke->wVirtualKeyCode)
                        {
                           // UP ARROW
                           case 0x26 :
                              // Go to the previous command in the cyclic array
                              if ((-- iCmdIndex) < 0)
                                 iCmdIndex = MAX_CMDS - 1;

                              // If this command isn't empty ...
                              if (rgCmds[iCmdIndex][0] != '\0')
                              {
                                 // Obliterate current displayed text
                                 // stable build: bounded through outChar, and the echo not yet written is kept
                                 // (1.004 reset outpos here and dropped it, so the backspaces erased the prompt)
                                 for (int i = 0; i < inpos; i ++)
#line 130
                                 {
                                    outChar(outbuf, outpos, '\b');
                                    outChar(outbuf, outpos, ' ');
                                    outChar(outbuf, outpos, '\b');
                                 }

                                 // Copy command into command and display buffers
                                 int len = strlen(rgCmds[iCmdIndex]);
                                 if (len > (int)sizeof(inbuf) - 1)
                                    len = sizeof(inbuf) - 1;
                                 for (inpos = 0; inpos < len; inpos ++)
#line 138
                                 {
                                    outChar(outbuf, outpos, rgCmds[iCmdIndex][inpos]);
                                    inbuf [inpos ] = rgCmds[iCmdIndex][inpos];
                                 }
                              }
                              // If previous is empty, stay on current command
                              else if ((++ iCmdIndex) >= MAX_CMDS)
                              {
                                 iCmdIndex = 0;
                              }
                              
                              break;

                           // DOWN ARROW
                           case 0x28 : {
                              // Go to the next command in the command array, if
                              // it isn't empty
                              if (rgCmds[iCmdIndex][0] != '\0' && (++ iCmdIndex) >= MAX_CMDS)
                                  iCmdIndex = 0;

                              // Obliterate current displayed text (stable build: bounded, as above)
                              for (int i = 0; i < inpos; i ++)
                              {
                                 outChar(outbuf, outpos, '\b');
                                 outChar(outbuf, outpos, ' ');
                                 outChar(outbuf, outpos, '\b');
                              }

                              // Copy command into command and display buffers
                              int len = strlen(rgCmds[iCmdIndex]);
                              if (len > (int)sizeof(inbuf) - 1)
                                 len = sizeof(inbuf) - 1;
                              for (inpos = 0; inpos < len; inpos ++)
#line 168
                              {
                                 outChar(outbuf, outpos, rgCmds[iCmdIndex][inpos]);
                                 inbuf [inpos ] = rgCmds[iCmdIndex][inpos];
                              }
                              }
                              break;

                           // LEFT ARROW
                           case 0x25 :
                              break;

                           // RIGHT ARROW
                           case 0x27 :
                              break;

                           default :
                              break;
                        }
                        break;
                     case '\b':
                        if(inpos > 0)
                        {
                           outChar(outbuf, outpos, '\b');   // stable build: bounded
                           outChar(outbuf, outpos, ' ');
                           outChar(outbuf, outpos, '\b');
                           inpos--;
                        }
                        break;
                     case '\n':
                     case '\r':
                        outChar(outbuf, outpos, '\r');   // stable build: bounded
                        outChar(outbuf, outpos, '\n');

                        inbuf[inpos] = 0;
                        outbuf[outpos] = 0;
                        write(outbuf);

                        SimConsoleEvent::postFocused(inbuf, false, 0);

                        // If we've gone off the end of our array, wrap
                        // back to the beginning
                        if (iCmdIndex >= MAX_CMDS)
                            iCmdIndex %= MAX_CMDS;

                        // Put the new command into the array
                        // stable build: bounded copy (inbuf is bounded too now)
                        strncpy(rgCmds[iCmdIndex], inbuf, sizeof(rgCmds[0]) - 1);
                        rgCmds[iCmdIndex ++][sizeof(rgCmds[0]) - 1] = 0;
#line 214

                        write(console->getVariable("Console::Prompt"));
                        inpos = outpos = 0;
                        break;
                     default:
                        // stable build: typing stops at 511 characters (1.004 wrote past inbuf[512])
                        if(inpos < (int)sizeof(inbuf) - 1)
                        {
                           inbuf[inpos++] = ke->uChar.AsciiChar;
                           outChar(outbuf, outpos, ke->uChar.AsciiChar);
                        }
#line 221
                        break;
                  }
               }
            }
         }
         if(outpos)
         {
            outbuf[outpos] = 0;
            write(outbuf);
         }
      }
   }
}