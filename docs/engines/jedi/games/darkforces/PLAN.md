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

### The copy studied

The copy at hand is an install that has been changed. Its files' sizes
were compared with a published listing of a retail CD
([DOS Days](https://dosdays.co.uk/topics/Games/game_dark.php)), a later
CD holding the 1995 game; no CD was at hand to compare the bytes.

| Files | Against the CD |
|---|---|
| `DARK.EXE`, `SOUNDS.GOB`, `SPRITES.GOB`, `TEXTURES.GOB`, `IMUSE.EXE`, `LOCAL.MSG`, `JEDI.CFG` | The same sizes |
| The CD's 44 cut scene archives, `LFD/*.LFD` | The same sizes |
| `DARK.GOB`, which holds the levels | **Changed:** 11,979,602 bytes, the CD's 14,244,049. Headers in every level say a fan's editor (WDFUSE 2.10 to 2.61) wrote them in 2021 and 2022 |
| `DFBRIEF.LFD`, beside the program | **Changed:** more objectives in the briefings of missions 3 and 12. The one in `LFD/` is the CD's size. The game takes the changed one, as the DOSBox runs showed with another archive put in both places |
| `CUTSCENE.LST` | **Added:** not on the CD |
| `LFD/GEARUP.LFD` | **Added:** the size and date of the one in the demo on the same CD |
| `IMUSE.INI` | This computer's sound settings |
| `DOS4GW.EXE` | Replaced by DOS/32A, a later DOS extender. Reluva doesn't use it |
| `CD.ID`, `DRIVE.CD` | The CD's marker copied in and drive C named, so the game starts without its CD *(inferred)* |

### The opening, and `CUTSCENE.LST`

- **A fresh install plays its opening.** `DARK.EXE` starts with scene 10
  (`0x105c0`), from the `CUTSCENE.LST` inside `DARK.GOB`: the LucasArts
  logo, the Star Wars logo, the text crawl, the ship over the planet, and
  the title with its credits. Run in DOSBox without the two added files,
  the original plays all of it. (That list is from the changed `DARK.GOB`;
  the retail one is still to be read.)
- **The loose `CUTSCENE.LST` adds one scene** and changes nothing else:
  `gearup`, Kyle arming himself, between the ship and the title. It's from
  the demo, put back by a recipe players shared in 1995
  ([Usenet](https://groups.google.com/g/comp.sys.ibm.pc.games.action/c/vlczgUkEHEA)).
- **It works because loose files come first.** `0x1f60d` looks for a file
  beside the program, then in the GOBs, then in the CD's `LFD` folder. The
  original's own log of files opened (`dark -g`, run in DOSBox) names
  `C:\cutscene.lst` with the loose file there, and `DARK.GOB`'s copy
  without it.

So Reluva needs no case for it: the same search order plays the added
scene where the files are there, and the game's own opening where they
aren't. A `CUTSCENE.LST` naming an archive that's missing skips that scene
rather than ending the run. Detection never asks for either file.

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

1. **The engine's start** (next): the template
   ([ADDING_AN_ENGINE.md](../../../../ADDING_AN_ENGINE.md)), the layout for a
   family of games, this copy's facts moved to the README, metadata, and
   detection. The table keys on the retail `DARK.EXE` and `DARK.GOB`; a
   copy with another `DARK.GOB` is found as "(unknown release)", plays, and
   is told so.
   *Done when* both are recognised.
2. **Files:** the GOB and LFD archives behind one search in the original's
   order; pictures, palettes, colormaps and fonts (`.bm`, `.pal`, `.cmp`,
   `.fnt`, `DELT`, `ANIM`, `PLTT`, `FONT`); sprites (`.wax`, `.fme`);
   sounds (`.voc`, `VOIC`); the text files (`.lev`, `.o`, `.inf`, `.gol`,
   `.3do`, `.vue`, `.msg`, `.lst`, `CUTMUSE.TXT`). Each with a page, a
   `reluva-tool` check and a page in the data viewer.
   *Done when* every file of every kind reads to its end, and damaged ones
   are refused.
3. **The opening and the cut scenes:** `FILM` and the text crawl, with
   sound and music. The music is MIDI format 2 with iMUSE's own messages in
   it, both of which `src/audio/midi_file.cpp` leaves out, so the reader
   grows and an iMUSE player starts here.
   *Done when* scenes 10 to 42 play with and without the loose
   `CUTSCENE.LST`, against DOSBox's screens and times, then every other
   scene in the list.
4. **The front end:** the agent menu, the briefings, the options, the
   agents' file (`DARKPILO.CFG`) and settings (`JEDI.CFG`).
   *Done when* an agent made in Reluva opens in the original, and one of
   the original's in Reluva.
5. **The world drawn:** sectors and walls, slopes in height, skies,
   sprites and 3DO models, light and the colormaps; in software at 320 by
   200 first, as the original draws it.
   *Done when* still frames match the original's in chosen places in all
   14 levels, or what differs is explained.
6. **Moving in it:** walking, crouching, jumping, climbing and falling;
   the INF machinery (elevators, triggers, switches, keys, moving and
   turning walls, conveyors); damage from floors.
   *Done when* the Secret Base's doors, lifts and switches work and its
   end can be reached without enemies.
7. **The first mission:** weapons, projectiles and explosions, pickups,
   the enemies' logics, the HUD, automap, inventory and goals.
   *Done when* a person has played the Secret Base from its briefing to
   the next, at each difficulty.
8. **Music that follows the action:** the `STALK`, `FIGHT` and `BOSS`
   tunes and the moves between them that their messages ask for.
   *Done when* the changes come where the original makes them.
9. **All 14 missions:** what is particular to each (the bosses, the Dark
   Troopers, a mission's own machinery), the endings, the cheats, and
   players' own levels in a GOB of their own.
   *Done when* each mission has been finished, and the game-files test
   covers the lot.
10. **The launcher's checklist** and a full playthrough.
    *Done when* each item below is done or explained, and
    `TESTING.md` records the playthrough.
11. **Beyond the original,** each a setting, off at first: larger pictures
    and widescreen on the graphics card, higher frame rates, looking up
    and down with the mouse.

Phases 5 to 7 are the largest part of the work, and the enemies the least
certain: the levels only name each kind, and how it behaves is all in
`DARK.EXE`.

### Shared code

Written in `src/common/` or `src/audio/` with a page in `docs/common/`, as
other games will want it:

- **LFD archives and their pictures and films.** LucasArts' X-Wing and TIE
  Fighter of the same years use them too *(published)*. No branch has a
  reader yet: `engine/xwing-start` hosts X-Wing Alliance, which doesn't.
- **MIDI format 2 and iMUSE's messages.**

`src/audio/voc.cpp`, the General MIDI and FM synthesizers, the mixer,
`src/graphics/palette.h` and `input::Resolver` are there already.

### The launcher's checklist

What is known now of each item of the
[checklist](../../../../launcher-integration.md#checklist) that needs a
choice. The rest are done as the page says.

| Item | Plan |
|---|---|
| Icon | A generated one: a DOS program has none. `iconCandidates` still names `DARK.EXE` |
| Import, Discs Needed | Both. The *Standard* install leaves the levels, textures, sprites and cut scenes on the CD (9 MB of 67), so such a folder needs its CD, and *Import Game...* copies the CD's `DARK/` |
| Verify Game Files | Hashes for the retail files; a changed `DARK.GOB` is named as such, not as damaged |
| Continue Game | An agent's next mission. The game saves only between missions |
| The game's own controls | It has a controls menu, kept in `JEDI.CFG`: aim for `kSynced`, once its layout is known |
| Joystick | The original reads one (port `0x201`); a controller stands in for it |
| Manual pause, frame rate | Offered once phases 7 and 11 have shown them safe; until then the reason is given |
| Options | MIDI instruments (General MIDI or FM), as SimAnt has |

### What's needed

- **A retail copy**, for its `DARK.GOB` (14,244,049 bytes): the CD, its
  image, or a digital edition. Phases 1 to 4 can go ahead without it. From
  phase 5 on it's what the levels are checked against, and no release can
  be called supported until it has been.
- **A recording of the original played**, or someone who knows it well,
  for phases 7 to 9. DOSBox can be scripted for screens and doors, hardly
  for a fight.

## Decisions

Proposed, until the plan is agreed.

| Date | Decision | Why |
|---|---|---|
| December 2026 | Way A, a native engine; DOSBox and single functions in the emulator as the check | Hosting needs a whole DOS machine the emulator hasn't, for one game at 320 by 200; the data is text and written up ([Two ways](#two-ways-to-play-the-game)) |
| December 2026 | Engine id `jedi`, game id `darkforces`, the layout for a family of games | `DARK.EXE`'s source paths (`c:\proj\jedi\src`), `JEDI.CFG` and `JEDI.LVL` call it that; Outlaws uses the engine too *(published)* |
| December 2026 | The search order is the original's: loose files, the player's GOB, the game's GOBs | It's what makes the added opening scene, and players' levels, work with no case of their own |
| December 2026 | The retail release is the one supported; the changed copy plays as "(unknown release)" | Its levels are someone else's edits: matching them would record their changes as the game's |
| December 2026 | The [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs) (Borckmans, Kok, Novikov, Lovejoy) are used for facts only, in our own words, each checked on the game's files | Allowed by CONTRIBUTING.md, and done so for Jedi Knight. Their text may not be copied |
| December 2026 | The Force Engine, DarkXL and other rebuilds of the game aren't read, for facts or code | They follow `DARK.EXE`'s own code; reading them would make copying hard to rule out. The same choice as Jedi Knight's |
| December 2026 | Software drawing at 320 by 200 first, the graphics card after | It can be compared with the original pixel by pixel, and is then what the other is checked against |
