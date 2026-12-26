# Star Trek: Starfleet Command II: running the game's own program

> **Status:** partial · **Code:** `src/engines/sfc/host/game_process.cpp`, `src/engines/sfc/host/player.cpp` · **Checked against:** the English 1.0 program run in Reluva's x86 emulator · **Confidence:** from the code unless marked

## Overview

Reluva means to run the game's own `StarFleet2.exe` in its x86 emulator,
supplying the parts of Windows and DirectX it calls
([PLAN.md](../PLAN.md#decisions)). This page records how far the
program gets, what it asks for, and how fast it runs.

It gets through its start-up, reads its first files, passes its 3D test
on Reluva's Direct3D 6, sets an 800x600 mode and shows its first frame,
"Loading...", after about 45 million instructions. Loading, it throws
and catches C++ exceptions, which Reluva dispatches, reads
`sprites.q3`, and between 0.6 and 1 billion instructions shows its title
screen with its CD key dialog ("Authentication Protocol"), where it
waits for a key to be typed. Run from the launcher it's in Reluva's
window, and the mouse and keys reach it: a key typed into the dialog is
checked by the game. Given the owner's key, it writes it to the
registry, which Reluva keeps in the game's save folder, shows its full
title screen, and starts its sound, through Miles, and its menu music.
Run again, it finds the key and doesn't ask. Told by DirectPlay's lobby
that no lobby started it, it shows its main menu, whose buttons work.
The program the 2.0.3.6 patch leaves runs as far as its main menu too
([patching.md](patching.md#in-reluva)).

## How it works

What the program does as it starts, in the order the hosted run shows.
The addresses are in the English 1.0 `StarFleet2.exe`.

### The C runtime's start-up

From its entry point (0x6c6a9d), Visual C++'s C runtime, linked into the
program: thread-local storage, its heap, the locale (it asks for the
ANSI code page), the time zone. About 15.8 million instructions, then
WinMain.

### Its Windows version, and InterlockedCompareExchange

The program keeps InterlockedCompareExchange behind a wrapper of its own,
`tOSVersion::_OS_InterlockedCompareExchange` (named in the error it
builds at 0x52830d, with `OSVersion.cpp` and line 0x143). Told it's
running on Windows XP, it asks KERNEL32 for `InterlockedCompareExchange`
by name, and throws `nException::tInvalidAccess` when it can't have it.
It also loads `OSSpecific98.dll`; the install has a `95` and a `98`,
each exporting `OS_InterlockedCompareExchange`, so it picks one by the
Windows version *(inferred)*.

### Its files and settings

It reads `Assets/specs/ftrlist.txt` first, then looks six times each for
the folders `dmp3dDLL_Release`, `DLL` and `DRIVERS` in its own (the
install has `Drivers`, with Miles' sound providers), then reads
`SFC.INI` and `assets/strings/strings.txt`. Files are opened with the C
runtime's `open`, which closes a handle whose type `GetFileType` doesn't
say is a disk file. The loader at 0x62f580 opens a file whole through a
reader object, and throws a byte (0) when the reader can't open it.

### Its resolution

`SFC.INI`'s `[3D]` `lowres` picks the resolution (0x40a9ae): 0 is 800x600,
2 is 960x720, 3 is 1024x768, 4 is 1152x864, 5 is 1280x1024, 6 is
1600x1200, any other 640x480. `SFC2Setup.exe` writes `lowres` and
`driver` there, as its strings name only those *(inferred)*. The mode is set at 16 bits a pixel and 60 Hz, its size
passed through a rectangle made with `SetRect` (0x6ab01c).

### Its window, DirectDraw and its 3D test

It makes its window (with a menu, which it later takes off) and
subclasses it (`SetWindowLongA`, `GWL_WNDPROC`), then:

1. `DirectDrawCreate`, and from it `IDirectDraw2`; it sets the
   co-operative level and makes a surface, asking it for
   `IDirectDrawSurface3` and `IDirectDrawSurface4`.
2. Through `DirectDrawEnumerateExA`, each device's DirectDraw, asking
   it for `IDirectDraw4`, then `IDirect3D3`
   ({bb223240-e72b-11d0-...}): its devices (`EnumDevices`, whose
   callback at 0x6baa70 skips Direct3D's null device and takes a
   device's hardware description if it has flags, its software one if
   not) and display modes (`EnumDisplayModes`, whose callback at
   0x6bacc0 keeps a mode whose depth is among the device's render target
   depths).
3. `IDirect3D3::FindDevice` and `EnumZBufferFormats`, the display mode,
   then the device (`CreateDevice`), a viewport (`SetViewport2`,
   `SetCurrentViewport`, `Clear2`), the texture formats and the
   texture stages' states, checking them with `ValidateDevice`.

Without Direct3D 3 its 3D test fails, and it throws its error type
`tErrInfo` holding "Line: 149, Module: ...\shellApp.cpp" and
"fTest3D.mInit() failed".

### Its first frame

"Loading..." in white in the middle of a black 800x600 frame, after about
45.08 million instructions.

### Errors as C++ exceptions

The program reports failures by throwing C++ exceptions: the two types
above, and plain values. It also throws in normal running, and catches
what it throws: just after its first frame its file loader (0x62f580) is
asked for `assets/uibitmaps.zip`, which neither CD installs, and throws
a byte when it can't open it; its handler unwinds (`RtlUnwind`) and it
goes on. Four exceptions are raised before its title screen, all caught.

### Its paths

It finds its own folder from the drive's root: `GetVolumeInformationW`
for `C:\`, then `FindFirstFileW` for each folder of the path
(`C:\SFC2`), then looks there for `Assets` and `Q3`. Without its folder
found, it builds every path from `C:\`. Its files are opened by an
opener (0x6366d0) that tries `CreateFileW`, and `CreateFileA` when that
fails with `ERROR_CALL_NOT_IMPLEMENTED`, as Windows 95 and 98 do; it uses
the UTF-16 functions whatever version of Windows it's told it runs on.
It looks for `uq3.txt` in its folder and in `Assets` (no install has
one) before `sprites.q3`, which it names `./Assets/Sprites/sprites.q3`.

### What it writes

As it loads, it writes `tBitmapFontEx.log` in its folder
(`CreateFileA` with `CREATE_ALWAYS`), and closes it without checking it
was opened: where it can't write, it fails, reading through a null
`FILE` at 0x6ca498.

Given a CD key it takes, it writes one registry value,
`HKEY_LOCAL_MACHINE\SOFTWARE\WON\CDKeys`, named `StarfleetCommand2`:
16 bytes of binary (`REG_BINARY`), not the key's text, so encoded in
some way *(seen, not traced)*. Started with that value there, it shows
no dialog.

Reluva has no registry on any system, so what the program writes to it
is kept in the save folder's `registry.txt`, a line a value (key, name,
type and bytes in hex, separated by tabs), and read back each time it
starts.

### Its title screen

The Starfleet Command logo over stars, Taldren's and Paramount's, the
copyright lines and "v2.0.0.2" at the bottom right; over them the CD
key dialog, its ENTER and EXIT buttons, and the game's own mouse
pointer.

### Its sound

It plays its sound through Miles (`mss32.dll`), which Reluva stands in
for ([miles.md](../../../../../common/x86/miles.md)). After its title
screen it starts Miles (`AIL_set_redist_directory`, `AIL_startup`), opens
a wave-out driver with a format of its own (`AIL_waveOutOpen`), asks the
smallest buffer for 22,050 Hz 16-bit stereo, sets the master volume to
127, and allocates 16 sample handles. For its music it allocates two
128 KB buffers (`AIL_mem_alloc_lock`), sets a sample to 22,050 Hz,
format 3 (16-bit stereo) and a volume of 38, and fills the buffers in
turn from the music's WAV files, as `AIL_sample_buffer_ready` offers
them, checking `AIL_sample_status` between.

The music is the music zip's WAVs, played in the order
`Assets/Sound/SFCMusic.txt` gives: at the menu, `MNU_A1.WAV` and then
`MNU_A2.WAV` with nothing between, read and passed to Miles as they are
*(confirmed)*, by `reluva-tool sfc host -sound`. The game reads the zips
itself; its effects and voices, which are IMA ADPCM
([sound-zips.md](../formats/sound-zips.md)), aren't played before it stops.

### Its main menu

After its title screen and the start of its music, it asks COM for
DirectPlay's lobby (`IDirectPlayLobby3A`, at 0x619c94), which Reluva
stands in for ([dplay.md](../../../../../common/x86/dplay.md)), and asks it
for its connection settings (`GetConnectionSettings`, at 0x619d46) with
no buffer: told `DPERR_NOTLOBBIED`, that no lobby started it, it shows
its main menu, "Select Game": Single Player and Multiplayer, and Film
Room, Credits, Hot Keys, Vessel Library and Exit Game. It asks again on
each frame. Single Player leads to Tutorials, Skirmish and Campaign.
The others open and go back: the Film Room (the recordings, the `.rec`
files in the game's folder: it searches `C:\SFC2\*.*` (0x459e47) and
keeps those named `.rec`. A mission played is recorded to `Auto1.rec`,
the one before it then in `Auto2.rec`; the program names up to
`Auto5.rec`, so it keeps five *(inferred)*. Each shows its title (the
mission's script, `Met_13Monster`), map, type, race and size, with PLAY,
SAVE AS and DELETE, and AUTOMATIC FILMING on or off. PLAY replays the
mission and returns to the Film Room at its end. Its list was empty
until Reluva's search also listed what the program had written: the
recordings are in the save folder, not the install), the Credits (Taldren's and
Interplay's pages, rolling, then the main menu again), Hot Keys (the
keys by group, as the readme lists them, to be changed, with ACCEPT and
OPTIONS), and the Vessel Library (an empire's description, then VIEW
SHIPS: Choose Vessel, a ship's schematic with its shields, weapons and
statistics, the Federation's police ship first).

Without the lobby, its code reporting that `CoCreateInstance` failed
went on to ask the object it didn't get, and read through a null
pointer at 0x619d3f.

### Its missions

Opening the Skirmish screen, the game looks for `assets/scripts/*.scr`
and loads each as a DLL (`LoadLibraryA`), which starts its own C runtime
and loads `OSSpecific98.dll`; it asks for `ScriptEntry`, which returns
the mission's object, gives it five callbacks of its own, and keeps what
the object's method at +0x28 describes of it in a list of missions
(0x888650), freeing the DLL again (0x4d4431 to 0x4d44ea). It keeps a
cache of them in `assets/scripts/scripts.lst`. Each mission sets its own
kind in that description *(from the code)*: the `Met_` missions 0, the
campaign missions 1, `Gen_Playback` 8. The Skirmish screen lists those
of kind 4 that its empire may play (a bit of the description's word at
+0x48, at 0x4d4938, asked from 0x4765c6); without one, it says "No
missions available", and PLAY GAME (0x475902) does nothing, there being
no mission chosen.

The CDs install 104 missions, `Ski_1Free4All.scr` the only skirmish
mission. Run on a copy of the install missing some of its files (only
49 missions, few ship models: the copy, not the install, was short), the
screen listed none; with the whole install, imported from the CDs
([README.md](../README.md#using-it)), the Skirmish screen lists "Hostile Skirmish"
("An all out brawl ensues until one team is left standing"), and PLAY
GAME starts it: the player's Federation heavy cruiser in space, the
tactical interface, the mission's clock running. The Klingon ship comes
in close, and the weapons line under the view changes from 4 photon
torpedoes and 6 phasers to 2 and 1, whether for damage or the weapons
grouped isn't traced. 35 billion instructions (about
13 minutes) ran without a failure. On the short copy, the Klingons'
models missing, the run stopped at a null part of a ship the game
couldn't build (0x415269).

A skirmish won: CUSTOMIZE on the Select Skirmish screen opens the
Advanced Custom Skirmish, which sets each of up to five AI opponents'
team, empire, smallest and largest hull (Frigate, Destroyer, War
Destroyer, Light Cruiser, Heavy Cruiser, New Heavy Cruiser, Heavy
Battlecruiser, Carrier, Dreadnought, Battleship, each arrow stepping to
the next and round), BPV (LOW, MED, HIGH, MAX) and number of units, and
the skill level (CAPTAIN, COMMODORE, ADMIRAL), the start positions and
the era. With one Klingon frigate at LOW and CAPTAIN against the
player's heavy cruiser, red alert, the enemy targeted (Y) and the
weapons fired (Z) every 120 frames: the Klingon closed, the phasers hit
it, and at 4 minutes 21 of the mission's time it was destroyed. "Hostile
Skirmish: Congratulations! You are the winner!", its battle report: 136
damage scored on the enemy (59 of it internal), its shields' efficiency
56%, its fleet's losses 40 (its BPV); 65 on the player, none internal,
no losses. 60 billion instructions (20 minutes headless) ran without a
failure. Re-run since Reluva's Windows changed for the 2.0.3.6
patch, it still wins: at 4:22 firing every 120 frames, at 8:02 every
60. DONE on the debriefing goes back to the Select Skirmish screen.
The same input from a fresh save folder played another battle (other
surroundings, the Klingon met later): what the save folder holds from
earlier runs changes the game's choices, so a run repeats only from the
same folder's contents.

The six tutorials (`Tut_*.scr`), listed under Single Player's
Tutorials (Command 190 and 290, Science 310, Weapons 380, Weapons
Advanced 480, Command 590, all the Federation's), each load and run:
Captain Wells' orders shown and spoken (the voices through Miles, a mono
sample beside the music), the lesson moving on as an order is followed
(T targeting a container brings the next, on firing), his prodding when
it isn't ("C'mon Lieutenant"), and, with orders left undone, "Mission
incomplete. Closing Session." and the Mission Debriefing: the battle
report, and "you have failed to follow orders. You must repeat course",
with VIEW REPLAY and DONE. Command 190 passed, headless with
`-fixed-clock`, its orders followed as its text gives them (turn by a
click on the 3D view, target a container with T, fire with Z, "Now
destroy all three targets"): red alert, a click on the view, T and the
keypad's * (follow the target) every 2,500 frames, Z every 60. At 12:48
of its time: "You have passed course: Command 190 Basic Controls. You
may now proceed to course: Command 290 Intermediate Helm Controls", 75
damage scored, the three containers' 2,997 lost. Pressing T every 600
frames instead, without red alert, kept changing the target before the
phasers, never charged, could destroy one, and the course went on with
nothing destroyed.

The other five, passed the same way, headless with `-fixed-clock` (frames
counted from the program's start, the course chosen at frame 2,800):

- **Command 290, Intermediate Helm Controls** (Captain Wells): red alert
  as ordered (the order has a time limit: R at frame 6,000 came too late,
  "you have failed to follow orders"), S to accelerate, a click on the
  3D view toward the large asteroids, speed 4 (at 7 the ship ran into a
  large asteroid, which ends the course), a full stop (A) inside the
  field, then the nearest small asteroids targeted and fired on (Y and
  the keypad's *, Z every 60 frames) once told to; firing before that is
  failing. "You have passed course Command 290 ... promoted to Acting
  Lieutenant Commander", 20 asteroids destroyed.
- **Science 310, Science Station** (Captain Wells): no time limits but
  the first, and firing fails it. Speed raised (S), the panel hidden and
  shown again (D), the Science panel (183,55); a cargo box targeted (T)
  and a probe launched at it (P), followed (the keypad's *), deep scans
  on (I), speed 8 into the asteroid field; four presses of T at once
  reach the next box past the ones already scanned (one press at a time
  steered the ship into asteroids three times: their collisions end
  the course); "This container holds starship repair parts". The
  Transporter panel (12,280), the spare part under BEAM IN (150,428) and
  ENERGIZE (62,380); a transporter mine laid; the Tractor Beam panel
  (12,298), HOLD (52,403) and ENGAGE (57,381) on the box, then a click
  on the 3D view's right to turn and S twice, pushing it into an
  asteroid. "You have received a passing score in course Science 310",
  at 18:01. Turning the other way, or faster, didn't end the course in
  the time run.
- **Weapons 380, Weapons Station** (Captain Sulu): each order waits to
  be followed. Red alert and speed 15; the blinking All Weapons button
  (the ship panel's corner, 187,341); Ctrl+3 to keep that group; the
  starboard photon bank clicked, then the port one with Shift held, and
  Ctrl+1 to keep the photons as group 1; the freighter targeted (T),
  group 1 chosen (1) and fired on (Z) when permitted; Overload clicked
  (56,442), the freighter followed and fired on until destroyed; the
  Weapons Officer panel (183,95) and a mine laid (M). "Congratulations
  Lieutenant Commander. You did very well on the course today", at
  13:10. Firing stopped before the freighter was destroyed left the
  mine's order never given, and the course failed.
- **Weapons Advanced 480, Defensive Controls** (Captain Sulu): red alert
  and some speed; the Shield Control panel (12,242) and the Electronic
  Warfare panel (12,258), which it asks for and then talks about
  without waiting for the shields or ECM to be set; Erratic Maneuvers
  by the blinking helm button (120,46: the keypad's / didn't count);
  then it talks through High Energy Turns and Emergency Deceleration and
  sets a mock battle against the USS Daystrom, whose weapons do no
  harm, ended at ten minutes. "Congratulations Lieutenant Commander.
  You are now ready to begin your career as a Starship Captain."
- **Command 590, Fleet Maneuvers** (Captain Sulu): the blinking Fleet
  Control button (183,175) opens the fleet panels (the Essex, Renown and
  Hannibal; formations and their discipline, weapons state, attack,
  capture, defend), which it explains without waiting; then captured
  Klingon ships enter. Red alert, speed raised, the nearest enemy
  targeted and followed every 2,500 frames and Z every 60, the fleet
  attacking with the player: "Congratulations Captain. It looks like you
  are well prepared for the responsibility of fleet command", at 6:59,
  518 damage scored and none lost.

A single-player campaign starts from Campaign's Campaign Selector (its
saved games, LOAD GAME, NEW GAME, DELETE GAME): NEW GAME lists the twelve
campaigns (Federation vs ISC first), the skill level, the era and the
character's name; BEGIN NEW CAMPAIGN shows its introduction, pages of
text and pictures with a progress bar while it loads, each page left
with a click. Then the Dynaverse: the hex map around the player's
homeworld, the player's rank, ship (a frigate) and prestige (50), the
empires and the help topics, MAP, MISSION, NEWS, SUPPLY, SHIPYARD and
MEDALS, and the stardate moving on (2273.0 at the start). A hex clicked,
the ship moves there (a MOVEMENT bar filling), and the map scrolls with
it. The map runs at about 500 frames a billion instructions, a third of
a mission's rate. After a move, the button reads MISSIONS while missions
are offered (a minute of the map's time, then it dims again); its
Mission Selector lists them (Convoy Escort and Patrol, the first time),
each with ACCEPT. Once one is offered, moving is refused ("You have
missions that must either be played or forfeited"). Accepted, its
Mission Briefing shows the orders and a map of the start, with READY;
then LOADING, and the mission: Convoy Escort's captain's log ("Our
convoy has been intercepted by an enemy raiding party"), the freighters
and their attackers, and the mission's reports as it goes ("They have
destroyed one of our freighters"). The mission and the Dynaverse
together need more than 256 MB: given that, the game stopped with its
SmartHeap's "Out of memory" as the mission loaded, so it's given 512.

Its SmartHeap takes blocks of 592 KB from `VirtualAlloc`
(`MEM_COMMIT | MEM_RESERVE | MEM_TOP_DOWN`, 0x6bf7a6). To give one back
it decommits it (0x6bf926), then asks `VirtualQuery` whether its pages
are reserved, and releases it only if they are (0x6bf990)
*(from the code)*. While the stand-in answered that every page was
committed, no block was ever released: 601 were decommitted, and none
released, in 95,000 frames from a saved campaign; and a run through a
Monster mission, Patrol and Poison stopped with "Out of memory" on the
map after Poison *(confirmed)*. Decommitted pages are now reported as
reserved.

Esc in a mission pauses it with a menu: FORFEIT MISSION, EXIT TO
WINDOWS, CANCEL. Forfeited, the mission closes its session and shows
the Mission Debriefing (the mission, "Forfeit", the prestige gained, 0,
and the battle report); DONE returns to the Dynaverse map, where the
stardate goes on, the ship moves again and missions are offered again.
The game keeps the mission's recording (`Auto1.rec`) and the campaign's
state in its folder, so in the save folder: its database,
`MetaAssets/db/Sfc2Spd.sds` and `db.info`, and on finishing a mission an
auto-save, a copy of both in `MetaAssets/db/saves/Auto Save/`. The
Campaign Selector lists the folders under `saves/` (its name, the
empire, the date it was saved); LOAD GAME copies the save's files back
over the database (`CopyFileA`), shows "LOADING... Please Wait." and
returns to the Dynaverse as it was saved: the same commander, ship and
prestige, the stardate going on from where it was. Saving needs folders
made (`CreateDirectoryA`) and found where only the program made them
(the save folder): without either the auto-save came out without its
database, and the load read through a null pointer at 0x52781b.

On the map, SAVED GAMES shows the saves (name, empire, time) with a
NEW SAVED GAME name box and SAVE, LOAD and DELETE. SAVE makes
`saves/<name>/` (`CreateDirectoryA`) and copies the database into it
(`CopyFileA`); DELETE deletes the save's two files and removes its
folder (`DeleteFileA`, `RemoveDirectoryA`). Deleted, Auto Save is made
again straight away, of the campaign as it is; a save by name stays
gone.

A save's name is kept inside it (`db.info`): the Campaign Selector lists
that name, and LOAD GAME looks for the folder of that name under
`saves/`. A save's folder renamed by hand shows under its old name, and
loading it read through a null pointer (an access violation) *(seen,
not traced: the folder looked for inferred)*. Saved under a name of its
own in the game, a save loads into a save folder with nothing else in
it, no campaign before it: so a save is moved to another copy of the
game by copying its folder alone. What it doesn't keep: the missions on
offer when it was made. Loaded, the map's MISSIONS is dimmed until the
ship moves, and the move's missions are matched afresh *(seen, not traced)*.

The story's first mission is offered by current prestige. At 875
prestige, the move onto the base offered Peace In Our Times; a light
cruiser bought there (prestige 875 to 219, the frigate traded in) and
saved, each of four first moves from that save offered only Convoy
Escort. Bought while Peace In Our Times was already on offer, the offer
stood and was played *(seen, not traced: the `.mct`'s
`TriggerPrestige`, 800, compared with current prestige, inferred)*.

A campaign mission won: Convoy Escort, from a new Federation campaign
at CAPTAIN, its game speed raised (`]`), red alert, full speed, and the
nearest enemy targeted (the backquote) and fired on every 60 frames.
After 5 minutes 5 of its time: "Convoy Escort: Astounding Victory. You
managed to get the convoy through without a single loss. This is an
outstanding performance." The battle report: 402 damage scored on the
raiders (152 internal), one of them destroyed, the player's ship 85;
300 prestige gained, which the Dynaverse's prestige shows on DONE (50 to
350). Its outcomes, as the mission's own text has them, go by the
freighters that get through, from "This is a dark day for us all" to
"Astounding Victory". The same input plays the same way each run, from
a fresh save folder, and with other runs loading the machine.

A battle turns on small things. Firing every 120 frames won it before
Reluva's Windows changed for the 2.0.3.6 patch; since, the same input
loses the frigate after 4 minutes ("Devastating Defeat", -75 prestige).
At half speed it's a "Victory" (225 prestige). Losing its ship, the
player is given another frigate (the USS Viking) and goes down from
Lieutenant Commander, the rank a campaign starts at, to Lieutenant. Before missions were unloaded (`FreeLibrary` did nothing), it
ended in a draw ("Some of the freighters have made it to their
destination...", 150 prestige), played by the copy of its DLL its
listing had left; and Patrol (`Met_17Patrol.scr`) read through a null
pointer as it loaded (+0x1b8cd). Without the game's speed raised, 23
minutes of Convoy Escort's time went by without it ending; Y, which
targets each ship in turn, the convoy's too, left the player firing at
nothing.

Further into the campaign: after the win only Monster was offered ("An
unknown alien creature has been rampaging through this sector"), and
the frigate was destroyed within a minute ("Devastating Defeat").
Forfeited from the Mission Selector instead: "In forfeiting, you have
lost your most powerful ship and suffered a loss of prestige", 350 to
250, and a new frigate. Then Patrol, which now loads and plays: several
enemy ships at once, the frigate destroyed in 55 seconds, as its
briefing warns ("If you are heavily outnumbered you should
disengage"). The auto-save after the win, loaded, offers Convoy Escort
and Patrol; Convoy Escort won again the same way, "Astounding Victory",
prestige 350 to 650. MEDALS shows the ranks (the first earned), mission
and special medals. SUPPLY (repairs, the ship's trade-in value, its
shuttles, missiles, fighters) and SHIPYARD (each class, its BPV and
price) opened for a new ship at its base, but not out in the sector
after a win: they need a base *(inferred)*.

A ship bought: from the first win's save (the USS Berlin, 350 prestige),
the ship moved one hex to the Federation planet beside it (a click on
the hex, the movement bar filling), and SUPPLY and SHIPYARD came on.
SHIPYARD lists the empire's ships for sale by class, BPV and price
(F-CC+ 147 and 1,587, F-FFD 73 and 354, F-POL+ 47 and 228...); a class
clicked is shown in yellow, and only one the prestige pays for gets a
BUY button under the list. The F-POL+ bought, the fleet is two
frigates, the USS Berlin and the new USS C.Lewis, and prestige 350
less 228, 122. SUPPLY then shows both ships side by side, each with its
repair cost, trade-in value (172 and 114) and TRADE IN, and the supplies
to buy (ADMIN shuttles and the like). The list goes on past its ten
rows; clicking its lowest rows scrolled it *(seen, not traced)*.

The campaign played on, a mission a run from each auto-save, the battles
as Convoy Escort's (the keypad's * following the target as well): Convoy
Escort, offered again and again, won twice more (950 prestige). From 800
prestige the campaign's story begins, as its `.mct` gives
(`TriggerMission="Uni_1Peace"`, `TriggerPrestige=800`): at 650 only
Convoy Escort was offered, at 950 Peace In Our Times, with FORFEIT beside
ACCEPT. Its orders: carry a diplomat to Organia under a flag of truce,
get within transporter range of the planet and beam the diplomat down,
fire on no one unless provoked. Firing at the nearest target brought the
ship's loss within 2 minutes 28 ("Devastating Defeat. You couldn't even
deliver a diplomat to a planet", -75). T cycles the targets (two
frigates, a light cruiser, then Organia); the planet followed (the
keypad's *) at full speed, the ship flew into it; orbited (the keypad's
.), it circled at a range of 11 to 12, too far to beam down; followed at
three presses of S, it came close enough: the transporter panel (N), the
diplomat's icon under BEAM OUT (50,427) and ENERGIZE (62,380): "Our
diplomat has arrived safely". Then "Three new ships have arrived in
system by unknown means", and the Organians speak; still following the
planet, the ship was destroyed at it, no enemy having fired *(inferred)*,
and the mission ended as a "Defeat: You
were ordered to resist the enemy... giving into a demand", +75 prestige.
Stopped (the keypad's 0) or put in orbit and fighting the three, the
frigate was lost in about a minute ("Devastating Defeat", -75). A ship
lost, the player is given a new frigate (the USS Kursk, then Richmond and
Delta). The story goes on in its order whatever the outcome: after a
Convoy Escort won, Promises to Keep (`Uni_2Promises`: medicine for a
plague colony through a minefield the ISC laid, staying inside a
freighter's field; the ship lost to the mines within a minute, also
following the freighter), then Nor Iron Bars A Cage (`Uni_3IronCage`:
prisoners to be taken from ISC freighters; lost); then Convoy Escort
again, a draw and a "Victory" (1,550 prestige, stardate 2290). The map
redrawn after a load took longer as the campaign went on: the hex click
had to wait 2,000 frames more by the sixth mission.

Played again to be won, Peace In Our Times turns out to be timed by the
mission itself. The diplomat beams down (the transporters' first BEAM
OUT icon, (50,427), then ENERGIZE) only within a range of about 5 of
Organia: pressed at 6 nothing goes, and the mission ends "Devastating
Defeat ... couldn't even deliver a diplomat". Delivered, "Science: Three
new ships have arrived in system by unknown means", the Organian's
complaint, then "Endless bickering and war..." and "Because you could
not find the strength to look for peace yourself, we have found others
to bring it to you": three ISC ships (I-DDL, I-CL and another) appear,
and at 8:50 of the mission's time the frigate takes 200 damage at once,
182 of it internal with red alert's shields up, 200 without, wherever
it is: stopped, orbiting, leaving at full speed, firing or not. The
debriefing is then "Defeat: ... giving into a demand" (+75). The
mission's text has another branch ("It is up to you to find a peaceful
resolution. We shall not interfere again"), and a surrender line
("This is [PLAYER_RANK] [PLAYER_NAME], we surrender"), but its code
never shows them: the script (`Uni_1Peace.scr`, loaded at 0xcc0000 in
these runs, 0x10000000 by its own header) keeps its lines as a table of
strings, 16 bytes each from 0x10056340, shown by number (0x1000a210).
Its timed stages show 35 (the log) at the start, 36 to 39 (the diplomat
landed, the disturbance, the three ships, the Organian) one after the
other once the diplomat is down (0x10001b2a, 0x10001b55, 0x10001b95),
then 50 and the three ISC ships put on the enemy's team (0x10001c3d);
40, "up to you to find a peaceful resolution", is shown by no code, so
the ambush comes every time *(from the code)*. Its outcome handler
(0x100020a0, its object's 20th method) only picks the debriefing's
text, 58 to 63 by the level the game hands it (0 Astounding Victory
to 4 Devastating Defeat, -1 forfeit): the level is the game's, by its
`Score.gf` `[VictoryLevels]` (1.0, 0.8, 0.5, 0.2, 0.0) *(from the
code)*. So it's won by beating the three ISC ships. A light cruiser bought before it lived through their arrival and lost
at 5:23 ([battle.md](battle.md#a-stronger-ship-before-the-story)).
With a battleship and a heavy cruiser bought as well (the save's
prestige raised to 20,000 for the test), the ISC who came were a
dreadnought (DN-3 Doomgiver, I-DN) and a heavy cruiser (CA-10 Defender,
I-CA), where against the frigate they were smaller ships (I-DDL, I-CL):
they grow with the player's fleet. The frigate and the battleship were
lost as they arrived, the heavy cruiser within a minute and a half after
(the dreadnought at 0.92 of its health), the whole fleet lost ("Defeat",
enemy losses 0). The delegates, Hydran, Romulan and the third, stayed
neutral to the player throughout and didn't fight *(seen, not traced)*.

What destroys ships as the ISC arrive isn't the ISC. Surveyed every 25
frames: the diplomat landed (8:39 of the mission's time), "Three new
ships have arrived" (8:49) as the ISC appeared 50 to 70 from Organia
and stayed there, the Organian's "Endless bickering and war..." (9:01),
then at 9:03 every ship within about 20 of Organia was gone at once, the
frigate (at 15, its health 0.98) and the battleship (at 17, whole), and
Organia itself fell from 1.00 to 0.68 of its health; the heavy cruiser
at 27 and the delegates at 30 weren't touched. The frigate's sudden 200
damage in every earlier run was the same, wherever near the planet it
was; moved off after the delivery it lived through it. A ship more than
about 25 from Organia some 25 seconds after the diplomat lands is spared
*(seen, not traced: what the blast is, and its reach, inferred from
these runs)*. The frigate's
sudden 200 damage at 8:50 is what they do on arrival close to the
planet: moved away first (T twice to an ally, the keypad's * and two
presses of S, stopped after 400 frames), it lived to 9:45, taking 79
to 94 damage and doing 70 to 135, and lost.

How it's won, from a player's recording of the mission (Orion Pirates,
the same campaign; two F-CL light cruisers, 943 prestige): the diplomat
beamed down a minute in, the ships turned away from Organia at once and
were far off when the ISC came. The ISC's commander demands a surrender
"and permit our boarding action", then they attack. With photons on
multiple fire, the player wore down a light cruiser (I-CL) and sent
marines across in CAPTURE mode (the transporters' panel, ALL MARINES)
until its crew, 30 at first, was down to none and three of the
player's marines held it: "Target Captured", "Mission complete" at 4:24.
The debriefing was an "Astounding Victory" ("I was especially pleased
that you captured an ISC ship"), 300 prestige, enemy losses 321, no
ship lost, the Klingons fighting beside them uncounted as allies
*(seen, not traced: whether the capture alone ends the mission, or any
ISC ship lost)*.

Played that way here, with the save's prestige raised to 20,000: an
F-NCL light cruiser and an F-CAR heavy cruiser bought, the frigate
traded in. Organia targeted (`-target`), followed with the helm's *,
the diplomat beamed at the HUD's range 5 (range is to the planet's
surface: about 20 from its middle, as `Battle::range` reckons it), the
keypad's + (the HET turn back) at once and S four times, and the pilot
from 1,000 frames later: the ships were clear of the blast, two ISC
ships came on, a delegate (the Romulan RIS Gavia) fought them too, and
the last blew up beside Organia at 4:41: "Victory" ("You acquitted
yourself admirably"), 225 prestige, enemy losses 465, none of the
player's, without a capture. The player's cruiser was down to 0.23 of
its health *(seen, not traced)*. An F-DD+ alone, flown the same way,
was caught in the blast when it turned 75 frames late; turned at
once it lived through it, and the ISC destroyed it two minutes later
("Defeat", 3:47). Pressed after delivery, the keypad's 0 (decelerate)
slowed the light cruiser enough for the blast to take it; flown off
the map, the heavy cruiser left the mission as a "Defeat" ("Mission
incomplete").

The next two story missions, played from the auto-saves before them
far enough to see their goals reached, not to be won. Their scripts'
lines (each script carries every empire's) give the orders:

- **Promises to Keep** (`Uni_2Promises`): the ISC have mined the
  colony's system with micro-mines, and the player's ship is safe from
  them only within 150,000 km (range 15) of a Large Freighter; it is to
  get to the colony, deliver medicine and leave with the freighter.
  Lagging behind it is what lost the campaign's run: the helm's follow
  (the keypad's *) keeps the bearing, not the speed, and at speed 1
  behind the freighter's 12 the ship drifted out ("Warning: approaching
  the edge of the freighter's protective screen") and was destroyed at
  1:17. With the speed raised to the freighter's (S sixteen times), it
  went through the field with the freighter, which then circles the
  colony about 33 from its middle, out of the transporters' reach
  (range 13.6 in orbit). Run in at the colony (target it, follow it) and
  beamed from the second BEAM OUT icon, the medicine went: "Medical
  Supplies have been transferred to the [colony]". In each of three
  runs the ship was then more than 15 from the freighter, which had gone
  on round, before it turned back, and the mines took it; the
  debriefing still said "The medicine never reached the planet", as if
  the delivery counts only when the ship lives *(seen, not traced)*.
  The world holds two ISC police ships (POL-6, POL-8, enemies), a
  Mine Layer (neutral) and a DefSat (enemy) besides; the police come
  on at the colony and fire missiles and phasers. Flown by the pilot as
  an escort ([battle.md](battle.md#the-pilot)) the frigate kept 4 from
  the freighter all the way, but the police wore it down by the colony
  and it fell out of the screen *(seen, not traced)*. A battleship
  lived through the police there (heavy cruisers, CC-2 and CC-4, in the
  hex it was played in), but the freighter circled the colony for 20
  minutes and the battleship never got inside its circle; run in from
  outside it, it was lost in a minute *(seen, not traced)*.

  Its other way is peace, and it wins. The communications panel (the
  right column's icon at (183, 114)) offers Hail (85, 212) for the
  target. Hailed, the freighter offers Disengage (85, 190) and Set
  Course (85, 212), and Set Course "Course Def-Platform" (85, 190) and
  "Course Mine Layer" (85, 212), with "Course Planet" once it's off
  that course; the freighter answers "Setting course for ISC defense
  platform". Disengaged, it says to get in front of it and warps out,
  and a ship left behind is lost. Hailed, an ISC police ship offers
  Offer Peace (85, 190) and Allow our Delivery (85, 212); Offer Peace
  draws the terms: "head away from the planet, get within 50,000 km of
  our defense platform, and go to green alert". Played so, with the
  pilot escorting (`-hold` while CC-2 was targeted and hailed, the
  freighter sent to the platform first), the police didn't fire on the
  way; at the platform the helm followed it (`-follow`) and the alert
  box's green light was clicked, and with the ship about 6 from it
  (60,000 km if range 15 is 150,000; how near counts isn't traced) "The
  ISC Captain is saying that
  our compliance is accepted. We will be allowed to complete our
  primary mission without interference." ended the mission as an
  "Astounding Victory" at 10:30, "in a peaceful manner", 300 prestige
  and no shot fired *(seen, not traced)*. The script reads the
  first ship of the platform's slot (5) for the peace: offered after it was
  destroyed, it faults on the null (0xC0000005 at `Uni_2Promises.scr`
  +0x4617) and the game ends *(from the code)*.
- **Nor Iron Bars A Cage** (`Uni_3IronCage`): two ISC freighters
  (FSPh-115, FSPh-116) with two police ships (POL-3, POL-12) make for
  the planet; one holds the prisoners. Its lines say the prison
  freighter is taken by holding it with the tractor beam and boarding
  it, then escorted out of the system; its secondaries capture the
  other freighter, with ISC technology, and destroy the cruisers
  *(seen, not traced)*. The frigate starts among asteroids by a ringed
  planet with a dust cloud: the helm's follow before anything is
  targeted steered it into the planet, turned about (the keypad's +) it
  met an asteroid, and left to fly on it went off the map. T didn't
  reach the freighters from the start, more than 130 away. Fixed
  inputs don't get it to the freighters; that needs steering that sees
  what's ahead. The ship starts at (-700, 100) in a ring of asteroids
  100 apart, open to the east between (-500, 300) and (-500, -100),
  with a dust cloud on each; the freighters are near (550, 975), the
  police beside them, the planet (System 17x.3y, relation 3) at (800,
  -1200) with two DefSats. Steered by clicks on the view round the
  asteroids ([battle.md](battle.md#the-pilot)), the frigate left the
  ring and reached the freighters unharmed *(seen, not traced)*.
  The mission's script (`Assets/Scripts/Uni_3IronCage.scr`, a DLL;
  addresses at its own base, 0x10000000) keeps its lines in a table of
  strings (0x10055600, 16 bytes each, shown by 0x1000a5d0) and takes the
  game's news of a ship through one dispatcher (0x10007c50), by a code:
  1 to a handler whose lines are of ships destroyed (0x10002390), 2 to
  one of ships captured (0x10002750), 4 to one of ships leaving the
  system (0x100029f0), 8 to one with a single line (0x10003050). Each
  tells the freighters apart by a number the script gives them (+0x190,
  read at 0x1000e650): 400 the prisoners', 401 the supplies'. The prison
  freighter destroyed is "Freighter destroyed. We have failed." and the
  mission lost (0x10002615); captured, "We have control of the
  prisoners. Let's escort them out of the system."; leaving the system
  while the player's tractor beam holds it, "Tractor beam is holding.
  We'll be able to board at our leisure. Primary objective
  accomplished.", and once ours, "The prisoners have safely left the
  system"; code 8 for it, "They've transported the freighter down to
  the planet" and the mission lost *(from the code)*. What codes 1, 2, 4 and 8
  are in the game is judged from these lines, not traced in the
  program. Played with a battleship, the boarded freighter's health
  fell to 0.39 after three boardings and the script took the destroyed
  branch for the prison freighter (watched at 0x10002625 in one run;
  each boarding run, of either freighter, lost the same way), though
  the debriefing told of a trial *(confirmed)*. Which freighter holds the
  prisoners, and what destroys it, isn't known. Held by the tractor
  beam alone it isn't hurt, but the two ISC cruisers wore the
  battleship down while it held it ([battle.md](battle.md#the-pilot)).
  The freighters' names change from one save to another (FSPh-115 and
  FSPh-116, FSPh-126 and FSPh-115) *(seen, not traced)*.
- **A Thief In The Night** (`Uni_X4M1AThief`): offered after Convoy
  Escort's "Victory" at 1,550 prestige (raised to 30,000 for the run),
  where the campaign's list (`ISC-Fed.mct`'s `[Missions]`) has
  `Uni_4Resolve` after Iron Cage: which story mission comes next isn't
  only the list's order *(seen, not traced)*. Its goals, from its text:
  steal at least three of the ISC's crewless transports by boarding
  them, and defeat the one ship guarding them. Four transports ("ISC
  Transport #1" to "#4", at (-400, 0), (100, 600), (500, 0) and (100,
  -600)) each have an ISC Defense Platform 100 nearer the middle, and
  the cruiser CA-8 Sheriff (I-CA) guards them; the player's fleet
  starts at (-1100, 725). Each transport boarded is taken at once
  ("Objective complete. Target Captured"; "We have control of the
  freighter. We're sending it out of the system"), its relation turning
  to the player's. A battleship's 15 marines take three; the fourth
  found none to send. Won with three battleships, the pilot boarding
  three and fighting the rest: "Congratulations. You were asked to
  capture at three ISC freighters and you complied", 225 prestige and
  a bonus of 360, at 23:25 ([battle.md](battle.md#the-pilot)).
- **Cuckoo's Egg** (`Uni_X4M2ACuckoo`): offered after A Thief In The
  Night once the two wingmen were traded in at the Federation base
  (SUPPLY, TRADE IN) and the battleship USS Richards (F-BB) moved on
  alone at 15,226 prestige; on the other moves tried it wasn't
  *(seen, not traced)*. Its goals, from its text: a lent destroyer,
  506 Pompey, lures the ISC cruiser CL-17 into the asteroids, where it
  can't see; the player meets the freighter FSPh-122, brings its
  shields down, beams an intrusion team aboard, beams it back once the
  equipment is altered, and leaves the system; the cruiser destroyed,
  disabled or captured, the freighter destroyed or the flagship seen
  each end it ("Mission aborted"). The battleship starts near (-1430,
  1110) going west, the freighter near (1060, 1160) going south at
  about 85 a thousand frames, the asteroids between x -300 and 1100, y
  -400 and 700. Run past (-400, 1600) it met the freighter unseen by
  frame 88,400, the cruiser lured away. Taken by marines, the freighter
  was captured ("Objective complete. Target Captured") and the mission
  aborted at once ("Mission aborted.", the debriefing's "You had bad
  luck"). Beamed over instead: once a volley of one bank of three
  Phaser-1 had brought the facing down ([battle.md](battle.md#the-pilot)),
  the transporters (N), BEAM OUT (50, 427) and ENERGIZE (62, 380) three
  times at range 4 gave "The intrusion team is in place", "They've found
  the equipment. The operation has begun" and, by frame 90,900,
  "Operations complete. We can now retrieve the team and leave the
  system". BEAM IN (148, 427) and ENERGIZE brought nobody back with the
  facing up again at range 4.5 to 10; slowed to the freighter's speed
  (A, eight times) and after another volley (Z) at range 4, "The team
  has returned to the ship". Its target dropped (`\`) and the keypad's
  * pressed again to let go of the follow, the battleship ran south at
  full speed (S) and the battle ended at 98,190: "Congratulations. You
  were asked to complete a difficult and tedious assignment, and you
  did it well", 300 prestige, 15,526 after *(confirmed)*. The steps from
  the boarding on were inputs fixed in advance, the pilot held.
- **All Doors Must Open** (`Uni_X4M3ADoors`): offered after Cuckoo's
  Egg's win, after some moves on the map. Lost there; won later from a
  copy of Operation Tyr's save with it named (below). Its goals,
  from its text: meet a rogue ISC admiral's heavy cruiser, Alcibiades
  (I-CC), at the system's planet, hail it and hear its offer. The game
  runs the script loaded at 0xcc0000 in that run, not where it asks
  to be (0x10000000, OSSpecific98.dll's); its lines are numbered as in
  its own string table. What the script does *(from the code)*:
  - The cruiser is ordered to the planet and told to report coming
    within 37 of it (0x10004f30), and once a timer finds the planet,
    to orbit it (0x10004f90: 20 and 5, what they are not traced). The
    player's ships are told to report within four times the map's
    smaller side less 5 (0x10001500). Arrived, the player hears "We've
    reached the planet. Now we have to wait for the ISC to arrive"
    (line 0x6b); the cruiser's arrival is "The ISC ship has arrived at
    the planet" (0x69), and only after it does a hail get anything
    but "No response". "We can now hail the ISC on a secure channel"
    (0x6a) needs the player within 20 of it as well (0x100014c9).
  - Any hurt between the player's side and the cruiser's
    (0x10002430, 0x10002480) starts a war unless a deal has been made
    (0x10001550): the cruisers' timer is set for one unit (0x10001440),
    and then "Seven ISC heavy cruisers have just entered the system"
    (0x61). Captured, the cruiser gives the codes (0x59 to 0x5b);
    destroyed uncaptured, "There goes our chance" (0x5c).
- What was seen there *(seen, not traced)*: 37 counts as 370 in the
  world's units (the cruiser's arrival came as it passed 370 to 368
  from the planet's middle). Left alone, the cruiser comes in from
  (1025, -472) and from about 467 out goes round a circle some 66
  across its middle at (347, -274), every 3,000 frames, never nearer
  the planet than 376: in 60,000 frames it never arrived. Fired on, it
  left the circle and arrived at once, but the cruisers came some 800
  to 1,000 frames later, and one boarding by the battleship's marines
  didn't take it; the cruisers then destroyed it. Held by the tractor
  beam it fired on the player (a war again). The panel's BEAM STRENGTH
  bar fills only after ENGAGE, some 550 frames at strength 1, and the
  beam held once it was full with the cruiser within about 4.3. Run
  out of the system instead, the mission ended at 1:36: "Defeat. You
  were supposed to reach the ship and hear its offer. You didn't show
  enough patience to do that. Next time, try hailing the ship", no
  prestige lost. The next move offered The Grim Resolve
  (`Uni_4Resolve`).
- Named in a copy of Operation Tyr's save, flown by the Federation's
  USS Richards (health 0.25), it was won. The script's own checks
  *(from the code)*:
  - The player's arrival is decided by the handler at 0x100024e0: one
    of the player's ships (100 to 102) within 37 of the planet (400).
    It plays "We've reached the planet" (0x6c) if the cruiser is
    there, else 0x6b's wait.
  - The hail is the script's own menu (0x10004b50), nodes of codes
    and lines. Hail (code 0x18) answers by range: beyond 20, "No
    response. They want to talk on a secure channel. We'll need to get
    within 20,000 kilometers" (0x20). Within it, the greeting (0x22,
    0x23), and a timer of 6 for the cruisers is started (0x100011f0).
    The menu's second item (code 0x16) is only "No response." (0x21).
  - Offered, Accept (code 0x14) gives the empire's data (0x2b to 0x31)
    and sets the deal (state 3). Reject (code 0x15) answers 0x32 to
    0x38 and starts the war (0x10001440).
- The runs *(seen, not traced)*:
  - The cruiser's arrival ("The ISC ship has arrived at the planet")
    came at about frame 29,950 in each run that looked, with it some
    390 to 410 from the middle by the survey, so its circle didn't keep
    it off. Why the earlier run's never came isn't known. It held
    station about 38.7 from the middle, circling some 2 across.
  - The planet held with `-follow 29700 '#1026'` and S eight times, the
    helm flew in at speed 5 and rammed it at 2:45 ("Defeat"). With A
    five times, 30 frames apart, from 32,890, it stopped at the HUD's
    17.2 (34.0 from the middle); "We've reached the planet" came at
    18.8.
  - The cruiser lay across the planet. Followed, the helm flew through
    the planet and the ship was destroyed ("Mission failed"). Put in
    orbit instead (the keypad's . with the planet targeted, S twice),
    the ship circled 270 to 335 from the middle, spiralling in. It
    passed within 9.7 of the cruiser at frame 50,000 (within 20 from
    about 47,800 to 52,300).
  - The pilot's hail clicks (85, 212) hit Demand Surrender here:
    "No response." twice. By hand, after targeting the cruiser:
    communications (183, 114), Hail (85, 188), then each answer's top
    item (85, 188): Request Details, About the Offer..., Respond to
    Offer, then Accept Offer or Reject Offer below it (85, 212). Clicked
    some 130 frames apart; left a few hundred frames, the seven cruisers
    came ("You took too long").
  - Accepted, as the Federation: "Devastating Defeat! … You're being
    held for court martial" at 11:36, -75 prestige.
  - Rejected: "The Federation does not betray its allies", then the
    seven cruisers. The ship was lost turning away (the helm's
    high-energy turn, then S), but at 10:45 the mission was a "Victory!
    I commend you on refusing the ISC's treacherous offer, but … You
    should have boarded their vessel and taken the codes by force",
    225 prestige. After DONE the map showed the Dreadnought USS Wallace
    at 20,801.
  - The result function (0x10001840) gives the Astounding Victory
    (0xc) when the capture handler (0x10001b20) has set its flag and
    the offer was never accepted, so no hail is needed
    *(from the code)*.
  - Tried as the damaged USS Richards, by boarding with the pilot,
    first alone and then after unshielding *(seen, not traced)*.
    The first shot starts the war. Cassius stayed at full health,
    with 12–15 on the shield facing us, until the seven cruisers
    arrived at about 49,500 and the ship was lost at about 50,400, so
    no marines crossed. SUPPLY and SHIPYARD did nothing on the map
    before the mission, so the ship could not be repaired first. Not
    won.
- **The Grim Resolve** (`Uni_4Resolve`): offered after All Doors Must
  Open. Its goals, from its text: drive a captured ISC freighter
  loaded with anti-matter, FSPh-124, into the shipyards and destroy
  them; then find the ISC base on the planet, "System 21x.5y III" at
  (-100, -300), beam an infiltration team down and hail the base to
  give it orders. Its script, loaded at 0xcc0000 as Doors' was
  *(from the code)*:
  - The comms menu with the freighter targeted gives Destruct (line
    0x12); the science officer warns to be 30 away first (0x11:
    "300,000km"), and "All Docks destroyed or captured. Primary
    objective complete" (0x2d) comes with the last dock.
  - The player's ship, told by the game that the deep scanners have
    come on (its byte +0x18c, 0x10009740), says "Beginning scan..."
    (0x41) after a pause (0x10002800), then checks once a second
    (0x10002610): with its target the planet and under 10 from it,
    "We have located the location of the ISC base on the planet"
    (0x25). A transport onto the planet then puts the team in place
    (0x10002840; lines 0x26 to 0x28 by the player's empire), and a
    hail of the planet offers "Raid Data Banks" (0x29). The team's
    end is either "they've found and killed the infiltration team"
    (0x2b) or the data retrieved before they're caught (0x2a), with
    "Secondary objective complete" (0x2e).
- What was seen there *(seen, not traced)*: escorted by the pilot to
  frame 150,300, the freighter steers itself into the yards (their
  middle near (-150, 500)); the pilot then held, the target dropped
  (`\`), the follow let go (the keypad's *), the battleship turned (the
  keypad's +) and run out at full speed (S), and at 152,000 the
  freighter targeted again and Destruct chosen from the comms menu
  ((183, 114), then (85, 212)), more than 300 away: three docks and
  CC-3 went. A fresh pilot from there fought CS-3 and the last dock,
  gone by 172,111, then went for the planet. The planet has ten
  photons. Fired on from 79 in to 17 from its middle, it didn't answer
  until the ship came within about 0.2 of its surface (the range the
  panel gives, 17 from the middle), and the ship was lost within 20
  frames there; whether to the photons or to striking the planet isn't
  known. Not fired on, it never fired: followed in (the keypad's *)
  and stopped (A) at 6.4 from its surface, the deep scanners on (I)
  gave "Beginning scan..." about 900 frames later and the base about
  1,000 after that, the script's range then 0. The transporters (N),
  the team's BEAM OUT icon (50, 427) and ENERGIZE (62, 380) sent
  nobody from 6.4; from 4.4, "Infiltration team in place". The comms
  menu then held only Raid Data Banks, at (85, 212): "Affirmative,
  working", the data and the team lost, and the secondary objective
  complete. The battle ended about 1,500 frames after the raid:
  "Astounding Victory. A well fought mission. The ISC shipyards are in
  flames, and we were able to gather some very useful information due
  to our infiltration teams sacrifice", 300 prestige at 22:21, 15,826
  after *(confirmed)*. The planet's photons armed once the base was
  found (the target panel's "0-64") but weren't fired at 4.4.
- **Smuggler's Blues** (`Uni_X1M1ASmuggler`): offered on the second or
  third move after The Grim Resolve, played from the auto-save that
  mission's win left, loaded. Its goals, from its text: search the
  three freighters ("Large Merchant Ship", all three) on their way to
  Space Station K-8 at (900, 100), and seize any smuggler. Its script
  *(from the code)*:
  - With the deep scanners on (I, "Scanning...", line 0x30), a freighter
    targeted under 20 away is named for what it carries (0x10002660):
    the team 3 ship "Artifacts Smuggler" (0x20), team 4's "Drug
    Smuggler" (0x21), team 2's nothing (0x22); farther, "We'll need to
    be within range 25" (0x23), though the check is 20.
  - The drug smuggler hurt by the player brings the Orions in (0x100055e0
    to 0x10005c90, 0x2d); hurting the artifacts smuggler doesn't.
  - A smuggler captured (0x25, 0x26) or destroyed (0x29, 0x28) sets a
    flag each way (+0x104c0 to +0x104c3), and the debriefing reads the
    captured one first (0x10002c80): a smuggler captured and then lost
    still counts as captured.
- What was seen there *(seen, not traced)*: the freighters start at
  (-126, 100), (-235, -565) and (-141, 956); the scans named 1027 the
  artifacts smuggler and 1028 the drug smuggler, 1026 being the
  innocent one, with the ship's name changing to say so. The pilot
  boarding them in turn (`-board`, with `-unshield 6`) took the drug
  smuggler by frame 44,536, but the Orion Enforcer Lord it called in
  destroyed the prize within about 1,500 frames, with the battleship
  held. Without a shot, no marines got across in 24,000 frames. The
  artifacts smuggler boarded first was destroyed by the volleys
  meant to bring its shield down, and the drug smuggler then taken
  (frame 47,137); the battle ended at 47,280: "Astounding Victory",
  "I would be happier if you had captured the artifacts smuggler ...
  Outstanding! You seized a huge shipment of the Venus Drug", 300
  prestige at 9:05, 16,126 after *(confirmed)*. Once, from a snapshot
  just after the drug smuggler's capture, a fresh pilot sending
  marines to the artifacts smuggler ended in an access violation in
  the game at frame 44,920, which the run before had passed; why isn't
  known.
- **Trial Run** (`Uni_X1M2Trial`): offered on the third move after
  Smuggler's Blues (the second offered Convoy Escort and Patrol, which
  can be passed over); its ACCEPT clicked before the new list shows
  takes the old list's first mission instead. Its goals, from its text:
  escort the Prison Transport, with the drug smuggler aboard, from
  (-1220, 100) to the Penal Colony at (1300, 100), four Escort Ships
  alongside; Orions are expected *(from the code)*. The
  pilot escorting it (`-escort "Prison Transport"`) kept within about
  4 at its 16, fought off one Orion ship (1032) between frames 78,335
  and 79,739 while a second, Cataclysm, stayed off, and the battle
  ended at 89,340: "Astounding Victory. Good work! The criminal
  largely responsible for the recent drug problem will now be brought
  to justice", 300 prestige at 9:51, no ship lost, 16,426 after
  *(confirmed)*.
- **Poison** (`Uni_X1M3Poison`): offered after three moves from Trial
  Run's win. Its goal, from its text: capture or destroy the Drug
  Factory at (500, -300), with the ISC battleship BB-3 Eternal Peace
  beside it, four Sungliders (relation 4) at about (500, 0) and the
  ally 2154 Kali. The script's lines name the factory for what it is
  on a scan, and the Sungliders as what the drug is made from
  *(from the code)*.
- What was seen there *(seen, not traced)*: on the straight way to the
  factory the ship was lost each time at about frame 68,000, the hull
  gone in under 100 frames, whether fighting the battleship, firing on
  the factory or going to board it. That was in the dust cloud near the
  asteroids at (100, -100), so asteroid collisions *(inferred)*: by
  (100, -350) (`-via`), the ship came to the factory unhurt. Boarded
  (`-board`, `-unshield 6`), one party of marines went across at frame
  69,850 and didn't take it, and the ship was lost beside it at 89,160.
  Approached and fought (`-approach`), the factory went down by frame
  78,300, the ship unhurt: "Astounding Victory.
  Congratulations, Commander. You've shut down the drug operation", 300
  prestige at 8:08, 16,726 after *(confirmed)*.
- **J'Accuse** (`Uni_5Accuse`): offered after Poison's DONE, a move
  up one hex (MISSIONS, then ACCEPT). Its goal, from its text: with an
  allied cruiser (a Romulan, R-KHK, in the run won), get through the
  ISC blockade, remove the jamming devices and talk to the Organians;
  destroying the ISC fleet is a secondary goal. The player starts at
  (-1,600, 1,200), Organia (relation 3, flags 0xb) is at (1,500, -500)
  with ISC defense platforms (DefSat, neutral, relation 5) at
  (1,500, 0) and (1,500, -1,000), ISC destroyers about, and a field of
  objects between, x -300 to 300 *(seen, not traced)*. The script's
  lines: reached with the jammers up, "No response from the planet ...
  Transmissions are being jammed"; with both gone, "Jamming field
  destroyed ... We can now contact Organia"; then the ISC demand that
  the two allies fight, which the ally gives in to unless talked round
  *(from the code)*.
- What was seen there *(seen, not traced)*: firing on a platform turns
  the ISC destroyers hostile ("6 hostile" at once); with the jammers
  gone and the pilot fighting on, the ally turned on the ship too and
  it was lost each time, the debriefing "Defeat ... we haven't exposed
  the ISC to them". Coming within 30 of Organia's middle did nothing;
  flying round it the ship rammed it until the pilot read how far
  things reach (+0x2c). Won with the deep scanners on (I) and the pilot
  attacking the platforms by (-900, -900) (`-attack DefSat`, `-via`),
  then approaching Organia (`-approach`); at range 31 the pilot was
  stopped, Organia targeted (`-target`) and hailed from the
  communications panel ((183, 114), then Hail (85, 212)): "Organian:
  We understand you are distressed", the player's accusation and the
  Organians' answer, "Mission complete", the ISC's hail, and the
  session closed by itself. "Astounding Victory! Congratulations on
  getting through to the Organians", 300 prestige at 17:29, no ship
  lost, 17,876 after, and the player promoted to Captain with 250
  bonus prestige *(confirmed)*. The record after DONE names
  `Uni_6Immunity` next.
- **Diplomatic Immunity** (`Uni_6Immunity`): offered after any one
  move from J'Accuse's win. Its goal, from its text: beam a rescue team
  to the sabotaged Starbase 22 and bring it back with the survivors,
  then destroy the starbase before the ISC take it and leave the
  system. The player starts at (-1,100, -1,000), the starbase
  (relation 4, reaching 57) is at (-400, 300) among asteroids, with
  three disabled allied ships about. Four ISC cruisers (CC-1, CC-2, CC-3 and
  CC-6) arrive about 13,000 frames in, near (70, -65) *(seen, not traced)*.
  The script's communications menu for the starbase holds DROP SHIELDS
  and SEND DESTRUCT CODE, and the dust can make either fail ("Failed...
  We should try again"); a transport of the rescue team after its work
  is done gets "We've already completed our mission here"; the
  engineers rig the autodestruct only once beamed back *(from the
  code)*.
- How it was won *(confirmed)*: the pilot approached the starbase
  (`-approach "Starbase 22"`) to range 30, the helm followed it
  (`-follow`), circling 0 to 7 from it at 27.5. Its transporters (N)
  offer Spare Parts (27, 427), the rescue team (51, 427, its hint
  "Marine(s)", the rescue team in this mission) and Engineers (75, 427); with its shields up nothing
  went, at any speed or alert. From the communications panel ((183,
  114), opened while the starbase was targeted) DROP SHIELDS (85, 190),
  then the rescue team and ENERGIZE (62, 380) every 80 frames: "The
  rescue team is away", "The rescue team has finished its operation";
  shields dropped again (three to five presses), the team's BEAM IN icon
  (148, 427) and ENERGIZE: "Primary objective complete. We now need to
  destroy the base and leave the system". The selection clears after
  each beam, so the icon was clicked again before each ENERGIZE. The
  engineers went over and came back the same way ("Engineering team
  away", "The team is back aboard", "The engineering team has rigged
  the base's autodestruct to a pulse signal"). The follow let go (the
  keypad's *), SEND DESTRUCT CODE (85, 212) every 200 frames: one
  "Failed", then "Starbase destroyed. Secondary objective
  accomplished", the ship clear of it and its hull no worse. The pilot then flew
  west past the map's side (`-via -2500 -400`; a place inside 30 of the
  side counted as passed before the side was crossed): "Astounding
  Victory! Congratulations on a job well done", 300 prestige and 300
  bonus at 14:54, none lost, 18,476 after. Left fighting instead, the
  pilot turned on the four cruisers and the hull went from 0.58 to
  0.25 in 1,300 frames. The record after DONE names `Uni_X5M1AMoon`
  next.
- **Orion Moon** (`Uni_X5M1AMoon`): offered on a move (the hex at
  (350, 345)) made 17,000 frames after the auto-save after Diplomatic
  Immunity was loaded. Its goals, from its text: destroy the Orion
  installation on the planet's moon and defeat the Orion ships
  blockading the planet. The base, "Moon", reaching 80, is at (500,
  100), with orbital weapons platforms ("DefSat") at (500, 300), (300,
  100) and (500, -100), an O-DN2 "Enforcer Lord" and "Prigger"; the
  ships the base launches are named Boxman or Bandit *(seen, not
  traced)*. What the script does *(from the code)*:
  - A hit on the base (its id in the script 200) is undone (0x10003c58)
    unless the Orion side's open flag (+0x104c0) is set; with it set the
    hit destroys it: "The moon base has been destroyed" (0x10003c77).
  - The flag is set when the ship the base launched (an O-LR1, id 204)
    is destroyed: the base launches another ("the moon base just
    launched a vessel", 0x10003920) and starts a timer of half a unit
    (0xfa0, 0x10001b67) that clears the flag. A second timer (0xbb8)
    launches without opening it.
  - The platforms (ids 201 to 203) are counted as each is destroyed:
    "An orbital weapons platform has been destroyed", and at three "All
    orbital weapons have been destroyed" (0x10001b91).
  - The science officer's hint ("The moon base is heavily shielded.
    However, it is vulnerable while it launches a ship") comes once,
    from a check every 0.75 units on the player's ship that some value
    of its systems is the base's id (0x10002110); it sets the player's
    side's flag, not the base's. Which value, and what turns the check
    on, isn't traced.
- How it was won *(confirmed)*: weapons first in the energy panel's
  order (the panel's icon (183, 195), its second box (25, 72) clicked
  four times), photons NORMAL (64, 431), and the pilot attacking
  Prigger, the platforms and the base (`-attack`), orbiting the base
  once it was the target: Prigger destroyed by about 34,500, the
  platforms by 44,000, the base worn to 0.00 but whole, and the
  battleship at 0.48. Within about 105 of the base's middle the ship
  lost 0.18 in a frame; the orbit kept it 140 to 145 out, unharmed for
  39,000 frames. From 51,000 the photons OVERLOAD (64, 453) and the
  pilot orbiting the base and attacking Bandit (`-orbit Moon -attack
  Bandit`): at NORMAL or OFFLINE Bandit stayed at 0.98 to 1.00 for
  15,000 frames, the phasers holding 1 or 2 of 18 and Bandit only
  passing within range 5. Overloaded, its close passes took it to
  0.45, 0.30 and 0.26 (once 0.45 to 0.75 within 11 frames, not
  understood); at 108,962 it died, the pilot turned to the base and
  fired at once, and the base was destroyed: "Astounding Victory! Well
  done! You completely smashed the Orion blockade", 300 prestige at
  45:44, none lost, 18,776 after. The Enforcer Lord was never fought.
- After DONE the auto-save isn't written at once: a copy of the save
  folder taken 6,000 frames after Orion Moon's DONE, loaded, held the
  campaign from before it (18,476 prestige) *(seen, not traced)*.
  SAVED GAMES (712, 38) and SAVE (401, 455), over "Auto Save", kept it.
- **The Pyre** (`Uni_X5M1FPyre`): offered on the first move after
  Orion Moon's win (the hex at (280, 385) after MAP). Its goal, from its
  text: scan the planet, which sits on an old weapons dump under the
  Orions' base, then beam a detonation device into the dump. The player
  starts at (0, 1,100) and the planet (1025, unnamed) is at (0,
  -1,100), with "DefSat" platforms at (200, -1,100), (0, -900) and
  (-200, -1,100) and the O-DN2 "Enforcer Lord" at (-82, -300), which
  came north; "Freedom" appeared at (300, -920) by 151,900 *(seen, not
  traced)*. Its script, loaded at 0xcc0000 *(from the code)*:
  - Told the scanners are on (0x100022c0, its argument true), the
    player's ship starts a timer of 0.75 units, once: unlike Orion
    Moon's, its handler (0x10002300) doesn't start it again. Then, with
    the ship's target the planet (its id in the script 200), beyond
    range 20 the science officer says "We'll need to be within range 20
    of the planet in order to scan it" and nothing more; within it the
    found flag (+0x104c0) is set: "I've pinpointed the location of the
    old weapons stockpile" (line 0x14). "Scanning..." (0x10002ba0) comes
    as the scanners go on.
  - A transport of kind 10 (0x10002bc0) onto the planet with the flag
    set starts the base's end (0x10002b80, the timers 0x3eb to 0x3ed);
    onto the planet without it, "without the precise coordinates ... we
    were unable to set off an explosion large enough", and onto anything
    else, "probably not the best target": either ends the mission
    (0x10017bc0). Other kinds are let be.
- How it was won *(confirmed)*: the energy panel as for Orion Moon;
  red alert, the planet targeted and the helm following it (`-follow
  145600 "#1025"`), and S pressed 31 times, a step of speed each, to 25.
  It passed the Enforcer Lord, and lost a photon tube and a phaser on
  the way in past the platform at (0, -900), to what isn't known. At range 8.9 the helm's orbit (the keypad's .)
  took it round the planet 140 from its middle, the panel's range 4.7.
  The scanners, first turned on (I) from range 50, had found nothing;
  pressed twice there (off, then on) they found the dump some 700
  frames later (the handlers watched with `-watch`). The transporters
  (N): the first BEAM OUT icon (27, 427) beamed kind 2, which the script
  lets be; the second (51, 427) with ENERGIZE (62, 380) beamed the
  device, kind 10: "Astounding Victory. Congratulations! With the
  Orion base destroyed, we can take back control of the area", 300
  prestige at 17:17, none lost, 19,076 after. The script names
  `Uni_X5M2Sake` next. The pilot's steering by clicks only circled at
  range 170 from the platforms, the planet still targeted (the camera
  turns to a target, and its DeSelect didn't drop it).
- **For Enyl's Sake** (`Uni_X5M2Sake`): offered on the second move
  after The Pyre's win, from its save loaded (the first, onto the hex
  at (275, 300), offered Convoy Escort and Patrol, passed over by MAP
  and the move back to (275, 385)). Its goal, from its text: find out
  why the Orions are gathering at the system, and keep an eye on its
  reckless defenders. The Orions are neutral (relation 5): the "Orion
  Flagship" at (100, 100) with Aces and Eights, Rowdy, Prancer and
  Patricoe close round it; the planet (1030) at (100, -1,200) with 524
  Ares and 473 Tanabe, allies (relation 2); the player starts at (-300,
  -700) *(seen, not traced)*. Its script, loaded at 0xcc0000 *(from the
  code)*: with the scanners on, a check every 0.75 units (0x10002680)
  that the ship's target is the flagship (id 200) says "We'll need to be
  within range 15" (line 0x27) beyond that range, and within it sets a
  flag (+0x104c6) and gives the medical officer's report of Rigellian
  Fever aboard (0x28). The lines are in `Uni_X5M2Sake.scr`'s own table,
  so its ids aren't Orion Moon's.
- How it was won *(confirmed)*: no red alert; the flagship targeted
  and followed (`-follow 37010 "Orion Flagship"`), S pressed 15 times,
  then A 16 times from range 10 and the scanners on (I): "Scanning..."
  and the fever report within 2,000 frames, the ship stopped alongside
  the flagship (the panel's range 0.0). The communications panel
  ((183, 114)), HAIL (85, 212) and, to the captain's question, YES (85,
  190): "Astounding Victory! Congratulations. You have just won us a
  very valuable prize - an edge against the ISC", 300 prestige at
  10:50, no damage done or taken, 19,376 after. The planet's REQUEST
  PERMISSION wasn't needed. Whether the scan first changes the hail's
  answers isn't known *(inferred from its lines: "Look, if you just
  scan us you'll see I'm telling the truth")*. The script names
  `Uni_7BattleGrave` next.
- **Battle At The Grave Of Thoughts** (`Uni_7BattleGrave`): offered on
  the first move after For Enyl's Sake's win, from its save loaded,
  onto the hex at (355, 345). Its orders: take three ISC reeducation
  stations with boarding parties, call a transport to each to carry
  the prisoners out, and, as a secondary, destroy the ISC's listening
  post. The player's battleship starts at (-1,100, 0) with two Gorn
  cruisers (relation 2); the ISC (relation 6) have three "Reeducation
  Camp"s at (500, -600), (0, -100) and (500, 400), their listening
  post at (500, -100), cruisers CM-9 and CM-10 at (1,184, 0) and
  (1,184, -183) and the command cruiser CC-5 Solidarity at (1,423,
  -97); the player's own listening post, the transponder, is at
  (-1,400, 200), and transports come in at (-1,400, 300) *(seen, not
  traced)*.
- Its script *(from the code)*: its lines are string objects at
  0x10061650 on, 16 bytes each, a line's id its offset over 16 (0x54,
  "captured the first space station", at 0x10061b90); they're given
  with 0x100110c0 (0xcd10c0 loaded). The transponder's communications
  menu (built at 0x1000a010, by the mission's state) holds LOAD
  MARINES, Request Cruiser and, while a station is taken and not yet
  emptied, Request Transport. LOAD MARINES (choice 0x25, 0x10009ac9)
  loads marines only within range 5 (the float at 0x1004c450), else
  "We need to get closer"; Request Cruiser brings a Gorn cruiser, but
  no more than two at a time ("The fleet doesn't want to send more than
  two cruisers at a time", line 0x37). A transport hailed offers GOTO
  STATION. The capture handler (0x10003440) tells the stations by
  their script ids: 300 the first, 600 the second (the camp at (0,
  -100)). The prisoners' escape from each station sets its own flag
  (+0x183, +0x188, +0x18d, at 0x10003952, 0x10003985, 0x100039b8), and
  only those three together end the mission won ("That's all the
  prisoners accounted for. Mission complete", 0x5b); a station
  destroyed loses its prisoners ("All prisoners have been lost",
  0x6a) and its flag is never set. A transport lost before two
  stations are emptied ends it ("too many prisoners left to rescue
  with only one transport", 0x7a), and so does the transponder lost
  (0x73).
- Tried and lost *(seen, not traced)*: the battleship came to it at
  health 0.35, the damage of earlier missions (SUPPLY is off away from
  a base, and the Federation's are some eight hexes away). Fighting
  CC-5 and its reinforcements with the pilot, the battleship was
  destroyed at 15:48. A station taken while the ISC fleet was still
  whole was destroyed by it before the transport, called at once,
  reached it.
- How it was won *(confirmed)*: the transponder targeted and followed
  (`-follow 41010 "#1034"`), S ten times, then A sixteen times from
  range 10: stopped at range 4.4, LOAD MARINES (85, 190) gave "Marines
  are being loaded onto our ship" and 32 on the security panel. The
  battleship then waited there. The Gorn cruisers destroyed CM-9, CM-10
  and the ISC listening post ("The ISC will no longer be able to call
  for reinforcements. Secondary objective completed"), but were both
  lost to CC-5 and the reinforcements it had called (CM-8 Asgard, CM-1
  Truth). Two cruisers then requested (Request Cruiser, (85, 212),
  twice) came in at the transponder as the ISC came west, and
  destroyed CM-8, CM-1 and CC-5 ("Flagship terminated") by frame
  94,000, both surviving. With no enemy ships left, the pilot boarded
  the camps in turn (`-board "#1030" -unshield 8`, then 1031, then
  1029), each taken with no damage taken (in an earlier try, the
  security panel's CONTROLLING RACE showed 16 of ours aboard falling
  to 2 as the defenders' count fell to 0); the
  transport was requested after the first, and once in, targeted by
  its number and sent with GOTO STATION (85, 212). Each transport
  loads one station and leaves by the map's south edge, stopping at
  (-122, -3,539), out of the target key's reach; Request Transport at
  the transponder again (targeted from range 206) brings a new one in
  at (-1,400, 300) ("F-41232", then "Large Freighter", then "Title
  Inside"). The third load out: "Astounding Victory! Congratulations.
  This was an extremely difficult mission, and you handled it
  perfectly", at 1:38:48, 300 prestige and 300 more as a bonus, no
  damage taken, 19,976 after. The script names `Uni_8Hammer` next.
- Seen on the way *(seen, not traced)*: after boarding, the helm
  stays following the station (the helm panel's button at (120, 173)
  lit), and the ship circles it; the pilot's steering then only
  circled too, at any speed. The keypad's * (follow) pressed again
  left the ship on a straight course. The helm panel's turn buttons
  are high-energy turns ("CHANCE FOR HET: 50.0"): the first turned the
  battleship about 146 degrees, and after a second the ship was gone.
  Flown on with nothing to follow, the ship left the system ("Mission
  incomplete").
- **Dropping The Hammer** (`Uni_8Hammer`): offered on the fifth move
  after Battle At The Grave Of Thoughts' win, from its save loaded
  (the first, onto the hex at (275, 300), offered Patrol; the next
  three none), back onto (275, 300); from then on any move offered it
  first, so there was no going back to a base to repair. Its mission
  list shows only while MISSIONS is lit, a few thousand frames after
  the move. Its orders, from its text: draw out the ISC's echelons,
  which come in wedges with PPDs and plasmas, destroy them, then bomb
  the planet's installations; or take the planet with marines, after
  which the ISC surrender. The player's battleship starts at (-1,300,
  200) with two Federation allies, 2252 Franklin and 2151 Ares
  (relation 2, with fighters); the ISC (relation 6) have the planet at
  (0, -500), two "DefSat"s at (-400, -500) and (400, -100), and three
  cruisers at about (1,300, 300).
- Its script *(from the code)*: each ISC cruiser destroyed is counted,
  and every third adds one to a second count; while that is under two,
  more ISC ships warp in. The planet taken, or its bases destroyed, sets
  a flag of its own; the outcome looks at both. The allies' comms offer
  HAIL and DEFEND ME; ATTACK PLANET and CAPTURE PLANET belong to a
  later state of their menu, not reached here.
- Tried and lost *(confirmed)*: the pilot boarding the planet (`-board`
  on its number) closed on it unharmed to range 14, where its guns took
  the battleship (0.39) to 0.21 in 13 frames and destroyed it:
  "Devastating Defeat", 75 prestige lost.
- How it was won *(confirmed)*: the battleship held still at its start.
  The allies and their fighters destroyed both DefSats and the first
  three cruisers; three more came in (CA-12 Witness, DDG-3 and the
  dreadnought DN-1 METRO). Both allies were lost by frame 150,000,
  leaving only Witness (health 0.32), which came for the player; the
  pilot destroyed it without taking damage. Then the pilot flew at the
  planet and circled it at range 23 to 24, firing, out of its guns'
  reach: the planet from 1.00 to 0.44, and "Astounding Victory! Well
  done. You have destroyed all ISC ships in that system and destroyed
  their major bases", at about 1:02, 300 prestige, 20,276 after. The
  script names `Uni_9C1Welcome` and `Uni_9A1Tyr` next.
- **Operation Tyr** (`Uni_9A1Tyr`): offered on the second move after
  Dropping The Hammer's win, from its save loaded, whichever hex (the
  first, onto (355, 345) or (200, 345), offered Patrol and Monster, with
  FORFEIT, which would have cost the battleship; onto (355, 255) or
  (275, 385), nothing). Its orders, from its text: destroy the ISC
  starbase, with four allied ships, commanded from the comm panel
  (SET ALLY TARGET, ATTACK MY TARGET). The player's battleship starts
  at (-1,372, -280), moving; the allies (relation 4) are the Gorn GCS
  Dragonicon Rex, Tyranicon Rex and Vipericon Rex and "Vertex"; the ISC
  (relation 6) have the "Starbase" at (500, 100), BB-3 Eternal Peace,
  DN-1 METRO and two DefSats at (400, 0) and (400, 200).
- Tried and lost *(confirmed)*: left alone, the battleship flew on and
  left the system by frame 65,000. Stopped (A pressed 40 times) and held,
  it saw the four allies destroyed by frame 76,000, METRO and a DefSat
  with them, leaving Eternal Peace at 0.98 against the battleship at
  0.39. With the starbase targeted, the pilot's orbit circled it at range
  14 and the starbase took the battleship from 0.23 to 0.09 in 1,000
  frames. The comm panel showed nothing for a ship out of the target
  key's reach.
- How it was won *(confirmed)*: stopped, then flown to Dragonicon Rex
  (`-approach`) and left to fight: with Dragonicon and Vipericon it
  destroyed METRO, then Eternal Peace by frame 72,800, the battleship at
  0.22. From there the pilot held at range 35 from the starbase and fired
  on it (`-bombard "#1029" 35`): no damage taken, the starbase from 1.00
  to 0.03 by frame 99,700, and then destroyed: "Well done. The ISC base
  has been destroyed", at 27:43, 300 prestige, 20,576 after. The script
  names `Uni_10Criminals` next.
- **The War Criminals** (`Uni_10Criminals`): offered on the first move
  after Operation Tyr's win, from its save loaded, whichever hex. Its
  orders, from its text: escort a freighter with equipment against the
  Organians to Organia; once it's in position, hail the planet with a
  neutrino pulse, best from within 15,000 km. The player's battleship
  starts at (-1,300, 0) with the "Large Merchant Ship" and four Federation
  ships (2006 Lakota, 2007 Repulse, 2252 Franklin, 2004 Charleston,
  relation 2); seven ISC ships (relation 6), from DN-3 Doomgiver to
  FF-8 JUDGE, are among them from the start; Organia (relation 4) is at
  (600, 100).
- Seen and lost *(confirmed)*: the freighter ran through the fight to
  Organia by itself while the allies held the ISC. The battleship held
  back till frame 60,000 and then sent round by the south (`-approach`
  on Organia with `-via -300 -1000`) met the ISC fleet on the way, the
  allies gone, and was left at health 0.06. Sent at once by the north
  (`-via -500 900`), the freighter was lost.
- How it was won *(confirmed)*: sent at once by the south (`-approach
  "#1037" -via -500 -900` from the battle's start), the battleship was
  at range 13 from Organia by frame 60,000 with the freighter beside
  the planet. With no pilot (it kept an enemy targeted), Organia
  targeted, the comm panel offered HAIL and NEUTRINO PULSE (85, 212);
  the pulse sent: "Organian: All weapons will no longer function.
  Including the ISC's -- and your freighter's. First Officer: Well,
  we've got the Organians, and the ISC can't keep us from leaving. So I
  guess this is mission accomplished", and the battle ended by itself:
  "Congratulations on your success in Organia. And congratulations on
  getting out of the system in time", at 11:00, 300 prestige, 20,876
  after.
- After its DONE *(seen, not traced)*: the map says "Hit spacebar to
  continue..." (the program's campaign event, `tDisplayCampaignEvent`),
  but neither the space bar nor a click went on; Return or Esc showed a
  picture in the map's place, Federation ships, fireworks and an officer,
  the stardate stopped at 2372.2, and further presses changed nothing.
  The script names no mission after it, and it's the campaign's last
  `Uni_` mission by number: the Federation campaign's end
  *(inferred)*.
- **Where You're Not Welcome** (`Uni_9C1Welcome`), Dropping The
  Hammer's other branch: Hammer's end reads the outcome and names
  `Uni_9A1Tyr` for 0 to 2, `Uni_9C1Welcome` for anything else
  (0x10003948 in `Uni_8Hammer.scr`) *(from the code)*. Hammer lost by
  leaving the system at once (S held from its start) did it: "Devastating
  Defeat", 75 prestige lost, "We're expelling you from the Federation
  special forces" *(confirmed)*; the map went on as before. Every hex
  next to the ship then offered Monster, which blocks moving; Monster
  accepted, the battleship's allies won it alone in 2:08 ("Astounding
  Victory", 300 prestige), but its DONE ended the program with
  0xC0000005 each time, and Return didn't leave the debriefing
  *(confirmed)*. The fault, a read of address 0 at 0x5623c8, is the
  game's: DONE runs `nAsyncShipProcedures::tAssignShip`, which asks its
  data store for the character to give the ship to
  (`tGetCharactersRequest`, built at 0x562867) and reads the first of
  the characters sent back without looking whether there are any
  (0x5623bf) *(from the code)*. The character's `nDatabase::tID`, at
  +0x90 in the `tAssignShip`, was the database's tag (0x09b6b291, the
  first word of every record's ID in `Sfc2Spd.sds`) with record number
  0, which no record has: none came back *(confirmed)*. Why the ship
  went to no one isn't known; it may be the allies this Monster had, or
  the expulsion *(inferred)*. The auto-save
  it had made by then loaded, with the map at stardate 2368.0, and
  Welcome was offered on the third move from it (to (355, 255), back,
  and again), the first two offering nothing *(confirmed)*.
- Its orders, from its text: destroy the ISC starbase alone. The
  battleship starts at (-1,074, 613) at health 0.39, as it has been since
  before Dropping The Hammer, with no base to repair at; the ISC
  (relation 6) have the starbase at (500, 100), DefSats at (400, 0) and
  (400, 200), BB-3 Eternal Peace and DN-3 Doomgiver by the base, and
  DN-4 Chief and BB-2 Stellar Peace at about (-500, 600), range 54 from
  the player *(confirmed)*. With an ISC ship targeted the comm panel
  offers HAIL and DEMAND SURRENDER: answered only by "You will not
  defeat the dream of peace through force of arms" and "Your outnumbered
  and outgunned" *(confirmed)*.
- Tried and lost *(confirmed)*: the battleship held at its start (the
  pilot told to bombard the starbase, which T never reached from there,
  so it only pressed T) lasted 8:01: "The ISC base still stands",
  75 prestige lost. Sent round by the south (`-approach Starbase -via
  -900 -800`), it reached 27 speed, but DN-4 and BB-2 kept pace and it
  was destroyed within 6,000 frames, the starbase not reached. Not won.
- The starbase's shields, from its script *(from the code)*:
  - The communications handler (0x100031f0) answers code 0x18 to
    the starbase (id 600). The first time, it lowers the starbase's
    shields (0x1000ac10 with −3 and 50), says "Their shields are down"
    and starts timer 0x7d0. After that it says "They've changed the
    prefix code. No effect".
  - The "We'd need to know their prefix codes" line is for a flag
    that's clear. The mission's own state sets it when it's built
    (0x10004760), so it is always set.
  - The timer (0x100032c0) counts its runs. It passes 100 to the same
    call on each of the first eleven and 0 after, and it is restarted
    until the count passes 10.
- Tried again, from a copy of All Doors Must Open's won save with the
  mission named and prestige set to 40,000 *(confirmed)*:
  - The Federation planet's hex below the ship's, at (350, 372) on
    the map, has an open SHIPYARD. Two F-BBs bought (7,387 each) left
    the fleet as USS Wallace (F-SCS) and the battleship USS Mac Arthur.
    SUPPLY showed only one F-BB, though two were charged.
  - The mission was offered on the next move, to (375, 245).
- The battle *(seen, not traced)*:
  - It is in a nebula, where T and Y find nothing until the targets
    are close. The starbase could be targeted from the pilot's range
    27.
  - With the starbase targeted, the communications panel offers HAIL
    and LOWER SHIELDS. HAIL got only "I do not understand the suicidal
    impulses of the primitive mind, but no matter". LOWER SHIELDS got
    "Their shields are down".
  - Wallace's photons showed no charge at full speed. Slowed to 19 with
    A and set to overload (9), it had power to spare.
  - Attacking with the pilot, Wallace circled the starbase at the
    pilot's range 14 without firing: its weapons' reach is measured
    to the starbase's middle. Z pressed every 30 frames there brought
    the starbase only to 0.99 in 2,300 frames after its shields were
    lowered, while Wallace fell to 0.77. Not won.
- With three ships *(confirmed)*: an F-DNG, USS Powell (3,952), bought
  after the two F-BBs (it is on the list's eighth row once they are
  gone). The fleet was Wallace, Mac Arthur and Powell, 21,274 prestige
  left. The map didn't recentre after SUPPLY, so the mission came only
  after moves to the planet's hex and back, with MISSIONS clicked
  3,000 frames after the second.
  - All four ISC warships leave the base to meet the fleet: DN-3 and
    BB-3 from the north, then DN-1 and BB-2 from the base. The
    starbase and the DefSats stay where they are.
  - The fleet was held at its start until frame 55,000, about 13,400
    frames in, then the pilot fought them there, far from the base.
    DN-3 Doomgiver was destroyed by 73,000, but Wallace was lost by
    71,000. BB-2, BB-3 and DN-1 were still at 0.94 to 0.99. The pilot
    runs at full speed, and Wallace's phasers stayed empty. Not won.
  - Released at 57,000 instead, the game stopped at frame 57,380 with
    0xC0000005 in the script, the same in three runs. The fault was
    at 0x1000b244 *(confirmed)*. It is the lookup of a team by number,
    from 0x1000ebe0, the handler behind the script's sixth entry
    point (0x10006c80). That handler checks the event's team number
    (+0xc) only as less than 20, as a signed number, and the team
    table it indexes comes from the mission state's +0x14c
    *(from the code)*. The event's team number was probably not a
    real one *(inferred)*.
- With two battleships and a dreadnought *(confirmed)*:
  - The save was changed outside Reluva ([sds.md](../formats/sds.md#a-ship-tship)):
    Wallace's F-SCS record replaced by a copy of a computer captain's
    F-BB, keeping Wallace's id, owner and first word, and the stock
    F-DNG Argus by another copy, so the shipyard had two F-BBs. Wallace
    loaded as a battleship; Mac Arthur (F-BB) and Powell (F-DNG) were
    bought, 21,274 prestige left.
  - Welcome was offered after one move, to (375, 245), with MISSIONS
    clicked 3,000 frames later. Moves to the planet's hex and back
    before it offered nothing on five tries *(seen, not traced)*.
  - Held at the start for 12,000 frames, then the pilot attacked the
    four warships as they came. DN-3 Doomgiver was destroyed by
    frame 86,000 (28,000 into the battle) and Powell lost by then.
    Wallace was lost by 137,000, with no phaser charge left from
    112,000, and Mac Arthur was at 0.23 by 140,000. BB-2 stayed at
    0.92 to 0.96 throughout. Not won.
  - Sent straight at the starbase (`-approach Starbase`), the three
    reached it in 10,000 frames, the four warships following. DN-3
    was destroyed on the way, but Wallace was lost by 72,000 and all
    three by 76,000, the starbase at 0.96. Not won.
- The same fleet held to a speed (`-speed`), from a snapshot at 57,600
  with the four warships and then the starbase to attack *(confirmed)*:
  - At 8 from 57,610, all four warships were destroyed by 82,000 with
    none of the three lost. At 16 they were too, by 86,000; at 12,
    BB-1 lasted to 90,000. Held below the base's range, the fleet takes
    them on one at a time rather than all four at once *(inferred)*.
  - Left to attack the starbase after that, the pilot circled it at
    range 15 to 16 without firing, the base at 0.99 to 1.00, and the
    base and DefSats destroyed all three by 102,960.
  - Bombarding it from 82,000 (`-bombard Starbase 6`, held to 8), with
    LOWER SHIELDS clicked every 2,000 frames ("Their shields are down"
    each time), took it to 0.57. The ships went in one after another
    as each was lost, the battle ending at 94,680. From 10 it reached
    0.88; from 3, with the clicks every 1,000 frames, 0.73.
  - The DefSats attacked first: both destroyed by 90,000, Mac Arthur
    and Powell left. Bombarding the base alone from there at 6 or 12,
    with the clicks, took it only to 0.92 or 0.95 before both were
    lost, by 93,270. Not won.
- With three F-BBs, in a new Federation vs ISC campaign *(confirmed)*:
  - The start hex's SHIPYARD is open. At 40,000 prestige its list, left
    open, changed every 2,100 to 2,700 frames; three F-BBs (7,387 each)
    were bought from one list, the frigate traded in between, then the
    save's prestige set to 500 and `Uni_9C1Welcome` named. The first
    move, to (375, 245), offered it. F-SB starbases (BPV 608 to 767)
    were on the list too, left alone: a base in the fleet brings on
    Starbase Construction first.
  - The battle had BB-3 Eternal Peace by the base, DN-2 COMMISSIONER and
    BB-1 Galactic Peace at about (76, 1480), and DN-4 Chief at (683,
    351).
  - The pilot attacking the four at speed 8 or 12 from the start: all
    four destroyed by about 40,000, with all three battleships left at
    45,000, but the pilot's, USS Napoleon, at 0.17. Holding the fleet
    at its start first, to 29,000 or 36,000, was worse: the warships
    came straight to it, and a battleship was lost before 36,000.
  - With the Starbase targeted, the communications panel (183, 114)
    offers HAIL (85, 189) and LOWER SHIELDS (85, 212). From 45,000,
    bombarding it from 6 at speed 8 with LOWER SHIELDS every 1,000 or
    300 frames, or the DefSats attacked first, all three ships were lost
    by 56,550 to 59,520, the Starbase at 0.99. "The ISC base still
    stands", 75 prestige lost. Not won.
- Won in the late era, with three F-BBs *(confirmed)*:
  - A Federation vs ISC campaign begun with LATE chosen (448, 444)
    starts at stardate 2283. Its start hex's shipyard lists nothing
    bigger than the F-BB, as the middle era's. The stock was read and
    bought from a snapshot taken with the shipyard open, each purchase
    checked by a shot, and the last request's save folder (`b3.save`)
    used as the campaign: USS Permit, USS Paris and a second USS
    Permit. The mission was named, prestige set to 500, and offered on
    the first move. This battle had DN-1 METRO in DN-4 Chief's place.
  - The four warships attacked at speed 8: all gone by 48,000, none of
    the three lost, the flagship at 0.12.
  - LOWER SHIELDS clicked once, the Starbase targeted, at 50,500, while
    the fleet was still at range 50 (`-bombard Starbase 3`, full
    speed). The fleet reached the base about 72,000, and it fell from
    0.93 at 74,600 to 0.12 by 88,700; a ship and a DefSat were lost.
    Clicked at 52,000 or 54,000 instead, it reached only 0.49 or 0.54.
  - From 76,000 in that run (base at 0.89), the photons set to OVERLOAD
    (63, 453) and the pilot at range 2: the base was at 0.05 by 92,800
    and both ships alive. Left at range 3 it stopped at 0.12; at 6.5 it
    took no damage. At range 0 the panel showed the photons and phasers
    with no charge.
  - From 93,000 the pilot boarded it (`-board Starbase`, the base at
    0.05): "boarded Starbase" at 93,751. The battle ended at 126,930
    with one DefSat left: "I cannot believe it! You actually destroyed
    the ISC base and escaped", 300 prestige at 53:31, player losses
    390. Bombarding from 1 instead lost both ships by 99,480, the base
    at 0.02.
- **Insurrection** (`Uni_X1M1FInsurrection`), Smuggler's Blues' other
  branch: Smuggler's end reads the outcome and names `Uni_X1M2Trial` for
  0 or 1, `Uni_X1M1FInsurrection` for anything else (0x10002f30 in
  `Uni_X1M1ASmuggler.scr`) *(from the code)*. Smuggler's lost by leaving
  the system (S pressed 35 times from its start, from The Grim Resolve's
  won save) did it: "Devastating Defeat", 75 prestige lost; after DONE,
  Insurrection was offered on the second move (to (440, 310), then
  (365, 355)) *(confirmed)*.
- Its goals, from its text: get the transport, a freighter full of
  marines, into transporter range of the space station in System
  22x.6y, which is in open rebellion; secondary, capture the rebels'
  flagship, a small destroyer. At the start *(confirmed)*: the
  battleship at (-900, 200), the Troop Transport (relation 2) at (-706,
  11), the Science Station at (700, 100), four "Rebel Ship"s (relation
  5) between (239, 9) and (249, 246), and the Rebel Flagship (relation
  6) at (216, 100). The transport makes for the station at once, and
  the rebels come out to meet it, reaching it near (-430, 40) by about
  frame 77,700, 2,900 after the start.
- Tried and lost, each "Devastating Defeat", 75 prestige lost, the
  transport destroyed *(confirmed)*:
  - Escorting it (`-escort "Troop Transport"`): it runs ahead at 12
    while the battleship starts from rest, 30 behind; lost at 3:28.
  - Attacking the rebels (`-attack`), photons offline, NORMAL or
    OVERLOAD: they turned on the battleship (relation 6), one was
    destroyed, and the transport lasted to 7:03 or 7:26. The battleship
    did only some 420 damage to them in that time; the game's
    `WeaponDamage.txt` listed about 490 seeking weapons spent or shot
    down, which may be where its phasers went *(inferred)*.
  - Boarding the flagship (`-board "Rebel Flagship" -unshield 3`): taken
    at frame 81,001, "Bringing the rebel leader in was the best course
    of action. Well done.", but the transport lost at 5:26. From just
    after the capture, attacking the two rebels at the transport,
    towing one away or escorting it each came too late: it was lost
    within 1,700 frames.
- How it was won *(confirmed)*: the pilot capturing the transport and
  towing it to the station (`-capture "Troop Transport" -deliver
  "Science Station"`, the tow turned toward the object `-deliver` names;
  see [battle.md](battle.md)). It had the beam on it by frame 78,482 at
  (-329, 37), its health 0.65 from the rebels' first fire; towed at
  about 0.25 a frame, it held at 0.65 to 0.67 the rest of the way. The
  battle ended at 83,159, the battleship at (590, 87): "Astounding
  Victory! Good work! The troops arrived safely on the station and
  brought the rebellion to a peaceful end", 300 prestige at 5:33, no
  losses on either side, and "How could you let the rebel leader
  escape?" for the flagship left alone.
- **Temple In The Sky** (`Uni_X3M1ATemple`), Promises to Keep's other
  branch: Promises' end (0x10001fd0 in `Uni_2Promises.scr`) names Nor
  Iron Bars A Cage for a Draw or a Defeat; for any other outcome it
  rolls 1 to 20 and names Temple for 1 to 5, Iron Cage for the rest
  *(from the code)*. The roll is made as the mission ends: DONE's timing
  didn't change it, the pilot's start frame did. From the battleship's
  save at Promises ([battle.md](battle.md#a-stronger-ship-before-the-story)),
  the pilot escorting from frame 13,400 lost it ("Devastating Defeat")
  with a roll of 4; starts at 13,250, 13,300 and 13,600 rolled 10, 18
  and 13. Temple was offered on the fourth move after (to (365, 410),
  (365, 330), (290, 310), then (365, 330), MISSIONS 4,400 frames after
  each) *(confirmed)*.
- From its lines: Dr. Sevrin, in a Federation freighter (F-FLPh) with
  "only a skeleton crew aboard", is taking a secret to the ISC, who
  "must not return home with" it; the pulsar is "most remarkable". At
  the start *(confirmed)*: the battleship at (-1100, 500), "Dr. Sevrin"
  (slot 2, relation 4) at (1, 872), "CM-2 Nirvana" and "DDG-1
  Excalibur" (ISC, slot 1, relation 4, not counted as enemies) near
  (-351, -780), and the "Pulsar" (slot 3) at (600, 100). Sevrin answers
  DEMAND SURRENDER with "We can't fight a warship. Of course we
  surrender, you idiot!" *(confirmed)*.
- The script *(from the code; its handlers watched as the battle ran,
  confirmed)*: a timer (0x3e9) sends the secret ("The transport just
  sent a heavily encrypted narrow-band transmission to the ISC") when
  an ISC ship is within 50 (range 5) of Sevrin while it is still slot
  2's; after that, an ISC ship leaving the map is counted. Sevrin taken
  by the player (its owner 0, its first owner 2: 0x10002950) sets "the
  transport is ours"; ISC ships destroyed are counted (0x10002890). The
  outcome (0x10002840) is a Victory with Sevrin taken, both ISC ships
  destroyed, and either no secret sent or no ISC ship gone; Astounding
  with the pulsar contacted besides; a Defeat for the player's ship
  lost, or the secret sent with fewer than two ISC ships destroyed;
  otherwise a Draw. The pulsar is contacted by hailing it from within
  50 with Sevrin taken (0x100026b0; from farther, a line only).
- Tried and not won *(confirmed)*:
  - Boarding with the pilot (`-board "Dr. Sevrin" -unshield 3`) after
    the surrender: the marines went over from 65,790, too late; the
    secret went at about 67,030 and Sevrin changed hands at 68,505, and
    an ISC ship then left the system.
  - The pilot's volleys between sends brought Sevrin to 0.3 of its
    hull; a volley before each send by hand, every 300 frames,
    destroyed it, which ended the battle as a Draw at 7:06.
  - With Sevrin taken in time, the pilot fighting the ISC ships with
    the photons at NORMAL, or the cruiser after the destroyer: the
    cruiser took almost no damage while the battleship was worn to
    0.14, or, left to them, Sevrin was destroyed ("Transport
    destroyed. Good night, Dr. Sevrin.") and the ISC ships left: a
    Draw.
- How it was won *(confirmed)*: Sevrin targeted and followed, slowed (A
  pressed 30 times), DEMAND SURRENDER; the pilot closing to board it,
  and just after its first volley (64,540, range 4.2), by hand: the
  security officer's strip (183, 75), CAPTURE (45, 43), ALL MARINES
  (88, 217), which sent 5 marines; one more volley (Z) at 65,800 and
  ALL MARINES again sent 5 more. The gauge went from 2 against 0 to 1
  against 4 and then 0 against 4, and Sevrin was the player's between
  66,400 and 66,600, before any ISC ship came within 5 of it; it then
  made off north out of the system. Then the pilot attacking the
  cruiser and then the destroyer, the photons at OVERLOAD (64, 453):
  the cruiser destroyed at 77,309, the destroyer at 88,746, the
  battleship at health 0.90. Flown to the pulsar (`-approach Pulsar`,
  `-target Pulsar`), the communications panel opened and HAIL (85, 212)
  clicked every 100 frames: the fifth, at 92,000, reached it, and the
  battle ended at 20:43, "Congratulations on your success. ... Talking
  with stars? And yet you did it, you succeeded in a great, historic
  achievement.", 300 prestige. Without the hail, leaving the system
  instead gave 225: "Talking with stars? I only wish you had
  experimented with the technique before you returned."

The enemies grow with the player's fleet: the mission matcher scores a
mission by its enemies' BPV against the player's
(`MissionMatching.gf`'s `[FleetScoring]`). Convoy Escort, won every
time by the frigate alone with the inputs above, was lost three times
in four by the frigate and a destroyer (max ECM, F, and ECCM, G, made
no difference), and Deep Space Encounter, against three ships, lost in
about two minutes each way tried. Inputs fixed in advance, which can't
answer what the enemy does, win the easy fights only.
In orbit (the keypad's .) before delivering, nothing comes at all; the
delegates' ships, which Y and the backquote target as enemies (the
Klingon, Gorn and Hydran), fight back if fired on.

A second ship: the F-DER destroyer (BPV 90, 485 prestige) bought at
the base after a second win (650), and saved over the auto-save by hand
(SAVED GAMES, SAVE at (401,455): the auto-save is made before what's
bought after a mission). Loaded, its ACCEPT seemed to hang: the button
blanked and no briefing came. The game's own trace messages, by their
sites (`ERIK: tMatchCharacter::...`, watched with `-watch`), show why:
moving twice within 1,500 frames started a second mission match while
the first was still going; one pushed the list to the player, the other
took an empty choice and ended (`OnReceiveChosenMission`, `OnEnd`), and
ACCEPT went to the match that had ended. With the moves 4,000 frames
apart the match goes through (`RequestShips`, `SendMatchedMission`,
`StartGame`), both ships in the mission *(seen, not traced)*. A player
clicking as fast would see the same *(inferred)*.

After a mission forfeited from its Esc menu the same race comes
without moving fast *(seen, not traced)*. Within 3,000 frames of DONE
the server pushed one match's list (`PushMissionListToMainPlayer`), and
about 500 frames later a second match, which had pushed nothing,
ended. A match tells the player when it ends (0x552e69), and the player
handles that as a new list arriving: the list it holds is turned down
(its choice, -1, sent by 0x5c618d) *(from the code)*. That ended the
first match too, and ACCEPT, clicked 1,500 frames after MISSIONS, found
no match; it went on so for each list after. MISSIONS and ACCEPT
clicked within 300 frames of a push went through, the briefing shown;
so did loading the auto-save made after the forfeit. The second match
is the game's own server's, run in the hosted program, not the host's;
why the forfeit leaves two going isn't known.


Another empire's campaign, Klingon vs the ISC (the fifth on New
Campaign's list): the Klingon map and interface in red, the IKV Fury, a
frigate, and Monster and Patrol offered. Monster, played as Convoy
Escort is: "Astounding Victory", the monster destroyed (losses 94), 300
prestige (50 to 350); then, a hex moved, Shipyard Defense ("Enemies are
threatening to destroy your shipyard. Defend it at all costs"), started
in the same run and lost in 46 seconds ("Unfortunately, the enemy got
the best of the shipyard. Live to fight another day"). A campaign starts
its ship away from a base: SUPPLY and SHIPYARD are dimmed from the start,
for the Klingons as for the Federation.

The Hydrans' war with the Mirak, Hydran vs Mirak (ninth on the list),
begun at CAPTAIN in the middle era, its prestige set to 30,000 and
`Uni_2Dance` named in the save:

- **Starting:** the campaign writes its Auto Save as it begins, before
  any mission. The player has HMS Palace, an H-GEN frigate (two
  fighters, a hellbore), on a hex whose SHIPYARD is open; its top
  class bought (H-DG+, then H-GEN+ as the list moved under the click)
  joined as wingmen, the frigate still the player's ship. The first
  move offered Desecration (`Uni_1Desecration`) though Dance was named:
  the campaign's first mission comes first.
- **Desecration:** scan the asteroids for what the Mirak are after. The
  Mirak ships and their coffins start at relation 5, neutral, so the
  pilot had nothing to fight. Followed at full speed (the keypad's *),
  the frigate struck Asteroid 4 and was lost. Sent there by the pilot
  (`-approach`), the Mirak were enemies (relation 6) by the time it
  arrived, and three Mirak ships destroyed all three of the player's in
  2:44: "Your forces were destroyed", -75 prestige. A new ship was
  given (HMS Hurtle, a heavy cruiser) and the rank went from Lt.
  Commander to Lieutenant. What turned the Mirak isn't known.
- Won with the H-FSML HMS Ascendent alone (bought at the yard hex
  (375, 400), the heavy cruiser traded in) *(confirmed)*:
  - The script's lines say a scan needs range 7 of the asteroid, an
    odd reading on one means cutting an object free with the phasers,
    and the object is then transported aboard. A Mirak captain warns
    the player off the planet: "If you come within range 50, we will
    open fire."
  - The pilot's hail of each asteroid from 12 out (`-hail-within 12`)
    drew nothing; from 8.5 (`-hail-within 8.5`, the HUD about 6), the
    scan answered. Asteroids 4, 2 and 1: "Nothing unusual detected".
    Asteroid 3, scanned last, at about frame 41,100: "an odd energy
    reading", an object embedded in a crater, "Weapons, standby to
    fire".
  - The pilot left the ship creeping at speed 2 after its last hail,
    and it flew into Asteroid 3: "Your forces were destroyed" at
    15:19. Held from 41,800 with A pressed ten times, it stopped 3.3
    from the asteroid.
  - Asteroid 3 targeted (`-target`) and Z pressed: "The object is now
    exposed... I think we should transport it aboard". N showed the
    Alien Artifact under BEAM IN; BEAM IN (150, 435) and ENERGIZE
    (62, 380) at 44,500 and 44,600 ended the battle: "Astounding
    Victory!" at 16:19, 300 prestige, no shot fired at us. The
    debriefing calls the object a likely U-Ianna artifact.
  - The Mirak stayed neutral throughout; the nearest asteroid to the
    planet (Asteroid 1) is about 70 from its middle. Why the frigate's
    first try turned them wasn't traced.
- **The story after a loss:** the save after Desecration's defeat named
  `Uni_2Dance` with 400, not the 350 the main line's wins write
  ([sds.md](../formats/sds.md)), and the first move in the same run
  offered Dilithium Dance. Loaded from that auto-save, the moves
  offered Base Assault, then Patrol and Convoy Raid, as Temple In The
  Sky wasn't offered from a save *(seen, not traced)*.
- **Dilithium Dance** (`Uni_2Dance`): three disabled Hydran cruisers
  (Ally Ship #1 to #3, relation 2) need dilithium from ten cargo
  containers before a pulsing anomaly ("Pulsar", relation 6) goes off.
  The containers' sides tell them apart: the four in slot 4 hold
  dilithium, the six in slot 5 explosives. With the deep scanners on
  (I) and one targeted within about 10, "This cargo box contains
  dilithium" (or "explosive ordinance"), and the box is named
  "Dilithium" or "Explosives". Then the transporters' panel (N) holds
  the cargo under BEAM IN (148, 428); clicked, and ENERGIZE (62, 380),
  within range 4, it moved to BEAM OUT (51, 430). ENERGIZE clicked again
  with nothing chosen sent it back. Beamed out within range 4 of Ally
  Ship #3: "they're making repairs and preparing to leave the system",
  and it went off at speed 20. At 2:18 of mission time "the readings
  on the anomaly just spiked", and by 2:24 the pulse destroyed every
  ship in the system, the player's too, even left at its start 76 from
  the anomaly: "Devastating Defeat. None? You couldn't rescue a single
  ship?" Cargo picked up and delivered at the best speed, one cruiser
  was supplied 75 seconds in; three, and leaving, in 2:18 wasn't
  managed. Not won.
- Tried again from the save after Dance with `Uni_2Dance` named at
  1,000, HMS Hurtle alone, and the game left at its own speed (the
  runs above had `]` typed eight times) *(confirmed)*:
  - Left alone, the pulse came at frame 43,470, about 16:15 of mission
    time: 28,770 frames after the start, as in the Mirak's (below). So
    2:18 was the game's speed, not the script's timer.
  - Slot 4's boxes are 1030 to 1033, the allies 1025 to 1027 at (300,
    900), (300, 400) and (300, -100), the Mirak Scalping Knife (1028)
    at (700, -700). Each box was flown to by the pilot (`-hail-at
    '#1030' -reach 3 -hail-slow 60`), held from about 8 out with A
    pressed thirty times (it coasted to range 0), and targeted: named
    "Dilithium". BEAM IN (150, 435) and ENERGIZE (62, 380) took it
    aboard. Boxes 1030 and 1033 were aboard by 25,050.
  - Each ally the same way, held from range 12 to stop about 4 from
    it, then the box's BEAM OUT icon (50, 430) and ENERGIZE: Ally Ship
    #3 at about 28,800 and #2 at about 34,000 said they were "making
    repairs and preparing to leave the system" and moved off.
  - Ally Ship #3 ran east to about (5,020, -145) by 38,000, Scalping
    Knife following some 3,000 behind; #2 went north. The pulse
    ended the battle at 16:28: "Your forces were destroyed", -75,
    allied losses 2,166. With the pilot set on Scalping Knife after
    the second delivery, it followed Ally Ship #2 instead.
  - Watched again from frame 29,576 with `-watch`, the escape did reach
    the script, and so does the Mirak's *(confirmed)*:
    - A ship on a map-edge tile (type 0x13) is told so: 0x420bbb sends
      type 4 through 0x40fbf1 (0x420c4a), then turns the ship out of
      the battle (0x420d76) if its AI order is 0xb. That posts event
      0x37, whose handler (0x4187b3) sets +0xa8c on the ship. Speed is
      then multiplied by 101.
    - The script's type 4 handler (0x10001e30, slot +0x10) switches on
      the ship's tag (+0x190 of the script's record of it, read by
      0x1001f5c0), set when the record is made and not changed after.
      The allies are 200 to 202 from the start, made at 0x10003f70;
      100 to 102 are the player's side *(from the code)*. On 200 to
      202 (0x10001ebd) it adds one to the escapes (+0x104c4) and says
      line 0x1e ("One of the repaired cruisers has just warped safely
      out"), or 0x16 when no other ally is left *(from the code)*.
    - Ally Ship #3 reached an edge tile near 35,900, at about x 1,480:
      tag 202, line 0x1e said. It was counted out there; where it
      stopped later, (5,146, -146), doesn't matter to the script.
  - What loses it *(from the code)*: the type 1 handler (0x10001bd0,
    slot +8), on a loss tagged 100 to 102, counts the ships left on
    that side (0x1001dc00); with none, it sets a failure flag
    (+0x104d7, at 0x10001c4a), and the end (0x10001b5f) gives outcome
    4 and line 0xa, whatever the escapes. Otherwise the escapes decide
    it: three outcome 0, two 1, one 2, none 4. An ally's loss (200 to
    202) only adds to the losses (+0x104c0); all three lost ends the
    battle (message 0x1000). So an ally never supplied doesn't lose it.
  - Watched at the pulse with `-watch` on the loss handler, it took
    four ships one after another: Ally Ship #1 (tag 200) third, and
    last a record tagged 100, when nothing of its side was left; the
    flag was set then *(confirmed)*. That record is HMS Hurtle's, the
    only ship on the player's side *(inferred)*. So the pulse loses it
    whenever it catches the player.
  - The Mirak's was won with all three allies supplied, by 43,480,
    and its pulse at about 48,570: two escaped (tags 202 and 201, at
    about 41,611 and 47,500), and the pulse caught Talon and the third
    *(confirmed)*. Why Talon's loss didn't set the flag there wasn't
    traced *(seen, not traced)*. Here #3 was supplied at about 28,800
    and #2 at 34,000, and the pulse came at 16:28, frame about 40,800,
    before #2 was out.
- Tried a third time from the save after Dance, from a new chain of
  snapshots: three boxes taken first, then the allies *(confirmed)*:
  - Boxes 1030, 1033 and 1032 were aboard by 27,500, each flown to,
    held with A pressed, and targeted after the stop, since the
    pilot's T cycles the target. A box beamed in after a delivery
    wasn't taken, three times, so all go aboard first. Each ENERGIZE
    gives one box: pressed twice, it gave Ally Ship #3 two.
  - Each ally flown to and held a little out with A twenty times, #3
    was supplied at 30,600, #2 at 34,310 and #1 at 38,040. ENERGIZE
    needn't wait for the stop: once it worked from range 4 as the
    Hurtle passed #2 at speed 17.
  - #3 warped out near 37,970 and #2 near 39,350 (the escape handler
    watched). The pulse came between 39,400 and 39,600 and took #1 and
    the Hurtle: "Your forces were destroyed" at 16:28, -75.
  - So the Hurtle has to be off the map before the pulse, and after
    two escapes for a win *(inferred)*: the briefing's "When all ships
    have safely escaped the system, warp out immediately." From where #2 was supplied, at
    its best the Hurtle reached the north edge at about 38,600, before
    #2 was out. Escorting #2 (`-escort '#1026'`), it was still 29 behind
    at the pulse. Holding the pilot left the helm circling its target,
    and `-via 300 2500` and the helm's follow of #2 circled too. Not won.
- Won from the start, with a new chain of snapshots run tighter, from
  the same save *(confirmed)*:
  - Each leg was probed first: the pilot's hail run on to read the
    frame at each range. The box legs were held where the stop ends
    within about 2 (from range 5.4 at speed 18, or 6.1 at 15), with A
    twenty or thirty times, and targeted 50 frames on. The box was
    named "Dilithium" by the deep scanners within 300 frames, so N,
    BEAM IN (150, 435) and ENERGIZE (62, 380) followed 50 apart. Boxes
    1030, 1033 and 1032 were aboard at 18,850, 22,150 and 24,200.
  - Ally Ship #3 was held from range 11 at speed 20 and supplied at
    26,650, range 4.2. #2 and #1 weren't stopped for: the pilot held
    at range 6, the ship ran on at speed 22 to 25, and the target, N,
    the BEAM OUT icon (50, 430) and ENERGIZE 40 to 60 frames apart
    supplied #2 at 29,470 and #1 at 31,520, from about range 2.
  - #3 warped out at about 34,100 on the east edge; #1 and #2 ran
    north and warped out near 36,100. With the pilot escorting #2
    (`-escort '#1026'`), the Hurtle reached the north edge just after
    it: the type 4 handler took it as tag 100 (0x10001e9b), and the
    battle ended. "Astounding Victory!" at 14:43, 300 prestige, "You
    saved all the crippled ships. Well done!", no player losses.
  - Escorting #1 instead, the Hurtle left just after #1, before #2:
    "Victory!" at 14:32, 225 prestige, "You saved two of the crippled
    ships". So leaving ends the battle at once, and an ally still in
    the system counts as lost.
- **After Dance:** DONE, the first move offered Deep Space Encounter
  and Convoy Escort, then blank buttons: MISSIONS was clicked 900 frames
  after the move, and the match had ended (the race above). Eight more
  moves offered Patrols, Convoy Raid and Base Assault, not Tug of War.
  FORFEIT on an offer says "In forfeiting, you have lost your most
  powerful ship and suffered a loss of prestige", and the player's
  ship had become a destroyer.
- **Later story missions from a save:** with `Uni_3Tug` or
  `Uni_8Massacre` written into the save after Dance, with 350 or 400,
  the first move after loading offered Base Assault, as from the
  Federation's saves. Only a neighbouring hex moves the ship: a click
  two hexes away did nothing, MISSIONS staying dimmed. A move can offer
  nothing, which leaves the next move free. A move that offers a
  mission is blocked until it is played or forfeited. Forfeiting it
  from the Esc menu brings on the race above. A chain of four such
  forfeits ended in an access violation at 0x55518a, reading address 0.
  So the first move's mission was won instead. A Patrol won with
  HMS Hurtle (one Mirak, 300 prestige) and a second move offered
  Massacre *(confirmed)*. The same two moves in another run, after a
  won Shipyard Defense, offered a Patrol. The number written with the
  name is a chance in 1,000 of the named mission each move
  ([scr.md](../formats/scr.md#how-a-story-mission-is-offered)): with
  1,000 written instead, Tug of War, Massacre and The Battle of Claw's
  Edge were each offered on the first move *(confirmed)*.
- **Tug of War** (`Uni_3Tug`): wasn't offered on thirteen moves at 350
  or 400, by chance, as above; at 1,000 it came on the first. Tow the
  Tiburon Freighter (relation 3, at (100, 100)) back; scan it and take
  its logs as well. Two Mirak and two Gorn ships (relation 6) start
  about (-650, -100) to (-700, 300), and against the heavy cruiser
  alone, one of each. The player starts at (1,200, 1,200).
  - HMS Hurtle alone, the pilot capturing (`-capture`): held the
    freighter at frame 16,230 and was destroyed by 16,980.
  - The H-MNV and H-NEC+ bought at the shipyard hex (the move there
    offered Tug of War), capturing at once: towed east, the beam
    holding, to x 1,412, and "Your forces were destroyed" at 2:43
    (-75).
  - The same, the four guards attacked first (`-attack` by name, which
    the pilot now does before a capture): all four destroyed by frame
    22,700, the battleship at 0.62; then the freighter held, towed west
    and out of the system at 4:23: "Victory! Well you did manage to
    bring the freighter back, but it would have been nice if you had
    scanned the ship or got a copy of its logs", 225 prestige
    *(confirmed)*.
- **Massacre** (`Uni_8Massacre`): defend the Science Station (relation
  2, at (200, 0), launching fighters) from the Mirak "???" and Rapier
  (relation 6, from about (600, -370)). A ship at (200, 400) with
  flags 0xb is probably the transport the script evacuates staff on
  *(inferred)*. The Mirak reached the station about 600 frames after
  the start, and it was destroyed about 600 frames later. That ended
  the mission at 0:47 to 0:49 as a "Devastating Defeat" (-75, allied
  losses 200). It ended the same way with the pilot fighting from the
  station, with it held off, and with it sent at the Rapier first
  (`-attack`), which met it only at the station. HMS Hurtle wore the
  Rapier to 0.81, and its health rose from 0.85 to 0.97 between
  surveys *(seen, not traced)*. With the H-MNV and H-NEC+, three Mirak
  came (Frenzy, Ripping Spear and Rapier). The pilot destroyed the
  Rapier, but the station was gone by frame 17,900, "Devastating
  Defeat" at 1:09. The station lasted the same 600 frames whether the
  player fired or not, and the transport never came into play. The
  script wins at once if all three Mirak are destroyed before its
  evacuation starts, and loses when the station goes
  ([scr.md](../formats/scr.md#how-a-script-decides-the-end)). So the
  three were attacked in three orders (Frenzy first, Ripping Spear
  first, Rapier first). Each time the battle ended near frame 18,000
  with the station gone, the battleship still at 0.97. At most one
  Mirak was destroyed, the Rapier, when it came first. Not won.
- Massacre won with the smallest ship, as the Mirak's escort was seen
  to grow with the fleet *(confirmed)*:
  - From the save after Dance with `Uni_8Massacre` named at 1,000: MAP
    and the shipyard hex (375, 400), which offered it; SHIPYARD at
    13,000, OK (316, 383) at 13,700, the class at 14,300 and BUY at
    14,400; SUPPLY (53, 323) at 15,000 and TRADE IN (196, 248) at
    15,400, which traded HMS Hurtle in; MISSIONS at 17,700, the mission
    (544, 203) at 18,100, (598, 501) at 19,400 and 20,400. The battle
    began by 20,450.
  - The H-GEN frigate (HMS Resolution) alone drew WolfPack and Foil,
    at the station within some 1,400 frames: lost by 23,251.
  - The H-FSML (HMS Ascendent, BPV 23, no phasers) alone drew Foil
    and "Cargo IV", which started at (690, -510) and came at the slow
    one's pace, near the station only by 24,000. The pilot circled
    them; the station's fighters wore them down, one gone by 30,700.
    "The Mirak forces have been stopped", "Astounding Victory!" at
    5:05, 300 prestige: "the station didn't even need to launch an
    evacuation transport".
- **The Battle of Claw's Edge** (`Uni_9Edge`), offered at 1,000 on the
  shipyard move: take the fortified planet Claw's Edge (at (1,500,
  1,300)) with a strike force; a second task force can be called by
  hailing through a relay on a nearby moon, as the briefing says. The
  player starts at (-800, 400) beside five allied Hydran ships (HMS
  Royalty, Majesty, Vengeance, Torture, Torment); six Mirak start about
  (1,100, 1,200), four more about (200, -1,230), and two Mirak
  Listening Posts are neutral (relation 5). Left to the pilot, the
  battleship met them all, ten hostile, and went from 0.99 to 0.08 in
  about 1,000 frames; the battle ended at frame 19,890 *(seen, the
  debriefing not looked at)*. The script wants both Mirak groups
  destroyed ([scr.md](../formats/scr.md#how-a-script-decides-the-end)).
  The relay is object 1043, unnamed, at (1,700, -1,200) on a large
  moon (side 6, relation 2, flags 0xb); `-target '#1043'` finds it,
  and the HUD names it Claw's Edge. Hailed from the start (range
  230), the communications icon (183, 114) answered "Target out of
  range!" The pilot reached it (`-approach '#1043'`) by frame 19,127
  *(confirmed)*. There, the communications icon and HAIL (85, 212)
  showed a REINFORCEMENTS button in the same place. Clicked with the
  relay not targeted, it called the script's hail handler with option
  8 but no hailed object, and nothing came (0xcc2f50, the script
  loaded at 0xcc0000) *(confirmed)*. Held near the moon to target the
  relay, the battleship ran into it, and targeting from further out
  threw the pilot's approach off course, since it steers by clicks on
  a view that follows the target *(inferred)*. So the pilot was given
  a hail (`-hail '#1043'`, [battle.md](battle.md)): it slowed from
  130 out, was at range 43 and speed 2 by frame 19,600, held the relay
  with U (Select Ally; T went round the Mirak instead), and clicked
  the icon, HAIL and REINFORCEMENTS. The handler was called with the
  relay and option 8, and still nothing came *(confirmed)*: its first
  argument, the ship that hailed, was null, and it returns at once
  without one (0x10002f50 in the script).
  That is how the game sends a hail *(from the code)*. The player's
  communications panel (0x435e6e) sends kind 0x40 with the option and
  the object hailed through 0x510cc0, which always writes the sender
  as none: ship -1, side 20 (0x14). Messages with a sender go through
  0x510bc3 instead, which takes the ship and its side. The script's
  router (0x10020ce0) looks the sender up only for sides below 20, so
  a hail from the panel reaches the handler with no ship. The message
  went through the game's own DirectPlay loop unchanged: watched where
  it was received (0x42d182, 0x50f986), it still read ship -1, side
  20. So REINFORCEMENTS can't bring the second task force here, and
  probably not in the original either *(inferred: nothing on the way
  fills the sender in)*. Not won.
- Won without the second task force, from the save after Dance with
  `Uni_9Edge` named at 1,000 *(confirmed)*:
  - The H-FSML alone (bought at the yard hex, Hurtle traded in) still
    drew all ten Mirak. Left at the start, it watched the five allies
    bring them from 10 to 6 by frame 35,000, none of ours lost. But
    two Mirak cruisers (Prey Horn and Rapier) turned back for the
    freighter at the start, and the battle ended at 37,080. Following
    an ally with the pilot (`-escort 'HMS Monarchy'`) instead lost it
    at 36,390, the allies down to four.
  - An H-MNV battleship instead (HMS Zenith, Hurtle traded in), the
    pilot held from the start to 30,000 (`-pilot 20450 -hold 20450
    30000`): the allies met the Mirak first, and the battleship fought
    those that came back for it. The Mirak went from 10 to 8 by
    30,000, 5 by 40,000 and 1 by 50,000, the allies from 5 to 3. The
    last was destroyed with the battleship at 0.04: the battle ended
    at 57,450, "Astounding Victory!" at 17:41, 300 prestige, no ship
    of ours lost, "Outstanding work, Commander!"
- **Playtime** (`Uni_4Playtime`), named in the save after Dance with
  1,000, on the shipyard move: investigate the system the Tiburon
  freighter's artifacts came from, beaming a survey team down, the
  class M planet first, as the briefing suggests. Two space monsters,
  the Astro-Miner and Sunglider, start neutral (relation 4), with an
  Asteroid at (-300, -100); the planet is unnamed, object 1028 at
  (100, 200), radius 70, the player at (-1,000, 1,000). The pilot's
  hail brought the ship there (`-hail '#1028'`), slowed from about 40
  out. Its range is reckoned from the planet's middle: with `-reach 3`
  the ships flew into it and were lost ("Your forces were destroyed",
  -75, no one else damaged). With `-reach 10.5` it held at 10, and the
  transporters (N), the BEAM OUT icon (50, 427) and ENERGIZE (62, 380)
  sent the team: "Survey team away", "Mission complete", Victory at
  14:00, 225 prestige, none lost. The debriefing said the asteroids
  had been worth a closer look; the monsters were never scanned.
- **What's So Funny, Part I** (`Uni_5AFunny1`), the same way: pick
  up the ambassador on a planet, but three Mirak (Frenzy, Skin Drum,
  Horn Trophy, relation 6, about (-300, -660)) attack the Base Station
  at (-300, 600), the planet (object 1030, unnamed) beside it at
  (0, 700). Left to the pilot, the battleship met them halfway and
  then by the base, the Mirak launching fighters: it was lost by
  about frame 25,000 and the H-NEC+ by 28,710, the Mirak barely
  scratched (0.95 at most). Circling the base instead (`-orbit "Base
  Station"`), the Mirak shelled it from 60 to 160 out, where the
  orbit didn't answer: "The base has been destroyed", Devastating
  Defeat at 5:39, -75, the fleet untouched. Not won.
- What's So Funny I won with the H-FSML alone, bought as for Massacre
  (above) *(confirmed)*:
  - The escort was Cargo VI and Scalping Knife, from about (-300,
    -700); the base's own defences destroyed both by 40,000, the
    Scalping Knife by 36,000.
  - The H-FSML makes at most 4.5. The planet (1028 with this fleet)
    hailed from 19.5 of its middle (`-key 20700 i -pilot 20450 -hail
    '#1028' -reach 19.5 -hail-slow 8`), reached at 39,825: "We're a
    little busy down here... You'll have to find the ambassador
    yourself". Left alone the ship flew on into the planet and was
    lost by 44,000.
  - Held from 39,830 with A ten times, N at 40,000, BEAM IN (150, 435)
    and ENERGIZE (62, 380) at 40,600 and 40,640: "Astounding Victory!"
    at 9:14, 300 prestige, "Now proceed to Phase II".
- **What's So Funny, Part II** (`Uni_5BFunny2`), the same way:
  deliver the ambassador to the conference, who leaves it to the
  player whom to negotiate with. Four unnamed planets, one for each
  delegation in the script's team order (Lyran 1026 at (300, 1,200),
  Klingon 1027, Hydran 1028, Mirak 1029, relation 4), the player's
  own 1030. The Lyran planet hailed by the pilot from 15 of its
  middle (`-hail '#1026' -reach 15`, radius 80): "Lyran Delegation:
  Yes, we would welcome your ambassador". The transporters (N), BEAM
  OUT (50, 427) and ENERGIZE (62, 380): "The ambassador has been
  transported", "Mission complete", Astounding Victory at 13:49, 300
  prestige, "The diplomatic conference seems to be going well". The
  Mirak's answer, by the script's text, is "for lunch!" *(seen in the
  script, not played)*.
- **The Wheel of Pain** (`Uni_6Wheel`), the same way: a freighter's
  distress call. HMS Zenith starts at (-1,000, 1,000); the Wheel
  Freighter (1026), Bloodsport (Mirak, relation 5) and the planet 1027
  (radius 150) at (700, -400). The deep scanners on (I) and the
  freighter hailed: "no lifeforms aboard that vessel", a recording.
  Bloodsport hailed from frame 18,000 explains the U-Ianna "psionic
  engine", and YES (85, 188) makes it Allied ("A wise decision"); the
  pilot held off from 19,261 to 19,460, or its turn to the next hail
  closed the menu. The planet hailed from 19.5 of its middle
  (`-hail-within 19.5 '#1027'`; at 17, the ship flew into it), reached
  at about frame 42,586: "a small, concentrated group of lifeforms...
  those coordinates will be the target for our marines". A pressed
  fifteen times stopped the ship at range 2.0 *(confirmed)*.
- Taking the planet *(seen, not traced)*: the script's lines want "We've
  captured the planet", after which Federation-built Wheel ships warp
  in. The security officer's strip (183, 75), CAPTURE (45, 43) and ALL
  MARINES (88, 217) every 1,300 frames from 43,500: the gauge went from
  19 against 0 to 16 against 0 by frame 66,000. The marines went one at
  a time, and none were left, with no line said. The transporters'
  BEAM OUT and ENERGIZE did nothing. The battle ran to frame 99,891
  without ending. Not won: the planet's 19 or so defenders want more
  marines across at once than these sends gave.
- The Wheel of Pain won with HMS Zenith and HMS Dependable, the planet
  bombarded before the marines went *(confirmed)*:
  - The H-MNV (8,013) and then the H-NEC+ bought at the shipyard hex
    (the second BUY took the row moved up), HMS Hurtle traded in:
    Zenith, the player's, had its 48 marines already. Alone in Zenith
    or with Hurtle, Bloodsport answered a hail only with "If you can't
    see it for yourself then I don't have the time to waste explaining
    it to you", and it and Blood Urn, starting beside the freighter,
    destroyed it by 1:15. So the snapshot was taken at the battle's
    start (20,450), without the speed raised.
  - The deep scanners on at 20,700 and the freighter hailed from 15
    (`-hail-within 15 'Wheel Freighter'`): "A recording?" Then
    Bloodsport (`-hail-within 60`), hailed at 22,782: the U-Ianna
    "psionic engine", with YES (85, 188) and NO. YES at 22,990, the
    pilot held from 22,790 and A ten times: both Mirak relation 2. Held
    still, the freighter was gone by 31,000 and three Cult Ships came;
    the allies destroyed them by 39,000.
  - Flown for the planet (1029) from 40,000 by the pilot's view clicks,
    the ship circled 110 to 190 out and drew away; a hold left on the
    hail had left the camera turned, and U and DeSelect, then keypad /,
    didn't help *(seen, not traced)*. With `-follow 40100 '#1029'` (T
    reaches the planet from 98 out) the helm took it in at speed 8.
  - A ten times at 53,300 stopped it at 16.3 of the HUD's range, 33
    from the middle: marines sent from there never crossed. Stopped at
    55,600 instead, at 1.4, they crossed: the gauge went from 20
    against 0 to 13 against 3, and then the marines were all spent.
  - From the same place, Z every 150 frames from 56,600 to 64,000, the
    planet targeted. Then the security strip (183, 75), CAPTURE (45, 43)
    and ALL MARINES (88, 217) at 64,400: 1 against 5 after it, and the
    battle ended at 66,061: "Astounding Victory!" at 21:40, 300
    prestige, none lost. The gauge wasn't read between, so that the
    fire wore the defenders down from 20 is *(inferred)*.
- **The Gates of Hell** (`Uni_7Gates`), the same way: find the
  U-Ianna planet Lu-Ese (1034, radius 150, at (700, 100), relation 2).
  HMS Zenith and HMS Dependable start at (-700, 100). The Mirak
  (Bloodsport, Skin Cape, Scalping Knife, Prey Horn, with fighters) and
  the Romulans (RIS Romulus ex Triumphus, Poena, Gavia, Ciconia), both
  relation 5, fight each other at the map's middle. The system is fenced
  by a field that destroys a ship near its edge. Ships destroyed there
  come back as new objects (ids 1672, 2488 and 2739 by frame 77,000).
- How far it got *(confirmed)*:
  - The planet hailed from 19.5 of its middle (`-hail '#1034' -reach
    19.5`), reached at about frame 44,928: "a large concentration of
    U-Ianna energy signatures... I'll feed the coordinates to the
    transporter room". Left at speed 3, the ship flew into the planet
    and the battle ended at 47,610.
  - A pressed ten times at 45,000 stopped it.
  - N, BEAM OUT (50, 427) and ENERGIZE (62, 380) at 45,600: "The
    landing party has arrived on the planet".
  - BEAM IN (150, 435) and ENERGIZE at 52,000 brought them back:
    "'Lu-Ese' means 'prisoner'... the only way to escape this system is
    to 'embrace peace at all costs'".
  - Bloodsport targeted from 50 out, the communications panel offered
    HAIL and WE SURRENDER (85, 212). HAIL gave the player's "We must
    find a peaceful solution" and "No response".
  - WE SURRENDER from there drew no answer. With the pilot fighting
    again from 70,000, HMS Zenith was destroyed: "Your forces were
    destroyed", Defeat at 28:41, -75.
  - The pilot's own hail of Bloodsport after the planet (`-hail-at 52300
    Bloodsport`) never began, so no surrender was made from close by.
- The script's lines go on *(from the code)*: "the ship that was just
  destroyed... it's reappeared", an enemy captain's "Surrender? I...",
  then "some kind of warp field is enveloping the [ship]... we're being
  pulled out of the system". So a surrender the enemy hears, likely
  from hailing range, is the way out *(inferred)*.
- Won with HMS Hurtle alone, as the Mirak's was won (below)
  *(confirmed)*:
  - From the save after Dance with `Uni_7Gates` named at 1,000, the
    move to the shipyard hex (375, 400) offered it; nothing was bought,
    so the player flew the heavy cruiser. With the fleet smaller the
    ids moved: Lu-Ese was 1031, and a hail of `'#1034'` found nothing
    and left the pilot idle.
  - `-pilot 14700 -hail '#1031' -reach 19.5`, the deep scanners on at
    15,000: the planet hailed at 17.5 by 18,220, held there from
    18,225 with A ten times. N at 18,700, BEAM OUT and ENERGIZE at
    18,800 and 18,840, BEAM IN and ENERGIZE at 25,200 and 25,240:
    "embrace peace at all costs".
  - The Mirak and Romulans fought each other some 18 to 30 out. The
    pilot's hail of Horn Trophy (`-hail-within 22`, now 3550, a ship
    come back) opened the communications panel at 25,782; HAIL
    (85, 188) and WE SURRENDER (85, 212) showed, but the pilot's next
    click never came. With the pilot held from 25,790 and WE SURRENDER
    clicked at 25,850, about 30 out: "We surrender.", "Enemy Captain:
    Surrender? I...", the warp field, "Mission complete". "Astounding
    Victory!" at 5:49, 300 prestige, none lost. So it isn't 22 the
    surrender needs; 50 was too far *(inferred)*.
  - Targeted with `-target`, T never left the planet, the Mirak being
    relation 5. Flown to Prey Horn by the pilot from 52,100, the
    cruiser was drawn into their fight and lost.
- **In Search of...** (`Uni_10Search`), the same way: put a survey team
  on the U-Ianna homeworld. HMS Zenith and HMS Dependable start at
  (-1,100, 100); the Paladin of Thought (1026, relation 5) waits at
  (-300, 130), and two planets, "Planet #1" (1027, radius 150) at
  (600, 1,100) and "Planet #2" (1028) at (600, -1,000), relation 2.
- How it was won *(confirmed)*:
  - The deep scanners on (I), and the Paladin hailed by the pilot from
    about 49 out (`-hail "Paladin of Thought"`). It turned hostile, and
    the pilot destroyed it by frame 25,000 (it scored 158 damage on the
    fleet in all). The script's claim-the-system dialogue was not
    needed.
  - Planet #1 hailed from 19.5 of its middle from frame 22,200
    (`-hail-at 22200 'Planet #1' -reach 19.5`), reached at 45,587. Its
    name read "U-Ianna Homeworld", and the scan said "strong U-Ianna
    energy signatures on this planet".
  - A pressed ten times at 45,700 stopped the ship at range 1.7.
  - N, BEAM OUT (50, 427) and ENERGIZE (62, 380) at 46,300: "survey
    team away". The battle ended at 46,800: Astounding Victory at
    19:09, 300 prestige, none lost. The debriefing told of a working
    Psionic Engine found there.
- **White Wedding** (`Uni_11Wedding`), the same way: the war's last
  battle. HMS Zenith and HMS Dependable start at (100, -700) with five
  Hydran allies (HMS Hydran Lord, Testament, Retribution, Baron Hapis,
  Baron Hakar, relation 2) near the middle. The Mirak (Doom Sight,
  Blade, WolfPack, Packmaster, relation 6) and the Mirak Admiral's
  Flagship (1031) are at about (670, 170), and the planetoid (1030,
  radius 150, relation 4) at (1,500, 100). By the script's lines, the
  Admiral is to be brought to the ground team on the planetoid, where
  a U-Ianna device is to turn his fleet. Killing him fails the mission.
- How far it got *(confirmed)*:
  - The pilot boarding the flagship (`-board "Mirak Admiral's
    Flagship" -unshield 6`) took it by frame 27,000: a survey there
    showed it in the player's slot (relation 1).
  - Left to fight on, the pilot fought the other Mirak, and the battle
    ended at 36,900: Devastating Defeat at 11:48, -75.
  - Held from 27,500 instead (`-hold 27500 32000`), the helm's follow
    of the planetoid (`-follow 27500 '#1030'`) kept about 77 out. A
    science officer's line came at 29,000: "massive U-Ianna energy
    signatures centered around the location of our ground team".
  - The pilot's hail of the planetoid from 32,000 (`-hail-at 32000
    '#1030' -reach 19.5`) reached 19.1 at 54,105; A pressed ten times
    at 55,000 stopped it (range 0.0).
  - The transporters' panel (N) showed one item to beam out. BEAM OUT
    (50, 427) and ENERGIZE (62, 380) at 55,400 moved it to BEAM IN.
  - No line followed, and to frame 78,244 nothing more happened.
- Not won: whatever was beamed down wasn't taken as the Admiral
  *(seen, not traced)*. The script's "Sensors confirm the Admiral is
  aboard this vessel", a scan line, suggests he must be found on a
  ship and taken from there *(inferred)*.
- Tried again as the Mirak's was won (below), from the save after
  Dance with `Uni_11Wedding` named at 1,000, an H-MNV (HMS Zenith)
  bought at the yard hex with Hurtle traded in, marines topped up to
  34. Not won *(confirmed)*:
  - The Mirak Admiral's Flagship is 1030 and the planetoid 1029
    (radius 150, relation 4). The pilot's boarding (`-board "Mirak
    Admiral's Flagship" -unshield 8`) took the flagship at 32,790; it
    turned relation 2. The line "The Mirak Admiral has been
    transported aboard" came, and N showed two icons under BEAM OUT:
    the marines and a figure, as on the Mirak side.
  - That line isn't the transport handler's: the script says it from
    another handler (0x10001cd4), which on the capture sets the same
    flag (+0x104c0) and creates the Admiral aboard through 0x10019980.
    Watched from 20,450 to 33,000, the transport handler (0x10002db0,
    loaded at 0xcc2db0) was called once, at 24,327, for the marines
    sent across (kind 6).
  - Held from 32,900, the pilot's hail of the planetoid from 33,100
    (`-hail-at 33100 '#1029' -reach 19.5`) circled, then closed slowly,
    reaching 19.5 at 61,519. A pressed ten times from 61,600 stopped
    it, HUD range 2.4.
  - N, the figure (52, 430) and ENERGIZE at 62,500 and 62,600 moved
    the figure to BEAM IN. ENERGIZE at (62, 380) and at (60, 395), the
    Mirak's, did the same.
  - No line followed, and nothing happened to frame 79,000. The
    script's message router (0x10017a70, at 0xcd7a70 loaded) got no
    message at all from 61,579 on: the game never told the script of
    the beam, so the handler's "on the planet" case (+0x150 of the
    person being 2) was never reached.
  - Why, read in the code and watched with `-watch` *(confirmed)*:
    - The game tells a script of an event through 0x40fbf1, called on
      the ship with the event's type. It sends only when the type's
      bit is set in the ship's notify mask (+0x6c), and for any type
      but 0x20002 clears the bit as it sends (0x40fc0c), so each
      notice is armed once. The script arms it again with message
      0x10000 (its 0x1001d170, which ORs the type into its own copy).
    - A transport is type 0x10000, sent for the ship that started it:
      from a transfer event (0x418754) or from the transporters
      themselves (0x44f4bb, modes 5 and 6).
    - The transport handler re-arms it only for a person (kind 9) beamed
      aboard while the Admiral flag (+0x104c0) is clear (0x10002def).
      Zenith's own marines, sent at 24,327 (kind 6), used Zenith's
      notice: its mask went from 0x30007 to 0x20007. At the planetoid
      beam the transporters' call to 0x40fbf1 (from 0x44f4a7) found the
      bit clear and sent nothing.
    - In the Mirak's (below), Talon's pilot never got close enough for
      its marines to go across, so Talon's mask stayed 0x30007 to the
      capture. Blood Urn's boarding party (kind 1) used Blood Urn's
      notice, not Talon's, and Talon's was left for the Admiral.
    - So the Hydran's can be won only if Zenith beams nothing before the
      Admiral: the allies board the flagship while Zenith only brings
      its shields down *(inferred)*.
- Won that way, a third time from the same save *(confirmed)*:
  - Zenith's pilot, set to board (`-board "Mirak Admiral's Flagship"
    -unshield 8`), was held from 24,150 with A pressed thirty times,
    before its marines could go across (at 24,327 the time before).
    Zenith beamed nothing, and the allies took the flagship between
    34,000 and 35,500.
  - The helm's follow of the planetoid from 35,700 (`-follow 35700
    '#1029'`) left Zenith at speed 1, so S was pressed thirty times from
    35,720. With A forty times from 40,380 it stopped at (1,300, 55),
    20.5 from the planetoid's middle, by 42,000; without them it struck
    the planetoid near 41,600.
  - The planetoid targeted at 42,950, N at 43,000, the figure under
    BEAM OUT (52, 430) and ENERGIZE (62, 380) twice: "The Mirak Admiral
    has been transported to the planet", then the ground team's lines.
    "Astounding Victory!" at 14:25, 300 prestige, "The Mirak are
    defeated!", no losses.
- **A battleship bought:** the hex at (375, 400) from the start has a
  shipyard. Its list holds the H-MNV battleship (BPV 371, 8,013
  prestige; six hellbores, four fusion beams), the H-BATSR, H-IRQ,
  H-DWL and more. BUY clicked three times bought the H-MNV (HMS
  Zenith) and, as the list moved, an H-NEC+ (HMS Dependable).
  HMS Hurtle was traded in from SUPPLY (728), leaving 19,686 prestige.
  The hex's Shipyard Defense was then won by the pilot: the Klingons
  (IKV, relation 6) against Federation allies and three Spacedocks,
  "Congratulations. You successfully defended the shipyard", 1:45,
  450 prestige. Dependable was lost. The Patrol offered next brought
  six hostiles at once, and the battleship went from 0.88 to
  destroyed in about 1,500 frames.

The X2 chain of the ISC war (Interceptor, Reclamation, Bleeding the
Apes) takes Gorn or Mirak players, not the Klingons the plan named, so
it was played in Gorn vs the ISC, whose SHIPYARD and SUPPLY are open
from the start (the Klingon, Lyran and Mirak campaigns against the ISC
have them dimmed). Begun with 30,000 prestige and `Uni_X2M1Interceptor`
named; the 800 stored with Peace's trigger ([sds.md](../formats/sds.md))
was raised as well, so Peace In Our Times, the first mission, didn't
come first *(seen, not traced)*:

- **Interceptor:** board the ISC courier, take its battle plans, then
  push it into the black hole at (0, 0). Bought at the start, a G-CA+
  heavy cruiser (the top row, G-BATS+, is a battle station that
  doesn't move). Flown by the pilot with `-unshield 8 -board '#1026'`
  ([battle.md](battle.md)), the courier was captured ("Objective
  complete. Target Captured", then "We have the data. We can now
  safely push the freighter into the black hole") and drifted into the
  hole itself. The debriefing at 2:36: "Congratulations. You've
  successfully retrieved the battle plans and disposed of the
  evidence", 300 prestige. The first move after offered Reclamation,
  named with 450; the player's ship was then a light cruiser, GCS Horn
  *(confirmed)*. An earlier run lost the courier: the pilot's clicks
  sent the marines as a hit and run, fixed since.
- **Reclamation** (`Uni_X2M2Reclamation`): board a space station held
  by a rogue Gorn faction and take back the ground commander it holds
  prisoner, "or a better way". GCS Horn starts at (-1201, 342)
  with three Gorn cruisers (GCS Iron Will, Ultimate Wrath, Spine); the
  Base Station is at (600, 100), a Listening Post (relation 4) at
  (-600, 400). Flown straight in by the pilot, the ship was seen by a
  cruiser sweep; the pilot destroyed two cruisers and the base
  destroyed it ("Devastating Defeat"). The quiet way, as the script
  reads *(from the code; the script loaded at 0xcc0000, addresses as
  in its file)*, each step seen to bring its line *(confirmed)*:
  DEEP SCAN (the science officer at (183, 52), then (87, 117)) reaches
  the script's scan handler (event 0x100, 0x10015830 sending it on),
  which sets a flag; a timer then shows "All intruders..." and, once
  the relay is targeted within range 10, adds a science team (0x15) to
  the cargo (0x1001a680). Beamed to the relay (the transporters, `n`,
  their second BEAM OUT icon and ENERGIZE), "science team arrived";
  within range 5 came the relay's chatter, then the base's access code.
  With the Base Station targeted, the communications officer and
  Trasmit Code (option 0xc): "Affirmative... proceed to the base to
  make your delivery"; a later hail (0xa): "Proceed with your
  delivery. Then leave the system." The code turns the base and the
  cruisers neutral (relation 5; the script's slot 2 is the base, slot 3
  the relay, read with `-survey`). The line that wins it, the
  commander's, comes when the base is captured, or when cargo of type
  0x12 is beamed from the base to the player. A beam fails while the
  far ship's shield facing is up, whatever the player's own shields:
  the transporters' check (0x44fa65) gives -1 then, and only ships of
  one team are let through anyway *(from the code; confirmed with
  `-watch`, -1 on every try under the base)*. The base's hold has one
  kind of cargo, type 2 (BEAM IN's item read as 0x82, 0x80 marking a
  beam in), so no beam brings the commander *(confirmed)*. From a
  snapshot under the base after the code, none of these moved
  anything: spare parts or men beamed out, BEAM IN, marines on CAPTURE
  or HIT & RUN, the ship's own shields lowered first (K opens the
  shields panel, LOWER at (133, 391)). At normal alert the weapons
  aren't charged and Z fired nothing. At red alert, a volley and
  marines: "TRAITOR! You shall die the death of a coward!", and the
  light cruiser was destroyed within 500 frames, 41 damage scored, the
  base's shield taking all of it. An earlier volley from the pilot
  (`-unshield 1`) went the same way in about 150 frames. Hailing after
  the commander's line (0xb) would bring war, then the victory on a
  timer. Taking the base, with its 12 marines, wanted more than the
  light cruiser. Won with a G-BB battleship (GCS Eradicator) bought at
  the start from the save after Interceptor, the light cruiser traded
  in (19,742 prestige left). The same quiet steps took longer at the
  battleship's speed: the relay reached by 19,000, the scan, the
  science team and the code at 19,000 to 20,550, and the base followed
  from 20,800, under it by 25,400; the code's lines came as before
  *(confirmed)*. Flown by the pilot from there (`-unshield 6 -board
  "Base Station"`), the first volley showed the base's facing at 0, but
  10 again some 90 frames on, before the marines went; the battleship
  was worn from 0.99 to 0.23 by 26,191 and lost ("Devastating Defeat",
  6:26, -75 prestige). By hand it was taken: red alert, then every 60
  frames from 25,640 Z and, 10 to 30 frames after it, the security
  officer's CAPTURE and ALL MARINES. "TRAITOR!" came at the first
  volley; the base was the player's (relation 1) between 26,100 and
  26,400 ("Objective complete. Target Captured", the marines' gauge at
  15 to 0), and the Security line followed: "The Legend has been found
  and transported back to our ship". The debriefing at 6:33:
  "Astounding Victory!", 300 prestige, "You have returned Selot Rex to
  the Gorns". The facing coming back may be the station turning, not
  its shields mending *(inferred)*; marines sent every 60 frames got
  across in one of the gaps *(confirmed)*.
- **Bleeding the Apes** (`Uni_X2M3Apes`), named in a copy of the save
  after Interceptor: the light cruiser was destroyed near frame 14,760
  by CA-9 Demolition; a G-CA+ bought first (GCS Firedrake, the light
  cruiser traded in) by about 17,000 against the I-CC; sent at the
  Invasion Ship with `-attack`, chased down before it got there. Lost.
  Then with the G-BB battleship (8,294 prestige). The shipyard's list
  can't be scrolled by its track or the arrow keys, but entered again
  after a trade-in it began at G-CM, with the G-BB on its sixth row
  *(seen, not traced)*. The player flies the fleet's first ship: with
  the G-CA+ ahead of the battleship, the G-CA+ was destroyed by 19,000
  and the battle ended. With the G-CA+ and frigate traded in, the G-BB
  led, and was lost three ways, fighting (2:19), with
  `-bombard "Invasion Ship" 6` (2:43; it closed to range 3, and an
  invasion ship reached the planet) and with `-attack` (2:55). Each time
  "Your forces have been destroyed", the battleship taking only 857 to
  1,221 damage while the enemy lost 58,066 to 76,947 BPV. The pilot's
  log on the `-attack` run says why: the first Invasion Ship (an I-CLG)
  was at range 80 when the pilot took over, 35 seconds in, and five or
  six hostiles wore the battleship from 0.99 to 0.61 before it was
  within 60 of it, its phasers never charging past 4 of 20 once in
  reach; the transport's health stayed 1.00 to the end. A survey showed
  the two Invasion Ships, the ISC's BB-1 Galactic Peace and the planet,
  where an object "???" appeared ten frames before the battle ended.

  The script *(from the code)*: its lines are a table of 0x21 string
  objects 16 bytes apart from 0x10052ab0, played as Reclamation's are.
  Its destroyed handler (0x10001dd0) goes by the script's number for
  the ship lost: 500 and 501 are the two Invasion Ships, one lost
  bringing "We have destroyed one of the ISC troop transports" (line
  0x1a), both "the ISC incasion force has been destroyed" (0x19); 200
  and 201 bring "We've lost one of the troop transports" and "Our troop
  transports have been destroyed" (0x1c, 0x1b), though no such ships of
  the player's side were in the battle *(seen, not traced)*; for 400 it
  reads a state of the object, 1 bringing "Our ground forces are
  victorious" (0x16) and 2 or 4 "Our ground forces have been destroyed"
  (0x17). Another handler (0x100020d0), for numbers 100 to 102, brings
  "The ISC have taken the planet" (0x1f) while the invasion team still
  has a ship *(from the code)*; which event calls it isn't traced.

  Retried from Interceptor's save, a G-BB bought as for Reclamation and
  the battle's start kept as a snapshot. The escort grows with the
  fleet: against the G-BB alone, BB-1 Galactic Peace and its fighters;
  against three ships, BB-3 Eternal Peace and DN-1 METRO besides
  *(confirmed)*. With the G-BB alone, wherever it was, the Invasion
  Ships came to the planet near frame 19,400 (1:45) and the battle
  ended with "GCS Eradicator has been destroyed!" and "Mission failed",
  the ship whole and still where it started when it was left orbiting
  *(seen, not traced)*. The pilot's `-attack "Invasion Ship"` closed
  to range 1 of them; the facings toward them went down and at 19,500
  the battleship read slot 4, relation 6, the invasion team's: taken
  by their troops *(inferred)*. Sent at the planet (`-board`,
  `-bombard` at 4 to 25), the pilot didn't slow in time: the planet's
  range is from its middle and the ship hit it at about 14. Won with
  three ships: from SHIPYARD again after the G-BB, a G-DN dreadnought
  (GCS Snarl, 3,482) and a second G-BB (GCS Drakorra, 8,294), 7,966
  prestige left, the G-BB still first. The pilot sent at the Invasion
  Ships with `-attack`, the wingmen fought beside it, and the invasion
  force was destroyed by 20,500 ("We have destroyed one of the ISC
  troop transports", then the line for both) *(confirmed)*. That didn't
  end the battle: fighting on, the fleet was lost by 23,370. Left from
  20,600 by hand instead, a high-energy turn (the helm's (87, 117)) and
  S pressed eleven times, GCS Drakorra flew off the map with the escort
  behind it, the other two lost on the way: "Mission complete", then
  "Victory!" at 3:31, 225 prestige, "Without their reinforcements, the
  ISC troops on the planet surrendered". Without the turn it went off
  the map westward and "Mission complete" came too.

The Mirak Campaign (last on the New Campaign list, at (146, 364)) was
begun the same way: the frigate Battle Roar and 50 prestige, raised to
30,000 with `sfc campaign`, and `Mir_1Desecration` named at 1,000.

- **The shipyard:** the start hex has none. One move down and left from
  it (MAP, then the hex at (285, 350)) reaches a hex whose SHIPYARD is
  open, and the move brings missions, so "Unable To Move" must be
  dismissed (OK, (316, 383)). Its list holds the Z-BB battleship (BPV
  376, 8,121 prestige; ten disruptors, eight B and two C missile racks,
  twelve phasers), the Z-BATS, Z-NCA, Z-CA and more. The list's order
  moved from run to run with the clicks' timing: Z-BB was at y = 392
  when SHIPYARD was clicked at 13,000 and the list at 14,300. Bought
  (BUY, (362, 438)), it became the battleship Talon. SUPPLY's TRADE IN
  under the frigate (196, 248) left Talon the player's ship and 22,029
  prestige *(confirmed)*. Buying more afterwards put a frigate first and
  the player back in it: the list moves under each BUY, and the fleet
  is listed smallest first, the first the player's (below).
- **Desecration** (`Mir_1Desecration`), as the Mirak: guard six Mirak
  Coffins (relation 2, at about (490, -100)) against Lyran raiders.
  Talon starts at (300, 100), the first Lyran, Red Claw Sword (an
  L-INT, relation 6), at (-500, 100). Left to the pilot, Talon fought
  it from range 0 to 10 and was destroyed: "Your forces were
  destroyed", 6:32, -75. Talon took 835 damage and scored 289, and the
  interceptor's health stayed at 0.98 or more.
- What was seen *(seen, not traced)*:
  - Through the fight the HUD's weapon list showed the disruptors and B
    racks as "0-0 (0)", while the two C racks showed 0-24 and then ran
    dry ("Missile lost due to control limit!").
  - With no target held the phasers showed 0-0 too, so 0-0 may only mean
    nothing in reach. A Dragoon's hellbores showed 0-0 while they
    charged too, so for the disruptors it fits their never being armed
    (below).
  - The weapons panel's NORMAL (100, 430) clicked at the start changed
    nothing.
  - The energy panel (.) showed 78 power, 43.5 used and one row at
    36.0.
- The disruptors, surveyed (`-survey` prints each mount's weapon, then
  what it holds and what its shot takes, +0x3c and +0x38):
  - Talon's 25 mount slots held 15: three Dis4 (5), two DroB (22), two
    DroC (23), five Ph1 (33) and three Ph3 (35). The shiplist's counts
    above are more than that, for a reason not traced. Red Claw Sword's
    held five Dis4, three ESG (17), six Ph1 and two Ph3 *(confirmed)*.
  - The disruptors arm: each takes 2 a shot, filled from 0 at about 2.1
    every 1,000 frames, and held its 2 from frame 21,000 with Talon left
    at its launch speed under red alert *(confirmed)*.
  - Flown by the pilot at full speed, they filled to 1.6 by 20,500, then
    drained some 1 every 1,000 frames to empty and filled again only
    once the fight slowed Talon, near 22,300. Red Claw Sword's were full
    from the start and overloaded to 4 *(confirmed)*. It is the drain the
    Dragoon's hellbores showed at full speed; that it is the energy the
    movement takes is *(inferred)*.
  - So the pilot now keeps to a quarter of the ship's speed while a
    disruptor is short, as for hellbores, and fires with one armed and
    the target within 41 and 90 degrees of the bow. Flown so, Talon's
    disruptors held 2 from 21,000, fired at 22,000 and again every 1,000
    to 2,000 frames *(confirmed)*. It still lost: destroyed near frame
    34,000 at 0.39 health, Red Claw Sword at 0.81 to 0.88, which rose
    between hits.
  - Held to range 9 as well, at NORMAL, Talon was destroyed by 30,500,
    Red Claw Sword at 0.95.
  - Overloaded: the weapons panel's tab at (15, 320) shows the
    shuttles' panel and, pressed again, a weapons panel, a different
    group each time (the missiles, then the disruptors); its OVERLOAD
    (100, 444) changed only the weapons selected, one mount of the three
    in two tries, and clicks on the ship's diagram selected nothing
    *(seen, not traced)*. `AllWeaponsOverload=9` in the install's
    `Assets/specs/bindings.ini` (shipped unbound) and 9 pressed at
    19,762 overloaded all three: 4 a shot, full by 21,000.
  - Overloaded and held to range 9 by the pilot, Talon's disruptors
    fired from range 4 in at about 23,000 and again every 1,000 to 3,000
    frames until they were shot away one by one from 29,000. Talon was
    destroyed near 35,700 (the battle ended at 35,970), Red Claw Sword
    worn to 0.62 *(confirmed)*: the closest yet, not won.
- Keeping the bow on Red Claw Sword, each tried once with the
  disruptors overloaded and held to range 9 *(confirmed)*:
  - As above, within range 10 it was within 30 degrees of the bow 47%
    of the time and more than 90 off 28%, astern for 2,000 frames at a
    time. Talon, kept to a quarter speed while a disruptor charged and
    half that with the enemy off the bow, made 3 to 5 and turned some 8
    degrees in 100 frames; at 9 to 12, 14.
  - Full speed with the enemy within 15 and more than 60 degrees off:
    60% within 30, 17% beyond 90, but at 30 the phasers drained to 0
    and Red Claw Sword stayed at 0.84 to 0.92; Talon lasted to 50,600.
  - Half its most there instead: 49% and 27%, lost at 33,700, the
    enemy at 0.82.
  - Full speed only with the enemy more than 90 degrees off: 27% within
    30, lost at 34,650, the enemy at 0.62.
  - The helm panel's middle swirl (90, 105) is the "180 Degree High
    Energy Turn" (its hint): clicked with the enemy at 160 degrees, the
    turn began 150 frames later and swung Talon 120 degrees in 100
    more, still showing a chance for HET of 50. Clicked by the pilot
    with the enemy within 15 and more than 135 off, every 1,500 frames
    at most, it left Talon at speed 0 to 1 after each: 52% within 30,
    lost at 40,700, the enemy at 0.85.
  - None was better than the pilot as it was, so it was kept.
- **Won with a second ship** *(confirmed)*:
  - After the Z-BB's BUY the class left the list, so a second couldn't
    be bought; the row below moved up and was selected. Z-BTSF+ is a
    battle station. The new heavy cruiser Z-NCA (BPV 158, 1,919; four
    Dis3 forward) clicked at (180, 211) and bought (BUY again) became
    Skin Cape, and the frigate traded in after, leaving 20,110.
  - The fleet is listed smallest first (Frigate, New Hvy, Battleship),
    and the first is the player's ship, so the player began in Skin
    Cape and Talon came as a wingman. F6, F7 and F8 (the jumpship keys
    `bindings.ini` names) didn't move the player to Talon.
  - With two ships the mission sent two Lyrans, Leaper and Jungle King,
    in place of Red Claw Sword.
  - The pilot flew Skin Cape, overloaded by 9 at 19,762 (the key bound
    as above), with Talon flown by the game. Skin Cape was destroyed
    near 27,700 and the game moved the player to Talon, still at 1.00;
    the pilot destroyed Jungle King by 35,000 and Leaper by 37,100:
    "Mission complete", "All the Lyran vessels have been neutralized".
  - The debriefing: "Victory!", 10:10, 225 prestige; "It is a shame
    that you allowed the Lyrans to desecrate our dead" (the Coffins,
    allied losses 999), "None of the Lyran scum survived. Excellent."
    557 damage taken, 1,313 scored.
  - The clicks, from the campaign save with `Mir_1Desecration` named at
    1,000 (`sfc campaign`): the save's start (2,100 to 3,100 as above),
    MAP (53, 254) at 10,000, the hex (285, 350) at 10,100, SHIPYARD
    (53, 346) at 13,000, OK (316, 383) at 13,700, Z-BB (180, 392) at
    14,300, BUY (362, 438) at 14,400, Z-NCA (180, 211) at 14,600, BUY
    at 14,700, SUPPLY (53, 323) at 15,000, TRADE IN (196, 248) at
    15,500, MISSIONS (53, 277) at 16,000, the mission (544, 203) at
    16,500, (598, 501) at 17,800 and 18,800; then 9 at 19,762 and
    `-pilot 19790`.
- **Massacre** (`Mir_8Massacre`), as the Mirak, won with two
  battleships once a recorded game showed the transport boarded (the
  last items). Played from
  the save after Desecration's win (Talon alone, 20,335 prestige,
  Dilithium Dance named next). Missions stayed dimmed when ships were
  bought before the first move; moved to (420, 365) first, ships bought
  then (below), MISSIONS offered Massacre *(seen, not traced)*. The briefing: capture the Lyran station, the "Medical
  Outpost" (1029, relation 6, it launches fighters), or destroy it, and
  don't let the transport (1028) carry the staff away; reinforcements
  will come. Two Lyran ships (Red Claw Sword and Hunter's Domain) guard
  it. Talon led, Skin of Sea behind. Each run below lost Talon; the
  player moved to Skin of Sea, and the battle ended soon after.
  - The pilot on the nearest enemy, overloaded with 9: Talon destroyed
    near frame 29,000 at range 0 to 2; the Lyrans kept 0.96 to 0.99.
  - The pilot on the station (`-attack "Medical Outpost"`), overloaded:
    the station was circled at range 14 to 18 and never fired on, the
    disruptors held for range 9. The pilot now lets them fire at a
    body. Again, not overloaded: Talon lost near 26,400, the station
    left at 0.97.
  - Boarding (`-board "Medical Outpost" -unshield 6`): one party of
    marines went across near frame 25,000 once its facing shield was
    down, and the station stayed Lyran; Talon lost near 31,500.
  - Holding Talon still until the Lyrans came out, then attacking them
    by name before the station (`-pilot 25000`), overloaded: they came
    within range 19 by 25,000, and Talon lost, Red Claw Sword left at
    0.95 after 5,000 frames at range 0 to 5. With the pilot no longer
    holding normal disruptor shots for range 9: lost the same way, the
    Lyran closing to range 1 to 3 at speed 15 to 22 against Talon's 6.
  - The purchase: the clicks below, read from screenshots, bought the
    Z-DN (3,644; prestige 20,335 to 16,691), then the Z-BC+ (1,425; to
    15,266), which is Skin of Sea, a heavy cruiser in `shiplist.txt`
    with two disruptors. The Z-DN never showed in the fleet. Bought
    alone, the prestige was taken and Talon went into Massacre by
    itself. The mission then sent one Lyran, Jungle King, not two.
  - Why: from this save the first ship bought is lost, whatever its
    class, and the next joins *(seen, not traced)*. Bought first, a
    Z-CC (1,457) was paid for and missing from SUPPLY, as the Z-DN was;
    a Z-FF (301) bought first was lost the same way, and the Z-DWD
    bought after it joined, named Battle Roar (the traded-in frigate's
    name). From the campaign's start the first purchase, Talon, joined.
    This save lost Skin Cape in Desecration, and the first purchase
    taking its place in the fleet, unseen, would explain it
    *(inferred)*. The rules allow three owned ships
    (`MaximumOwnedShips` in the single-player `Economy.gf`), and
    nothing there or in `Ship.gf` limits a class by rank.
  - So a Z-FF was bought first, to be lost, then a Z-BB (8,121): the
    fleet was Talon and the battleship Blood Urn, 11,913 prestige
    left. The clicks: as below, but the Z-FF (180, 315) at 13,700, BUY
    at 13,800, the Z-BB (180, 340) at 14,100, BUY at 14,300. With two
    ships the mission sent two Lyrans again. Flown by the pilot from
    the start: Talon lost near 27,500, to the Lyrans and two ships that
    came later (1132, 1133, one worn to 0.62), and Blood Urn near
    32,300, Red Claw Sword left at 0.95.
  - Measured with `-shots` (the same fight, from the battle's start to
    frame 28,000):
    - Talon's three disruptors fired about 8 times from 22,438 to
      26,613, the first two from range 40; full mounts also lost a
      little charge at a time without firing (2.00 to 1.95, 1.98 to
      1.96). The Lyrans' five each fired far more, mostly overloaded
      (4 to 0): Red Claw Sword's mounts fell 51 times, its ESG 4.
    - What Talon hit did little: a Lyran facing lost 64 to 900 of its
      2,816 to 4,352 (128 a box), and the health went from 1.000 to
      0.995.
    - The drones: 235 seekers came out (`tEntity_Seeker`), with no
      mount falling as they did, so Talon's and Blood Urn's racks; the
      Lyrans carry none *(inferred)*. 63 flew straight on for about
      280 frames and 3,100 units and left the map; 166 were gone
      within 150 units and 2 to 17 frames of where they came out, the
      Lyrans by then within range 9 of Talon, inside their ESGs' reach
      *(inferred)*. 36 more drifted (`tEntity_DriftingSeeker`), ten of
      them from frame 20,650, before any target was in range.
    - From 24,877 the pilot fought the station's fighters (1132, 1133,
      1144, 1145), the nearest enemies, at range 0.1 to 0.7, while the
      Lyrans fired on it: Talon fell from 0.93 to 0.39 by 26,103.
    - Blood Urn, flown by the game, fired only at the station from range
      76 until 27,833.
  - Held off (`-standoff`, the pilot's own target choice passing over
    the fighters): from 15, with the range to open to before turning
    back first 30 and then 17, Talon ran from 23,250 on and the Lyrans
    kept pace at 12 to 15.5; it hardly fired (151 shots), lasted to
    32,390 and the battle ended at 7:58, "Devastating Defeat", −75.
    From 10, turning back at 12, it fired 397 times and lasted to
    35,762, the longest yet, but the Lyrans ended at 0.97 and 0.98:
    "Devastating Defeat" at 9:32, −75.
  - Talon alone against Jungle King, attacked first, from the start or
    after waiting: lost both times. Jungle King was worn to 0.74 to
    0.77 and repaired to 0.89 while Talon fell. The debriefing:
    "Devastating Defeat", 6:27, −75 prestige, 619 damage scored and 912
    taken.
  - The script, loaded at 0xcc0000 (lines from 0x10054db0): 0x12 the
    transport launched, 0x13 and 0x14 friendly and enemy
    reinforcements, 0x15 the transport destroyed, 0x16 the station
    destroyed, 0x1c the station captured, 0x1d the transport escaped,
    0x1e "We've done it". At the battle's start (0x10001ad0) it sets
    three timers: 0x7d2 at 7.0 for the transport, 0x7d0 at 8.0 for the
    friendly ships, 0x7d1 at 9.0 for the enemy's, all handled at
    0x10001b20 *(from the code)*. The first fired between frames 26,000
    and 28,000, the other two between 28,000 and 30,000 *(confirmed)*.
  - What they bring, seen with `-survey`: the Evacuation Transport
    (slot 6, relation 6) from the station, at (111, -26) by 27,500,
    heading east at about 0.15 a frame; it leaves at 9:37 wherever it
    has reached (below). The friendly ships, Prey Horn, Rapier,
    Death Howl and two Invasion Force (slot 1, relation 2), appear at
    the player's start (897, -697) and go after it, and the enemy's, a
    second Red Claw Sword and Jungle King with four fighters (slot 3),
    near Talon *(confirmed)*. Held still, Talon was lost by 28,000:
    "Devastating Defeat" at 6:41, the Lyrans having "allowed their key
    personnel to escape".
  - Sent after the transport (`-standoff 10 12 -attack "Evacuation
    Transport"`), Talon circled it at range 40 to 100 and was lost
    without coming nearer, in four runs, and with the pilot taking
    over only at 26,000, never having pressed the helm's follow, too.
    It turned on through the bearing wanted and round again; why
    isn't traced *(seen, not traced)*. With the pilot now following with the helm
    within range 80 (see [battle.md](battle.md)), T picked the
    transport at range 59 and Talon reached it by 28,500; the
    transport was gone near 32,400, Talon lost near 35,000. The
    debriefing: "Defeat" at 8:43, 0 prestige, "The transport you
    stopped contained key personnel ... Unfortunately, the station is
    still under Lyran control". So the win needs the station taken as
    well *(inferred)*.
  - Boarding the station after the transport (`-board "Medical
    Outpost" -unshield 8` added): Talon, at 0.69 health and speed 3 by
    then, was lost at range 34 from it. Boarding it first, before the
    transport came (`-unshield` 8 and 4): Talon reached it near 25,000
    at 0.90 to 0.93; its facing shield read 0 at about 24,600 and was
    back up to 9 to 15 when the marines went, and the station stayed
    Lyran. Talon was lost by 29,000, the pilot flew Blood Urn on until
    it too was lost by 35,000, and the transport escaped
    *(confirmed)*.
  - Boarding the station first again, Talon and Blood Urn
    (`-board "Medical Outpost" -unshield 3`): the marines went near
    24,600 with the facing shield at 0. Its gauge ("CONTROLLING
    RACE", holders left) read the station's 21 defenders falling by a
    few each wave, to 0 by 30,500, but the station stayed Lyran: each
    ship sent 7 to 9 at a time, some 2,600 frames apart, Talon twice
    and Blood Urn three times, and the station sent 25 of its own at
    Talon (hit and run). Watched with `-watch`, the capture came
    (0x432bc5, at 30,306 and 32,850) for Talon, the first to board,
    already destroyed; surveyed, the station stayed slot 5, relation 6
    *(confirmed)*. Why the capture went to Talon is in
    [battle.md](battle.md). "Devastating Defeat" at 7:33, −75.
  - With the pilot holding off from the enemy (`-standoff 10 12`)
    between sends, Talon sent one party (24,681, 9 marines) and
    Blood Urn two (30,012 and 31,396); the station was captured at
    32,158 and was the player's (slot 0, relation 1) by 34,000
    *(confirmed)*. The transport, launched near 27,000, escaped:
    "Devastating Defeat" at 9:34, −75, with the script's line 0x9,
    the plant out of commission but the transport away. Chased then
    (`-attack-after "Evacuation Transport"`), Blood Urn, at 0.73,
    closed at about 0.07 a frame against the transport's 0.15 and
    the range grew from 60 to 115. The script's line 0x6 praises a
    station taken before the transport could launch, and 0xa both
    done *(seen, not traced)*. Taking it before the launch would need
    some four waves against 21 defenders, beyond 2,600 frames apart
    *(inferred)*. Attacking the transport first and then boarding
    (`-attack`), Talon stopped the transport again and was lost at
    range 35 from the station.
  - Blood Urn alone (Talon traded in, 15,960 prestige left): one
    Lyran, Jungle King, came; Blood Urn fell to 0.49 by 26,074 and was
    lost, "Devastating Defeat" at 4:33, −75. The trade-in's clicks:
    SUPPLY (53, 323) at 15,000, TRADE IN (196, 248) at 15,500,
    MISSIONS at 16,000 and the mission at 16,600.
  - The clicks, from that save: MAP (53, 254) at 10,000, the hex
    (420, 365) at 10,100, SHIPYARD (53, 346) at 13,000, the cruiser
    (180, 237) at 13,700, BUY (362, 438) at 13,800, (180, 211) at
    14,100 and BUY at 14,200, MISSIONS (53, 277) at 15,000,
    the mission (544, 203) at 15,600; then as for Desecration.
  - A recording of the mission played by hand, a Z-CVE+ alone at a
    low rank, showed the way *(seen, not traced)*. Its escort was one
    L-POL. The player held the transport in the tractor beam at range
    1.8 and sent marines across, never going near the station. The
    station fell to the allied reinforcements' marines ("Marine
    Commander: The station is ours", 3:16 on the mission's clock,
    1:54 after the transport came out). Then the transport, boarded:
    "The transport has exploded. They must have executed a
    self-destruct", "Evacuation Transport has been destroyed!",
    "Mission complete".
  - Here the escort grows with the fleet *(seen, not traced)*. A Z-CC
    alone (Talon traded in, 40 marines bought) met an L-BCPP, Hunter's
    Domain. It was worn from 0.96 to 0.34 within 1,000 frames beside
    the station, and lost near 28,000 whether it closed, held still or
    held off. A Z-FF alone met a Lyran light cruiser.
  - Talon alone, held off (`-standoff 10 12`), was at 0.86 when the
    transport left at 9:37: "Devastating Defeat", −75, the allies
    never taking the station. The transport left at 9:37 in a second
    run too, chased to range 4 and boarded while its shield held at 7
    (marines sent every 600 frames did nothing) *(confirmed)*. So the
    leaving is by time, not place *(inferred)*.
  - A ship to board that hasn't come is now waited for, the pilot
    fighting meanwhile (see [battle.md](battle.md)). Chained from a
    snapshot at 29,000 (Talon at 0.90 after holding off), with
    `-board "Evacuation Transport" -unshield 3`, the transport's
    facing went down at range 4, marines went three times, and it was
    gone at 32,514 *(confirmed)*: the battle went on past 9:37. The
    station boarded next was kept; Talon was lost at 12:46, "Defeat",
    0 prestige ("The transport you stopped ... the station is still
    under Lyran control"). Held off instead, Talon was lost at 12:28,
    the allies again not taking it. Attacked rather than boarded
    (`-attack`), the transport stayed at range 20, Talon making 17 to
    19 against its 20.
  - Won: Talon and a second Z-BB, Blood Urn, Talon's marines bought up
    to 72, its most, flown with `-pilot 19790 -standoff 10 12 -board
    "Evacuation Transport" -board "Medical Outpost" -unshield 3`. The
    transport was gone by 30,412. Talon was lost by 32,500 and the
    pilot went on in Blood Urn, which sent marines to the station at
    33,362 and 35,048. The station was the player's by 36,852:
    "Astounding Victory!" at 9:59, 300 prestige, "Not only did you
    deal with the base, but you stopped the transport before it could
    escape" *(confirmed)*. Talon alone with 72 marines had the
    transport by 32,671, but at 0.50, and was lost before reaching
    the station.
  - The purchase: MAP (53, 254) at 10,000, the hex (420, 365) at
    10,100, SHIPYARD (53, 346) at 13,000. Then the list's down arrow
    (621, 415) six times, 100 frames apart, from 13,300. It scrolls
    one row a click and stops at six; at 60 frames apart it didn't
    move. Then the Z-BB (180, 341) at 14,300 and BUY (362, 438) at
    14,500. A row clicked 200 frames after the scrolling wasn't taken
    and BUY bought the row at the top. SUPPLY (53, 323) at 15,000,
    MISC (145, 372) at 15,400, the marines' + (424, 300) 40 times, 30
    frames apart, from 15,500, DONE (166, 456) at 16,800, MISSIONS
    (53, 277) at 16,950 and the mission (544, 203) at 17,350
    *(confirmed)*. A Z-CC, a Z-POL or a Z-BTSF+ bought first from this
    save joined the fleet. A row click that wasn't taken would
    explain the "first purchase lost" above *(inferred)*.
- **The Battle of Claw's Edge** (`Mir_9Edge`), as the Mirak, the next
  in the campaign's list after Massacre (`Mirak - Mirak.mct`), named
  at 1,000 in the save after Desecration's win: won. The fleet bought as
  for Massacre (a Z-FF to be lost, then the Z-BB Blood Urn) and the
  same clicks; the mission was offered first at the same hex. The
  defence of the Mirak planet Claw's Edge: Talon and Blood Urn start by
  the planet (1,200, 1,300), five Mirak ships (Monster, Prey Horn,
  Rapier, Foil, Wolverine; relation 2) south of them, and four Lyrans
  (Junglecat, Ferocious, Firestar, Utmost) and two "Invasion Force"
  ships (relation 6) near (60, 400). Flown by the pilot from the start
  (`-pilot 19790`), the Lyrans were destroyed between 25,450 and
  33,288, the invasion ships at 27,811 and 28,381, Talon kept at 1.00:
  "Astounding Victory!", 7:23, 300 prestige, no ship of ours or our
  allies lost ("Outstanding work, Sub-Commander", though the header
  still says Lt. Commander) *(confirmed)*. Saved after it (DONE at
  40,500, SAVED GAMES at 42,500, SAVE at 43,000): 12,213 prestige, and
  `Mir_10Search` named next at 400, the script the mission names.
- **In Search of...** (`Mir_10Search`), as the Mirak, from that save:
  won. MAP (53, 254) at 10,000, the hex (430, 330) at 10,100, MISSIONS
  (53, 277) at 13,000 and the mission (544, 203) at 13,600; MISSIONS
  stays dimmed until the fleet has moved a hex. The same map as the
  Federation's: Talon and Blood Urn at (-1,100, 100), the Paladin of
  Thought (relation 5) at (-318, 59), Planet #1 at (600, 1,100) and
  Planet #2 at (600, -1,000).
  - Flown as the Federation's (`-key 19800 i -pilot 19790 -hail
    "Paladin of Thought" -hail-at 22200 'Planet #1' -reach 19.5`): the
    Paladin destroyed at 23,574, Talon down to 0.80, Planet #1 (the
    U-Ianna Homeworld) hailed at 42,382. Left to the pilot after that,
    "Your forces were destroyed" at 17:30, −75. Held from 42,395
    (`-hold`) with A pressed ten times, Talon stopped at the panel's
    range 1.93 *(confirmed)*.
  - The Mirak's Transporter panel isn't laid out like the
    Federation's, so (50, 427) and (62, 380) send nobody. Under BEAM OUT
    it shows two icons, at (17, 435) and (37, 435). The second is drawn
    as a transporter bomb (`F#TRANSPORT_BOMB_bmp`), but here it is the
    survey team. ENERGIZE is the blade under the TRANSPORTERS banner,
    at (60, 395); a click there clears the chosen icon. The centre's
    arrows (120, 440) and the square dial at (143, 378) ("Transport...")
    sent nobody: the transporters' check (0x44fa65), watched, was
    never reached *(confirmed)*.
  - The second icon at 45,100 and ENERGIZE at 45,140: "Astounding
    Victory!" at 17:35, 300 prestige, none lost, the debriefing up by
    46,000 and telling of a working Psionic Engine *(confirmed)*. The
    first icon with ENERGIZE ended nothing *(seen, not traced)*.
  - Its Auto Save, after DONE at 46,500: 12,513 prestige, and
    `Mir_11Wedding` named next at 500 *(confirmed)*.
- **White Wedding** (`Mir_11Wedding`), as the Mirak, from that save:
  won. MAP (53, 254) at 10,000, the hex (420, 365) at 10,100, MISSIONS
  (53, 277) at 13,000 and the mission (544, 203) at 13,600. The
  Federation's White Wedding turned round: capture the Lyran Admiral
  and beam him to the planetoid, where a Mirak detachment puts him in
  the U-Ianna device. Talon and Blood Urn start at (100, -700). Five
  Lyrans (Pestilence, Final Cut, Scalp Hunter, Barbarian, Hunter) and
  the Lyran Admiral's Flagship (1032, the script's team 3) are at about
  (700, 150), relation 6. Seven Mirak allies (Heaven Tamer, Crushing
  Blow, Horn Trophy, Broadsword, Dagger, Packmaster, WolfPack; team 4,
  relation 2) are at (1,000, -650), and the planetoid is 1031.
  - Boarding the flagship with the pilot from the start (`-pilot 19790
    -board "Lyran Admiral's Flagship" -unshield 6`): the allies had
    destroyed the other Lyrans. Talon's volleys brought the flagship's
    facing down at 28,569, and from 29,060 Blood Urn and the allies
    beamed at the flagship too. At 29,179 the game stopped on a read
    of address 0x34 at 0x4220f5 *(confirmed)*.
  - Why, read in the code and watched with `-watch` *(confirmed)*: an AI
    ship's boarding step (0x4fd9b8) runs the transporters' second check
    (0x44f975). That check looks up the transporter's stored target by
    ID (+0x80 on the transporter, through 0x42242d), and doesn't check
    for null. Packmaster's held 0x473 (1139), an object no longer on the
    map, so the angle from a null object (0x4220a8) was read. The check
    also reads through a pointer at 0x44f9cb that may be null. The ID is
    likely a drone or fighter already destroyed *(inferred)*. It is the
    game's own fault, hit by chance: the same boarding with `-unshield
    8` took the flagship at 31,796 with no fault *(confirmed)*.
  - Flown to the planetoid after the capture (`-hold 31900 32000
    -hail-at 32000 '#1031' -reach 19.5`), Talon reached 19.2 from its
    middle at 53,045 and was stopped with A ten times. N opened the
    transporters. The second BEAM OUT icon, a figure, is the Admiral
    (the first is the Mirak's marines, drawn as a hammer). It and
    ENERGIZE (60, 395) at 53,400 and 53,440 moved him to BEAM IN
    *(confirmed)*.
  - The script, loaded at 0xcc0000, read in the code and watched
    with `-watch` *(confirmed)*:
    - Its transport handler (0x10002d80, slot +0x44) takes people,
      kind 9. One newly aboard the player's ship gives "The Lyran
      Admiral has been transported aboard" (line 0x18). One on the
      planet gives "...transported to the planet" (line 0x19) and a
      timer 0x3eb of 2.0.
    - The timer handler (0x10002bd0, slot +0x68) switches on 0x3e9 to
      0x3ed. 0x3eb gives the ground team's "something's gone wrong"
      line, turns team 4 (the allies) to relation 6 against the player
      for a timer 0x3ec of 3.0, and that one turns them back (relation
      2) for 0x3ed of 0.7. 0x3ed gives "they have the situation back
      under control. We've won!" (line 0x1d) and ends the battle
      (0x1001b490, argument 8).
    - Timers run through slot +0x84 (0x100175d0), which passes them to
      the game.
    - The script's lines are kept as strings at 0x10052db0 on, 16
      bytes apart, and said by number (0x10017f10).
  - All three timers fired after the beam. Talon, held still beside the
    planetoid, wasn't attacked. The debriefing was up by 64,000:
    "Astounding Victory!" at 24:35, 300 prestige, "The Lyrans are
    defeated!" *(confirmed)*. With no beam (the pilot alone, held from
    53,055), nothing happened to frame 113,114.
  - So the Federation's try (above) probably stopped too soon: its one
    item beamed down at 55,400 and the run was watched to 78,244, but
    what its script answers wasn't traced *(inferred)*.
  - Talon's transport notice was armed (mask 0x30007) to the beam: its
    marines never went across. The one transport notice before it,
    at 28,882, was Blood Urn's (0x401, mask 0x30107, kind 1). Why that
    matters is under the Hydran's White Wedding *(confirmed)*.
- **Dance to Gates as the Mirak:** the story missions between
  Desecration and Massacre, each named at 1,000 in the save after The
  Battle of Claw's Edge (Talon and Blood Urn, 12,213 prestige) and
  started with White Wedding's clicks. Talon leads in each; the
  disruptors are overloaded (9 at 19,762) where it fights.
- **Dilithium Dance** (`Mir_2Dance`), as the Mirak: won. The
  Federation's Dance with Mirak ships: Ally Ship #1 to #3 (1026 at
  (300, 900), 1027 at (300, 400), 1028 at (300, -100), relation 2),
  Pride's Claw (1029) and the Pulsar (1030), relation 6, at
  (700, -700) and (600, 400). Talon starts at (-100, 700). Slot 4's
  four boxes (1031 to 1034, about (0, -300)) hold dilithium, slot 5's
  six (1035 to 1040) explosives.
  - Each box hailed in turn by the pilot (`-hail-at`, `-reach 3`, the
    deep scanners on at 19,800) and held on reaching it with A ten
    times; targeted again 200 frames on, and named "Dilithium" by
    about 950. Its icon under BEAM IN (160, 435) and ENERGIZE (60, 395)
    took it aboard, and boxes can be carried together. Each ally the
    same way with the second BEAM OUT icon (37, 435): boxes 1031, 1034
    and 1033 from 24,060, the allies from 34,480, 38,920 and 43,480.
    Each said "they're making repairs and preparing to leave"
    *(confirmed)*.
  - The pulse came at about 48,570, catching Talon and the last ally:
    "Victory!" at 17:35, 225 prestige, "You saved two of the crippled
    ships". The Federation's pulse at 2:18 didn't come in the Mirak's
    *(confirmed)*.
  - Two of the pilot's ways came from it. The hail's slowing starts
    nearer its reach with `-hail-slow`, since from kHailSlow the ship
    crawled the short hops at speed 3. A small object is followed by the
    helm, not flown to by clicks: the clicks were reckoned from a view
    still turned to a target held before, and Talon circled the second
    box *(confirmed)*.
- **Tug of War** (`Mir_3Tug`), as the Mirak: won. Tow the Tiburon
  Freighter (1030, relation 3, at (100, 100)) home. Talon starts at
  (1,200, 1,200); the Lyrans Jungle King and Red Claw Sword are near
  (-780, 450), the Klingons IKV Invulnerable and IKV Inviolable near
  (-780, -780).
  - The guards attacked first left Talon at 0.49 to 0.56. The
    freighter, held in the tractor beam after, never moved: the
    Federation's tractor panel clicks fall on the Mirak's banner. The
    Mirak's ENGAGE is at (68, 392), HOLD and REPEL below it, BEAM
    STRENGTH 1 to 5 along y 455, and ROTATE a dial at about (163, 432)
    *(seen, not traced)*. Flown with those (`-mirak`) but still after
    the guards, the tow circled and Talon left without it: "Devastating
    Defeat" at 23:32, -75.
  - Taken first (`-key 19762 9 -pilot 19790 -mirak -capture "Tiburon
    Freighter"`): held at 27,227 with Talon run in to 2.0 (on the
    tractor's reach itself it stalled at 3.1), towed east off the map
    at x 2,371 by 35,820. "Victory!" at 8:19, 225 prestige, none lost;
    "it would have been nice if you had scanned" the ship or taken its
    logs *(confirmed)*.
- **Playtime** (`Mir_4Playtime`), as the Mirak: won as the Federation's.
  Talon at (-1,000, 1,000), the Astro-Miner and Sunglider (relation 4),
  the planet 1028 at (100, 200) (radius 70) and an Asteroid (1029). The
  planet hailed from 10.5 of its middle (`-key 19800 i -pilot 19790
  -hail '#1028' -reach 10.5`), held from 47,895 with A ten times; N at
  48,000, the second BEAM OUT icon at 48,400 and ENERGIZE at 48,440:
  "Survey team away", "Mission complete". "Victory!" at 14:50, 225
  prestige, none lost; the debriefing said the asteroids had been worth
  a closer look *(confirmed)*.
- **What's So Funny, Part I** (`Mir_5AFunny1`), as the Mirak: won.
  Pick up the Mirak ambassador from the planet 1029 (radius 150, at
  (0, 700), relation 2) beside the Battle Station (1028, at (-300, 600),
  relation 2). Talon starts at (-700, 1,100); Jungle King and Red Claw
  Sword (relation 6) at about (-300, -330).
  - The pilot on both by name (`-key 19762 9 -pilot 19790 -attack
    "Jungle King" -attack "Red Claw Sword"`): both destroyed by about
    31,000, "All Lyran forces have been destroyed", Talon at 0.58
    *(confirmed)*.
  - A hail of the planet queued from the start (`-hail-at`) kept the
    pilot from pressing for the nearest enemy, so it never fought and
    the base was lost; the pilot now starts as usual before a later
    hail. With the deep scanners on from 19,800 the game had nearly
    stopped drawing by 30,405 *(seen, not traced)*; on at 33,900 they
    were fine.
  - The planet hailed from 34,000 (`-hail-at 34000 '#1029' -reach
    19.5`), crawled to at speed 2.8, reached at 19.2 by 39,000. Held
    from 39,050 with A ten times, N at 39,200, BEAM IN (160, 435) and
    ENERGIZE at 39,800 and 39,840: "I've located the ambassador", "The
    ambassador is aboard", "Mission complete". The battle ended at
    39,990: "Astounding Victory!" at 12:54, 300 prestige *(confirmed)*.
- **What's So Funny, Part II** (`Mir_5BFunny2`), as the Mirak: won. The
  four delegations' planets, 1026 at (500, 1,600), 1027 at (1,400,
  1,200), 1028 at (1,400, -700) and 1029 at (500, -1,400) (radius 80,
  relation 2), and the player's own 1030 at (300, 100). The third,
  likely the Hydran delegation's by the script's team order
  *(inferred)*, hailed from 15 (`-hail '#1028' -reach 15`) and reached
  at 52,050; held from 52,090 with A, N at 52,200, the second BEAM OUT
  icon at 52,500 and ENERGIZE at 52,540: "The ambassador has been
  transported", "Astounding Victory!" at 17:06, 300 prestige
  *(confirmed)*.
- **The Wheel of Pain** (`Mir_6Wheel`), as the Mirak: won with a
  third battleship. Talon starts at (-1,000, 1,000) by the Wheel
  Freighter (relation 4, at (-754, 1,164)); the Klingons (relation 5)
  near (-880, 240); the planet (radius 150) at (700, -400). The battle
  closes when the freighter is destroyed: "Devastating Defeat", "why
  you failed to save that freighter" *(confirmed)*.
  - With Talon and Blood Urn: IKV Inviolable (1026) and IKV Invincible
    (1027). The freighter (1028) hailed (`-reach 30 -hail 'Wheel
    Freighter'`, deep scanners on) gave the recording. IKV Inviolable
    hailed from 21,000 (`-hail-at 21000 'IKV Inviolable'`), reached at
    29.5 by 23,079: "Why are you attacking an unmanned freighter?",
    then EXPLAIN (85, 210), clicked at 23,400 with the pilot held from
    23,190: "This planet was once a world of the U-Ianna... We'll need
    to take control of the planet before they can". The panel went
    back to HAIL, and the Klingons stayed relation 5 and destroyed the
    freighter near 25,400 *(confirmed)*.
  - Hailed again at 23,900, or targeted with a click at (85, 212), the
    Klingons turned to relation 6 and left the freighter for Talon,
    which they destroyed, fought (by 28,000) or fleeing (by 40,000)
    *(confirmed)*. That click was likely NO on a menu like the one
    below *(inferred)*.
  - A third Z-BB, Hunt King, bought at the start hex's shipyard before
    the first move (SHIPYARD (53, 346) at 10,100, the Z-BB (180, 211)
    at 10,900, BUY (362, 438) at 11,000, then MAP at 11,500, the hex
    (420, 365) at 11,600, MISSIONS (53, 277) at 14,500 and the mission
    (544, 203) at 15,100): it joined, 4,092 prestige left. The Z-BB
    is the Mirak's largest class (BPV 376; the dreadnoughts 225 to 263)
    *(confirmed)*. Against three ships the mission sends three
    Klingons, IKV Invulnerable too; the freighter is 1030, the planet
    1031.
    - All three attacked from the start: IKV Invincible slipped by to
      the freighter, Devastating Defeat at 4:32. Escorting the freighter
      (`-escort`), the pilot held its fire, the Klingons being neutral,
      and the freighter was lost as before; firing on IKV Invincible as
      it came, at 25,200, was too late.
    - The same two hails: IKV Inviolable's done at 22,702, and this time
      its first answer was the explanation, with YES (85, 188) and NO
      (85, 212). YES at 23,000, with the pilot held from 22,703 (a
      later hail turning to its target at once closed the menu): all
      three Klingons relation 2, allied *(confirmed)*.
    - Flown for the planet straight after, the allies following Talon
      destroyed the freighter on the way (4:11). Held still instead,
      the freighter made the planet, three Cult Ships (relation 4) came
      by 30,000 and the allies destroyed them: "All Wheel forces have
      been destroyed" by 35,000 *(confirmed)*.
    - Held to 45,000, then the planet hailed from 19.5 of its middle
      (`-hail-within 19.5 '#1031' -hail-slow 25`): reached at 19.3 by
      50,571 at speed 2. Held from 50,710 with A ten times, the planet
      targeted at 50,850: "a small, concentrated group of lifeforms...
      those coordinates will be the target for our marines"
      *(confirmed)*.
    - The security strip (183, 75), CAPTURE (45, 43) and ALL MARINES
      (88, 217) every 1,300 frames from 52,000: the controlling race
      gauge went from 18 against 6 to 0 against 13 by the fifth send.
      "Objective complete. Target Captured", "The planet is secure", the
      battle ended at 58,320: "Astounding Victory!" at 20:47, 300
      prestige, none of ours lost *(confirmed)*.
- **The Gates of Hell** (`Mir_7Gates`), as the Mirak: won. Lu-Ese
  (1030, radius 150, relation 2) at (700, 100); Talon and Blood Urn
  start at (-700, 100). IKV Inviolable and IKV Invincible near (70, 560)
  and Red Claw Sword and Jungle King near (90, -450) are relation 5 at
  the start and 6 by 26,000, fighting Blood Urn.
  - Stopping by the planet *(confirmed)*:
    - Hailed at full speed (`-hail '#1030' -reach 19.5 -hail-slow 3`,
      and 8), Talon was at 21.6 of its middle at 25,394 at speed 27 to
      30, and lost by 26,000, flown into it.
    - With the moon's slowing, it crawled from 69 out at 1.5 to 2.8 and
      was worn to 0.08 by 30,132.
    - A ten times at 24,700 barely slowed it (26.1 at 25,300, 20.9 at
      25,600), and it was lost again.
    - Held from 24,600 with A 35 times, 8 frames apart, it stopped at
      18.9 by 26,500. Let go there, the pilot crept to 16.6 and Talon
      was lost by 27,700, so it stayed held.
  - The planet targeted at 26,600, the deep scanners on since 19,800. N
    at 27,400, the second BEAM OUT icon at 27,700 and ENERGIZE at 27,740
    sent the landing party; their icon moved under BEAM IN. BEAM IN and
    ENERGIZE at 34,200 and 34,240 brought them back: "'Lu-Ese' means
    'prisoner'... the only way to escape this system is to 'embrace
    peace at all costs'" *(confirmed)*.
  - IKV Invincible targeted at 34,700, about 22 out, and the comms
    (183, 114) at 34,750: the panel offered HAIL (85, 188) and WE
    SURRENDER (85, 212). WE SURRENDER at 34,900: "We surrender.",
    "Enemy Captain: Surrender? I...", "some kind of warp field is
    enveloping the Talon... we're being pulled out of the system",
    "Mission complete". "Astounding Victory!" at 8:35, 300 prestige
    *(confirmed)*. So the Federation's surrender from 50 out went
    unheard for its range *(inferred)*.

The ISC War of Pacification (`ISC_1Peace`) was begun with New Campaign,
the frigate Stipulation and 50 prestige. The save was given The Firm
Hand Of Diplomacy (`ISC_8Diplomacy`) at 1,000 and 30,000 prestige with
`sfc campaign`. The first mission's stored chance (Peace, 800) was
raised too, by hand. The first move, to (420,375), offered nothing; a
move west, to (340,330), offered Diplomacy *(seen, not traced)*. Two
I-CCs were bought, Joinder leading and Prosecutor behind it.

- **The Firm Hand Of Diplomacy**: a Hydran, Klingon and Gorn force
  attacks the transport (FLPh-202, an I-FLPh); three of them are
  commandos. Joinder was destroyed near frame 20,400. The player then
  flew Prosecutor, which with the pilot destroyed the rest by 23,584:
  "All enemies have been dealt with. We just have to get the diplomat
  to complete the mission." Left alone, the transport makes for the
  map's edge and leaves it near 24,600: "We lost the quad", Defeat.
  Hailed (comms, then HAIL), "They're not answering our hails"; hailed
  in the battle, the panel offered WE SURRENDER and YOU SURRENDER
  instead. Followed by the pilot (`-escort '#1026'` or `-hail '#1026'`)
  the transport stayed on the map, and nothing ended by frame 35,000 to
  44,000; on the `-hail` run the pilot bombarded the planet: "We have
  devastated a huge area of the planet's surface".

  The transport's comms offer DROP SHIELDS (85,188) above HAIL.
  Clicked: "Drop your shields so that we can transport the diplomats
  over to our ship", and "Freighter Captain: Of course, Lieutenant."
  The transporters (N) then showed one icon under BEAM IN. (150,428),
  just right of the icon (it spans x 128 to 148), and ENERGIZE
  (62,380) were clicked every 60 frames for 2,200
  frames, at ranges from 2.8 to 8, and nothing came across; nothing
  ended by frame 35,547. The script's own "We're now within transporter
  range of the transport. The transport needs to lower its shields"
  never came either. It also didn't come when the pilot escorted the
  transport from the start at ranges of 4 to 6 with Joinder alive.
  That run lost Joinder near 20,800, and the battle ended at 21,510.

  The script keeps its lines as a table of 16-byte strings at
  0x10055230 and plays them by number (`shl eax,4`,
  `add eax,0x10055230`), so the strings' addresses don't lead to the
  code that plays them. The transporter line is number 40 and "Beaming
  over the diplomatic team" 41 *(from the code)*. The script may follow
  the fleet's first ship, which was destroyed each time
  *(inferred)*. Bought in another order (an I-CA leading an I-BTSF+
  and an I-DDL), the same move offered Starbase Construction instead
  *(seen, not traced)*. Not won.

  Named in the save the other ISC missions were played from, with
  Joinder, Prosecutor and Salic, it starts with the fleet at
  (-1100,0), FLPh-202 at (575,14), the three attackers near
  (1000,0) and object 1031, unnamed and hostile, at (900,-500)
  *(confirmed)*.
  - The pilot sent at each attacker in turn (GCS Chamelicon, then IKV
    Widowmaker, then HMS Commando) destroyed all three by frame 20,500
    with no ship lost. The transport made off north-west, to about
    (-950,950) *(confirmed)*. Escorting it instead (`-escort`), the
    Joinder followed it off the map by 20,500 *(confirmed)*.
  - The fight bombarded the planet: "We have devastated a huge area
    of the planet's surface... but I haven't done a deep scan". A deep
    scan (I) at 20,510 found "a hidden enemy base deep beneath the
    planet's surface. They probably hid the fleet on the blind spot on
    the planet's magnetic pole" *(confirmed)*. Attacked, object 1031
    fell from 0.94 to 0.78 of its health in 4,000 frames, while the
    Science Officer said "They've put up a shield around their
    installation. Our weapons won't be able to blast through it"
    *(confirmed)*.
  - About the planet the ship stays at its top speed (31), and the
    view's clicks didn't turn it, with or without the helm's
    maneuver key (keypad /) first. The emergency turn (keypad +) did
    turn it. Each time it went on to fly into the planet or off the
    map's east edge, and the Joinder was lost *(confirmed)*. Reached
    with the Salic, the transport didn't answer its hails *(confirmed)*.
  - The script's handler at 0x10002680 takes two objects and an
    event number. For event 0x12 it asks each object's kind
    (0x1000a130). With the first of kind 200 and the second of kind
    100 to 102, it plays line 61; the other way round, it plays line
    41, "Beaming over the diplomatic team", counts, and at three plays
    line 43 rather than 42 *(from the code)*.
  - The event number is the kind of what was beamed. The script's
    message router passes the game's transport notice (message
    0x10000, at 0x10008fd1) to the handler (slot +0x44) with its two
    ships and the item's kind. So 0x12 is the diplomats, the figure
    under BEAM IN, taken off the transport (kind 200) onto a player's
    ship *(from the code)*. Line 61, the other way, is "There is no
    reason to take the diplomats off of our vessel yet".
  - Why ENERGIZE beamed nothing, watched with `-watch` *(confirmed)*:
    - The game's ENERGIZE (from 0x44f06b) counts the transporters
      whose charge is 1.0 and state 1 (0x44ea61). That count was 4,
      so the "0" in the panel's circle isn't it.
    - The figure is a beam in (mode 5, the transporters' +0xb0) of
      kind 0x12 (+0xc0). Its check (0x44fa65, from the transport to
      the ship) gives -1 when the transport's shield facing the ship
      is up (0x414c87), and the two aren't on one team (+0x60), so
      nothing went.
    - DROP SHIELDS clicked 500 frames before ENERGIZE still found the
      shield up; clicked 20 frames before, the check passed. So the
      transport lowers its shields only for a short while
      *(inferred)*.
- Won that way *(confirmed)*, from the run that destroyed the
  attackers by 20,500:
  - Keypad + at 20,502, the deep scan (I) at 20,510, and the pilot
    flying to the transport from 20,620 (`-via -650 700 -hail
    FLPh-202 -reach 4`). Joinder was lost on the way, and the pilot
    flew Salic on, reaching range 7 of the transport at 22,950.
  - From there the pilot escorted the transport (`-escort FLPh-202`)
    until 23,030, then was held. A was pressed 35 times, every 15
    frames, to speed 0. At speed 31 all 40 of the ship's power went to
    moving; it was stopped only in case the transporters needed it,
    which isn't known *(inferred)*.
  - The transport circled the ship at range 2 to 5. The transport was
    targeted, comms (183,114) opened at 23,100 and N pressed at
    23,250. Then at 23,600 DROP SHIELDS (85,188), at 23,620 the
    figure under BEAM IN (138,427) and at 23,640 ENERGIZE (62,380).
  - "Science Officer: Beaming over the diplomatic team", then "First
    Officer: All enemy ships have been dealt with. All mission
    objectives accomplished": Astounding Victory at 4:05, 300
    prestige. One transport was enough. The script's count was
    already at 2 or more before it, from something not traced.
- **Homeworld Bound, Part I** (`ISC_9B1Homeworld`), named in a copy of
  the save: the same purchases and move offered it. Its orders: carry a
  diplomat to the Romulan homeworld and engage no one. The planet,
  "???", was at range 175 with a starbase and three warships near it.
  Hailed from 47 by the pilot (`-hail '#1026'`), the Romulan Leader
  answered "Hail us when you get in transporter range, Joinder, and
  we'll lower our shields". The ship crept on at speed 3, and near
  frame 20,800 the ISC's own troop transports reached the planet:
  "The planet is ours", and the mission failed for the attack ("Don't
  you know enough to hail an enemy...", -75). Hailed from 21
  (`-reach 22`) at frame 19,754: "We're lowering shields for
  transport of your diplomat". The transporters (N), BEAM OUT
  (50,427) and ENERGIZE (62,380) had been clicked every 100 frames
  from 18,500. "The diplomats have made it to the planet's surface.
  Primary objective complete": won at 2:13, 300 prestige, no shot
  fired; the ISC and the Romulans allies.
- **Homeworld Bound, Part II** (`ISC_9B2Homeworld`), named in another
  copy: the Federation's home system, with two Romulan allies; the
  defenses are to be cleared, then three ISC troop transports (FLPL,
  arriving near frame 20,000) escorted, two to the planet and one to
  the moon. The defenders are a starbase, three cruisers and the
  starbase's fighters. Fought by the pilot with the two I-CCs, Joinder
  was lost to the starbase near 20,100 and Prosecutor soon after.
  Escorting the first transport, Prosecutor was lost waiting for it,
  and the battle ended at 21,210. With a third ship (Salic, an I-CV),
  the game stopped near frame 18,200 with the fleet whole. Each time
  but the escort, the mission script faulted: a read at 0x190 from a
  null object (the script's 0x1000e4c0, loaded at 0xcce4c0), called
  from its handler at 0x10002590. That handler takes the objects an
  event 0x10000 names (0x10009c8c): each id is looked up in the
  script's 20 team lists (0x1000a7b0), and the handler doesn't check
  for an id it can't find *(from the code)*. Watched the first time,
  the id not found was 1522, one of the starbase's fighters, and the
  event named RIS Laute Accipiter second. Whether the game ever puts a
  fighter in those lists wasn't traced; if not, the script faults the
  same way in the game itself *(inferred)*. Bought with an I-BTSF+ (a
  battle station) in the fleet, the move offered Starbase Construction
  instead, twice *(seen, not traced)*. The three ships were bought by
  entering the shipyard again after the frigate's trade-in: an I-CC on
  its third row, then, the list closed up, another on its ninth.
  Not won.
  - The faulting handler (0x10002590) takes the transporters' notice:
    it reads the first object's script number, 600 for the transports,
    and kind 0x12 for troops beamed, without checking that the object
    was found *(from the code)*.
  - Won with the three ships (Joinder, Prosecutor, Salic):
    - The pilot from 16,900 was sent at the cruisers alone
      (`-attack '2115 Dominion' -attack '2104 Corporation' -attack
      '2257 Agamemnon'`), never the starbase.
    - The cruisers came west to the fleet and the two Romulans, and
      the fight stayed near (-350,450), 550 or more from the starbase
      at (200,200). The script didn't fault.
    - Dominion and Agamemnon were destroyed by 19,900. Two transports
      came in at (-800,500) at about 19,900 and made for the planet
      at (700,800) by themselves, reaching (500,708) by 21,100.
    - The battle ended near 21,300: "Well done. The Federation
      homeworld is ours", 2:41 on the mission's clock, 300 prestige;
      fleet losses 32 to the enemy's 414 *(confirmed)*.

    The faults came when the fleet fought by the starbase and its
    fighters, which fits the notice naming a fighter *(inferred)*.
- **Homeworld Bound, Part III** (`ISC_9B4Homeworld`), named in another
  copy, with the same three ships: the same assault without allies;
  the starbase is far off, at (900,1200). The pilot fought the
  cruisers near the start, and the transports (FLPL-300 and FLPL-307)
  arrived near frame 20,000 and made for the planet through the
  fight: "One of the transports has reached the planet. Deploying
  ground forces", "The planet is ours. Primary objective achieved."
  Won at 2:44, 300 prestige, fleet losses 48 to the enemy's 414; the script
  didn't fault. Escorting the first transport from the start instead,
  the fleet waited by itself and the battle ended at 19,230, before
  the transports came.
- **The War Criminals** (`ISC_10Criminals`), named in another copy,
  the Federation's mission from the other side: an Alliance fleet of
  eight (a dreadnought, cruisers and smaller ships) brings a Large
  Merchant Ship to Organia, at (100,100), and the ISC are to destroy
  it ("The freighter has been destroyed... We've accomplished our
  mission then"). The freighter starts 230 from the player's three
  ships. Chased with `-attack`, it was reached at 33, but the escort
  destroyed the lead I-CC and the I-CV within 500 frames and the
  freighter took no damage; waiting at Organia with `-orbit`, the
  freighter got there untouched. Either way it reached the planet
  between 1:20 and 1:32, and the Organians ended the battle ("All
  weapons will nolonger function"): "The enemy were able to get to
  Organia", -75 prestige. The debriefing goes on to an alien race
  invading the Organian system. Not won.
  - Sent straight at the freighter with S presses, the Joinder flew
    into Organia itself by frame 17,500, and command passed to the
    Salic *(confirmed)*. Sent round it first (`-via -300 0`), it
    reached the freighter at 33 by 17,850, with nine hostiles about
    *(confirmed)*.
  - The Organians step in once the freighter is about 30 from the
    planet, near frame 18,350 (1:19), so the kill has to come first
    *(seen, not traced)*. No weapons were ready by then: with red
    alert (R) from 16,865, the plasma torpedoes were still 0 at
    17,800 and the PPDs 2 of 12; the plasma S began arming only
    about 18,300 *(confirmed)*. The freighter stayed at full health.
  - Towed instead (`-capture`), the ship was 17 off at 18,577 and
    hadn't tractored it; it flew into the planet again, and the
    freighter arrived *(confirmed)*. Not won.
  - Only the freighter destroyed wins. Among the script's lines no
    other outcome is a success, and none lets the player stop it any
    other way *(seen, not traced)*.
  - Tried again as Foxtrot was won, by holding the target in the
    tractor beam (`-capture`) and fighting it while held *(confirmed)*:
    - The freighter leaves (-1206,1126) at frame 16,880 for Organia
      at about 1 unit a frame. Its eight escorts go 150 to 300 ahead
      of it, between it and the planet, which is the side the fleet
      comes from.
    - Sent round the planet's north (`-via -100 500`), the Joinder
      met the escorts first and was lost by 18,300. The Prosecutor
      held the freighter from 18,790, but it was already at (-204,1),
      about 32 from the planet, and the battle ended at 1:32: "The
      enemy were able to get to Organia", -75 prestige.
    - Sent round to its rear (`-via -800 300`) or its south-west flank
      (`-via -700 300`), the ship crossed the freighter's path at top
      speed and turned too wide to close inside range 3. It was still
      12 off at 18,823.

    Not won: the freighter reaches the planet about 1,850 frames from
    the start, the plasma arms only from about 18,300, and the escorts
    lie across the one way to meet it head-on.
  - Tried with two I-DNs bought (Shieldbreaker and Benevolence, 4,535
    each, the tenth row reached by a click on the list's foot), with
    the I-BCH Joinder, which the player flies *(confirmed)*:
    - The mission was offered on the first move, to (350, 250), and
      the battle began about frame 19,800. Here the freighter, IKF
      Kargo, took about 12,500 frames to come within 30 of Organia, at
      speed 15.
    - The fleet starts at (500, -400), heading north-west at Organia
      (100, 100). Joinder kept that heading whatever the pilot clicked,
      and vanished at full health about 230 from the planet, as before.
      The object at the planet (1027, relation 4) is a ship's kind.
      The Organians probably remove ships that come so near *(inferred)*.
    - A High Energy Turn left at the start (the panel's arrow, chance
      100) put Organia behind. The pilot's clicks then flew Joinder by
      (-250, -250) to the freighter's flank, at range 2 by 27,400.
      Its phasers had gone from 11 to 7 under the escorts' fire before
      range 8, and the escorts destroyed it by 28,000. The freighter was
      still at full health.
    - Command passed to an I-DN. At full speed its phasers stayed at 0
      to 3 of 14; held to 14 to 18 from frame 28,000 (`-speed`) they
      reached 10. Tractored (`-capture`) with the AI dreadnought
      firing too, the freighter came down to 0.38 by 32,000. Attacked
      (`-attack`), it came to 0.58. Then it came within 30 of Organia,
      and the battle ended. The beam didn't stop it.
    - Snapshotted past Organia and sent on to (-950, 450) to come at the
      freighter from behind, Joinder again didn't turn and was lost
      among the escorts. Not won.
    - With the pilot steering by the 2D map
      ([battle.md](battle.md)), Joinder went from the start by
      (-700, -300), west of Organia, and north to the freighter: no
      High Energy Turn, the planet never near. Its phasers went from
      11 to 0 between range 49 and 14 with fire held to range 6, and
      the escorts destroyed it by 29,400; the I-DN after it brought
      the freighter only to 0.98 before Organia. Not won
      *(confirmed)*.
    - That run again, each write to Joinder's capacitor logged. Of
      the 11.5 spent by range 13, 8 went on shots its own defence
      fired at the escorts' drones within range 6, and 3.5 on two of
      the pilot's volleys at an escort alongside
      ([battle.md](battle.md#where-the-phasers-charge-goes)). At full
      speed only 0.5 power was over, so the capacitor refilled at
      0.0005 a frame against 0.01 slow. Damage then cut the power
      from 44 to 23 *(confirmed)*.
    - **Won** with what that showed. Joinder was held to speed 20 from
      the start (`-speed 19950 20`), by (-700, -300), with `-attack
      'IKF Kargo'`. It met the freighter at frame 30,838 with charge
      to spare and had it at 0.44, slowed to speed 3, by 31,900. Its
      heavy weapons did that, not the phasers: its PPD (weapon 18) from
      0.44 to 0.25, then a hit from 0.25 to 0.08 just before its
      plasma I (15) was seen to fire. A phaser hit took 0.02, and the
      freighter repaired it.
    - Snapshotted there, every finish that kept fighting stalled at
      0.06 to 0.10. Slowing to 5, 8, 12 or 15, or bombarding from 1 to
      3, left the phasers at 7 of 11, short of the pilot's volley.
      Fired anyway, they didn't wear the freighter down. At frame
      33,090 it came within about 30 of Organia, every side turned to
      relation 3, and the Organians ended it: "The enemy were able to
      get to Organia", -75. Slowing to 5 to 12 at 30,710 instead let
      the freighter get away at 0.5 or more.
    - Tractored from 31,910 at speed 8 (`-speed 31910 8 -capture
      'IKF Kargo'`), with Z pressed every 45 frames from 32,001
      (`-key`), the heavy weapons fired as they armed. The beam kept the
      freighter out of Organia's reach. It fell from 0.25 to 0.10 at
      32,170 and was destroyed at 32,755, still hostile. The
      debriefing (6:54): "Congratulations. You successfully kept the
      enemy from capturing the Organians", 300 prestige, no ship lost.
      The same run from a second snapshot server ended the same
      *(confirmed)*.
    - The pilot now does that itself (`-tow-fire`): the same
      snapshot, `-speed 31910 8 -capture 'IKF Kargo' -tow-fire`. Both
      plasma I torpedoes fired at range 0.2 on the beam's first frames,
      and the freighter fell to 0.13 by 32,053. Its health then read
      0.44 again by 32,829, which repair doesn't explain *(seen, not
      traced)*. It was gone at 33,379, still hostile, 27 frames after
      a volley of 3. Won: the same debriefing at 7:13, 300 prestige,
      no ship lost *(confirmed)*.
- **Temple In The Sky** (`ISC_X3M1BTemple`), named in another copy,
  the Federation's mission from the other side: the three ships at
  (-400,-1000), "Dr. Sevrin" (slot 1, relation 3) at (0,944), the
  Federation's USS Clark and USS Ryan (relation 4) at (-1000,497), the
  Pulsar at (600,100). Sevrin hailed from range 8 at frame 18,400, the
  Federation transported a team onto the transport at the same time
  ("They must now have the secret... All Federation ships are
  scrambling to leave the system"), and Sevrin sent the secret too:
  "a set of instructions for adjusting a communications console to
  talk with beings living inside stars" *(confirmed)*.
  - The pulsar then hailed from 4.5 (frame 19,566): "A low throbbing
    ... almost a moan, that slowly fades and falls silent", then "I'm
    not sure whether we need to hone the technology, or if this will
    be the best we get", not the line for contact. The ship left the
    map and the mission ended at 6:10, "Mission incomplete": "The
    Federation got the secret. That's bad. Furthermore, you also
    failed in your duty to defeat the Federation ships", 0 prestige and
    75 bonus *(confirmed)*.
  - Attacking the Federation ships after the hail instead: USS Ryan
    was worn to 0.54 with phasers (the plasma not armed against ships
    the game counts as neutral), and both outran the ship north off
    the map, at (80,2431) by frame 21,000 *(confirmed)*.
  - Not won. The Federation team beamed over as the ISC arrived, so
    stopping it would mean reaching Sevrin or the Federation ships
    sooner *(inferred)*.
  - Reached sooner: with 25 presses of S from frame 17,000, the
    pilot's hail came at 18,052, and its second click took DEMAND
    SURRENDER ("Of course we surrender, you idiot!"). The secret came
    through before the Federation ships were near. Boarded then
    (`-board 'Dr. Sevrin'`), the transport was taken by 18,797, but
    the Federation ships still fled north *(confirmed)*. Destroyed
    instead (`-attack 'Dr. Sevrin'` from 18,171) once the secret had
    come, it was gone by 18,800: "Transport destroyed. The Federation
    should learn to be more careful" *(confirmed)*. The two
    Federation ships then made west and south-west, counted as
    neutral (no hostiles in the pilot's count) *(confirmed)*.
  - Hailed while the Federation ships were still about, with the
    transport destroyed or left alone, the pulsar gave only the failed
    answers ("A crunching sound, followed by what sounds like a pop",
    the moan, "Let's do this again"), 31 hails over the two runs
    *(confirmed)*. USS Clark was
    destroyed by 23,160, and USS Ryan left by the west edge *(confirmed)*.
    Hailed after that, the pulsar answered on the second hail: "I can
    hardly believe it, but we just received a communication from a
    star. Primary mission objective accomplished" *(confirmed)*. It
    doesn't wait on them being gone: played later, it came with both
    still about (below). The battle then ended at 4:50 on "Given the mixed
    outcome, it's hard to say where we stand", 75 prestige and 75
    bonus *(confirmed)*.
  - The pilot's hail of the pulsar from 170 out didn't steer. The
    pulsar is smaller than a body, so the pilot waits until it has
    the pulsar targeted, and T never reached it from there. Flown
    near it first (`-via 450 30`), it was targeted at 13
    *(confirmed)*.
  - Sent at USS Ryan first, the pilot hardly marked it (health 0.98)
    before it left by the west edge, and the Joinder went after it
    and off the map *(confirmed)*. Not won outright.
  - Outright, both goals have to be met: "I can hardly believe it, but
    we just received a communication from a star. Primary mission
    objective accomplished", and "All Federation ships have been
    defeated. Secondary mission objective accomplished". Only then
    does the script play "All mission objectives accomplished". So
    USS Clark and USS Ryan both have to be destroyed rather than
    leave *(seen, not traced)*.
  - Retried with the tractor beam, as Foxtrot was won *(confirmed)*:
    - With 25 presses of S from 17,000 and the hail of Sevrin from
      16,860, the secret came through by 18,165 ("Of course we
      surrender, you idiot!").
    - The Federation ships reached the transport at about 18,600 and
      beamed a team over ("They must now have the secret"). From
      18,800 they made north at about 0.5 a frame.
    - Held in the beam (`-capture 'USS Ryan'`), Ryan was taken at
      19,024, range 0.7. From 19,400 the pilot fought it while held
      (`-attack 'USS Ryan'`): its health went from 1.00 to 0.84, then
      back to 0.96 by 20,875, the phasers at 3 of 11 and the plasma not
      armed against a ship the game counts as neutral.
    - USS Clark meanwhile left by the north edge at about 20,100.
    - The transport destroyed first instead (`-attack 'Dr. Sevrin'`
      from 18,171, gone by 18,900): both Federation ships still went
      north and left by about 19,700. The Joinder ran west off the
      map.

    Not won outright: there are two ships to stop, one beam, and only
    phasers against them.
  - The script's rules for the Federation ships *(from the code)*:
    - Its handlers for a ship destroyed (0x10002630) and captured
      (0x100026e0) each count a Federation ship (side 2) once. At two,
      it plays "All Federation ships have been defeated". A ship that
      leaves (0x10002990) isn't counted, so both have to be destroyed
      or captured.
    - DEMAND SURRENDER on one (0x10002170) needs it within 50 (range
      5). The ships still in the battle must also average 80 on a
      value the game is asked for, 100 by default (0x10001ed0). Asked
      of USS Ryan and USS Clark unharmed, at range 2.5 to 3.9, both
      answered "Surrender would be contrary to both regulations and
      good sense" *(confirmed)*, so the 80 is damage *(inferred)*.
      Accepted, the line is "The odds of successfully surviving this
      fight are no longer within an acceptable margin", and each
      Federation ship is given -3 (as J'Accuse's DROP SHIELDS is) and
      order 0.
    - The transport captured by the player gives "The transport is
      ours" and orders every Federation ship away (order 31). The
      transport destroyed gives no order.
  - Played on these rules, from the secret at 18,170:
    - The transport destroyed by 18,800, with the Federation ships
      beside it: both still made north and were out of reach by about
      19,900, at y about 2,300. It made no difference whether the pilot
      went after USS Clark or USS Ryan first (`-attack`) *(confirmed)*.
      So their leaving isn't the script's order *(inferred)*.
    - Held in the tractor beam with `-tow-fire` from 18,510, each ship
      fell only to 0.97 health and pulled the Joinder off the map's
      north edge by about 19,800 *(confirmed)*.
    - The weapons panel read 0-0 for both plasma mounts and the PPD
      against them *(confirmed)*. The phasers were at 0 of 1 at full
      speed *(confirmed)*. The 0-0 means the mounts weren't ready, not
      that neutrals can't be fired on (below).
    - Boarded (`-board`), marines were sent to each ship with its
      facing shield at 16, as the pilot doesn't fire while boarding a
      neutral. Neither was taken by 19,900 *(confirmed)*.

    Not won outright: the Joinder's heavy weapons weren't charged when
    it met the Federation ships, and they're gone within about 1,100
    frames of the transport.
  - In the late era, with J'Accuse's fleet (two I-BBs and an I-CVA,
    as J'Accuse was won), named in a copy of that save and
    offered on the first move *(confirmed)*:
    - USS Clark and USS Ryan are F-BBs in this era, and slower to the
      transport: still at (-390, 480) at 24,000, there about 28,000.
      The transport sent the secret by itself ("The transport is
      transmitting the secret... There, we've got it"), without a
      hail.
    - The pilot sent at Clark, then Ryan: mostly phasers, the plasma
      and PPD at 0-0 most of the time. Clark was worn to about 0.55 to
      0.75 by 36,000; Ryan was never marked, and was at y 2,690, off
      the map's north edge, by about 37,500, Clark by 38,600.
    - The heavy weapons do fire on the Federation ships once charged,
      their relation 4 notwithstanding *(confirmed)*. In one of these
      runs Bold's two PPDs (weapon 18) went from 8.00 to 0 at USS Ryan
      from 7.8 at frame 35,006, and Ryan's shields were hit from 35,066
      (2,816 to 2,689, then 2,128 and lower). A plasma (15) went from
      5.00 to 0 at USS Clark from 0.1 at 35,533; a torpedo came out at
      35,549 and Clark's shield 6 fell from 2,816 to 1,730 at 35,558.
    - Otherwise the plasmas held 2.7 to 4.2 of the 5.00 a shot takes,
      and that fell slowly, by 0.01 at a time, while the ship fought at
      speed *(confirmed)*. Not charged, they were counted 0-0. Why the
      charge fell instead of rising isn't known; the power left over at
      speed is likely too little to arm them *(inferred)*.
    - ALL MARINES clicked every 120 frames while fighting took neither.
    - The comms menu offered DEMAND SURRENDER (85, 208) under HAIL
      only at times, with the pilot within about range 5; held to range
      1 to 4 (`-standoff 1 4`) and clicked every 200 frames, it showed
      only HAIL in every shot, and the clicks took the Federation
      captain's hail answers ("You can say nothing that would change my
      orders", "We cannot permit our enemies access to privileged
      information"). The pilot's own hail of Clark at 36,010, 36,800 or
      37,400 brought no surrender either *(confirmed)*.

    - The transport tractored (`-capture 'Dr. Sevrin'`): the pilot
      reached it by about 24,500, its shields worn and its health down
      to 0.08 on the way. Held, it was towed north-west, the Federation
      ships following at (-270, 700) by 28,000, and the pilot took it
      off the map by 28,968, ending the battle for the player. With
      `-attack` on the Federation ships as well, the pilot went for
      them instead and never took the transport *(confirmed)*.

    Not won outright: one ship, phasers only, can't bring down two
    battleships in the 10,000 frames before they leave, and towing the
    transport takes the ship off the map rather than holding them.
  - The surrender path, tried again from the same save (`save-T1`'s
    fleet: Bold, Acceptor, Purview):
    - The demand's two tests (0x10002170) *(from the code)*:
      - The Federation ship must be within 50.0 (0x10043160).
      - The average, over the Federation ships still in the battle, of
        a value the game returns for request 0x400000 (0x10017850, 100
        when unanswered) must be at least 80.0 (0x10043168).
    - Fought with phasers from 16,900 (`-attack 'USS Clark' -standoff
      1 4`), Clark was at 0.99 health at 24,800, 0.93 at 26,500 and
      0.86 at 31,500, its repairs undoing much of the damage. Dr.
      Sevrin showed relation 2 by 28,000 *(seen, not traced)*.
    - Hailed from 10.8, the menu offered only HAIL. Hailed from 3.0
      (`-hail-within 3`, from 34,446), DEMAND SURRENDER was under HAIL
      at 34,560 and gone by 34,620 *(confirmed)*. With the ships
      unharmed refusing before, the value is likely damage, beyond
      what phasers do here *(inferred)*.

    Not won outright: the surrender that would drop the Federation
    ships' shields wants them badly damaged first, and the heavy
    weapons were seldom charged when the ships were in reach.
  - Tried again with the heavy weapons charged, from a battle snapshot
    of `save-T1` at 16,850 and the fleet flown to the transport by
    24,000 (`-approach 'Dr. Sevrin'`) *(confirmed)*:
    - Fighting at a speed cap lets the weapons charge. Attacking Clark
      capped at 8 from 24,050 (`-attack 'USS Clark' -speed 24050 8`), it
      fell to 0.46 by 30,011, 0.26 by 32,143 and 0.20 by 32,539, and
      went at 33,151 at 0.12. Capped at 4 it was at 0.68 by 31,659. With
      `-standoff 1 4` at 6 no heavy weapon fired.
    - Ryan, tractored and fired on while towed (`-capture 'USS Ryan'
      -tow-fire -deliver Pulsar -speed 24050 12`), fell to 0.33 by
      32,196 and went at 32,204, inside the map at (-107, 468). Without
      the cap it went at 39,361 at 0.20.
    - Neither counts as defeated: with Ryan gone that way and Clark
      chased afterwards (never reached before it left), the debriefing
      said "The Federation got the secret. That's bad. Furthermore, you
      also failed in your duty to defeat the Federation ships", 0
      prestige. Ryan's going at 32,204, inside the map, was most likely
      its destruction, as Clark's was when it went at 33,979 the same
      way (debris shown) in the winning play below *(inferred)*.
    - DEMAND SURRENDER asked of Clark at 0.18, from 3.2 at 32,750 with
      Ryan untouched, was refused: "A most illogical and... annoying
      suggestion. You raise serious doubts about ISC claims of
      enlightenment". If the value averaged is damage, that average was
      about 41 against the 80 needed *(inferred)*.

  - What the surrender's average is *(from the code)*:
    - The script (0x10001ed0 in `ISC_X3M1BTemple.scr`) goes through
      every ship of side 2 that passes a test at 0x100176b0, and
      averages what 0x10017850 returns for each.
    - That asks the game with request 0x400000 (100.0 if unanswered).
      The game answers at 0x514517 with 100 less 100 times the ship's
      condition (its method +0x54; 100.0 at 0x71c028). So the value is
      damage in percent, and the demand wants the side to average 80,
      about 0.2 of their health left.
  - Played for that, from a new chain of snapshots of `save-T1` (the
    same moves) *(confirmed)*:
    - Clark worn to 0.26 by 32,143 at speed 8, then escorted from
      32,200 (`-escort 'USS Clark'`, nothing fired at a neutral): it
      stayed at about 0.20, at speed 3.8 within 4 of Bold, to 40,000.
    - By 39,000 Ryan was at (50, 2,750), past the north edge, and Dr.
      Sevrin's transport was on side 2 (relation 4), at (19, 1,638).
    - DEMAND SURRENDER from 0.9 at 39,150 was refused: "I cannot
      comply with your request. Compliance without justification will
      only embolden your intrusion into this quadrant". So Ryan or the
      transport, or both, still count *(inferred)*.
    - The transport attacked first instead (`-attack 'Dr. Sevrin'
      -attack 'USS Clark'`, capped at 8 or 12) was at 0.28 by 29,481
      and went at 29,497 or 30,064, as the warships do. Clark then got
      away, at 0.89 or 0.40.

    Not won by surrender: the demand needs the whole Federation side,
    the transport included once it changes sides, at about 0.2 on
    average, and one piloted ship can't wear all three down together.
  - More ships wouldn't help *(confirmed)*: with Acceptor targeted
    (`-target`), the communications panel offers nothing, and with
    Clark targeted only HAIL and DEMAND SURRENDER, so there's no order
    to send the wingmen at it. Wingmen fight only hostile ships, and
    Clark stayed at relation 4 down to 0.12.
  - **Won** with a player's guide's plan: the secret first, the
    transport kept from the Federation, both Federation ships
    destroyed, then the pulsar hailed *(confirmed)*. From a fresh
    battle snapshot of `save-T1` at 16,850 (the same clicks):
    - Sevrin hailed from close in (`-pilot 16900 -hail-within 3
      'Dr. Sevrin'`), clicked from range 0.1 at 24,066: "Congratulations!
      You've managed to beat a freighter in combat", and the secret by
      24,400. Snapshot at 24,450.
    - Ryan tractored first, while it was still making for the
      transport (`-capture 'USS Ryan' -tow-fire -deliver Pulsar -speed
      24460 12`): held from 26,034, at 0.58 by 29,786, and gone at
      32,634 at 0.17 inside the map, its wreck shown. The transport was
      destroyed in the fight at 28,898, still Sevrin's (relation 3):
      "Transport destroyed. The Federation should learn to be more
      careful". The Federation never beamed aboard, so the "scrambling
      to leave" line never came.
    - Clark, running west at 8, was out of reach at a cap of 8 (range
      39 to 50,000). Tractored instead, with the cap only from 34,800
      (`-capture 'USS Clark' -tow-fire -deliver Pulsar -speed 34800
      12`), after REPEL at (98, 406) let Ryan's beam go: held from
      35,495 and gone at 41,012 at 0.14. "All Federation ships have
      been defeated. Secondary mission objective accomplished".
    - The pulsar hailed from 5.0 at 48,506 (`-via 450 30 -hail-within
      5 Pulsar`): "Hmm... That crackling sound is untranslatable...
      it's extraordinary". The battle ended at 49,180: "Congratulations
      on your success... And yet you did it, you succeeded in a great,
      historic achievement", at 18:45, 300 prestige and 175 bonus.
  - How the rest of it played *(confirmed)*:
    - From the snapshot with the secret, one hail of the pulsar from
      within 5 brought "I can hardly believe it, but we just received a
      communication from a star. Primary mission objective
      accomplished", with both Federation ships still about. Hails
      after that gave only the failed answers.
    - Towing the transport off the east edge, as the guide says, took
      Bold with it: past x 1,200 at about 33,700, then far out at speed
      0, unable to come back. REPEL near the edge only let go of the
      transport; it stopped where it was.
    - Ryan tractored only once it was running north was caught at the
      north edge (y 1,155), and Bold's way carried them both out.
    - The transport attacked outright took to 29,093, or to 43,120 after
      it was towed east, and the Federation boarded it first both
      times.
    - Reading the script: hailing the pulsar within range with the
      secret (0x10002480) plays the crackling line once and sets a
      timer of 15.0 (0x3eb), whose handler plays the contact; a hail
      after that plays one of three failed sounds, chosen by
      0x100154a0 between two message numbers *(from the code)*.
- **A Thief In The Night** (`ISC_X4M1BThief`), named in another copy,
  the Federation's mission from the other side: four unmanned ISC
  transports, each by an ISC Defense Platform, and two Hydran ships
  (HMS Baron Hakar, HMS Baron Homta) come to take them. The pilot sent
  at the nearer Hydran, then the other (`-attack` each), with the
  fleet's other two ships: won at 2:15, "Congratulations. The enemy
  captured no transports", 300 prestige and 150 bonus, no ships lost;
  a platform was destroyed *(confirmed)*. The player flew the I-CV
  (Salic) *(seen, not traced)*.
- **Bomber Men** (`ISC_X4M2BBomber`), named in another copy: the
  freighter FSPh-126 is escorted to the hidden bases at Asteroid A
  (1100,600) and Asteroid B (1100,-400). A bomb is reported aboard at
  the start, and a Romulan light cruiser (RIS Audax) comes, then a
  destroyer (RIS Praeda) *(confirmed)*.
  - The freighter's comms menu (183,114) offers HAIL and ORBIT
    ASTEROID A; the first offer (85,212) answers "The freighter is
    setting course for Asteroid A. Maximum speed" *(confirmed)*.
  - Escorted only, the freighter passed Asteroid A, had its bomb
    removed by about frame 17,600, and made east for the map's edge;
    the escort followed it out, "We've left the system", "Mission
    incomplete" *(confirmed)*.
  - Ordered to orbit A at the start (`-hail FSPh-126`), it stayed
    there while the pilot fought the Romulans (`-attack` each), and
    was ordered on with a second hail from frame 18,700 (`-hail-at
    18700 FSPh-126`): ORBIT ASTEROID B, "The freighter has reached
    Asteroid B... Mission accomplished". Won at 3:35, 300 prestige, no
    ships lost *(confirmed)*. The debriefing: the shipment brought
    "major advancements in our communications technology".
- **Foxtrot** (`ISC_X4M3BFoxtrot`), named in another copy: the Qori
  defect in "Vidkun" (the Traitor Team, at (-178,190)) with three
  escorts (Sky Rival, Head Spit, Sinew Bow) round the system's centre;
  three allied ISC ships (CPF-5 Procedural Law, CPF-6, CPF-1 Natural
  Law) wait 940 out, and the player's three ships start at (1100,0),
  129 from Vidkun *(confirmed)*.
  - Sent at Vidkun with `-attack`, the ship steered by clicks swung
    about and came no nearer than 91; "One of the enemy ships has
    escaped", "The traitor is preparing to leave the system", "The
    traitor has managed to escape", and the ship itself left the
    system: Defeat at 2:09, "He escaped, and is now telling valuable
    ISC secrets to the Alliance", 0 prestige *(confirmed)*.
  - Closed on with the helm's follow instead (`-hail Vidkun -reach
    8`), it was at 45 when Vidkun's range jumped to 203 near frame
    19,650, about 2:00, as on the first run; the same end
    *(confirmed)*. The lines speak of a scan from within 10,000 km
    *(seen, not traced)*. Not won.
  - Followed again with 25 presses of S from frame 17,000, the ship
    ran past at 1.8 units a frame and was 22 from Vidkun at 18,100,
    then swung wide and was 10 off when he left at 19,450
    *(confirmed)*. Sent from there with `-attack`, the Joinder was
    gone by 18,250, heading for object 3, at the system's centre
    (0,0), which is likely the star *(inferred)*. Command passed to
    the Salic, which stayed within 15 of Vidkun from 19,000. He was
    still there at 19,700, so a ship in a fight seems to keep him
    *(seen, not traced)*. His health fell only to 0.73 before he left
    at about 19,900. Boarding (`-board Vidkun`) didn't get close.
    Not won.
  - The script's rules *(from the code)*. Its lines are a table of
    strings from 0x10055378, 16 bytes each. The traitor is the ship it
    numbers 400 (read at 0x1001a760); the three escorts are 300 to 302.
    Its name is drawn from five (Vidkun, Alcibiades, Cassius, Iscariot,
    Benedict). Each enemy ship is given a list of states (built at
    0x10006130, and at 0x10006a50 for the traitor):
    - Scattering, it moves at speed 20 and checks, every 2.0 of the
      script's time units, for a player's or ally's ship within 15
      (0x10005250).
    - It then runs at speed 31 for a point away from the nearest one
      (0x10005a80). The escorts pick a new point on a timer; the
      traitor's timer case skips it (0x10005992), so he keeps the
      first.
    - Then it disengages and leaves by the map's edge, its corners at
      (±1200, ∓1200). Entering that state plays "The traitor is
      preparing to leave the system" for the traitor (0x10005e50).

    The destroyed-ship handler (0x10001ef0) says "destroyed" or, on a
    random roll, "disabled", so the traitor has to be destroyed or
    captured. "Get the Traitor!", sent to an ally, would set that ship
    on him (0x10001c5b). The allies offered only HAIL when targeted
    at 16,890 *(seen, not traced)*.
  - Won that way:
    - The pilot from 16,900, S pressed 25 times 15 frames apart,
      round the star by (300,350) (`-via 300 350`), then
      `-capture Vidkun`. Met head-on, the tractor beam held him from
      18,912 at range 0.6, then 1.9.
    - The tow at full speed turned him back toward the middle, but
      used the power: the phaser capacitor stayed empty and Z did
      nothing.
    - From 21,500, at (197,563), the pilot was given `-attack Vidkun`
      instead. The beam still held him at range 2, the phasers
      charged, and his health fell from 1.00 to 0.25 by 24,564 as the
      two drifted east-south-east.
    - He was destroyed at about 24,700: Victory at 4:24, "The traitor
      has been killed. This is good", 225 prestige; no losses on
      either side. The escorts all left, and the command ship, the
      secondary goal, wasn't taken *(confirmed)*.
    - A fresh pilot given `-board Vidkun` while he was held didn't
      tow, and he dragged the ship to the edge and left at about
      21,050 *(confirmed)*.
- The ISC's own story from its start, each named in a copy of the same
  save and played with the same three ships *(confirmed)*:
  - **Promises to keep** (`ISC_2Promises`): two Mirak cruisers (Skin
    of Sea, Storm Song) and the freighter Cargo XLIII, whose device
    turns the ISC's micro-mines aside. The pilot sent at the freighter
    first (`-attack` each): the mines then took the cruisers ("Mirak
    ship destroyed by micro-mines"), a Victory at 1:40, 225 prestige.
    The debriefing faults the scan not made ("you failed to determine
    how they were negating our minefield").
  - **Nor Iron Bars A Cage** (`ISC_3IronCage`): three enemy cruisers
    (WolfPack, Death Howl, Alpha) come for the Prison Ship, which
    makes for the planet "System 25x.6y" at (800,-1200) by itself.
    Fought with `-attack`, the cruisers fell, but the pilot, given
    nothing more, left the system 59 short of the planet: Defeat at
    2:36. Escorting the Prison Ship instead (`-escort`), the other
    ships and the CA-14 Guardian took the cruisers and "The prisoners
    are transporting down to the planet": Astounding Victory at 2:46,
    300 prestige and 60 bonus.
  - **The Grim Resolve** (`ISC_4Resolve`): three ISC freighters bound
    for the yards; FSPh-124, the one the Federation's side of the
    mission drives in, is the bomb. Sent at it with `-attack`, the
    pilot came up beside it but didn't fire (the game counts it as
    the player's side), and it went off in the yards with two of the
    ships by: Devastating Defeat at 2:10, -75 prestige. With the deep
    scanners on (I) as it closed, "The freighter is carrying...tons
    of contained anti-matter. It's a bomb, a huge bomb", and the yards
    came through (no allied losses), but the four Federation ships
    that came then destroyed all three: Devastating Defeat at 2:51.
    Circling a spacedock instead (`-orbit Spacedock`), the bomb
    reached the yards again.
    - Won that way: the scanners on (I) at frame 16,870 and the pilot
      sent at FSPh-124 (`-attack`). It was gone by 17,750, with the
      Salic's fighters about it. From there the pilot circled a
      spacedock (`-orbit Spacedock`). The Federation ships came in
      from the west and were fought at the yards; they were gone by
      24,000, with one spacedock lost and all three ships kept. Victory
      at 5:52: "We lost some of our ship tenders in the assault, but
      it's a loss we can live with", 225 prestige *(confirmed)*.
  - **J'Accuse** (`ISC_5Accuse`): six enemy ships (Blade, Broadsword,
    War Sword, 1559 Ivanov, 1543 Sergei, 1558 Grochenko) come for Organia, at (200,-400), guarded by two DefSats. Circling
    Organia (`-orbit`), the attackers ignored the ship and took both
    platforms: Devastating Defeat at 3:50. Gone out to meet them
    (`-attack` each), the three ships were lost: Devastating Defeat
    at 3:08. Not won.
    The ISC have an agent aboard the attackers *(seen, not traced)*:
    with an enemy targeted, the communications panel offers two of
    SABOTAGE ENGINES, CRIPPLE WEAPONS, DROP SHIELDS and CREATE
    DISSENSION, a different two each time it opens, and none for a ship
    beyond about range 100 or within about 300 frames of the last order.
    A click on the second row ran the first ("Our agent is sabotaging
    that ship's engines") until the pointer was moved there first
    (`-move`): the menu answers with the row last pointed at, and the
    click's own move comes too late. Each ship takes one order ("Our
    agent is crippling that ship's weapons", "We're sending the data
    now. That ship is starting to turn on its own"). Given from 18,000,
    300 frames apart, the targets picked by name (`-target`): Blade and
    War Sword crippled, Broadsword's engines sabotaged, 1543 Sergei and
    1559 Ivanov turned; 1558 Grochenko offered nothing. Blade left by
    20,500 without a shot. Held by Organia, the fleet watched both
    platforms fall by 21,500 (Devastating Defeat at 2:52); sent at
    Broadsword and Grochenko, it destroyed three ships but was lost by
    24,000 and the near platform with it (Devastating Defeat at 4:17).
    The turned ships don't stop the others and stay hostile (relation 5)
    *(seen, not traced)*. Not won.
    - The same four orders again, the fleet then left alone: Blade
      left by 20,800, Broadsword sat at (-556,-248) with its engines
      gone, War Sword took the southern platform by 21,300, and
      Ivanov, Sergei and Grochenko the northern one by 21,800
      *(confirmed)*. The lines fail the mission only when both
      platforms are down *(seen, not traced)*.
    - Circling a platform (`-orbit DefSat`) didn't move the ship: a
      DefSat is smaller than a body, so the helm's orbit isn't used, and
      the pilot's line named the platform itself as its target
      *(confirmed)*.
    - Sent at War Sword first, then the others, the fleet destroyed it
      by 21,000, but Ivanov and Sergei took the southern platform by
      22,000, and the three ships were lost by 24,500. The northern
      platform held until then; Devastating Defeat at 4:29, -75
      prestige and 25 bonus *(confirmed)*. Sent at Grochenko first, the
      fleet destroyed him, but both platforms were down by 22,000
      *(confirmed)*. Ivanov's order given too, at 19,500 (either row),
      made it no better *(confirmed)*. Not won.
    - The script's rules *(from the code)*. Its handlers for a ship
      destroyed (0x10001ba0), captured (0x10001d90) and gone from the
      system (0x10001ec0) count the attackers, kinds 200 to 202 and
      300 to 302. At six, line 42 ("The enemy fleet has been
      stopped") plays and the battle ends in a win (0x1000e150 with
      8). The platforms are kinds 500 and 501: each lost plays
      line 44, and with both down line 43 plays and the battle ends
      in a defeat (0x1000e150 with 0x1000). The agent's orders come
      from a jump table at 0x10003414:
      - CREATE DISSENSION changes the ship's team (0x1000d260) and
        sets a five-second timer, after which line 48 says the enemy
        has realised who caused it.
      - DROP SHIELDS, CRIPPLE WEAPONS and SABOTAGE ENGINES each call
        0x1000ddc0, with -3, -2 and -4.
    - The orders wear off. Blade, crippled at 18,300, still took the
      northern platform, and War Sword, sabotaged at 18,000, was moving
      again by about 21,000. The effect seems to last about 3,000
      frames *(inferred)*. Orders given later instead found most ships
      offering nothing or only HAIL until they were near Organia
      *(seen, not traced)*. Two examples:
      - Broadsword's engines sabotaged at 18,600 left it sitting at
        (120,-93), by the northern platform, where it kept firing.
        Both platforms were down by 21,700 without the fleet doing any
        damage (Devastating Defeat at 2:54) *(confirmed)*.
      - Blade sabotaged again at 20,500 made no difference.
    - The southern platform fell between 20,500 and 20,800 in every
      later run, to Blade, Ivanov and Grochenko arriving together
      *(confirmed)*. The order of attack decides the rest:
      - Sent from 20,070 at Broadsword first, the fleet destroyed
        Ivanov and Broadsword, but Sergei took the northern platform by
        21,400 *(confirmed)*.
      - Sent through (60,-160) first to meet them, then at Sergei,
        Broadsword, Ivanov, Blade, Grochenko and War Sword, the fleet
        destroyed four of the six: Ivanov by 20,800, Sergei by 21,200,
        War Sword by 22,400 and Blade by 22,600. The northern platform
        held, but Broadsword and Grochenko together destroyed the three
        ships one after another by 24,400: Devastating Defeat at 4:29,
        -75 prestige and 100 bonus *(confirmed)*. At 22,600 both
        offered only HAIL.
      - From 22,600, sent at Grochenko first, the flagship was lost
        within 500 frames, and the fleet by 25,000 *(confirmed)*.
      - From 22,600, sent away to (300,250), the ships turned back to
        fight anyway and were lost by 26,000, and Grochenko then took
        the northern platform *(confirmed)*.

      Not won: the three ships can't survive the last two attackers
      together.
    - A fifth try, from the battle at 16,850 with the orders chained
      300 frames apart from 18,000. The menu a ship offers depends on
      the orders given before it: after CRIPPLE WEAPONS on Blade,
      Broadsword offered SABOTAGE ENGINES or DROP SHIELDS, and War
      Sword then CREATE DISSENSION or CRIPPLE WEAPONS. After three
      orders, Ivanov's panel didn't open at 18,900 or 19,500. Given as
      the fourth or fifth order (19,200), it offered DROP SHIELDS or
      CREATE DISSENSION. Grochenko offered nothing at 19,200
      *(confirmed)*. Three fights, all lost:
      - Broadsword's and Sergei's shields dropped, the fleet sent from
        19,810 through (60,-160): Sergei was destroyed by 21,300, but
        Broadsword, its engines whole, went for the northern platform.
        Both were down by 21,460: Devastating Defeat at 2:49, -75
        prestige and 25 bonus *(confirmed)*.
      - Broadsword sabotaged and Sergei's shields dropped instead: the
        flagship was lost by 21,300 without a kill, and the battle was
        over by 21,800 *(confirmed)*.
      - The best run's orders again (Blade and War Sword crippled,
        Broadsword sabotaged, Sergei and Ivanov turned), and the fleet
        sent from 20,070: no kill, and over by 22,000, Ivanov at the
        northern platform *(confirmed)*. Small changes of timing give
        very different fights *(inferred)*.

      From 20,800, Ivanov, Sergei and Grochenko showed relation 6
      instead of 5 in the surveys, Grochenko without an order of his
      own *(seen, not traced)*. Not won.
    - With bigger ships. The ISC shipyard offers nothing bigger than the
      I-CC, so the save was changed by hand ([sds.md](../formats/sds.md#changing-it)).
      The stock records of two I-CAs and the I-CC became copies of a
      computer captain's I-DN (BPV 280), and the shipyard listed them at
      4,535 each *(confirmed)*. After a purchase the stock rows left the
      list within about 1,000 frames, and after a trade-in they weren't
      listed again. So two were bought 350 frames apart (10,100 and
      10,450) before anything else *(confirmed)*.
      - Two I-DNs (Arbitrator, Magistrate), the frigate traded in for an
        I-CC (Prosecutor), against the same six:
        - Met far out without orders: the flagship lost by 20,000, two
          attackers destroyed *(confirmed)*.
        - With the orders (Blade and War Sword crippled, Broadsword
          sabotaged, Sergei's shields dropped; Ivanov offered nothing)
          and sent from 20,070 through (60,-160): Sergei, War Sword and
          Ivanov destroyed by 22,500, and both I-DNs still fighting.
          Prosecutor was lost by 23,500, and Blade and Broadsword took
          the northern platform about 24,000 *(confirmed)*.
        - Sent at Blade from 22,500 instead, the flagship was lost by
          23,000. Sent at Broadsword and Blade first from 19,910,
          Sergei took the northern platform by 21,300 *(confirmed)*.
      - Three I-DNs, the player's frigate made one too (Stipulation).
        This battle's attackers had other names in the same places: RIS
        Vindex, RIS Audacia, RIS Audax, Swordfall, Impaler and Scimitar
        *(seen, not traced)*.
        - Orders: Vindex and Swordfall crippled, Impaler's shields
          dropped. The sabotage was clicked for Audacia, but Audax sat
          still at (-673,-291) as a sabotaged ship does and Audacia
          moved, so it seems to have gone to Audax *(inferred)*. Audax
          (at 18,600 and 18,900) and Scimitar offered nothing
          *(confirmed)*.
        - Sent at Impaler first, Stipulation followed it round Organia,
          flew into the planet and was destroyed at about 21,000.
          Arbitrator was lost by 21,500 too *(confirmed)*.
        - Kept west of the planet (through (-60,-300)): Audacia and
          Vindex destroyed by 22,000, but Arbitrator was lost by 21,000.
          Scimitar and Impaler took the northern platform about 22,500
          *(confirmed)*.
        - Escorting the northern platform (`-escort '#1034'`), the fleet
          sat by it, and it fell by 21,500 to fire from beyond the
          escort's 12 *(confirmed)*.
        - Sent there first, then at Impaler: the pilot went straight for
          Impaler without the waypoint and destroyed it. Two ships were
          lost by 21,500 *(confirmed)*.

      Not won: the dreadnoughts kill faster, but whichever attackers are
      left free still reach the northern platform.
    - The two I-DNs and the I-CC again, with the same orders, the
      flagship held to a speed so its phasers kept their charge
      ([battle.md](battle.md#where-the-phasers-charge-goes)):
      - Held to 10, 14 or 18 from 20,070, the fleet destroyed two or
        three attackers and was lost by 23,000 to 24,500
        *(confirmed)*.
      - At full speed through (60,-160) and held to 8 from 20,600,
        the fleet destroyed Sergei, Ivanov, Grochenko and War Sword by
        23,500, with both I-DNs at 0.99 health. Blade was destroyed at
        about 24,150, and Broadsword was at 0.43 health at range 1 when
        the last platform fell. Both lines then played: "Both defense
        platforms down... Our mission has failed", then "The enemy
        fleet has been stopped. Mission accomplished". The debriefing
        gave Devastating Defeat at 4:28, -75 prestige and 125 bonus, so
        the first of the two decides *(confirmed)*. Held to 7 or 9, or
        to 8 from 20,500 or 20,700, the fleet did worse *(confirmed)*.
      - From that fight at 23,000, five more ways all lost the platform
        between 24,250 and 24,700: other orders of attack, held to 8 or
        12, or at full speed *(confirmed)*. The agent's panel didn't
        open on Blade or Broadsword then *(confirmed)*.
      - Broadsword attacked second (Sergei, Broadsword, Ivanov, Blade,
        Grochenko, War Sword), held to 8 from 20,600: Broadsword was
        destroyed in the west by 22,000. Blade and War Sword were gone
        by 22,500, while the fleet was still at (-410,-250) *(seen, not
        traced)*. No ship was lost, but Ivanov took the northern platform
        by 23,460: Devastating Defeat at 3:57, -75 prestige and 125
        bonus *(confirmed)*. From 22,500 the fleet was at range 72, and
        the platform fell by 23,700 in four ways. From 22,000 at full
        speed, Blade and War Sword stayed, and it fell by 23,500
        *(confirmed)*.

      Not won: the platform falls within about 100 to 300 frames of the
      last attacker's end.
    - Won in the late era, with two I-BBs and an I-CVA *(confirmed)*. A
      new ISC War of Pacification begun at CAPTAIN with LATE chosen
      (448, 444) starts at stardate 2283, and its start hex's shipyard,
      at 40,000 prestige, lists the I-BB (BPV 383, 8,272), the I-DN
      (280) and the I-CVA (309, 3,337), none in the middle era's.
      Bought at 26,100 and 26,600 (the list's I-BB rows then), the
      frigate traded in, and the I-CVA bought at 28,600: Bold, Acceptor
      and Purview. The save's prestige was then set to 500 and
      `ISC_5Accuse` named; the first move, to (340, 330), offered it.
      - This battle's attackers were GCS Firedrake, GCS Terrible Hand,
        GCS Tail of Spikes, 1592 Mali, 1591 Mendoza and 1593 Udzha,
        from about (-1,300, -15) to (-1,300, -590). Organia was at (200,
        -400), the platforms at (300, -200) and (100, -600), and the
        fleet started at (200, 0) *(seen, not traced)*.
      - The pilot attacking the six in turn, without the agent's orders,
        won three ways: at full speed (ended 86,130, 37:36, Bold at
        0.22), held to 8 (39,480, 12:08) and held to 12 (35,670, 10:11,
        Bold at 0.94). "Astounding Victory! Congratulations. The Organian
        sector is secure", 300 prestige and 150 bonus; player losses 88,
        no ship lost.
  - **Diplomatic Immunity** (`ISC_6Immunity`): a starbase at
    (-400,300), three ships about it (GCS Final Strike, HMS Juxirr,
    Wolverine), the fleet at (800,-700). Sent to board it alone
    (`-board Starbase`), the pilot never came near: T didn't reach
    the base that far off, and it ended in Defeat at 5:17. Flown out
    first (`-via -300 200`), the marines took it ("Our pacification
    team has taken the Starbase", "Objective complete. Target
    Captured"), but three medium cruisers came as reinforcements and
    the whole fleet was lost: Defeat at 3:35, 0 prestige and 75
    bonus, "Your inability to capture the base". The capture alone
    didn't count *(seen, not traced)*: the base may have to be held,
    or the fleet live.
    The base taken by about 19,300, the pilot went on to the disabled
    ships, and the Joinder went from 0.93 of its health to lost in 30
    frames at range 10 from GCS Final Strike *(seen, not traced)*,
    while the three cruisers (WolfPack, 1711 Potemkin and Alpha) came
    from about (-1,100, -900). Sent off the map after the capture
    (`-via -2500 700`), the pilot turned south-west into them. Not won those ways.
  - Won that way: the base boarded as before (`-via -300 200 -board
    Starbase`), then from 19,300 the pilot held by the captured base,
    A pressed seven times to stop, till the cruisers came near
    (21,600), and let go to fight only them (`-attack` each): all
    three gone by 23,000 and the Final Strike by 23,500, and it ended:
    "Astounding Victory!", 3:35, 300 prestige and 150 bonus, "You
    successfully captured the starbase", none of the three ships
    lost.
  - **Battle At The Grave Of Thoughts** (`ISC_7BattleGrave`): three
    Reeducation Camps by (500,-100) with the CC-4 Harmony, four enemy
    ships (Feast Life, War-Joy Seeker, 1731 Valiant, 1726 Krieger) by
    (-1270,-80), and their Transponder at (-1400,200), on the map's
    west edge. Five more ships came at about frame 34,700 each time
    the Transponder still stood *(seen, not traced)*: fought ships
    first, the four fell and the five destroyed the fleet. Sent at the
    Transponder, from the east or by the south (`-via -1300 -300`),
    the pilot destroyed it ("They won't be able to summon
    reinforcements") or nearly so, but the helm's follow, on a buoy
    that doesn't move, kept on past it and over the edge: "We have
    left the system", Devastating Defeat at 8:21, -75 prestige, "You
    abandoned the battle before its conclusion". Not won.
    The waves come by the clock *(seen, not traced)*: four ships
    ("Four enemy ships have entered the system") by the Transponder
    at about 21,600, 26,600 and on, each heading east for the camps;
    parked by the camps, the fleet and the camps' guns took the first
    four and each wave, losing a camp to most.
  - Won that way: parked by the camps (the pilot sent at the
    Transponder by `-bombard`, which didn't move it) to frame 22,000,
    the first four gone; then sent at the Transponder (`-attack
    Transponder`), held once on course (22,340) and S pressed 24
    times, 15 frames apart, past the wave coming east, which turned
    and followed; at 23,250, 1,000 short, A every 6 frames to 23,700,
    stopped at about 21 off; the pilot let go at 23,800 destroyed it
    by 24,500, from beside it. Held again at 24,470, the keypad's +
    (the turn back) at 24,475 and S 24 times took the fleet home ahead
    of the wave, A 27 times from 25,625 stopping it by camp 1029 at
    (500,-600), and the pilot let go at 26,425 fought the four there.
    No more came, and at 30,350, two of the four still standing in
    the survey before, it ended: "Victory!", 7:51, 225 prestige and
    200 bonus, "You managed to save at least one of the stations",
    two of the three camps standing and none of the player's ships
    lost. Left held instead, firing with Z every 40 frames, the fleet
    drifted off the map: Devastating Defeat. The S presses take the
    ship past its top speed shown, to some 1.8 a frame, and run it off
    the map if not taken back *(seen, not traced)*.

Romulan vs the ISC (eighth on the New Campaign list, at (146, 292)) was
begun the same way: the frigate RIS Shikra and 50 prestige, raised to
30,000 with `sfc campaign`, and Peace In Our Times' chance raised to
1,000 *(confirmed)*.

- **The shipyard:** the start hex has one. The R-RGK heavy battle
  cruiser (BPV 179, 2,416 prestige) was bought from the list's second
  row, as RIS Galea ex Rea. The list then moved under the next click:
  one run's second buy was an R-KVL, another's an R-WB+ (RIS Jaeih
  Heart), so the fleet was the R-RGK and the R-WB+ once the frigate
  was traded in.
- **Each run its own copy of the save:** a run writes its purchases
  into its save folder, and LOAD GAME in the next run found them
  there. Three runs on one folder had left a dreadnought and a
  battleship in the fleet. The base save is copied afresh for each run.
- **Offered:** moves down and left, right, and up and right offered
  nothing; up and left, to (350, 230), offered Peace In Our Times.
  Accepted (544, 203), READY (598, 501), the battle runs by frame
  24,000. Organia is at (0, 0), the fleet at (-1100, 0), and the
  three delegates are neutral (relation 5).
- **Range:** the HUD's range to Organia is to its surface, about a
  twelfth of the survey's distance less 13. It read 94 at 1,100 and 8
  at 251; the diplomat went down at 4 to 5, about 210 from the middle.
  Followed with the keypad's * and S pressed twenty times, the R-RGK
  covered about 0.18 a frame *(confirmed)*.
- **The blast:** each time the diplomat went down on the way in, the
  R-RGK was lost within about 300 frames, before the ISC appeared.
  This happened at full speed, slowed with A, or with the HET pressed
  just after. The game's own orbit (the keypad's period) held at 270,
  too far to beam from *(confirmed)*.
- **The HET's delay:** pressed far from the planet, the keypad's +
  turned the ship round between 100 and 400 frames later, the
  HIGH-ENERGY TURN POWER bar filling first. Pressed 70 frames after the
  delivery, it came too late, and the ship flew into the planet
  *(confirmed)*.
- **How it was won:** the HET pressed at frame 30,100, about 233 out
  and before the beaming range. The ship dipped to 196, turned, and was
  outbound when BEAM OUT and ENERGIZE, clicked every 40 frames from
  30,450, sent the diplomat down. It was at 310 by 31,000 and lived.
  The ISC who came were DN-2 COMMISSIONER and CA-8 Sheriff, at
  (-700, 0) and (-700, 200), with "Organian" at (-600, 100). From a
  snapshot at 32,000, the pilot attacked the dreadnought first. The
  R-RGK was lost at about 38,000 at range 2 from it, and the
  dreadnought, at 0.98, was gone from the battle at the same time
  *(seen, not traced)*. The frigate fought the cruiser from 0.99 down
  to 0.45, and the battle ended at 45,600: "Victory" ("Just what we
  needed, a new player in galactic politics"), 12:44, 225 prestige,
  enemy losses 465, ours 179. With the cruiser attacked first, both of
  our ships were lost at 37,890 *(confirmed)*.
- Left alone after the delivery, the R-RGK kept the follow's heading
  west and was off the map, at (-4219, -13), by 37,000. The pilot is
  needed from the start of the fight *(confirmed)*.
- **Peace In Our Times' end saved:** with DONE clicked at 46,500, the
  map showed 27,688 prestige by 50,000, but the database on disk still
  held the state from before the mission. By 53,000 both it and Auto
  Save named Promises to Keep (`Uni_2Promises`, 350) at 27,688
  *(confirmed)*.
- **Buying with a mission on offer:** `Uni_8Hammer` was named at 1,000,
  and the move back onto the start hex, (415, 300), offered Hammer.
  BUY then did nothing, whatever row was chosen. Named at 0 instead,
  the same move offered nothing and BUY worked, so a mission waiting
  on offer blocks buying *(confirmed)*.
- **The shipyard's stock** differed from run to run *(seen, not
  traced)*. One run had an R-K10R (BPV 418, 9,028), the next topped out
  at an R-K9RB (269, 4,357). The list scrolls with the arrows at the
  ends of its bar, at (623, 137) and (623, 452), not with the keys.
  Once a ship is bought, the rows below it close up by one.
- **The fleet's limit:** three ships. The R-K9RB, bought as RIS
  Impavidus (a dreadnought), then the R-FHK (179, as RIS Strike); the
  frigate traded in, 21,060 prestige left. The R-BSR is a base
  station, and taken in Impavidus' place it would have led the fleet:
  the game put the FHK first too, so the player flies it. In the
  battle the FHK was named RIS Shrike. The game was saved over Auto
  Save (SAVED GAMES, then SAVE), and Hammer was named at 1,000 in that
  save. Three moves from it, (350, 230), (480, 230) and (285, 350),
  each offered Dropping The Hammer *(confirmed)*.
- **Dropping The Hammer** (`Uni_8Hammer`) at its start: the two
  Romulans at (-1300, 200), two allies (RIS Imperiousus Gigas and RIS
  Pax Romulus, relation 2), and the DefSats at (-400, -500) and
  (400, -100). The ISC came in two waves *(confirmed)*:
  - CM-3, CS-2 Commonwealth and CC-6 by frame 30,000.
  - DDG-3, CA-7 Border Ranger and DN-1 METRO by 46,000.
- **Won twice**, "Astounding Victory! Well done. You have destroyed all
  ISC ships in that system and destroyed their major bases on System
  21x12y", 300 prestige *(confirmed)*:
  - The pilot attacking from the start: the last ISC ship, DN-1 METRO,
    was gone by 66,000. The pilot then circled the planet at range 22,
    and the battle ended at 72,990 with the planet at 0.50. Mission
    time 26:08; no damage taken, no ship lost on our side or the
    allies'.
  - Held still to 130,000 (`-hold`), as the Federation won it: the
    allies destroyed the ISC alone. The pilot then bombed the planet,
    and the battle ended at 179,790, mission time 1:14:10.

The generic missions were tried from Hammer's win, a `Met_` script named
in the save at 1,000 as a story mission is
([scr.md](../formats/scr.md#how-a-story-mission-is-offered)). An offer is
seen only on MISSIONS, which stays unlit when there is none:

- **Moved at random**, nothing named: Monster was offered on the third
  move *(confirmed)*.
- **Deep Space Encounter, Ambush the Enemy! and Data Recovery**
  (`Met_5FleetAction`, `Met_4Ambusher`, `Met_2HoldingAction`): offered
  on none of six moves among the Romulans' own hexes, nor on three moves
  east into an ISC hex beside an ISC base, MISSIONS clicked after each
  *(confirmed)*. Their specs ask for no planet or base; what holds them
  back is the offer bit of their spec word
  ([scr.md](../formats/scr.md#how-a-story-mission-is-offered)).
  - Data Recovery, with that byte changed in a copy of its script and
    named in the Auto Save the load clicks open, was offered on the
    first move into the empty hex and won *(confirmed)*. Its briefing:
    "Make your way to the listening post in this sector. The
    information it contains may prove useful." The battle: the R-RHK at
    (-1000, 0), the Listening Post (300, 0), and two Gorns, GCS
    Reptilicon beside the post (47, 0) and GCS Chromaticon
    (-173, -403).
  - Attacking them, at 12 and full speed, and orbiting the post (the
    keypad's orbit) all lost by 27,210 to 29,310, neither Gorn below
    0.98. The pilot's approach counts itself arrived at range 30 and
    turns to fight, too far out.
  - Flown straight in by hailing the post from range 2
    (`-hail-within 2 "Listening Post"`), the battle ended at 25,350 with
    the ship at range 7.9 and health 0.88: "You successfully made it to
    the listening post and transferred the data", mission time 3:44,
    300 prestige, nothing lost or destroyed, and "Apparently the Gorn
    are planning an ambush very soon" *(confirmed)*. It wasn't stopped
    or held near the post, so leaving the system after, as the defeat
    line ("not able to make it out of the system with the data") has
    it, isn't needed when the post is reached *(confirmed)*. The range
    it's taken from lies between 7.9 and 30 *(inferred)*.
  - Ambush the Enemy!, patched and named the same way, was offered on
    the first move and won *(confirmed)*. Its briefing: "A small force
    of enemy ships has been sighted in the area; they are unaware of
    your presence. Rendezvous in System 20x13y with allied forces and
    ambush the enemy." The battle: the R-RHK at (500, 0), one Gorn, GCS
    Wyvericon, at (195, -5), and an allied Romulan, RIS Invenio, at
    (-337, -3), the Gorn between them.
  - Attacked with the speed held to 12, the Gorn was destroyed by
    29,760: "Astounding Victory!", mission time 5:59, 100 prestige,
    nothing lost, the R-RHK at 0.49 *(confirmed)*. At full speed the
    fight ran to 36,030 and left both ships near 0.1; how it ended
    wasn't read.
  - Deep Space Encounter, patched and named the same way, was offered
    on the first move and not won *(confirmed)*. Its briefing:
    "Sensors have located enemy ships in near vicinity. Your orders
    are simple - destroy the enemy before you are destroyed." The
    battle: the R-RHK at (800, 700) against Data Recovery's two Gorns,
    GCS Chromaticon (-120, -620) and GCS Reptilicon (-637, -630), no
    allies.
  - Attacked in either order with the speed held to 12, at full speed,
    and fought from between ranges 6 and 14 (`-standoff 6 14`): the
    R-RHK was lost by 25,830 to 29,700 each time, neither Gorn below
    0.67, and in the last two not below 0.97.
  - With a second ship it was won *(confirmed)*. The save's prestige
    was set to 30,000 and an R-K10R (BPV 418, 9,028) bought at the
    shipyard without trading the R-RHK in, then the prestige set back
    to 500. This shipyard's list wasn't the earlier one's: its tenth row
    is the R-K10R, and the row click used before picked an R-FSPL.
  - The R-FSPL bought, SUPPLY clicked 500 frames later stopped the
    emulator at frame 12,459 ("jump into the middle of native code at
    0xbaaf5801"), at the same instruction count every time, with or
    without screenshots *(confirmed)*. Without the SUPPLY click it ran
    on; the R-K10R was bought and saved without one.
  - What fails is a refresh of the shipyard's panel (0x5ca288, the
    panel at 0x3232864 in that run): it calls method +0xc8 on each of
    its widgets at +0x128 to +0x138 (0x5ca2d9). Called through the
    game's message dispatch (0x562d8a, then 0x5c9049, 0x5cad3c), it
    found the widget at +0x128 already destroyed: its first word was
    0x7280c8, a method table, on seven calls before, then went back
    through three base classes' tables as its destructor ran (from the
    deleting destructor 0x4b5e15), and 0x6bdba0 wrote 0xee461c over it.
    That word was taken for its method table *(confirmed)*.
  - 0x6bdba0 is in the program's own memory pool (0x6bdeb0, its pages
    16 KB and marked 0xcad0), which keeps its free list in the freed
    blocks' first words *(from the code)*. So a freed widget is called
    the same way whatever stands in for Windows: the fault is the
    game's, a message reaching a panel whose widgets are gone
    *(inferred)*. What frees the widgets wasn't traced: the destructor's
    callers end at WinMain's return (0x6c6b7d), the frames between
    keeping no chain.
  - Nor does the purchase alone bring it on *(confirmed)*. In a new
    Romulan vs the ISC campaign (prestige set to 30,000, the shipyard
    left open while its list changed, every 2,100 to 2,700 frames), an
    R-FSPL and an R-FSPh (freighters, as `shiplist.txt` has them) were
    each bought beside the frigate, then an R-RHK bought and the frigate
    traded in from SUPPLY, then an R-FSPL bought beside it, the fleet of
    the run that stopped. SUPPLY after each, from 100 to 1,200 frames
    after BUY, opened its panel and ran on 1,500 frames. So what frees
    the widgets comes from something else in that save, which these
    runs didn't have: its earlier missions, or the Deep Space Encounter
    named in it *(inferred)*. Named in the new save, the purchases
    differed (two frigates), so that wasn't tried.
  - The battle grew with the fleet: six Gorns in three pairs, GCS Snarl
    and Szkor, Serpenticon and Drakorra, Selot and Protector, against
    the R-RHK and the battleship, RIS Shikra, with three allied
    Romulans, RIS Fides, Lunas Duo and Pugnator *(confirmed)*. The pilot
    flies Shikra, the fleet's first ship.
  - Fought at the nearest foe with the speed held to 12, the battle
    ended at 57,810: "You successfully subdued the enemy.
    Congratulations!", mission time 19:48, but no prestige; the R-RHK
    was lost (player fleet losses 192, its BPV), enemy losses 1,286 and
    allied 571 *(confirmed)*. At full speed Shikra was lost at 48,390
    with three Gorns left.
- **Base Assault** (`Met_7BaseAssault`): offered on every move, alone,
  and then no other move is allowed ("You are unable to move. You have
  missions that must either be played or forfeited"). ACCEPT ended the
  run with a C++ `std::out_of_range` each time, in the Romulans' hexes
  and in the ISC base's own *(confirmed)*. It's thrown from 0x56e914, a
  bounds check called from 0x56e706: a loop over the mission's entries
  (0x28 bytes each) by a count kept beside them. On ACCEPT that loop ran
  twice: a count of 2 over 3 entries, then 2 over 1, which threw on the
  second, as `-watch` at 0x56e6c0 and 0x56e6f9 showed *(confirmed)*.
- **Why:** each entry is a slot for one computer ship. A side's spec
  holds a range of ships (+0x34 the least, +0x38 the most) and a list of
  slots (+0x3c to +0x44, 0x28 bytes each). Base Assault's Defend Team 1
  gives 1 to 3 and three slots; its Starbase Team, the base, gives 1 to
  1 and one, as read from the spec in memory *(confirmed)*. In setting the
  mission up for the hex (0x558a33 to 0x558a4f, called from 0x554516),
  the game makes every side's range 1 to the number of the player's
  ships, held to 1 to 3. It counts those ships (0x4c bytes each) and
  adds up their value (0x5c4491, 0x5589ba to 0x5589d9), and each slot's
  BPV range is that average times the slot's two factors (+0x1c and
  +0x20) and the difficulty's (0x558a01 to 0x558a1a) *(from the code)*.
  So with the Shrike and Impavidus, the Starbase Team was asked for two
  ships from its one slot. The two came through each copy of the side
  (0x50e0c3), on to the client when ACCEPT was clicked (0x51ceb8, from
  0x56dc1b), and the loop read past the slot; each copy was watched
  *(confirmed)*. It's the game's own check, so it would end a matcher-picked
  Base Assault the same way, with a fleet of two or three *(inferred)*.
- **Played with one ship:** from the save made before anything was
  bought, RIS Shikra alone, with Base Assault named and prestige
  lowered to 500, ACCEPT went to the briefing ("You have entered enemy
  territory. Neutralize the enemy base at all costs."). The battle
  began: Shikra at (-300, -300), the Gorn base GCS Reptilicon at
  (800, 800), GCS Gdhar beside Shikra, and a Klingon, IKV Death's Hand,
  on Shikra's side *(confirmed)*. Left at 30,000 prestige, the save was
  offered Peace In Our Times instead: the `.mct`'s trigger comes first
  ([scr.md](../formats/scr.md#how-a-story-mission-is-offered)).
  - Shikra, the pilot attacking: GCS Gdhar was destroyed by 30,000.
    Shikra then flew at the base at speed 31 and was destroyed at
    range 7, with the base still at 1.00; the battle ended at 33,570.
- **Won with one bigger ship:** the same save, at 4,900 prestige.
  SHIPYARD, an R-K7R (BPV 150, 1,619) bought, and Shikra traded in,
  left the heavy cruiser RIS Coniunctio alone. That was saved, and the
  prestige lowered to 500 in the save. Clicking a row of the shipyard's
  list first moved the list five rows down, then chose the row under
  the pointer, so the row wanted was clicked once more after the move.
  Its arrow at (623, 137) didn't move it back *(seen, not traced)*.
  The battle: the base GCS Slssllth at (800, 800), GCS Drakorra, and
  two Klingons, IKV Courageous and IKV Insufferable, on our side.
  - The pilot attacking: Drakorra destroyed by 25,700, then the cruiser
    flew at the base at speed 28, its phasers charged 4 of 9. It was
    wrecked inside range 14, the base still at 1.00.
  - Bombarding the base from 22 (`-bombard "GCS Slssllth" 22`) at
    speed 12 at most (`-speed 19600 12`): the cruiser was still 54
    from the base when the Klingons destroyed it, at about 34,800.
    Drakorra was gone by 30,000 without our firing. "Job well done.
    The enemy base has been destroyed." Mission time 9:42, 450
    prestige, no damage taken *(confirmed)*.
- **Planetary Assault** (`Met_9PlanetaryAssault`, "Capture the enemy
  planet"), named in the same one-cruiser save at 1,000 and offered on
  the same move. It has Base Assault's six sides, the base's place taken
  by "Planet Team". The battle: the planet "System 20x.13y 2" at
  (800, 800), GCS Golitho, and two Klingons, IKV Dreamslayer and IKV
  Insufferable, on our side *(confirmed)*. Won by wearing the defenders
  down before the marines went:
  - Boarded at once (`-board`), the cruiser flew into the planet at
    speed 19, near 10.9 from its middle, and the battle ended.
  - Held at 13.5 from the start, it was hit at 13.7, from 0.84 to 0.41
    in some 20 frames, and lost. From 22 the planet never fired, and
    our fire held it between 0.43 and 0.56. Golitho was destroyed
    without us; the Klingons stayed near the middle.
  - Bombarded from 22 at speed 12 to 60,000, then held at 13.5 at
    speed 8 (a snapshot at 60,000): the planet no longer fired at
    13.7, and the cruiser stayed at 1.00 *(confirmed)*. Its weapons
    worn out by then is *(inferred)*.
  - The gauge (the security strip (183, 75), then CAPTURE (45, 43))
    gave the planet's defenders as 18. ALL MARINES (88, 217) at once
    sent the few the cruiser had: 17 against 4 after they landed,
    then "Transporters not ready" and none left. Held with no marines
    sent, the defenders fell to 15 at 65,000, 10, 6, and 2 by 80,000,
    and stayed at 2.
  - ALL MARINES every 150 frames from 80,000: "Objective complete.
    Target Captured", "Planet captured", 7 against 0. The battle ended
    at 81,600: "Job well done. The enemy planet has been subdued."
    Mission time 32:10, 570 prestige, nothing lost *(confirmed)*.
- **Shipyard Assault** (`Met_8ShipAssault`, "Destroy the enemy
  shipyard"), named in the same save: lost with the cruiser, won with
  a bigger ship. Its ACCEPT didn't crash with one ship. It isn't offered in an empty hex: MISSIONS stayed
  grey after the move that offered Planetary Assault's planet, and a
  move on into the planet's hex offered it *(confirmed)*. The battle:
  the shipyard is three "Spacedock"s, at (500, 500), (400, 800) and
  (800, 400), with no weapons. GCS Footfall, GCS Snarl and GCS Slssllth
  guard it, and one Klingon, IKV Demolisher, is on our side
  *(confirmed)*. The cruiser alone lost each time:
  - Bombarded from 22, whether against the first Spacedock or Footfall,
    it was destroyed by 33,400. The Gorns closed through 22 before the
    pilot fired, and a bombard fires only near its range.
  - Attacking the three Gorns in turn at full speed, it hurt none. The
    plasma torpedoes drained to nothing as it ran at 24 to 30, and never
    armed *(confirmed)*. Before that they had armed at 12 in about
    3,000 frames, then waited fully armed some 600 frames. They were
    fired only with the phasers, since Z fires every armed weapon.
  - Capped at speed 12, it wore Footfall to 0.79 and was destroyed at
    34,170. Capped at 8, it took Footfall only to 0.95.
  - Won with an R-RHK heavy battlecruiser, RIS Jaeih Heart, bought for
    2,592 with the cruiser traded in, prestige set back to 500 after.
    (The list's R-BS, BPV 200, is a base station.) With the bigger ship
    the shipyard had one guard, GCS Fang, and the Klingon ally was IKV
    Deathslayer *(confirmed)*. Why the guards were fewer is
    *(inferred)*: set-up's ship count is the player's, and the BPV with
    it. The offer took some 300 frames after the move to show; MISSIONS
    clicked sooner stayed grey, and the next click on the map moved the
    ship on. Attacking Fang, then each Spacedock, at speed 12 at most:
    the battle ended at 79,830, the cruiser at 0.61. "Job well done.
    The enemy shipyard has been destroyed." Mission time 27:42, 450
    prestige, nothing lost *(confirmed)*. Bombarding the docks from 15
    after Fang instead left the first at 0.98 by 72,000, the cruiser
    at 0.35.
- **Homeworld Assault** (`Met_18HomeworldAssault`, "Capture the enemy
  homeworld"), named in the R-RHK save: not won with the R-RHK, won
  with an R-K10R (below). It asks for a
  homeworld, yet it was offered in the empty hex the first move
  reached, and the next move was refused: "You are unable to move. You
  have missions that must either be played or forfeited" *(confirmed)*.
  So a hex without the planet a mission asks for doesn't keep it from
  being offered (see [scr.md](../formats/scr.md#where-it-may-be-played)). The
  briefing says "You have arrived at the enemy homeworld". The battle:
  the planet GCS Sauricon at (800, 800) and two Gorn ships both named
  GCS Irongrip, each with two type-12 and two type-14 plasma mounts and
  seven or eight phasers, its torpedoes part-charged from the start;
  IKV Kolicos and IKV Relentless, Klingon frigates, on our side
  *(confirmed)*. The battlecruiser alone lost each time:
  - Bombarding the planet from 22 at speed 12: the pilot made for the
    planet, not the Irongrips named to attack first, and was worn to
    0.23 by 31,000 and destroyed. Mission time 6:28, "Unfortunately, you
    were unsuccessful in your attempt to subdue the homeworld."
  - Attacking the Irongrips at speed 12, then at 8: destroyed by
    24,510 and 30,330; the first Irongrip went no lower than 0.86.
  - Held at speed 2 near its start, so the Irongrips came to it
    outside the planet's reach: they closed from 58 to 1 between
    23,400 and 38,400 and the battlecruiser went from 1.00 to 0.14,
    the Irongrip staying at 0.99. Destroyed at 39,960.
  - **Won with an R-K10R alone** *(confirmed)*, in a new Romulan vs the
    ISC campaign: the R-RHK, an R-NHK and the R-K10R (RIS Shrike) bought
    at 30,000 prestige, then saved and the prestige set to 500, as at
    30,000 Peace In Our Times was offered first. With the three ships,
    ACCEPT ended the run with Base Assault's `std::out_of_range`: the
    homeworld's side has one slot too. With the two battlecruisers
    traded in, the battle was the homeworld GCS Reptilicon at
    (800, 800), one guard, GCS Protector, and two Klingons, IKV
    Incomparable and IKV Deepslayer, on our side.
  - Protector, attacked at speed 12 at most, was destroyed by 25,000,
    Shrike at 0.95. Attacked, the planet was orbited by the game's
    own orbit command at range 77 from its middle, 25 on the target
    readout. The planet is a ringed gas giant, radius 500 in the
    world's units (50 of range), so the readout is the range from its
    surface *(inferred)*. Nothing hit Shrike there in 20,000 frames,
    but ALL MARINES sent no one: 20 defenders against 0.
  - Bombarded from 22 at speed 12, Shrike was destroyed on the way in
    (mission time 7:18). Flown in at speed 3 to 1.3 from the surface,
    it was destroyed too (9:46), by the planet's fire or running into
    it *(seen, not traced)*.
  - Flown in at speed 3 and stopped 4 from the surface (`-hail-within
    54`), the planet targeted 15 frames before each try and CAPTURE
    and ALL MARINES clicked every 90 frames from 38,000: the marines
    went across at about 42,600, the planet fell from 0.62 to 0.20
    under Shrike's fire, and the panel read 0 against 17. "Job well
    done. The enemy homeworld has been subdued." Mission time 15:58,
    270 prestige, nothing lost.
- **Starbase Construction** (`Met_StarbaseConstruction`), named in the
  same save: not offered. MISSIONS stayed grey after the move to the
  empty hex and after moves on to four others, the planet's among them,
  polled every 150 frames to 6,000 after each. Its set-up for the hex
  was watched and succeeded, so what keeps it back comes after the
  matcher *(confirmed)*: bit 0x1 of a word of its spec (+0xd4) isn't
  set, and with that byte of the script changed it was offered on the
  first move ([scr.md](../formats/scr.md#how-a-story-mission-is-offered))
  *(confirmed)*.
  - Played from that patched copy (in a scratch folder, not the
    import): not won. The battle: four Gorns coming from about
    (-940, 1040), GCS Selot (three type-13 plasma mounts) and GCS Tail
    of Spikes, Ragged Rhino and Steel Jaws, smaller. On our side are
    three armed ships, Onerarius, Bastaga and Vectura, and six unnamed
    objects about (75 to 100, -275 to -325), by their place the
    starbase's parts *(seen, not traced)*. The base's message says "You
    can take command at any time by using the fleet control system",
    which the pilot doesn't use.
  - Attacking the four in turn, capped at 12 and not, and held at
    speed 2 beside the base: destroyed by 24,390 to 27,630, none of
    them below 0.95.
  - Escorting Vectura: the battle ended at 29,910. "Devastating Defeat",
    mission time 6:16, no prestige, our ship counted lost, 19 damage
    scored on the enemy; yet the text beneath it is the win's, "Well
    done. This new starbase will go a long way towards preserving the
    security of our space" *(confirmed)*.
  - **Won, unpatched, with a base station in the fleet** *(confirmed)*,
    in the new Romulan vs the ISC campaign. An R-BS+ base station (BPV
    206, 1,446), RIS Lunas Duo, was bought beside the R-K10R RIS Shrike
    and the save's prestige set to 500. With no mission named, the next
    move offered Starbase Construction from the imported script, with
    ACCEPT and no FORFEIT; the ISC's I-BTSF+ brought it on the same way.
    So the base station is what the matcher's first step looks for
    *(inferred)*. The fleet moved more slowly with it: the MOVEMENT bar
    took some 1,500 frames to fill.
  - Its ACCEPT didn't throw with the two ships. The battle: Shrike and
    Lunas Duo at (-200, 0); five Gorns coming from about (-930, 1040),
    GCS Sauricon, Serpenticon, Gorrion, Tusk and Steel Jaws; on our
    side Onus, Bastaga and Premo, and the six unnamed parts at (75 to
    100, -275 to -325) *(confirmed)*.
  - The pilot flying Shrike at the nearest foe won each of three ways:
    capped at speed 12 (the battle ended at 39,180, mission time 11:48,
    Shrike at 0.72), at full speed (14:34) and held at speed 2 (15:26).
    "Astounding Victory", "Well done. This new starbase will go a long
    way towards preserving the security of our space", 100 prestige.
    Enemy losses were 772, all five; player fleet losses 206, Lunas
    Duo's BPV, each time; allied losses none *(confirmed)*. Whether the
    base station was destroyed or counted lost another way wasn't
    traced.

The rest of the generic missions were played as the Lyrans, after
White Wedding, each named in a copy of one save at 1,000:

- **The save:** the one after White Wedding, moved two hexes west.
  The first hex offered a Patrol with FORFEIT, and forfeiting it took
  the battleship: "In forfeiting, you have lost your most powerful ship
  and suffered a loss of prestige", 14,696 to 14,596 *(confirmed)*. The
  fleet was then the dreadnought Lightningclaw (an L-DNP+, trade-in
  value 2,170, repair cost 0) at a Lyran base. A grey base a hex away
  was hostile: moving there offered a Base Assault with ACCEPT alone.
  The save was made by hand at the base.
- **Offered as written:** `Met_10Patrol` and `Met_14Enigma`, both
  "Patrol", and `Met_3Ambushee`, "Scout", have the offer bit set
  ([scr.md](../formats/scr.md#how-a-story-mission-is-offered)). They
  were offered on the first move, (440, 305) from the base.
- **Offered once patched:** the other eight set the word to 0x60, in
  the same instruction (`c7 85 d4 00 00 00 60 00 00 00`), and Base and
  Ship Defense through esi (`c7 86`). Changed to 0x61 in a hard-linked
  copy of the import, seven were offered on the same move. Convoy
  Raid, Convoy Escort and Base Defense came under their own names,
  `Met_16ShipDefense` as "Shipyard Defense", `Met_1Scout` as "Scout",
  `Met_17Patrol` as "Patrol" and `Met_19Scan` as "Scan" *(confirmed)*.
  `Met_6Patrol` brought a Base Assault on that move. It brought a
  Patrol on the hex at (440, 215), whose one enemy is named "Default".
  That this Patrol is `Met_6Patrol`'s is *(inferred)*.
- **The pilot's attack:** `-attack` takes a ship's name. Given none,
  it took the next option as the name, so the speed cap or stand-off
  after it was lost. That way the battleship lost all three missions,
  and so did the dreadnought *(confirmed)*. Each battle below was
  fought from a snapshot at 19,400, the pilot from 19,450.
- **Patrol** (`Met_10Patrol`): won *(confirmed)*.
  - The battle: Lightningclaw at (-500, 200) against one Mirak ship,
    Ancient Kings, at (387, -248). The briefing says "If you are
    heavily outnumbered you should disengage. Sometimes survival is its
    own reward."
  - Attacked by name: "Astounding Victory" at 5:46, 300 prestige,
    none lost. Capped at 12 it won the same way at 8:05. Held off at 12
    to 20 it was a "Victory", 150, at 7:20.
- **Enigma** (`Met_14Enigma`): won *(confirmed)*.
  - The battle: as Patrol's, with a third ship, "Unknown", at
    (-100, 100) in its own team ("Enigma Team").
  - Ancient Kings and Unknown attacked in either order: Unknown was
    gone by 22,192, and the battle ended at 6:39 or 7:33. "Astounding
    Victory", 300 prestige, none lost.
- **Scout** (`Met_1Scout`, patched): won *(confirmed)*.
  - The briefing: "Your sole assignment is to scan as many units as you
    can, then disengage from the area. Use your deep scanners at a range
    less than 10".
  - The battle: Lightningclaw at (-1,100, 0), Ancient Kings at
    (-418, -417).
  - The deep scanners on (I, at 19,500) and the pilot's hail of Ancient
    Kings (`-reach 8`) passed it at 6 by 21,804. By 22,000 the Science
    Officer said: "We have complete scan of target", then "we have all
    the required data. We may disengage now".
  - Flown off the map from there, by `-via -3500 0` or `-via 3500
    -400` with the hail: "Astounding Victory! Congratulations, you did
    quite well today", 300 prestige, none lost, at 5:12 and 7:50.
  - Fighting on, or flying straight on at full speed (S forty times),
    the ship was lost.
- **Patrol** (`Met_17Patrol`, patched): won *(confirmed)*.
  - The battle: as `Met_10Patrol`'s, against Judgment.
  - Capped at 12: "Astounding Victory", 300, at 5:18. Held off at 12
    to 20: the same at 6:00. Attacked at full speed, the ship was at
    0.03 by 39,205 and the battle still on at 90,000.
- **Scan** (`Met_19Scan`, patched): won *(confirmed)*.
  - The briefing: "You are to scan the planet in this sector and then
    retreat. You may defend yourself if attacked. To complete the scan,
    get to within a distance of 10 and scan with your deep scanners."
  - The battle: Lightningclaw at (-700, 200), Ancient Kings at
    (398, -253), and Target Planet (radius 150) at (100, 800).
  - The scanners were on from 19,500 and Ancient Kings attacked first;
    it was gone by 27,886. With no enemy left, the pilot stopped
    steering, and the ship flew off the map at 34,255: a "Draw", 5
    prestige and 180 bonus, at 12:22 and 10:12.
  - From a snapshot at 28,000 the pilot hailed the planet (`-reach 20
    -hail-slow 30`). At range 19.7 the battle ended: "Victory", 20
    prestige and 180 bonus, at 10:13, none lost. With I pressed again at
    28,100 the scanners went off, and the ship circled the planet to
    90,000.
- **Convoy Escort** (`Met_12ConvoyEscort`, patched): won
  *(confirmed)*.
  - The battle: Lightningclaw among six ships of its own side at about
    (0 to 330, 100 to 300). Two Mirak, Hunt King and Python, came from
    (-581, -309) and (-431, -205).
  - Python then Hunt King attacked: "Astounding Victory" at 8:07, 300
    prestige: "You managed to get the convoy through without a single
    loss. This is an outstanding performance." One Burning Carrier was
    gone at 26,925, yet allied losses were 51.
- **Scout** (`Met_3Ambushee`): not won *(confirmed)*.
  - Lightningclaw at (0, 0) between Star Hunter (-454, 0, with
    fighters) and War Lust (682, -7).
  - Attacked in either order, capped at 12, or held off at 12 to 20:
    lost by 27,000 to 31,300, each time with one enemy at 0.87 or above.
    The stand-off left Star Hunter at 0.48.
  - Flying off by `-via` alone, the pilot fought as before: it flies
    to the place only on an approach or a hail.
- **Base Defense** (`Met_15BaseDefense`, patched): not won
  *(confirmed)*.
  - The battle: Lightningclaw at (400, 400) and Slaughterer, on our
    side, at (800, 800), against Wind Chime and Star Hunter.
  - Attacked, capped at 12 or held off: lost by 24,700 to 27,100: "the
    enemy got the best of the base. Live to fight another day", no
    prestige lost.
- **Shipyard Defense** (`Met_16ShipDefense`, patched): not won
  *(confirmed)*.
  - The battle: Lightningclaw at (200, 200), IKV Courageous and three
    Spacedocks on our side, against Deadlands and Sinew Bow.
  - Attacked, capped at 12 or held off: lost by 27,400 to 27,900, the
    enemy at 0.78 or above.
- **Convoy Raid** (`Met_11ConvoyRaid`, patched): not won *(confirmed)*.
  - The briefing: "Intercept and destroy as many freighters as you
    can, then disengage."
  - The battle: four cargo ships at about (20 to 220, 100 to 300), two
    armed ones, Suprise and Revelation, and Blood Cry at (376, 411).
    Lightningclaw was at (-700, -400).
  - The cargo ships ran east, past 1,500. Chasing them, and attacking
    the escorts first, with and without a stand-off: lost by 29,400 to
    36,800, "Devastating Defeat", 75 prestige lost.
- **Patrol** (the "Default" one): not won *(confirmed)*.
  - Attacked, and held off at 12 to 20: lost at 5:48 and 6:07, the
    enemy at 0.95 and 0.88.
- **With a second ship:** the five lost were played again with an L-BB
  battleship, Stang (BPV 371, 8,013), bought at the base. The shipyard's
  stock moved while it was open: the L-BB was row 8 at 16,500 and row 3
  (y 236) at 19,500, where it was clicked and bought. That left 6,583
  prestige. Lightningclaw stayed first in the fleet, so the pilot flew
  it and Stang fought alone. When Lightningclaw was lost, the pilot
  went on in Stang *(confirmed)*.
  - The battles grew with the fleet. Ambushee had four Mirak, two from
    each side (Sinew Bow and Wind Chime, Hero's Blood and Devourer).
    Convoy Raid had five cargo ships and two escorts (Death Howl and
    Star Hunter). Base Defense had four attackers, with two allies
    named "Default" beside Slaughterer. Shipyard Defense had four
    attackers and four IKV ships with the Spacedocks. The "Default"
    Patrol had Battle Roar and Bone Hammer.
  - **Ambushee: won.** The western pair attacked first, then the
    eastern: "Astounding Victory!" at 8:05, 600 bonus prestige.
    Lightningclaw was lost at 29,275; Stang finished the last at
    39,256.
  - **Shipyard Defense: won.** War Claw and Skin of Sea attacked first,
    then Hero's Blood and Deadlands: "Congratulations. You successfully
    defended the shipyard", 450 prestige, 6:20, both ships kept.
  - **The "Default" Patrol: won.** Held off at 12 to 20: "Astounding
    Victory", 300 prestige, 7:50, both ships kept. Attacked without the
    stand-off: "Victory", 150, 7:03, with Lightningclaw lost.
  - **Convoy Raid: a draw.** Escorts first, it was lost. Cargo ships
    first, in two orders, two of the five were destroyed before
    Lightningclaw was lost: "Draw", 75 prestige, "You managed to stop
    some of their shipment. Not enough, but it will have to do", at
    13:53 and 12:25.
- **Convoy Raid, won by boarding** *(confirmed)*. A fresh snapshot from
  the same save showed the same battle: five cargo ships, Death Howl and
  Star Hunter.
  - The script's grade (0x10003b00 in `Met_11ConvoyRaid.scr`) *(from the
    code)*:
    - It counts the freighters stopped, destroyed or captured. All of them
      is Astounding Victory, more than half is Victory, two is a Draw,
      one is Defeat and none is Devastating Defeat.
    - The counts sit in a record at 0x10052610. Its +0x24 counts the
      stopped freighters, +0x20 those that escaped and +0x18 all of
      them. The handlers at 0x10001e90 and 0x10001f30 add to +0x24
      when a freighter is destroyed or changes side.
    - While any player ship is still in the battle (+0x4), every freighter
      that hasn't escaped counts as stopped.
  - The cargo ships run east and leave by about frame 43,300 to 48,700.
    Fired on, Stang and Lightningclaw destroyed two at most in time.
    Leaving at once by (-3,500, -400) didn't end the battle.
  - Boarded (`-board` each, nearest first): Cargo VII, II and III were
    captured, and the other two left: "Victory", 150 prestige and 270
    bonus, at 18:14.
  - With `-unshield 3` as well, each cargo ship's facing shield brought
    down first: II and III were captured and VII, V and X destroyed, then
    both escorts: "Astounding Victory", "You managed to destroy all of
    the enemy freighters. Their line of supply has been cut. Well done."
    That gave 300 prestige and 180 bonus, at 14:22, with no ship lost.
  - Boarding the eastmost first lost them all, and capping the speed at
    20 gave a Draw.
  - **Base Defense: not won.** Attacked in two orders, capped at 12, and
    held off at 12 to 20: both ships were lost by 28,500 to 33,500, and
    the two "Default" allies by 25,800.
- **Base Defense, won with Lightningclaw alone beside the base**
  *(confirmed)*.
  - The script's grade for each side (0x10004030 in
    `Met_15BaseDefense.scr`) *(from the code)*:
    - The defenders win only when none of the attackers' ships is left
      in the battle and one of their own is.
    - The attackers win when the flag at +0x18 of 0x10051b70 is set and
      a ship of theirs is left. The handler at 0x100040e0 sets that flag
      for a ship of kind 1000.
  - Two ships drew four attackers, and the fights below all lost. The
    base was destroyed between 32,200 and 36,000 with three attackers
    left at 0.8 to 1.0 health. Only War Claw was destroyed, and only
    beside the base. The tries were:
    - escorting the base (`-escort Slaughterer`), at full speed, at
      speed 8, and with a stand-off of 6 to 12;
    - boarding the four attackers with `-unshield 3`;
    - fighting with the ESGs (`-esg 118 283 -esg 90 305`, the L-DN's
      places), from the start and from a snapshot of the escort at
      28,500, held back to 30,000 or 29,500, at full speed or at 8.
  - The escort keeps the ship at range 2 from the base, and the
    attackers came to the base by about 28,500 *(seen, not traced)*.
  - Twice, Lightningclaw lost with the ESGs managed, the emulator
    stopped on an access violation at 0x00496911, touching 0xf81ffea9
    *(seen, not traced)*.
  - Lightningclaw alone (the save from the first round) drew two, Wind
    Chime and Star Hunter. Escorting the base till a snapshot at
    26,000, then attacking with the ESGs:
    - Wind Chime first: Wind Chime destroyed at 27,863, Star Hunter at
      32,669. "Congratulations. You successfully defended the base",
      150 prestige, 7:50, none of ours lost.
    - Held back to 27,000, then Star Hunter first at speed 8: Wind Chime
      was destroyed at 31,469 and Star Hunter at 35,349, won the same way
      at 9:18.
    - Star Hunter first at once: at full speed the base fell with both
      attackers left, Star Hunter untouched. At speed 8 Wind Chime was
      destroyed at 27,853, but Star Hunter was at 0.74 when the base
      fell.

The bonus Conquest campaigns *(confirmed)*. The install has eight more
campaign lists, `Assets/Scripts/Campaigns/ConquestBonus/Conquest <empire>
.mct` (the space before `.mct` is in the names), one an empire, each "the
full campaign. The winner is the last Empire left standing on the map".
They name the 20 generic missions and no story, and `conquest.mvm` as
the map in every era. They aren't on the New Campaign list as
installed: the folder's `PlayBonus.bat` moves the normal lists aside
(into `ConquestBonus/HoldNormal`), moves the Conquest ones into
`Campaigns`, and swaps `MetaAssets/ServerProfiles/Singleplayer/MetaMap.gf`
for `MetaMap.war`, whose starting tensions put every empire at war with
the others (750 each way, against the normal file's table of
alliances). `PlayNormal.bat` undoes it, and the batch file warns
against loading one mode's saves in the other.

- The same moves made in a hard-linked copy of the install (`cp -al`,
  so the original's directory entries stay as they were), the New
  Campaign list showed the eight, Conquest Fed to Conquest Romulan.
- Conquest Fed begun at CAPTAIN in the middle era: the frigate USS
  Lexington, 50 prestige, stardate 2273.3, Klingon space to the west.
- A move west, to (290, 330), offered a Patrol, with ACCEPT but no
  FORFEIT. Its battle: Lexington, an allied USS Hampton, and the
  hostile Free Spirit. The pilot sent at it won at 4:35, "Astounding
  Victory", 300 prestige, nothing lost.
- After it the NEWS page showed the war going on without the player:
  "The Lyran Star Empire has lost control of sector (0,3) due to the
  successful attack by the Orion Pirate Cartels", sectors attacked by
  the Gorn, the Mirak and the Orions, and the empires ranked by
  economic points, the Federation first with 275.
- Played on, with a snapshot on the map before each choice:
  - Only a hex next to the player's can be moved to; a click two away
    does nothing. Moving into Klingon space offered two missions at
    once, a Base Assault and a Patrol, each with FORFEIT. After that the
    map refused any other move ("You are unable to move. You have
    missions that must either be played or forfeited") until one was
    played.
  - SHIPYARD and SUPPLY are greyed out away from a friendly base. At
    the base two hexes north-west, the shipyard sold F-DDs from 507
    prestige up to an F-SB at 9,849. Its stock was different each time
    it was opened from the same snapshot. With the prestige raised to
    8,000 in the save, an F-BB, USS Vega, was bought (7,387). The
    frigate was traded in for 172, which made Vega the flagship.
  - The frigate alone lost a Patrol to IKV Fencer ("Devastating
    Defeat", −75). Vega won one against IKV Two Fingers ("Astounding
    Victory", 300), but lost a Base Assault: three warships (IKV
    Doomslayer, Darkslayer and Savage) guarded the base, and Vega was
    destroyed ("Unfortunately, you were unsuccessful in your attempt to
    destroy the base", no prestige lost).
  - Each time the flagship was lost, the player was back on the map at
    the home base with a new ship of another class: after Vega the
    dreadnought USS Cochrane (an F-DNH, trade-in value 2,041). Cochrane
    won a Patrol against IKV Dragonslayer (300). It was then destroyed
    in a Convoy Raid against IKV Dreadslayer and five armed freighters
    (−75), and the heavy battle cruiser USS Hong Kong replaced it.
    Whether the class is chosen by rank, by prestige or at random
    wasn't traced.
  - Left idle on the map for 400,000 frames, the stardate went from
    2284.3 to 2360.3, about 9.6 every 50,000 frames. Nothing failed.
    The NEWS page went on reporting sectors attacked, taken and lost
    between the empires and the Orions, along with ambassadors killed,
    plagues and anomalies found. The empires' economic ranks moved
    only a little: the Federation fell from 275 to 205 and the Gorn
    rose to first with 205 to 210. Every empire still held 135 or
    more, so none was close to leaving the map.
- Not yet seen: what the game does when an empire is gone from the map.
  At the rate seen, that is far more play than a headless run gives.

Lyran vs Mirak (eleventh on the New Campaign list, at (146, 346)) put
the ESG in the player's hands for the first time. Every Lyran ship in
`shiplist.txt` carries one, the frigate included. The campaign began in
the middle era with the frigate Call of the Wild (an L-FF: two
disruptors, an ESG and two Ph-2s) and 50 prestige.

- The first moves offered generic missions: Convoy Escort, Monster,
  Shipyard Defense, Patrol. Which ones were offered differed between
  runs from the same save.
- Shipyard Defense, against the Mirak Growler, was lost ("the enemy
  got the best of the shipyard"), with no prestige gained. It was won
  later with the pilot firing the ESG itself (below).
- A Patrol against the Mirak Faux was won with the pilot as it is:
  "Astounding Victory", 300 prestige, nothing lost.
- **The ESG** *(confirmed)*. Its mount charges in the same fields as a
  torpedo's: it holds up to 5 (+0x3c), which its shot takes (+0x38).
  The pilot's Z, which fires everything, also fires it at any range:
  in the Patrol it emptied five times, the first with the target at
  range 67. It then filled again in about 2,000 frames.
  - Clicking the ESG's mount in the weapons display (at (60, 291) on
    the frigate) brings up its panel. The panel has an OFFLINE switch,
    the capacitor, and RADIUS buttons 0 to 3 at (93, 455), (118, 455),
    (145, 455) and (170, 455). Within 100 frames of a click the panel
    goes back to MULTIPLE by itself, but the radius stays set.
  - The default radius is 1. Fought from the same snapshot at radius
    1, the Patrol was won again. The one discharge at range 1 was
    followed by the target falling from 0.59 to 0.36 within 300 frames.
    The disruptors and phasers were firing too, so how much of that was
    the ESG wasn't told apart. Discharges with the target at range 2 or
    more left its health as it was.
  - At radius 3 a faint sphere showed round the player's own ship
    while the target was at range 6 to 7, well outside it. That fight
    stalled: from frame 37,128 the ESG and the phasers stayed empty, the
    ship held at speed 4, and the target was back to full health after
    150,000 frames. The ship had also been hit hard (health 0.89 to
    0.36), so whether the power was lost to the ESG or to the damage
    wasn't traced. The fight was stopped there.
- The pilot's status line now ends with each ESG's charge and radius,
  and "offline" when it is (`ESG 5.0/5.0 radius 1 offline`), read
  from the mount.
- **The pilot's ESG** (`-esg 60 291`), fought from the Patrol's
  snapshot at 30,800.
  - Taking it offline by the panel worked once it was done after red
    alert *(confirmed)*. Before red alert, the ESG was online again
    after it. Offline, it was left at 5.0 through the pilot's Z volleys
    down to range 4. Its OFFLINE switch took no click 3 frames after
    the mount's, nor one followed by 1 in the next frame; it took one
    after 30 frames of pointing.
  - Clicking the mount left the ESG the only weapon selected *(confirmed)*:
    in the first managed run the phasers fired five times, the
    disruptors never, and neither ship was hurt in 60,000 frames.
    Saving all five as group 1 (Ctrl+1) and pressing 1 after each
    change kept them all firing. Pressing 1 left the ESG offline.
  - How the sphere hurts *(seen, not traced)*. Each shot makes a
    `tEntity_ESG` object, gone up to 1,500 frames later. Of nine
    fired from radius 1, six (at a target 0.8 to 2.5 away) were gone
    400 to 1,000 frames after, with 256 off a shield of the target
    within 10 frames. Three, fired with the target at 0.2 to 0.5, lasted
    their 1,500 frames and took nothing. So the pilot fires it with an
    enemy between 0.75 and 2.5, which still missed twice (at 1.5 and
    1.8) when the target kept its distance.
  - Enemy drones count. The Faux's are `tEntity_DriftingSeeker`s that
    read relation 6. In the last run the ESG fired once with the Faux
    at 4.6 for one in the band, and a drone was gone 11 frames after
    that sphere. Each drone lasted about 160 frames all the same, so the
    sphere can't be credited with it.
  - Won all three times: an Astounding Victory, 300 prestige, nothing
    lost.

    | Run | ESG shots | Ended at frame | Mission time |
    |-----|-----------|----------------|--------------|
    | Z fires it at any range (the panel's clicks not yet taking) | 9 | 55,980 | 13:44 |
    | Managed, enemy ships only | 3 | 45,840 | 8:44 |
    | Managed, drones too | 4 | 49,620 | 10:36 |

    Battles from one snapshot differ, so one run each doesn't show
    which is better.
- **Shipyard Defense won with `-esg`** *(confirmed)*. A new campaign
  replayed with the first run's clicks was offered the same mission, and
  it was snapshotted at the battle's start (18,300). The player's
  frigate and the allied IKV Annihilation and three Spacedocks
  (relation 2) faced the Growler (relation 6) alone.
  - Without `-esg` the fight went exactly as the first time, ending at
    26,880 (5:14) as "the enemy got the best of the shipyard". The
    Growler's phasers took the frigate from 0.84 to 0.31 between
    24,500 and 25,546. The frigate was destroyed at 26,867, with the
    Spacedocks untouched. Its ESG had gone off with Z at ranges 31, 7
    and 5.
  - With `-esg` it was won: "Congratulations. You successfully
    defended the shipyard", 8:33, 450 prestige, nothing lost, the
    Growler destroyed at 33,900. The ESG fired five times, each with
    the Growler 2.2 to 3.0 away and its drones in the band. The two
    drones out at 20,479 were gone 21 and 40 frames after the first
    sphere. The frigate ended at 0.67.
- **Desecration** (`Uni_1Desecration`, named at 1,000) as the Lyrans:
  not won. For the Lyrans the Mirak are enemies (relation 6) from the
  start, as the briefing says ("You can expect the Mirak to attack you
  on sight"), not neutral as for the Hydrans. The Mirak side is sized
  to the player's: Packmaster alone against the frigate, Prey Finder
  against an L-DN, and Prey Finder, Fiend and Ogre against three ships
  *(seen, not traced)*. The script's lines also say "We still need to
  scan the rest of the asteroids", so all four are wanted *(from the
  code)*.

  | Ships (prestige set to 30,000 for the yard) | Flown | Outcome |
  | --- | --- | --- |
  | L-FF Call of the Wild | `-esg 60 291` | Destroyed at 23,129, 4,000 frames in; Packmaster's shields hit twice, its hull untouched |
  | L-DN Whitefire, the frigate traded in | `-esg 118 283 -esg 90 305` | Destroyed at 27,154; Prey Finder at 0.98 |
  | L-DN, L-CAP Lightningclaw, L-CC+ Raker | Asteroids 4, 2, 1 and 3 hailed from 8.5, the wingmen fighting | All three destroyed in 3:41, 583 lost, 86 damage done and the Mirak's shields 100% efficient; reached Asteroid 1 |
  | The same | `-standoff 10 12` and both ESGs | All three destroyed by 40,572; 89 hits on the Mirak ships, their hulls at 0.97 to 0.99 |

  The Mirak's shields took the hits and came back: Prey Finder's front
  shield went from 2,816 to 1,597 over the last fight, while its hull
  stayed above 0.99. Most of the damage done to the player came from
  drones (39 seekers launched) *(seen, not traced)*.

  From one battle snapshot (the frigate against Alpha, the pilot from
  21,100) the drones were looked at more closely *(confirmed)*:

  | Flown | Frigate destroyed | Alpha |
  | --- | --- | --- |
  | `-esg 60 291` as it was | 25,279 | Shields hit 4 times, the hull untouched |
  | The same, V (MaxPointDefense) pressed at 21,150 | 25,332 | Shields hit twice |
  | Space (nearest seeking weapon) and Z by hand as the first drones came | Hit at 23,762 as before | Not looked at |
  | The ESG online with a drone within 6 beyond its edge | 27,094 | Shields hit 3 times |
  | Online with a drone or ship within 12, out of group 1 | 27,311 | The hull hit once, 1.00 to 0.91 |

  Drones come out some 4 away and strike about 150 frames later; three
  or four at once took 0.29 and 0.18 of the frigate's health at 25,257
  and 25,273. Its phasers went on them, their capacitor dropping each
  time drones vanished, so its two disruptors were all that reached
  Alpha, and they fired once each, as Alpha circled at speed 25 to 29
  off the bow. The skill level would change little: Economy.gf's
  CaptainDiff is 0.85 against Commodore's 1.0, the factor the mission's
  BPV is multiplied by (0x558955 to 0x55898a reads one of three, at
  +0x15c to +0x164) *(from the code)*. The loss gave a
  new heavy cruiser (Ferocious), the rank of Lieutenant, and -75
  prestige; the story goes on from it, to Dilithium Dance, as it did
  for the Hydrans.
- **Desecration as the Lyrans, played for the scans** (the frigate
  alone, from the campaign's first save, the mission taken after a move
  one hex north):
  - The script's win *(from the code)*:
    - The artifact is always in Asteroid 3. Fired on once it's
      scanned, the asteroid plays line 0x20 and sets the object free
      (0x100021eb to 0x10002213 in `Uni_1Desecration.scr`).
    - Beaming it aboard (event 0xd, 0x10003610) sets the flag at
      +0x104d0.
    - Each scan within 7 counts once at +0x104c4. With four counted and
      the flag set, line 0x22 plays and the battle ends with 8
      (0x10002927 to 0x10002955).
    - So the Mirak needn't be fought: all four asteroids scanned and
      the object beamed in win it, as the Hydrans did.
  - The battle: the frigate at (-600, 100), Packmaster at (175, 114),
    the asteroids at (100, 600), (-100, 600), (0, 800) and (-100, 300),
    and six Mirak Coffins *(confirmed)*.
  - Hailed nearest first (`-hail-within 8.5`, Asteroids 4, 2, 1, 3):
    - Asteroid 4 was scanned by 21,632, 2 by 22,993 and 1 by 24,153.
    - The frigate was lost at 24,875, 15.7 from Asteroid 3.
    - From a snapshot at 24,160, it reached 8.7 from Asteroid 3 at
      25,523 with 0.22 health and was lost the next frame. Three
      settings of `-hail-slow` (3, 6 and 10) gave the same frames
      *(confirmed)*.
  - Hailed 2, 3, 1, 4: lost at 22,162 at 0.98 health on the way from
    Asteroid 2 to 3, likely against an asteroid *(inferred)*.
  - The pilot doesn't manage the ESG while hailing: given `-esg 60 291`,
    it never fired and the frames were the same *(confirmed)*.
  - Tried with the pilot changed to manage the ESG while hailing:
    - All three runs (orders 4, 2, 1, 3 twice and 4, 1, 2, 3) were lost
      within a frame of 21,920, at 0.98 health, beside Asteroid 4
      *(confirmed)*. Asteroid 4 was scanned at 21,759, not at 21,632
      as before.
    - The debriefing gave 207 damage taken and none by the enemy
      *(confirmed)*. The cause wasn't found: holding the ESG near
      asteroids and steering round them while hailing gave the same
      frames.
    - So the change was taken out again.

  Not won: Packmaster's drones destroy the frigate about when its last
  scan comes due, before the object can be cut free and beamed in.
- **Reaching Dance as the Lyrans** *(confirmed)*. `Uni_2Dance` named in
  the save didn't change the first offer: Desecration again, as the
  story hadn't begun ([scr.md](../formats/scr.md#how-a-story-mission-is-offered)).
  FORFEIT took the strongest ship and 100 prestige, gave a light
  cruiser, and left the story unbegun: Desecration was offered again.
  Lost instead (the frigate alone), the story began; the first move
  after offered Convoy Escort and the next Shipyard Defense, then Dance
  on the third, as the chance in 1,000 allows. An L-NCA (Impaler) was
  bought at the planet hex before that move, and the frigate traded in
  from the fleet's second slot: a ship bought goes first in the list.
- **Dilithium Dance** (`Uni_2Dance`) as the Lyrans, first tried. The layout
  is the Hydrans' (the player at (-100, 700), the allies at x 300, the
  dilithium in boxes 1030 to 1033), but the Mirak ship, Doom Sight, is
  an enemy (relation 6) from the start. From the battle's start at
  53,300 *(confirmed)*:
  - Each box flown to by the pilot (`-hail-at '#1030' -reach 3
    -hail-slow 60`), held where its stop would end close (range 8 at
    speed 24, 6 at 20, 5 at 16) with A pressed thirty times, 6 frames
    apart: it stopped 0.5 to 0.6 from each. Targeted, the box was named
    "Dilithium"; N, BEAM IN (150, 435) and ENERGIZE (62, 380) took it
    aboard. Boxes 1030, 1033 and 1032 were aboard by 58,250, 62,850 and
    66,050.
  - Ally Ship #3, held from range 11 at speed 22.6, stopped 3.7 off.
    N, the BEAM OUT icon (50, 430) and ENERGIZE at 69,450: "they're
    making repairs and preparing to leave the system".
  - Doom Sight stayed at (700, -700) till at least 62,600, was moving
    by 65,900, and reached the Impaler at Ally Ship #3. On the way to
    #2 it took the Impaler from 0.99 to 0.55 by 72,988, and the speed
    down to 2.5. Fought by the pilot instead (`-attack "Doom Sight"`),
    the Impaler fell to 0.25 by 73,103 while Doom Sight went only from
    0.99 to 0.95.
  - With the ESG managed (`-esg 57 290`: the Impaler's one ESG
    icon, though the weapons list says "2X ESG"), from Ally Ship #3's
    supply at 70,350: Doom Sight was already 2.6 off, and the Impaler
    was destroyed at 73,309 on the way to #2 *(confirmed)*.
- **Dilithium Dance as the Lyrans, won** *(confirmed)*:
  - Doom Sight moves on a timer, not on the player coming near. With
    the Impaler left idle at box 1030 from 58,900, Doom Sight sat at
    (700, -700) till 66,000, set off near 66,500 and was at Ally Ship
    #3 (300, -100) by 72,000.
  - So two boxes and the two northern allies: boxes 1030 and 1033
    aboard by 62,850, as before. Then the pilot hailed Ally Ship #2
    (`-hail-at '#1026' -reach 3 -hail-slow 60 -esg 57 290`) from
    63,250, and passed it at speed 18. Targeted at 67,430 (range 5.7),
    with N, BEAM OUT (50, 430) and ENERGIZE (62, 380) 50 frames apart,
    #2 was supplied ("they're making repairs and preparing to leave
    the system").
  - Ally Ship #1 the same way from 67,900, passed at speed 26.5. The
    clicks 30 frames apart from 70,160 (range 5.6) didn't supply it:
    the pilot's T had changed the target. With the pilot held (`-hold
    70150 70400`) for them, it was, and moving north by 71,500.
  - Doom Sight destroyed Ally Ship #3 at 73,028. With the pilot
    escorting #1 (`-escort '#1025'`), the Impaler reached the north
    edge behind #1 and #2 at about y 4,600, and the battle ended at
    75,138: "Victory!" at 15:12, 225 prestige, "You saved two of the
    crippled ships", the Impaler undamaged.
- **The save after Dance** *(confirmed)*: the snapshots held it only in
  memory, and a restart of the machine lost them. The whole chain was
  replayed from the campaign save (the same offers, the same Impaler)
  and SAVED GAMES (712, 38) and SAVE (401, 455) clicked over "Auto
  Save" after DONE: 28,430 prestige, `Uni_3Tug` named at 400.
- **Tug of War** (`Uni_3Tug`, written at 1,000) as the Lyrans: won
  *(confirmed)*.
  - MISSIONS stayed dimmed after the first move from the loaded save,
    clicked 800 and 2,800 frames on; the second move, to the hex at
    (525, 305), offered Tug of War.
  - Against the Impaler alone, two guards: the Mirak Fiend near (-747,
    387) and the Gorn GCS Chromaticon near (-743, -701). The freighter
    (1027, relation 3) at (100, 100), the Impaler at (1,200, 1,200).
  - The Lyran tractor panel (J): ENGAGE at about (65, 390), HOLD and
    REPEL below it, BEAM STRENGTH 1 to 5 along y 455 on the left, and
    ROTATE's left, stop and right at about (131, 456), (155, 456) and
    (178, 456). The Mirak's ENGAGE, at (68, 392), falls on it, but not
    its ROTATE (y 432) *(seen, not traced)*.
  - Flown with the Mirak's panel (`-pilot 21300 -esg 57 290 -mirak
    -capture "Tiburon Freighter"`), the freighter was held at 29,552
    and towed south-west, off the map near (-1,449, -1,449) at 45,172:
    "Victory!" at 12:46, 225 prestige, none lost; "it would have been
    nice if you had scanned the ship or got a copy of its logs".
  - Saved by hand after DONE: 28,655 prestige, `Uni_4Playtime` named
    at 400.
- **Playtime** (`Uni_4Playtime`, written at 1,000) as the Lyrans: won
  *(confirmed)*. Offered on the second move, as Tug of War was. The
  layout is the Hydrans', but the planet is object 1027 (relation 4, at
  (100, 200), radius 70), the Asteroid 1028 at (-300, -100).
  - The pilot's hail (`-hail '#1027' -reach 10.5`) slowed from about
    range 88, its own reach plus 130 less its reach for the moon, and
    crawled at speed 3: still 33 out at 43,000. With `-hail-slow 30` it
    ran in at speed 30 and was at 10.4 by 33,860.
  - The pilot held from 33,900; N at 33,950, BEAM OUT (50, 430) at
    34,100 and ENERGIZE (62, 380) at 34,150 sent the survey team:
    "Victory!" at 7:19, 225 prestige, none lost. The debriefing said
    the asteroids had been worth a closer look.
  - Saved by hand after DONE: 28,880 prestige, `Uni_5AFunny1` named at
    400.
- **What's So Funny, Part I** (`Uni_5AFunny1`, written at 1,000) as
  the Lyrans: won with a frigate bought for it *(confirmed)*. The
  first move offered it, to (450, 260) or to the station hex below.
  - With the Impaler the escort was the Mirak Fiend and Horn Trophy,
    near (-300, -610); the Basestation (relation 2) at (-300, 600), the
    planet 1028 (radius 150) at (0, 700), the Impaler at (-700, 1,100).
  - Fought from the start (`-attack` both), the Impaler was down to
    0.1 by 27,576 and lost, having scored little on either.
  - Hailed and held near the planet, scanned (I), the ambassador beamed
    up from about 17 of its middle: "The ambassador is aboard", "We
    should deal with the Mirak forces quickly before they destroy the
    base". The pilot kept on toward the planet after its hold, and the
    Impaler ran into it at 15.5.
  - A Lyran station hex, the one at (297, 280), has an open SHIPYARD.
    Its list scrolls by clicks on its lowest row (175, 410); it holds
    the L-FF (BPV 63, 306 prestige) and an L-FSML (BPV 23, 124) among
    others. The L-NCA Impaler is BPV 146 by shiplist.txt.
  - The L-FF Starclaw bought and the Impaler traded in (TRADE IN at
    (180, 248)), the escort was the Alpha and the Crushing Blow, as
    the Mirak's escort was seen to grow with the fleet.
  - Without the scan, BEAM IN stayed empty. From 24.5 of the middle,
    ENERGIZE did nothing for 1,500 frames. The frigate stops sooner
    than the Impaler, so it was held only once the pilot had brought
    it to 17 (`-reach 17 -hail-slow 10`, 26,887): with `-key 23400 I`,
    A ten times from 26,895, the planet targeted at 27,000, N at
    27,050, BEAM IN (145, 427) at 27,300 and ENERGIZE (62, 380) at
    27,340, the ambassador was aboard by 27,400.
  - From there, left parked, the base was destroyed at 38,228, which
    lost the mission. Given back to the pilot to attack, or capped at
    speed 0, the frigate ran into the planet within 400 frames.
  - Given back to the pilot to orbit the planet (`-pilot 27600 -orbit
    '#1028'`), it fired from there with the base: the Crushing Blow
    destroyed at 34,155, the Alpha at 36,503, "Astounding Victory!" at
    7:28, 300 prestige, the Starclaw undamaged; "Now proceed to Phase
    II of the mission".
  - Saved by hand after DONE: 29,703 prestige, `Uni_5BFunny2` named at
    400.
- **What's So Funny, Part II** (`Uni_5BFunny2`, written at 1,000) as
  the Lyrans, with the Starclaw: won *(confirmed)*. Offered on the first
  move, to (450, 260).
  - The planets are numbered one lower than with the Hydrans' fleet:
    the Lyran delegation's 1025 at (300, 1,200) (radius 80), 1026 to
    1028 the others (relation 4), the player's own 1029 at (-200, 100).
    The Starclaw starts at (-1,000, 1,000).
  - The pilot's hail (`-pilot 19300 -hail '#1025' -reach 15 -hail-slow
    30`) ran in at speed 31, slowed to 3 from about 34, and was at 15 at
    30,708, where it clicked the communications icon.
  - Held from 30,900 with A ten times, N at 31,000, BEAM OUT (50, 427)
    at 31,200 and ENERGIZE (62, 380) at 31,250: "Mission complete." by
    31,300, "Astounding Victory!" at 6:44, 300 prestige, none lost;
    "The diplomatic conference seems to be going well".
  - Saved by hand after DONE: 30,003 prestige, `Uni_6Wheel` named at
    400.
- **The Wheel of Pain** (`Uni_6Wheel`, written at 1,000) as the
  Lyrans: won with a battleship and a light cruiser bought for it
  *(confirmed)*. Offered on the first move, to (450, 260).
  - The Lyran communications are the First Officer's panel, the icon
    at (165, 113) on the strip, not the Federation's (183, 114), which
    falls between two Lyran icons and changes nothing. With a target,
    the panel's HAIL is at about (85, 213); an offer's YES at (85, 188)
    and NO below it. So the panel was opened at the start and the
    pilot's hails left to click HAIL there. The strip's other icons:
    helm (178, 17), engineering (178, 40), science (165, 55), security
    (182, 70), weapons (180, 90), shuttles (180, 128), the 2D map (178,
    152), the fleet (163, 165), power (180, 178) and the view (176,
    203) *(seen, not traced)*.
  - With the Starclaw alone, the Mirak was the Growler. Scanned (I),
    the freighter hailed from 15 and the Growler from 60, YES made it
    Allied: "We'll need to take control of the planet before they can".
    The Growler destroyed the freighter by 26,989, and three Cult Ships
    came. They destroyed the Growler by 37,198 and the Starclaw by
    44,254.
  - At the station hex (297, 280) the yard had an L-BB (BPV 371, 30
    marines, 8,013), bought as the Rage from its row at (175, 341), and
    the Starclaw traded in (196, 248). The list moved under the next
    click, which bought an L-CWP light cruiser, the Pouncer (1,304),
    in place of the L-CAP aimed at: 20,839 prestige left.
  - With that fleet the Mirak were the Frenzy and the Crushing Blow,
    near (-870, 270). The freighter hailed from 25,172 to 25,292 and
    the Frenzy from 25,360 to 25,480; held from 25,490 with A ten times,
    YES at 25,600: both Allied.
  - Left still to 45,000: by then the freighter and the Cult Ships were
    gone, the allies near (250, 800), the fleet unhurt.
  - The helm following the planet (`-follow 45100 '#1029'`) left the
    speed at 0; with S eight times from 45,200 it closed at about 6.4
    of range a thousand frames. Held from 72,250 with A fifteen times,
    the Rage stopped at 17.1 of the planet's middle (0.61 on the HUD).
    From 72,000 it stopped at 18.8; from 72,400 both ships ran into the
    planet.
  - The security panel (182, 70) showed 30 marines; its CAPTURE (40,
    40) showed the planet held 20 to 0, with ALL MARINES at (88, 217).
    Sent at once, the marines left it at 19 to 3, then 18 to 0.
  - The planet targeted and Z pressed every 150 frames from 74,700 to
    82,000, the gauge was 2 to 0 at 82,600. ALL MARINES then:
    "Astounding Victory!" at 30:17, 300 prestige, none lost; "If the
    Wheel Cult had succeeded in their plans, there's no telling what
    damage they might have inflicted on the galaxy".
  - Saved by hand after DONE: 21,139 prestige, `Uni_7Gates` named at
    400.
- **The Gates of Hell** (`Uni_7Gates`, written at 1,000) as the
  Lyrans, with the Rage and the Pouncer: won *(confirmed)*. Offered on
  the first move, to (450, 260).
  - The fleet starts at (-700, 100) and Lu-Ese is 1034 at (700, 100)
    (radius 150, relation 2). Four Mirak (Frenzy, Prey Horn, Doom
    Sight, Horn Trophy) and four Romulans (RIS Romii ex Triumphus,
    Superare, Camulod, Avis), all relation 5, start at the map's
    middle.
  - The pilot's hail (`-pilot 19300 -hail '#1034' -reach 19.5
    -hail-slow 20`), with the scan (I) on at 19,400 and the First
    Officer's panel opened at 19,450, ran through the middle and lost
    only 3% of the Rage's health. It was at 19.4 by 25,835, still at
    speed 9.
  - Held from 25,840 with A fifteen times, the Rage stopped at 17.3.
    N at 26,300, BEAM OUT (50, 427) and ENERGIZE (62, 380) at 26,500
    and 26,540: "The landing party has arrived on the planet". BEAM IN
    (150, 435) and ENERGIZE at 32,900 and 33,100 brought them back:
    "the only way to escape this system is to 'embrace peace at all
    costs'".
  - At 33,550 Doom Sight was 18.8 away. Targeted, the First Officer's
    panel offered HAIL (85, 188) and WE SURRENDER (85, 213). WE
    SURRENDER at 33,800: "We surrender.", "Enemy Captain: Surrender?
    I...", the warp field pulling the Rage out; "Astounding Victory!"
    at 7:43, 300 prestige, none lost.
  - Saved by hand after DONE: 21,439 prestige, `Uni_8Massacre` named
    at 400.
- **Massacre** (`Uni_8Massacre`, written at 1,000) as the Lyrans: won
  with a Q-ship *(confirmed)*. As with the Hydrans, the Mirak's escort
  grows with the fleet. The script wins at once only if the first two
  Mirak are gone before more come.
  - With the Rage and the Pouncer traded for the L-FF Thunderfang (BPV
    63), the escort was Death Howl and Stiletto. The station was
    destroyed, or captured by the Mirak, whether the pilot fought,
    attacked either one first, or held off. Lost.
  - The yard's list changes every few thousand frames. Small freighters
    were offered only at times: an L-FQS by 32,900 and an L-FSPh by
    70,400, an L-FSDs and an L-FLRG later. The second Lyran station
    on the map, at (297, 450), had the same list *(seen, not traced)*.
  - With the L-FSPh Stang (BPV 33) the escort was Foil and Cargo XIV,
    as the Hydrans' Foil and Cargo IV. Untouched, the station's
    fighters destroyed both, but the Cargo XIV went after the
    Evacuation Transport was launched: "Forfeit", 0 prestige, at 10:06.
    Each time the transport got away with the station captured, it was
    "Devastating Defeat": "the evacuation transport got away with some
    key personnel and materials. Unfortunately, the station didn't make
    it." The Stang's phasers barely hurt the Cargo XIV, which took no
    hull damage until Foil was gone.
  - The battle runs to a clock: two more Mirak at (700, -500) some
    9,200 frames after the start, three Lyran ships at (0, -900) some
    10,400, and the transport at the station some 11,500 to 12,600.
    Each came a few hundred frames earlier or later from run to run.
    The station's health didn't matter (0.96 to 0.99 when the
    transport came). The Mirak who came later count: the first two
    gone after them was no win *(seen, not traced)*.
  - The L-FQS Raker (BPV 51) drew Blade and Cargo XV. Its heavy weapon
    (weapon 17) fires about every 1,700 frames. The pilot started with
    the battle fired the first from 53.4, where it did nothing. Blade
    then went at 49,800, 97 frames after the Mirak reinforcements came.
  - The steps that won, from the save after The Gates of Hell:
    - MAP (53, 254) at 10,400, the station hex (297, 280) at 10,700,
      SHIPYARD at 13,500.
    - From 14,000, every 2,500 frames to 31,500: the list's down
      arrow (175, 410) ten times, 120 frames apart.
    - The L-FQS on the fourth row (175, 262) at 32,950 and BUY
      (362, 438) at 33,200.
    - SUPPLY at 33,600 and TRADE IN (196, 248) at 34,000 and 34,400,
      for the Rage and then the Pouncer.
    - MISSIONS at 34,800, ACCEPT (544, 203) at 35,200 and READY
      (598, 501) at 38,200. The battle had begun by 40,550.
  - The pilot from 43,500, with `-attack Blade -attack 'Cargo XV'`,
    fired the heavy weapon from 30.1 at 44,348, then from 2.0 at
    47,288. Blade was gone at 47,825 and the Cargo XV at 49,084.
    Started at 42,500, 43,000 or 44,000, the pilot didn't finish them
    in time.
  - "Astounding Victory!" at 4:59, 300 prestige, none lost: "You
    handled the situation so quickly that the station didn't even need
    to launch an evacuation transport."
  - Saved by hand after DONE: 25,938 prestige, `Uni_9Edge` named at
    400.
- **The Battle of Claw's Edge** (`Uni_9Edge`, written at 1,000) as the
  Lyrans: won, losing the dreadnought *(confirmed)*.
  - Where it was offered: from the save after Massacre the fleet was
    at (290, 305) on the map, the Lyran station's hex at (375, 285).
    With the Raker alone, moves to (375, 285), (290, 220) and
    (210, 350) offered nothing. The move to (450, 330), a hex with a
    white base, offered it. Why that hex isn't traced.
  - With an L-BTSPR in the fleet (named a Battle Station on the
    screens), no move offered anything, (450, 330) included. That
    fits the matcher trying Starbase Construction first with a base
    station in the fleet
    ([scr.md](../formats/scr.md#how-a-story-mission-is-offered))
    *(confirmed)*: with no base station, the same move offered it.
  - The steps that won:
    - MAP (53, 254) at 10,400, the station's hex (375, 285) at
      10,700, SHIPYARD at 13,500.
    - The L-DNP+ on the fourth row (175, 262) at 14,100, BUY
      (362, 438) at 14,300. The L-BB, then on the top row (175, 184),
      at 20,300, BUY at 20,450.
    - SUPPLY at 20,900 and TRADE IN (196, 248) at 21,300, for the
      Raker.
    - MAP at 22,500 and the hex (450, 330) at 23,000; MISSIONS at
      26,000, ACCEPT (544, 203) at 26,500, READY (598, 501) at 29,500.
      The battle had begun by 31,900.
  - The battle was laid out as for the Hydrans, but the five allies
    were Lyran (Master of the Wild, Hunter's Breath, Scalp Hunter,
    Sagacious, Hunter). The player's ships were the dreadnought
    Bloodspiller and the battleship Scimitar. Six Mirak were by the
    planet and four to the south, with the relay (1043) and Claw's
    Edge (1044, relation 5).
  - Four ways from the snapshot:
    - The pilot from the start: both ours lost by 46,317 and "Your
      forces were destroyed" at 7:55, -75.
    - No input: lost at 15:50, five Mirak left.
    - The pilot held to 42,000 (`-pilot 31950 -hold 31950 42000`):
      the allies met the four to the south first, all gone by
      44,292. All five allies and the Bloodspiller (at 61,271) were
      lost. The last Mirak, Ravager, went at 65,454. "Astounding
      Victory!" at 16:59, 300 prestige.
    - Held to 47,000 it won as well, at 22:09, also losing the
      Bloodspiller.
  - Saved by hand after DONE, from the hold to 42,000: 14,096
    prestige, the Scimitar alone, `Uni_10Search` named at 400.
- **In Search of...** (`Uni_10Search`, written at 1,000) as the Lyrans,
  with the Scimitar alone: won *(confirmed)*.
  - The fleet was at (365, 305) on the map. Moves to (450, 260),
    (450, 355) and (290, 350) offered it, (365, 400) nothing. Taken
    from (450, 260): MISSIONS at 13,500, ACCEPT (544, 203) at 14,000,
    READY (598, 501) at 17,000. The battle had begun by 19,400, laid
    out as for the Hydrans.
  - The Paladin of Thought turned hostile (relation 6) whether hailed
    or not. Hailed and then left for Planet #1 (`-hail-at 22200`), it
    destroyed the Scimitar: "Your forces were destroyed" at 6:54. Its
    shields stopped most of the Scimitar's fire, which did 102 damage.
    Attacked from the start, it destroyed the Scimitar as well.
  - Hailed and then attacked (`-key 19500 I -click 19550 165 113
    -pilot 19450 -hail 'Paladin of Thought' -attack 'Paladin of
    Thought'`), it was destroyed at 31,238, the Scimitar at 0.51.
  - From a snapshot at 31,400, the First Officer's panel opened again
    (165, 113) and the pilot's hail of Planet #1 from 19.5. It reached
    19.1 at 53,218, still at speed 3, the HUD naming it "U-Ianna
    Homeworld". A pressed ten times from 53,225, six frames apart,
    stopped it 2.27 out. N at 53,800, BEAM OUT (50, 427) at 54,000 and
    ENERGIZE (62, 380) at 54,040: "survey team away", "Mission
    complete", "Jackpot... We've found the U-Ianna homeworld!"
  - "Astounding Victory!" at 22:52, 300 prestige, none lost. As for
    the Hydrans, the debriefing told of a working Psionic Engine.
  - Saved by hand after DONE: 14,396 prestige, `Uni_11Wedding` named
    at 400.
- **White Wedding** (`Uni_11Wedding`, written at 1,000) as the Lyrans,
  with the Scimitar alone: won, the story's end *(confirmed)*.
  - The fleet was at (365, 260) on the map. All four moves tried,
    (450, 305), (365, 350), (290, 305) and (450, 215), offered it.
    Taken from (450, 305): MISSIONS at 13,500, ACCEPT (544, 203) at
    14,000, READY (598, 501) at 17,000. The battle had begun by 19,400,
    laid out as for the Hydrans. The five allies were Lyran
    (Thunderclaw, Powerclaw, Scalp Hunter, Shadow, Vulgar), with the
    flagship 1030 and the planetoid 1029. The Scimitar began at 0.55,
    unrepaired since Claw's Edge.
  - The pilot set to board (`-pilot 19450 -board "Mirak Admiral's
    Flagship" -unshield 8`) would have sent the marines at 26,703,
    from 1.7 out. Held from 26,100 (`-hold 26100 45000`, A thirty
    times six frames apart), the Scimitar beamed nothing and lived,
    at 0.27. Held from 26,300 or 26,500, it was lost about 32,000,
    and the mission with it. The allies destroyed the four escorts by
    35,501. The flagship was still Mirak at 36,000, worn to 0.17 by
    the allies. By 61,900 it was theirs (slot 4, relation 2).
  - From a snapshot at 62,000, the First Officer's panel opened
    (165, 113) and the pilot's hail of the planetoid (`-hail '#1029'
    -reach 19.5 -hail-slow 20`) reached 19.2 at 67,804. Held from
    67,806, A ten times from 67,810 stopped it.
  - N at 68,300, the figure under BEAM OUT (52, 430) at 68,500 and
    ENERGIZE (62, 380) at 68,540 and 68,700: "First Officer: The Mirak
    Admiral has been transported to the planet", then the ground
    team's lines.
  - "Astounding Victory!" at 33:57, 300 prestige, none of ours lost:
    "The Mirak are defeated! You've done well". The allies lost 792.
  - Saved by hand after DONE: 14,696 prestige. The save names no story
    mission after it (none, 0). The saved games screen then asked to
    "Hit spacebar to continue...".

A skirmish is played through DirectPlay, single-player too: starting
one, the game throws a `TLogicError` naming `fDirectPlayObject` each
time it finds no DirectPlay object, and goes on. As it starts it calls
`MoveFileA`, and writes `Auto1.rec` and `WeaponDamage.txt` in its
folder.

The game keeps its list of missions in `assets/scripts/scripts.lst`,
which it writes in that folder, so in the save folder's copy of it. A
search of the folder lists the install's and the save folder's together:
when it listed only the save folder's copy, the game found no missions
but the cache, nearly empty, and its multiplayer scenarios weren't
listed.

### Its multiplayer

Multiplayer, on the main menu, asks COM for DirectPlay itself
(`IDirectPlay4A`) and lists its connections (`EnumConnections`, at
0x6176fb), making a DirectPlay object for each to try it
(`InitializeConnection`); it numbers them its own way, TCP/IP 1, IPX 2,
modem 3, serial 4 (0x61d170). It then asks the modem connection which
modems there are (`GetPlayerAddress` and the lobby's `EnumAddress`, at
0x619890), and opens `COM1` to `COM4` (none there) for the serial one.
With all four connections, the Game Connections screen shows: Dynaverse
II and standard multiplayer through online services (flipside.com,
MPlayer), TCP/IP and IPX on a LAN, and an address book ("Local Area
Network").

HOST makes the TCP/IP connection's address (`CreateCompoundAddress`),
initializes it, and first clears any game it had: cancels what's to be
sent, reads what's waiting, destroys its player (0x2710, one it never
made, which DirectPlay refuses) and closes (0x6184f0). The Create
Multiplayer Game screen lists the eleven `Mul_` scenarios (Base Assault,
Battlefest, Free For All, Hockey...), the map types, the most players
(2 to 6), the BPV limit, the game's speed and the technology era.
ANNOUNCE GAME asks DirectPlay for its capabilities and looks for other
games (`EnumSessions`, asynchronous, at 0x617c88), then opens its own
(`Open` with `DPOPEN_CREATE`, at 0x617fa6) and makes its player
(`CreatePlayer`, with an event, at 0x6187f2), naming it by the machine
(Winsock's `gethostname`, to its first dot) and keeping its address
(`gethostbyname` of that name) in the player's data. Reluva answers
those two Winsock calls itself, with `GetComputerNameA`'s name and the
machine's own address, 127.0.0.1: the rest of Winsock the game imports
(25 functions, sockets among them) it hasn't called.

The Multiplayer Startup screen lists the players, each with its type,
empire, team and BPV, and a chat. A slot set to AI ("Plato") is a second
DirectPlay player of the host's own; the human player sends 24 bytes to
every player over and over, and the AI answers with 36. SELECT chooses a
ship (Choose Vessel), which is sent to the AI (`SendEx`, asynchronous).

START MULTIPLAYER GAME looks at each of the six slots (0x46586f): one in
use whose READY isn't ticked gets the `MultiError` table's eighth line,
"Please press READY button!!" (`strings.txt`). An AI player is readied
by the host, once it has a ship: the icon beside its BPV shows its
fleet (A.I. Fleet), whose SELECT chooses its ship; READY without one
says "Choose a ship first by clicking a Select button on the right."
With both players' ships chosen and both ready, START updates the
session (`SetSessionDesc`), destroys the AI's DirectPlay player, reads
its data from the message saying so (0x61db66), destroys its own and
closes the session (0x6184f0): played alone, with AI players only, the
game goes on without DirectPlay. The mission starts, Base Assault here:
the tactical view, the player's ship (a Federation police ship, the
*Benjamin H. Ford*) and the AI's in space, the mission's clock running.

Joining from another copy of Reluva, over TCP/IP: CONNECT on the Game
Connections screen (with "Local Area Network") opens Select Game, which
asks DirectPlay for sessions on each frame (`EnumSessions`,
asynchronous) and lists them: the game's name, scenario, most players
and speed ("Starfleet2", Base Assault, 5, 7). JOIN opens the session
(`Open` with `DPOPEN_JOIN` and `DPOPEN_RETURNSTATUS`, 0x81, at
0x617fa6) and makes the joining player as the host does, its name and
address from Winsock. Both copies' Multiplayer Startup screens then list
the two human players, each with its ping to the other (27 to 29). Each
chooses a ship and ticks READY, and the host's START starts the mission
in both: both in the tactical view, the joining player on the
defenders' side by a planet. Through the battle they send each other
messages (`SendEx`, 30 to 111 bytes, a few a second) for as long as
both run; when the joining copy stopped, the host was told its player
had gone, and its sends to it after were refused
(`DPERR_INVALIDPLAYER`, which it throws and catches). The game's other
Winsock functions weren't called: it plays through DirectPlay alone.

A game played to its end: Esc in a multiplayer mission shows FORFEIT
MISSION, EXIT TO MAIN MENU, EXIT TO WINDOWS and CANCEL, and doesn't
pause it (both copies' mission clocks ran on). The joining player's
FORFEIT MISSION sends a last message, destroys its player and closes
the session ("Closing Session. Please wait."), and its Mission
Debriefing says "Disconnect. You have disconnected early." In Free For
All ("until one (1) side is left standing") the host is then told
"Mission complete. Player Left: Player", destroys its own player,
closes the session and shows its debriefing: "Congratulations! You are
the winner!", the enemy fleet's losses 40 (the BPV of the ship that
left). In Base Assault the host is told "Defending ship has been
destroyed." and plays on, the starbase still standing; it goes on
sending to the player that left, each send refused and caught.

Between two machines on a network, as far as the network goes: the
two copies each in a Linux network namespace of its own (its own
network stack and address, 10.9.0.1 and 10.9.0.2, its own loopback), the
two joined by a virtual Ethernet link and nothing else. The joining copy
found the host's session by broadcast, the only way it could (its
question to this machine's own address reached only itself), joined
it, saw a ping of 31, and the Free For All game went as between copies
on one machine: started in both, the joining player forfeiting, the
host winning. Two physical machines haven't been tried.

A game won in battle: Free For All between two copies on one machine,
the joining copy idle, the host at red alert, half speed, the joining
player's ship targeted (the backquote) and followed (the keypad's *)
every 600 frames and fired on every 60. The host: "Congratulations! You
are the winner!", 89 damage scored, all of it internal, the enemy
fleet's losses 40 (the frigate's BPV); the joining copy: "Defeat! You
have lost this battle, but perhaps not the war.", its fleet's losses
40. Without following the target, at full speed, the host drew away
(to 75) and left the map, which counts as disengaging: its debriefing
said "Defeat!", the joining copy's "You are the winner!". The joining
copy has to find the session before it clicks it: Select Game asks on
the host's clock, not the game's, so on a busy machine the session came
too late for a click at frame 6,000, and the host started alone,
"winning" at 0:04; clicks from frame 9,000 found it.

The game opens its sessions with `DPSESSION_MIGRATEHOST`, keep-alives
and DirectPlay's own protocol (flags 0x2044), and its lobby names its
player (`SetPlayerName`) as it opens. Its chat goes as its own messages
(`Send`): a line typed in the joining copy's lobby ("hello") showed in
both, "Player : hello". The host forfeiting a battle, the joining copy
took the session over and won: "Congratulations! You are the winner!",
the enemy fleet's losses 40; before, the session was lost to it.

Online play, from Game Connections: Dynaverse II's LOG IN opens the
Dynaverse II Login (an account name and password, Flipside's logo) and
starts Winsock (`WSAStartup`), then looks for WON's directory servers by
name, as `MetaAssets/ServerProfiles/Multiplayer/WONServerSetup.gf`
lists them (`sfc2.west.won.net`, `sfc2.central.won.net` and
`sfc2.east.won.net`, port 15101), each twice (`inet_addr`, then
`gethostbyname`). The service closed long ago, and none is found: "Welcome
to Online Dynaverse II. Checking for a patch... Failed to locate the
directory servers. Please check your connection or talk to your system
administrator." A copy of that file in the save folder, the addresses
changed, points it at a server of one's own; what it sends one, and what
2.0.3.6 does, is in [online.md](online.md). Standard Multiplayer's LOG IN, MPlayer, starts
`rundll32.exe url.dll,FileProtocolHandler http://www.mplayer.com/`,
MPlayer's site in the browser, and ends the game, as MPlayer's own
program took over from there; Reluva starts nothing. LAN's IPX searches
for sessions through DirectPlay as TCP/IP does.

### Its mouse and keys

The game asks where the pointer is with `GetCursorPos` (and
`ScreenToClient`) twice each frame, and takes the buttons and keys from
the window's messages (`PeekMessageA`): keys through `TranslateMessage`,
whose `WM_CHAR` types into the CD key dialog. Up to its title screen it
doesn't create DirectInput, which it imports. Capitals need Shift and `-` its
own key, as on a US keyboard. A wrong key gets "ERROR! We're sorry, but
the CD Key you entered was incorrect. Please try again." The key the
owner's copy came with, typed, is taken: the dialog closes, and the
full title screen shows, the logos of Taldren, 14 East, Interplay and
Paramount under the game's own.

In a mission the keys are those `Assets/specs/bindings.ini` names (A
and S for speed, Y to select an enemy, R red alert, Z to fire, the
keypad for the helm: 5 a high-energy turn, + to turn back, and others),
taken from the window's messages as in the menus; the helm's and the
weapons' panels take clicks. Checked in a skirmish, headless and in
Reluva's window: speed set with S, the Klingon selected with Y, red
alert with R, the ship turned by the helm's turn arrow, phasers and
photons fired with Z and with the FIRE button (the hits on the Klingon
shown with their damage), and keypad 5's high-energy turn charging.
Running a Z press for the first time runs the game's code from 0x49b7f9
through 0x4cf62b *(seen, not traced)*. The keypad's +, -, * and / came
through only once Reluva mapped them to Windows' keys. Pause, which the
game binds to pausing, has no key in Reluva yet.

The game takes one press of a key a frame: S typed 20 times in 20
frames raised the speed to 7, while S every 25 frames took a heavy
cruiser to 24. Hot Keys' Weapons page lists Launch Fighters, Launch
General Shuttles and Launch Suicide Shuttles (Q) and Scatter Shuttles
(E); Launch Fighters has no key unless one is given, and the Systems
page binds the Shuttle Bay Panel to `,`.

Fighters launched, fought and came back, in a skirmish as the Hydrans
(an H-LC with three fighters) against one Mirak Z-DF+ at COMMODORE,
headless from a snapshot. `,` opens the Shuttlecraft panel: DOCKED
shows the bay's fighters and shuttles, ACTIVE those out. A fighter
leaves when its icon in DOCKED is chosen and then the pill under the
panel's name, Launch Selected Shuttle or Fighter (about 63,384); the
pill alone launches nothing. It goes with whichever of ATTACK, HARASS,
DEFEND or DEFEND ME is lit, DEFEND ME unless another was chosen, and
the survey lists it as a ship of its own, "Fighter", relation 1. Three
launched on ATTACK, with the pilot flying the H-LC, closed on the Mirak
beside it; one was lost by 2:10 of the mission's clock, and at 5:26 the
Mirak was destroyed: "You are the winner!", 256 damage scored (106 of
it internal), 1 taken, the losses 18 against 80. Run twice from the
snapshot with the same input, it ended on the same frame. RETURN
(Return to Mother Ship) is dimmed until a fighter in ACTIVE is chosen.
Chosen and sent back, it flew to the ship at about 0.065 a frame,
vanished from the survey within 9 of it, and later showed in DOCKED
again; the others, left on ATTACK, were lost.

The H-LC has no hellbores, so they were tried in a DG (Dragoon Cruiser:
4 hellbores, 6 phaser-2s, 2 phaser-Gs; its bay one fighter and three
shuttles), the third ship on Choose Vessel's right arrow (about 350,395)
from the RN the Hydrans start with, against the same Mirak. Below the
target's range, the battle lists each weapon with two numbers and one in
brackets: the damage it could do from there, which reads 0-0 while it
isn't armed *(inferred)*. The line is built at 0x4983f5 *(from the
code)*:
- For each kind of weapon, the least and most damage at the target's
  range bracket (methods +0x1b0 and +0x1b8 of the mount's class, the
  bracket from +0x1a0) are multiplied by the mounts counted ready, and
  printed with "%d-%d (%d)" (0x7bfd94).
- A mount is counted ready when its method +0x1fc gives 0.000001
  (0x7259c0) or less. That is what its next shot still needs, over what
  a full charge is: +0x38 less +0x3c over +0xd8 in the base class
  (0x4c6f40), with a fusion cannon's (0x4cc286) also waiting out a
  delay of its own.
- A mount is left out when the target is outside its arc (+0x1f0,
  0x4c6871, from the bearing) and +0x6c says no.
- Nothing in it reads the target's relation: 0-0 against a neutral is
  the same as against an enemy, weapons not ready or out of arc. With red alert and no other input, the
hellbores' icons filled as they armed; their line read "4X Hellbore
0-0 (0)" with the Mirak at 6.9, "0-26 (18)" at 5.1 and "3X Hellbore
0-40 (38)" at 1.7, one lost by then to the Mirak's fire. Z at 1.7 fired
them: the line fell to "0-20 (19)" and yellow bursts spread over the
Mirak's shield, the line back at 0-40 some 240 frames later. Their reach
is 41 ([ship-systems.md](ship-systems.md#the-weapons-reach)).

Left still, firing Z every 90 frames, the DG was destroyed at 3:00
("Defeat", 63 damage scored, 262 taken). Flown by the pilot at full
speed it lost twice, the Mirak hardly hurt: its hellbores never armed,
their charge rising to 2.5 of the 6 a shot takes and draining again.
Once the pilot kept to a quarter of the ship's speed while they charged
and held them to range 9, the DG won at 3:44, its hellbores fired from
range 5 in: "You are the winner!", 184 damage scored (101 internal),
214 taken, the losses 9 (its fighter) against 80
([battle.md](battle.md#the-pilot)).

It draws its own pointer, from `Assets/mouse/cursors.txt` and the `.cur`
files it names, over its frame each time it shows one: it keeps what's
under the pointer, then copies the pointer on with a blit keyed by the
source's colour key (`DDBLT_KEYSRC`, flags 0x1008000 at 0x6aa537). It
never sets a colour key on any surface. Where the blit fails it calls
0x6a5520 with the same arguments (at 0x6aa5ef), which draws the pointer
with its background left out *(inferred)*: with `sfc.ini`'s `[Mouse]
hwblit=0` it always does, and the pointer is drawn right. With
`hwblit=1`, as the install has it, a blit that copied the pointer
unkeyed showed its magenta background. On Windows the blit never
reaches a driver: DirectDraw itself refuses a blit keyed by a source
that has no key, with `DDERR_INVALIDPARAMS`, as Wine's account of it
has it ([directx.md](../../../../../common/x86/directx.md))
*(published)*. So the original drew its pointer by 0x6a5520 whatever
`hwblit` said, and Reluva fails the blit the same way.

## In Reluva

- **The engine** (`src/engines/sfc/sfc.cpp`): starting the game in the
  launcher runs the program on a thread of its own (`Player`,
  `src/engines/sfc/host/player.h`), shows each frame it shows in the
  window, scaled to fit, plays its sound through the mixer at the
  launcher's master volume, and passes on the mouse, where it is on the
  game's 800x600 screen, its buttons and wheel, and the keys. The
  window's own pointer is hidden, as the game draws its own. The window's
  title gives the frames the game shows a second, counted each second.
  Closing the window or Ctrl+F5 asks first, then stops the program.
- **`GameProcess`** (`src/engines/sfc/host/game_process.h`): a
  `Win32Process` with the install as `C:\SFC2\`, read-only; its threads on fibers
  (`useFibers`); the shared DirectDraw, Direct3D 7 and DirectInput
  stand-ins, the rest of Windows the game asks for among them (global
  memory, locales, INI files, menus, GDI's text:
  [windows.md](../../../../../common/x86/windows.md)), which the
  hosting spike first wrote in the engine. What
  the program writes in its folder goes to a save folder
  (`setSaveFolder`): its files are read there first, its folders in the
  install first (a search lists both); the install isn't written to.
  Winsock is the shared one ([winsock.md](../../../../../common/x86/winsock.md)),
  started as DirectPlay's TCP/IP provider starts it, on the network the
  engine gives it (the host tool's `-net`). Every function the program
  imports is stood in for (1.0's last 9, none called in any run: a
  message wait, named and placed file mappings, DIB sections,
  `RegDeleteKeyA`, a DirectDraw clipper and DirectSound, which reports no
  device, its sound being Miles'), and so are those 2.0.3.6 adds with
  `ImportExportTable.dll` and its crash handler (Winsock 2, the C
  runtime's low-level files, INI writes, temporary files, a debugger's
  memory reads), 60 more ([windows.md](../../../../../common/x86/windows.md),
  [winsock.md](../../../../../common/x86/winsock.md)). Its temporary
  folder is `C:\SFC2\TEMP\`, so in the save folder.
  `describeException` names an exception raised: for a C++ throw, the
  types thrown and the text in the object (a `tErrInfo`'s message).
- **What it needed of the shared layer** (`src/emulation/x86/`):
  semaphores (`CreateSemaphoreA`, `ReleaseSemaphore`, and waiting on
  them), Miles' sample functions
  ([miles.md](../../../../../common/x86/miles.md)), DirectPlay's lobby
  ([dplay.md](../../../../../common/x86/dplay.md)), a `GetFileType` for
  files opened through the path mapping, a window's longs and subclassing (`GetWindowLongA`, `SetWindowLongA`,
  `CallWindowProcA`), `TranslateMessage` typing capitals and
  punctuation with Shift as a US keyboard does, a keyed blit failing
  from a source with no colour key, Direct3D 6
  ([directx.md](../../../../../common/x86/directx.md)), structured
  exceptions dispatched, KERNEL32's UTF-16 file functions, a search for
  an exact name, `.` resolved in full paths, and volumes by their roots
  alone ([windows.md](../../../../../common/x86/windows.md)).
- **Commands:** `reluva-tool sfc host <game folder>` runs the program
  headless and reports what it looks for, the imports nothing stands in
  for, where it stopped, and how many instructions it ran; `-calls
  <address>` lists every call into a stand-in from that address on, with
  the interface each `QueryInterface` asks for and each call's first
  arguments; `-watch <address>` shows the registers, the stack and what
  its first arguments point to each time the program gets there;
  `-frame <out.png>` saves the last frame; `-save <folder>` is where its
  writes go (by default `reluva-sfc-host` in the system's temporary
  folder). Each exception raised is listed as it is, and the last again
  as the run ends, `-quiet` or not, an access violation with the address
  it touched: a fault the game's own handler catches ends the run with
  only its code. Input is given at
  the frames the program shows, a step a frame: `-type <frame> <text>`
  types (Shift held for capitals, `\n` for Enter), `-click <frame> <x>
  <y>` clicks with the left button, `-move <frame> <x> <y>` moves the
  pointer alone, `-shot <frame> <out.png>` saves that
  frame; `-sound <folder>` writes what each Miles sample played, one WAV
  a sample; `-writes <address>` shows each change to a word of memory
  and the instruction that made it; `-newcode <from> <to>` lists the
  program's code first run between two frames. `-watch` also shows what
  EAX points to, and text where a pointer has some; `-calls` shows the
  names `LoadLibraryA` and `GetProcAddress` are given, and the path each
  file or folder function is. `-trace <count>` lists the instructions
  last run where it stopped; `-modules` lists each module loaded, where
  and how big, as the run ends (a mission's DLL goes wherever there's
  room, so its addresses for `-watch` are found there). These, `-writes`, `-newcode` and `-profile`
  run the program an instruction at a time, without the decoded
  instructions kept or the JIT, about a fifth as fast; without them it
  runs as the launcher runs it.
  `reluva-tool sfc disasm <game folder or program> <start> <end>`
  disassembles the program, or another (a mission's DLL). `-key <frame>
  <name>` presses a key by name (`num5`, `numplus`, `left`, `f1`...), or
  keys joined by `+` together (`ctrl+3`), and `-down`/`-up <frame>
  <name>` hold one between frames (Shift around a click);
  `-fixed-clock` runs the program's clock by the instructions run (40,000
  a millisecond), its sleeps, and a millisecond each time every thread
  waits (without that, a tutorial waiting on the clock stood still for
  good), and the date and time of day it's told (`GetLocalTime` and the
  like) from 1 January 2001 moving on with that clock (the game seeds its
  random numbers from them: a campaign's ship names and missions came out
  different each run), so a run with the same input repeats
  frame for frame and input lands on the same screens. Its count starts
  where the last run with the same save folder stopped
  (`reluva-clock.txt` in the folder), as a machine's goes on from one run
  of a program to the next: started from 0 every run, a loaded campaign
  never started its next mission ([Questions
  answered](#questions-answered)). A new folder starts at 0.
  `-until <frame>` stops the run at that frame, and `-until debriefing`
  300 frames after a battle ends (the player's ship gone from the
  battle, looked for every 30 frames), when the debriefing is drawn for
  `-frame`; `-limit` alone left runs going thousands of frames past the
  end, or stopped them short.
  `-snapshot <frame> <folder>` keeps the run at that frame and waits for
  requests in the folder, each run on from there by a process of its
  own ([windows.md](../../../../../common/x86/windows.md#snapshots-servesnapshot)):
  `<name>.request` holds options, one argument a line, added to those
  the run began with (input from that frame on, `-pilot`, `-until`,
  `-frame`, `-watch` and the others that trace, which run that request
  traced; `-limit` counts from the start, looked at each frame), save
  the pilot and its orders (`-pilot`, `-hold`, `-via`, `-board` and the
  rest), `-target`, `-follow` and `-until`, which are the request's alone
  (a snapshot taken by a request at its own `-until` frame stopped every
  request on it at once):
  given for the battle that led to the snapshot, carried on, a hold
  kept the pilot's hands off the next mission's, and a place to pass
  steered it there; a target never reached (Promises to Keep's DefSat)
  had T pressed every 8 frames in every battle after, Temple In The
  Sky's target changing under the transporter. The output goes
  to `<name>.out`, and `<name>.done` follows; `quit` ends it.
  The save folder is copied for each, so a campaign's saves stay apart.
  Without `-limit`, the run has none. The menus' 13,000 frames into
  Promises to Keep take 78 s of a whole run's 236 s, so a battle tried
  several ways is played from there each time, several at once.
- **Multiplayer:** DirectPlay's TCP/IP between copies of Reluva
  ([dplay.md](../../../../../common/x86/dplay.md#the-network)); the
  engine gives it the system's sockets, the host tool `-net`; `-netlog`
  prints each socket call and packet ([online.md](online.md)).
- **Not yet:** a multiplayer game between two physical machines (only
  copies in network namespaces of their own, as two machines on a
  network; [Its multiplayer](#its-multiplayer)), or ended in battle
  rather than by a player leaving. The opening movie isn't
  hosted: the engine plays it itself before the game
  ([formats/intro.md](../formats/intro.md)).

## Sources and checks

- **Where the facts come from:** the hosted run of the owner's English
  1.0 `StarFleet2.exe`: the stand-ins called, the files looked for, and
  the exceptions' types and texts as the program builds them; the
  program's code at the addresses given, disassembled; the exception
  layout of Visual C++ (a type's name at its type descriptor's +8), as
  published write-ups on reversing Visual C++ programs describe it.
- **How it was checked:** each run repeated after each change, the
  instruction count steady (44,063,247 three times running to the 3D
  test; a few hundred more when threads change over differently); the
  first frame saved and looked at. Input checked headless (`-click` on
  the dialog's text box, `-type`, `-click` on ENTER, the frames saved)
  and in the launcher's window under a virtual X display, with the
  mouse and keys sent by `xdotool`: the text typed appears in the box,
  capitals and `-` included, ENTER gets the game's answer, the pointer
  follows the mouse without its background, and Ctrl+F5 and its
  question stop the program.

### The numbers

| What | Measured |
|---|---|
| Instructions to the 3D test, without Direct3D 6 | 44.06 million |
| Instructions to the first frame | 45.08 million |
| Instructions to the first exception caught in normal running | 48.12 million |
| Instructions to the title screen and its CD key dialog | between 600 million and 1 billion (11 to 18 seconds) |
| Speed | 52 to 62 million instructions a second (the shared JIT on, 4 cores), drawing included |
| Imports | 111 of the program's not stood in for at the 3D test: 37 KERNEL32 (wide-character files, consoles, processes, file mappings), 10 USER32 (dialogs, clipboard, `GetMessageA`), 3 GDI32 (DIB sections), 25 WSOCK32 and 1 DSOUND (by ordinal), 25 Miles (`mss32.dll`), 5 COMDLG32, 4 ADVAPI32, `DirectDrawCreateClipper`; none now, in 1.0 or 2.0.3.6 (see [In Reluva](#in-reluva)) |
| A skirmish's battle, on the real clock (`-rate`, 2,000 frames) | 148.5 million instructions a second, 91.1 frames a second, 1.63 million instructions a frame, none of its time slept; on 4 cores of a 2.1 GHz Xeon. Traced, an instruction at a time (as the tool ran before), 48.1 million and 38.6 frames |
| The same battle in the launcher's window (its title's count, 60 seconds; a virtual X display, Vulkan on the processor, llvmpipe) | 54 to 62 frames a second at the game's starting speed (7), 50 to 52 with it raised to 11 (`]`); the menus 260 to 280, a debriefing 270 to 340 |
| A skirmish's battle, its work (`-profile` on the fixed clock, 400 frames) | 1.16 million instructions a frame, 22.7% of them in its wait for the next frame (0x6767e0 to 0x67680f): 0.89 million of work a frame, some 31 million instructions a second at the 34 frames a second the fixed clock gives |
| Convoy Escort's battle, its work (the same) | 1.20 million instructions a frame, 11.1% waiting: 1.07 million of work, some 36 million a second |

A mission needs about 31 to 36 million instructions a second, by the
battles measured, and gets 148 million here, headless: four times what
it needs, so it plays at full speed *(inferred: the fixed clock's frames
compared with the real clock's)*. In the launcher's window the battle
showed 54 to 62 frames a second, and 50 to 52 with the game's speed
raised to 11, both above the game's own pace (the fixed clock gives 34);
the window's drawing there ran on the processor too (no GPU), taking a
share of the four cores, so on a machine with one it would cost less
*(inferred)*. Hosted, loading takes
11 to 18 seconds; how long the original takes on the hardware of its
time isn't measured.

### Questions answered

- **"v2.0.0.2" on the title screen,** where the program's version
  resource says 1.0.0.2: it's the game's own version, a string in its
  data (0x7c5e34) by the interface's `VersionString`, not the file's.
  The patches go on from it: 2.0.0.3, then 2.0.3.6 *(from the code)*.
- **DirectInput:** only to tell which DirectX is installed. A function
  at 0x6b04f0, as Microsoft's `GetDXVersion` sample checks, loads
  `DINPUT.DLL`, finds `DirectInputCreateA`, frees it again, and counts
  DirectX 3 (0x300) if it's there; `DirectInputCreateA` is never called,
  before the title screen or in a battle. Its input is Windows' messages
  *(from the code)*.
- **The folders `dmp3dDLL_Release`, `DLL` and `DRIVERS`:** a DLL manager
  (`twDLLMgrBase`, 0x6b87b0 on 0xbb3290) loads plug-ins from them:
  `dmp3d_*.dll` from `dmp3dDLL_Release` (or `\work\dmp3d`, a developer's
  folder), and any `*.dll` from `DRIVERS` and `DLL` (a `QSDRIVERS` setting
  by them). No install has the first or last, and `Drivers` holds Miles'
  providers (`.asi`, `.m3d`, `.flt`), no `.dll` but `Mss32.dll`, which
  Reluva stands in for; so nothing is loaded *(from the code; what the
  plug-ins were is guessed: renderers, by the name)*.
- **`uibitmaps.zip`:** added as an archive of the interface's pictures,
  by the call that adds `assets/fonts.zip` for the fonts (0x62b400), on
  the pictures' own manager (0x83f508). Retail keeps them in `sprites.q3`
  instead; the zip is a leftover from before it *(inferred)*.
- **`uq3.txt`:** read by the interface's object loader (0x677500), beside
  its messages for its string table; a text form of the objects
  `sprites.q3` holds, for development *(guessed)*.
- **The CD key's 16 bytes:** left alone. They're part of the game's copy
  protection: working out how they're made is close to how keys are
  checked, and checking it would need an owner's key.
- **The game's own Winsock functions:** Dynaverse II's, for its login
  ([Its multiplayer](#its-multiplayer)), and the machine's name and
  address for DirectPlay.
- **How the original drew its pointer with `hwblit=1`:** by its own
  routine (0x6a5520), as with `hwblit=0`: its blit keyed by a source
  that has no colour key is refused by DirectDraw itself
  ([Its mouse and keys](#its-mouse-and-keys)).
- **Why a loaded campaign stopped starting missions:** Reluva's clock.
  A campaign loaded from a save made late in an earlier run (two missions
  in) offered missions, but once one was accepted it never started: the
  program stopped waiting for its frames, wrote its campaign database
  (`Sfc2Spd.sds`) four bytes at a time (at 0x7e3aa) and ran a search
  through it each frame (a message handler, 0x5481b5), the stardate going
  on. The game keeps `timeGetTime`'s count in its campaign: at READY it
  takes it as the mission's start (0x46eb02, by a clock object whose
  method is `timeGetTime` itself) *(from the code)*. Windows counts from
  the machine's start, so a later run's count is higher; Reluva counted
  from the program's, 0 each run, so a run that reached READY about as
  far into it as the saving run had begun the campaign stuck. Loaded with
  the tick count moved on (by 0.5, 1, 2 or 36 million ms, the date left as
  it was) the same save started its mission each time, and moved back (0)
  it stuck each time; on the host's clock, started later into its run,
  it started *(confirmed)*. Which value the game compares, and how, isn't
  traced. Reluva now counts from the host machine's start, and the fixed
  clock goes on from the save folder's last run: a campaign of two
  missions, saved, loaded and the next mission accepted, starts it.

## Open questions

- Whether the game also asks for other files no install has, besides
  `uibitmaps.zip` and `uq3.txt` ([answered](#questions-answered)).
- Why a mission forfeited from its Esc menu leaves the server two
  mission matches for the player at once, so that each match's end
  turns the other's list down (see [Its missions](#its-missions)).
