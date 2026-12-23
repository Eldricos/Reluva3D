# Elite Force: how single player's DLLs and the engine talk

> **Status:** done · **Code:** `src/engines/idtech3/eliteforce/sp_game_host.cpp`, `sp_ui_host.cpp` · **Checked against:** the code only (`stvoy.exe`), with the retail DLLs running through Reluva's side of it · **Confidence:** from the code unless marked

## Overview

Single player's game logic lives in two native DLLs that the x86 interpreter
runs (see [../../../../../common/x86/README.md](../../../../../common/x86/README.md)):

- `efgamex86.dll` holds the server game and, in the same DLL, the client
  game (cgame).
- `efuix86.dll` holds the menus.

This page lists what each passes the other, as found in the 1.2 release.

Raven's Elite Force source was not used. "JK2" below means Jedi Outcast's
single player.

Calls are cdecl throughout. Pointers are addresses in the emulated
process's memory.

## How it works

### The server game (`efgamex86.dll`)

The engine calls `GetGameAPI(import)` with a table of 40 engine functions.
It returns a pointer to the game's table. While running, `GetGameAPI`
reads `ext_data/weapons.dat` through slots 14 and 15.

#### The engine's functions (import table)

| Slot | Function | Notes |
|---|---|---|
| 0 | `Printf(fmt, ...)` | |
| 1 | `WriteCam(text)` | appends to `maps/<map>_cam.map` |
| 2 | `Error(level, fmt, ...)` | doesn't return |
| 3 | `Milliseconds()` | |
| 4 | `Cvar(name, value, flags)` → `cvar_t*` | the engine's own cvar structure: string at +4, value at +0x1c, integer at +0x20 |
| 5 | `Cvar_Set(name, value)` | |
| 6 | `Cvar_VariableIntegerValue(name)` | |
| 7 | `Cvar_VariableStringBuffer(name, buffer, size)` | |
| 8, 9 | `Argc()`, `Argv(n)` → string | `Argv` returns a pointer |
| 10–13 | `FS_FOpenFile(path, &handle, mode)`, `FS_Read(buffer, length, handle)`, `FS_Write(buffer, length, handle)`, `FS_FCloseFile(handle)` | |
| 14, 15 | `FS_ReadFile(path, &buffer)` → length, `FS_FreeFile(buffer)` | |
| 16 | `AppendToSaveGame(chunkId, data, length)` | |
| 17 | `ReadFromSaveGame(chunkId, buffer, length)` | Chunk IDs are four characters (the engine's own are `TIME` and `TIMR`). |
| 18 | `SendConsoleCommand(text)` | |
| 19 | `DropClient(clientNum, reason)` | |
| 20 | `SendServerCommand(clientNum, fmt, ...)` | |
| 21, 22 | `SetConfigstring(index, text)`, `GetConfigstring(index, buffer, size)` | |
| 23, 24 | `GetUserinfo(n, buffer, size)`, `SetUserinfo(n, text)` | |
| 25 | `GetServerinfo(buffer, size)` | |
| 26 | `SetBrushModel(entity, name)` | |
| 27 | `Trace(results, start, mins, maxs, end, passEntity, contentMask)` | |
| 28 | `PointContents(point, passEntity)` | |
| 29, 30 | `InPVS(p1, p2)`, `InPVSIgnorePortals(p1, p2)` | |
| 31 | `AdjustAreaPortalState(entity, open)` | |
| 32 | `AreasConnected(area1, area2)` | |
| 33, 34 | `LinkEntity(entity)`, `UnlinkEntity(entity)` | |
| 35 | `EntitiesInBox(mins, maxs, list, max)` | |
| 36 | `EntityContact(mins, maxs, entity)` | |
| 37 | `VoiceVolume`: not a function but a pointer to an array of ints, one per entity | the sound code writes how loud each entity's voice is |
| 38 | `Malloc(size)` | Unlike JK2, there's no tag or "zero it" argument. |
| 39 | `Free(pointer)` | |

This is JK2's list without `FlushCamFile`, `FS_GetFileList`, `totalMapContents`, `bIsFromZone` and the Ghoul2 functions.

#### The Expansion Pack's engine

The Expansion Pack (its CD's `Setup/stvoy.exe`, 675,840 bytes, without
copy protection; its `efgamex86.dll`, 999,500 bytes) changed this
interface, as far as the game DLL sees it, in four places. The rest (the
client game's numbered calls 0–70, the menus' table, `cvar_t`, API
version 6) is as 1.x's. Found by setting the two engines' tables side by
side (1.1's filled at 0x4286eb, the Expansion Pack's at 0x4254db) and
comparing each slot's code, and the DLLs' own `Init` and `ReadLevel`.

- **The engine's table has 42 slots.** Two are new and the rest move:
  - slots 0–15 as above;
  - **16:** `FS_GetFileList(path, extension, buffer, size)` → count, as
    Jedi Outcast's (`$modlist` lists mods); see "Listing files" below;
  - **17, 18:** `AppendToSaveGame`, `ReadFromSaveGame` (1.x's 16, 17);
  - **19:** the same read, with a different chunk next rewinding and
    giving 0 instead of failing (an optional chunk; 0x427e50 calls the
    reader with a flag of 1 where slot 18 passes 0). Nothing calls it: the
    engine only puts it in the table (0x42560d), and the game DLL, which
    copies the table to 0x20284950 (0x200691ce), never names slot 19's
    address (0x2028499c) or reads the table any other way;
  - **20–41:** 1.x's 18–39 (`VoiceVolume` at 39).

  `ReadFromSaveGame` takes a fourth argument, as Jedi Outcast's: with no
  buffer given, the engine makes one ("Unable to allocate memory for
  chunk %s") and stores it there; a length of 0 takes the chunk whatever
  its length; it returns the length.
- **`Init` has Jedi Outcast's arguments:** `Init(mapname, spawntarget,
  checksum, entities, levelTime, randomSeed, globalTime, savegameLoaded,
  loadTransition)`. The DLL (0x20068ef0) reads the checksum third and
  tests the second as a string; the eighth and ninth it keeps.
- **`ReadLevel(autosave, loadTransition)`:** one more argument.
- **`maptransition <map> <spawntarget>`:** the game names where the
  player arrives (1.x's: `maptransition <map>`), which `Init` is handed.

#### Listing files

The game's one use is for NPCs: after `ext_data/NPCs.cfg` it lists
`ext_data` for `.npc` into a 2048-byte buffer and adds each file
(`ext_data/<name>`) to the definitions, all within 64 KB ("NPC
extensions (*.npc) are too large"). The Expansion's pak3.pk3 has one,
`ext_data/addon.npc`: Dischler (Virtual Voyager deck 15), Boothby (the
holodeck garden), Proton, Chaotica and others.

The engine's listing (0x415700 in its `stvoy.exe`):

- A null path gives 0; a null extension is taken as empty (any file).
- `$modlist` lists the mods instead (0x415a00; 1.2's single-player engine
  at 0x417170 and its multiplayer one at 0x420220 do the same, for their
  menus' Mods screens, which set `fs_game` and run `vid_restart`):
  - the install folder's folders (fs_basepath, as the system lists them),
    except the base game's (`baseEF`, ignoring case) and those starting
    with `.`;
  - only those holding a `.pk3` of their own;
  - each written as its name and then its description, each with a NUL.
    The description is the first 48 bytes of `<mod>/description.txt`, up
    to a NUL, or the name if that file is missing or empty.
  - The buffer is first emptied. The list stops at the first mod that
    would leave 2 bytes or fewer, with no extra NUL after the last.

  Reluva lists them the same way (`listMods` and `packModList` in
  `filesystem.cpp`), and loads the one chosen (see "Mods" in
  [idtech3.md](../../../README.md)).
- The search path is walked in order. A pak's files are taken in the pak's
  own order when:
  - the file's folder is at least as long as the path and starts with it
    (ignoring case; there's no check for a slash after it, so `ext_dataX/`
    matches `ext_data` too);
  - it is at most two slashes deeper than the path (one subfolder down);
  - its name is longer than the path and extension together, and ends in
    the extension (ignoring case).

  A loose folder's files are only that folder's own, with the extension.
- The name given is the rest after the path, a leading slash dropped.
  A name already in the buffer (ignoring case) isn't added again.
- The buffer holds the names one after another, each ended by a NUL, and
  the list by an extra NUL. A name is added only if its length, plus what
  the buffer already holds, plus 2 fits in the size. One that doesn't fit
  is skipped, and later names are still tried. At most 4095 are listed.
- It returns how many names it wrote.

Reluva follows this (`expansionFileList` and `packFileList` in
`sp_game_host.cpp`).

Where a folder's listing reaches the game (loose files, mods, the order
paks are searched in), Reluva puts names in the order Windows lists an
NTFS folder: compared with a to z taken as upper case, so `_` comes after
the letters (`fs::windowsNameLess`). The order is then the same on Linux
and macOS, whose own listings come in other orders. Names that differ only
in case, which only those systems can hold, are ordered by their bytes.

Reluva's host (`sp_game_host.cpp`) recognises the Expansion Pack's DLL by
its signature and lays its table out so, passing the extra arguments;
borg1, a Virtual Voyager deck (`tour/deck01`) and `_holodeck_proton` run
(`reluva-tool idtech3 sp-run`).

#### The game's functions (export table)

| Offset | Field |
|---|---|
| 0 | API version: 6. The engine refuses anything else ("game is version %i, not %i"). |
| 1 | `Init(mapname, checksum, entityString, levelTime, randomSeed, globalTime, savegameLoaded)` |
| 2 | `Shutdown()` |
| 3 | `WriteLevel(autosave)` |
| 4 | `ReadLevel(arg)` |
| 5 | `GameAllowedToSaveHere()` |
| 6 | `ClientConnect(clientNum, firstTime, savegameLoaded)` → refusal text or 0 |
| 7 | `ClientBegin(clientNum, usercmd, savegameLoaded)` |
| 8 | `ClientUserinfoChanged(clientNum)` |
| 9 | `ClientDisconnect(clientNum)` |
| 10 | `ClientCommand(clientNum)` |
| 11 | `ClientThink(clientNum, usercmd)` |
| 12 | `RunFrame(levelTime)` |
| 13 | `ConsoleCommand()` |
| 14 | `gentities`: the entities, set by the game |
| 15 | `gentitySize`: 0x420 (1056) |
| 16 | `num_entities` |

The fields are 4 bytes each, so offset n is at byte 4n.

The engine starts a level's clock at 1000 ms: `Init` is handed 1000, then three `RunFrame`s run 100 ms apart before anyone joins. The game relies on the clock not starting at 0. A `ref_tag` with a target schedules its link-up for `level.time + 0.1`, truncated to an integer. That link-up is what adds the tag that camera moves and pans aim at. From 0 it would be due at 0, which means never thinking.

`Init`'s arguments are, in order:

- the `mapname` cvar's text;
- `sv_mapChecksum`'s integer;
- the map's entity string, copied from the BSP;
- the server's time;
- the engine's frame time: the clock as the frame began (0x670b84, set
  at 0x414678 each frame), which the engine has just also set as
  `sv_serverid` (0x428d12); Jedi Outcast's GPL source passes its
  `com_frameTime` at the same place;
- the current time (0x413fa0, read at the call, 0x4288ba);
- whether a saved game was just loaded.

That's JK2's `Init` without `spawntarget` and `qbLoadTransition`.

The player state the server copies out of each client is 544 bytes (136
words).

### The client game (cgame, also `efgamex86.dll`)

This is Quake III's native-DLL convention:

- the engine calls `dllEntry(syscall)` with its system call function;
- it calls `vmMain(command, args...)` to run the client game.

#### Commands (the engine to the cgame)

| Command | Meaning |
|---|---|
| 0 | `Init(serverMessageNum)` |
| 1 | `Shutdown()` |
| 2 | `ConsoleCommand()` → handled |
| 3 | `DrawActiveFrame(serverTime, stereo)` |
| 4 | `CrosshairPlayer()` |
| 5 | `CameraPos(vec3 out)` → whether a cinematic camera is running. The server calls it while building a snapshot, to see from the camera rather than the player. |

#### System calls (the cgame to the engine)

`syscall(number, args...)`, 71 of them. Calls 0 to 25 are numbered as in JK2:

| Number | Call |
|---|---|
| 0–2 | `Print(text)`, `Error(text)`, `Milliseconds()` |
| 3–5 | `Cvar_Register(vmCvar, name, value, flags)`, `Cvar_Update(vmCvar)`, `Cvar_Set(name, value)` |
| 6–8 | `Argc()`, `Argv(n, buffer, size)`, `Args(buffer, size)` |
| 9–12 | `FS_FOpenFile`, `FS_Read`, `FS_Write`, `FS_FCloseFile` |
| 13–15 | `SendConsoleCommand(text)`, `AddCommand(name)`, `SendClientCommand(text)` |
| 16 | `UpdateScreen()` |
| 17–25 | collision: `CM_LoadMap(name)`, `CM_NumInlineModels()`, `CM_InlineModel(n)`, `CM_TempBoxModel(mins, maxs)`, `CM_PointContents(point, model)`, `CM_TransformedPointContents(point, model, origin, angles)`, `CM_BoxTrace` (7 arguments), `CM_TransformedBoxTrace` (9), `CM_MarkFragments(numPoints, points, projection, maxPoints, pointBuffer, maxFragments, fragmentBuffer)` → fragments, each (first point, count), as Quake III's |
| 26–33 | sound: `StartSound(origin, entity, channel, sfx)`, `StartLocalSound(sfx, channel)`, `ClearLoopingSounds()`, `AddLoopingSound` (4), `UpdateEntityPosition(entity, origin)`, `Respatialize` (4), `RegisterSound(name)`, `StartBackgroundTrack(intro, loop)` |
| 34–37 | force feedback, through `FFC10.dll` (Immersion's FEELit classes, whose exported names give the methods), for effects 0–31 and only while `use_ff` (default 0) is on. The engine plays up to four at once, each slot of up to three `CFeelEffect`s (0x9c7424, 33 an empty slot). **34** (0x441630) plays the effect, from the start again if it's already in a slot, else in an empty or finished slot, then sets the spring from `ff_defaultTension` (0–3: 0, 1000, 5000, 10000); **35** (0x4414f0) plays it only if it isn't already playing (`GetStatus`), so a held effect isn't restarted each frame; **36** (0x441780) stops it (`Stop` on each slot holding it); **37** (0x441750) stops all. Each returns 0. Reluva passes them to `raven::FeelForces` ([force-feedback.md](force-feedback.md)) |
| 38–42 | `R_LoadWorldMap`, `R_RegisterModel`, `R_RegisterSkin`, `R_RegisterShader`, `R_RegisterShaderNoMip` |
| 43–48 | `R_ClearScene`, `R_AddRefEntityToScene`, `R_LightForPoint(point, ambient, directed, dir)` (the light grid as stored, without the models' minimum ambient; 0 when the level has no grid), `R_AddPolyToScene` (3), `R_AddLightToScene` (5), `R_RenderScene(refdef)` |
| 49, 50 | `R_SetColor(rgba)`, `R_DrawStretchPic` (9) |
| 51 | `R_DrawScreenShot(x, y, w, h)` (floats): the engine's screen capture, through the renderer's raw-image drawing, rows bottom first (the loading screen passes `0, 480, 640, -480`). The client game's loading screen (`0x200275d0`) draws `levelshots/<mapname>.tga` when `R_RegisterShaderNoMip` finds it and the game wasn't started from a saved game (`Init`'s load mode, kept at `0x2027dbf0`, not 1); otherwise it draws this: the saved game's picture, or the screen as the last level ended. For the fallback to happen, registering a shader that can't be found must give 0, as Quake III's renderer does |
| 52, 53 | `R_ModelBounds(model, mins, maxs)`, `R_LerpTag` (6) |
| 54 | `R_DrawRotatePic(x, y, w, h, s1, t1, s2, t2, angle, shader)`: the original renderer's render command 4. Its backend translates to the top-right corner `(x + w, y)`, rotates by `angle` degrees about the screen's z axis (clockwise on screen, since y points down), and draws the quad from `(-w, 0)` to `(0, h)` with `s1 t1` at `(-w, 0)`. The client game's one caller (`0x2001a790`) passes texture coordinates 0, 0, 1, 1 after scaling `x, y, w, h` from 640×480. |
| 55 | `R_Scissor(x, y, w, h)` (renderer entry 18). The client game's one caller (`0x2001a700`) scales the four from 640×480 first, as for its pictures; nothing in the DLL calls it, so Reluva ignores it |
| 56, 57 | `GetGlconfig(out)` (5196 bytes), `GetGameState(out)` (20100 bytes, Quake III's `gameState_t`) |
| 58–62 | `GetCurrentSnapshotNumber(&n, &time)`, `GetSnapshot(n, out)`, `GetServerCommand(n)`, `GetCurrentCmdNumber()`, `GetUserCmd(n, out)` |
| 63 | `SetUserCmdValue(weapon, sensitivity)` |
| 64 | `MemoryRemaining()` |
| 65–69 | ambient sound sets, as JK2: `S_UpdateAmbientSet(name, origin)`, `S_AddLocalSet` (5), `AS_ParseSets()` (reads `sound/sound.txt`), `AS_AddPrecacheEntry(name)`, `AS_GetBModelSound(name, stage)` |
| 70 | `S_GetSampleLength(sfx)` → int ms |

### The renderer's functions

Several of the tables above pass on the renderer's own entries. In the
engine's renderer table (API version 9):

| Entry | Function |
|---|---|
| 0 | `Shutdown` |
| 1 | `BeginRegistration` |
| 2 | `RegisterModel` |
| 3 | `RegisterSkin` |
| 4 | `RegisterShader` |
| 5 | `RegisterShaderNoMip` |
| 6 | `LoadWorld` |
| 7 | `SetWorldVisData` |
| 8 | `EndRegistration` |
| 9 | `ClearScene` |
| 10 | `AddRefEntityToScene` |
| 11 | `AddPolyToScene` |
| 12 | `AddLightToScene` |
| 13 | `RenderScene` |
| 14 | `LightForPoint` |
| 15 | `SetColor` |
| 16 | `DrawStretchPic` |
| 17 | `DrawRotatePic` |
| 18 | `Scissor(x, y, w, h)`: render command 3, four floats in screen pixels. The backend (`0x455635`) clips 2D drawing to `glScissor(x, height - y - h, w, h)` (y flipped: GL counts from the bottom), or to the whole screen when x is below 0 |
| 19 | `DrawStretchRaw` |
| 20 | `BeginFrame(stereo)` |
| 21 | `EndFrame(&frontEndMs, &backEndMs)` |
| 22 | captures the screen into a buffer at a given size (256×256 for saved games) |
| 23 | `LoadImageAt(name, &width, &height, buffer, flip)` (`0x453ba0`) → pixels, or 0: loads an image file (keeping it, after freeing the one kept before). With `buffer` and a size other than the image's, each pixel of `buffer` at `*width × *height` becomes the average of the image's pixels it covers (alpha 255), and that is returned; otherwise `*width` and `*height` get the image's own size and its pixels are returned. With `flip`, the rows are then reversed in place |
| 24 | frees the image entry 23 keeps (`0x453e60`; no arguments) |
| 25 | `MarkFragments` |
| 26 | `LerpTag` |
| 27 | `ModelBounds` |
| 28 | not the renderer's: engine code (`0x41de60`) put in the table (0x445339), beside the Aureal A3D sound code (the engine registers `a3d.dll`'s COM objects; its "RenderLeaf" code feeds the world to 3D sound). It keeps its four arguments. The fourth points at a mode: 1, or a different world from last time, frees and empties that code's caches (0x41ecc0, 0x41eca0); 2 on the same world empties them without freeing. Then, with a world loaded, it sends the world through the A3D interface its second argument points at (0x41def0, reached only from here). Nothing in the executable or the DLLs calls it, so the rest of its arguments' meaning can't change what the game does |

Entries 23 and 24 have one caller: the engine's saved-game writer
(`0x42a7f0`), called as `save(name, autosave)`. An autosave (`auto`, made
on loading a level whose name doesn't start with `_`) gets the level's
own picture as its `SHOT`: `levelshots/<map>.tga` through entry 23 at
256 × 256, flipped (rows bottom first); if there's none, the engine's held
screen capture (`0x40aab0`, captured then if none is held). A save the
player makes gets the screen capture. The name says `.tga`, but the
image loader takes the `.jpg` when there's no `.tga`, and every
levelshot the game ships is a `.jpg` (`levelshots/voy1.jpg`... in
pak0.pk3; single player has them for 16 levels, none for the rest: borg2, voy2...).
The held capture is the screen as the last level ended (kept for the
next level's loading screen), so levels reached by a level change
without a levelshot get that. Reluva's (`sp_play_page.cpp`,
`levelShot`) does the same; reading only the `.tga` made its autosaves'
pictures black.

### Scene entities

Single player's `refEntity_t` isn't Holomatch's (whose renderer, in the
patched Holomatch executable, numbers its effects its own way up to 14;
[syscalls.md](syscalls.md)). It's 152 bytes:
Quake III's fields up to the shader's time (128), 12 bytes of Elite
Force's, then a sprite's **radius at 144** and **rotation at 148**. The
renderer (`stvoy.exe`) takes Quake III's kinds only:

- `RE_AddRefEntityToScene` (`0x45c4d0`) refuses a type below 0 or from 8
  up ("bad reType");
- the front end (`0x447082`) adds a model (0), the camera-facing entity
  surfaces 2 to 6, and skips a portal (7); 1 is refused;
- the back end (`0x4653c0`) draws 2 as a sprite (rotation read first,
  then radius, as Quake III's), 3 as Quake III's beam (`0x463d40`: a
  tube of six sides, radius 4, from the origin to the old origin, added
  to what's behind it (`GL_ONE GL_ONE`): red, but green for skin number
  1 and (0.5, 0.5, 1) for 2, 0x463e78), 4 and 5 as the rail core and rings, 6 as lightning.

What the client game adds (its 43 calls to `R_AddRefEntityToScene`):
models; sprites (type 2, radius at 144, e.g. 10 or 14; at `0x2001ed8c`,
`0x200280e2`, `0x2002cdd6`, `0x20034a74`); a portal's or mirror's camera
(type 7, `0x2001f450`, as Quake III's `CG_Portal`); a beam (type 3,
`0x2001d810`) for beam entities only. No rail or lightning was found.
Reluva draws sprites, portals and the beam with this layout
(`eliteforce/ref_entity.h`, `kSpRefEntityLayout`).

### The menus (`efuix86.dll`)

The UI works differently from the game:

- the engine calls `GetUIAPI()`, which takes no arguments;
- it keeps the 12 functions that come back;
- it then calls the first, `Init(2, imports)`, with a table of 59 engine functions.

#### The menus' functions

| Entry | Function |
|---|---|
| 0 | `Init(apiVersion = 2, imports)` |
| 1 | `Shutdown()` |
| 2 | `KeyEvent(key)` |
| 3 | `MouseEvent(dx, dy)` |
| 4 | `Refresh(time)` |
| 5 | `(char **name, int *fullScreen)`. Asked before the screen is drawn. With a menu up and the menus holding the keys, it copies `unknown` into the buffer `*name` points at (when `name` isn't 0) and sets `*fullScreen` from the menu's own word 0x128; otherwise it sets both to 0 (`efuix86.dll` 0x400056f0). The engine passes 0 for `name`; nonzero in `fullScreen` means the menus cover the whole screen. |
| 6 | `SetActiveMenu(name)`. The names are strings: `"main"`, `"ingame"`, `"turbolift"`. |
| 7 | `ConsoleCommand()` → handled |
| 8 | `(server, info)`: the loading screen (0x40008380); both arguments are passed on to export 9. It shows the screen capture (function 44) if there is one, else the menus' own picture, then the connect text. The engine fills the capture with a saved game's `SHOT` while loading one, and clears it on `map` |
| 9 | `(server, info)`: the connect text alone (0x40007ff0). The menus never read `server` (the engine's buffer at 0x4c1008); from `info` (0x4c5388) they draw its `motd` key |
| 10 | `UpdateConnectionString(text)`: `"(n)"` with each connection attempt |
| 11 | `UpdateConnectionMessageString(text)`: a server's `print` message |

#### How the engine drives them

From `stvoy.exe` (its copy of the 12 functions is at 0x57f320):

- **Keys.** Presses reach `KeyEvent(key)` only while the key catcher has
  the menus' bit, 2 (KEYCATCH_UI). Releases never do: they still end what
  a key's binding started. Typed characters arrive as `key | 0x400`, except
  `` ` `` and `~`.
- **Esc.**
  - If the menus have the keys, it goes to them as `KeyEvent(27)`.
  - Otherwise, in a game (connection state 7), the engine calls
    `SetActiveMenu("ingame")`.
  - Otherwise it calls `SetActiveMenu("main")`.
- **Each frame.**
  1. The engine asks export 5 whether the menus cover the screen. If they
     don't, it draws the game, or the connecting/loading screens
     (exports 8 and 9).
  2. With no game running and the menus not holding the keys, it opens
     `"main"`.
  3. It calls `Refresh(realtime)`.
- **Loading a level** calls `SetActiveMenu(0)`, which closes the menus.
- **What the menus ask for.** They run plain console commands through
  `Cmd_ExecuteText`: `map borg1`, `map tutorial`, `load <name>`,
  `save <name>`, `disconnect`, `quit`, `music <intro> [<loop>]`,
  `exec default.cfg`, `cvar_restart`, `snd_restart`, `in_restart`.
- **Return values.** `Printf(format, ...)` and `Error(level, format, ...)`
  take printf arguments. `Cvar_VariableValue` returns its float in ST(0).

#### The player and the turbolift

- **The player.** The userinfo the game is given is every cvar flagged 2
  (USERINFO):
  - `name` (Munro), `snaps` (20), `sex` (male), `handicap` (100);
  - `headModel` (munro/default), and `torsoModel` and `legsModel`
    (hazard/default).

  Before each map (0x427160), the engine sets the three models from `sex`.
  A value starting with `m` gives hazard/default and munro/default;
  anything else gives hazardfemale/default and alexandria/default.
- **The turbolift.** The game sends `turboliftmenu`, which opens
  `SetActiveMenu("turbolift")`. That menu picks a deck with `map interface`
  or `map bob/interface`. Console commands the engine doesn't know go to
  the menus' `ConsoleCommand` (export 7) before the server: `ui_turbolift`,
  `ui_cdkey`, `ui_closingcredits`.
- **Screen captures** (functions 33 and 44, and a save's `SHOT`) are
  256 × 256 RGBA, stored bottom row first. The menus draw them with a
  negative height.

#### The engine's functions for the menus

| Slot | Function |
|---|---|
| 0, 1 | `Printf`, `Error` |
| 2–8 | cvars: `Set(name, value)`, `VariableValue(name)` → float, `VariableStringBuffer(name, buffer, size)`, `SetValue(name, float)`, `Reset(name)`, `Create(name, value, flags)`, `InfoStringBuffer(bit, buffer, size)` |
| 9–12 | `Argc()`, `Argv(n, buffer, size)`, `Cmd_ExecuteText(when, text)`, `Cmd_TokenizeString(text)` |
| 13–19 | `FS_FOpenFile`, `FS_Read`, `FS_Write`, `FS_FCloseFile`, `FS_GetFileList(folder, extension, buffer, size)`, `FS_ReadFile`, `FS_FreeFile` |
| 20–30 | renderer entries 2–5 and 9–16: `RegisterModel`, `RegisterSkin`, `RegisterShader`, `RegisterShaderNoMip`, `ClearScene`, `AddRefEntityToScene`, `AddPolyToScene`, `AddLightToScene`, `RenderScene`, `SetColor`, `DrawStretchPic` |
| 31 | empty (0) |
| 32 | `UpdateScreen()` |
| 33 | captures the screen at 256×256 (for a saved game's picture) |
| 34 | renderer entry 26 (`LerpTag`) |
| 35–37 | `S_StartLocalSound(sfx, channel)`, `S_RegisterSound(name)`, `S_StartLocalLoopingSound(sfx)` |
| 38 | renderer entry 19 (`DrawStretchRaw`) |
| 39–41 | read saved games' chunks: their comments, pictures and so on (to identify one by one) |
| 42 | `(flag)`: with no game, returns `flag`; with one, the game's export 5 (`GameAllowedToSaveHere(flag)`). `SetActiveMenu` asks with 1 and opens nothing on 0 |
| 43 | stores the comment (up to 128 characters) for the next save |
| 44 | the 256×256 screen capture's pixels |
| 45–53 | keys: `KeynumToStringBuf`, `GetBindingBuf`, `SetBinding`, `IsDown`, `GetOverstrikeMode`, `SetOverstrikeMode`, `ClearStates`, `GetCatcher`, `SetCatcher` |
| 54 | `GetClipboardData(buffer, size)` |
| 55 | `GetGlconfig(out)` |
| 56 | the connection state (an int: 7 is in the game) |
| 57 | `GetConfigString(index, buffer, size)` → whether there is one |
| 58 | `Milliseconds()` |

### Structures

As the original engine reads and fills them.

- **Entities** (`gentity_t`, 1056 bytes): the shared part is laid out as in
  JK2.

  | Offset | Field |
  |---|---|
  | 0 | the entity state (232 bytes): number 0, `origin2` 0x68, model index 0xa0, `solid` 0xb4 |
  | 0xe8 | `client`: a pointer to the player state |
  | 0xec | `inuse` |
  | 0xf0 | `linked` |
  | 0xf4 | `svFlags` |
  | 0xf8 | `bmodel` |
  | 0xfc | `mins` |
  | 0x108 | `maxs` |
  | 0x114 | `contents` |
  | 0x118 | `absmin` |
  | 0x124 | `absmax` |
  | 0x130 | `currentOrigin` |
  | 0x13c | `currentAngles` |
  | 0x148 | `owner`: a pointer, not a number |

  `svFlags`: 1 never sent to the client, 0x20 always sent, 0x40 a portal (what's seen from its `origin2` is sent too).

- **Player state**: 544 bytes, cleared at spawn as 136 words (0x20058aff) and copied whole by the engine (stvoy.exe 0x42b487). Fields from how the game DLL's code uses them (Quake III's and Jedi Outcast's names where the use is theirs). Through the client game's snapshot it sits 0x30 further on.

  | Offset | Field | Use | How sure |
  |---|---|---|---|
  | 0x00 | `commandTime` | Pmove takes the frame's length from it, 1 to 200 ms, then stores the command's time (0x200117d0) | from the code |
  | 0x04 | `pm_type` | 0 normal, 1 noclip, 2 spectator, 3 dead (ClientThink, 0x20053784), 4 and 5 frozen (Pmove, 0x2001192a); 2 and 5 make the entity invisible | from the code |
  | 0x08 | `bobCycle` | a byte's worth; a footstep each time bit 0x80 changes (0x20013fb3) | from the code |
  | 0x0c | `pm_flags` | 0x10 moving backwards, 0x100 water jump, 0x200 attack held (0x200117a0) | from the code |
  | 0x10 | `pm_time` | counted down; at 0 clears flags 0x160 (0x20014a48); 100 at spawn, 2000 for a water jump | from the code |
  | 0x14 | `origin` |  | from the code |
  | 0x20 | `velocity` | gravity, friction; rounded to whole numbers at the end of Pmove (0x20011abd) | from the code |
  | 0x2c | `weaponTime` | counted down; no firing while above 0 (0x200143be) | from the code |
  | 0x30 | ammo refill timer (name ours) | every 100 ms adds one of the weapon's ammo up to its most (0x20014320) | from the code |
  | 0x34 | use timer, a short (name ours) | counted down by 100; at 0 with button 0x20 held starts a use and waits 2000 (0x20011490) | from the code |
  | 0x38 | `gravity` | `g_gravity` each frame (0x200537ad) | from the code |
  | 0x3c | lean, a signed byte (name ours) | ±4 a frame up to ±32, traced with an 8×8×4 box (0x2001053e); the view and the engine's PVS point move by half of it to the right (0x20035226, stvoy.exe 0x42b4e0) | from the code |
  | 0x3e | friction, a short | 6 (0x2005381d) | from the code |
  | 0x40 | `speed` | `g_speed` (0x20053af0) | from the code |
  | 0x44 | `delta_angles` | three ints (0x20058500) | from the code |
  | 0x50 | `groundEntityNum` | 1023 for none (0x2001281d) | from the code |
  | 0x54–0x60 | legs animation, its timer, torso animation, its timer | copied to the entity (0x2000ff09); the timers counted down (0x20014a7d) | from the code |
  | 0x68 | `movementDir` | 0–7 (0x200123d6) | from the code |
  | 0x6c | `eFlags` | 1 dead, 4 teleported (toggled), 0x100 firing, 0x200 alt-fire, 0x1000 talking | from the code |
  | 0x70 | `eventSequence`, `events[2]` at 0x74, `eventParms[2]` at 0x7c | (0x2000fde0) | from the code |
  | 0x84 | `externalEvent` | cleared after 300 ms (0x20067c53) | from the code |
  | 0x88, 0x8c | `externalEventParm`, `externalEventTime` | nothing reads them | inferred |
  | 0x90 | `clientNum` | (0x2005901b) | from the code |
  | 0x94, 0x98 | `weapon`, `weaponstate` | 3 firing (0x20014411) | from the code |
  | 0x9c | `viewangles` | (0x20058565) | from the code |
  | 0xa8 | `viewheight`, an int | down to −12 when dead (0x20011911) | from the code |
  | 0xac–0xb8 | damage event, yaw, pitch, count | yaw and pitch 0–255, 255 for none (0x20052603); the client game's damage feedback when the event changes (0x20030956) | from the code |
  | 0xbc | `stats[16]` | 0 health, 1 holdable item, 2 weapons (bits), 3 armor, 4 the yaw a dead player looks at, 6 most health | from the code |
  | 0xfc | `persistant[16]` | kept over a respawn (0x20058e3a). 0 score, 3 spawn count, 7 deaths, 8 shots fired, 9 shots hit (the mission's accuracy, 0x20031807); 1 hits, 10 kills, 11 team members lost | from the code; 1, 10, 11 inferred |
  | 0x13c | `powerups[16]` | the time each runs out; entity bit n set while n is non-zero (0x2000ff61) | from the code |
  | 0x17c | `ammo[4]` | (0x20059710) | from the code |
  | 0x18c | Borg adaptation, 32 ints | the player's hits on Borg, by weapon; at 10 the Borg adapt to it (0x2008151c) | from the code |
  | 0x218 | `ping` | capped at 999 (stvoy.exe 0x42970b) | from the code |
  | 0x21c | lean wait, a byte (name ours) | 20 after a lean trace, counted down; while set, strafing and the use button are ignored (0x20010698) | from the code |

  Nothing was found using 0x36, 0x64, stats 5 and 7–15, `persistant` 2, 4–6 and 12–15, 0x20c–0x217, or which power-up each index is. Unlike Quake III's, there's no `legsYaw` and only four ammo counts; the Borg table stands where Jedi Outcast keeps its inventory and Force fields.
- **User command** (`usercmd_t`, 28 bytes):

  | Offset | Field |
  |---|---|
  | 0 | server time |
  | 4 | buttons |
  | 8 | weapon (a byte) |
  | 12 | angles: three ints, 65536 a turn |
  | 24, 25, 26 | forward, right and up moves (signed bytes) |

  The engine keeps 64.
- **`trace_t`**: Quake III's 56 bytes. The entity number is at 52 (1022 the world, 1023 nothing).
- **`snapshot_t`** (the client game's):

  | Offset | Field |
  |---|---|
  | 0 | flags |
  | 4 | ping |
  | 8 | server time |
  | 12 | area mask (32 bytes) |
  | 44 | command number |
  | 48 | player state |
  | 0x250 | entity count |
  | 0x254 | entity states (up to 256) |
  | 0xea60 | server command sequence |

  The engine keeps the last 32.
- **`gameState_t`**: Quake III's 20100 bytes.
- **`glconfig_t`** (5196 bytes):

  | Offset | Field |
  |---|---|
  | 0 | renderer name (1024 bytes) |
  | 1024 | vendor (1024 bytes) |
  | 2048 | version (1024 bytes) |
  | 3072 | extensions (2048 bytes) |
  | 5120 | Quake III's numbers |
  | 5168, 5172 | screen width and height: two words later than Quake III's |

- **`cvar_t`**, the engine's own, which the server game holds pointers to:

  | Offset | Field |
  |---|---|
  | 0 | name |
  | 4 | text |
  | 16 | flags |
  | 20 | modified |
  | 24 | modification count |
  | 28 | value |
  | 32 | integer |

### How the halves meet

- The server game calls into its client half through the function
  `dllEntry` hands over, so the engine calls `dllEntry` before the level
  starts. One example: the server game sets `cg_viewsize` through it as
  the player's view is set up.
- Configstring changes reach the client game as `cs <index> "<text>"`
  server commands.
- `S_GetSampleLength` returns whole milliseconds in EAX: the cgame's wrapper
  (0x20032d50) stores EAX and loads it with `fild`, so a float left in ST(0)
  is ignored and unbalances the x87 stack. Captions divide it over their
  characters, so 0 ends each caption as soon as it starts.

### Voices

The engine fills the import table's `VoiceVolume` array (slot 37), one int
per entity, the way its sound mixer does (0x424a10):

- **Each pass:** every entry is set to 0.
- **Each sound playing on channel 3 (`CHAN_VOICE`) or 4 (`CHAN_VOICE_ATTEN`):**
  its entity's entry gets a level from the samples where it has got to
  (0x424560). The mean square of ten samples' high bytes, a hundred
  apart, is compared with `s_threshold1`–`4` (0.5, 4, 7 and 8) scaled by
  the sound's own level:
  - −1 below the first;
  - 5, 6 or 7 below the others;
  - 8 above them all.
- **Starting a voice** sets −1 at once (0x423cde).

The game uses it two ways:

- **Lip sync:** the speaker's mouth moves with the level.
- **Scripts:** a voice line's task ends when its entity's entry is 0
  again. Without it, the scripts run every line at once: the voices
  overlap and each subtitle replaces the last immediately.

### Subtitles

- During a cutscene (`g_subtitles` 2, the default), the game sends each
  scripted voice line to the client game as a server command:
  `ct "<text key>" <sound index>`.
- `cts` clears the subtitles.
- Showing a subtitle stops the intro's scrolling text (`st "<text key>"`).
- `CG_INIT` is passed the number of server commands the client has
  received so far, which the client game counts on from.

### Ambient sound sets

The engine keeps the ambient sets the way Jedi Knight's engine does: the
same keywords, defaults and messages appear in `stvoy.exe` (0x41f6a0
onwards). `src/engines/idtech3/raven/ambient_sets.cpp` implements them.

- **Loading.** The cgame names the sets the level uses with
  `AS_AddPrecacheEntry` (68), then calls `AS_ParseSets` (67), which reads
  `sound/sound.txt` and keeps only those sets.
- **The file.** A header with `type ambientSet` (`amsdir`, `outdir` and
  `basedir` are ignored). Then the sets, each starting with a
  `generalSet <name>`, `localSet <name>` or `bmodelSet <name>` line,
  followed by one keyword per line:
  - `timeBetweenWaves <min> <max>`: seconds between occasional sounds.
  - `subWaves <dir> <wave>...`: those sounds, `sound/<dir>/<wave>.wav`, at
    most 8.
  - `loopedWave <name>`: `sound/<name>.wav`.
  - `volRange <min> <max>`: their volume, 0–255.
  - `radius <units>`: local sets only.

  A brush model set takes only `subWaves`. A set ends at the first line
  that isn't one of its keywords.
- **Defaults.** Radius 250, 10–25 s, volume 255–255.
- **General set** (`S_UpdateAmbientSet(name, origin)`, 65). Called every
  frame with configstring 5 (borg1: `borgchasm`) at the view origin. Its
  loop plays at the set's volume. Whenever more time has passed than a
  freshly drawn whole number of seconds in its range, one of its
  `subWaves` plays at a volume drawn from its range. Changing the set
  fades the new one in and the old one out over a second.
- **Local set** (`S_AddLocalSet(name, listener, origin, entity, last
  time)`, 66). Returns the new last time, which the cgame keeps in the
  entity (gentity +0x340; the set name is at +0x33c). The volume is full
  within half the set's radius, then falls off linearly to nothing at
  the edge.
- **Brush model set** (`AS_GetBModelSound(name, stage)`, 69). Returns the
  stage's `subWaves` sound handle, or -1.

### Saved games

The engine's save, load and wipe commands are in `stvoy.exe` (0x429990
onwards). Reluva writes and reads the same files
(`src/engines/idtech3/raven/savegame.cpp`, and the Single player
page for the order).

#### The file

`saves/<name>.sav` is a run of chunks. Each chunk is:

| Bytes | Field |
|---|---|
| 4 | id: its four letters as a little-endian number (`COMM` is 0x434f4d4d) |
| 4 | length |
| 4 | checksum: the data's MD4, its four words XOR'd (the engine's block checksum) |
| length | the data |
| 4 | 0x1234abcd |

- The engine only writes while `sv_testsave` is 0, and zeroes it while
  saving.
- Chunks are read back strictly in order. Reading a chunk with a
  different id fails, and so does a different length when one is asked for.
- The game's own chunks, from `AppendToSaveGame` and `ReadFromSaveGame`
  (imports 16 and 17), are part of the same run.

#### What a save holds, in order

`save <name>` checks the game first. It refuses with no game running, on
`_` maps (the holodeck and the brig), with the player dead (stats[0] at
player state +0xbc ≤ 0), and for the name `current`. The file is written
as `current.sav` and then renamed.

1. `COMM` (128 bytes): the description, set by the save menu through
   engine function 43. Without one it is the date and time, then the map.
   An autosave's is `-------> <map>`.
2. `SHOT` (256 × 256 × 4): the picture. A normal save uses the screen
   captured when the in-game menu opened; an autosave uses
   `levelshots/<map>.tga`.
3. `MPCM` (1024): the map's name.
4. The cvars flagged 2: `CVCN` (their count), then for each a `CVAR`
   (its name) and a `VALU` (its value), both NUL-terminated.
5. `GAME` (4): 1 for an autosave, else 0.
   - For an autosave it is followed by `CVSV` (the `playersave` cvar,
     1024), 4 × `AMMO` (`playerammo0`–`3`) and 32 × `APTD` (`borgadapt0`–`31`).
   - Otherwise it is followed by:
     - `TIME` (the level time) and `TIMR` (residual time);
     - `STRP`: the area portals, n × n ints for n areas (the highest
       area a leaf of the map is in, plus 1): how many times the portal
       between each two areas is open, counted both ways (doors open
       them, `AdjustAreaPortalState`). Written whole (stvoy.exe
       0x40c040), read whole, then the areas' connections worked out
       again (0x40c070, 0x410840) *(from the code)*. It's the error
       strings of the routines around it ("CM_AdjustAreaPortalState:
       negative reference count", 0x410890) that name it. Reluva saves
       and loads it the same; an empty one leaves the portals as the
       level started them;
     - the configstrings: `CSCN` (the count), then for each non-empty one
       except 1, `CSIN` (its index) and `CSDA` (its text with the NUL).
6. The game's `WriteLevel(autosave)`.

#### The Expansion Pack's saves

The Expansion Pack's engine writes and reads the same chunks in the same
order (its save at 0x427350, chunk writer 0x427a40, reader 0x427b60), and
its game the same chunk ids. But the game's player record is longer:
its `GCLI` chunks are 3364 bytes where 1.0's and 1.1's are 2720 (1.0 and
1.1 write the same layout). The game asks for each chunk at its own
length, so neither version's game can read the other's saves: the load
stops at the first `GCLI` ("Loaded chunk (GCLI) has different length
than requested"). The original keeps both in the one `saves/` folder.
Reluva tells them apart by that chunk's length
(`eliteforce::saveKind`) and keeps them in separate folders.

Its game's direct calls to `ReadFromSaveGame` give a buffer (a length of
0 for `OBJT`, taking it whatever its length); none was found calling the
optional read (slot 19), nor anything else (see "The Expansion Pack's
engine"). Reluva's host serves both as described above.

#### Loading

`load <name>` reads the save back in the same order.

1. `COMM`, `SHOT` and `MPCM`.
2. The cvars, which it sets.
3. `GAME`, and for an autosave the player's cvars.
4. It starts the map with load mode 2 for an autosave, else 1. The mode is
   the last argument of `Init`, `ClientConnect` and `ClientBegin`.
5. For a normal save only: the time and configstrings, replacing every
   configstring.
6. The game's `ReadLevel(autosave)`.
7. The player joins.

`load *respawn`, sent after dying, picks what to load: the save last
loaded if it is of the same map, else `auto`.

#### Autosaves and level changes

- **Autosave.** When the player joins a new level (load mode 0, a map
  not starting with `_`), the engine saves it as `auto`.
- **`map <name>`** clears `playersave` and deletes `auto` (unless the new
  map starts with `_`).
- **`maptransition <name>`**, which the game sends to change level, first
  stores the player in cvars:
  - `playersave`: `"%i %i %i %i %i %f %f %f"` of player state +0xbc,
    +0xc8, +0xc4, +0x94, +0x98, then the view angles at +0x9c, +0xa0
    and +0xa4;
  - `playerammo<n>`: +0x17c, 4 ints;
  - `borgadapt<n>`: +0x18c, 32 ints.

  The game reads these back as the next level starts.

#### The menus' functions for saved games

| Slot | Function |
|---|---|
| 39 | `(name, buffer)`: the save's `SHOT` |
| 40 | `(name)`: its comment (128 bytes) |
| 41 | `(name)`: whether its `COMM` and `SHOT` can be read |
| 43 | `(text)`: the description for the next save |
| 44 | `(&captured)`: the last screen capture |

Engine function 33 captures the screen only in a game with no menu open,
so calls to it from the menus do nothing.

### Faces and loading screens

- **Faces.** The renderer's `RegisterSkin("…/head_x.skin")` also loads
  `head_x-1.skin` to `head_x-8.skin`, if they exist, into the following
  handles, and then returns the first handle negated. The client game
  draws a head with `customSkin` (refEntity +0x6c) set to that handle plus
  an offset: the speaker's `VoiceVolume` (5 to 8) while talking, and 3
  otherwise.
- **`VoiceVolume`.** The engine's mixer (0x424560) works out each
  speaker's value from the voice sound:
  1. It takes up to 10 samples, 100 apart from the play position, each
     as its high byte, and averages their squares.
  2. It compares that average with `s_threshold1`–`4` (0.5, 4, 7, 8), each
     multiplied by the sound's peak (its largest absolute high byte,
     measured when the sound loads).
  3. Below the first gives −1; the bands above give 5, 6, 7 and 8.
- **Loading.** While the client game starts it calls `UpdateScreen` (cgame
  syscall 16) over a hundred times. Each call makes the engine redraw the
  screen:
  - it calls the client game's `CG_DRAW_ACTIVE_FRAME`, a nested call into
    the DLL; not yet started, the client game draws its loading screen;
  - then the menus' export 9 draws the connect text over it.
- **Skipping scenes.** The use button (bit 4) in a camera scene sets
  `skippingCinematic` 1 and `timescale` 100, so the scene runs a hundred
  times faster; the game resets both when the camera ends.

## In Reluva

The engine's side is in `src/engines/idtech3/eliteforce/`: `SpGameHost`
(`sp_game_host.cpp`) runs `efgamex86.dll` in the x86 interpreter, one
player as in the original, and `SpUiHost` (`sp_ui_host.cpp`) runs
`efuix86.dll`. `reluva-tool idtech3 sp-run` runs the game code on a map
or a saved game and reports what it does; `idtech3 sp-menus` runs the
menus and reports what they draw and run.

## Sources and checks

The sources:

- The retail executable (`stvoy.exe`), which builds the tables the DLLs
  get. It was read for interoperability, as CONTRIBUTING.md allows where
  local law permits.
- Each engine function was identified by its own error messages and by
  what it does.
- Jedi Outcast's GPL source (OpenJK's `codeJK2`) confirmed the names. It
  comes from the same studio and engine generation, and its interfaces
  turned out to be close relatives of these.
