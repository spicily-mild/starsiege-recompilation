#ifndef _H_BITSTREAM_
#define _H_BITSTREAM_

#include "streamio.h"

class Point3F;
class HuffmanProcessor;

class DLLAPI BitStream : public StreamIO
{
   BYTE *dataPtr;
   int bitNum;
   int bufSize;
   bool error;
   int maxReadBitNum;
   int maxWriteBitNum;

   friend HuffmanProcessor;
public:

   void setBuffer(void *bufPtr, int bufSize, int maxSize = 0);
   BYTE *getBytePtr();

   int  getCurPos() const;
   void setCurPos(const UInt32);

#if STARSIEGE_VERSION < 1004
   // Stand-ins, not the studio's text; nothing calls them.  With these two members more declared
   // here than Tribes' BitStream has, five functions of simVolumetric.cpp get the frame the 1.003
   // image has; without them they get a smaller one (1.004's needs neither).  The frame follows
   // the names declared, not only their number: what 1.003's headers declared is not known.
   bool hasError() const { return error; }
   void clearError() { error = false; }
#endif

   BitStream(void *bufPtr, int bufSize, int maxSize = 0) { setBuffer(bufPtr, bufSize,maxSize); }
   void clear();
   
   void writeInt(int value, int bitCount);
   int readInt(int bitCount);

   void writeSignedInt(int value, int bitCount);
   int readSignedInt(int bitCount);

   // read and write floats... floats are 0 to 1 inclusive, signed floats are -1 to 1 inclusive

   float readFloat(int bitCount);
   float readSignedFloat(int bitCount);

   void writeFloat(float f, int bitCount);
   void writeSignedFloat(float f, int bitCount);

   // writes a normalized vector
   void writeNormalVector(Point3F *vec, int bitCount);
   void readNormalVector(Point3F *vec, int bitCount);
   
   // writes a normalized vector using alternate method
   void writeNormalVector(Point3F *vec, int angleBitCount, int zBitCount);
   void readNormalVector(Point3F *vec, int angleBitCount, int zBitCount);
   
   void writeBits(int bitCount, const void *bitPtr);
   void readBits(int bitCount, void *bitPtr);
   bool writeFlag(bool val);
   bool readFlag();
   bool readFlagByByte();   // same read as readFlag(), spelled so ssTankPacket compiles to the original inline bytes
   void setBit(int bitCount, bool set);
   bool testBit(int bitCount);

   // stable build: skip n bytes of a field whose length the packet gave (a length the reader refuses to store).
   // Keeps the rest of the packet in step; a length that is negative or runs past the read limit sets error and
   // moves the position past the limit, so every later read declines.  Wire format untouched (read side only).
   void skipBytes(int n)
   {
      if(n < 0 || n > ((maxReadBitNum - bitNum) >> 3))
      {
         error = true;
         bitNum = maxReadBitNum + 1;
         return;
      }
      bitNum += n << 3;
   }

   // stable build: true when a length the packet gave (n bytes) can still be read; otherwise false, with the stream
   // ended as skipBytes ends it for a length it refuses.  For allocations sized by the packet: nothing is allocated
   // for a length the packet cannot hold.  Read side only.
   bool checkBytesLeft(int n)
   {
      if(n < 0 || n > ((maxReadBitNum - bitNum) >> 3))
      {
         error = true;
         bitNum = maxReadBitNum + 1;
         return false;
      }
      return true;
   }

#line 69
   bool isFull() { return bitNum > (bufSize << 3); }
   bool isValid() { return !error; }

	using StreamIO::write;
	using StreamIO::read;

	Bool    write(int size,const void* d);
	Bool    read (int size,void* d);

   void readString(char stringBuf[256]);
   void writeString(const char *stringBuf);
};


//------------------------------------------------------------------------------
//-------------------------------------- INLINES
//
inline int
BitStream::getCurPos() const
{
   return bitNum;
}

inline void
BitStream::setCurPos(const UInt32 in_position)
{
   AssertFatal(in_position < (UInt32)(bufSize << 3), "Out of range bitposition");
   bitNum = in_position;
}

inline bool
BitStream::readFlag()
{
   if(bitNum > maxReadBitNum)
   {
      error = true;
      AssertFatal(false, "Out of range read");
      return false;
   }
   int mask = 1 << (bitNum & 0x7);
   bool ret = (*(dataPtr + (bitNum >> 3)) & mask) != 0;
   bitNum++;
   return ret;
}

inline bool
BitStream::readFlagByByte()
{
   if(bitNum > maxReadBitNum)
   {
      error = true;
      return false;
   }
   const int bit = bitNum & 7;
   const int byte = bitNum >> 3;
   const UInt8 v = *(dataPtr + byte);
   const bool flag = ((v & (1L << bit)) != 0);
   bitNum += 1;
   return flag;
}

#endif
