# Argument order: the open sites of SILENT_DIFFERENCES.md section 4, settled

No call was found whose argument order differs between Borland 5.02 (-pr) and clang and whose arguments interact; no source edit.
- The random-draw sites (simdebris.cpp:361-406 and :1566, SimPartDebris.cpp:314, ssVehicleModule.cpp:6178/:6219,
  ssSquadCommand.cpp:1558, ssSensorAiModule.cpp:249-255) are left to right in 1.004 [M: disassembly of the stock exe at
  0x6ace3c `_STCON0_`, 0x6ab08f, 0x6af1f7, 0x4767e5; 0x4764dc, 0x4b1150, 0x47cdf0] and in clang [M: the
  clang object's `__GLOBAL__sub_I_simdebris.cpp`]: their drawn arguments are floats (stack arguments, or inline expansions).
- gOGLTx.cpp:561/763: getNextPow2 is pure [I].
- The 89 inline, 29 constructor and 9 operator rows of the argument-order scan and a check for side-effecting OBJECT expressions
  (57 hits) were read: none interacts [I].
