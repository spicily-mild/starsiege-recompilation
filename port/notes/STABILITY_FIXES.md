# The `stable` branch: stability fixes on the Clang port

`stable` is the faithful Clang port of `main` plus fixes of crashes, freezes, hangs, memory and handle leaks, buffer
overruns and bad or hostile network packets, all in code that stock 1.004 already has. It adds no gameplay change and
no new feature. Packet formats are unchanged: it talks to stock 1.004 servers and clients, and the packet checks only
refuse what a stock peer never sends. Because `src/` changes, the Borland build of this branch is no longer
byte-identical to 1.004; `main` stays the faithful port. Each fix is marked `stable build` in a comment at its site,
with the reason; `#line` directives after the fixes keep `__LINE__` everywhere else as in the starsiege-decompilation tree
(`linecheck.py`).

Many of the fixes are the source form of patches the community has applied to the 1.003/1.004 exe for years
(memstar's `ExeFixes.cpp`, the Kingdom of Kronos client notes); the comment at each site names the patch it follows.

## The fixes, by kind

- **Crashes on null or stale objects:** StaticShape animation with duration 0 (divide by zero while a mission loads),
  the light map cache on map load, volumetric render (DML and `drawSquare` texture index), a weapon whose projectile
  is not loaded, a vehicle with no computer, a nav at an invalid location, invalid damage parts of internal mounts
  (both mount slots), loading vehicles client-side on a server, wait room to wait room, wait room leave with no
  stream, undefined campaign maps (mission brief), the keymap editor with `bindCommand()` binds, a neutral-team player
  in the wait room team list, a mission without terrain, the map view with no control object or a contact of another
  class, a NULL control in the tab list at close, `TimedTransition` input with a null axis, the shutdown notify panel,
  a ghost terrain reloaded after it was added, interiors relit or reloaded on a client (light map pages), a flyer's
  collision radius left uninitialised (a join crash), an uninitialised root in `SimTerrain::calcIntensity`, the
  AI's shared delete-notify link between its tracked target and its task target (a crash with many AI), missing
  textures (drawn untextured instead of crashing).
- **Math-error freezes:** `acos`/`asin`/`atan2`/`sqrt` sites that can leave their domain in play are guarded
  (`m_domain.h`), and a math error is written to the console (rate-limited) instead of opening a modal box that
  stopped the game (both builds; `port/README.md`).
- **Hangs and stalls:** the master-server heartbeat looked host names up on the game thread (a dedicated server froze
  for about 30 s every two minutes once the old masters stopped resolving); names are now resolved on a worker
  thread with a cache. `kick()`/`ban()` of the player being removed no longer hangs up twice. Chat `<L>`/`<R>`
  margins that leave no room are ignored.
- **Resource and volume files:** a typeless resource (unknown extension), a failed file mapping, and a volume block
  that lies past the mapped file (truncated or bad volume) fail cleanly instead of crashing; compressed blocks are
  bounded by their size on disk.
- **Network packets (bounds, refusals):** every length field the event unpackers read is bounded (player, mission,
  game info, score columns and rows, priority messages, join request and loadout); a vehicle blob must hold a
  Vehicle; at connect, weapon, sensor and vehicle ids the client lacks are skipped; a ghost with a vehicle or turret
  definition the client does not hold is an invalid packet, an unknown debris id is refused; the ack header's run list,
  the out-of-order guaranteed event list and the peer's echo of the packet rate are held to what a stock sender can
  produce; server-only events received by a server are refused; `FadeEvent` and `WeaponArrayMountEvent` take no NULL
  objects; script commands on a joined client answer "not found" instead of faulting.
- **Overruns:** schedule/eval text longer than the 768-byte argument buffer, the console echo and script error text
  into the 1,024-byte print buffer, the Windows server console's format buffer and key echo, kick/ban reasons into a
  512-byte message, a script token of 4096+ characters, `ServerPriorityMessageEvent` text left unterminated, the
  mission editor's generated object names (and its server-manager lock on every exit).
- **Leaks:** console and chat events, the parser's value stack on a syntax error, the in-memory console log (see
  below), the scripts' `dataStore` table, AI Bayes-net instances on pilot reload, campaign pilot volumes, turret fire
  net names, projectile shapes, ghost records of vehicles with no ghost index, packet stream heads and notifies,
  ghost-always objects of a dropped connection, stream ids of kicked or dropped players, resource lock buffers,
  telnet sockets (every drop leaked one; the destructor closed a port number, not the socket), and the OpenGL texture
  names of bitmaps destroyed in play (freed after the frame instead of only at a mission load).

## Deliberate changes

- **Copied game folder:** stock 1.000 to 1.004 plant a crash (a message to a made-up address 4 to 7 minutes later) when
  the installer's registry key is missing, as in a copied folder. `regOk` now writes one console line and plants
  nothing; `$Version` is left alone. (The community's "5-Min & Portable Crash Fix" removes the call from `console.cs`.)
- **`$Console::logBufferLimit`** (default 10000 lines): the in-memory console log (the `~` console's scroll-back) keeps
  at most this many lines; `0` keeps every line, as stock does.
- **Script call depth:** a script that nests more than 1000 calls (500 for nested `eval`) stops with an error instead
  of overflowing the stack. Stock 1.004 has a 1 MB stack and overflows it before about 251 nested calls, so no script
  that runs on stock is affected.
- **Stack reserve 32 MB** (stock 1 MB), in `port/build.py` and `ssm/link.py`: the call-depth limit needs it. Only
  address space is reserved.
