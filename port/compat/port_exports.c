/* port_exports.c - the five Borland RTL names the 1.004 exe exports, for the clang/MinGW port only.
 *
 * The 1.004 exe (Borland ilink32 + cw32mt) exports eight names: three Ml asm functions (_m_Point3F_len, _m_Point3F_lenf,
 * _m_Point3F_normalizef, from rbml.lib, linked as they are) and five hooks of the Borland debugger that cw32mt defines:
 * __DebuggerHookData, ___CPPdebugHook, __GetExceptDLLinfo, @__lockDebuggerData$qv, @__unlockDebuggerData$qv.
 * Only a Borland debugger (TD32) or a Borland-built DLL looks these up; nothing in the game calls them (grep of src/: 0).
 * They are defined here so that the export table carries the same eight names as the stock exe (port/starsiege.def maps
 * the Borland spellings to these symbols).  Not a stand-in for anything the game runs: the clang exe has no Borland
 * exception or debugger runtime behind them.
 */
#include <windows.h>

/* cw32mt: `int __CPPdebugHook` (0 = no debugger) and `__DebuggerHookData` (a small block the debugger reads) */
int port_CPPdebugHook = 0;
unsigned char port_DebuggerHookData[16] = {0};

/* cw32mt: `__GetExceptDLLinfo(...)` returns the exception-info block of a module for Borland's C++ EH across DLLs;
   the clang exe has no such block. */
int __cdecl port_GetExceptDLLinfo(void *info)
{
    (void)info;
    return 0;
}

/* cw32mt: `__lockDebuggerData()` / `__unlockDebuggerData()` (register convention, no arguments) */
void __cdecl port_lockDebuggerData(void) {}
void __cdecl port_unlockDebuggerData(void) {}
