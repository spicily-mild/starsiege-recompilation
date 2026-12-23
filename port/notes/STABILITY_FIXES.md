# The `stable` branch: Starsiege 1.004 with its bugs repaired

`stable` is the Clang port of `main` plus repairs in code that stock 1.004 already has: crashes, freezes, hangs, leaks, overruns
and bad network packets, and now ordinary bugs too (lost terrain edits, bans that do not hold, the VSync option and
more). It adds no new feature, no new screen and no new script command.

- **Compatible:** network packets are unchanged. It talks to stock 1.004 servers and clients, and the packet checks refuse only what
  a stock peer does not send. Settings, saved games and missions keep their format. A recording holds one byte more, which stock 1.004
  passes over (read in its source, not tried).
- **Not byte-identical:** `src/` changes, so a Borland build of this branch is no longer the 1.004 exe. `main` stays the faithful port.
- **In the source:** each repair is marked `stable build` in a comment at its place, with the reason. `#line` directives after the
  repairs keep `__LINE__` elsewhere as in the starsiege-decompilation tree (`linecheck.py`).
- **Community work:** many repairs are the source form of patches made for the 1.003/1.004 exe over the years (memstar's
  `ExeFixes.cpp`, the Kingdom of Kronos client notes). The comment at the place names the patch it follows.

[What was tested](#what-was-tested) is at the end. Most repairs were read and compiled, not each one tried in play.

## What you may notice

Every change on purpose that can be seen by somebody who does nothing wrong. "Back" says how to get the 1.004 behaviour; "-" means there
is no switch.

### Playing

| change | back |
|---|---|
| The option "Sync with monitor refresh" now acts under OpenGL; 1.004 used it only under Glide. The option is on by default, so OpenGL now waits for the monitor. With the option off the game asks for no waiting. | `$pref::OpenGL::applyVSync = false;` (the driver decides) |
| OpenGL asks for a 24-bit depth buffer. With 1.004's 16 bits, distant buildings are cut off on AMD and Mesa drivers. | - |
| The OpenGL resolution list holds every 15, 16 and 32 bit mode of the screen from 640x480 up. 1.004 listed only 16-bit modes up to 1600x1200. | - |
| The game tells Windows that it handles display scaling itself, so it sees the real size of the desktop. With scaling on, the 640x480 window is smaller than before. | - |
| When a full-screen renderer cannot start, the game goes back to its window and prints a line; 1.004 crashed, and did so again at each start. A renderer that cannot run in a window is refused as the windowed renderer. | - |
| The collision detail key works without the console. Ctrl-E and Ctrl-F keep the player's own binding unless the console is enabled. | - |
| A computer pilot that follows in formation no longer stays stuck for good after it was far away. | `$AI::formationModeFix = 0;` |
| A reactor's Meltdown value keeps its fraction (382.5; 1.004 made it 382). | - |
| All master servers in the list are asked at once (up to 127); 1.004 started with the first one only. | - |
| A recording stores the protocol version of its server, so one made on a 1.004 server plays back. For a recording that stock 1.004 made on a 1.004 server, set `$playRecordingVersion = 4;` before playing it. | 0 is the default |
| News and timeline of the last campaign no longer stay when another campaign or saved game is loaded. | - |
| Options: an emptied packet rate box no longer stores 0. | - |
| A skin that is not a picture is not used; the stock skin is shown. A chat line shows only picture files as pictures. | - |

### Running a server

| change | back |
|---|---|
| **Bans hold.** A ban is matched by address without the port, and kept in `banlist.txt` in the game folder over a restart. 1.004 compared the port too and forgot all bans at a restart. | `$Server::banByPort = true;` `$Server::banPersist = false;` |
| **Telnet needs a password.** With an empty `$TelnetPassword` nobody can log in; 1.004 let everybody in. | `$Telnet::allowEmptyPassword = true;` |
| Telnet: 8 wrong tries lock the address out for 60 seconds, the right password included. At most 8 connections at once. A port that cannot be opened prints a line. | `$Telnet::maxFailedLogins = 0;` `$Telnet::maxConnections = 0;` |
| Chat carries the true sender: the server takes it from the connection, not from the packet. | `$Server::chatTrueSender = false;` |
| A server started with `-s` does not keep the console's scroll-back in memory. | `$Console::logBufferEnabled = true;` in a script |

About `banlist.txt`: one line for each ban, the time it ends (seconds since 1970) and the address.
- **Everybody behind one address is banned together:** a household, a LAN cafe, a VPN.
- To lift a ban: stop the server, take the line out, start the server. A running server writes the file anew.
- A damaged file is ignored whole, with a console line, and written over at the next ban. Edit with care, keep a copy.

### Scripts and the mission editor

| change | back |
|---|---|
| Terrain changes made only by undo, redo, relight or the landscape tools are now saved; 1.004 lost them. | - |
| A save is written beside the old file first, and the old one is kept as `.bak`. If saving fails, the old file stays, a console line says so, and `ME::Save` answers false. 1.004 could destroy the old file. | - |
| The data of a player's vehicle can be changed in the editor. Undo no longer restores an object to a random place. | - |
| Turret message 0 no longer opens a developers' network window, which crashed. | `$Debug::bayesEditor = true;` |
| `isFile` accepts a quoted name. `postAction` always sends its value. `MissionBriefEcho` prints the right name. | - |
| Saved scripts write an accented letter as `\xE9`. 1.004 wrote `\xO9`, which it could not read again. | - |
| `fov()` does nothing. In 1.004 it wrote into the wrong memory and never changed the view. | - |
| An order command with values left out takes them as empty. 1.004 read whatever was there. | - |
| `newObject` with an id the game does not have makes nothing. `exec` of a name over 500 letters answers False. | - |
| A script more than 1000 calls deep (500 for nested `eval`) stops with an error. Stock 1.004 overflows its stack before about 251, so a script that runs there is not affected. This needs a 32 MB stack reserve (`port/build.py`, `ssm/link.py`); only address space is reserved. | - |
| The console keeps its last 10000 lines. | `$Console::logBufferLimit = 0;` (all) |
| **Copied game folder:** 1.000 to 1.004 plant a crash, 4 to 7 minutes later, when the installer's registry key is missing. Here one console line is written and nothing is planted. | - |

## New variables

| variable | default | 1.004 behaviour with |
|---|---|---|
| `$pref::OpenGL::applyVSync` | true | false |
| `$AI::formationModeFix` | 1 | 0 |
| `$playRecordingVersion` | 0 | 0 |
| `$Server::banByPort` | false | true |
| `$Server::banPersist` | true | false |
| `$Server::chatTrueSender` | true | false |
| `$Telnet::allowEmptyPassword` | false | true |
| `$Telnet::maxFailedLogins` | 8 | 0 |
| `$Telnet::lockoutSeconds` | 60 | no effect when `maxFailedLogins` is 0 |
| `$Telnet::maxConnections` | 8 | 0 |
| `$Debug::bayesEditor` | false | true |
| `$Console::logBufferLimit` | 10000 | 0 |

The two ban variables are read when the ban list is first used: set them in the script the server starts with.

## The repairs of crashes and faults, by kind

- **Null and stale objects:** StaticShape animation with duration 0 (divide by zero while a mission loads), the light map cache
  on map load, volumetric render, a weapon whose projectile is not loaded, a vehicle with no computer, a nav at an invalid
  location, invalid damage parts of internal mounts, vehicles loaded on the client side of a server, the wait room (to
  another wait room, left with no stream, a neutral player in the team list), undefined campaign maps, the keymap editor
  with `bindCommand()` binds, a mission without terrain, the map view with no control object, a NULL control in the tab
  list, `TimedTransition` with a null axis, the shutdown notify panel, a ghost terrain or interior loaded again, a flyer's
  collision radius left unset (a crash at join), `SimTerrain::calcIntensity`, missing textures.
- **Pointers to deleted targets:** a vehicle, turret, flyer or camera has one delete notice for each object it points to, shared by
  several fields. 1.004 cancelled it when one field let go, and the others kept a pointer to freed memory. It is now kept until the
  last one lets go.
- **Script commands with missing, wrong or very long values:** unknown vehicle ids and bare classes in `newObject`, the Ted commands
  without the editor, commands for the canvas or the squad when there is none, text used as a format string, division of the
  lowest number by -1, long texts in `strcat`, `convertSpaces`, `schedule`, `echo`, exports, binds and menus, a script token of 4096
  letters, writing outside the writable folders (a line now, not the end of the program). The mission editor's Apply ended the
  Clang exe.
- **Freezes by a math error:** `acos`, `asin`, `atan2` and `sqrt` calls that can leave their range in play are guarded
  (`m_domain.h`). A math error is written to the console, not shown in a box that stops the game (`port/README.md`).
- **Hangs:** the master server heartbeat looked up host names on the game's thread, so a dedicated server froze for about 30 s
  every two minutes once the old masters were gone; it is now done beside the game, with a cache. `kick()` and `ban()` of a player who
  is being removed no longer hang up twice. A chat text or picture that does not fit its margins no longer loops for ever.
- **Graphics and window:** no surface after a refused OpenGL context, OpenGL when the window becomes active again, gamma without
  a device, an empty list of modes, a screen fade with values never set, a terrain view that covers no line, texture names of
  bitmaps freed during play.
- **Damaged files:** volumes, saved games, recordings, palettes, sounds, landscape rules, terrain blocks, interface files, and
  resources of an unknown or wrong kind. Lengths and counts are held inside the file; a bad file is refused, most with a console line.
  A second recording started over a running one ends the first.
- **Network packets:** the length and count fields that were found without a test are now held to the packet and to the
  buffer they fill: players, missions, scores, paths, shape groups, names, sounds, CD tracks, skins, priority messages, join requests,
  loadouts, the game info answer and the master server list. Ids of vehicles, weapons, turrets, projectiles, beams, animations and
  sky textures are checked before use; an unknown one is an invalid packet or is skipped. A new ghost must be a network object.
  Events that only a server sends are refused by a server, and an event that names its sender must name the client it came
  from. The ack header, the list of waiting events and the packet rate are held to what a stock sender can produce.
- **Leaks:** console and chat events, the parser after a syntax error, `dataStore`, AI decision nets at a pilot reload, campaign
  pilots, news and encyclopedia entries, turret fire names, projectile shapes, ghost records, packet streams of dropped players,
  resource locks, telnet sockets, OpenGL textures, and one block of each terrain (about 1.2 MB at every map load).
- **Small ones:** the IRC word filter, `browseBox`, the terrain editor's lists, bytes of a nav marker that were never set.

## Known faults not repaired

- The software renderer can crash when it draws a stretched texture. OpenGL is not affected.
- `newObject` with one of about 20 screen classes ends a dedicated server. Only its owner can type that.
- A stock 1.004 client can end at a map change in our test setup, on this server and on a stock 1.004 server alike.

## What was tested

**Nobody has played this version yet.** All runs were made under Wine, without a real screen, graphics card or sound:
- New server with new client, new server with stock 1.004 client, stock 1.004 server with new client: join, chat, drop in, play. The
  new client also went through a map change and left cleanly.
- 24 maps on a dedicated server with 12 computer pilots each: the same console log as the version before, but for numbers.
- Saved games written by this exe and by stock 1.004 load in each other. A recording made on a 1.004 server plays to its end.
- A campaign mission, and a hosted game with 16 computer pilots over a map change.
- 36 faults set off in the version before and gone in this one, most of them script lines that ended a server. A ban with a server restart, and the telnet rules.

**Only read, not seen in a run:** VSync, the depth buffer, the resolution list and display scaling, the mission editor, the
formation follower, the master server list, a false chat sender, a ban of a client that comes back on another port, and the
checks against bad network packets. The longest run was about 7 minutes.
