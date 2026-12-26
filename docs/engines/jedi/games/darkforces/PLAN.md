# Dark Forces: plan

## Goal

The English CD release for DOS, version 1.0 (LucasArts, 1995), played from
the player's own files with no DOS and no emulator: the opening, the agent
menu, the 14 missions with their briefings and cut scenes, the weapons,
items, enemies and three difficulties, the music that follows the action,
saved agents, and the ending and credits.

"Done" is a playthrough by a person from a new agent to the credits, with
what differs from the original on `KNOWN_DIFFERENCES.md`. Outlaws, on a
later form of the same engine, would get a plan of its own.

### The copy at hand, and the opening

The copy studied has levels a fan has changed, and is otherwise the English
release ([game-files.md](systems/game-files.md#a-copy-with-changed-levels)).

A fresh install plays its opening by itself. The `CUTSCENE.LST` some copies
have beside the program only adds a scene from the demo to it
([game-files.md](systems/game-files.md#the-opening-and-a-loose-cutscenelst)).
Reluva needs no case for it: with the original's search order, the added
scene plays where the files are there, and the game's own opening where
they aren't. A `CUTSCENE.LST` naming an archive that's missing skips that
scene rather than ending the run.

### Two ways to play the game

**A. Native.** Rebuild the engine in Reluva.

- For: Portable, with held keys, remapping, pause, larger pictures and
  higher frame rates in Reluva's hands. Levels, their machinery (INF),
  objects, goals, models and paths are all text, and every format has a
  published write-up. Much of `DARK.EXE` is plain compiled C, and its
  arithmetic is largely 16.16 fixed point (about 1,100 such products), so
  it can be matched exactly on every system.
- Against: 790 KB of code. Collision, the enemies and the INF machinery
  have to be matched by reading it and watching the game.

**B. Hosted.** Run `DARK.EXE` in the x86 emulator, as Jedi Knight is.

- For: The game exactly.
- Against: The emulator stands in for Windows, and this needs what it
  hasn't: a loader for DOS/4GW programs, DOS and DPMI, the VGA's
  registers, the timer and keyboard interrupts, and the Sound Blaster and
  Gravis hardware `IMUSE.EXE`'s drivers write to. The picture would stay
  320 by 200, at the game's own rate.

**Recommendation: A**, checked against the original two ways:

- **The whole game in DOSBox**, for the screens, timing and sound. It runs
  there from these files, without a window. DOSBox is a tool here, never a
  part of Reluva.
- **Single functions of `DARK.EXE` in the x86 emulator**, given the same
  numbers as Reluva's own, for collision, the INF machinery, the renderer
  and the enemies. It's flat 32-bit code in two parts with one kind of
  relocation, so this needs a small loader in the engine's tools, not DOS.

## Phases

Each phase ends with something that runs, is tested and is committed, and
its facts on their own pages.

1. **The engine's start** (done): the engine's folders, metadata,
   detection, checking the files ([README.md](README.md)), and how the
   program finds a file ([game-files.md](systems/game-files.md)). A copy
   with another `DARK.GOB` is found as "(unknown release)". The copy at
   hand is recognised, and the English release by its published sizes.
2. **Files** (done): the GOB and LFD archives behind one search in the
   original's order; pictures, palettes, colormaps and fonts (`.bm`, `.pal`,
   `.cmp`, `.fnt`, `DELT`, `ANIM`, `PLTT`, `FONT`); sprites (`.wax`, `.fme`);
   sounds (`.voc`, `VOIC`); the text files (`.lev`, `.o`, `.inf`, `.gol`,
   `.3do`, `.vue`, `.msg`, `.lst`, `CUTMUSE.TXT`). Each with a page, a
   `reluva-tool` check and a page in the data viewer.
   Every file of these kinds in the copy at hand is read, 1,936 of them, and
   one cut short is refused wherever its kind has a count or an end to tell
   by ([formats/](README.md#this-folder)).
3. **The opening and the cut scenes** (done): `FILM` and the text crawl, with
   sound and music, on an iMUSE player of its own
   ([cut-scenes.md](systems/cut-scenes.md)). The opening plays with the loose
   `CUTSCENE.LST` and without, and so does every other scene in the list.
   Each was compared with the original in DOSBox: its pictures pixel by
   pixel, its notes, its sounds and its times
   ([how it came out](systems/cut-scenes.md#sources-and-checks)).
4. **The front end** (done): the agent menu, the briefings, the options
   ([menus.md](systems/menus.md)), the agents' file
   ([darkpilo-cfg.md](formats/darkpilo-cfg.md)) and settings
   ([jedi-cfg.md](formats/jedi-cfg.md)). An agent made in Reluva opens in the
   original, and one of the original's in Reluva, and so do the settings. The
   menus and briefings were compared with the original's, pixel by pixel.
5. **The world drawn** (done): sectors and walls, skies, sprites and 3DO
   models, light and the colormaps, in software at 320 by 200, as the original
   draws it ([drawing.md](systems/drawing.md)). Pictures from thousands of places
   in all 14 levels are the original's to the pixel, and what differs is
   explained ([how it came out](systems/drawing.md#sources-and-checks)). Each
   mission is seen from its start, and the data viewer goes about in the levels.
6. **Moving in it** (done): walking, crouching, jumping, climbing and falling, and
   damage from floors ([moving.md](systems/moving.md)); the INF machinery
   ([machinery.md](systems/machinery.md)). The missions start from the menus, with
   their words and sounds, and lead on to one another. The Secret Base can be walked
   to its end without enemies: 5,114 frames, each the same in the original to the last
   bit, as were random walks in all 14 levels
   ([how it came out](systems/moving.md#sources-and-checks)).
7. **The first mission** (done, but for a person's own try): weapons, shots,
   explosions and items ([fighting.md](systems/fighting.md)), the enemies
   ([enemies.md](systems/enemies.md)), the status display and the map
   ([display.md](systems/display.md)), and the data pad with its goals
   ([menus.md](systems/menus.md#the-data-pad)). The Secret Base was won by scripted hands in
   the original's own code, eight times over the three difficulties, and all
   107,000 frames are the same in Reluva. *Done when* a person has played it from its
   briefing to the next, at each difficulty.
8. **Music that follows the action** (done): the `STALK` and `FIGHT`
   tunes and the moves between them ([music.md](systems/music.md)). The changes come in the
   same frames as in the original, and all the notes are the same
   ([how it came out](systems/music.md#sources-and-checks)). The `BOSS` tunes are in the
   files, but the original never plays them.
9. **All 14 missions** (done): the bosses, the Dark Troopers, turrets, welding arms and
   generators ([enemies.md](systems/enemies.md)), what a mission has of its own, the endings, the
   cheats ([cheats.md](systems/cheats.md)), and players' own levels in a GOB of their own
   ([game-files.md](systems/game-files.md#a-players-own-levels)). Each mission was finished by
   scripted hands in the original's own code and in Reluva, complete in the same frame
   ([how it came out](TESTING.md#against-the-originals-own-code)), and the game-files test finishes all 14.
10. **The launcher's checklist** (done but for a person's playthrough): what was left of the settings and keys, the
    joystick, a *Standard* install, and each item below.
    *Done when* `TESTING.md` records the playthrough.
11. **Beyond the original** (done), each a setting, off at first: larger pictures
    and widescreen ([drawing.md](systems/drawing.md#larger-and-wider)), and higher frame
    rates ([moving.md](systems/moving.md#more-pictures-than-frames)). The mouse
    can look up and down by *Game Controls*. With all of them off, every picture is as it was.

Phases 5 to 7 are the largest part of the work. The levels only name each kind of
enemy, and how it behaves is all in `DARK.EXE`.

### Shared code

In `src/audio/`, with a page in `docs/common/`, as other games will want them:
MIDI's format 2 ([midi.md](../../../../common/audio/midi.md)) and iMUSE
([imuse.md](../../../../common/audio/imuse.md)).

LFD archives and their pictures were in X-Wing and TIE Fighter of the same
years too *(published)*. Their readers are the engine's own until a second
game wants them: they've been checked on this game's files alone, and
`engine/xwing-start` hosts X-Wing Alliance, which has none.

`src/audio/voc.cpp`, the General MIDI and FM synthesizers, the mixer,
`src/graphics/palette.h` and `input::Resolver` are there already.

### The launcher's checklist

What was chosen for each item of the
[checklist](../../../../launcher-integration.md#checklist) that needs a
choice. The rest are as the page says.

| Item | Choice |
|---|---|
| Import, Discs Needed | Both, and *Missing Content* where only cut scenes are left on the CD ([game-files.md](systems/game-files.md#in-reluva)) |
| Verify Game Files | Whole files' MD5s, for the known release. Of any other, every archive is read to its end, so that one cut short is told |
| Continue Game | Every agent's next mission. The game saves only between missions |
| The game's own controls | `kSynced`: the keys and the mouse's buttons that `INSTALL.EXE` sets, in `JEDI.CFG` ([jedi-cfg.md](formats/jedi-cfg.md#in-reluva)) |
| Joystick | A controller stands in for it ([moving.md](systems/moving.md#the-joystick)), read as it is, not by its events: `kRaw` |
| Manual pause, frame rate | Pause offered: all time is `System::getMillis`', and what's held is let go of after it. 15 to 360 frames a second offered. The game itself has 73 at most, as the original makes no frame shorter than 2 ticks, and the two were the same with frames of 2 to 15; more pictures than that are only drawn between its frames, with *Frame Rate* |
| Options | *Picture Size*, *Widescreen* and *Frame Rate*, each as the original at first; *Music Instruments*, as SimAnt has, and *Your Own Levels* |

### What's needed

- **A copy as it was sold**, for its `DARK.GOB` (14,244,049 bytes, MD5
  `4ea874b38b1272db67b6e04401bd4274`): the CD, its image, or the digital
  edition, which has the same file. The levels drawn so far are those of the copy
  at hand, some of them changed; no release can be called supported until its own
  have been checked.
- **A recording of the original played**, or someone who knows it well,
  for phases 7 to 9. DOSBox can be scripted for screens and doors, hardly
  for a fight.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Way A, a native engine; DOSBox and single functions in the emulator as the check | Hosting needs a whole DOS machine the emulator hasn't, for one game at 320 by 200; the data is text and written up ([Two ways](#two-ways-to-play-the-game)) |
| December 2026 | Engine id `jedi`, game id `darkforces`, the layout for a family of games | `DARK.EXE`'s source paths (`c:\proj\jedi\src`), `JEDI.CFG` and `JEDI.LVL` call it that; Outlaws uses the engine too *(published)* |
| December 2026 | The search order is the original's: loose files, the player's GOB, the game's GOBs ([game-files.md](systems/game-files.md#finding-a-file)) | It's what makes the added opening scene, and players' levels, work with no case of their own |
| December 2026 | The English release as it was sold is the one supported; the changed copy plays as "(unknown release)" | Its levels are someone else's edits: matching them would record their changes as the game's |
| December 2026 | The [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs) (Borckmans, Kok, Novikov, Lovejoy) are used for facts only, in our own words, each checked on the game's files | Allowed by CONTRIBUTING.md, and done so for Jedi Knight. Their text may not be copied |
| December 2026 | The Force Engine, DarkXL and other rebuilds of the game aren't read, for facts or code | They follow `DARK.EXE`'s own code; reading them would make copying hard to rule out. The same choice as Jedi Knight's |
| December 2026 | The LFD, `DELT`, `ANIM` and `PLTT` readers are in `src/engines/jedi/`, not in shared code | One game's files are all they've been checked on, and the standard keeps a thing with its game until a second shares it |
| December 2026 | Software drawing at 320 by 200 first, the graphics card after | It can be compared with the original pixel by pixel, and is then what the other is checked against |
| December 2026 | Larger and wider pictures are drawn by the same software drawing, in finer numbers, and the graphics card only fits them to the window | The shared drawing on the card has no palettes and no light tables, and hides things by pixel where the game does by column, so its pictures would look otherwise. In software, colours, light and what hides what stay the game's own, and it's fast enough: about 8 ms for a picture of 2136 by 1200, on one core |
