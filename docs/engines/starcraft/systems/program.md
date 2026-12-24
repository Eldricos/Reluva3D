# StarCraft: its program, and what it needs

> **Status:** partial · **Code:** `src/engines/starcraft/host/` · **Checked against:** the program running in Reluva's x86 emulator · **Confidence:** confirmed by running it, unless marked

## Overview

`StarCraft.exe` 1.05 and `storm.dll`, untouched, run in the
[x86 emulator](../../../common/x86/windows.md) once it does the few things
listed here.

## How it works

Addresses in `storm.dll` are for the version of 221,184 bytes, at its own
base, 0x15000000.

### What was seen to work

At 640 x 480 in 256 colours:

- the opening movies, the title, the main menu, a new player's name, and
  the campaign and custom game screens;
- a custom game on Challenger: the hatchery picked, a drone started, the
  menu opened, and a save of 137,949 bytes written;
- each campaign's first briefing with its moving portrait, and its first
  mission; the Terran ones' second, where men were picked with a box and
  sent across the map, meeting Raynor on the way;
- a saved game loaded by another run, a mission won (with the game's own
  cheat), its scores, and the mission after it;
- the menu's music, the same sample for sample as `music\title.wav`, at its
  speed.

- every mission of the three campaigns, from each one's first to its tenth,
  reached by winning with the cheat or by the game's `ophelia`; the scores,
  texts and briefings between them, six of the movies between and at the
  ends of the campaigns, and the five Enslavers maps;
- The Hunters with seven computer players for twenty minutes at the fastest
  speed, then saved;
- the sound, video and speed options, each with its effect.

It drew 100 to 250 pictures a second in the menus and games, and about 16 in
the movies.

### Speed

A step of the game takes 167, 111, 83, 67, 56, 48 or 42 ms, from *Slowest* to
*Fastest*: the bytes at 0x4e58c4 in 1.05 and 0x4d764c in 1.00, by the speed
at 0x6b3e10 (1.05), added to the time of the last step at 0x446c0d. In the
emulator each speed gave its own number, measured over six seconds, by the
count of steps at 0x4fefa4. *(confirmed)*

In the twenty minutes on The Hunters no step was late: 42 ms each throughout.
With the wait cut out, a step took 6 to 18 ms, on a 4-processor cloud machine
that was running three other games.

A mission's countdown loses a second every 16 steps: at *Fastest*, 1.488 a
second, as [a recording](#beside-a-recording) shows too.

### Speech as text

What people say in a mission is only heard, unless *Subtitles On* is ticked
in *Options*, *Sound*. It's off at first: the program's table of settings
gives `trigtext` 0, and `unitspeech` 1 (0x4fdf74 and 0x4fdf14, in 1.05).

### Beside a recording

A player's recording of the whole Terran campaign, in five videos, was
compared with Reluva's 1.05. It's of StarCraft: Remastered (its menu says
1.23.10.12409), whose pictures were drawn anew for a wide screen, so it says
nothing of how 1.05 looks. The missions are the same:

| What | The recording | Reluva |
|---|---|---|
| Each mission's start, the tutorial and ten | | The same men and buildings in the same places, minerals, gas and supplies |
| The third mission's countdown, at *Fastest* | 28:02 to 1:59 in 1,050 s: 1.4886 a second | 29:50 to 19:22 in 421.9 s: 1.4885 a second |
| The third mission's end | At 0:00 dropships come and land; victory 10 s later | The same; victory 9 to 12 s later |
| The ninth mission's opening talk, during which nothing moves | 50 s | 48 to 51 s, and the same words |
| Between missions | Titles, texts, movies and scores in the order Reluva has them | |

While the ninth mission's talk holds the game, the cheat that wins it does
nothing; after it, it works.

### Colours

While a mission's colours cycle (water, lights) the game sets some of the
palette every 20 ms at most (0x446b10, 0x4d2990). Storm then also realizes
that palette on the game's window (0x1500d400), which mustn't show the empty
window over the picture ([windows.md](../../../common/x86/windows.md)).

### Starting

1. Storm makes the table that archives are decrypted with. `DllMain`
   (0x150252f0) makes a different one (0x1500f1a0) when its third argument
   is null, as Windows passes for a library loaded by `LoadLibraryA`. The
   program imports Storm, so the argument isn't null, and with the wrong
   table no archive's files are found.
2. The program opens `StarDat.mpq` and `patch_rt.mpq`, and the archive in
   the CD's `INSTALL.EXE`, on the drive the registry names: `StarCD`, in
   `Software\Blizzard Entertainment\Starcraft`, beside `InstallPath`.
3. Storm accepts the disc (0x150128a5) when its drive is a CD's, with
   sectors of 2,048 bytes and none of its clusters free, and its file
   system is `CDFS`, without the flag for Unicode names on a disc that has
   no Joliet volume.
4. It looks for `Broodat.mpq`, and does without. With it, the main menu asks
   which game to play, *Original* or *Expansion*, for one player and for
   several.

### Changing CDs

Each CD's archive has a file the other's lacks: `rez\glucmpgn.bin` on the
original's, `rez\gluexpcmpgn.bin` on Brood War's. The program opens a CD by
looking for the one it wants on the drive `StarCD` names, then on every CD
drive (0x4649e0). If the CD open isn't the campaign's, it first asks for the
other (0x45eb30, called at 0x45a85d, 0x45a97a and 0x45aaa3), and only looks
again once that's answered. 1.04 does the same (0x45e4d0; 0x45a23d, 0x45a35a
and 0x45a483).

### Starting a game

Every game needs a provider, one played alone too. Storm lists `*.snp` in
its own folder (0x15019c60), reads `caps.dat` from an archive in each one
(0x1501a0a0), loads it, and asks its `SnpQuery` what it offers. With none
found, the game says *Error initializing standard.snp*. It loads them again by
their paths for each mission, so a library already loaded has to be given
again: as another copy each time, their thread-local slots ran out after
about 21 missions.

### What the player's games write

Under the installed folder: a player in `characters\<name>.spc`, and saved
games in `save\<name>\<game>.sng`. A player of *Multiplayer* is another, in
`characters\<name>.mpc`.

1.00 calls some short names reserved: it compares a name with Windows'
devices (`aux`, `con`, `com1` and others) for the name's own length
(0x401e27, in 1.00), so `a` is taken for `aux`. 1.05 takes `a`.

### What it needs of Windows

What only `battle.snp` imports isn't done, Battle.net being
[out of the goal](../PLAN.md#goal).

| What | Why |
|---|---|
| `DllMain`'s third argument set for a library loaded through imports | [Starting](#starting), 1 |
| A CD drive's size as sectors of 2,048 bytes with none free, and a volume's flags as its disc has them | [Starting](#starting), 3 |
| `FindFirstFileA` listing the installed files of a folder that has written files too | Once `characters\` is written, the providers aren't found, and no game starts |
| `CRTDLL.dll` | Storm imports 20 functions of it, 16 of which are the same in `MSVCRT.dll` |
| 40 functions of `GDI32`, `USER32`, `KERNEL32`, `ADVAPI32`, `VERSION` and others, besides GDI's of `useEraGdi()` and `waveOut` | Imported. In the first trial they did nothing, and few were called; with them done, a custom game started again |

## In Reluva

- **`GameProcess`** sets up the machine: the install as drive C, what the
  game writes going to the save folder, and the CDs as drives D and E, Brood
  War's first.
  Storm and Smacker are attached as the program's imports. The registry's
  values are the installer's, and those the game writes are kept in
  `registry.txt` in the save folder.
- **With both CDs** the question before a change of CD is answered yes by
  itself, in 1.05 and 1.04. If the CD still isn't found the game asks, as it
  did.
- **`Player`** runs it on a thread of its own, which takes the input at
  each picture and whenever the program waits. Its pictures aren't held
  back: the game keeps its own time by Windows' clock.
- **Pausing** (*Pause/Break*, or leaving the window) holds the program and
  its clock, but in a [network game](network.md#in-reluva).
- **Closing** posts `WM_CLOSE`, which ends the program in a second or two;
  it's stopped if that takes more than three.
- **The network** is [a page of its own](network.md).
- `reluva-tool starcraft play` does the same with no window, from a script.

## Sources and checks

- **Where the facts come from:** `storm.dll`'s code at the addresses
  given, and the files and functions the program was seen to ask for.
- **How it was checked:** by running it with each need met and not met,
  and looking at its screen; and beside [a recording](#beside-a-recording).

## Open questions

- A mission played to its end by hand: not tried. The third Terran one was
  won by its own rule, its thirty minutes survived with the game's cheat
  against damage.
