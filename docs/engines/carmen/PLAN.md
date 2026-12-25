# Carmen Sandiego: plan

## Goal

*Where in Time is Carmen Sandiego*, the English DOS release for IBM and
Tandy computers, version 1.1 (Brøderbund, copyright 1989 and 1990), added
from a folder of its files and played as the original in its 256-colour
(MCGA/VGA) mode: the title and credits, Acme's building and its staff, the
agents' roster, cases from the first alert to the arrest or the failure,
promotions, the Hall of Fame, and saved cases, with its digitised, AdLib
and PC speaker sound.

### What the files show

From a first look at one copy's 15 files, its program disassembled, and
that program run in DOSBox. A prototype outside the repository reads
everything marked *confirmed* from start to end with nothing left over.
Each fact moves to its own page, with its source, in phases 1 to 3.

| File | Size | MD5 | What it is |
|---|---|---|---|
| `CARMEN.EXE` | 119,257 | `7a9c0d1ad2785a5ae860d84e33b53cff` | The program |
| `CAR4.DAT` | 119,946 | `410efae41a4c91908fe5d0314a20fef4` | Interface pictures, text, instruments |
| `COUNTRY.DAT` | 305,267 | `842496a8b6c6dbcd1e14ad58ae7b45d3` | The 48 places: pictures and clues |
| `DOSSIERS.DAT` | 18,076 | `2bdf30421cb1476072a82b5ccd6bbec2` | The suspects' portraits |
| `BUBBLE.DAT` | 570 | `4ca3f94ca3c174c2cf1a33444e0395c6` | Pointers and small pictures |
| `DIGISND1.DAT` | 11,995 | `47520b960bf962bc5c29ccdec49b45bf` | Digitised sounds |
| `DIGISND2.DAT` | 93,975 | `1a2e765a3096a12680178246d7015e16` | Digitised sounds |
| `IBM_SND.DAT` | 10,383 | `1b86456cc799164a1f80c0beae427b8c` | PC speaker sounds and tunes |
| `MIDISND.DAT` | 14,038 | `755c15ea70bb144ba6d50ea3e55d5ccb` | Tunes for sound cards |
| `DETECTIV.DAT`, `HALLFAME.DAT`, `SAVEGAME.DAT` | 554, 482, 6,241 | Change with play | Written by the game |
| `INSTALL.EXE`, `INSTALL.PDM`, `DESKTOPD.CFG` | 10,525, 4,227, 55 | Not needed | The installer, and Tandy DeskMate's part |

- **There is nothing to unpack.** The installer only copies the files
  *(from the code)*, so an installed folder and the floppies' files are
  the same.
- **One container for all the game's data** *(confirmed)*. The eight data
  files hold 927 resources: `u32` size of the data and `u16` size of the
  index, then the resources, each after a byte that is the inverse of its
  bytes' sum, then the index: `u16` count, and for each a `u16` id, `u32`
  offset of its checksum byte and `u16` size, in order of id. All 927
  checksums match.
- **Pictures** *(confirmed)*: `u16` height, width and flags, then rows of
  packed pixels. Bit 15 of the flags says there may be more than one bit a
  pixel, bits 12 to 14 how many less one, and bits 8 to 11 the method: 0
  raw, 1 run-length by rows, 2 the same down columns of bytes, 3 LZSS by
  rows, 4 LZSS down columns. All 388 decode.
  - Run-length: a byte n under 128 is followed by n + 1 bytes to copy; any
    other repeats the next byte 256 - n times.
  - LZSS: a byte of flags, lowest bit first, where 1 is a byte to copy and
    0 a big-endian word: its top 6 bits are the length less 3, its low 10
    a place in a 1 KB window, which starts as zeros and is written from
    0x3be.
- **Palettes** *(from the code)*: 99 bytes, with 16 colours for VGA and
  tables that turn them into CGA, Hercules, EGA and Tandy colours. One set
  of pictures serves every display. On VGA each set of pictures takes a
  bank of 16 of the 256 colours while it's loaded.
- **Text** *(confirmed)*: a count, then strings ending in 0. A byte of
  0x80 or more stands for a piece of a word, from a dictionary in
  `CAR4.DAT` (resource 7001, entry 252 less the byte); 0xff starts a
  control code, such as the place for a country's name.
- **Places** *(confirmed)*: 12 countries in four eras. Each of the 48 has
  nine resources: its name, palette, picture and small picture, three
  descriptions, three treasures, two sets of nine clues with their years,
  and the clues for objects.
- **Sounds** *(confirmed)*. A sound has the same id in each file, whichever
  device plays it.
  - 62 for the PC speaker: a byte of flags, `u16` ticks a second, then a
    `u16` frequency (0 for a rest) and `u8` length for each note, up to a
    byte 0x12.
  - 25 digitised: a byte, `u16` samples a second (5,500 to 22,000; 0 in
    one), `u32` length, a byte 8, then unsigned 8-bit samples.
  - 13 tunes: a byte 2, then a standard MIDI file.
- **The MIDI files use the game's own instruments, not General MIDI's.**
  Their programs are all from 0 to 11, and `CAR4.DAT` has three tables of
  12 instruments: 16 bytes each, for AdLib *(from the code)*, and 6 and 5
  bytes each, for other devices *(inferred)*.
- **What the game writes** *(from the code)*: the roster, a `u16` count
  and 24 records of 23 bytes; the Hall of Fame, a `u16` count and 480
  bytes; and 24 saved cases of 260 bytes, and a byte.
- **Part of the game's data is only in `CARMEN.EXE`:** about 175 texts
  (8.5 KB: the staff's lines, letters and case messages), its tables, and
  a proportional font, whose letters show when its data is drawn. The
  program is packed with Microsoft's EXEPACK. All of it has to be read
  from the player's own copy, and none of it can go in the repository.
- **This copy has been played:** its roster has agents in it. A fresh copy
  may have these three files empty, or not at all *(guessed)*.

### How the program is laid out

The unpacked program is 16-bit real mode code from Microsoft C, with no
overlays. Its game rules are small. Addresses are segment:offset in the
unpacked program, loaded at segment 0; its data segment is 17d6.

| Segment | Bytes | What it does *(from the code)* |
|---|---|---|
| 0000 | 5,728 | Start-up, display and sound choice (13a6), the main loop |
| 0166 | 6,480 | Clues (150b, 17b6), promotions, the encyclopedia question (185a) |
| 02fb, 031b | 1,248 | Small helpers; the 48 places' records |
| 0349 | 4,016 | The roster (04fa), the Hall of Fame, saved cases (read 068b, written 07cb) |
| 0444, 0560 | 14,512 | The building, the Chronoskimmer and its screens |
| 07cf, 0822 | 2,176 | Personnel, and more of the screens |
| 0857 | 45,920 | The library, for five displays: data files (opened b052, read b1aa), pictures (ab63), sets of pictures (1d4a), text (0480), random numbers (0370), windows and input |
| 138d | 10,400 | Microsoft's C runtime; nothing of the game's |
| 1617 to 1726 | 7,152 | Sound drivers, some of them Covox's |

About 34 KB is the game's own logic. The library is larger, but most of
it draws the same thing for each display, and only its results have to be
matched.

### How a game goes

Seen in the original, from a new agent to the first clues; what comes
after is from the program's texts and code.

1. The title over a moving starfield, with credits, then Acme's building
   at night, and the lift: a lobby, a basement and floors 2 to 5
   (Personnel, Lab, Lounge, Hall of Fame).
2. A new agent signs Personnel's form with a name, and is sent to Agent
   Brassey for a Chronoskimmer, the main screen from then on. It has the
   place's name and year, its picture, a text panel with six buttons, the
   hours left, and Travel, Search, Data and Abort.
3. The Chief's alert says what was stolen, where and when, whether by a
   man or a woman, and how many hours there are (33 in the case seen).
4. Travel shows the places to go, with the years each covers on a chart.
   Search asks a witness, an informant or the scanner. Data has the
   evidence computer (sex, hair, eyes, favourite artist and author) and
   the dossiers. Abort saves the case, gets a new one, or quits. In the
   case seen, the first trip took three hours, and a search or a
   computation one.
5. With warrant data for one suspect, the Capture Robot makes the arrest.
   A wrong warrant, none, or no time left loses the case.
6. After enough cases comes a promotion, with a question on the
   encyclopedia the game was sold with, up to the Hall of Fame.

The mouse, a joystick and the keyboard all work. The arrow keys jump the
pointer from one hot spot to the next, Return presses, and Esc goes back.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (next). The template (`cmake/NewEngine.cmake`,
   engine `carmen`, "Carmen Sandiego"), laid out as an engine for one
   game; the five standard pages; the rows in the READMEs' tables; and the
   format facts above on their own pages in `formats/`.
2. **The player's program, and detection.** A shared reader for DOS
   programs, unpacking EXEPACK, in `src/common/` with its page in
   `docs/common/` and tests on a program packed in the test itself.
   `kVariants` for version 1.1, by its program and data files, never by
   the three files the game writes. The texts, tables and font found in
   the program by offsets kept for each release; Verify Game Files over
   every file the game needs. *Gate:* the copy is recognised, added with
   Add Game and verified; a missing or damaged file is named; another
   version's program isn't taken for this one.
3. **Readers, tools and the data viewer.** The container, pictures,
   palettes, texts, places, speaker sounds, digitised sounds and
   instruments, with `reluva-tool` commands to list, extract and check
   them, and viewer pages for places, pictures, texts and sounds.
   *Gate:* the check command passes all 927 resources, and every picture
   and place can be seen in the viewer.
4. **The screen and its controls.** Pictures in palette banks, the font,
   speech bubbles, text that types itself, buttons, dialogs, the pointer
   by mouse, controller and arrow keys, and the palette's moving colours.
   *Gate:* the title, the credits and the lift, each still screen equal
   pixel for pixel to one taken from the original in DOSBox.
5. **Sound.** Digitised sounds; the PC speaker's square wave; tunes on
   the shared OPL3 chip (`src/audio/fm_synth.h`) with the game's own
   instruments, which needs that synth to take a bank from an engine. A
   *Sound Device* option for the choices the original has on its command
   line. Which sound plays when, and on which device, traced.
   *Gate:* each kind compared with a recording of the original.
6. **Acme's building.** Personnel, the Lab, the Lounge, the Hall of Fame
   and the roster, written in the original's own formats under the
   player's saves folder. *Gate:* a new agent signs in, is still there
   after a restart, and gets the Chronoskimmer.
7. **A case.** How the thief, the treasure, the trail and the hours are
   chosen; the alert; travel and its chart; witnesses, informants and the
   scanner; clues, and wrong places; the clock; the evidence computer,
   dossiers and warrants; the Capture Robot. The rules traced in segments
   0166, 0444 and 0560 and written in `systems/` first. *Gate:* a case
   won, and one lost for each reason there is, by a scripted test and by
   hand.
8. **A career.** Ranks and how many cases each takes, promotion letters,
   the encyclopedia question, time off, the last case and its ending, the
   Hall of Fame; saving a case and going on with it. *Gate:* an agent
   taken from the first rank to the last.
9. **The launcher checklist and a playthrough.** Each item of the
   [launcher checklist](../../launcher-integration.md#checklist), as
   below; the engine test on a small made-up game; the game-files test
   (`RELUVA_CARMEN`); a whole career by a person, compared with the
   original.

Once that's done, and only if wanted: the EGA, Tandy, CGA and Hercules
displays, which the same pictures already hold; the Tandy, Game Blaster
and Covox sound; and other releases, as copies are found.

### The launcher checklist, for this game

| Item | What it will be |
|---|---|
| Game details, name, icon | `carmentime`'s metadata record, each fact with its source. A DOS program has no icon, so the generated one, unless the game is found to hold a picture that suits *(guessed)* |
| Import, Discs Needed, Missing content | None: Add Game on the folder is enough, and a folder without a file the game needs is refused, naming the file |
| Verify Game Files | Sizes and hashes of the nine files the game reads; the three it writes only looked at for their size, and allowed to be missing |
| Saves | Roster, Hall of Fame and cases under `GameTarget::savePath`; the game's folder is never written to |
| Controls | The original's keys, with the pointer, press and back as actions for any input. The original has no controls menu, as far as seen: `kLauncherOnly` |
| Options | *Sound Device*, and what is decided for the encyclopedia question. Not *MIDI Instruments*: General MIDI's would be the wrong ones |
| Documents | None in the files |
| Continue Game | Each agent's saved case, listed by name, if resuming can start past the lift; otherwise its reason |
| Manual pause, frame rate | Decided in phase 9. The game's clock counts actions and not seconds, as far as seen, so a pause should be safe |

### Risks

- **Only one release has been seen.** The program's texts are at offsets
  that hold for this one only. Each other version needs its copy and its
  own offsets, and isn't recognised until then.
- **The case rules are the heart of the game,** and only partly read.
  They're about 21 KB of plain compiled C, so the risk is a detail
  missed. The original started with `lkg` on its command line adds each
  clue's country and era to it *(from the code)*, which makes a case easy
  to compare.
- **Timing.** Text speed, screen changes and the moving colours have been
  seen only in DOSBox, whose speed is a setting. What waits for the timer
  and what only for the processor has to be traced; the second has no one
  right speed.
- **The AdLib tunes.** Six to nine tracks go to a chip of nine voices, by
  the sound driver's own choices of voice and volume. A recording of the
  original is needed to compare.
- **The encyclopedia question** asks for a word on a page of the book
  sold with the game. The program ends after five wrong answers, so a
  player without the book can't be promoted. See Decisions.
- **The year at Acme is the computer's own** (it showed 2026), and cases
  are drawn at random. Tests need both fixed.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | The game reimplemented natively; the original program is never run by Reluva | Its own logic is about 34 KB of C and its data is all readable. Running it would need an emulated DOS computer, with its displays and sound cards, which Reluva doesn't have and this game doesn't justify |
| December 2026 | Engine `carmen`, game `carmentime`, laid out as an engine for one game | A name another Carmen Sandiego game could join, if one is found to share this library; none has been checked. Until then the [standard's](../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one) one-game layout applies |
| December 2026 | No import | The game came on floppies and its installer only copies files, so there's nothing to unpack or merge |
| December 2026 | The 256-colour display first, the others later if at all | It's the best the game has, and the others show the same pictures with fewer colours |
| December 2026 | Texts, tables and font read from the player's `CARMEN.EXE` | They're the game's own content, which the repository can't hold ([CONTRIBUTING.md](../../../CONTRIBUTING.md)) |
| December 2026 | Saves in the original's formats, in the player's saves folder | A roster can go between the original and Reluva, and Backup and Restore takes it. Agents already in a copy's folder aren't taken over without the player asking |
| December 2026 | Facts from the game's files, its program and watching it run; articles only for the metadata. No other project's code is read | [CONTRIBUTING.md](../../../CONTRIBUTING.md). One search found no published description of these formats |
| December 2026 | **Open:** the encyclopedia question. Asked as in the original, with its answer shown below it unless the player turns that off (proposed); left out; or exactly as it was | It's a scene in the game, but also its copy check, and Reluva leaves out other games' CD checks ([Birth of the Federation](../botf/KNOWN_DIFFERENCES.md), [New Worlds](../newworlds/KNOWN_DIFFERENCES.md)). To be settled before phase 8 |
