# Jedi Outcast: the multiplayer menus' system calls

> **Status:** partial · **Code:** `src/engines/idtech3/jk2/ui_host.cpp`, `client/server_lists.cpp` · **Checked against:** the code only (the game's own `ui.qvm`, run in Reluva, and `jk2mp.exe`) · **Confidence:** from the code unless marked

## Overview

Multiplayer's menus are `vm/ui.qvm` in `assets0.pk3` (MD5
`831a90b7f33333ff6b183d413e3833d4` in 1.02a): 90,756 instructions in 657
functions, 203 calls through function pointers. They reach the engine
through numbered system calls (see [../../../formats/qvm.md](../../../formats/qvm.md)).
Unlike Elite Force's, the numbers are the ones the GPL Jedi Outcast
source's multiplayer `ui_public.h` lists, in its order: that list was
read as documentation, and each call below was checked against what
1.02a's `ui.qvm` passes to it (`reluva-tool idtech3 qvm-info` for the
numbers it uses, `ui-run -trace` for the arguments). The GPL source is
1.04's, not 1.02a's; where they could differ, 1.02a's bytecode decides.

`qvm-info` finds calls 0–6, 10–17, 18, 20–22, 24–28, 31, 39–45, 50, 51,
56–62, 64–69, 72–92, 100–106, 200 and 201 named in the code. The ones
reached only through function pointers (the menus' drawing and key
functions, kept in a table) aren't in that list, so every call of the
order is answered.

`vmMain(0)` returns 6, the API version; the other commands are Quake
III's (1 init (its argument 1 when started over a match: the menus then
load their in-game set, `ui/jk2mpingame.txt`, not the main one), 2 shutdown, 3 key event, 4 mouse event, 5 refresh, 6 is
fullscreen, 7 set active menu, 8 console command, 9 draw the connect
screen). While not connected, Reluva opens the main menu when none covers
the screen, as for Elite Force.

## How it works

### The calls

| # | Call | What Reluva does |
|---|---|---|
| 0, 1 | `Error(text)`, `Print(text)` | stops the menus; prints |
| 2 | `Milliseconds()` | the page's clock |
| 3–9 | `Cvar_Set`, `Cvar_VariableValue`, `Cvar_VariableStringBuffer`, `Cvar_SetValue`, `Cvar_Reset`, `Cvar_Create`, `Cvar_InfoStringBuffer` | Quake III's, on the page's cvars |
| 10–12 | `Argc`, `Argv`, `Cmd_ExecuteText(when, text)` | the commands are run by the page (below) |
| 13–17 | `FS_FOpenFile`, `FS_Read`, `FS_Write`, `FS_FCloseFile`, `FS_GetFileList` | as Elite Force's (`VmFiles`) |
| 18 | `R_RegisterModel(name)` | a handle; the main menu's turning emblem, `jk2logo.md3` |
| 19 | `R_RegisterSkin` | not called |
| 20 | `R_RegisterShaderNoMip(name)` | a handle; 0 for a missing picture, which the menus check |
| 21, 22, 24, 25 | `R_ClearScene`, `R_AddRefEntityToScene(refEntity)`, `R_AddLightToScene`, `R_RenderScene(refdef)` | the scene, with Jedi Outcast's 212-byte `refEntity_t` (`jk2/ref_entity.h`); the refdef's rectangle is in 640 x 480 and scaled to the frame |
| 26, 27 | `R_SetColor(rgba)`, `R_DrawStretchPic(x, y, w, h, s1, t1, s2, t2, shader)` | pictures, in 640 x 480 |
| 28 | `UpdateScreen` | nothing: the page draws each frame |
| 31, 32 | `S_RegisterSound`, `S_StartLocalSound(sound, channel)` | the menus' sounds |
| 33–41 | the key calls (`Key_KeynumToStringBuf` ... `Key_SetCatcher`) | as Quake III's, on the page's bindings; Quake III's key numbers (`K_MOUSE1` 178, the character flag 1024) |
| 42 | `GetClipboardData` | empty |
| 43 | `GetGlconfig(glconfig)` | 11,332 bytes: three 1,024-byte strings and 8,192 of extensions, then Quake III's 17 words; it reports 640 x 480, the size the menus draw in |
| 44 | `GetClientState(state)` | 12 bytes of state, then three 1,024-byte strings |
| 45 | `GetConfigString(index, buffer, size)` | the match's, when connected |
| 46–49, 73–82, 89–92 | the server list's (`LAN_*`) | the server lists (below) |
| 50, 51 | `Cvar_Register`, `Cvar_Update` | Quake III's `vmCvar_t` |
| 52 | `MemoryRemaining` | 8 MB |
| 56 | `R_RegisterFont(name)` | `fonts/<name>.fontdat`, its picture `fonts/<name>` ([fonts.md](../../../formats/fonts.md)) |
| 57, 58, 59 | `R_Font_StrLenPixels(text, font, scale)`, `R_Font_StrLenChars(text)`, `R_Font_StrHeightPixels(font, scale)` | measured as the font lays the text out |
| 60 | `R_Font_DrawString(x, y, text, rgba, font, charLimit, scale)` | the text as pictures; below |
| 61 | `AnyLanguage_ReadCharFromString(&text)` | the byte there, the pointer moved past it: 1.02a's languages are all one byte a letter |
| 62 | `R_ModelBounds(model, mins, maxs)` | the model's first frame's |
| 63–69 | `PC_AddGlobalDefine`, `PC_LoadSource`, `PC_FreeSource`, `PC_ReadToken`, `PC_SourceFileAndLine`, `PC_LoadGlobalDefines`, `PC_RemoveAllGlobalDefines` | the menu scripts, through the engine's script reader; a token (`pc_token_t`) is its type, subtype, int, float, then 1,024 bytes of text |
| 70, 71 | `S_StopBackgroundTrack`, `S_StartBackgroundTrack(intro, loop)` | the Menu page's music |
| 72 | `RealTime(qtime)` | the local time |
| 83–87 | `CIN_PlayCinematic(name, x, y, w, h, bits)`, `CIN_StopCinematic`, `CIN_RunCinematic`, `CIN_DrawCinematic`, `CIN_SetExtents(handle, x, y, w, h)` | the engine's videos (below) |
| 88 | `R_RemapShader(from, to, offset)` | what's drawn with one shader drawn with another, everywhere the renderer draws, the time offset given as text (0x410601); only a menu script's `remap` command calls it, and no menu of any release has one |
| 100–106 | `memset`, `memcpy`, `strncpy`, `sin`, `cos`, `atan2`, `sqrt` | the interpreter's own |
| 200, 201 | `SP_Register(package)`, `SP_GetStringTextString(reference, buffer, size)` | the string packages, in `sp_language`'s language ([strings.md](../../../formats/strings.md)) |

### Text

`R_Font_DrawString`'s sixth argument is a number of letters, not a width
in pixels as in the single-player engine (jk2sp.exe's font drawer,
0x463370, stops at the first letter that would take the text past it,
0x46353d; its menus and client game both pass widths): the GPL multiplayer renderer
names it `iCharLimit`, and 1.02a's menus pass a list column's or an edit
field's `maxChars`/`maxPaintChars` (a map list column of 25 shows whole
map names; read as pixels it cut them to three letters). Letters and
spaces count; colour codes and line breaks don't. -1 is no limit.

The font handle's two high bits are styles: `0x80000000` a drop shadow,
`0x40000000` blinking. The shadow is the text again, offset by the
font's point size times the scale times 0.075 (rounded), in grey (0.15,
0.15, 0.15) whatever its colour codes say. Blinking text isn't drawn every other 128
ms of the engine's clock.

The menu scripts' names may start with `@` (`@MENUS2_PLAY`, a string
package reference): the script reader keeps it as part of the name, as
Raven's does.

### Commands

The menus run their commands through `Cmd_ExecuteText`; the Menu page
acts on the ones that leave it (`map`, `connect`, `demo`, `quit`,
`vid_restart`) as for Elite Force. The main menu starts its music with
the `music` command (`music music/mp/duel`), not the background track
call; one name is both the intro and the loop.

### The server lists

Unlike Elite Force's menus, which keep their own list and ask for pings
one by one, Jedi Outcast's have the engine keep a list per source (0 the
local network, 1 the Internet, 2 the favourites; 3, the old mplayer
list, is always empty) and page through it by number
(`client/server_lists.h`):

- **Searching.** Get New List runs `localservers` (a `getinfo xxx`
  broadcast, twice, to ports 27960–27963) or `globalservers 0 15 full
  empty`, the protocol from the `protocol` setting. The masters are
  `sv_master1` to `sv_master3`: `masterjk2.ravensoft.com`, as in
  `jk2mp.exe`, then the community's `master.ouned.de` and
  `master.jkhub.org`. `LAN_GetServerCount` is -1 for the Internet list
  until a master answers.
- **Visible and pinged.** Before a search the menus mark every slot
  visible (`LAN_MarkServerVisible(source, -1, 1)`), while the list is
  still empty; the original's lists are fixed arrays, so the marks stay
  with the slots and the servers that fill them. Each frame
  `LAN_UpdateVisiblePings` sends `getinfo xxx` to each visible server not
  asked yet (32 at a time), and fills in its fields from the answer; a
  server not answering within `cl_maxPing` (at least 100 ms) keeps a
  ping of 0, which the menus leave out. It returns 1 while any is
  waiting.
- **What the menus read.** `LAN_GetServerInfo` gives the fields as an
  info string: `hostname`, `mapname`, `clients`, `sv_maxclients`, `ping`,
  `minping`, `maxping`, `game`, `gametype`, `nettype` (1, UDP), `addr`,
  `sv_allowAnonymous`. `LAN_CompareServers` sorts by name, map, players,
  game type or ping (keys 0–4), names without regard to case.
- **Server Info.** `LAN_ServerStatus(address, buffer, size)` sends
  `getstatus`, again each second until the server answers, and returns 1
  with its answer: the settings line, a backslash, a backslash and a
  player's line (`score ping "name"`) for each player, then a last
  backslash. No address forgets the requests.
- **Favourites.** `LAN_AddServer` returns 1 added, 0 already there, -1
  the list full (128).
- **The cache.** `LAN_SaveCachedServers` (0x40faa0) writes
  `servercache.dat` in the install's folder: the Internet list's count,
  the favourites', a third list's (empty), the arrays' size in bytes
  (0x55800), then the three arrays whole, 2,048, 128 and 128 entries.
  An entry is the engine's `serverInfo_t`, 152 bytes: the address
  (`netadr_t`: its type, 4, the address's bytes, ten unused, the port in
  network order), the host, map and game names 32 bytes each from 0x14,
  then net type, game type, clients, most clients, least and most ping,
  ping, whether shown, and `sv_allowAnonymous` (0x74 to 0x94; filled at
  0x40d236 on). 1.03's and 1.04's are 164: `needpass`, `truejedi`,
  `wdisable` and `fdisable` from 0x94 (0x40d9cc on), so 0x5c400 in all.
  `LAN_LoadCachedServers` (0x40f990) reads them back, the local list
  emptied; a file of another size empties them all.

The Join Server menu's "Server Refresh Time" stays empty, in the
original too: 1.02a's menus pass the same text buffer as both the
setting's name and its value (`Cvar_Set` gets one address twice, both
`va()` results sharing a buffer), so the time is stored under a setting
named after itself.

### Settings the menus show

`jk2mp.exe` registers its server's settings as it starts, before any
game (from 0x44dcfc): `dmflags` 0, `fraglimit` 20, `timelimit` 0,
`duel_fraglimit` 10, `g_maxHolocronCarry` 3, `g_privateDuel` 1,
`g_saberLocking` 1, `g_maxForceRank` 6, `g_forceBasedTeams` 0,
`g_duelWeaponDisable` 1, `g_needpass` 0, `g_gametype` 0 (latched),
`sv_hostname` `noname` (archived), `sv_maxclients` 8 (latched, not
archived), the server's rates and pings, `sv_fps` 20 and the others, and
`protocol` 15 (read-only). Reluva registers the same when a session
starts (`GameInfo::serverCvars`), so Create Server shows them. The
default keys and settings are in `mpdefault.cfg`, which the multiplayer
engine runs first (`default.cfg` is single player's), then the player's
config (`jk2mpconfig.cfg`, unless started in safe mode) and
`autoexec.cfg` (0x429aac–0x429ad4); Reluva runs its own `reluva.cfg` in
the player's config's place.

### Patches

The 1.03 patch replaces multiplayer's three QVMs (in `assets2.pk3`), and
1.04 replaces them again (`assets5.pk3`); the engine changes alike in
both. Reluva tells the releases apart by their paks (`GameInfo::
jediRelease`, [../README.md](../README.md), Releases) and gives each its
own ways (`jk2mp.exe` 1.02a, 1.03 and 1.04 compared function by
function):

- **The API.** 1.03's and 1.04's `ui.qvm` returns 7 from `vmMain(0)`; their
  engines accept only 7 (1.03 0x411e7c, 1.04 0x411e9c), 1.02a's 6.
- **Three new calls at 61 to 63** (1.03's jump table at 0x410e98), 1.02a's
  62 to 92 moving to 64 to 94: 61 `Language_IsAsian` (`sp_language` 4, 5
  or 8, 0x4773e0), 62 `Language_UsesSpaces` (0 for 5 or 8, 0x477410), 63
  `AnyLanguage_ReadCharFromString(text, &advance, &trailingPunctuation)`
  (0x4771b0): the character, its size in bytes written to the second
  argument, and, given a third, whether it's punctuation that may end a
  line. It reads two bytes where `sp_language` takes them: Korean (4)
  a first byte 0xb0 to 0xc8 and a second 0xa1 to 0xfe (0x477300), Big5
  (5) 0xa1 to 0xc6 or 0xc9 to 0xf9, then 0x40 to 0x7e or 0xa1 to 0xfe
  (0x477330), Shift-JIS (8) 0x81 to 0x9f or 0xe0 to 0xef, then 0x40 to
  0x7e or 0x80 to 0xfc (0x477390); such a letter is the two bytes as a
  number, first byte high. Punctuation is Big5's 0xa140 to 0xa153
  (0x477370), Shift-JIS's 0x8140 to 0x8151 (0x4773c0), none of Korean's,
  and otherwise one of `!?,.;:` (0x4772c8). 1.02a's own reader
  (0x473e50) always reads one byte: its language test (0x4b0fa0)
  answers 0. Reluva reads them alike (`readPatchedChar`,
  `jk2/font_set.h`).
- **Keys.** The engine numbers keys its own way from 1.03 on (its key
  names at 0x4f6bbc in 1.04, 16 bytes a key): Enter 10, Backspace 8, the
  arrows 170 to 173, F1 28, `MOUSE1` 141, and more; typed text (`1024`
  and up) as before. A key's number comes from its Windows virtual key
  (1.04's 0x4470d0, 1.03's 0x447240, the same table): the key under
  Escape is always `CONSOLE` (26), by its scan code 0x29; the keys in its
  table (0x502aa0, two numbers a virtual key, the second for the
  extended keys: Enter 10 against the keypad's 13) are theirs, letters
  as capitals (`A` 65); any other key is its unshifted character as
  `MapVirtualKeyA` gives it, so a character past ASCII is its
  Windows-1252 byte: `EURO` 128, `CIRCUMFLEX` 136 (and where that's
  another key's number, it's that key: `„` is F5's 132). `SHIFT_ENTER`,
  `SHIFT_SPACE` and `SHIFT_KP_ENTER` (155, 160, 164) are only other names
  for Enter, Space and the keypad's Enter (10, 32, 13) in binds.
  `CONSOLE` never reaches the menus or the bindings: it opens the
  console while Shift is held, and closes it (1.03 0x409cc2, 1.04
  0x409cd2). Reluva changes a key's number where it meets the menus: the
  key event's, and the key calls' (33 to 36), whose bindings stay in
  Quake III's numbers, with Reluva's own past them for the keys Quake
  III hasn't (`q3key::kFirstOwn`; `jk2/patched_keys.h`).
- **The server lists.** `LAN_GetServerInfo` gives `needpass`, `truejedi`,
  `wdisable` and `fdisable` in `sv_allowAnonymous`'s place, as servers of
  these releases send them (see [network.md](network.md), Patches).
- **Text.** The patch's string packages (`strip/MENUS0.sp` to `MENUS3.sp`)
  add Chinese and Spanish ([strings.md](../../../formats/strings.md)).
- **The settings shown.** `version` says the release's
  (`JK2MP: v1.03 win-x86 Apr 30 2002`, `JK2MP: v1.04 win-x86 Jul  3
  2002`), and 1.04's `protocol` is 16.

### Videos

The menus play videos through the engine (`jk2mp.exe`'s cases 0x41057a
to 0x4105e0, its client's 0x404940 on). Up to 16 play at once, each in
a slot. A name without a folder is under `video/`, `.roq` unless it has
a type; a name already playing shares its slot, unless the bits ask for
the engine's own (1); one that can't be read gives -1. Running a video
decodes the frames due by the clock and answers its state: playing (1),
or idle (0) at its end, where it's held (bit 4), starts again (bit 2),
or is let go; its last frame stays drawn. Drawing puts the frame where
its extents say, in screen pixels as they are. Stopping lets it go.
Unless silent (bit 8) the video's own sound plays as its frames are
decoded. With all 16 playing, another ends the game
(`CIN_HandleForVideo: none free`, `Com_Error`'s drop): the main menu
shows why.

Every video the menus start is looping and silent (bits 10): Create
Server's map preview (owner draw 255) plays `video/<map>.roq` if there's
one, else shows the levelshot. No release has such a video, so in the
shipped games only a mod's would play.

## In Reluva

The menus' calls are answered by `jk2::UiHost` (`jk2/ui_host.cpp`), the
server lists' by `client/server_lists.cpp`. Calls it doesn't handle yet
are counted (`unhandled()`).

## Sources and checks

- **Where the facts come from:** 1.02a's `ui.qvm`, through `qvm-info`
  and `ui-run -trace`, and the GPL Jedi Outcast source's multiplayer
  `ui_public.h`, `ui_main.c` and renderer `tr_font.cpp`, read as
  documentation for the order of the calls and what they do; the code is
  new.
- **How it was checked:** the menus run in Reluva: the main menu with its
  emblem, Play, Setup's Player and Video pages, Controls with the
  bindings, Create Server with the map list and its levelshot, Join
  Server listing a stand-in server on the local network (a script
  answering `getinfo` and `getstatus` as a 1.02 server does). The
  settings' defaults and flags were read from `jk2mp.exe`'s calls (each
  name, value and flags pushed before the call at 0x42a870). The music
  decodes (`ui-run` reports it: 76.1 s, 44,100 Hz, stereo). A unit test
  (`idtech3.unit.network`, "server lists") covers the lists, pings,
  favourites and status. A game-files step (`jk2-menus`) records the
  main menu, Setup, Create Server and Join Server reached by clicking.
  Not compared with the original's screens. The same step runs on 1.03's
  and 1.04's menus (records `jk2-1.03/`, `jk2-1.04/`), their text found
  and the clicks reaching Create Server and Join Server; a unit test
  (`idtech3.unit.input`, "key bindings") turns every key to 1.04's
  number and back. Another (`idtech3.unit.formats`, "cinematic slots")
  plays a made-up RoQ in the slots: shared and the engine's own, run,
  drawn where its extents say, looped, held, let go and stopped. In
  Reluva's window, a video put in as `video/ffa_bespin.roq` played in
  Create Server's map preview.

### Open questions

- The menus register four pictures 1.02a's paks don't hold
  (`levelshots/ffa_bespin_small`, `menu/art/jk2unknownmap`,
  `menu/art/3_cursor2`, `gfx/2d/crosshairj`); they get 0 and the menus
  draw something else (the map preview is `levelshots/<map>`). Whether
  the original draws anything for them isn't confirmed.
- The Internet list hasn't been tried against a master from here (the
  test machine's network doesn't reach them); the local list has, with a
  stand-in server.
