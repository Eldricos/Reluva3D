# Battleship: Surface Thunder: running the game's own code

> **Status:** partial · **Code:** `src/engines/surfacethunder/host/game_process.{h,cpp}`, `src/engines/surfacethunder/host/player.{h,cpp}`, `src/engines/surfacethunder/surfacethunder.cpp`, `src/engines/surfacethunder/tools/run.cpp` · **Checked against:** the English 1.0 release running in Reluva · **Confidence:** confirmed unless marked

## Overview

How the game is run: `Battleship2.exe` and the game's own `binkw32.dll`
run in Reluva's x86 interpreter, with Windows, DirectDraw and
DirectSound stood in for, and Direct3D 6 for its 3D ([PLAN.md](../PLAN.md)
says why). This page is
how the process is set up, what the program asks of it, and how far it
gets.

## How it works

### The process

`GameProcess` sets up what setup and the CD would leave on a player's
machine, from one folder an import made
([game-files.md](game-files.md)):

- **Drive C:** is the game folder, the program in its root (`C:\`).
  What the program writes there goes to the save folder, which it reads
  from first; without one it may write nothing.
- **Drive D:** is the same folder, a CD-ROM drive labelled `BATTLESHIP`.
  The program finds the CD by `%c:\Resource\Movies.Mgf`, which the import
  puts there.
- **The registry** holds what setup writes under
  `HKEY_LOCAL_MACHINE\SOFTWARE\Hasbro Interactive\BattleShip SURFACE THUNDER\Setup`:
  `Path` (`C:\`), `LanguageID` (`English`) and `Version` (`1.0`). The
  program reads none of it, only the processor's speed, which isn't
  there: it measures it, as 1000 MHz
  ([game-files.md](game-files.md#what-it-writes-and-the-registry)).
- **Threads:** the program's and Bink's each run on a thread of their
  own (`Win32Process::useHostThreads`).
- **Sound:** DirectSound. WINMM's wave output answers as a machine with
  no wave device does: Bink plays the movies' sound through DirectSound.
- **Input:** DirectInput as well as window messages. The program makes
  DirectInput with `CoCreateInstance` (`CLSID_DirectInput`, asking for
  `IDirectInput2A`, at 0x4480fc), not through `DINPUT.dll`, and reads
  the mouse's buttons only from its mouse device's state (0x447c2f into
  0x49b660, read at 0x4475b9). Without DirectInput it falls back to
  `GetCursorPos` for the pointer (0x447c7c) but sees no buttons: the
  menus answer, through messages, but the board ignores every click.
- **Joysticks:** DirectInput's too. As it starts the program lists the
  attached joysticks (`EnumDevices`, at 0x447ce0), up to 16, and for
  each (0x447d00) asks for `IDirectInputDevice2A`, keeps its
  capabilities, gives `c_dfDIJoystick`'s format, takes it exclusively
  in the background, and sets each axis's range to 1 to 65535 with a
  dead zone of 5. Each frame it polls them and reads their state
  (0x447f90) into 0x49b680 on, 80 bytes each, acquiring one again when
  it's lost. A control bound to a joystick (`JOY1` in the `.kef` key
  files) reads an axis as pushed past the bounds at 0xcf1cd0 and
  0xcf1cd4, a button by its 0x80, and the hat, only if the capabilities
  say there is one, as pushed ahead when it reads 0 (0x4470b0). A
  joystick plugged in later isn't seen until the game starts again.
- `binkw32.dll` is loaded first, as the program imports from it, then
  the program.

### What the program does at start

Seen in the stand-ins' log (`-log`) of the 1.0 release:

1. DirectSound: `DirectSoundCreate`, imported by ordinal 1, and the
   card's caps.
2. DirectDraw through COM: `CoCreateInstance` of `CLSID_DirectDraw` for
   `IDirectDraw4`, then `Initialize`, `DirectDrawEnumerateExA` and the
   caps.
3. It tries its 3D device on a second DirectDraw object, made by
   `DirectDrawCreate`: `IDirectDraw4`, `IDirect3D3`, the devices listed,
   a render target and a device made on it (Direct3D 6's
   `IDirect3DDevice3`), its caps and texture formats, a texture loaded,
   and four short scenes whose states `ValidateDevice` is asked about.
   Then it lets that object go, and writes `DisplaySettings.ini` to the
   save folder: `[Renderer] Type = 2`, `RendererID = 1`, `[VideoMode]`
   640×480 at 16 bits, full screen. Without `IDirect3D3` it writes
   `Type = 1`, `RendererID = 0`. How it comes to those, from the code:
   - The renderers are a list (0x456a70, its count at 0x496b00, entries
     of 0x48 bytes): first the game's own software renderer, of kind 1
     (0x45c560), drawing through DirectDraw alone; then each Direct3D
     device found, of kind 2 (0x4610ad), marked unusable (+0x3c) when
     its test fails.
   - The test (0x4621d0) makes the device and draws scenes, each a
     `BeginScene`, a set of 15 states, `ValidateDevice` and `EndScene`
     (0x462d30). Each set that validates is kept, eight in all, at
     0x6e2180 to 0x6e2360: the states it then draws with *(inferred)*.
     One that doesn't is tried again changed: the first, refused with
     `D3DERR_UNSUPPORTEDCOLOROPERATION` (0x88760819), with 4 for its 5,
     modulate for modulate-twice *(inferred)*. If one can't be made to
     validate, the device is marked.
   - `DisplaySettings.ini` is read at 0x41e930: `RendererID` is the
     renderer's place in the list and `Type` its kind. With no file,
     `RendererID` 1, `Type` 2, 640×480 at 16 bits, not windowed,
     `DetailLevel` 3. An ID past the list's end gives the first usable
     renderer of `Type`'s kind, else the software renderer and `Type` 1
     (0x41e790); otherwise `Type` isn't checked against the renderer.
     The video mode must be one the renderer lists (0x41e7d0), else
     another is taken (0x41e840). What it settles on is written back
     (0x41ea70, from 0x41e759), so a file already there is kept as it
     is when it's valid. That's why a machine without Direct3D gets
     `Type = 1`, `RendererID = 0`: its list has the software renderer
     alone.
4. `CoCreateInstance` of DirectPlay's lobby (`IDirectPlayLobby3A`).
5. Its flipping chain, walked with `EnumAttachedSurfaces`, then the
   intro: Bink plays the Meyer/Glass logo and the opening movie from
   `MOVIES.MGF` while the program waits on the sound buffer's play
   position.

### The music's thread

Each piece of music is streamed by a thread of its own, through a
DirectSound buffer and its position notifications. Read from the
program's code (addresses in `Battleship2.exe` 1.0) and its stand-ins'
log:

- Starting a piece (0x452940) does nothing while one streams. Otherwise
  it waits a quarter of a second (`Sleep(250)`), time for the last
  piece's thread to end *(inferred)*, then starts the thread (at
  0x453270) before it makes the buffer.
- It then asks the buffer for `IDirectSoundNotify`, makes nine
  auto-reset events (eight for offsets through the buffer, the ninth for
  `DSBPN_OFFSETSTOP`), the table at 0x14cdf80, and sets them as the
  buffer's notifications.
- The thread waits on all nine (`WaitForMultipleObjects`, no time-out).
  An offset's event has it fill the part of the buffer behind it; the
  stop's has it close the events, clear the table and end. A failed wait
  has it wait again.
- If the buffer has no `IDirectSoundNotify`, starting gives up, but the
  thread it has started is left waiting on a table of zeros. A wait on
  those never waits, so the thread spins: before Reluva had the
  interface, two such threads (the menu's music and the board's) took
  most of the interpreter's time, and the board ran at 2 frames a second.
  The program never sets the stop event itself: the music stops when the
  buffer does.

### How far it gets

With the shared stand-ins it needed added
([windows.md](../../../common/x86/windows.md),
[directx.md](../../../common/x86/directx.md),
[dsound.md](../../../common/x86/dsound.md)), the 1.0 release, in
`reluva-tool surfacethunder run`:

- plays the intro movies, which Escape skips;
- shows the main menu (Classic Battleship, Arcade Battleship, Options,
  Exit), which answers the mouse; Escape there quits, exit code 1;
- goes through Classic Battleship's menus (local or multiplayer, then
  the players, grid, type and rank) to the board, where the ships are
  placed;
- draws with the renderer it picks, Direct3D 6: the sea's texture, the
  two layers of water scrolling over it (added on, at the vertices'
  alpha), the lit and textured ships and the grids' glow. With
  `Type = 1` in `DisplaySettings.ini` it draws with its own software
  renderer instead;
- plays Classic against the computer to its end, lost and won: shots
  at the target grid land as hits and misses, the computer answers
  each, ships sink, and when one side has lost its fleet the results show (who won, the
  ships each side sank and lost, each side's hit rate) and ask whether
  to play again: Yes starts a new game at the ship-placement board, No
  goes back to Classic's first menu;
- plays Hotseat, two people at one machine (player 2 set to Human on
  the players screen): each places a fleet in turn, then both share one
  view, each fleet hidden, the turns alternating; player 1 fires at the
  upper grid and player 2 at the lower, player 1's own waters. Played to
  "Player 1 wins!";
- pauses on Escape (Exit To Menu, Exit To Windows, Resume Game), and
  Exit To Menu goes back to Classic's first menu;
- goes into Arcade Battleship: its Officers screen takes a new
  officer's name, typed, and Accept makes them (rank Captain, high score
  0, the first mission open), saved as the name with `.buc` in the save
  folder (below); OK leads to mission select, which offers the first
  mission, "Anchors Away" (rescue five life rafts);
- plays that mission's start in Direct3D 6: the bay, the ship, the
  health bar, score, the life rafts', flags' and ships' counts, and the
  map. Its objective box closes on Return or Space, not a click. The
  ship sails by the arrow keys or a gamepad's left stick, leaving a
  wake. The mission starts a piece of music of its own (a new streaming
  thread, as above);
- plays that mission to its end: rafts picked up, delivered, the gates
  opening, the prison and turrets sunk, the ship sailed into the
  whirlpool behind the last gate, the results ("SUCCESSFUL MISSION"),
  the officer's file saved, and CONTINUE into the second mission
  (below).

An officer's file, as Accept wrote it for a new officer named "eld"
(72 bytes), is a list of chunks, each a 4-byte tag, a 4-byte size and
that many bytes: tag 0x80, 12 bytes (`9d 2b f3 a7`, then 1, 2 and 3
as 16-bit numbers, then 0); 0x81, the name, null-ended (4 bytes); 0x83,
8 bytes of 0; 0x85, a 32-bit 1; 0x86, a 32-bit 0. Once the first
mission was won (144 bytes) 0x80's third number was 5, 0x86 held
41500, the score, so it is the officer's high score, and two chunks
were added, each tag 0x82 with 28 bytes: 0 then 7, and 1 then 3, the
rest 0. Once the second was won (180 bytes) 0x80's third number was
6, 0x86 106000, and the 0x82 chunks 0 then 7, 1 then 7 and 2 then 3:
a chunk for each mission reached, its number, then 7 for won and 3
for open *(inferred)*. What the other tags mean isn't known.
The
officers' list reads the save folder's `*.buc` (the pattern pushed at
0x41a838) and an officer's file is named at 0x41b19c.

The fleets are placed at random from the game's random numbers, which
it seeds from the clock: `srand(GetTickCount())` at 0x40b412,
0x40b596 and 0x4394e3, `srand(time(0))` at 0x435e62 as a mission
loads (`time` at 0x467697, from `GetLocalTime` and `GetSystemTime`). On the run command's fixed clock, which gives the date
too, a run, placements and all, repeats exactly, so one run can show
where a fleet is and the next fire at it; that is how the games above
were won. Once a game is over the loser's ships are all drawn on the
target grid. A cell already fired at doesn't take a second shot: the
turn stays.

Classic has no saving in this release. `classic.kef` binds F6 to "Save
Classic Game", but the program registers no such action: Classic's
actions, with their default keys, are Camera Mode, Rotate Ship, Fire /
Place Ship, Enter Chat Text, Display Chat Window, Pause Menu and Quit
Game (0x414e03 to 0x414eb3), and F6 changes nothing on the board.
Nor does Arcade save: its list of `SavedGames\*.sav` is reached only by
a choice the pause menu never gives
([game-files.md](game-files.md#what-it-writes-and-the-registry)).

The pause screen waits, before it is drawn, until every key is let go,
reading the keys with `GetAsyncKeyState` and neither drawing nor
looking for messages meanwhile; input has to reach the program between
frames for it to go on.

The intro, the menus and the board all run at about 30 frames a second
on the machine the runs were measured on, the board's frames about 15
million instructions each. That is the game's own limit: each frame it
waits, reading `GetTickCount`, until 1000 / [0x4769f0] milliseconds
have passed since the last (0x41e1f0 to 0x41e238).

Imported but never called so far: GDI32's `SetPixel`, `GetPixel` and
`SetDIBitsToDevice`, and USER32's `GetClassLongA`. A call to one ends
the run, naming it.

### Classic's fleets in memory

Each player's fleet is kept with the player's name: "HUMAN" or
"COMPUTER" at 0xc708c0 for player 1 and at 0xc71684 for player 2, so
0xdc4 bytes apart. The ten 24-byte records starting 0xf4 bytes before
the name are two for each ship, in the order carrier, battleship, then the
two of three and the one of two (5, 4, 3, 3 and 2 cells, the lengths
listed at 0x475850): the first holds 1 at +4, and the ship's first cell
at +16 (its column, from the left as drawn) and +20 (its row, counted
from the grid's bottom row as drawn); the second its heading at +16, 0
up the grid as drawn, 1 to the right, 2 down and 3 to the left, and the
ship's number, 0 to 4, at +20. That was worked out from memory dumps at
the battle's start, the human's fleet against how it is drawn, and
checked by firing at the computer's fleet and at a second human's as
the records gave them: every shot hit, and both games were won in 17
shots. What the first record's 1 is isn't known. The first record's
+8 holds the ship's cells hit, a bit for each from its first cell
*(inferred)*: dumped at the end of a game won against the computer, the
computer's five ships held 0x1f, 0xf, 7, 7 and 3, each ship's every
cell; and `-fire-fleet`, firing at a ship's first cell whose bit is
clear, sank every ship it fired at in a network game. The target grid is
read the same way. A shot fired is marked in 20-byte entries from
0xc714ce, one each (the flag at +8), whether it hits or misses.

### Arcade's first mission

"Anchors Away" (`msn00-00`) was played to its exit on the run command,
its route found by reading the game's objects from its memory as it
ran. What follows was seen in those runs; what the objects are was
read from how they behaved, as [UNCONFIRMED.md](../UNCONFIRMED.md)
says.

- The objects are a table of 752-byte entries at 0xc104e8, the
  player's ship first: flags at +0 (0x30000000 while it collides,
  0x80000 while it sinks), its kind at +0x10 and +0x18, its place at
  +0x1c and +0x20 (x and z, across the water; the places below are
  these) and its height at +0x24, where it was at +0x28, its
  heading at +0x34 (degrees, 0 along +x, growing to the left: it moves
  by the cosine and sine of it), its health at +0x4c, its most at
  +0x50 and its radius at +0x54. The player's place and heading, in
  radians, are copied to 0xd3ba8 each frame (0x41e610). The guns on
  land are a second table, of 0x100-byte entries, at 0xc3f7e8.
- Objects are tested against each other at 0x4252a0, and the two
  pushed apart at 0x4243b0; against a fixed object (flag 0x4000000) the
  player's ship only has its move undone (0x427e30, called at
  0x424462). So a ship run nose first into a pier or a gate's door
  can't turn free: Down, pressed until the speed goes astern, backs it
  off.
- The rafts are picked up by sailing over them, and delivered by
  sailing past a port within about 6 of its middle; closer, at the
  pier, the ship docks against it and sticks. The HUD's ring counts the
  rafts aboard and its flag those delivered; each delivered scores
  5000 *(inferred)*. A ship sunk keeps the rafts aboard while it has
  ships left (below, the second mission).
- Two rafts are in the open; two more come from the transport moored
  at (9.4, -10.9) once it is sunk (5000 health), and five from the
  prison at (85.5, -22.25) (30000 health), guarded by a gun on its
  island and another beside the way there (4500 health each)
  *(inferred)*. A shot
  does 350. The four gates open as rafts are delivered: the first at
  one, the second at two, the exit at five; the third stayed shut.
- A ship sunk comes back where it sank, mended but stopped, and won't
  answer Up until about 150 frames on. The ports don't mend it.
- Behind the exit's gate is a whirlpool. Sailing into it with six
  rafts delivered and one aboard (score 36500) counted the seventh
  (41500), took the ship and ended the mission. That run's random
  numbers came from the host's date; on the run command's fixed date
  the same input ends with six rafts (36500), as the game-files
  test's `arcade` step plays it.
- The results follow over the bay, with the cursor shown: "SUCCESSFUL
  MISSION", the mission's time (2:01), what was sunk (ships 1, air
  units 0, turrets 3, structures 1) and the life rafts ("7 out of
  12"), and CONTINUE. Before showing them the game waits until every
  action is let go: 0x446e20 returns the first of the screen's actions
  still held (each tested at 0x4470b0), and the callers poll every
  device (0x446fd0) until it returns none (0x416ccc, 0x41a67b,
  0x41b916), drawing nothing meanwhile.
- The officer's file is written as the results show (above). CONTINUE
  goes straight into the second mission, its objective "Rescue 18 or
  more life rafts to exit", with the hint "Rescue them all to get a
  reward"; the score carries over.

### Arcade's second mission

"All Ahead Full" (`msn01-00`, objective "Rescue 18 or more life rafts
to exit") was played to its exit on the run command from the officer
the first left, its route found as the first's was: from the objects
in memory, and a course planned over the mission's grid
([geo.md](../formats/geo.md)). All 20 rafts were rescued. What follows
was seen in those runs, and what the objects are read from how they
behaved ([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are (x, z).

- From the main menu, Arcade, the officer's name, OK, mission select's
  OK (the second mission chosen) and the briefing's: the ship is in
  the mission by frame 900. It starts at (-84.5, -62.1) with 30000
  health, in a bay with six rafts, and sails east, north through a
  gate, west along a channel with two islands, north past a second
  port and up a long channel to the last port, beside the exit's
  gate and the whirlpool behind it.
- The 20 rafts are picked up by passing within about 1.5 of them:
  ones passed at 1.7 or more were left. Three ports deliver them, at
  (-21.6, -52.9), (-65.2, -27.1) and (-110.5, 26.4), passed at about 6.
  At most 15 are aboard at once: a raft is taken only while fewer are
  (0x402889). The count aboard is at 0xbb4200; a delivery takes one
  off it and adds one to those delivered, at 0xbb4204 and 0xc6f0fc
  (0x4036ce), and the score is at 0xbb420c.
- The gates are worked by the mission's scripts
  ([gle.md](../formats/gle.md)), named in its map (`msn01-00.gmb`).
  The first gate, at (-22, -38), is in group 267 (+0xc8 of its
  object), with two trigger boxes of the same group beside it:
  `OpenRightnow`, 3 by 3 at (-14.9, -38.5), opens it once more than 5
  rafts are delivered (`MAX RESCUE 5`), and `Gateclose67`, 4 by 4 at
  (-22.4, -32.9), shuts it again once the ship has passed: back from
  the channel beyond, the ship found it shut, so the first port can't
  be reached from there. A gate opens by the script command `GATE
  OPEN` (0x407580), which sets its flag 0x8000000: the script's own
  object if that is a gate (kinds 307 to 309, by 0x427870), or else
  every gate of the object's group, as for the trigger boxes. The
  boxes are objects in the same table as the gate (34 and 35 there,
  flags 0x7003) until each script's last command, `KILL`, takes its
  box out of the game: by frame 2000 both were gone.
- The exit's gate (kind 309, group 114, at (-106, 18)) runs its own
  script, `OverallMissoinReward` (so spelled), and its posts (kinds
  500 and 501) stand either side of it. The script opens the gate once
  more than 17 rafts are delivered, the objective's 18: it opened on
  the frame after the 18th delivery, the store made in the first case
  above. The same script shows three groups of crates as more are
  delivered (`SHOWGRP`): from the sixth, group 300 (`CrateArmor`,
  `CrateHealth` and `CrateTurret`, about (-26, -48), by the first
  port); from the 11th, group 269 (`CrateSpeed`, at (-69.6, -22.9));
  and from the 19th, group 262 (`CrateXtraLife` at (-108, 21.4) and
  `CrateHealth` at (-104, 22.4)), the hint's reward for rescuing more
  than are needed. The scripts run once a frame, each from its start,
  and keep their steps done in flags ([gle.md](../formats/gle.md)).
- The `CrateHealth` at (-104, 22.38), sailed over, gave the ship
  10000 health, to 40000, over its most (30000); the `CrateXtraLife`
  lies beside it. The crates are in the second table (below).
- The second table, of guns and other fixed things (above), starts at
  0xc3f4e8 here: each entry has its name at +0x6c and its wreck's at
  +0x8c. Its first is a `ComboTurret` on the channel's eastern island,
  at (-44.15, -32.1), with 13000 health: it sweeps four arms of flame
  round itself, each about 10 long by the pictures, and sets a ship
  they touch alight. On the western island, at (-52.08, -32.43), is a
  `RegularTurret` (4500), which began turning to the ship at frame
  2210, with the ship about 19.5 away (its target at +0xfc, its angle
  at +0x40). Forward shots sink it from 4 to 7 away.
- Two barrels (kind 22, 900 health), at (-49.85, -29.7) and (-49.8,
  -34.3), burst when hit into six fires each
  (kind 24, 900 health) about 2 round them, which burn about 590
  frames; the mission's `TDmsn01-00.ini` gives `[generation]
  FloatyNapalmLife = 20000` and `FloatyNapalmDistance = 2.5`,
  the same fires *(inferred)*. A ship near a burst, or touched by the
  flames, burns (its flags gaining 0x40) and loses about 28 health a
  frame, more while among the fires, for about 20 seconds of the
  game's clock (`[flames] FireBurnTime = 20000`); a burst at frame
  2290 burned out by about 2985.
- Mines (kind 0x406 in the second table, 1000 health) hurt a ship
  within about 2 to 3: one at (-48.62, -61.38) in the bay, two by the
  second port at (-72.12, -26.25) and (-70.5, -28.62). One at (-48.12,
  -31.88), between the islands, was gone by frame 2700; what took it
  wasn't seen.
- `RangingTurret`s (kind 0x77, 8000 health) stand three in the bay,
  one at (-84.38, -44.92), and four along the north channel at (-55.87,
  2.15), (-56, 7.25), (-56.5, 12.6) and (-74.32, 34.45). In that
  channel the ship lost 1000 to 3200 at a time, from them and from
  three boats (kind 4, 3500 and 5000 health) that came after it; a
  ship (kind 2, 12000) waits by the last rafts.
- A ship sunk comes back where it sank, mended, 50 to 175 frames
  later; it can't be hurt for about 300 frames more (its flags gaining
  0x20 at times), and stays stopped until Up is pressed again. The
  ships left are at 0xbb41fc (3 at the start, from 0xbb5000; the
  HUD's ships), the player's ship at 0xbb41e8. When it sinks (0x4350a0,
  reached at 0x4339d8) with a ship left, one is taken off and the ship
  comes back (0x4343a0), and the rafts aboard stay: two before
  sinking, two after, delivered later. Only with none left are they
  cleared (0x435103), as the game ends. The ship sank twice on
  this route: by the flame turret, which it then sank from where it
  came back, firing to port for those 300 frames; and by the guns and
  boats of the north channel.
- Sailing into the whirlpool, at (-104.75, 11), takes the ship (its
  flags 0x1c00000), and the results follow: "SUCCESSFUL MISSION", the
  mission's time (3:49), ships 0, air units 0, turrets 2, structures 0,
  and the life rafts, "20 out of 20". The score was 106000.
- The game-files test's `arcade2` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's third mission

"Splashdown" (`Msn02-00`, objective "Destroy all three enemy
zeppelins to exit") was played to its exit on the run command, from
the main menu with the save the second left, its route found as the
first two's were. What follows was seen in those runs, and what the
objects are read from how they behaved
([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are (x, z).

- From the main menu, Arcade, the officer's name, OK, mission select's
  OK (the third mission chosen) and the briefing's: the ship is in the
  mission by frame 900. Started so, not by CONTINUE from the second's
  results, the score starts again at 0.
- The player's ship is not the table's first object here but its 14th
  (counting from 0), at (8.2, -26.5) with 30000 health; the game keeps
  which it is at 0xbb41e8, and the run command's `-sail` follows that.
- The three zeppelins are objects 22 to 24 (kind 5, class 6, flying at
  height 3, 1000 health each), running the script `WptloopChase`: they
  go round their waypoints and come after the ship, dropping bombs on
  it. Each downed is 2500 points.
- The ship's guns don't reach them. The air rockets do: picked up from
  a `CrateAirRockets` (the one used at (29.21, -51.42)), Q chooses them
  among the power-ups and E fires one. `ShipData.ini` gives them 20
  rounds, 500 damage and 250 ms between shots, so two hits down a
  zeppelin *(inferred)*. A rocket goes straight ahead of the bow: it hit a zeppelin
  the bow pointed at from about 4 to 10 away, and missed one closer
  than about 3 or off to the side *(inferred)*. Fired with nothing
  ahead, the 20 run out.
- The crates are in the second table (from 0xc3f4e8, as in the second
  mission): ten `CrateAirRockets` and a `CrateHalfHealth`, hidden at
  the start (flag 2) and shown by the trigger boxes `showgroup187`,
  `showgroup201`, `showgroup204` and `showgroup989` as the ship comes
  near them.
- The power-ups held are in 16 slots of 0x1c bytes at 0xbf2b28
  (0x4264d0); the rounds left weren't seen changing there.
- The exit's gate (object 15, kind 307, group 129) is at (-54, -34),
  the whirlpool (object 18) behind it at (-54.17, -29.21), north of a
  port and pier (kind 311, at (-50, -46)). The gate's script,
  `GateObject`, opens it once `ANYMSN` finds no mission objects left:
  its flag 0x8000000 was set the frame the last zeppelin fell. The
  ship stuck on the pier's west side; the way in is up its east side,
  by (-45, -60), (-43.5, -52), (-42.5, -45), (-43, -40), (-47, -37)
  and (-52, -36).
- On the route played, the ship takes the rocket crate, turns to the
  zeppelins coming after it and downs two by about frame 1525, turns
  back for the third, down by about 1700, then sails south and west
  round to the pier and through the gate at about 3524.
- Sailing into the whirlpool takes the ship, and the results follow:
  "SUCCESSFUL MISSION", the mission's time (1:35), ships 0, air units
  6, turrets 0, structures 0, life rafts "0 out of 4". The score was
  7500, the zeppelins' alone; why three zeppelins count as six air
  units isn't known (below).
- The game-files test's `arcade3` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's fourth mission

"Be Mine" (`Msn03-00`, objective "Locate and destroy the enemy radar
station", hint "Sink the enemy destroyer quickly") was played to its
exit on the run command, from the main menu with the save the third
left. Its map is ice, cut into channels; the course was planned on the
mission's grid and then fixed where the game had a cliff the grid's
tiles didn't show (kinds 15, 23, 24, 25 and 33 are cliff edges, though
counted part water). What follows was seen in those runs
([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are (x, z).

- The ship is the table's first object again, at (-30.8, 47.2), at the
  foot of a western channel whose only way out is at its head, about
  z 90.
- Nineteen mines (second table, kind 0x65, 5000 health each, not the
  second mission's kind 0x406) fill that channel
  from x -37 to -24 and z 60 to 80, there from the start; they show
  (their flag 2 cleared) as the ship comes near. A mine goes off only
  when the ship passes within about 1: two passed at 0.1 and 0.2 cost
  5000 each, others passed at 1.0 to 1.4 did nothing, and the guns'
  shells don't touch them. More lie at about (36 to 40, -3 to -9) and
  (54 to 60, 0 to 15).
- Two icebergs (kind 214, radius 5.8, script `Wptloop`) drift through
  the channel's eastern half, one down x -20 at about 0.02 a frame, the
  other back and forth at x -11 to -16, z 53 to 67. One crushed the
  ship, from 30000 to nothing in about 100 frames.
- The destroyer (object 26, `Destroyer2`, kind 9, 12000 health, script
  `sdrMineWpt`) waits at (-22.9, 92.6) until it meets the ship, which
  at full speed it did at about frame 1260, then circles the passage
  at the channel's head, x -20 to -6, firing and leaving a trail of
  mines (seen in the pictures; they are in neither table). The
  mission's `TDmsn03-00.ini` gives `[EnemyShipTweaks] MinesPerShip =
  32` and `MinesLifeTime = 60000`. A ship that follows it sinks fast:
  from 19450 to 3700 in 60 frames. Stopped at the passage's west end,
  firing ahead, the ship sank it, its shots taking 1000 to 4000 a hit,
  and was sunk once doing it.
- Five patrol boats (`PTBoat1`, 5000 health, `PatrolChase`) guard the
  passage, 13 more (3000) are shown by `showgroup204` by the radar, 15
  `RegularTurret`s (4500) and three `ArcticTurret`s (16000) line the
  way. Health crates at (2.6, 70.4) and elsewhere restore it to 30000.
- The way on: east along the passage, down the eastern channel, west,
  south down the west side, east along z 2 and north up x 34. The two
  gates there (objects 7 and 10, group 47, script `GateAnyNat`) were
  open from the start, their flag 0x8000000 set by frame 1000. Over the
  `CrateInvincible` at (33.75, 40.2) the ship's health didn't change
  from frame 3600 to 3990, under fire.
- The radar (`EnemyRadar`, the second table's 16th entry, 25000
  health) stands on an ice island with buildings at (72.73, 60.8), in a
  basin. Circling it anticlockwise about 7.5 out, firing to port, took
  it from 25000 at frame 3950 to nothing by 4140; driving at it, or
  circling closer, hardly touched it. `ShipData.ini` explains why: the
  ship's large guns (`PlayerBSLargeTurret`, 1000 damage) and small
  (`PlayerBSSmallTurret`, 500) fire every 500 ms with `SideFireRadius
  = 8.0` and `FrontBackFireRadius = 6.0`, the range their shells fall
  at *(inferred)*; the radar's 2500 at a time is two large and a small
  *(inferred)*.
- The exit's gate (object 15 at (70, 74), `GateObject`) opened as the
  radar fell, and the whirlpool (object 2) behind it took the ship. The
  steering must be let go there: held, the frames stopped eight after
  the ship was taken, and the game sat in the loop at 0x41b90d, which
  reads the devices (0x446fd0) and asks for the first action held
  (0x446e20) until there is none: 2.5 million times round in 58
  billion instructions, seen with a probe of the blocks it ran. Let go,
  the results came: "SUCCESSFUL MISSION", time 1:57, ships 8, air units 0,
  turrets 2, structures 1, life rafts "0 out of 0"; the score was 15000
  and two ships were left of three.
- The game-files test's `arcade4` step plays it
  ([TESTING.md](../TESTING.md)).
- Lost: opened for a new officer by mission select's hidden band
  (below), the ship taken up the western channel and stopped at its
  head without firing, at about (-28, 89.5). The destroyer, circling
  there, sank it and each ship that came back in its place, three
  times in about 3500 frames; with none left the next sinking ended
  the mission, between frames 5250 and 5500: "FAILED MISSION", its
  time 2:14, nothing sunk, and "Try Mission Again?". YES starts the
  mission again at its objective, three ships and a score of 0; NO
  goes back to mission select. The game-files test's `arcadelost` step
  plays it.

### Arcade's fifth mission

"No Time to Spare" (`Msn04-00`, objective "Rescue 6 life rafts and exit
within 90 seconds. Otherwise, battle your way out.", hint "If the exit
is closed - destroy the enemy battleships.") was played to its exit on
the run command, from the main menu with the save the fourth left, the
timed way: out before the exit shut. What follows was seen in those
runs ([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are (x, z).

- The ship is the table's 12th object (counting from 0), at (86,
  -110.25), at the south-east of a canyon of channels; the exit, its
  gate (object 8, kind 309) at (26, 70) and the whirlpool behind it,
  are at the far north-west.
- The exit's gate runs `TimeGatelimit1`: it opens the gate at once,
  and later shuts it (`GATE CLOSE`, after a `GTLESS` test, setting
  1000), which with no input came between frames 3500 and 3600, about
  2650 frames, the 90 seconds, after the ship could first move (900).
  Then it shows groups 1000 and 1010, the two hidden enemy battleships
  (`Battleship1`, 16000 health, `StickWptFire`, at (13.25, 54.38) and
  (38.38, 54.62)), and opens the gate again once `ANYMSN` finds no
  mission targets: the "battle your way out" of the objective.
- Between them, the gate at (26, 42) (object 32) runs `LRgoodies`: it
  opens once more than 5 rafts are delivered (`MAX RESCUE 5`), and
  shows groups 1001 and 1002, crates beyond it (health, armour, air
  rockets, turrets), at more than 8 and more than 9. The port, at
  (30.2, 29.6), is just south of it. A box beyond, at (25.88, 47.62)
  (`SpecialGateclose`), shuts it again once it finds the ship, then
  takes itself out. Twelve delivered in one run gave the ship 37100
  health from those crates.
- The other gates open from switches (kind 760, `switchtoggle`): the
  ship meeting a switch (`ENCOUNTER`) flips its group's gates, open or
  shut, each time it comes up to it again. One met from about 3 to 5
  away; passed 10 away, nothing. The switch at (83.75, -77.4) opens
  the gate at (82, -70), the one at (50, -45.9) the gate at (50, -34),
  and the one at (38.12, -56.88), at the end of a channel about 4
  wide, the gates at (42, -26) and (22, -18) that lead west; the gate
  at (74, -2) leads only to a dead end. Turning in that channel at
  full speed failed; slowed, it worked.
- Fourteen rafts lie along the way; the route took nine, at (86, -99),
  (82.25, -75.38), (64.75, -61.25), (49.88, -41.62), (50.75, -20), four
  of the five in the western reach about (23 to 34, -22 to -26), and
  (2, 6) and (7.38, 21); and delivered them at 2900 to 3000.
- The ship's throttle is a float at +0x19c of its object, from -10000
  (full astern) to 10000 (full ahead), moved 2000 for each frame Up or
  Down is held: `-key <frame>@down,2` from full ahead leaves 6000. It
  read 15000 after the two `CrateSpeed`s on the start's channel,
  `ShipData.ini`'s `SpeedPower = 2500` each *(inferred)*.
- `RangingTurret`s (kind 0x77, 8000 health) line the way: four round
  the gate at (82, -70) took 16000 of the ship's health between frames
  1200 and 1530. Firing every way hardly touches them, as their shells
  fall where the guns' radii put them (the fourth mission, above).
  Two `MimicTurret`s (8000) stand beyond the gate at (26, 42), where
  the ship was sunk once and came back. The second table's
  `CrateHalfHealth`s are kind 0x406, the kind of the second mission's
  mines; the route kept off them.
- On the route played the ship came through the exit's gate at about
  frame 3490, its open flag gone by 3600, and the whirlpool took it at
  3691. The results: "SUCCESSFUL MISSION", time 1:34, ships 0, air
  units 0, turrets 0, structures 0, life rafts "9 out of 14"; the
  score was 45000, and two ships were left of three. Routes 50 to 400
  frames slower reached the gate shut, where the battleships, shown
  then, sank the ship three times.
- The game-files test's `arcade5` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's sixth mission

"Dive, Dive, Dive" (`msn05-00`, objective "Destroy the enemy oil rig
near the exit gate.", hint "The sub can sneak by obstacles.") was
played to its exit on the run command, from the main menu with the
save the fifth left, the ship passing the minefields and most of the
guns as a submarine. What follows was seen in those runs
([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are (x, z).

- The ship is the table's second object (`Battleship0`, 30000
  health), at (-91.17, -109.21), at the south-west; the oil rig
  (object 8, kind 53, 50000 health) is at (-70.15, 54.8) in a basin at
  the north-west, and the exit's gate (object 10, kind 307,
  `GateObject`) at (-82, 78) north of it, the whirlpool at (-83.92,
  95.33) behind that. The gate opened once the rig fell, its open flag
  (0x8000000) set by the time the ship reached it.
- Fourteen `CrateSubCall`s (second table, kind 0x75) lie about the
  map, one beside the start at (-85.58, -107). Taken, one is kept as a
  power-up (kind 7 in the power-ups' slots *(inferred)*); Q and E use
  it. The
  player's object pointer (0xbb41e8) then moves to a new object (kind
  201, the 29th), a submarine, where the battleship was, which goes
  under at once: +0x24 of it, its height *(inferred)*, falls to -0.5. Its health is the battleship's, carried over and back.
  A float at +0x1cc of it, the bar under the health on screen, falls
  from 100 by about 0.1 a frame, 3 a second, as `SubAirUseRate = 3`
  *(inferred)*. When it reaches 0, about 1015 frames after E, the
  battleship takes over where the sub stopped, its throttle at 0. Page
  Up and Page Down (Sub Surface and Sub Submerge in `ultimate.kef`)
  changed nothing on the air in one run.
- The sub took no crates when it passed or stopped on them; the
  battleship did, and while one was held it passed another (at (30,
  -80.8)) and left it. So the route is a chain of subs, each stopped on
  the next crate to wait out its air: from the start's crate to (13,
  -102); the battleship to (30, -80.8); the sub to (-7.38, -21.12), by
  the dock; to (33, 15.25); to (-57, 27.21), before the basin; and
  the last into it.
- Two bands of 22 to 23 mines each cross the channel at x 30 to 38,
  at z about -17 and 9.5, with a third at (40 to 45, 18 to 22). The
  sub sailed through both bands, its health unchanged. The battleship
  drifting through them, in an earlier run, sank at the second.
- The sub's torpedoes (W) took 3000 from a PT boat a hit. Stopped about
  5 from the rig and facing it, with W every 5 frames, the sub took it
  from 50000 to 0 between frames 5840 and 6240, two hits at a time at
  first. Its destroyers (`Destroyer1`, 12000) dropped depth charges on
  the sub there: it lost 12000 health in those 400 frames, and sank in
  the run where it stayed on after.
- The battleship alone fared badly: along the start's channel, past
  nine `RangingTurret`s, two regular turrets and two PT boats, it went
  from 30000 to 2000 by x -11; and along z -26 from x -3 to 22, past
  turrets at (2 to 15, -21 to -31), it lost 24000 in 300 frames.
  Four regular turrets at x -23.7 guard the crate at (-28.5, -1.25),
  which the sub, circling, never reached.
- Twenty regular turrets round the basin, hidden (flag 2), were shown
  once the sub came near `Reveal1000`'s box at (-62.75, 47.42);
  nineteen more line the minefields' channel, for `Reveal1001` and
  `Reveal1002` at (34, -5). Each runs `SEARCH`, then `SHOWGRP` with
  1000, 1001 or 1002. Ships not there at the start were about the
  shipyard at (30, -58) later, out of it *(inferred)*.
- On the route played the rig fell at about frame 6240, the sub came
  round it to the gate at (-82, 74) as its air ran out (6635), and the
  battleship went on through the gate into the whirlpool by 6900. The
  results: "SUCCESSFUL MISSION", time 3:24, ships 0, air units 0,
  turrets 0, structures 1, life rafts "0 out of 0"; the score was
  2000, and no ship was lost.
- The game-files test's `arcade6` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's seventh mission

"Flying Buzz Saw" (`msn06-00`, objective "Eliminate the 3 enemy
carriers guarding the exit.", no hint) was played to its exit on the
run command, from the main menu with the save the sixth left. What
follows was seen in those runs ([UNCONFIRMED.md](../UNCONFIRMED.md)).
The places are (x, z).

- The ship (`Battleship0`, the table's second object) starts at
  (-71.6, -114.7), at the south-west. Ports are at (-86, -110),
  (-42, -54), (2, -10), (54, -62) and (2, 70).
- A chain of gates stands between it and the carriers, each opened by
  what lies behind the one before: the gate at (50, -46)
  (`RPopengate5LR`) by five rafts delivered; the one at (70, 34) by the
  enemy dock at (74, 18) (object 95, 20000 health) sinking; the one at
  (54, 30) by the oil rig at (79.79, 46.62) (object 7, 50000); the one
  at (34, 54) by the prison at (-23.07, -22.27) (object 2, 16000); and
  the one at (-54, 22) (`RPOpenGate300`) by group 300, the two
  `GateTower`s (second table, 116 and 117, at (-60.83, 27.32) and
  (-47.62, 27.32), 35000 each, radius 1.1). That gate's trigger box at
  (-55.92, 12.33) shuts it behind the ship and shows groups 177, 109
  and 113. The exit's gate (object 69, at (-94, -14),
  `RPShowGrp194PU`) waits on group 199, the three carriers (objects
  141 to 143, `Carrier2`, 32000 each, radius 6.27); its open flag
  (0x8000000) was set as the last sank. The whirlpool (object 72) is at
  (-105, -13.88).
- The towers stand on the cliffs either side of a narrow inlet. Shells
  hit one only when it lay 7.2 to 7.6 off the ship's side and 1.5 to 3
  ahead of its middle *(inferred)*: in the inlet's middle, 6.6 from
  each, the broadsides fell past them, and with a tower abeam or behind
  they missed. Held there, a tower lost 110 to 190 health a frame. The
  western was fought from the north, the ship going west along z 34.5;
  the eastern from the inlet, the ship heading south at x -55.2 and
  stopped at z 29.6 by 500 ahead and now and then 1500 astern.
- An enemy sub there (`Submarine2`, object 119, 2500 health) closes to
  about 5 and torpedoes the ship, 7500 to 8000 a hit; shells landing by
  it did it no harm while it was under *(inferred)*. The ship's own sub,
  called with E from the sub-call crate at (4.5, -1.92), torpedoed it,
  and the two sank each other. The loss of the sub counted as a ship
  lost; the battleship came back where it had been, at 30000 health,
  with a power-up of kind 10 (power 100) in the slots, and took no harm
  for about 310 frames. Depth charges from the crate at (-44, 54.5)
  (kind 2, 20 rounds, used with E) were spent without reaching it.
- The `CrateInvincible` at (-77.4, 47.8) acted at once: taken, it put
  a power-up of kind 10 with 100 in the slots, the ship's health
  stayed put under fire, and the slot emptied about 310 frames on, as
  `InvinciblePower = 100` used at 10 a second *(inferred)*.
- Carriers 141 and 142 go round the same triangle, (-59.5, 1) to
  (-79.5, -11.5) to (-71, 7.5), about 800 frames a lap and 120 apart;
  143 round a narrow loop at x -88 to -79, z 1.5 to 22.5, about 650.
  Held about 4 off their first side, at (-59.8, -7.3), the ship sank
  each of 141 and 142 as it passed, 142 from 32000 in 90 frames; 143
  fell to two passes beside it, about 4.5 east of it, as it went north.
- Bombers, biplanes, attack planes and zeppelins fill the carriers'
  basin. The ship there lost about 70 health a frame held still, and a
  few a frame under way. Its health crates (`CrateHealth`,
  `CrateXtraLife`, four `CrateHalfHealth`) were hidden (flag 2) while
  the carriers sailed; once they had sunk, the ship took one on its way
  out, to 40000.
- Health crates took the ship to 40000 earlier too, at about frames
  5890 and 8150. Fires burn 28 health a frame; on the route played,
  flame turrets at (48.6, 76.2) and (59, 72.5), along the passage the
  land forces round the north, set the ship alight.
- The ships left are shown under the score, 3 at the start, one less
  for each lost: on the route played, at about frame 9890 by (-20, 60),
  the sub at 10880, and at 12380 in the basin. With none left, the next
  loss ends the mission, "FAILED MISSION", "Try Mission Again?".
- On the route played the towers fell by frame 11900 and the carriers
  by 14340, and the ship went through the exit into the whirlpool by
  14770. The results: "SUCCESSFUL MISSION", time 7:46, ships 14, air
  units 9, turrets 2, structures 6, life rafts "16 out of 41"; the
  score was 176500.
- The game-files test's `arcade7` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's eighth mission

"Guns-a-Blazing" (`msn07-00`, objective "Find and eliminate the enemy
shipyard near the exit.", no hint) was played to its exit on the run
command, from the main menu with the save the seventh left. What
follows was seen in those runs ([UNCONFIRMED.md](../UNCONFIRMED.md)).
The places are (x, z).

- The ship (`Battleship0`, object 26) starts at (-42.6, -30), in the
  middle of the map's west half. The exit is the whirlpool (object 17)
  at (-93.9, 77.7), behind the gate at (-94, 90) (object 21, its
  script `OpenGate_msn6_3.gle`), at the north-west.
- Gates stand everywhere, each shut until something falls. The first
  south of the start, at (-70, -14), opens with the switch at
  (-69.9, -22.3) (object 10, `switchtoggle.gle`) shot. The others
  opened as these were destroyed, on the route played: the enemy
  shipyard at (-82, 26) (object 30, 25000 health), the gate at
  (-70, 38) (object 82); the radar station at (-101.89, 50.12)
  (`EnemyRadar`, second table 82, 5000), the gate at (-102, 30)
  (object 32); the `GateTower` at (-16.2, 16.4) (second table 28,
  35000), the gate at (-18, 10) (object 13, open by frame 10280); the
  battleship behind that (`Battleship1`, object 6, 16000), the gate at
  (-38, 26) (object 3); and the shipyard by the exit at (-98, 102)
  (object 74), the gate at (-94, 90). The shipyard at (-6, -30)
  (object 24) was sunk on the way, and the gate north of it, at
  (6, -10) (object 18, `nearopen.gle`), let the ship through after;
  which of the two opened it wasn't seen. Gates of kind 308 swing
  open.
- Object ids are kept at +4 in each object; the scripts' `GET SHIP`
  (0x406340) and `IDALIVE` (0x4081e0) look an object up by it.
- Shells stop at a closed gate or a wall (0x432034), and hit what they
  reach first (0x431fb0 for the first table; for the second, the loop
  at 0x432093, whose table of kinds at 0x4323a4 sends a tower
  straight to the box test at 0x4323c0). That test looks only at the
  shell's |x| and |z| in the object's own frame, in 8 steps along its
  flight; 0x4024e0 lets no shell hit its own side or team 0x64 but a
  gate (0x427870, 0x427820), and the damage goes through 0x4328f0 to
  0x427cb0. As in the seventh, a target was hit lying 7.2 to 7.6 off
  the ship's side and 1.5 to 3 ahead *(inferred)*.
- The shells are 512 entries of 0xec at 0xbf2ce8 (to 0xc104e8, the
  end pointer at 0xb7340c): the owner at +0, flags at +8 (bit 1, in
  flight), the place at +0xa0 to +0xa8 and the velocity at +0xc4 and
  +0xc8. 0x4302f0 finds a free one and 0x430860 fires it.
- Mines left hidden did the ship no harm. Fires burnt for about 590
  frames, and a crate taken put one out.
- The middle loop's reveal box (object 81, at (34.8, 10),
  `RevealGrp605.gle`) shows a `CrateArmor` at (38.12, 1.75) and a
  `CrateHealth` at (37.62, 20). The armour took the ship's health, and its most, to
  40000 (`ArmorPower = 10000`) *(inferred)*; a health crate fills it to
  that most, and isn't taken with the ship whole. Health went to 40000
  twice more with no crate seen taken, by frames 10730 and 13510.
- The gauntlet north of the battleship's gate has four
  `RangingTurret`s (second table 157 to 160, 8000 health), which fire
  together, and `RegularTurret`s (4500). The turret at (-7.9, 12)
  (second table 93), by the tower, was destroyed first, from about (-5.6, 19) heading
  west, then the tower from about (-8.9, 18.4) heading south; held
  there, the ship took no harm.
- A teleport at the gauntlet's end takes the ship east, to about
  (95.5, 20) (frame 11360 on the route played); the channel north has
  two turbo crates (22500 for a while, against 12500 full) and two
  health crates.
- The ships left go down by one at each loss: on the route played at
  frames 2710 by the radar, 5310 in the bottom channel and about 7470
  in the flame channel, with an extra life (`CrateXtraLife`) taken
  between. Each time the ship came back where it sank, whole, and took
  no harm for about 310 frames (power-up kind 10).
- Shipyard 74 was sunk by about frame 13360 from (-91.7, 100.2), the
  ship stopped heading 79 and firing to port; the ship went south
  through its gate, over a `CrateXtraLife`, into the whirlpool by
  about 13650. The results: "SUCCESSFUL MISSION", time 7:09, ships 25,
  air units 0, turrets 5, structures 6, life rafts "0 out of 0"; the
  score was 62500, with 2 ships left.
- The game-files test's `arcade8` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's ninth mission

"Smokescreen" (`msn08-00`, objective "Survive and battle your way to
the exit gate.", no hint) was played to its exit on the run command,
from the main menu with the save the eighth left. What follows was seen
in those runs ([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are
(x, z).

- The ship (`Battleship0`, object 36) starts at (-106.4, -59.1), at
  the south-west. The exit is the whirlpool (object 35) at
  (-26.2, 88.2), in the middle of the north, behind the gates at
  (-26, 58) and (-26, 70).
- Eight gates stand in a chain round the map, each opened by what
  holds it, found by the object ids (+4) in the gates' scripts:
  - (-106, 14), object 0, `OpenGate_897`: the oil rig at
    (-105.7, 2.4) (object 90, id 897, 50000 health), sunk by frame
    1710 from (-111.4, -3.9), the ship stopped heading north and
    firing to starboard.
  - (-74, 14), object 3: the switch at (-74, 20.5) (object 6,
    `switchtoggle`), passed over at about 2590.
  - (62, 18), object 7, `OpenGate_787`: the `GateTower` at
    (53.65, 17.87) (second table 69, id 787, 35000), by 7000.
  - (74, 58), object 10: the switch at (74.3, 48) (object 13), passed
    over at 8540; the switch beyond it (object 14,
    `switchtoggle_lock`) shut it again at 8760 as the ship went over.
  - (74, 98), object 54, `GateObject`: the enemy base at
    (92.32, 98.01) (`EnemyBase`, second table 0, 30000), by 9200.
  - (-6, 38), object 26, `OpenGate_91617`: two `GateTower`s, at
    (-6, 48.25) and (-6.12, 28.5) (second table 99 and 100, ids 916
    and 917, 35000 each), by 11380 and 12370.
  - (-26, 58), object 15, `OpenGate_msn7_2`: the radar station at
    (-41.08, 52.43) (`EnemyRadar`, second table 72, id 790, 5000), by
    12890.
  - (-26, 70), object 18, `nearopen`: open at 13810 as the ship came
    near.
- `ANYMSN` (0x406a10), which `GateObject` waits on, goes on only when
  no mission target is left: none in the first table that is live,
  has the bit 0x4 of its byte +0xd4 set (0x406a1e) and isn't marked
  0x40000 (one marked
  0x80000 is asked of 0x427570 too), and none in the second that is
  live with the bit set and neither 0x40000 nor 0x80000. Here the base
  was the one object with the bit.
- `Gate1`s (kind 307) sink, to a height of -2. A `Gate2` (kind 308)
  turns its whole object 90° about its middle as it swings: its box
  then stands lengthwise across the middle of the gap. At (62, 18) the
  ship stuck on it heading for the middle, and went through the west
  half, at x 60, heading north.
- Bit 4 aside, this map's objects are as the others': ships that chase
  (`WptloopChase`), destroyers hidden until a reveal box is passed
  (`StickWptFire`), regular, ranging, combo (13000) and pop-up turrets,
  rechargers and oil rigs. The ship's full throttle was 10000, 20000
  with a turbo crate.
- An armour crate leaves the health where it is and lifts the most by
  10000: after the one at (-111.62, -15.62) the health stayed at
  25000, and a health crate then filled it to 40000; a second armour
  and health crate took it to 50000. A `CrateHalfHealth` at
  (-38.21, 26.54) gave 3000, from 6750.
- The two extra-life crates, at (84.21, -7.96) and (100.38, 34.62)
  (the second shown, with a health and an armour crate, by the reveal
  box at (97.1, 40.4)), each put one on the count of ships left.
- On the route played the ship sank five times: frames 2860, 4900,
  7150, 11590 and 13420. Each time it came back where it sank, whole,
  after 100 to 200 frames, the last with none left. Come back in a
  gate's gap, it stuck there with the throttle at 0. Come back with
  the run command still holding a turning key, it took no Up until
  that key was let go. That isn't the game's rule for every comeback:
  in the fourth mission, sunk at about frame 2150 and back at 2319,
  the throttle (+0x19c) rose from the frame Up was pressed, with Left
  held from before the sinking, and with Up itself held from before
  the comeback.
- Held against the gate at (-6, 38) heading west, at (-3, 35.9), the
  ship took no damage for 600 frames, where at (1.46, 44.76), by the
  other tower, it lost about 35 a frame. From there it hit the southern tower, 3.15 ahead
  and 7.4 to port; the northern it hit from (1.46, 44.76), heading 85.
- The ship went into the whirlpool at about frame 14070, and the
  results were up by 14300: "SUCCESSFUL MISSION", time 7:26, ships 20,
  air units 0, turrets 6, structures 7, life rafts "0 out of 0"; the
  score was 70500, with no ship left.
- The game-files test's `arcade9` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's tenth mission

"Periscope Up" (`msn09-00`, objective "Destroy the 4 enemy oil rigs
located in the center. CAUTION - they are heavily guarded by ships and
guns.", hint "Use the submarine to sneak into the area.") was played to
its exit on the run command, from the main menu with the save the ninth
left. What follows was seen in those runs
([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are (x, z).

- The ship (`Battleship0`, object 28) starts at (70.5, -82.7), in a
  channel at the south-east. The mission's targets are the four oil
  rigs (objects 30 to 33, 50000 each) in the middle of the map, at
  (26.6, -20.2), (31.9, -34.2), (26.8, -51.3) and (20.7, -37.6), among
  about forty regular turrets and eight destroyers (objects 37 to 44,
  12000). The exit is the whirlpool (object 29) at (-5.8, -34.2),
  behind the gate at (2, -38) (object 20, `GateObject`), which opened on
  the frame the last rig fell.
- The two gates west of the start keep the ship out of the middle:
  - (58, -70), object 16, `TempGate3`: shut while an enemy ship is
    near it and open again once it is gone, for good once group 2000 is
    dead. `SEARCH` (0x405880) finds the nearest enemy within the
    radius at +0xe4 of the searching object, 5 for this gate; the gate
    shut as the ship came within 5, and the ship stopped on it, at x
    61. Its test of each object (0x402bb0) passes over one flagged
    0x100, which the sub is while under water: the sub went through
    with the gate open.
  - (58, -82), object 24: the switch at (52.4, -82) behind it (object
    23, `switchtoggle`). `ENCOUNTER` (0x406810) looks within the radius
    at +0xe8, 5 for the switch; the ship stopped on the shut gate was
    8.6 from it. Shells fired over the gate took nothing from the
    switch, the three sub crates by it or the gates.
- So the ship went the long way round, about 690: north up its
  channel, east and north up the east channel, and west through the
  gate at (70, 66) (object 0, `OpenGate_360`), which opened on the
  frame the `GateTower` at (80.02, 56.1) (second table 125, id 360,
  35000) fell; along the north channel, down the west channel and east
  along the south.
- PT boats came out of the enemy dock at (38, -70) about every 150
  frames, through the gate at (58, -70) while it was open, their
  torpedoes about 4000 a hit; the flame turret at (67.92, -60) stands in
  the start's channel. Stopped by them, the ship sank in 300 frames.
  Under way it lost about 50 a frame there.
- The speed crates at (68.08, -63.17) and (77.67, 61.42) took the
  ship's full throttle to 12500, then 15000. Its health held at 2121
  from frame 3990 to 4690, along the north channel, over its three
  invincibility crates, at (-2.5, 88.12), (-27.38, 88) and
  (-59.25, 88.5). The north-west's sub, armour and health crates took
  it to 40000; the two battleships in the west channel (`Battleship1`,
  25000, `WptloopChase`) wore it down; the health crate at
  (-46.88, 5.83) took it back to 40000.
- The tower fell to the ship stopped with it to port: at
  (86.93, 53.13), heading 103.3, the throttle at 500, it lost about 130
  a frame. Stopped at (87.2, 53.6), heading 79, the broadsides missed
  it.
- The gauntlet of nine turrets south of (-40, -25) and the south
  channel were passed as a sub, which took no damage on the way: from
  (-48.45, -13.93) to the switch's pocket in about 900 frames, at a
  throttle of 17000, with the speed crates. The switch's pocket opens
  north only into shallows: the sub, heading north from (50, -78),
  slid east along the bank and stuck at (56, -78).
- When a sub's air ran out, about 1015 frames after E, the battleship
  came back where the sub was: where it was stopped, at
  (46.5, -81.24), and once still under way, at (16.47, -26). Once, with
  the sub stuck at (55.98, -81.65) by the gate at (58, -82), it came
  back where it had been left instead.
- The battleship holds one sub at a time and took another crate only
  once the one held was used. Come back 0.23 from a crate, it took it
  only when it moved, which a sub (Q, then E) has to wait for.
- So the middle was taken by a chain of subs, each stopped on the next
  sub crate, at (42, -58.92), (39.25, -64.25), (42.87, -24.04) and
  (11.37, -21.04), for the battleship to come back on. A sub stopped
  about 6 from a rig, facing it, with W every 5 frames, took it from
  50000 in about 410 frames, 3000 a hit. The fallen rigs' wrecks stay
  where they were: a sub pressed against one couldn't go on.
- The destroyers hunt the sub: at the rig at (31.9, -34.2) it lost 13000
  in 450 frames. The fourth sub sank at (17.93, -37.01), with the rig
  there at 5000. The battleship came back there, whole, 200 frames
  later; its forward guns (W) took the rest, and the gate at (2, -38)
  opened on that frame, 11970.
- On the route played the ship sank twice: at frame 1810, by (90, 6),
  and as the sub. It went into the whirlpool at about frame 12300, and
  the results were up by 12450: "SUCCESSFUL MISSION", time 6:22, ships
  1, air units 0, turrets 0, structures 6, life rafts "0 out of 0"; the
  score was 15000, with one ship left.
- The game-files test's `arcade10` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's eleventh mission

"Big Rescue" (`msn10-00`, objective "Collect a minimum of 85 life rafts
to exit.", hint "Collect all of the rafts and receive a reward.") was
played to its exit on the run command, from the main menu with the save
the tenth left. What follows was seen in those runs
([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are (x, z).

- The ship (`Battleship0`, object 2) starts at (13.97, -81.95), just
  south of the exit's gate (`Gate1`, object 103, at (14, -74)), with
  the whirlpool (object 106) behind it at (14, -69.8). The gate's
  script, `GateopenLR95`, opens it once more than 84 rafts are
  delivered (`MAX RESCUE 84`); the trigger `Reward91` shows group 300
  once more than 90 are (`SHOWGRP`).
- The 96 rafts lie round a ring of channels about the middle of the
  map, with seven ports (kind 311, 5000 health) on it: (82, -74),
  (98, -42), (102, 46), (22, 66), (-106, 22), (-10, -70) and (38, -18).
  The ring is guarded by about 54 `RegularTurret`s, eight
  `RangingTurret`s (six of them about (84 to 104, -7 to 8)), two
  `FlameTurret`s, 19 bombers (`Bomber`, 2000) and four destroyers
  (`Destroyer1`, 12000, `WptloopChase`).
- At most 15 rafts are aboard at once, as in the second mission. A raft
  passed 1.06 from the ship's middle was left, so the second mission's
  1.5 doesn't hold for every raft *(inferred)*. Steered through each
  raft, on a curve sampled every 3 (the run command counts a place met
  from 2.5 away), the ship took every raft it was steered over.
- A port takes rafts in the code at 0x403640. It measures from the port
  to a point ahead of the ship: its place plus its heading's direction
  times a length for its kind (0x427740, by 0x428060). Within the
  radius at 0xbb3430, 6.0, it takes one raft each time the clock
  (0xbb4188, in milliseconds) has moved on more than the 250 at
  0xbb3434 since the port's last (+0x1dc), and adds the 5000 at
  0xbb3438 to the score. So a ship passing a port at speed hands over
  only a few, and only while closing on it: four passing the port at
  (102, 46) at full speed. Stopped with its bow at the port, the ship
  handed over 15 in about 120 frames, and docked against a pier,
  12 in about 90.
- A ship docked against a pier stays stuck: Down held 10 frames took
  the throttle to -5714, astern, and backed it off.
- `CrateTurbo` took the throttle to 20000 for about 650 frames (frames
  1800 to 2450). At that speed the ship couldn't make a U-turn in the
  middle's south end, about 18 across; on a wider arc it did.
- Passing between the six ranging turrets, the ship took two hits of
  about 5900; firing every way as it went took little from them, so the
  route kept clear of them and left the two rafts among them. A
  destroyer that caught up with the ship stopped by a port took 16200
  from it in 300 frames (frames 5600 to 5900).
- The route took six loads: the south-east pocket's 15 to the port at
  (82, -74), three to the one at (98, -42), twelve from the east bay and
  one beside the port to the one at (102, 46), 14 from the north-east channel and the north to
  the one at (22, 66), the north-west channel's 15 to the one at
  (-106, 22), 14 from the south-west channel to the one at (-10, -70),
  and the middle's 15 to the one at (38, -18). The gate stood open
  when the ship came back to it.
- The ship sank twice: at frame 9070 in the south-west channel and at
  11920 in the middle. Each time it came back where it sank, whole,
  with the rafts aboard.
- It went into the whirlpool by frame 13200. The results read
  "SUCCESSFUL MISSION", time 6:48, ships 0, air units 0, turrets 7,
  structures 0, life rafts "89 out of 96"; the score was 452000, with
  one ship left.
- The game-files test's `arcade11` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's twelfth mission

"Nature Call" (`msn11-00`, objective "Release the dolphins and escort
them back to the lighthouse.") was played to its exit on the run
command, from the main menu with the save the eleventh left. What
follows was seen in those runs ([UNCONFIRMED.md](../UNCONFIRMED.md)).
The places are (x, z).

- The ship (`Battleship0`, object 0) starts at (-23.1, 114.7) in the
  north channel. The exit's gate (object 1, at (-26, 18),
  `GateRescue7dolphins`) opens once the global counter 0 reaches 7
  (`GC LESS 0 7`), and the whirlpool (object 14) is behind it at
  (-24.1, 27.6). The ships left are a word at 0xbb41fc: 4 with the
  extra life crate taken and no sinking yet, so 3 at the start
  *(inferred)*, one less each sinking.
- Nine dolphins (objects 5 to 13, `Dolphin`, 10000 health, search
  radius 8 at +0xe4, `Dolphinfollow`) wait in a pen at about x -104 to
  -86, z -32 to -55, shut by the gate at (-86, -50) (object 48,
  `OpenGate_624`). That gate opens, and sets global flag 3, when the
  `GateTower` with id 624 falls (second table 96, at (-80.17, -42.92)
  on an ice floe, 5000 health). Once flag 3 is set a dolphin steers for
  the player's ship (`GUIDETO`) while the ship is within its 8, and
  once within 8 of the port at (-22, 10) (object 18, id 419) adds one
  to counter 0 and stops. `INMYSEARCH` (0x406e10) compares the distance
  between the two places with the script's object's +0xe4: a ship 8.17
  from the nearest dolphin left them all still.
- The dolphins kept up with the ship at the throttle's 5000, about
  0.045 a frame, two to five behind; at 10000 one fell behind and
  stopped. Each press of Up or Down moves the throttle a step: from
  10000, Down once 5000, twice 0, three times -5714, astern; with the
  speed crate taken the steps were 12500, 7500, 2500 and -2500. The
  sub's were 14500 (Up held 8 frames), 2500 (Down held 6), then 500 and
  -1500 a press.
- The middle lake is reached down the east channel (x -8 to 0) or
  through the gate at (-38, 98) (object 43, `GateRescue5`, more than 4
  rafts delivered). The east channel's two `FlameTurret`s and two
  `ArcticTurret`s on ice floes (16000) took 26000 from the ship in 200
  frames. The lake holds carriers, destroyers, an enemy shipyard and
  turrets, and two ice floes (radius 4.2) across its middle at about
  (-48, 80) and (-53, 79.5).
- The west channel (x -120 to -108, z 115 to 57) is a dead end with
  about 30 mines (5000 health, second table) in it and more in the
  north channel at x -74 to -104. One went off with the ship's middle
  1.0 to 1.1 from it; passed at 1.4 and more, none did. The trigger at
  (-114.87, 65.96) (radius 5, `showgroup201wglobal2`) shows group 201
  and sets global flag 1: 15 rafts down the west channel and along the
  north, the extra life crate at (-109.7, 60.5), three sub crates in the
  north channel at (-78.3, 116.6) and (-90, 116.3), and an iceberg
  (object 65, kind 214, radius 5.81, 1000 health, `allships`) at
  (-54.5, 116.08). Shown, the iceberg drifts west about 0.0014 a frame
  and fills the north channel, z 113 to 120; the ship against it lost
  26000 in about 80 frames, and the guns took nothing from it. Before
  it was shown the ship sailed through its place. The trigger at
  (-59.83, 116.33) (radius 8, `showgroup125GL2IF`) then shows ten
  `RegularTurret`s (4500) about x -74 to -50.
- So the way back is as a sub: taken from (-70, 116) at 14500, under the
  iceberg, it handed over nine rafts passing the port at (-50, 110) in
  about 60 frames, and the gate at (-38, 98) stood open by frame 3400.
  Docked against the port, a sub stuck, and when its air ran out the
  battleship came back where the sub had set off, as in the tenth.
- Under water the sub took no harm across the middle lake and down the
  west side to the south, past carriers, destroyers and turrets. Stopped
  in open water, about 1015 frames after E, the battleship came back
  where it was, heading as it had, with 3000 less health: 27462 to
  24462 once, 29000 to 26000 the other time.
- The gate at (-94, 38) (object 53, `OpenGate_640_641`) waits on its
  two `GateTower`s (second table 113 and 114, at (-91.96, 31.1) and
  (-92.5, 46.04), 35000 each), with a carrier (object 41, `Carrier2`)
  in its gap. The ship stopped at (-89.31, 38.89), heading 177.8, had
  one 7.9 off its port side and 2.4 ahead and the other 7.0 off its
  starboard side and 3.5 ahead: the carrier sank by frame 4400, both
  towers by 5280, in about 1100 frames, and the gate opened.
- The gate tower by the pen fell to the ship stopped at (-82.35,
  -34.6), heading -13.4, the tower 7.6 off its starboard side and 4.0
  ahead, in about 110 frames. The sub's torpedoes, the sub stopped 3.2
  to 7 north of it, took nothing from it.
- In the pen three `ArcticTurret`s at z -28 to -30 sank the ship in
  150 frames once it went to (-100, -37); going in only to (-97.5,
  -40.5) and back out, it still gathered all nine. Two `Battleship1`s
  (25000) about the pen's gate took 1700 at a time from the ship, a
  shot each *(inferred)*, and
  the turrets along the way north and east wear the ship down.
- The ship sank twice: at frame 7900 by the pen's gate and at 9900 at
  (-70, -22). Each time it came back where it sank with the throttle
  at 0, and the dolphins waited round it. All nine counted at the port
  by frame 11500, the ship docked there; the gate was open by 11400.
- It went into the whirlpool by frame 12400. The results read
  "SUCCESSFUL MISSION", time 6:25, ships 8, air units 3, turrets 1,
  structures 3, life rafts "16 out of 30"; the score was 137000, with
  two ships left.
- The game-files test's `arcade12` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's thirteenth mission

"Mother Goose" (`msn12-00`, objective "Rescue at least 30 life rafts
to exit the area.") was played to its exit on the run command, from
the main menu with the save the twelfth left. What follows was seen in
those runs ([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are (x,
z).

- The ship (`Battleship0`, object 0) starts at (-93.6, 52.1) in a
  basin in the north-west, left only north-east or by the strip down
  the west side. The exit's gate (`Gate1`, at (-90, 18)) runs
  `GateRescue21` (`MAX RESCUE 29`): its open flag (0x8000000) was set
  once 30 rafts were delivered. The whirlpool (object 5) is behind it
  at (-90.4, 10.2).
- Rafts are delivered at three ports, 4 at (-78, 30), 9 at (90, 54)
  and 10 at (14, -86), and a ship within about 5 of one docks against
  it. At most 15 rafts were held aboard (a word at 0xbb4200; those
  delivered at 0xbb4204), and one was picked up from about 2 to 2.5
  away.
- The two `Destroyer2`s (objects 53 and 54) run `StickWptFire.gle`
  (search 50, main and secondary guns). The `Mine.npf` records of
  their kind in `msn12-00.gmb` are theirs: each lays mines along its
  way *(inferred)*, which took 5000 from the ship passing within about
  2 of its track. A mine seemed to go about 2000 frames after it was
  laid *(guessed)*. Object 53 sets off from (-59.8, 52) along path 85
  through the north channels, east and round the bend at (95, 32) and
  west along z 22, and from about frame 6200 circles at (-30, 35);
  object 54 sails between x -61 and 42 at z -95 to -114. Started at
  frame 900, the ship following 53's way met its mines time after
  time; started at 3000, none.
- Guns: ranging turrets along z 92.7 and 103.4 at x 35 to 51, at
  about (-2, 48), along z 12.8 at x -12 to 4, and at (-56 and -68, ±2)
  among six regular ones; `PopUpTurret`s at x 26 to 52, z -16.3 and
  -27.2. A `Battleship1` and `Destroyer1`s patrol along z 22.
- Mines: hidden ones at the bend, x 88 to 98, z 18 to 30; a field at x
  -6 to 1.5, z -18.5 to -25.4, passed south of it along z -27; shown
  ones at x -86 to -93, z -102 to -109, passed along z -110.5.
- Subs (3000 health) by port 10 torpedoed the ship docked there, 2000
  a hit, so it backed off at once. Port 10 is reached only from the
  north, about z -80.
- The throttle's steps were -5000, 5000 and 15000. Down held 10
  frames backed a docked ship off its port.
- The `CrateXtraLife` at (94.1, 48.8) is by port 9: reached from the
  east, the ship took it before the port took the ship. The
  `CrateHealth`s at (-49.8, 20.4) and (108.6, -50) filled the health
  (to 40000).
- Three tours: 8 rafts round the north half to port 9 by frame 6300,
  no ship lost; 12 down the west side and along the south to port 10
  by 11760; and 11 along z -104 and up the west strip to port 4 by
  16440, 31 in all. The gate opened at 16450.
- The ship went through the gate into the whirlpool at about frame
  17060, the steering let go at 17040, and the results were up by
  17100: "SUCCESSFUL MISSION", time 8:54, ships 1, air units 0,
  turrets 5, structures 0, life rafts "31 out of 36"; the score was
  165000, with one ship left. Three were lost on the way.
- The game-files test's `arcade13` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's fourteenth mission

"Full of Hot Air" (`msn13-00`, objective "Destroy the giant zeppelin
and the 4 power generators.") was played to its exit on the run
command, from the main menu with the save the thirteenth left. What
follows was seen in those runs ([UNCONFIRMED.md](../UNCONFIRMED.md)).
The places are (x, z).

- The ship (object 4) starts at (31.1, 10.1) heading west, with three
  lives. A ring of water runs round an inner basin, and a pocket at
  each corner is reached through a gate off the ring.
- The power generators are the four `Recharger`s in the second table
  (30000 health each): at (14.1, 49.5) in the north-east pocket (group
  51), (21.8, -45.2) in the south-east (52), (-22.1, 50.2) in the
  north-west (10) and (-26.1, -53.6) in the south-west (53). Their
  byte +0xd4 holds 0x5, with the 0x4 that `ANYMSN` counts; no other
  object had it.
- Gates: the north-east pocket's, at (2, 30), runs `GateRescue1` and
  opened once the raft picked up at the start was delivered at the
  port (object 26, at (9.6, 10.5)), at about frame 1080. The others
  run `Open2ndGate`, `Open3rdGate` and `Open4thGate` (`GRPDEAD` of
  groups 51, 52 and 10): the gate at (6, -30) opens as the north-east
  generator falls, (-34, 30) as the south-east one does, and (-14,
  -30) as the north-west one does. A trigger box inside each
  (`Gateclose67`) closes its gate behind the ship.
- Each generator down shows its pocket's warp: (16, 64.4), (20,
  -59.6), (-20.1, 64.4) and (-19.9, -40), each between two `Tiki2`s. A
  warp takes the ship home, to (28.08, 9.83) heading west (about 177)
  with the throttle at 0, its health as it was. The
  north-east generator also shows turrets on the ring's east side and
  speed, armour, health and turret crates there (group 1001), the
  south-east one the west side's (1010).
- The way in to the inner basin, `Dalthazar` (object 5, at (6, -2),
  `GateObject`), had its open flag (0x8000000) set between frames 6580
  and 6590, as the last generator fell. The `GiantZepplin` (object 55,
  1000 health, group 80) circles inside, round about (-12, -3), about
  4.7 out, once every 260 frames or so. `Zepending` shows the
  whirlpool (object 8, at (-6.5, 0.8), group 9) once group 80 is
  dead: its flags went from 0x804003 to 0x804011 as the zeppelin
  fell.
- Four `Battleship`s (objects 49 to 52, 25000 health, `StickWptFire`)
  go round the ring anticlockwise, about 7.5 a hundred frames, unevenly
  spaced. Sailed clockwise down the east side and along the south, the
  ship met two head on and was sunk; sailed anticlockwise, behind one
  and ahead of the next, it came to the south-west gate with 12200 of
  its 30000.
- The pockets: the north-east one has PT boats and regular turrets;
  the south-east one six `Destroyer1`s (12000 each) going round the
  generator's island, which sank the ship circling the island and
  waiting at the gate; the north-west one two `Destroyer2`s, four
  `Submarine2`s and two `FlameTurret`s on the island; the south-west
  one six `Destroyer3`s and four `MimicTurret`s at the island's
  corners.
- The guns brought the generators down. Circled at about 6.5, the
  north-east one fell in about 550 frames with the ship unsunk;
  stopped by it, in about 300, but the PT boats sank the ship. The
  others fell with the ship stopped about 6 to 7 off them, in about
  500 frames in the south-east, 150 in the north-west and 550 in the
  south-west. At each the ship was sunk once and came back where it
  was, shielded for a while, long enough to get away to the warp once
  the generator fell.
- The armour crate north of the port and the health crate after it
  took the health to 40000, and the armour and health crates at (12.7,
  3.8) and (13, 0.7) to 50000 *(inferred: each armour crate adds
  10000 to the most)*. A crate was taken only when the ship
  went right over it: steering for one and turning within 2.5 of it,
  the ship missed it.
- The rockets: the north-east pocket's `CrateAirRockets` at (22, 50),
  passed while circling there, was gone after (its flags 0), and
  nothing else taken held rockets *(inferred)*. Stopped at (0.6, -2.9)
  heading west, Q and then E four times, every 8 frames from 7450,
  downed the zeppelin between 7480 and 7500. It was about 14 away and
  about 18° off the bow then, outside the third mission's 4 to 10
  ahead.
- The ship sailed into the whirlpool at about frame 7560, the steering
  let go at 7600, and the results were up by 7751: "SUCCESSFUL
  MISSION", time 4:07, ships 5, air units 1, turrets 8, structures 0,
  life rafts "1 out of 14". All three spare lives were lost on the
  way, the last at the south-west generator.
- The game-files test's `arcade14` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's fifteenth mission

"Nowhere to Run" (`msn14-00`, objective "Locate and sink all 6 enemy
transports.") was played to its exit on the run command, from the main
menu with the save the fourteenth left. What follows was seen in those
runs ([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are (x, z).

- The ship (object 0) starts at (-109.2, -27.2) heading 20.5, with
  three lives: the fourteenth lost all its spares, so the lives start
  again with each mission *(inferred)*.
- The transports are six `Transport1`s (5000 health each, `Wpt`), in
  three pairs: objects 38 and 39 (group 187) near (-65, -24), 41 and 42
  (189) at (4.7, -43.8) and (8, -39.3), and 17 and 18 (63) at (-6.6,
  -81.2) and (-1.1, -82.1). They are the only objects whose byte +0xd4
  holds `ANYMSN`'s 0x4 (0xd). Each pair sits about still until the ship
  comes within 8 of its `TriggerHelp` box, at (-83.2, -23.8), (-4.4,
  -52.9) and (-19.5, -73.1), and then runs along its waypoints.
- Each pair opens the way to the next:
  - The open gate at (-98, -26) (object 59, `Initialopen`) stands
    lengthwise in the middle of its gap: the ship hit it at z -26 and
    passed at z -24. The first pair sank by frame 1630, and the gate
    at (-34, -62) (object 21, `Gate1`) opened then, by
    `OpenGateGrp187` (`GRPDEAD 187`, then `GATE OPEN`).
  - South of that gate the water runs west only: east of it a cliff
    stopped the ship at (-30.2, -64.9). The warp at (-76, -100)
    (`sdrTeleG1`) took the ship, at about frame 2450, to (-64, 8.1)
    (`TeleG1move`).
  - The channel north from there holds sixteen mines, at x -72.4 to
    -57.8 and z 11.4 to 32; up its west side the ship's course kept
    at least 2.5 from them. The health crate at (-34.9, 45.8)
    took it to 30000.
  - The trigger at (-34.4, 48) (object 8, radius 7, `Gateopennow`)
    opened the gate at (-14, -54) (object 4, group 56) at frame 3130.
    The warp at (-23.9, 42.6) (`sdrTeleG2`, radius 3) took the ship
    at about 3280 to (-27.9, -49.8) (`TeleG2move`); sailed past it to
    the south, the ship missed it twice.
  - That gate also stands in the middle of its gap: the ship hit it at
    z -54 and passed at z -51.8. A cliff north of it stopped the ship
    at (-13.3, -50.9) when it turned north at once, and every way on
    is within 8 of the second pair's box.
  - The second pair ran north up the channel at x 8 to 10 and sank by
    frames 3800 and 3850, at (9.3, -33.2) and (9.9, -27.6).
  - The trigger at (91.8, -39.4) (object 13, `Gateopennow`, group 57)
    opened the gate at (-22, -62) (object 9) at frame 5160. Beside it,
    `sdrTeleG2modify` at (91.9, -46.9) waits for group 189's loss and
    then sends the ship home as the north warp does: in at about
    5240, out at (-28.1, -51.2).
  - South through that gate's west half, at x -24, and over the third
    pair's box, the pair ran east along z -82.5, about 0.04 a frame.
    Crossed back and forth ahead of them, they sank by frames 5800
    and 5910, at (9.8, -81.9) and (13.4, -82.9).
- The channel north from the second pair:
  - The trigger at (10.8, -37.2) (object 94, radius 10, `Reveal296`)
    shows group 296: three `Destroyer1`s (12000 each) and two
    `PTBoat1`s, which run `Attractfire` (`SEARCH`, `ATTRACT`, then
    both guns). Before it, the two PT boats lay 13.7 from the ship
    and did nothing; once it was passed all five came after the ship.
    The water south of it, outside its 10, is too narrow to pass.
  - Two `napalm`s (group 210, 900 each) at (12.2, -12) and (20,
    -11.7) are shown by the trigger at (16.2, -13.8) (`Reveal210`).
    Set off, they spread about a dozen `flame`s over x 10 to 23 and z
    -10 to -14 for about 600 frames, which took 1000 to 9000 every 10
    frames off the ship within about 3 of them, and sank a `Destroyer2`
    and `Destroyer1`s that followed it. They went off with the ship's
    guns firing ahead, and again with its guns quiet and the destroyers
    firing at it, set off by their shells *(inferred)*.
  - The trigger at (14.8, -18.5) (`TriggerHelp`, group 363) sets the
    `Destroyer2` at (23.6, -6.5) (object 87, `Wpt`, search 50) going
    east. Ahead of the ship, it kept about 27 off while hits of 10000
    and 5000, its shells *(inferred)*, sank the ship; at the first, of
    10000, no other ship was within 17, but a `MimicTurret` at (59.5,
    -15.8) was 16.6 off. Before the trigger, the ship passed about 23
    from it unharmed.
  - The `Destroyer1`s fell behind the ship, at about 0.07 a frame to
    its 0.11.
- On the route played the ship was sunk once, at frame 4130 at (11.1,
  -5.9), by the destroyers and the napalm's flames, and came back there
  at about 4230 with 30000. East from there, past the trigger at
  (51.5, -19.9) (`Reveal299`: four PT boats and a `Battleship1`), it
  came to (70, -32) with 22350.
- The way in to the whirlpool, `Dalthazar` (object 83, at (98, -82),
  `GateObject`, walls 5.2 either side), had its open flag set between
  frames 6010 and 6020, about 110 frames after the last transport
  sank. The whirlpool (object 31) is at (98, -76.4), in a pocket that,
  by the ground's map, only that gate reaches *(inferred)*; the ship
  stopped in it at (97.9, -79.4) by frame 6850.
- The steering was let go at 6895, and the results were up by 7001:
  "SUCCESSFUL MISSION", time 3:21, ships 9, air units 0, turrets 1,
  structures 0, life rafts "2 out of 19". In a run that kept the
  steering and the guns going into the whirlpool, no frame came after
  6917 in 20 minutes of running.
- The game-files test's `arcade15` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's sixteenth mission

"Hide and Seek" (`msn15-00`, objective "Destroy the enemy secret base
and exit. Hint: Base is rumored to have a 'cloaking' device.") was
played to its exit on the run command, from the main menu with the
save the fifteenth left. What follows was seen in those runs
([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are (x, z).

- The ship (object 0) starts at (3.4, -76.6) heading 139.1, with 30000
  health and three lives, in a pocket shut by two gates: `Gate1` at
  (-14, -74) (object 48, group 143) to the west and `Gate2` at (10,
  -66) (object 17, group 68) to the east. A third, `Gate1` at (-6,
  -58) (object 26, group 100), shuts the channel north to the base.
- The base is `EnemyBase`, in the second table (object 6, 30000
  health, group 4), at (-4.4, 8.6) on the north shore of a bay; its
  byte +0xd4 holds `ANYMSN`'s 0x4 (0x5), and no object in the first
  table's does. Two `Dalthazar` gates (objects 11 and 14, `GateObject`)
  at (-22, 6) and (14, 6) lead from the bay to whirlpools at (-22,
  11) and (14.1, 11.1).
- The way to the base, opened step by step:
  - Three rafts (group 125) lie in the pocket. With them delivered at
    the port at (-2, -82), by frame 1250, the trigger at (-3.8, -71.7)
    (`Gateopen143`: `MAX RESCUE 2`, then `GATE OPEN`) opened the gate
    west.
  - West, past turrets and a destroyer, two minefields: 18 mines at x
    -85.3 to -70.9 and z -40.8 to -22.8, and 8 at x -53.7 to -45.3 and
    z -31 to -26.5. The course passed between the first's two
    clusters, about 3.4 from the nearest mine. The warp at (-95.8, -43.9)
    (`sdrTeleG1`, radius 2) took the ship, at about frame 3430, to
    (76.2, 5.2) (`TeleG1move`), by two ports.
  - The trigger at (31, -65.5) (object 21, `ModifyGateOpen`: `SEARCH`,
    `GL SET 4`, `GATE OPEN`) opened the gate east, home to the pocket.
    The one at (3.5, -66.1) (object 29, `ConditionalGateOpen`: `GL IF
    4`, then `SEARCH` and `GATE OPEN`) opened the gate north as the
    ship passed it, and the one beside it (object 20,
    `ConditionalGateClose`) shut the gate east behind it. Past the gate
    north, `Gateclose67` at (-5.8, -53.2) shut that gate too.
- The rafts' rewards, by the trigger at (-5.6, -93.2) (`LRreward`),
  each group's flags going from 0x5003 to 0x5001:
  - More than 2 delivered shows group 127: a `CrateSpeed`, which took
    the full throttle from 10000 to 12500, and two `CrateHalfHealth`s,
    3000 each, by the start.
  - More than 8 shows group 27 by the landing: armour, turret, health
    and speed crates. Six rafts from the west and two by the landing
    made eleven; the armour and health crates took the ship to 40000.
  - More than 12 shows group 22 in the pocket: turret, armour and
    health crates in a line at x -8.2, from z -77.8 to -82.4. With two
    rafts more from the east the ship had 13, delivered by frame 5340
    passing within about 5.4 of the port; sailed straight down that
    line, the crates took it to 50000. Sailed close by, but not over
    them, it took none.
- The channel north to the bay holds four `ComboTurret`s (15000 health
  each) at (-4.2, -24), (-4, -32.2), (-12.1, -20) and (4.1, -20.2),
  each throwing four jets of flame. Their floats from +0xe0 hold 8, 20
  and 16; each began firing with the ship about 20 off *(inferred)*.
  A `CrateHealth` at (-4.2, -18.5) lies at the channel's head.
- The game stopped four times in the channel, at frames 5292, 6369,
  5916 and 6470 of their runs, reading 0x8 at 0x45e80e, with two
  turrets' flames in sight *(inferred)*. The
  Direct3D path keeps four lists of things to draw, at 0x6e28f0 and
  every 0x103c70 on, each with a count at +0x103c54 and its last
  entry's address at +0x103c5c; the entries, 0x2c each, start at
  +0xf9060, with room for 1000. A new entry is added whenever the
  texture or kind changes (0x45e700), with no check on the count
  (0x45e880 to 0x45e8b3), while the code that adds the triangles
  adds none once there are 1000 (0x45e986). The 1001st entry is
  written over the list's own words at +0x103c40: in frame 6369 the
  fourth list's count became 0xa7361, and its last entry's address
  one held in that entry, by the fault 0, which the next entry's
  check read. In the frame before,
  that list reached 995 entries, 915 of them two triangles each, one
  flame each *(inferred)*. With one turret's flames in sight it held
  about 550 to 600 entries; with the camera turned from them, under
  100.
- How many flames there are follows the frame rate. A turret's update
  starts its flames by name (`Combo_Flame_Fire`, 0x4090cc), and the
  effect maker (0x435700) adds one at that call by chance, with an end
  in the game's clock, now plus a life (+0x14). The clock, 0xbb4188, is
  milliseconds: each frame adds the time since the last, by
  `GetTickCount`, up to 100 (0x4254cb), or a fixed 33 where bit 0x40 of
  0xbb4180 is set (0x4254b0). So the flames alive at once are about the
  flames started a frame times the frames in a flame's life: a PC
  drawing as many frames a second as the run did would run over the
  list too, and a slower one would hold fewer *(inferred)*.
- The camera stays behind the bow, so the turrets were passed astern
  (`-sail-back`, below): the ship ran Down to full astern, -7143, at
  (-6, -52) and backed up the channel at about 0.064 a frame, then,
  between the first two turrets, turned round by the west at about z
  -27 and went on ahead. Astern, Left and Right turn the bow the other
  way. It lost
  about 12000 on the way, and the health crate filled it again.
- The base hides, by the trigger at (-9.6, 9.9) (`Peekaboo1`), whose
  `DAMAGE` steps hold 75, 50 and 15: shares of the base's health left
  *(inferred)*, by where it hid:
  - At 22000 its flags went from 0x1001 to 0x1023, and `Recharger`
    (object 27, group 70, 15000 health) at (-10.7, 5.4) was shown; the
    base took no hits while it was hidden.
  - With that sunk the base was shown, and at 14000 hidden again,
    with the second `Recharger` (object 28, group 71) at (2.6, 5.9).
  - With that sunk, by frame 9100, the base was shown with its two
    `MimicTurret`s (group 3) and an `EnemyDock` and `EnemyShipyard`
    (group 900), at (-30, -6) and (22, -6); the two `Battleship1`s
    (group 112) were shown by 9650, the base then at 2500.
- The ship fought from the bay's north shore, to and fro along z 1.5
  between x -11 and 2, the base about 7 off the beam. The bay's three
  `Destroyer1`s and three PT boats came at it; within 3 of the
  destroyers it lost up to about 3000 every 10 frames. It was sunk
  three times, at about frames 7100, 8590 and 9390, coming back each
  time where it sank with 30000; a fourth time, at about 10090 with no
  lives left, no frame came after 10181 in 20 minutes of running, the
  steering still held, a lost game *(guessed)*.
- The base fell by frame 9690, and both `Dalthazar` gates' open flags
  were set that frame. The ship sailed through the east gate and
  stopped in its whirlpool at (13.6, 8.3) by frame 9850.
- The steering was let go at 9830, and the results were up by 10101:
  "SUCCESSFUL MISSION", time 5:07, ships 21, air units 0, turrets 2,
  structures 0, life rafts "13 out of 19".
- The game-files test's `arcade16` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's seventeenth mission

"Blackout" (`msn16-00`, objective "Knock out all of the enemy's radar
stations.") was played to its exit on the run command, from the main
menu with the save the sixteenth left. What follows was seen in those
runs ([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are (x, z).

- The ship (object 0) starts at (-79.6, -5.5) with 30000 health and
  three lives, the lives back after the sixteenth used them all. A
  line of five `Dalthazar` gates (objects 18, 21, 24, 27 and 30, group
  10, `GateObject`) at x -6, from z 30 to -34, shuts the west off from
  the east, and `Gate1` at (70, 6) (object 74, group 900, `TomTest`)
  the east from the whirlpool at (81.1, 6.1).
- The six `EnemyRadar`s, 5000 health each, stand in the second table,
  each on an islet with a turret beside it:
  - West, group 10: objects 4 at (-21.2, -9), 5 at (-38.2, 3.3) and 6
    at (-22.6, 9.2), each with a `PopUpTurret` (4000). Their byte +0xd4
    holds `ANYMSN`'s 0x4 (0x5).
  - East, group 143: objects 19 at (9.3, -5.5), 17 at (9.8, 9.2) and
    18 at (26, 2.5), each with a `MimicTurret` (8000). Their +0xd4
    holds 0x1.
- The gates' script (`GateObject`) opens each gate when `ANYMSN` finds
  none left: with the third west radar gone the five gates' open flag
  (0x8000000) was set, at frame 2760. `TomTest`, the exit gate's,
  opens it with group 143 dead (`GRPDEAD 143`): at frame 5670, with
  the last east radar.
- Three boxes just east of the gates, at (5, 14.5), (5.6, -18.4) and
  (5.2, -1.6) (objects 69 to 71, `showgroup187`), show group 187:
  99 mines along the line of gates, and seven crates west of it, rapid
  fire, health, speed and extra lives. The ship set the middle one
  off at frame 3630, 7.4 short of it, and its flags went from
  0x5003 to 0x5001. With the ship already through, the mines did
  nothing in these runs.
- The way:
  - Sailed straight east from the start, the ship ran into the
    `EnemyDock` at (-58, -5.3) and stopped at (-61.7, -5.4), Up held,
    from frame 1200 to the run's end. South of it, along z -10.5, it
    went past, losing 6400 between frames 1100 and 1200, from the
    dock *(inferred)*.
  - Each radar was circled, about 4 to 6 off, the guns firing every
    way: radar 5 fell by frame 1500, radar 4 by 2100. Radar 6 lies
    just south of the `EnemyShipyard` at (-22, 14): circled, the ship
    lost about 3000 every 100 frames north of the radar, and in one
    run ran aground at (-25.6, 13) for good. Passed to and fro on its
    south side, between z -0.5 and 5, it fell by 2800, the ship at
    1600.
  - On the way to the gate at (-6, -2), the `CrateSpeed` at (-14.6,
    -2.3), there from the start, took the full throttle from 10000 to
    12500.
  - Through that gate and east, each east radar circled in
    turn: 19 by frame 4000, 17 by 4900, 18 by 5700. The mimic turrets
    fell soon after their radars, the last by 6400. There the ship
    lost up to 13500 in 100 frames.
  - It was sunk three times, at about frames 3800 at (9.1, 0.1), 4700
    at (14.9, 8.1) and 5700 at (30.7, 4.1), coming back each time where
    it sank with 30000.
- From radar 18 the ship went east, south of the dock at (42, 6),
  through the open gate at frame 6700, with 7200 health, and stopped
  in the whirlpool at (78.2, 5.9) by frame 6780.
- The steering was let go at 6790, and the results were up by 7001:
  "SUCCESSFUL MISSION", time 3:21, ships 2, air units 0, turrets 6,
  structures 7, life rafts "0 out of 16". By the run's end the six
  radars, three pop-up and three mimic turrets and the shipyard at (22,
  2), beside radar 18, were gone, and the docks were left with 4500
  and 7500 of 20000: the turrets are those six, and the structures the
  radars and the shipyard *(inferred)*.
- The game-files test's `arcade17` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's eighteenth mission

"Playing with Fire" (`msn17-00`, objective "Destroy the enemy prison.",
hint "Beware of icebergs and subs!") was played to its exit on the run
command, from the main menu with the save the seventeenth left. What
follows was seen in those runs ([UNCONFIRMED.md](../UNCONFIRMED.md)).
A video of the original game played through this mission, given to the
project, showed two things the win took from it: a ship kept in hand by
taking the second down the west column without stopping, and the
prison fought from the water near the east pocket's health crate. The
places are (x, z).

- The ship (object 0) starts at (94, 103.6) with 30000 health and four
  ships, and the mission has no extra-life crate. Full health is
  50000: a `CrateHealth` fills to it and a `CrateHalfHealth` adds 3000.
  A crate is taken only within about 1 of it. A ship sunk comes back
  where it sank, with 30000, and is not hurt for about 300 frames;
  in those frames it takes no `CrateInvincible`.
- Icebergs: touching one costs 1000 health a frame and stops the ship
  about 5.1 between centres, though a moving one was passed 3.4 off
  its side unhurt. Several move on waypoints, set off by `TriggerHelp`
  boxes or looping (`Wptloop`), and the same frames in every run.
- The first ship goes round the north of the map (frames 1670 to
  11500) and is sunk at about (-62.6, -10) by the nest of five turrets
  between (-79.2, 4.9) and (-56.1, -15.6). The second comes back there
  and takes the `CrateHealth` s119 at (-37.4, -27.2), with iceberg 68
  passed down x -41.8 and iceberg 46 overtaken at z -32.8.
- The west column, x -100 to -89 from z -32 south:
  - `CrateHalfHealth` s98 (-94.2, -32.1) at its top takes the ship to
    33900. The box at (-93.79, -42.21) sets iceberg 64 off down the
    column, about 0.03 a frame; stopped at (-93.8, -39.8) for 460
    frames, the ship follows it at a distance.
  - The three `ArcticTurret`s beside the column, s82 (-88, -49), s81
    (-100, -56) and s83 (-87.4, -61), 16000 each, reach more than 8.5.
    Stopped beside each to fight it, the ship was sunk; sailed straight
    down x -93.6, it left the column at z -68 with 18600. Turbo from
    the `CrateTurbo` there ran it into iceberg 64.
  - Round the bottom row, the `EnemyRadar` s32 (-70.6, -104.5) falls
    to the guns going past, and `Gate1` (objects 52 and 53, `OpenGate_161`)
    opens: its flags gain 0x8000000. Its gap is at x -63.6.
- The second ship is sunk at (-45.7, -59) at frame 15500 by the
  `Battleship1`s o80 and o81 (16000, `WptloopChase`), which come west
  along z -58 and chase it west. The third comes back there at 15600
  and goes on east:
  - It takes the `CrateTurbo` s124 at (-25.6, -58), 0.2 a frame for
    about 310 frames, and the `CrateInvincible` s155 at (10.2, -58),
    which spared it from about 15930 to 16250.
  - The `ArcticTurret`s round (30 to 41, -18 to -29) then took it to
    4800 before the `CrateHealth` s156 (37.2, -0.8) filled it, at
    about 16650.
  - In the 4-wide channel east along z -3 to 0, the box at (43.42,
    -2.0) (o83) wakes four `Destroyer1`s (12000) from about (94, -2),
    with four `ArcticTurret`s on the banks. Kept to z 3 through them,
    the ship went from 41500 at 16900 to 19100 at 17200.
- The only way on to the prison is east to x 98 to 106, south, and
  west along z -24 to -34; land fills x 38 to 96 between z -8 and -22.
  Iceberg o50 loops along z -28.7 between x 60 and 84, then north-east
  over the north bank to (90, -23.4) and back, about frames 17480 to
  18300. The ship passed it on the south bank from x 103 (with the
  `CrateHalfHealth` s101) to 84 and crossed north at x 80 to 77
  behind it. The `ArcticTurret` s34 (104, -23.9) hit a ship held at
  (102, -18) for 3000 every 100 frames.
- Into the prison's basin the only way is the column x 52 to 55 from
  z -40 to -80, with six `RegularTurret`s (4500) on its edges at x 48.1
  and 59.9: along x 51.9 the west ones fell, but the third ship, come
  with 12700, was sunk at (51.8, -70.6) at 18500. The fourth comes
  back there at 18700.
- The basin:
  - Six `Destroyer1`s patrol it in two threes, one looping (45, -95)
    to (59, -82) every 570 frames and the other (60, -87) to (72, -75)
    every 500. A destroyer that finds the ship stops and fires (its
    flags gain 0x100000): about 4300 every 20 frames from 5 ahead.
  - The `Prison` (first-table object 5, 10000, flags 0x4800001) stands
    on land at (61.8, -95). The run's `-aim-ships` passes over flags
    0x800000, so the guns were fired at it by set input: W, A and D
    every 6 frames.
  - Stopped north of it, at (62.1, -88), the ship sank it by 19090, but
    the destroyers took its 30000 in about 240 frames and it was lost.
  - The east pocket, x 68 to 78 from z -88 to -102, is quieter. Stopped
    at (69.8, -94.3), the prison 8 to starboard, the ship took it to
    3500 by 19300 for about 9000 of its own. The `CrateHealth` s158
    (74.5, -97.6) there filled it, and passing west along z -89.6 it
    sank the prison at 19620.
- With the prison gone, five `LifeRaft`s (o97 to o99, o119, o120)
  come up at about (65.7, -87.1), and the gate `Dalthazar` (object 1,
  (86, -86)) opens: its flags went from 0x4804001 to 0xc804001. The
  ship took two rafts there and went east through the gate, at 19895,
  to the `Whirlpool` at (105.8, -85.5). It stopped there at (102.6,
  -85.5) by 20100, with 8000.
- The results were up by frame 20301: "SUCCESSFUL MISSION", time
  10:59, ships 5, air units 0, turrets 17, structures 4, life rafts "2
  out of 5".
- Held power-ups: air rockets (Q to choose, E to fire, 20 rounds),
  fired straight ahead 4 to 10 off the bow, and the `CrateFlame`'s
  flamethrower (100) were tried in the basin. Nothing was seen to lose
  health to either.
- The game-files test's `arcade18` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's nineteenth mission

"Bombs Away" (`msn18-00`, objective "Escort 4 or more transports to the
first exit. If unsuccessful, open the gate next to it and destroy the
enemy rocket.") was played to its exit on the run command, from the
main menu with the save the eighteenth left. It was won the second way.
What follows was seen in those runs ([UNCONFIRMED.md](../UNCONFIRMED.md)).
The places are (x, z).

- The ship, first-table object 5 here (object 0 is a patrol boat),
  starts at (-30.3, -98.2) with 30000 health and four ships. Health
  crates fill to 40000 in this mission.
- The objects' scripts name the two ways:
  - Seven `Transport0`s (objects 25 to 31, 8000 each,
    `Wptincrementglobal.gle`) start round the ship and sail north up
    its column from about frame 900, about 0.06 a frame. The
    `Dalthazar` o37 at (94, 2), beside the whirlpool o48 at (106.5,
    -1.5), runs `GateRescue4transports.gle`: that whirlpool is the
    first exit.
  - The other `Dalthazar`, o40 at (78, -6), runs `OpenGate_377.gle`,
    and the `GateTower` s66 (84.7, -4.7, 35000) stands beside it.
    `Gate1` o22 (62, -58) runs `OpenGate_431andshow217.gle`, and the
    `ZeppelinRocket` s88 (59.9, -38.9, 50000) stands north of it on an
    island ringed by six `RegularTurret`s. The whirlpool o32 (60.2,
    -80.7) lies beyond Gate1. That ids 377 and 431 are the tower and
    the rocket is *(inferred)*: their groups, 186 and 212, lie where
    those ids would. Each gate did open when its object fell.
- Left alone, the transports were all sunk by about frame 2900, by the
  four `RegularTurret`s along the column, s0 (-35.9, -79.9), s1 (-35.9,
  -66.5), s2 (-24.7, -66.1) and s3 (-24.9, -78.8), and the bombers.
  Nothing opened when they were gone.
- By the map's tiles, the only water into the rocket's ground (x 44 to
  80, z -50 to 20) is the end of the east channel, x 72 to 84, which
  Dalthazar o40 closes. The way there from the start runs about 415:
  up the column, through the basin, north to z 26, east along z 34, up
  the channel at x 52 to 56, round the top at z 94 and down the east
  channel.
- Fighting the way there:
  - The ship makes about 0.09 a frame, 0.11 once it has the speed
    crate s64 (-32.2, -92.9) at the column's foot (throttle 12500).
  - The column's turrets are 5 to 6 off its middle, short of where
    broadsides fall. Sailed down the middle, the ship was sunk just past
    the basin; sailed in turns along x -32.6 and -27.4, each turret 8 off
    its side by turns, it kept 20900 to the basin's top.
  - Bombers 10 and 11 follow the ship from the basin and bomb it along
    z 34. They are air units and the guns don't aim at them. The air
    rockets (from the crate s18 in the column) fired blind, every 20
    or 40 frames, hit one bomber once and spared the ship nothing.
  - In the north channel the three `RangingTurret`s s77 to s79 (8000)
    stand at x 59 to 60. Down the middle the ship went from 14500 to
    sunk; along x 51.6, with them 8 off the starboard side, it lost
    about 10000, having filled to 40000 at the `CrateHealth` s23 (62.1,
    57) first.
- The gate tower and the rocket:
  - Stopped 6 to 8 from the tower, the ship fired but the tower lost
    nothing; stopped beside it at (81.8, -3.2), the guns took it from
    35000 to 0 between frames 4700 and 4900. Dalthazar o40's flags then
    went from 0x4804001 to 0xc804001, and the ship went through.
    Nothing hurt the ship while it waited by the gate.
  - Stopped at (65.9, -38.3), 6 east of the rocket, the guns took it
    from 50000 to 0 by frame 5440, while its turrets sank the ship at
    5450. Gate1's flags went from 0x4804001 to 0xc804001. The second
    ship came back there at 5510 with 30000.
  - It went through Gate1's gap at x 62 and down the column to the
    whirlpool, untouched, by frame 5900.
- Once in the whirlpool, the save marked the mission won and the next
  one open, and the results were up by frame 6201: "SUCCESSFUL
  MISSION", time 2:55, ships 7, air units 0, turrets 12, structures 1,
  life rafts "0 out of 14".
- When the mission is won the game waits, drawing nothing, until no
  key is held: a loop calls the input read (0x446fd0) while the test
  of the bindings (0x446e20) holds (callers 0x41095b, 0x41195d,
  0x416ccc, 0x41a67b, 0x41b916). The run command lets its course and
  aim keys go by frames, so a key it held then stayed held and the run
  drew no more frames. That happened while the course still steered
  for a place in the whirlpool's middle it never reached, so the
  course ends short of the whirlpool and the aim before it.
- The game-files test's `arcade19` step plays it
  ([TESTING.md](../TESTING.md)).

### Arcade's twentieth mission

"THE MOTHER LODE" (`msn19-00`, objective "Locate and destroy all enemy
docks and shipyard. Good Luck!") was played to its results on the run
command, from the main menu with the save the nineteenth left. It is
the last numbered mission ("XX." in `BS_Text.mgText`): winning it marked
it won in the officer's file and opened none after it, though
`Maps.mgf` holds maps to `msn29-00` and the text names missions 21 to
29 after people ("Mission 21: John P. #1"). What follows was seen in
those runs ([UNCONFIRMED.md](../UNCONFIRMED.md)). The places are (x,
z).

- The ship, first-table object 24, starts at (-79.9, -1.3) with 30000
  health and three ships to come. Its full throttle (+0x19c) is 10000,
  15000 from the `CrateSpeed` by the north area's landing.
- The win: `GameOverMsn1.gle`, on object 55, runs `ANYMSN`, then
  `MOVE` and `VICTORY`. The objects whose +0xd4 has 0x4, the mark
  `ANYMSN` reads *(inferred)*, are the five far targets: `EnemyDock`s
  o8 (-106, -46) and o54 (-30, 62), `EnemyShipyard`s o22 (-110, 74)
  and o53 (82, 74), and the `EnemySubpen` o23 (114, -34). When the last
  fell the ship was moved to (12.6, 49.4) in that frame and
  "CONGRATULATIONS! YOU WIN!" shown.
- The main area's eleven `EnemyDock`s, o99 to o109, are group 3000,
  20000 each, all reached by water from the start.
  `Gateopen3000.gle` (`GRPDEAD 3000`) is on the gates o42 (-34, -46)
  and o45 (6, -54) into the basin south of them, and both opened
  (flags 0x4804001 to 0xc804001) once the last dock fell.
- In the basin five `GateTower`s, s120 to s124 (35000), ids 846 to
  850, stand about 6 beside five `Gate1`s, each with an
  `OpenGate_<id>.gle` (`IDALIVE`). Each gate opened when the tower by
  it fell: s120 o38 (-50, -74), s121 o32 (-34, -78), s124 o29 (-10,
  -78), s123 o26 (6, -78), s122 o35 (22, -74). The ship got through
  each only at the gate's own x; 1.6 off, it stuck.
- Beyond each gate is a pad, `sdrTeleG<n>` (`ENCOUNTER`, `GL SET`),
  and in a far area its landing, `sdrTeleG<n>move` (`GL IF`, `MOVE`,
  `GL CLR`). The ship was moved there keeping its speed and heading,
  about 5 short of the pad's middle. Each far area has a return pad to
  the column at (-14.3, -52 to -45), north of the basin:

  | Gate | Pad | Landing | Target | Return pad |
  | --- | --- | --- | --- | --- |
  | o38 | G9 (-50, -84.6) | (-60, 50.5) | dock o8 | G10 (-88, -53) |
  | o29 | G5 (-12.5, -88.8) | (82.2, 116.8) | shipyard o53 | G6 (76.3, 85.5) |
  | o26 | G3 (6.2, -88) | (114, 56.1) | sub pen o23 | G4 (113.6, -77.2) |
  | o32 | G7 (-32.3, -88.5) | (-115.8, 116.1) | shipyard o22 | G8 (-112.3, 54.9) |
  | o35 | G1 (20.4, -86.3) | (-55.8, 115.3) | dock o54 | G2 (-10.2, 30.7) |

  A return pad moved the ship from about 7 off, so the course kept
  wide of G8 on its way in.
- The far areas:
  - The west one (dock o8) holds a `Battleship3`, two carriers, PT
    boats and planes.
  - The north-east one (shipyard o53) is ringed by turrets, two of
    them ranging turrets at (60, 100 to 107), with two `Battleship3`s
    and three destroyers. Three `CrateInvincible`s lie down its west
    side, about 200 frames apart at full speed; the only water to its
    return pad is round its east side.
  - The east strip (sub pen o23) has no turrets: a destroyer, three
    submarines and a `Battleship0` flagged 0x21, not 3 as the enemies
    are.
  - The north-west one (shipyard o22) has four ranging turrets at x
    -108.6, two flame turrets and pop-up turrets along its only way
    in, round the top.
  - The north one (dock o54) is lined with about 25 turrets and six
    `CrateTurbo`s.
- How the guns were brought to bear:
  - Broadsides leave about 20 degrees ahead of square, by the
    velocity of the shells in their table at 0xbf2ce8 (+0xc4), and a
    target fell fastest about 7.6 off at 55 to 80 degrees off the
    bow; at 89 to 100 it lost little or nothing. The run's `-aim-docks` lanes
    follow that.
  - Stopped dead, the ship can't turn, and it stopped with its
    heading 20 degrees either way of the course into it, so each
    hold was given a straight run-in of three places.
  - A ship within about 5 of a dock stuck there for good, even after
    the dock fell: dock 103 was shot from 6.5 off its bow, then the
    ship backed out.
  - `CrateTurbo` held the throttle at 23000 to 25000 for 720 frames,
    whatever Down did, then dropped it to -8571. A hold reached in a
    turbo ran on past its place.
- On the route played the main docks were all down by frame 9200, the
  towers by 13400, and the far targets fell at about frames 15200
  (dock 8), 17000 (shipyard 53), 19800 (the sub pen), 22600 (shipyard
  22) and 25760 (dock 54). The ship was sunk at dock 8, on the way
  into the north-west area and by dock 54, and came back each time
  where it was, with 30000 health and the throttle at 0.
- The results were up by frame 26101: "SUCCESSFUL MISSION", time
  13:54, ships 67, air units 0, turrets 53, structures 22, life rafts
  "4 out of 14".
- As in the nineteenth, the game drew nothing after the win while a
  key was held: a run whose course still steered for a place when the
  last dock fell stopped there for good. The course ends at a place
  reached 26 frames before.
- The game-files test's `arcade20` step plays it
  ([TESTING.md](../TESTING.md)).

### Missions past the twentieth

The disc has maps for ten more missions than the game plays, and none
of them can be reached: winning the twentieth ends Arcade.

- Which missions an officer may play, and in what order, is a script,
  `missionflow.gle` in `ai.mgf` ([gle.md](../formats/gle.md)). For each
  mission from 0 to 29 it has a `MISSION n` node, then `MSN DONE n` and
  `MSN GOOD n`, which go on to the next mission or end the run of the
  script. Missions are numbered from 0 here, so 19 is "XX.". After
  mission 19's `MSN GOOD` it goes to `WIN`, and no node
  leads to the nodes of missions 20 to 29, which end in a second `WIN`.
  That `MSN DONE` asks whether the officer has played the mission and
  `MSN GOOD` whether they won it is *(inferred)*, from their names and
  from mission select offering one mission more after each win.
- The maps are `msn20-00` to `msn29-00` in `Maps.mgf`. The game's text
  (`BS_Text.mgText`) names them "Mission 21: John P. #1", "Mission 22:
  John P. #2", "Mission 23: John P. #3", "Mission 24: Tim G. #1",
  "Mission 25: Tim G. #2", "Mission 26: Jim H. #5", "Mission 27: Jim H.
  #6", and "Mission 28: Holder" to "Mission 30: Holder", where the
  twenty played are "I." to "XX.". Their objectives (`msn20.mgText` to
  `msn29.mgText`) are all "This is the mission objective.", and
  `msn24.mgText` goes on with a long joke text ("This is only a
  test..."). `Data.mgf` has no `TDmsn20-00.ini` or later, the settings
  each of the twenty has. The last three maps are 144 bytes, empty. So
  these look like test maps left by the designers *(inferred)*. The
  first three use scripts named `msn08-00-Gate-AS1`, `msn08-01-Gate-SP1`,
  `msn08-02-Gate-B` and the like, so they may be drafts of a mission
  in three parts *(guessed)*.
- The program picks the flow where it reads one for an officer
  (0x437414 and 0x4377b8): `missionflowCheat.gle` instead while the word at 0x4986c0
  isn't 0. That script has `MISSION 0` to `MISSION 19` one after
  another with no checks, then `WIN`, so every one of the twenty is
  open. Its nodes for missions 20 to 29 are cut off the same way.
- Mission select (0x415f10, its screen `FEUL_MissionSelect.fem`) turns
  the word on and off. Its control 0x10020 is a hidden band across the
  top, (0, 0) to (639, 102), described in the file as "DON'T
  DELETE/MODIFY". When that control is clicked, the screen checks that
  Ctrl, Alt and Shift are all down (GetKeyState of 0x11, 0x12 and 0x10,
  from 0x41600d). It also checks that the click was a double click: the
  menu code sets bit 0x1000000 of a control's flags for a
  WM_LBUTTONDBLCLK and clears it for a single click (0x4448e5, by
  0x444e30). Then it flips 0x4986c0 (0x416067) and loads the officer's
  flow again (0x437610).
- Played in the interpreter from a new officer, two clicks 4 frames
  apart at (320, 50) with the three keys held set the word to 1 at
  frame 627, and mission select then listed "I." to "XX. THE MOTHER
  LODE". One click alone did nothing. Nothing else writes the word, so
  it stays set until the band is double-clicked again or the program
  ends; it isn't in the officer's file.
- The game-files test's `arcadeall` step plays it
  ([TESTING.md](../TESTING.md)).

### What the missions' runs left, answered

The questions the runs above left were taken to the code, the maps
and the runs' object dumps; the rules found are in
[arcade-play.md](arcade-play.md), and what they say of each mission is
here.

- **Third:** six air units for three zeppelins because each zeppelin,
  class 6 and downed by an air rocket, is counted twice.
- **Fourth:** `CrateInvincible` acts at once and lasts 10 s of game
  clock: a run of the recorded route, read every 10 frames, had its bit
  set from frame 3610 to 3900, 300 frames at 33 ms. The health held to
  3990 only because nothing hit the ship after. The eight ships were
  PT boats 33 and 31 and the `Destroyer2` 26 in the western channel, by
  frame 2120, and PT boats 4, 5, 42, 6 and 39 in the radar's basin, at
  4020 to 4160; structures 1 is the `EnemyRadar`, at 4130.
- **Fifth:** `Timer90secs`, the map's own script, starts a 90 s
  countdown (`GTIME 90000`), and `GTLESS 1000` answers 1 with under 1 s
  of it left, when `TimeGatelimit1` shuts the gate. The results' time
  is the whole clock from the mission's start, which takes in the sail
  from the gate to the whirlpool and what came before the countdown, so
  1:34 is no fault. Its `CrateHalfHealth`s add 3000; they take nothing.
  The two battleships, shown when the gate shuts, run `StickWptFire`:
  each sails its own square of four waypoints north of the gate, about
  10 by 12 (group 25 round (14 to 24, 50 to 62), group 26 round (28 to
  37, 49 to 62)), and fires its guns and missiles (`Missile.npf`, range
  15) at an enemy within its search radius, 25.
- **Sixth:** no key brings the sub up: the keys file's "Sub Surface"
  names nothing the program has, so the sub stays at the shallow depth
  and its air only falls. The crate the battleship passed by was a
  `CrateSubCall`, refused while it held a sub. Map mines pass a sub
  under water by.
- **Seventh:** shells aren't aimed; each flies 8 from its mount along
  ±70° off the heading, so a tower beside the ship is hit only where
  those fixed lines cross it, from about 1 to 4.5 ahead out to about
  8.1 off, worked from the code's numbers *(inferred)*. A sub under
  water is hit only by torpedoes and depth charges, or by bombs if it is
  the player's. In the basin the attackers are aircraft, which aim at
  where the ship is and drop bombs straight down, so a ship held still
  takes all of them *(inferred)*.
- **Eighth:** most likely health crates that sunk enemies dropped,
  which fill to the most, 40000 with the armour, and lie in the first
  table, where the run didn't look *(inferred)*. `CrateArmor` raises the
  most by 10000 for the rest of the mission.
- **Ninth:** a comeback's place is tested for icebergs and ground but
  not gates, so the ship can come back in a gate's gap; each frame the
  gate sends it back and zeroes its speed. Nothing in the keys ties
  turning to the throttle; that the turned box kept striking the gate is
  *(inferred)*. The half-health crate added 3000, as it should. Byte
  +0xd4's bit 0x4 is the map's kind 5 flag 0x8, a mission target: set
  on `Msn08-00`'s `EnemyBase`, `msn09-00`'s four oil rigs and
  `msn13-00`'s four `Recharger`s.
- **Tenth:** when the sub's air runs out the battleship comes back
  where the sub is. With the sub against the shut gate, it overlapped
  the gate, and the gate sent it back to where it had been left
  *(inferred)*. The crate 0.23 from its middle was 1.1 or more from all
  four of the points that take crates, until it moved. Group 2000 is the
  three `CrateSubCall`s at (54.1, -79.4), (54.4, -83.9) and (50.6,
  -79.1), beside `TempGate3`. The sub is held off ground like any ship,
  and by the same level: [[+0xcc]+4] read -0.05 for `Submarine0` as for
  `Battleship0` and every other ship in a run's memory, cut to 0 for
  the test (0x424008). So under water or not it goes only where the
  battleship could, and the pocket's shallows are ground to both.
- **Eleventh:** a raft is taken by colliding, about 1.0 from the
  battleship's centre line *(inferred)*, which fits the 1.06 missed.
  The turbo doubles the top speed and sets the throttle to it every
  frame, so Down held takes only one step, 2000, off: 18000.
- **Twelfth:** a sub's torpedoes never hit statics, the towers among
  them. The iceberg (`allships`) goes back and forth between two
  waypoints, (-56.2, 116.3) and (-66.8, 116.8), and stops for an enemy
  within 8. A dolphin's top speed (kind 12's sixth number) is 7000, the
  iceberg's 200. The tower 4.0 ahead fell to the front guns' lines,
  4.39 and 3.80 ahead at 7.6 off *(inferred)*. The 3000 lost coming
  back from the sub is the sub's own torpedo: in a run of the recorded
  route the sub fired one at frame 4164 (owner the sub, entry 42, under
  water at -0.4), its air ran out at 4166, and in that frame the
  battleship took the sub's 27462 (0x4027d6) and then lost 3000 in the
  damage routine (0x427ce3), the torpedo's damage, shot in hand. Why the
  side check (0x432120) let it through isn't traced: taking the sub away
  (0x4270e0) clears only its live bit. That the second time, at 7480,
  was the same is *(inferred)*.
- **Thirteenth:** its two `Destroyer2`s carry their own mine weapon,
  range 50, every 700 ms, 5000 a mine. `SEC FIRE` drops one where the
  destroyer is while it has fewer than 32 out; each lasts 60 s. The one
  ship sunk is the `Destroyer2` object 54 or a `Destroyer1` made during
  play, both gone in the dumps; a run of the recorded route, the
  counter read every 10 frames, settled it: object 54, at frame 14300,
  at (-45, -96.1). Its five turrets fell at 8770 to 14600.
- **Fourteenth:** the air rockets come only from a `CrateAirRockets`;
  the one at (21.96, 49.96) was taken, and group 24's three near the
  start may have been. A rocket bursts about 3.8 ahead and hurts a flyer
  whose middle is within its half-length plus 1: 10.1 for the
  `GiantZepplin`, so 14 away at 18° is at the edge *(inferred)*. Its
  one air unit is that zeppelin, class 8, counted once; eight turrets
  were seen sunk. The five ships, by the counter in a run of the
  recorded route: PT boats 87 and 98 from the north-east pocket (frames
  1920, 2200), a `Destroyer1`, 89, at (14.8, -46) (3410), and the
  `Destroyer3`s 91 and 80 by (-18, -52) (6530, 6570), all made during
  play.
- **Fifteenth:** the 5000s are the mines of the `Destroyer2` object
  87, laid in its track for the ship 27 behind; a 10000 is two in one
  frame *(inferred)*. The napalm is side 3, which both sides' shots
  hurt, so any shot sets it off. Nineteen rafts: seven `LifeRaft`s and
  two for each of six transports. Nine ships, by the counter in a run
  of the recorded route: the six `Transport1`s (39, 38, 41, 42, 18 and
  17, at frames 1450 to 5910), the PT boat 97 at (-77.2, -24.8), and
  at the napalm the `Destroyer2` 87 and a `Destroyer1`, 63 (4110,
  4270).
- **Sixteenth:** no structures because the base and both rechargers
  are statics of class 25, never counted, and the docks and shipyard,
  which would be, were never sunk. The turrets were two
  `RegularTurret`s. The 21 ships, by the counter in a run of the
  recorded route: 17 PT boats and four `Destroyer1`s (75, 79, 76 and
  35), all but the first, at frame 2310, sunk between 6490 and 9610
  round the base's water, (-16 to 2, -5 to 1), most of them made during
  play, their entries used again.
- **Seventeenth:** the 99 mines (group 187, template 101, no script)
  stand in a line from z -36.4 to 33.4 at x -9.25 to -0.75, along the
  line of gates, and the seven crates shown with them all lie west of
  it: once the ship is through and east, they keep it from going back
  to those crates, by where they are *(inferred)*.
- **Eighteenth:** the air rockets hurt only flyers, and there were
  none; the flames reach 5, and the prison was 8 off. No script in the
  mission tests the rafts (none of its fourteen scripts has `MAX
  RESCUE`), so the three left behind cost only the score: each raft
  delivered adds `RescueValue`, 5000, to it (0x4036c0, from the tweaks'
  `[rescue]`; one every `RescueRate`, 250 ms), as the fifth mission's
  45000 for nine rafts shows.
- **Nineteenth:** the transports are unarmed and only follow their
  waypoints (`Wptincrementglobal`): four along group 169, three along
  131, the same long way round the ship took, to the whirlpool, where
  `HIDEME` takes them away. At each waypoint, once, a transport within
  20 of the `Dalthazar` object 37 adds one to global counter 0 (`GET
  SHIP 357`, `INMYSEARCH`, `GC INC`); that Dalthazar's
  `GateRescue4transports` opens at four. The air rockets fly straight
  ahead, so only bombers ahead of the bow can be hit.
- **Twentieth:** the 22 structures, seen in the dumps of the won run:
  13 `EnemyDock`s, both `EnemyShipyard`s, the `EnemySubpen`, the five
  `GateTower`s (class 28 statics) and the north's `EnemyAirbase`
  (class 9, group 1000). The same dumps count its 53 turrets. `MOVE`
  takes a group, and moves it so that its first object lands on the
  unit ([scripts.md](scripts.md)).

### Network play

The game plays Classic over TCP/IP through DirectPlay, Reluva's
stand-in for it ([dplay.md](../../../common/x86/dplay.md)). So far
two copies host and join a session, start a game and play it to a win.

- The program makes DirectPlay and its lobby by `CoCreateInstance`:
  `IDirectPlay4A` of the DirectPlay class (0x436ef4) and
  `IDirectPlayLobby3A` of the lobby's (0x4365a2 and 0x436f65), their
  identifiers at 0x473690 to 0x473700. On the multiplayer screen
  (`FECL_MultiConnect.fem`), HOST TCP/IP and JOIN TCP/IP do nothing
  without them.
- **Hosting:** HOST TCP/IP, then the officer's name and OK. The program
  asks the lobby for its connection settings, makes a TCP/IP address
  and passes it to `InitializeConnection`. Then it opens a session of
  up to four players, flags 0x2044, under the officer's name, and makes
  its player. The setup screen (`FECL_MultiSetup.fem`) follows.
- **Joining:** JOIN TCP/IP, the officer's name, then the TCP/IP screen.
  Its ADD asks for a nickname and an IP or domain, each ended with
  Return, and keeps them in `TCPIPAddresses.add` in the save folder.
  With the entry selected, OK looks for sessions (a synchronous
  `EnumSessions`), joins the one found and makes a player.
- **The address typed:** OK makes a DirectPlay address of TCP/IP and
  the entry's IP or domain (the lobby's `CreateAddress`, 0x43673b) and
  passes it to `InitializeConnection` (0x436799). Traced as the
  stand-in took it: its total size (0x5a), the service provider, then
  `DPAID_INet` with the text typed and its closing zero (`localhost`).
  The stand-in asks for sessions at that host too
  ([dplay.md](../../../common/x86/dplay.md)), so a host beyond the
  local network is joined by its address or name typed there.
- **In the launcher:** the game played from the launcher offers TCP/IP
  over the machine's network, and answers the network at each slice
  of the interpreter and while the program waits. Seen between two
  launcher copies on one machine, each on a display of its own: one
  hosted, the other joined it by its TCP/IP screen (`localhost`), and
  both setup screens listed both officers; the host started a game for
  two, both placed their fleets, two shots each way showed on both
  copies' grids, and a chat line ("join: hi") on both screens.
- **Messages:** each game message starts with a word for its type, and
  goes guaranteed to everyone (0x4361f0). A received one goes from the
  wrapper round `Receive` (0x436410), by its caller (0x436190): system
  messages to 0x4360c0, the others to the screen's handler, the
  pointer at 0xb37b24. The setup screen's handler is 0x410d10 (set at
  0x435e8e), which switches on the type through a table at 0x4111f8.
- **The setup screen's players:** four slots of 0xdc4 bytes from
  0xc70060. A slot holds its flags at +0 (0x40 open, 0x80 closed), its
  grid's size at +4, the officer's name at +0x860 and the DirectPlay
  player's id at +0x88c. When a player is made or goes, the handler
  (0x410d3c, for types 1, 3 and 4) lists the players (0x411380), and
  for each one not yet in a slot (0x411260) takes a slot and copies the
  name into it. The host then sends each slot whole as a message of
  type 0x39: 3,528 bytes with the type (0x41133b). After the slot it
  sends type 0x32 (four bytes from 0xc6feac) and 0x30 (four bytes from
  0xc7005c). A joiner fills its slots from those messages, not from
  its own list.
- The session's description carries the setup in its `dwUser2`
  (0x417e30 reads it): bits 0 to 3 two settings, bits 4 to 10 a third,
  then two bits of grid size and two of state for each slot, from bit
  11. With the host alone it was 0xa3b2a281, and 0xa3b6e281 once one
  had joined: the first two slots' state went from 1 to 3. That 1 is
  an open slot is read from the code; that 3 is a taken one is
  *(inferred)*, from the change.
- Played in the interpreter between two runs on one machine, with
  `-net` and `-fixed-clock 400000`: the host's session was found and
  joined, and the joiner's setup screen listed "host" and "join". Until
  DirectPlay could send a message as large as a slot, the joiner's
  screen showed the two slots taken but no names: `Send` had refused
  the slot with `DPERR_SENDTOOBIG`.
- **Starting:** the setup screen's OK is lit only once no slot is
  open. Its NUMBER OF PLAYERS button (at (317, 112)) counts down from 4,
  taking the last slot each time: at 2, with one player joined, OK is
  lit. The setup screen in `FECL_MultiSetup.fem` names its controls
  (`Num Plrs Btn`, `plr1name` to `plr4name`, `ok`). OK took both copies
  to ship deployment. There the two buttons the `classic` step clicks, at
  (563, 453) and (608, 453), put the ships on the grid and end the
  placing, as in a game against the computer. The one
  done first waits under "SHIP DEPLOYMENT: join NETWORK", naming the
  other, until the other is done. Then both go to the battle, each with
  its own fleet on the lower grid and the other's on the upper grid.
- **The battle:** shots clicked on the upper grid reach the other copy.
  In a run, the host fired at cells 0, 22, 44, 66 and 88 and the joiner
  at 9, 27, 45, 63 and 81. Each copy's upper grid showed its own shots,
  hits burning and misses splashed, and its lower grid showed the
  other's shots on its own ships. Each side clicked its five cells in
  turn every 30 frames, for over 3,000 frames; a click out of its turn
  did nothing that showed.
- **To a win:** each copy keeps the other's slot, with its fleet's
  records (see [Classic's fleets in memory](#classics-fleets-in-memory)),
  and the run command's `-fire-fleet` fires at the ships a slot's
  records give. Both copies showed "host wins!" and the results: SUNK
  and LOST for each officer, each one's hit rate, and Play Again? YES
  and NO. With both firing only at ships, both hit rates were 100%, and
  the joiner had sunk four of the host's five ships.
- **The fleets on the network:** the messages each copy sent and
  received, traced in the stand-in, show each fleet sent once, when its
  player ends placing: 248 bytes, the type 0x36 (a message's first
  four bytes), the slot's number and its ten records as the slot holds
  them, then a 4-byte message of type 0x35. The host's went at its
  frame 3903, three frames after its placing ended; the joiner's at its
  frame 4303. The joiner's copy of the host's fleet, dumped, was the
  host's own, record for record.
- **Turns:** placing and firing go by turns, kept on each copy: the
  slot whose turn it is at 0xc70024 (0xc70060 for slot 0, then 0xdc4
  apart), its number at 0xc6fef0, and the phase at 0xc70048: 0 placing,
  1 waiting for a shot, 2 a shot under way (set at 0x40bd29). A turn
  ends at 0x40b910: on the copy whose player's turn it was, it sends a
  4-byte message of type 0x35, and on every copy it passes the turn to
  the next slot, back to slot 0 after the last. A copy that receives
  0x35 while placing ends that turn too (0x410e89); during the battle
  each copy ends a turn some 20 to 40 frames after a shot begins, when
  its flight is done *(inferred)*. When placing
  comes back round to slot 0 the phase becomes 1 (0x40ba0c) and the
  battle begins on slot 0's turn: the host always fires first. Seen
  with the stores to those words watched on both copies: the host's
  fleet placed, the turn passed to the joiner on both; the joiner's
  placed, the battle begun with the host's turn on both, and the turns
  went host, joiner, host from there.
- **The view swings each turn:** as a turn starts the view swings onto
  the grid to be fired at, settled within about 40 frames. The cell under the
  cursor is kept at 0xc70000 (its column) and 0xc70004 (its row from
  the bottom), written each frame at 0x40c9c7 (-1 off the grid), and a
  press fires at it. A press in the swing fires at whatever cell is
  under the cursor then: with the machine loaded, `-fire-fleet` once
  pressed ten frames into the battle, the cell read went from column
  1 to column 0 under a still cursor, and the host's first shot
  missed, which let the joiner win 17 hits to 16 in two runs; pictures
  every 5 frames showed the grid turned and still turning.
- **Shots on the network:** a shot is a 40-byte message of type 0x34:
  its column and its row counted from the bottom, the address of the
  slot fired at, then 1 for a miss or 2 for a hit, each followed by a
  message of type 0x35. In eight shots the joiner fired, the hits and
  misses were those the host's fleet gives for the cells sent. So the
  copy that fires decides the hit, from its copy of the other's fleet,
  and tells the other *(inferred)*. The rest of the 40 bytes weren't
  read.
- **A joiner's grid is turned:** the joiner's screen draws the upper
  grid turned half round: a click on the cell drawn at row 4, column 8
  (counted from the top left) went out as column 1, row 4 from the
  bottom, and the eight shots all fit that. So a cell numbered as the
  host draws it is drawn at 99 less that number on the joiner's
  screen. Whether a third or fourth player's grid is turned some other
  way isn't known.
- **Chat in the battle:** Return (Enter Chat Text, `KEY_RETURN`)
  opens a text box at the bottom of the screen; the letters typed show
  in it, and Return again sends them. The program then formats
  `<officer>: <text>` (`%s: %s`, 0x4759c4) with the local player's
  name (its slot's at +0x860, the local slot's number at 0xc6fd4c),
  sends it as a message of type 5, the line and its closing zero
  (0x4361d0), adds it to its own chat window (0x4106d0), empties the
  box, and waits for every key to be up (0x4108c0). The chat window is
  the blue box over the lower grid, its lines from the top. C (Display
  Chat Window, `KEY_C`) hides it and shows it again. A type 5 received
  goes to the function at 0xc74384 (from the handler, 0x410e40): in
  the battle 0x4106d0 (set at 0x4105eb), so the line joins the same
  window, hidden or not. Seen both ways: "join: hello" on both
  screens, and "host: hi" in the joiner's window, sent while it was
  hidden and there once C showed it.
- **Chat at the setup screen:** its CHAT button (308,382) opens a
  window, CHAT, with a list, a text box, SEND and EXIT (487,364). It
  stays open over the screen, taking the clicks meant for what's under
  it, until EXIT. Return in its box sends the line as in the battle
  (0x4175c8), adding it through 0x417f80, the setup screen's function
  at 0xc74384 (set at 0x416dfa, cleared at 0x4176b5 *(inferred)*). With
  the window closed, the other copy showed a received line as plain
  text under NUMBER OF PLAYERS. The setup's lines weren't in the
  battle's window: each keeps its own.
- **No DirectPlay chat:** the program's chat goes by `Send`, not
  `SendChatMessage`: no call through the stand-in's chat was traced.
- **The wait after the winning shot:** before the results, Classic
  waits until every action is let go, as Arcade's results do (see
  [Arcade's first mission](#arcades-first-mission)): 0x411954 calls 0x446e20
  and polls every device (0x446fd0) until no action is held, drawing
  no frame meanwhile. Sampled with gdb as the host stood still, the
  program's place was always in 0x446e20 and 0x4470b0. So the mouse
  button has to go up by the clock, not at a frame: `-fire-fleet` let
  it go six frames after the press at first, and the host stood still
  in four runs of six, whenever the press won the game before then.
  With the button let go 200 ms after the press by the game's clock,
  it no longer does.
- **A player gone:** once the host's run had ended, the joiner lost it
  15 seconds later (DirectPlay's time for a lost link). Its screen said
  "host has left the game!".
- Each run's clock is its own, so the two runs don't repeat each
  other to the frame. The game-files test has no step for it yet.
- DirectPlay is stood in for only in a run that plays on the network
  (`-net`). Otherwise the program finds none, and HOST TCP/IP and JOIN
  TCP/IP do nothing, as before. With it, the multiplayer screen's
  "Single" took a different number of instructions, and so a different
  time on a fixed clock. Classic's fleets are placed by the clock, so
  the `classic` and `hotseat` steps' shots then missed. The engine's
  player, started from the launcher, doesn't play on the network yet.

### The run command

`reluva-tool surfacethunder run <game folder>` runs it and reports how
far it gets: the imports nothing stands in for, by DLL, and on a
failure the last stand-ins called, where the program was and what
each of its threads was doing.

- `-save <folder>`: the save folder.
- `-shots <folder>`, `-every <n>`: every nth frame shown, as a TGA;
  `-shots-from <frame>`: none before that frame.
- `-until <frame>`, `-limit <instructions>`: when to stop.
- `-click <frame>@<x>,<y>`, `-key <frame>@<name>[,<count>]`: input, at
  a frame. A click is held for one frame; `-press`, `-release` and
  `-move`, with the same arguments, do each part alone. A key (a
  letter, `f1` to `f12`, `alt`, `ctrl`, `shift`, `escape`, `return`, `space` or an
  arrow) is let go after its count of frames, or as long as they'd
  take at 30 a second when no frames come.
- `-pad <frame>@<x>,<y>,<buttons>,<count>`: a gamepad, plugged in from
  the start: its left stick (-1 to 1, +y down) and buttons (a
  hexadecimal mask of `GamepadButton`'s bits) from a frame, for a count
  of frames, then let go.
- `-fixed-clock <instructions per ms>`: the program's clock counts
  instructions, and each wait with every thread idle a millisecond, and
  its date and time are noon on 1 June 2000, UTC, on by that clock, so
  a run repeats exactly; 400000 runs the game at about its own speed.
  A minute of the program's time with every thread waiting and none
  run would last for ever: the run ends then, saying what each thread
  waits in.
- `-dump <frame>@<address>,<size>,<file>`: the process's memory, from a
  hexadecimal address for a hexadecimal size, written to a file when
  that frame is shown.
- `-watch <frame>@<address>,<size>[,<frames>]`: from that frame, for
  as many frames (one without), each store the program makes into
  those bytes (both hexadecimal), printed with what was stored, the instruction after
  the store and the registers: how a value was found to be what it is.
- `-sail <frame>@<x>,<z>/<x>,<z>...`: from that frame, the player's
  ship steered with Left and Right through those places in turn, read
  from its object (above), the one 0xbb41e8 points at; each reached
  within 2.5 is printed. The
  speed is left to `-key`'s Up and Down. A later one takes over at its
  frame, and one with no places lets the turning key go: until then a
  ship that stops short of its last place, as in the mission's exit,
  keeps a key held, and the game, which waits after a mission until
  every key is let go, never goes on. A place written `<x>,<z>,<n>`
  stops the ship there for n frames: Down held 6 frames when it's
  reached, taking the throttle from 12500 to 500, and Up held 7 once
  the n frames are over. One written `<x>,<z>,h<n>` holds the ship
  there: Down let go once the throttle (+0x19c of the ship) is 500 or
  less, whatever full speed is, and Up held while it is under -1500,
  so the ship lies stopped dead for the n frames, keeping its heading,
  as the twentieth mission's gate towers need. A turbo crate holds the
  throttle at 23000 to 25000 whatever Down does, then drops it to
  -8571 as it runs out; each frame moves it 2000. A hold that ends its leg, with a `-sail-back` leg next, ends in
  Down, not Up, and the ship goes on astern. A hold stops about 2.3
  short of its place, the reach.
  One written `<x>,<z>,t` is a teleporter's pad: reached too when the
  ship jumps more than 10 in a frame, as a pad moves it on before it
  is within reach.
- `-sail-back <frame>@<x>,<z>/<x>,<z>...`: a leg as `-sail`'s, sailed
  astern, with Down held to back the ship: its stern steered through
  the places, Left and Right swapped as the game turns the bow under
  way astern. The camera, behind the bow, then looks away from where
  the ship goes.
- `-aim <from>,<to>`: between those frames, the guns fired only where
  they would reach something: A (to port), D (to starboard), W (ahead)
  or S (astern) pressed for 2 frames, at most every 3, while a live
  entry of the second table flagged 0x1000 and not 0x4000 (a turret,
  tower or radar, not a crate, mine or flag) lies within 2 of that
  side's line, out to 8.5 abeam or 6.5 ahead or astern, as the shells
  fall at 8 and 6 and hit the first thing in their way. The keys
  follow the ship's heading, read as `-sail` reads it.
- `-aim-ships <from>,<to>`: as `-aim`, and at ships and submarines as
  well: first-table entries flagged 1 but not 0x800000 or 2. Every
  iceberg, gate, building and aircraft in the eighteenth mission's table
  has 0x800000, and its trigger boxes have 2 *(inferred)*.
- `-aim-docks <from>,<to>`: as `-aim-ships`, and at buildings as well:
  first-table entries flagged 0x4000001, less those also flagged
  0x4000, which gates, their walls and friendly ports have. Its keys
  are pressed one at a time, the sides first: pressed in one frame, the
  four fire only ahead and astern. They are let go by the clock as
  well as by frames, as `-key`'s are: when a hit wins the mission the
  game draws no frame until every key is up. Its side lanes lie 70 degrees off
  the bow, not 90, as broadsides leave about 20 degrees ahead of
  square: the velocity of the shells in their table at 0xbf2ce8 (+0xc4)
  says so.
- `-limit-from <frame>@<instructions>`: the run stopped so many
  instructions after a frame, saying where the program was: for one
  that has stopped showing frames.
- `-one-draw-thread`: the 3D drawn on the program's own thread, not
  the draw threads, for runs to compare.
- `-args "<arguments>"`: the program's arguments, as `-novideo`.
- `-fire-fleet <from>,<to>,<slot>[,1]`: between those frames, the upper
  grid clicked at the ships of a player's slot (0 to 3), read from its
  fleet's records each time, the first cell not hit yet, so the same
  cells are hit whenever the turns come: the cursor moved there, and
  pressed only on its copy's turn once the cell under the cursor has
  been that one for five frames (above), at most every 30 frames; the
  cells read printed when they change, numbered as the host's screen
  draws them: for a network game, whose fleets each copy places by its
  own clock. A fourth field of 1 (`<from>,<to>,<slot>,1`) clicks the
  grid turned half round, as a joiner's screen draws it. The button
  goes up 200 ms after each press by the game's clock, as `-key`'s keys
  do.
- `-fleets`: at the run's end, each Classic slot with a player's name,
  each of its ships' cells hit, in hex (above), and how many.
- `-output <file>`: what's printed written to the file, for two copies
  run at once, each with its own.
- `-hold <frame>@<file>:<text>`: at that frame the program held, the
  network still answered, until the file holds the text: for one of two
  copies to wait on what the other has printed. Ten minutes unseen, and
  the run ends, failed.
- `-until-sunk`: the run ends 300 frames after every cell of a
  player's fleet is hit, the results shown; `-until` still ends it at
  the latest.
- `-net`: DirectPlay stood in for, its TCP/IP over this machine's
  network, looking for sessions on the local networks and this machine; `-join
  <host>[:<port>]`: and at that host too.
- `-log`: each stand-in called (`-log-from <frame>`: from that frame);
  `-files`: each file asked for; `-calls <n>`: how many of the last
  calls a failure lists; `-memory <MB>`: the process's memory.
- `-lookups`: each name the program first looks for in its archives,
  as it enters its lookup by a name's ending (0x451b40, which every
  file it reads from an archive passes through, 0x45187c and 0x451a66)
  *(inferred)*. The archives themselves are opened once, so `-files`
  doesn't show these. It turns the Jit off, so a run takes some
  times longer; what the game does is the same, the game-files
  test's `classic` and `software` steps the same as their records.

## In Reluva

Started from the launcher, the engine plays the game (`Player`):

- The program runs on a thread of its own, as its main loop never hands
  back control. Each frame it shows is handed to the engine, which puts
  it in the window, and the input waiting is passed to it then, when it
  looks for a message and finds none, and at each of the interpreter's
  slices, as the pause screen polls keys without either.
- A key or mouse button let go within 50 ms of being pressed is let go
  50 ms after: the game reads whether each is down once a frame, so a
  quicker tap would be missed.
- No more frames are shown than a 60 Hz display would show.
- The pointer is passed on as its place in the game's picture, with the
  buttons, the wheel and the keys, as window messages and to
  DirectInput's devices. The system's pointer shows while the game
  shows it (`ShowCursor`).
- The player's first two game controllers are the game's joysticks,
  through DirectInput, each as `Joysticks::fromGamepad` describes it:
  the left stick X and Y, the triggers Z, the right stick the rotations
  about X and Y, ten buttons and the D-pad as the hat. A controller has
  to be connected when the game starts, as the game looks for joysticks
  only then; `joystick=off` in the target's settings (`reluva.ini`)
  offers none.
- The sound card's output goes to Reluva's mixer, as effects, at the
  master volume.
- What it writes (`DisplaySettings.ini`, saved games) goes to the
  target's save folder.
- Closing the window, or Ctrl+F5, asks first, as a game in progress
  would be lost. When the game exits, the engine returns.

A game controller's buttons reach the game as the joystick's buttons
1 to 10 in the order `fromGamepad` gives (A, B, X, Y, the shoulders,
Back, Start, the sticks' clicks), so `ultimate.kef`'s `JOY1_BUTTON1` to
`JOY1_BUTTON8` (fire backward, use power-up, align view, fire forward,
power-up select, the map, fire left, fire right) are A to Start, if
the key file counts from 1 *(inferred)*.

Checked in a virtual display (December 2026): the intro plays, Escape
skips it, the main menu answers a click, Classic's menus lead to the
battle, a shot lands and the computer answers, and Escape pauses. The
sound hasn't been listened to.

## Sources and checks

- Microsoft's DirectX 6 and Win32 documentation, for what each stand-in
  does.
- The program's imports, read from its PE header; what it calls, from
  the stand-ins' log.
- Runs of the English 1.0 release, imported from its CD, December 2026:
  the frames above were looked at.
- The music's thread: the program's code around it read with
  `reluva-tool pe-disasm`, and the threads it makes and the waits they
  make logged with temporary prints in the stand-ins.
- The second mission's scripts: which each object runs read from its
  entry in a `-dump` of the objects two frames before the exit opened
  (the script names at +0x120, 32 bytes each), the scripts decoded
  from `ai.mgf`, and the gate command's code read with `reluva-tool
  pe-disasm`.

## Open questions

- What holds the runs to 33 ms of the game's clock a frame, 30 frames
  a second, in every frame read in the sixteenth mission (828 of 979
  samples, the rest 0 while paused): the game's clock is
  `GetTickCount`'s, with 0xbb4180's bit 0x40 clear, so something waits;
  and how many frames a second a PC of its day drew there, which can't
  be had here.
- Why the twelfth mission's sub's torpedo hit the battleship that took
  its place, past the side check (0x432120).
