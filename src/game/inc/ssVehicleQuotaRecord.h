#ifndef _SS_VEHICLE_QUOTA_RECORD_H_
#define _SS_VEHICLE_QUOTA_RECORD_H_

#include <simBase.h>
#include <ssCampaignDataBlockRegistry.h>
class Vehicle;
class SimManager;
class StreamIO;

namespace SaveGame
{

// Original campaign inventory record: init, clear,
// ten-record name table lookup (stride 0x1530).  Its type descriptor names
// "SaveGame::Inventory" with the base "DataBlockManager::DataBlockBase".
class Inventory : public DataBlockManager::DataBlockBase
{
public:
   const char *m_name;                // lookup compares this; clear writes 0
   Int32  m_weaponQuota[ 256 ];
   Int32  m_componentQuota[ 1024 ];
   Int32  m_chassisQuota[ 64 ];
   UInt8  m_quotaFlags[ 32 ];       // cleared by clear routine

   Inventory();                                          // the definition id to -1, the name and the quota tables cleared
   ~Inventory();                                         // clears the name; the compiler's flags (2: members only) reach it from the owner's destructor
   void setWeaponQuota( Int32 index, Int32 value );      // index -1 sets every entry
   void adjustWeaponQuota( Int32 index, Int32 delta );
   void setComponentQuota( Int32 index, Int32 value );
   void adjustComponentQuota( Int32 index, Int32 delta );
   void setChassisQuota( Int32 index, Int32 value );
   void adjustChassisQuota( Int32 index, Int32 delta );
   void setQuotaFlag( Int32 index, UInt8 value );
   void clearQuotas();                                   // the name and the quota tables
   Inventory *copyQuotasFrom( const Inventory *source );   // the name and the four quota tables
   bool readSavedGamePayload( StreamIO *stream ); // four fixed buffers
   bool writeSavedGamePayload( StreamIO *stream ) const;
};

}  // namespace SaveGame


extern SaveGame::Inventory g_ssDepotAvailabilityRecord;

#endif
