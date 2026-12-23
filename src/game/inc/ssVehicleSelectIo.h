#ifndef _SSVEHICLESELECTIO_H_
#define _SSVEHICLESELECTIO_H_

//
// ssVehicleSelectIo.h -- the two helpers handlePlayerVehicleSelect calls.
//
//     SerializeToMemory       177 bytes
//     GetClientCanvasField    106 bytes
//

#include <simBase.h>
#include <memstrm.h>
#include <simGuiCanvas.h>
#include <waitRoomDelegate.h>


//---------------------------------------------------------------------------------------------
// Undefined in this tree.  Declared rather than worked around, in the idiom ssSubsysSensor.h uses
// for the same situation.
//
// the engine's persistent-object writer.  __fastcall( the object, the StreamIO *,
// the flags ); the single call site passes flags = 0.  Not read beyond its prologue -- it walks the
// registry -- and NOT transcribed.  This tree has persist.H's AbstractTaggedClass
// but no free function of this shape, so binding it is a wiring job for whoever needs it.
// (Persistent::Base::store( StreamIO &, int ) const; ssSerializeToMemory.cpp calls it as that member.)

//---------------------------------------------------------------------------------------------
// __fastcall, three register arguments:
//
//     first register   the object to write
//     second register  UInt8 **  receives a NEW[]'d copy of the bytes, or stays NULL
//     third register   Int32 *   receives the length, or stays 0
//
// The argument roles are read from both ends and they agree.  Inside, the second argument receives the result of
// operator new[] and the stream position receives
// MemRWStream::getPosition.  At the call site the caller passes
// the client rep's vehicleBlob is the second argument and a local the third, which it then stores into the rep's vehicleBlobSize.  A pointer into
// A byte count into vehicleBlobSize.
//
// The buffer is the caller's to delete[].  handlePlayerVehicleSelect does exactly that at
// before overwriting it.
//
// Three call sites.  None of the three is transcribed.
void serializePersistentToMemory( void *object, UInt8 **outBytes, Int32 *outLen );   // ssSerializeToMemory.cpp

#endif
