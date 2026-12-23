//
// addressBook.h -- the join screen's address book, the object inside SimGui::JoinDelegate (0x30 bytes).
// Three lists of 0xc-byte entries, kept apart by the address's transport prefix: internet ("IP:"), phone book
// ("MODEM:"), IPX ("IPX:").  Persisted as $addrbook::name/address/favoriteN console variables in addrBook.cs.
//
#ifndef _H_SSADDRESSBOOK
#define _H_SSADDRESSBOOK

#include "base.h"
#include "tVector.h"

class StreamIO;

namespace SimGui
{

// which list an address belongs to: 0 internet ("IP:"), 3 IPX ("IPX:"), 1 phone book ("MODEM:"); anything else is 4,
// which no list keeps.
int classifyAddressTransport( const char *address );

class AddressBook
{
public:
   struct Entry
   {
      char *name;                                 // owned
      char *address;                              // owned
      bool  flag;                                 // the favourite mark
   };

   Vector<Entry> internetList;
   Vector<Entry> phoneList;
   Vector<Entry> ipxList;

   AddressBook();
   ~AddressBook();
   bool readQuotedField( StreamIO *sio, char *buffer, int size );
   bool addEntry( const char *name, const char *address, bool flag, bool setFlag );
   void removeEntryByAddress( const char *address );
   void clearLists();
   void reload();
   void save();                                                         // forwards to save("addrBook.cs", true)
   void save( const char *fileName, bool onlyFavorites );

private:
   void clearList( Int32 which );
   Entry *findEntry( const char *address );
};


}

#endif
