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

Vector<SSEncyclopediaEntryBlock *> gSsEncyclopediaEntries;


//@WRITTEN 0x005547d4 compareEncyclopediaDates
int _USERENTRY compareEncyclopediaDates( const void *a, const void *b )
{
   const SSEncyclopediaEntryBlock *first = *(SSEncyclopediaEntryBlock * const *)a;
   const SSEncyclopediaEntryBlock *second = *(SSEncyclopediaEntryBlock * const *)b;
   const Int32 difference = first->date - second->date;
   if( difference < 0 ) return -1;
   if( difference > 0 ) return 1;
   return 0;
}

//@WRITTEN 0x00554804 SSEncyclopediaEntryBlock::SSEncyclopediaEntryBlock
SSEncyclopediaEntryBlock::SSEncyclopediaEntryBlock()
{
   definitionActive = 0;
   timeLineTxt = 0;
   textBlockHeight = 0;
   textRangeCount = 0;
   textRangeStarts = 0;
   textRangeLengths = 0;
   eventRichTxt = 0;
   date = 0;
}

//@WRITTEN 0x0055483c SSEncyclopediaEntryBlock::~SSEncyclopediaEntryBlock
SSEncyclopediaEntryBlock::~SSEncyclopediaEntryBlock()
{
   if( definitionActive )
   {
      delete [] timeLineTxt;
      delete [] eventRichTxt;
      delete [] textRangeStarts;
      delete [] textRangeLengths;
   }
}


//@WRITTEN 0x00554888 loadEncyclopediaFile
void loadEncyclopediaFile( const char *fileName )
{
   if( gSsEncyclopediaEntries.size() )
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
      bool versionOk = ( strcmp( version, "ency0000" ) == 0 );
      if( !versionOk )
      {
         Console->printf( "Invalid version: %s", fileName );
         file.close();
         return;
      }
      Int32 count;
      file.read( &count );
      gSsEncyclopediaEntries.setSize( count );
      for( Int32 i = 0; i < count; ++i )
      {
         SSEncyclopediaEntryBlock *entry = new SSEncyclopediaEntryBlock;
         entry->definitionActive = 1;
         Int32 length;
         file.read( &length );
         if( length )
         {
            entry->timeLineTxt = new char[ length ];
            file.read( length, entry->timeLineTxt );
         }
         file.read( &length );
         if( length )
         {
            entry->eventRichTxt = new char[ length ];
            file.read( length, entry->eventRichTxt );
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
         gSsEncyclopediaEntries[i] = entry;
         if( file.getStatus() != STRM_OK )
         {
            Console->printf( "Error reading: %s", fileName );
            file.close();
            gSsEncyclopediaEntries.setSize( i + 1 );
            flushEncyclopedia();
            return;
         }
      }
      file.close();
   }
}

//@WRITTEN 0x00554b88 writeEncyclopediaFile
void writeEncyclopediaFile( const char *fileName, Int32 fontTag,
                              Int32 lineWidth, Int32 bottomPadding )
{
   Resource<GFXFont> font( SimResource::loadByTag(
      SimGame::get()->getManager( SimGame::CLIENT ), fontTag, true ) );
   Int32 i;
   FileWStream file( true );
   if( file.open( fileName ) )
   {
      Vector<DataBlockManager::Entry> &definitions =
         gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_ENCYCLOPEDIA ];
      flushEncyclopedia();                      // stable build: a loaded file's entries were only forgotten here, not freed
#line 132
      gSsEncyclopediaEntries.setSize( definitions.size() );
      for( i = 0; i < definitions.size(); ++i )
         gSsEncyclopediaEntries[i] =
            static_cast<SSEncyclopediaEntryBlock *>( definitions[i].object );
      m_qsort( gSsEncyclopediaEntries.address(), gSsEncyclopediaEntries.size(),
               sizeof( SSEncyclopediaEntryBlock * ), compareEncyclopediaDates );
      file.write( 8, "ency0000" );
      file.write( gSsEncyclopediaEntries.size() );
      Vector<Int32> starts( 5 ), lengths( 5 );
      for( i = 0; i < gSsEncyclopediaEntries.size(); ++i )
      {
         starts.clear();
         lengths.clear();
         SimGui::wrapText( font, gSsEncyclopediaEntries[i]->timeLineTxt, lineWidth, starts, lengths );
         gSsEncyclopediaEntries[i]->textBlockHeight = font->getHeight() * ( starts.size() + 1 ) + bottomPadding;
         Int32 length = strlen( gSsEncyclopediaEntries[i]->timeLineTxt ) + 1;
         file.write( 4, &length );
         file.write( length, gSsEncyclopediaEntries[i]->timeLineTxt );
         length = strlen( gSsEncyclopediaEntries[i]->eventRichTxt ) + 1;
         file.write( 4, &length );
         file.write( length, gSsEncyclopediaEntries[i]->eventRichTxt );
         file.write( starts.size() );
         for( Int32 j = 0; j < starts.size(); ++j )
         {
            file.write( starts[j] );
            file.write( lengths[j] );
         }
         file.write( gSsEncyclopediaEntries[i]->textBlockHeight );
         file.write( gSsEncyclopediaEntries[i]->date );
      }
      file.close();
      // Stable build: the script's blocks are freed by the flush below, but the registry's list kept them: the next
      // write, a block declared again under an old name, the training screen and the end of the program read or freed them again.
      gCampaignDataBlocks.resetCategory( SS_CAMPAIGN_BLOCK_ENCYCLOPEDIA );
#line 163
   }
   flushEncyclopedia();
}

//@WRITTEN 0x00554e44 flushEncyclopedia
void flushEncyclopedia()
{
   for( Int32 i = 0; i < gSsEncyclopediaEntries.size(); ++i )
      delete gSsEncyclopediaEntries[i];
   gSsEncyclopediaEntries.setSize( 0 );
}

//@WRITTEN 0x00554e88 echoEncyclopedia
void echoEncyclopedia()
{
   for( Int32 i = 0; i < gSsEncyclopediaEntries.size(); ++i )
   {
      Console->printf( "Encyclopedia date: %d", gSsEncyclopediaEntries[i]->date );
      Console->printf( " Timeline Txt:     %s", gSsEncyclopediaEntries[i]->timeLineTxt );
      Console->printf( " Event Rich Txt:   %s", gSsEncyclopediaEntries[i]->eventRichTxt );
   }
}
