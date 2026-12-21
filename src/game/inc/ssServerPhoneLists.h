//
// ssServerPhoneLists.h -- the Join screen's two list controls, SimGui::GuiServerList and SimGui::GuiPhoneList, and the server record
// the first one holds (the original ESCSDelegate::GameInfo, 0xb8 bytes).  Both derive GuiFancyList (0x360 bytes).
//
// RTTI SimGui::GuiServerList, constructor, destructor.
// RTTI SimGui::GuiPhoneList, constructor, destructor.
// Both constructors set the control id: 0x230f3 / 0x230f5.
//
// Written here: the members the Join delegate calls (the phone list's setControlStringCopy /
// findStringPairEntryIndex are two more it needs) (see ssPlayerList.cpp, ssServerList.cpp, ssPhoneList.cpp:
// three modules in the original image).  The class's own virtuals (onAdd,
// sortEntries, setSelected, onCellClicked, drawEntry)
// override GuiFancyList's slots 13, 68, 69, 71 and 74 and are NOT in the tree yet, so the classes are declared as they are used, without
// those overrides: the game creates the controls from join.gui through the class registry, which still has no entry for them.
//
#ifndef _SSSERVERPHONELISTS_H_
#define _SSSERVERPHONELISTS_H_

#include <ssShellControls.h>
#include <tVector.h>
#include <ssTags.h>
#include "ESCSDelegate.h"

namespace SimGui
{

// The server list control: rows are pointers to heap ServerRecords.  Tag 'ESsl'.
class GuiServerList : public GuiFancyList
{
   typedef GuiFancyList Parent;
public:
   Resource<GFXBitmap>    m_arrowBitmap;               // onAdd tag 0x27110 (the selected-row marker)
   Resource<GFXBitmap>    m_passLockBitmap;               // tag 0x2711e
   Resource<GFXBitmap>    m_dedicatedBitmap;               // tag 0x27131
   Resource<GFXBitmap>    m_wonBitmap;               // tag 0x27187
   Resource<GFXBitmap>    m_dynamixBitmap;               // tag 0x27188
   Resource<GFXBitmap>    m_checkOnBitmap;               // tag 0x27189
   Resource<GFXBitmap>    m_checkOffBitmap;               // tag 0x2718a
   Resource<GFXFont>      m_noInfoFont;              // tag 0x251e2: the font of a row that has no server info yet
   char                  *m_selectedAddress;                  // ctor 0; the kept copy of the selected address; freeServerListEntries delete[]s it
   Vector<ESCSDelegate::GameInfo *> records;

   DECLARE_PERSISTENT( GuiServerList );                                 // tag 'ESsl'
   GuiServerList();

   bool onAdd();
   void onCellClicked( Int32 row, Int32 col );
   void setSelected( Int32 row );
   void findServerListEntryByName();
   void sortEntries();
   void drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row );
   void addServerRecord( ESCSDelegate::GameInfo *rec );
   void removeServerListEntryByName( const char *address );
   void freeServerListEntries();
   void buildServerListEntryRecord( const char *name, const char *address, bool flag );
};

// The player list control under the selected server (the Join screen's third list): rows are the PlayerInfos of the server record it was pointed at.
// RTTI SimGui::GuiPlayerList, constructor, destructor, tag 'ESpl' (static record).
class GuiPlayerList : public GuiFancyList
{
   typedef GuiFancyList Parent;
public:
   ESCSDelegate::GameInfo *m_source;                         // the record whose players are listed (the delegate's selected server); ctor 0

   DECLARE_PERSISTENT( GuiPlayerList );                                 // tag 'ESpl'
   GuiPlayerList();

   bool onAdd();
   void setPlayerListSourceAndSyncColumn( ESCSDelegate::GameInfo *rec );
   void sortEntries();
   void onPreRender();
   void drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row );
};

// The Join delegate (manager id 0x281) seen only as far as the selected server record the player list is pointed at (JoinDelegate::m_selected).
struct JoinDelegateSelectedView
{
   UInt8        before[ 0x98 ];
   ESCSDelegate::GameInfo selected;
};

// The phone-book list control: rows are name/address pairs.  Tag 'GPsl'.
class GuiPhoneList : public GuiFancyList
{
   typedef GuiFancyList Parent;
public:
   struct Entry                                    // RTTI SimGui::GuiPhoneList::Entry
   {
      char *name;
      char *address;
   };

   Resource<GFXBitmap> m_arrowBitmap;                   // onAdd tag 0x27110 (the selected-row marker)
   char         *m_selectedAddress;                            // ctor 0; freeAddressBookPairs delete[]s it and clears it
   Vector<Entry> pairs;

   DECLARE_PERSISTENT( GuiPhoneList );                                  // tag 'GPsl'
   GuiPhoneList();

   bool onAdd();
   void setSelected( Int32 row );
   void sortEntries();
   void drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row );
   void removeStringPairEntry( const char *address );
   void freeAddressBookPairs();
   void replaceStringPairEntry( const char *name, const char *address );
   void setControlStringCopy( const char *address );                    // keep a copy of the address and select its row
   void findStringPairEntryIndex();                                     // select the row whose address is the kept copy
};


// The Join screen's scroll wrappers.  Each is a GuiFancyScrollList with one new override, onWake (which makes its list and hands it to
// replaceChildObject), its own class tag, and a compiler-made destructor; the delegate builds them with the constructor inline.
// Their members are not in the tree yet.
class GuiServerScrollList : public GuiFancyScrollList            // RTTI, /, tag 'GSsl'
{
public:
   DECLARE_PERSISTENT( GuiServerScrollList );
   GuiServerScrollList() { tag = IDJNM_FSL_SERVER_SCROLL_LIST; }
   void onWake();
};

class GuiPhoneScrollList : public GuiFancyScrollList
{
public:
   DECLARE_PERSISTENT( GuiPhoneScrollList );
   GuiPhoneScrollList() { tag = IDJNM_FSL_PHONE_SCROLL_LIST; }
   void onWake();
};

class GuiPlayerScrollList : public GuiFancyScrollList
{
public:
   DECLARE_PERSISTENT( GuiPlayerScrollList );
   GuiPlayerScrollList() { tag = IDJNM_FSL_PLAYER_SCROLL_LIST; }
   void onWake();                                 // new GuiPlayerList, unless $Gui::NoAutoCreate
};

}

#endif
