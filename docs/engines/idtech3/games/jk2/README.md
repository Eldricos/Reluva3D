# Star Wars Jedi Knight II: Jedi Outcast

Game id `jk2`, on the [id Tech 3 engine](../../README.md); its own code
is in `src/engines/idtech3/jk2/`. Raven Software's, 2002: Quake III's
engine as Raven changed it, a generation after Elite Force's.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English, Windows, 1.02a | `base/assets0.pk3`, 534,984,353 bytes, `54693e39dc8c122c8ba724664a584b60` (MD5 of its first 5,000 bytes, as detection hashes) | Recognised and imported; single player and multiplayer play |
| Patch 1.03 (over 1.02a) | `base/assets2.pk3`, 3,764,210 bytes, `5c0f7ea1a27338c7cd4b1136ff20a357` (first 5,000 bytes); its single player by `jk2gamex86.dll`, 1,331,200 bytes, `aa34145abd2e072b1f427c517d06c0d2` | Recognised; single player plays (every level through, saved and loaded, as 1.02a's); multiplayer's menus, matches and network play (protocol 15, its new tables) run |
| Patch 1.04 (over 1.03) | `base/assets5.pk3`, 550,829 bytes, `f108a4abf075a1961212a9f92f331e7c` (first 5,000 bytes) | Recognised; multiplayer only, single player staying 1.03's: its menus, matches and network play (protocol 16) run |

Other releases are found by `base/assets0.pk3`'s name alone, as "unknown
release".

The same release's files, by the MD5 of the whole file:

| File | MD5 | Bytes |
|---|---|---|
| `base/assets0.pk3` | `bbd8243669d551c910cfe60ccb4e5edd` | 534,984,353 |
| `base/assets1.pk3` | `e91efd51a8883b1c2590e8be7705877f` | 86,950,705 |
| `jk2sp.exe` (single player; says `JK2: v1.02a`) | `494697528df318aac065f5b024a4ef47` | 999,482 |
| `jk2mp.exe` (multiplayer; says `JK2MP: v1.02a`) | `3dbfb179aa803eb7f7a0912556361723` | 1,126,400 |
| `jk2gamex86.dll` (single player's game code; `8ec27068a054ceac7861fd648561bddb` by its first 5,000 bytes) | `acc8fc1cea330d1a0ac0646d3bd96fad` | 1,318,912 |

The patches' files, by the MD5 of the whole file (each patch's
installer, `JKIIUp103.exe` and `JKIIUp104.exe`, keeps them in a
container of LucasArts' own, compressed, which Reluva doesn't read: the
files are taken from an install the patch was put on):

| File | Patch | MD5 | Bytes |
|---|---|---|---|
| `jk2sp.exe` (says `JK2: v1.03`) | 1.03 | `14bf5748add9be69fde5d6ed87c03bdd` | 1,069,114 |
| `jk2gamex86.dll` | 1.03 | `0c386b92d2ce3470077fb395f5a141ee` | 1,331,200 |
| `jk2mp.exe` (says `JK2MP: v1.03`) | 1.03 | `d7313fd8b41caba003eaf0d48fd740fd` | 1,155,072 |
| `base/assets2.pk3` (multiplayer's code, four duel maps, EAX and force feedback files, menus) | 1.03 | `88369ad9f959cbe64a6d948f08305d20` | 3,764,210 |
| `jk2mp.exe` (says `JK2MP: v1.04`) | 1.04 | `304d90c97e705fa852669a28657bee69` | 1,155,072 |
| `base/assets5.pk3` (multiplayer's three QVMs) | 1.04 | `b7c34a06029798e178c075216ea37a9d` | 550,829 |

1.03 also brings `OpenAL32.dll` anew and `IFC22.dll` (force feedback);
`assets0.pk3`, `assets1.pk3`, `EaxMan.dll` and `FFC10.dll` stay as they
were. 1.04 changes only multiplayer: its `version.inf` says
`SinglePlayerVersion=1.03`, `MultiPlyaerVersion=1.04` (so spelt).

The force feedback effects are Immersion Studio files, `fffx/joystick/`,
`fffx/ifeel/` and `fffx/zmouse/` `*.ifr`, only in 1.03's `assets2.pk3`.
`forcecfg/light/*.fcf` and `forcecfg/dark/*.fcf`, in `assets0.pk3`, aren't
force feedback but multiplayer's force power templates (a 23-character
`forcepowers` value such as `7-1-331322000200003322`), which `ui.qvm` lists
and saves (`ui_SaveFCF`) (seen not traced: the files and `ui.qvm`'s strings).

`version.inf` beside them says version 1.02a for both. On the CD the game
is in `GAMEDATA/GameData/` as plain files, the same files an install has;
the cabinets beside it hold only the installer's own files.

## Where it stands

| Part | State |
|---|---|
| Detection | The English 1.02a release by `assets0.pk3`'s hash, its patches by their paks' (1.03, 1.04) and single player's by its game DLL's; others by its name, as "unknown release". The consoles' version lines follow the release found |
| Import | From the CD (`GAMEDATA/GameData/`), an install (`GameData/`) or the game folder: `base`'s paks, saved games (`saves/*.sav`) and recordings (`demos/*.dm_15`, 1.04's `.dm_16`), and `jk2gamex86.dll` beside it |
| File system | Elite Force's: `base`'s loose files over its paks |
| Shader scripts | Read from `shaders/` (1187 in 1.02a); its 18 directives of its own all read: `oneshotAnimMap`, `clampAnimMap` and surface sprites drawn (the grass and ferns on Yavin's levels), `videoMap` playing its RoQ video, the rest with nothing to draw ([shader.md](../../formats/shader.md)) |
| Maps | All 41 read (Raven's RBSP: light styles, shared light grid points, the level's fog) and drawn in `reluva-viewer`'s World and Maps pages, every light style full there; in a match, as the client game sets them ([rbsp.md](../../formats/rbsp.md)) |
| Models | Its MD3 models (276) placed by the maps' entities; its Ghoul2 meshes (71) and skeletons (21) read, posed on the CPU, skinned and animated in `reluva-viewer`'s Models page ([ghoul2.md](../../formats/ghoul2.md)) |
| Text and fonts | Its 30 string packages (English, French, German; the patches' add Chinese and Spanish) and three fonts read, shown in `reluva-viewer`'s Text page ([strings.md](../../formats/strings.md), [fonts.md](../../formats/fonts.md)) |
| Videos | Its 15 RoQ videos decode, with their sound; played in `reluva-viewer`'s Videos page and as video textures ([roq.md](../../../../common/video/roq.md)) |
| Multiplayer menus | `ui.qvm` runs on the Menu page, with its fonts, text, emblem and music: the main menu, Play, Setup, Controls, Create Server and Join Server, with the local, Internet and favourite server lists ([systems/syscalls.md](systems/syscalls.md)) |
| Multiplayer game | A local match from Create Server's Begin on the Play page: the level, the HUD, the force menu on joining, the player moving, the Ghoul2 bodies drawn, Raven's effects; bots play ([systems/game-calls.md](systems/game-calls.md), [systems/cgame-calls.md](systems/cgame-calls.md)) |
| Network play | Protocol 15 (1.02a, 1.03) and 16 (1.04): Join Server finds and joins servers on the local network, and others can join a match the Play page hosts; 1.02a's played against the retail game both ways, the patches' not yet ([systems/network.md](systems/network.md)) |

What's next, and the order of the work: [PLAN.md](PLAN.md).

## Using it

You need the game: the English Windows CD (or a disc image), or an install
made by its own setup. *Add Game...* in the launcher plays it where it
is: pick the install's folder, its `GameData`, or the CD (the game is
found in `GameData` or `GAMEDATA/GameData` below the folder picked).
*Import Game...* takes the same folders and copies what Reluva needs
into its library.

`reluva`'s Multiplayer runs the game's own menus, and Create Server's
Begin starts a local match: choose force powers when the menu asks, then
join; others on the network can join it from Join Server, and Join Server
joins theirs. `reluva-viewer` shows its maps
(World, Maps), its models (MD3 and Ghoul2, animating), textures and
files; what comes next is in the [plan](PLAN.md).

## This folder

| Page | What's in it |
|---|---|
| This page | The releases, where it stands |
| [PLAN.md](PLAN.md) | What the game holds, the phases, the decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |
| [systems/syscalls.md](systems/syscalls.md) | The multiplayer menus' system calls |
| [systems/game-calls.md](systems/game-calls.md) | The multiplayer game module's system calls |
| [systems/cgame-calls.md](systems/cgame-calls.md) | The multiplayer client game's system calls |
| [systems/console.md](systems/console.md) | The multiplayer engine's console, notify lines and chat line |
| [systems/sp-interface.md](systems/sp-interface.md) | How single player's DLL and the engine talk |
| [systems/sp-ghoul2.md](systems/sp-ghoul2.md) | Single player's Ghoul2 instances, shared in memory |
| [systems/sp-menus.md](systems/sp-menus.md) | Single player's menus, which the engine runs |
| [systems/sp-cinematics.md](systems/sp-cinematics.md) | Single player's movies and the opening text crawl |
| [systems/sp-saves.md](systems/sp-saves.md) | Single player's saved games |
| [systems/weather.md](systems/weather.md) | The weather: rain, snow, winds and misty fog, single player's and `r_we` |
| [systems/sp-music.md](systems/sp-music.md) | Single player's dynamic music: dms.dat, its states and transitions |
| [systems/force-feedback.md](systems/force-feedback.md) | Single player's force feedback, 1.03's (1.02a's is Elite Force's) |
| [systems/eax.md](systems/eax.md) | EAX environmental sound: each level's rooms, reverb and muffling |

## Terms

- **Ghoul2:** Raven's skeletal models: meshes (`.glm`) skinned to a
  separate skeleton with its animations (`.gla`).
- **ICARUS:** Raven's scripting system for single player's levels and
  cutscenes; its compiled scripts are `.ibi` files, run by the game's DLL.
- **RBSP:** Raven's version of Quake III's BSP map format, with light
  styles.
- **String package:** a StripEd file (`strip/*.sp`) holding the game's
  text by reference name, in each language.
