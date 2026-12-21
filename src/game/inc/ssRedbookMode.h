#ifndef _SSREDBOOKMODE_H_
#define _SSREDBOOKMODE_H_

// The mode argument of setRedbookMusicMode (ssShellScreens.cpp) travels by value on the
// stack: original callers push it as a four-byte stack argument and the callee pops it.
class SSRedbookMode
{
public:
   unsigned long mode;
   SSRedbookMode( unsigned long in_mode ) : mode( in_mode ) {}
};

#endif
