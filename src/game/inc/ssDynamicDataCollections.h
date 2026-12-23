#ifndef _SS_DYNAMIC_DATA_COLLECTIONS_H_
#define _SS_DYNAMIC_DATA_COLLECTIONS_H_

#include <ssCampaignScriptBlocks.h>
#include <tVector.h>

extern Vector<SSScanXEntryBlock *> gSsScanXEntries;
extern Vector<SSEncyclopediaEntryBlock *> gSsEncyclopediaEntries;

// Stable build: set when another campaign or a saved game becomes the campaign (SSCampaignRoster::loadCampaignScript,
// loadSavedGame).  SPMainDelegate::onGainDelegation then drops the news and the encyclopedia before it loads the campaign's own:
// not every way out of a campaign flushes them, and the loaders keep what is there.  They are not dropped in the roster itself:
// the ticker on the single-player screen still points at the texts, and that screen may be up when the console loads a game.
extern bool gSsCampaignNewsStale;
#line 9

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
