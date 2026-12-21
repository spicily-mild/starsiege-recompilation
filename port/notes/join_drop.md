# Clang client dropped by a stock 1.004 server after JOIN GAME

A stock 1.004 server dropped the clang client after JOIN GAME with BAD_PACKET_RECEIVED.

## What the stock server rejects [M]
- Stock 1.004 server (`Starsiege_1004_ssp.exe`) under cdb: `Net::setLastError("Invalid packet.")` from 0x69089b in the
  PacketStream read loop (0x690640, netPacketStream.cpp `if(!error[0] && !bstream.isValid())`), right after the client with
  vtable 0x6dac98 (slot 0x68 = 0x41c298 `PlayerPacketStreamClient::readPacket`) read past the end: bit 4 to 113 of a 112-bit packet.
- The rejected packet (14 bytes, `984008007dc9b1ff7f5ffcef3f01`) is the first one after the Herc spawn. Read with the server's
  field order, the nav-marker flag (bit 19) is 1 but the two 32-bit floats are missing: the bits after the flag decode as a normal
  fire mask, axes (31, 32767, 31), shield flags and Herc aim pair (511, 511), ending at bit 104.

## Why only the clang client [M]
- `Vehicle::navMarkerPending` (Vehicle+0xb20) is written only by `requestNavMarkerDrop` (true) and by the pack itself (false); no
  constructor writes it. In the failing run its byte was **2** at the first pack (client cdb, bp 0x66e375).
- 1.004 (0x4838b3-0x4838c8): `writeFlag(dl = byte)`, then `test dl,dl; je` -- the floats are written for any non-zero byte.
- clang (0x66e375-0x66e38b): `writeFlag(movzx byte)` (any non-zero byte -> bit 1), then `cmp BYTE PTR [edi+0xb20],0x1; jne` --
  the floats only for byte 1. A byte of 2 sends the flag without the floats.
- Without a debugger the same exe joined and spawned once with no drop; under cdb (`-hd`, `sxd av`) it was dropped three
  times out of three. Why the leftover byte differs under the debugger is not known.

## Fix
`src/game/code/ssVehicleState.inl` `Vehicle::packVehicleState`: under `__clang__` the pending byte is read through a
`volatile UInt8` and tested `!= 0` for both the flag and the floats, as 1.004 does. Borland path unchanged.

## Not done
- Other `bool` members that may hold a byte other than 0/1 (uninitialised or written as raw bytes) and are tested twice the
  same way: not scanned.
- `navMarkerPending` is still never initialised (also in 1.004); the server places a marker only when the
  NAV_MARKER_REQUEST command bit is set, so the floats sent here are ignored [source: ssVehicleState.inl, unpack].
