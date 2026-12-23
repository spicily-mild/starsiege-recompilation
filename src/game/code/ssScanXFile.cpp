#include <grdFile.h>
#include <ssDynamicDataCollections.h>
#include <ssCampaignDataBlockRegistry.h>
#include <console.h>
#include <filstrm.h>
#include <simGame.h>
#include <simResource.h>
#include <simGuiTextWrap.h>
#include <m_qsort.h>
#include <string.h>

Vector<SSScanXEntryBlock *> gSsScanXEntries;
bool gSsCampaignNewsStale = false;       // stable build: see ssDynamicDataCollections.h
#line 13


//@WRITTEN 0x0052e91c compareScanXDates
int _USERENTRY compareScanXDates( const void *a, const void *b )
{
   const SSScanXEntryBlock *first = *(SSScanXEntryBlock * const *)a;
   const SSScanXEntryBlock *second = *(SSScanXEntryBlock * const *)b;
   const Int32 difference = first->date - second->date;
   if( difference < 0 ) return -1;
   if( difference > 0 ) return 1;
   return 0;
}

//@WRITTEN 0x0052e94c SSScanXEntryBlock::SSScanXEntryBlock
SSScanXEntryBlock::SSScanXEntryBlock()
{
   definitionActive = 0;
   shortTxt = 0;
   longTxt = 0;
   textBlockHeight = 0;
   textRangeCount = 0;
   textRangeStarts = 0;
   textRangeLengths = 0;
   date = 0;
   type = 0;
}

//@WRITTEN 0x0052e988 SSScanXEntryBlock::~SSScanXEntryBlock
SSScanXEntryBlock::~SSScanXEntryBlock()
{
   if( definitionActive )
   {
      delete [] shortTxt;
      delete [] longTxt;
      delete [] textRangeStarts;
      delete [] textRangeLengths;
   }
}


//@WRITTEN 0x0052e9d4 loadScanXFile
void loadScanXFile( const char *fileName )
{
   if( gSsScanXEntries.size() )
   {
      Console->printf( "ScanX is already loaded, call flush first" );
      return;
   }
   FileRStream file;
   if( file.open( fileName ) )
   {
      char version[ 9 ];
      file.read( 8, version );
      version[ 8 ] = 0;
      bool versionOk = ( strcmp( version, "scanX000" ) == 0 );
      if( !versionOk )
      {
         Console->printf( "Invalid version: %s", fileName );
         file.close();
         return;
      }
      Int32 count;
      file.read( &count );
      gSsScanXEntries.setSize( count );
      for( Int32 i = 0; i < count; ++i )
      {
         SSScanXEntryBlock *entry = new SSScanXEntryBlock;
         entry->definitionActive = 1;
         Int32 length;
         file.read( &length );
         if( length )
         {
            entry->shortTxt = new char[ length ];
            file.read( length, entry->shortTxt );
         }
         file.read( &length );
         if( length )
         {
            entry->longTxt = new char[ length ];
            file.read( length, entry->longTxt );
         }
         file.read( &entry->textRangeCount );
         if( entry->textRangeCount )
         {
            entry->textRangeStarts = new Int32[ entry->textRangeCount ];
            entry->textRangeLengths = new Int32[ entry->textRangeCount ];
            for( Int32 j = 0; j < entry->textRangeCount; ++j )
            {
               file.read( &entry->textRangeStarts[j] );
               file.read( &entry->textRangeLengths[j] );
            }
         }
         file.read( &entry->textBlockHeight );
         file.read( &entry->date );
         Int32 type;
         file.read( &type );
         entry->type = type;
         gSsScanXEntries[i] = entry;
         if( file.getStatus() != STRM_OK )
         {
            Console->printf( "Error reading: %s", fileName );
            file.close();
            gSsScanXEntries.setSize( i + 1 );
            flushScanX();
            return;
         }
      }
      file.close();
   }
}

//@WRITTEN 0x0052ecf0 writeScanXFile
void writeScanXFile( const char *fileName, Int32 fontTag,
                       Int32 lineWidth, Int32 bottomPadding )
{
   Resource<GFXFont> font( SimResource::loadByTag(
      SimGame::get()->getManager( SimGame::CLIENT ), fontTag, true ) );
   Int32 i;
   FileWStream file( true );
   if( file.open( fileName ) )
   {
      Vector<DataBlockManager::Entry> &definitions =
         gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_SCANX ];
      flushScanX();                      // stable build: a loaded file's entries were only forgotten here, not freed
#line 136
      gSsScanXEntries.setSize( definitions.size() );
      for( i = 0; i < definitions.size(); ++i )
         gSsScanXEntries[i] = static_cast<SSScanXEntryBlock *>( definitions[i].object );
      m_qsort( gSsScanXEntries.address(), gSsScanXEntries.size(),
               sizeof( SSScanXEntryBlock * ), compareScanXDates );
      file.write( 8, "scanX000" );
      file.write( gSsScanXEntries.size() );
      Vector<Int32> starts( 5 ), lengths( 5 );
      for( i = 0; i < gSsScanXEntries.size(); ++i )
      {
         starts.clear();
         lengths.clear();
         SimGui::wrapText( font, gSsScanXEntries[i]->longTxt, lineWidth, starts, lengths );
         gSsScanXEntries[i]->textBlockHeight = font->getHeight() * ( starts.size() + 1 ) + bottomPadding;
         Int32 length = strlen( gSsScanXEntries[i]->shortTxt ) + 1;
         file.write( 4, &length );
         file.write( length, gSsScanXEntries[i]->shortTxt );
         length = strlen( gSsScanXEntries[i]->longTxt ) + 1;
         file.write( 4, &length );
         file.write( length, gSsScanXEntries[i]->longTxt );
         file.write( starts.size() );
         for( Int32 j = 0; j < starts.size(); ++j )
         {
            file.write( starts[j] );
            file.write( lengths[j] );
         }
         file.write( gSsScanXEntries[i]->textBlockHeight );
         file.write( gSsScanXEntries[i]->date );
         file.write( gSsScanXEntries[i]->type );
      }
      file.close();
      // Stable build: the script's blocks are freed by the flush below, but the registry's list kept them: the next
      // write, a block declared again under an old name, the training screen and the end of the program read or freed them again.
      gCampaignDataBlocks.resetCategory( SS_CAMPAIGN_BLOCK_SCANX );
#line 167
   }
   flushScanX();
}

//@WRITTEN 0x0052efcc flushScanX
void flushScanX()
{
   for( Int32 i = 0; i < gSsScanXEntries.size(); ++i )
      delete gSsScanXEntries[i];
   gSsScanXEntries.setSize( 0 );
}

//@WRITTEN 0x0052f010 echoScanX
void echoScanX()
{
   for( Int32 i = 0; i < gSsScanXEntries.size(); ++i )
   {
      Console->printf( "ScanX type: %d, date: %d", gSsScanXEntries[i]->type, gSsScanXEntries[i]->date );
      Console->printf( " Short Txt: %s", gSsScanXEntries[i]->shortTxt );
      Console->printf( " Long  Txt: %s", gSsScanXEntries[i]->longTxt );
   }
}
