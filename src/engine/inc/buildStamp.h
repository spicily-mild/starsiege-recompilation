//----------------------------------------------------------------------------
// The original build stamp.  The original sources used __DATE__/__TIME__; the
// original exe carries the values below (file offset 0x328e40, pushed by the Ted
// About box at 0x26e71a).  Spelling them out makes every rebuild deterministic
// and keeps the strings identical to the original data.
//----------------------------------------------------------------------------

#ifndef _BUILDSTAMP_H_
#define _BUILDSTAMP_H_

#if STARSIEGE_VERSION >= 1004
// 1.004's About box strings (0x0073aa58 in its image): tedwindow.cpp was compiled on Aug 13 1999
#define BUILD_STAMP_DATE   "Aug 13 1999"
#define BUILD_STAMP_TIME   "11:42:49"
#else
#define BUILD_STAMP_DATE   "Jun  7 1999"
#define BUILD_STAMP_TIME   "19:00:02"
#endif

#endif
