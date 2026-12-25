# The Fallen: achievements

> **Status:** partial · **Code:** `src/engines/unreal/game/story_progress.*`, `src/engines/unreal/game/play_files.*`, `src/engines/unreal/achievements/` · **Checked against:** the English release, as it runs in Reluva; its scripts and levels · **Confidence:** from the code unless marked

## Overview

What Reluva reads of a player's progress, for
[Reluva's own achievements](../../../../../common/achievements.md). The
original has none. This page gives parts of the story away.

## How it works

Three characters each have a story of their own, chosen at New Game. The
game keeps no record of how far one has come: each level names the next.
So Reluva follows the levels, and reads the objectives of the one played.

### The facts

| Fact | What it is |
|---|---|
| `character` | Who is played, by the player's class (`DS9_Sisko...`, `DS9_Kira...`, `DS9_Worf...`): 1 Sisko, 2 Kira, 3 Worf |
| `mission` | The last mission of the story finished, 0 for none: 1, 3, 4, 5, 6, 7, 10 and 11, as the maps are numbered. Kira has no sixth. No value between missions after a saved game, till the next mission starts |
| `level` | Which of the story's levels it is, below; no value in a cut scene, on the station or on a map the characters share |
| `unbroken` | 1 if the mission played, or just finished, was begun by the story going on to it, with no game loaded and no level restarted since; else 0 |
| `training` | 0 in the training room, 1 once it's left by its end; no value elsewhere |
| `objective-1` to `objective-14` | The level's objective of that number: 0 open or not yet given, 1 done; no value if there's none |
| `objectives-done` | How many of the level's are done |
| `beacons-off` | In the fifth mission's levels, how many of SR-III's distress beacons are switched off |

### The levels

| Character | Mission: levels, by `level` |
|---|---|
| Sisko | 1: 1 and 2 (M01_SiskoL1A, L1B) · 3: 3 to 5 (M03_SiskoL1A, L1B, L2) · 4: 6 (M04_SiskoL1) · 5: 7 to 9 (M05_SiskoL1a, L1b, L2) · 6: 10 to 12 (M06_SiskoL1A, L1B, L1C) · 7: 13 to 17 (M07_SiskoL1A, L1B, L2, L3A, L3B) · 10: 18 to 20 (M10_SiskoL1A, L1B, L2) · 11: 21 and 22 (M11_SiskoL1a, L1b) |
| Kira | 1: 23 to 25 (M01_KiraL1A, L1B, L2) · 3: 26 to 28 (M03_KiraL1A, L1B, L2) · 4: 29 (M04_KiraL1) · 5: 30 (M05_KiraL1) · 7: 31 and 32 (M07_KiraL1, L2) · 10: 33 and 34 (M10_KiraL1B, L2) · 11: 35 (M11_KiraL1) |
| Worf | 1: 36 (M01_WorfL1) · 3: 37 and 38 (M03_WorfL1, L2) · 4: 39 and 40 (M04_WorfL1a, L1b) · 5: 41 and 42 (M05_WorfL1, L2) · 6: 43 to 45 (M06_WorfL1A, L1B, L1C) · 7: 46 to 49 (M07_WorfL1, L2A, L2B, L3) · 10: 50 to 52 (M10_WorfL1A, L1B, L2) · 11: 53 (M11_WorfL1) |

Three more maps are part of a mission: CM10_KiraL1A, which opens Kira's
tenth, CM10_SWK_L3, which ends everyone's tenth, and GCM11End_WraithOBK,
the last fight.

### Where a mission ends

By where its last level's `CTVE_EndLevel` sends the player, a map and the
start to begin at:

| Mission | Sisko | Kira | Worf |
|---|---|---|---|
| 1 | CM01b_SW/CM01_B_Sisko01 | CM_GlobalSpace/CM01_B_Kira01 | CM01b_SW/CM01_B_Worf01 |
| 3 | CM_GlobalSpace/CM03_C_Sisko01 | CM_GlobalSpace/CM03_C_Kira01 | CM_GlobalSpace/CM03_C_Worf01 |
| 4 | CM_SpaceStation/CM04_B_Sisko01 | CM_SpaceStation/CM04_B_Kira01 | CM_SpaceStation/CM04_B_Worf01 |
| 5 | M06_SiskoL1A | CM_ArdPrison/CM07_A_Kira01 | M06_WorfL1A |
| 6 | CM06_SW_Capture/CM06_A_Sisko01 | | CM06_SW_Capture/CM06_A_Worf01 |
| 7 | CM_ArdPrison/CM07_B_Sisko01 | CM_ArdPrison/CM07_B_Kira01 | CM_ArdPrison/CM07_B_Worf01 |
| 10 | CM_GlobalSpace/CM10_E_Sisko01 | CM_GlobalSpace/CM10_C_Kira01 | CM_GlobalSpace/CM10_E_Worf01 |
| 11 | DS9_Ops/CMEnd_A_Sisko01 | DS9_Promenade/CMEnd_A_Kira01 | CM_Worf_Endgame/CMEnd_A_Worf01 |

The training room goes to CM_Spacestation/Intro. A level of a later
mission also counts the ones before it as finished, so a story carried on
from a saved game between missions is followed again from the next one.

### Objectives

`LevelInfo` has `Objective_Title`, `Objective_State` and
`Objective_bCritical` for 15, the first unused: -1 not yet given, 0 open,
1 done ([documents.md](documents.md)). `DS9_ObjectivesTrigger` adds one
to a state when triggered, so one done twice over is at 2. They aren't
kept from one level to the next.

**Many are never marked.** Some levels list objectives and have no trigger
for them (both parts of Kira's first, M04_KiraL1, all of the eleventh's),
or one that nothing triggers (the survivors of M05_SiskoL1a). The set asks
only for those something in the level triggers.

**The survivors** of M01_SiskoL1B (objective 1) are marked by what Sisko
rescues them with, `DS9_PatternEnhancer`, once none is left
(`SavedAllEvent`).

**The distress beacons** (`DS9_Beacon`, `bBeaconOn`) are optional: one in
M05_SiskoL1a, two in L1b, three in L2, three in M05_WorfL1 and four in
L2, two of which nothing there can switch off.

### When they're read

After each frame's ticks, and as a level starts. What a saved game, a
level restarted or a new game from the menus brings earns nothing; what
the story going on brings does.

### Cheats

- **`bCheatConsole`**, a property of the player's class, is on in this
  release. With it work `God`, `AllAmmo`, `Ghost`, `Fly`, `Summon`,
  `KillPawns`, `KillAll`, `SloMo`, `PlayersOnly`, `CauseEvent`, `TeleCheat`,
  `ViewClass`, `Freeze`, the `DBG_` commands and more. F8 is `SkipLevel`,
  which goes on to the next level, and F10 `ToggleHidden`. With it on,
  AltFire raises a player who has died (`Lazarus`).
- **Without it:** `JumpPos x y z`, which moves the player anywhere, and
  `Walk`, which gets a dead player up.
- **The console** (Tab) sets any class's property with `set <class>
  <property> <value>`.
- **Keys:** a key can be bound to any command, and to `Button <property>`,
  which turns on any property of the player's.
- **Settings:** GameInfo's in the `.ini` files (`GameSpeed`,
  `bNoMonsters`, `AutoAim`), and the player's `MyAutoAim`, 10 as shipped,
  which no menu changes and which sets how far the player's aiming locks
  on. `LocalMap` is the level the game starts in.

## In Reluva

In a fair session:

- the commands a key gives find `bCheatConsole` off, so the cheats answer
  as they do without it. The levels' own slow motion (`CTVE_SloMo`) asks
  it too, and finds it on;
- a key runs only commands (`exec` functions), and not `JumpPos` or
  `Walk`; `Button` turns on only the properties made for it (`input`);
- `set` changes no actor's class but the HUD's, so the game's own menus
  still change its controls, picture and sound;
- GameInfo's settings and `MyAutoAim` are read only from `Default.ini` and
  `DefUser.ini`, as is the level the game starts in from `Default.ini`;
- changed files, below, are refused at the start.

The set is `ds9fallen.ini`: 29 achievements.

### The files that decide how the game plays

| Kind | Files |
|---|---|
| Scripts | Every `.u` package in the folders `[Core.System] Paths` names |
| Levels | Every map there |
| Settings | `System/Default.ini` and `System/DefUser.ini` |
| Objectives | `int/*.int`: an objective with no title there doesn't count |

They are looked up as the engine does, so scripts in a folder a changed
`.ini` names are found. The dialogue tables aren't among them, as some
copies lack two. One release is known, the English one.
`reluva-tool unreal play-files <game folder>` prints a copy's digests.

## Sources and checks

- **Where the facts come from:** the scripts (`reluva-tool unreal
  script`), and each level's `CTVE_EndLevel`, `DS9_ObjectivesTrigger` and
  `DS9_Beacon` actors with what triggers them.
- **How it was checked:** the `unreal.unit.achievements` tests, whose
  made-up stories earn the whole set, and the
  [game-files test](../TESTING.md#the-game-files-test)'s `play-files`,
  `progress` and `fair`. In those the levels and their triggers are the
  game's, but it is the test that travels and triggers. In December 2026,
  in the program itself, a game saved in M04_KiraL1 was loaded from the
  menu and F8 pressed: an ordinary session went on and earned that
  mission's achievement as casual, and a fair one stayed in the level. A
  copy with a changed `Default.ini` was refused.
- **Confidence:** from the code.

## Open questions

- No person has earned the set by playing yet, and its points are a guess
  at how hard each is.
