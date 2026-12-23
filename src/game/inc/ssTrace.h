#ifndef _SSTRACE_H_
#define _SSTRACE_H_

//
// ssTrace.h -- sstrace, the in-image trace ring (debugging plan item 5, docs/agents/debugging.md).
//
// WHY. A "which call diverges" question used to be a Console->printf("DIAG ...") line, a relink and
// a grep of console.log: no id, no sequence, no timestamp, and a format per site. Sstrace appends a
// fixed-shape row {seq, id, a, b, c, simTime, tick} to a 4096-row ring with no printf on the hot
// path.
//
// The table is the contract.
//
// X(enum name, label, field a, field b, field c).  Labels and fields: [A-Za-z0-9_.-], no spaces.
// Values are unsigned 32-bit; the dump prints below 0x10000 in decimal, else 0x%08x.
#define SS_TRACE_IDS(X)                                                                           \
   X( SST_JOIN_CLIENT_ADDED, "clientadded", "id",     "ai",     "mgr"    ) \
   X( SST_JOIN_SCORE_REQ,    "scorereq",    "id",     "f24",    "site"   ) \
   X( SST_SPAWN_ARM,         "spawnarm",    "client", "server", "n"      ) \
   X( SST_SPAWN_PLACED,      "spawnplaced", "herc",   "drop",   "client" )                       \
   X( SST_SCORE_ROW_GUARD,   "rowguard",    "row",    "ver",    "last"   ) \
   X( SST_SCORE_ROW_POSTED,  "rowposted",   "row",    "ver",    "last"   ) \
   X( SST_DMG_APPLY,         "dmg",         "pool",   "ents",   "k0"     )                       \
   X( SST_MENU_ENTER,        "mmenter",     "ctl",    "gui",    "tab"    )                       \
   X( SST_CURSOR,            "cursor",      "on",     "canvas", "site"   )

#define SS_TRACE_ENUM_( id, label, fa, fb, fc ) id,
enum { SS_TRACE_IDS( SS_TRACE_ENUM_ ) SST__COUNT };
#undef SS_TRACE_ENUM_

enum { SS_TRACE_RING = 4096 };

typedef struct SSTraceRow
{
   unsigned seq;        // 1, 2, ... since the last reset; the ring keeps the newest SS_TRACE_RING
   int      id;         // SSTraceId
   unsigned a, b, c;
   float    simTime;    // the server manager's current time, else the CLIENT's, else 0
   unsigned tick;       // GetTickCount()
} SSTraceRow;

#ifdef __cplusplus
extern "C" {
#endif
#ifdef __cplusplus
}
#endif


#endif
