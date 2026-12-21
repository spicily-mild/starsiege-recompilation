#ifndef _SS_DYNAMIC_DATA_COLLECTIONS_H_
#define _SS_DYNAMIC_DATA_COLLECTIONS_H_

#include <ssCampaignScriptBlocks.h>
#include <tVector.h>

extern Vector<SSScanXEntryBlock *> gSsScanXEntries;
extern Vector<SSEncyclopediaEntryBlock *> gSsEncyclopediaEntries;

void loadScanXFile( const char *fileName );
void flushScanX();
void echoScanX();
void writeScanXFile( const char *fileName, Int32 fontTag,
                       Int32 lineWidth, Int32 bottomPadding );
void loadEncyclopediaFile( const char *fileName );
void flushEncyclopedia();
void echoEncyclopedia();
void writeEncyclopediaFile( const char *fileName, Int32 fontTag,
                              Int32 lineWidth, Int32 bottomPadding );

#endif
