# Star Wars Battlefront

Game id `swbf`, on the [Zero engine](../../README.md). Its own code is in
`src/engines/zero/swbf/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English 1.0, Windows, three CDs (LucasArts, 2004) | `GameData/Battlefront.exe`, 5,128,192 bytes, by its start's MD5, with `mission.lvl` there | The release these pages were worked out from |
| Any other | `GameData/Battlefront.exe` and `mission.lvl` | "Unknown release": added, but none has been tried |

## Where it stands

Every map can be played in Instant Action, against and beside the computer's
soldiers: from the menus, through choosing a side, class and command post, to
victory or defeat, the statistics, and the menus again. Vehicles, fixed guns,
droids, heroes, natives and each map's weather are there. The menus and
missions are run by the game's own scripts, and in a test between the
computer's soldiers, all 44 missions are fought to an end, won by each side.

Both campaigns and Galactic Conquest go from battle to battle to their end,
with their films, bonuses and saved games. A test without a window plays
them through; no person has yet. Up to 32 people can play together, on a LAN
or the Internet, Reluva with Reluva; that too has only been tested without
a network. Nothing has been compared with the original
running yet. The game is imported from its CDs and its files checked. The
plan is in [PLAN.md](PLAN.md).

## Using it

Add the installed game's folder (the one with `LaunchBF.exe` and
`GameData`) in the launcher, or import the game from its three CDs: a
folder with their images or copies of all three, or the first CD, then
*Add CD...* for each other. `reluva-tool import <folder> <destination>`
does the same. It takes 2.7 GB.

*Verify Game Files* compares every data file with the original's. A copy
that lacks any of them isn't added, and the launcher says which.

### Profiles and saved games

They're Reluva's own files, in the game's save folder: `<name>.profile`
and `<name>.conquest`, both plain text. The original's aren't read. An
online account's password is never kept.

### Playing with others

Everyone needs Reluva and the same game files. *Multiplayer* in the menus
has *LAN*, *Internet* and *Direct Connection*, by the host's IP address. The
host's machine needs UDP port 28540 open, or, for *Internet*, everybody the
same [meeting server](../../../../common/meeting-server.md) in the
launcher's option *Meeting Server*. See
[multiplayer.md](systems/multiplayer.md).

### The data viewer

`reluva-viewer <install>` shows what the files hold, a page at a time. Tab
goes to the next page and Esc leaves; on each, Left and Right step,
PageUp and PageDown go by 10, Home and End to the ends.

| Page | Shows | Keys |
|---|---|---|
| Maps | A map as it starts: ground, water, sky, what grows and what's placed in it | Drag to look, W/A/S/D, E and Q to move, Shift faster; G, O, V, U, K, F hide the ground, objects, plants, water, sky, fog; M its own sounds on or off; R the start, I the info |
| Battle | A soldier of any class on a map, against four of the other side | The mouse looks, W/A/S/D move, Space jumps, C tapped crouches and held lies down; left button or F shoots, right or G uses the other weapon, middle or Z held zooms, R reloads, Q, E and the wheel change weapons; V the first or third person, H the others shoot back, N and B the next map and the last, M the sounds on or off, I the info |
| Models | A model, with its bones and animations | Drag to turn, wheel or +/- to zoom, R resets; B bones, C and V the animation, Space pauses, I the info |
| Textures | A picture | A alpha, F the format, U and D the mip level, N the face or slice |
| Fonts | A font's characters | P its pictures |
| Text | A language's texts | Up, Down and the wheel scroll |
| Sounds | The samples of a bank, or a stream's pieces | Up, Down pick and play one, Space plays or stops it |

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [formats/files.md](formats/files.md) | What the CDs and the install hold |
| [formats/ucfb.md](formats/ucfb.md) | The container nearly every file is, its chunks and hashed names |
| [formats/classes.md](formats/classes.md) | Soldiers, weapons, shots, explosions and props, as lists of properties |
| [formats/scripts.md](formats/scripts.md) | The menus' and missions' scripts |
| [formats/textures.md](formats/textures.md) | Pictures |
| [formats/texts.md](formats/texts.md) | Texts by language, and fonts |
| [formats/models.md](formats/models.md) | Models, their skeletons and materials |
| [formats/animations.md](formats/animations.md) | Animations |
| [formats/collision.md](formats/collision.md) | What models are bumped into as |
| [formats/effects.md](formats/effects.md) | Smoke, sparks, explosions and trails |
| [formats/terrain.md](formats/terrain.md) | A map's ground, water and plants |
| [formats/sky.md](formats/sky.md) | A map's light, fog and far distance |
| [formats/water.md](formats/water.md) | How a map's water looks |
| [formats/worlds.md](formats/worlds.md) | What's placed in a map, and the layout of settings |
| [formats/routes.md](formats/routes.md) | A map's paths, and the plan the computer's soldiers find their way by |
| [formats/sounds.md](formats/sounds.md) | Sample banks, streams, and what the settings say of sounds |
| [formats/movies.md](formats/movies.md) | The films' file |
| [systems/animation.md](systems/animation.md) | Which animations soldiers show, and how they're mixed |
| [systems/battles.md](systems/battles.md) | What a mission's script sets up; command posts, reinforcements, waves, and who wins |
| [systems/battle-drawing.md](systems/battle-drawing.md) | The cameras, the first person's arms, shots, flashes, blades and shadows |
| [systems/collision.md](systems/collision.md) | What stops soldiers and shots |
| [systems/controls.md](systems/controls.md) | The keys, and setting them in the launcher |
| [systems/computer-soldiers.md](systems/computer-soldiers.md) | Where the computer's soldiers go, whom they see, how they fight |
| [systems/air.md](systems/air.md) | Rain, snow, fog, dust, rays of light, storms, birds, and what hangs on buildings |
| [systems/drawing.md](systems/drawing.md) | How a map is drawn: light, shading, near and far |
| [systems/interface.md](systems/interface.md) | The menus: objects, texts, screens, keys, and what the scripts ask for |
| [systems/hud.md](systems/hud.md) | A battle's screens: choosing a soldier, health and weapons, the map, messages, the statistics |
| [systems/loading.md](systems/loading.md) | The loading screen |
| [systems/multiplayer.md](systems/multiplayer.md) | Playing with others: the menus, the rules, and how Reluva does it |
| [systems/network-protocol.md](systems/network-protocol.md) | What copies of Reluva send each other |
| [systems/plants.md](systems/plants.md) | Grass, bushes and trees' crowns |
| [systems/soldiers.md](systems/soldiers.md) | How soldiers move, and what they're hit as |
| [systems/single-player.md](systems/single-player.md) | The campaigns, Galactic Conquest and its bonuses, and what's counted of each soldier |
| [systems/sound.md](systems/sound.md) | How sounds are chosen, placed and mixed; music; a map's own sounds |
| [systems/vehicles.md](systems/vehicles.md) | Vehicles, fixed guns and recharge droids: how they move, aim, come and break |
| [systems/weapons.md](systems/weapons.md) | Weapons, shots, explosions and damage |
| [PLAN.md](PLAN.md) | The plan, its phases and decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Terms

- **Chunk:** a tagged, sized piece of a [`ucfb` file](formats/ucfb.md).
- **Class:** a kind of thing in a battle, a base class's name and its own
  properties ([classes.md](formats/classes.md)).
- **Side:** a faction's units, vehicles and weapons, a file each in
  `SIDE/`.
