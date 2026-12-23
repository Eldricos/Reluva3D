# Jedi Outcast: testing

## Automated checks

- **Without the game:** the unit tests (`idtech3.unit.files`) import a
  made-up copy laid out as the CD is and check what's taken and that the
  result is found as Jedi Outcast.
- **With your copy of the game:** the game-files test, with the folder
  holding `base` (an install's `GameData`, the CD's `GAMEDATA/GameData`, or
  an import):

  ```sh
  RELUVA_JK2=/path/to/GameData ctest --test-dir build -R idtech3.gamedata.jk2
  ```

  Its steps, beside Elite Force's: `jk2-release` (what's detected),
  `jk2-maps` (`bsp-check`, every map), `jk2-shaders` (`shader-check`),
  `jk2-models` (`model-check`, the MD3 models), `jk2-ghoul2`
  (`ghoul2-check`, every Ghoul2 mesh and skeleton), `jk2-images`
  (`image-check`, the images the maps' shaders name: 15 missing, as in
  the paks), `jk2-effects` (`efx-check`, every effect file and the
  shaders, models and sounds it names), `jk2-roffs` (`roff-check`, every
  recorded path), `jk2-videos` (`roq-decode`: the opening logos and the first
  cinematic, 60 frames each, their pictures and sound), `jk2-game` (`game-run`: the
  game module on ffa_bespin, the player joining and running, then two
  bots, then the client game drawing the view and its effects as the
  player fires, then a player joining over the network in memory:
  `net-run -loopback`), `jk2-menus`
  (`ui-run`: the multiplayer menus' main menu, Setup, and Create Server
  and Join Server by way of Play), `jk2-single-player` (`sp-run`: the
  single-player game DLL on kejim_post, its `Init`, the player joining
  and 100 server frames, the client game drawing each, on a fixed
  clock; then the level saved and loaded into a new game, which runs on),
  `jk2-sp-music` (`music-sets`: every map's dynamic music set read from
  `ext_data/dms.dat`, its files checked),
  `jk2-sp-menus` (`sp-menus`: the single-player menus as `jk2sp.exe`
  runs them, from the main menu by mouse and keys through New Game,
  Jedi Knight and Begin Game to `map kejim_post`; the in-game menu and
  the datapad opened; the client game's datapad pages, with a saved game
  written then loaded from the load menu's list; a key bound in
  Controls),
  `jk2-sp-tour` (`sp-run -tour`: kejim_post, then kejim_base, played
  through with cheats from the end of the opening, every trigger
  touched and the nearest stormtroopers fought between them with every
  direct-fire weapon, to the level change; after each, `-next`: the
  next level started with the player carried over, its weapons,
  ammunition and health recorded; about seven minutes), `jk2-sp-artus`
  (the same for artus_mine and artus_topside, by the routes in
  `tests/engines/idtech3/data/routes/`: artus_mine's generator room's
  squad, the generator's cinematic and the tram; artus_topside's
  shields, ion cannons and AT-STs from the emplaced guns, cinematic 9
  and Desann's fight; artus_detention by the tour; then valley, a
  cutscene, left to play to its level change; about eight minutes),
  `jk2-sp-yavin` (the Yavin levels: yavin_temple by its route, Luke's
  scene then the level change; yavin_trial by the tour),
  `jk2-sp-nar-shaddaa` (ns_streets: the tour, then its route, the scrap
  car and its two switches; ns_hideout by the tour; ns_starpad by the
  tour then its route, about forty minutes), `jk2-sp-bespin`
  (bespin_undercity: the tour, then the R5 droid's drive to the exit
  lift; bespin_streets by the tour; bespin_platform by the tour then
  its route, the doors' console and Tavion's fight), `jk2-sp-cairn`
  (cairn_bay: the tour, then the lift to the exit; cairn_assembly and
  cairn_reactor by the tour; cairn_dock1 by the tour with `notarget`),
  `jk2-sp-doom` (doom_comm, doom_detention and doom_shields by the
  tour), `jk2-sp-yavin-assault` (yavin_swamp, yavin_canyon and
  yavin_courtyard by the tour; yavin_final by the tour then Desann's
  fight, to the game's end). Every level's step also saves the game
  where the tour left it and loads the save into a fresh game, which
  runs 20 frames (`-saveload`). Records: `tests/engines/idtech3/data/gamedata/jk2-1.02a/`, `jk2-1.03/` for
  patch 1.03 and `jk2-1.04/` for patch 1.04, every step. See
  [DEVELOPMENT.md](../../../../DEVELOPMENT.md#engine-tests).

### What the automated checks don't cover

The launcher's *Add Game...* and *Import Game...* with the real CD; how
the maps look (`reluva-viewer`'s World page), against the original; the
videos' sound heard (the Videos page), and a video texture seen in
kejim_post (Mon Mothma's screens); the multiplayer menus' music heard,
and the other menus clicked through on the Menu page; a match from
Create Server's Begin: the force menu on joining, Apply and join,
walking, the saber and third person (`p`), bots added from the console
(`addbot tavion`); network play: a match the Play page hosts joined from
another machine (or `reluva-tool idtech3 net-run <base> -join
<address>`), and a server (`net-run <base> ffa_bespin 300 -set sv_pure
0`) found and joined from Join Server; the message code against
jk2mp.exe's own (`reluva-tool idtech3 huffman-check <jk2mp.exe>`, which
needs an install: an import has no jk2mp.exe), and the deltas, commands
and XOR too (`reluva-tool idtech3 delta-check <jk2mp.exe>`, 1.03's
and 1.04's too, but for their XOR); with a 1.03 or 1.04 install,
Reluva's matches against the retail game of the same patch both ways;
Join
Server's lists
against real servers: the local network, the Internet (Get New List with
Source: Internet), a favourite added and kept after restarting, and
Server Info on one.

## A playthrough by hand

Each item says what to do and what should happen. Where something
differs from the original game, note:

- the release (1.02a, 1.03 or 1.04) and the system;
- the level, menu or match, and a `viewpos` where it helps;
- what the original does, and what Reluva does.

Reluva's console (Shift+\`) and a screenshot or short recording of
both games help. Running both at 800 x 600 in a window makes
screenshots easiest to compare.

### Getting the game in

1. **Import Game...** from the English CD (or a disc image): gives
   1.02a.
2. **Add Game...** on an install made by the game's own setup: gives
   1.02a, and also with the 1.03 patch on it, then 1.04. The launcher's
   description names the release.
3. **Import Game...** from an install, with saved games and recordings:
   they're copied, and the saves show in the single player's Load menu.
4. Picking the install's folder, its `GameData` and the CD's root each
   finds the game.

### Single player: the story

1. **The main menu:** the logo, music and every page (New Game, Load,
   Setup, Controls). New Game, a difficulty, then Begin: the opening
   crawl, then `kejim_post`'s opening scene with subtitles and
   widescreen bars.
2. **Play every level in order**, and the cinematics and cutscenes
   between them:
   - Kejim: `kejim_post`, `kejim_base`;
   - Artus: `artus_mine`, `artus_detention`, `artus_topside`;
   - `valley`, then Yavin: `yavin_temple`, `yavin_trial` (the
     lightsaber and the first Force powers);
   - Nar Shaddaa: `ns_streets`, `ns_hideout`, `ns_starpad`;
   - Bespin: `bespin_undercity`, `bespin_streets`, `bespin_platform`;
   - Cairn: `cairn_bay`, `cairn_assembly`, `cairn_reactor`,
     `cairn_dock1`;
   - Doomgiver: `doom_comm`, `doom_detention`, `doom_shields`;
   - Yavin again: `yavin_swamp`, `yavin_canyon`, `yavin_courtyard`,
     `yavin_final`, to the end credits.

   Watch for scripted scenes that stall (a door that won't open, a
   character who won't move, a cutscene that doesn't end), wrong or
   missing sounds, music that doesn't change with the action, and
   effects drawn wrongly.
3. **Every weapon,** primary and alternate fire, and the thermal
   detonator, trip mine and detonation pack.
4. **The saber:** each style, throwing it, blocking shots, and
   saber-locks with Desann's and Tavion's sabers.
5. **Every Force power** as it's earned, at each level of it: push,
   pull, speed, jump, sense, mind trick, grip, heal, lightning.
6. **The datapad:** mission, weapons and Force pages, and the inventory
   items (bacta, sentry, seeker, goggles, binoculars).
7. **Saving and loading:**
   - saving from the in-game menu: the save's picture and description
     show in the Load menu, and loading returns to the same place with
     the same health, shields, weapons and Force powers;
   - F12 to save quickly and F9 to load it;
   - the autosave as each level starts;
   - dying, then loading from the menu it offers;
   - a save made by the original loads in Reluva, and one made in
     Reluva loads in the original.
8. **Changing level** keeps health, shields, weapons, ammunition and
   Force powers.
9. **Setup:** video, sound and controls (rebinding keys and mouse
   buttons). Settings should still apply after quitting and starting
   again.
10. **The console** (Shift+\`) over the menus and in play: a command
    typed with no `/` runs; `devmap kejim_post` shows "CHEATS ARE
    ENABLED" on the loading screen as the original does.

### Single player: patch 1.03

1. Everything above again, briefly, on 1.03: the console's version line
   says 1.03.
2. **Force feedback** (`use_ff 1`, a controller with force feedback or
   rumble): the saber turning on and swinging, weapons firing, landing,
   being hit, Force powers, and the menus' focus effects. `ff_info
   devices` lists the controller.
3. **Force feedback on 1.02a** too: the same, with the older, built-in
   effects.

### Single player: EAX

With `s_UseOpenAL 1` set in the console, then a level loaded (1.02a or
1.03):

1. Walking from room to room, the reverb changes, blending over about a
   second: a small room, a corridor, a big hall, outside.
2. A sound in the next room (a door, gunfire, a voice) is muffled
   through the wall; one behind a crate in the same room is a little
   duller than in plain sight.
3. With the head under water (`yavin_swamp`, the canyon's river), every
   sound is muffled and echoes; coming up, the room's sound returns at
   once.
4. `s_UseOpenAL 0`, and a level loaded again: no reverb.

Only a sound card with EAX 3.0 gives the original's for comparison;
without one, note anything that sounds wrong on its own.

### Multiplayer

1. **The menus:** the main menu, Setup (player, model and colours,
   video, sound), Controls, Create Server and Join Server, with the
   menus' music.
2. **A match against bots** from Create Server, in each game type the
   menu offers: the force power menu on joining, choosing powers and a
   side, the HUD and the scoreboard.
3. **The saber and Force powers in a match,** third person (`p`),
   duels, and bots added from the console (`addbot tavion`).
4. **The level changing** at the end of a match, and `map_restart`:
   everyone stays in.
5. **Over a network,** each with another machine:
   - Reluva hosting, a retail player joining; a retail host, Reluva
     joining from Join Server's local list;
   - the same with 1.03 and 1.04 on both sides;
   - a player without the level's paks joining with
     `cl_allowDownload 1`: they download and the level loads;
   - a match running an hour or more;
   - chat, team chat, votes, and the in-game menu;
   - the host leaving: its players see "Connection Interrupted", then
     time out.
6. **Join Server's lists:** Get New List with Source: Internet,
   a favourite added and kept after restarting, and Server Info on one.
7. **Demos:** `demo JK2FFA` plays the recording in `assets0.pk3`, and
   one recorded by the original (`record` there) plays in Reluva. In
   Reluva, with `g_synchronousClients 1` set, `record` (and
   `record <name>`) on a level of its own and on a server joined, then
   `stoprecord`: `demo demo0000` (or the name) plays it at once, and so
   does the original's `demo`.

### Input

1. A joystick or gamepad: moving, looking, the buttons, and binding them
   in Controls.
2. The mouse: sensitivity, invert, smoothing, free look, and the wheel
   changing weapon.

### Looks, against the original

Screenshots of both games at the same `setviewpos`:

1. Snow and misty fog in single player (and rain's wind changing).
2. Yavin's grass and ferns (surface sprites), flickering lights and
   one-shot animated textures.
3. Shadows with `cg_shadows` 2 and 3.
4. The videos and their sound, and Mon Mothma's screens in
   `kejim_post`.

### The launcher

The checklist in [launcher-integration.md](../../../../launcher-integration.md#checking-by-hand),
with the game's own files:

1. Remove a pak from `base`, and damage one: Verify Game Files names
   each; put them back and it passes. Locate Game after moving the folder.
2. The icon, from `jk2sp.exe`, on an install added as it is and on one
   imported from the CD (the import copies `jk2sp.exe` and `jk2mp.exe`
   from beside `base`); without them, the generated icon.
3. The details panel: the version (1.02a, 1.03, 1.04); a folder gone
   shows the name alone. The patch shows as unsupported before 1.04 and
   installed at 1.04, the expansion as unsupported.
4. Focus loss and return in single player: the level's clock, sound and
   music stop and go on. In multiplayer, and in its menus, the game goes
   on behind.
5. Each action in Game Controls with the keyboard, the mouse and a
   controller, in single player and in a match, and the controller
   monitor's Live Action Preview: Raven's controls each press their
   button (use opens a door, block raises the saber in single player),
   and those run once their command (a weapon, the saber's style, the
   next Force power; single player's quick save and load).
6. F12 with the launcher's screenshot key on F12 (a screenshot), and on
   another key (single player's quick save).
7. Continue Game: the newest save first, loading where it was saved;
   Pause/Break in single player.
8. The mouse leaves the window in multiplayer's menus, not in play.
9. Play statistics after a session.

### Other systems

1. **Linux:** import from the CD (or a disc image), then play single
   player and multiplayer.
2. **macOS (on a real Mac):** the same. The Metal renderer passes the
   render check on GitHub's Mac runners, but hasn't been played on.
3. **High refresh rates and fullscreen,** at the desktop's resolution.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-11-14 | English 1.02a | Linux | The files' layout and headers, for the plan; detection, `reluva-tool import` from the CD's files and an install, the game-files steps; every map in the World page; Ghoul2 people and droids in the Models page |
| 2026-11-15 | English 1.02a | Linux | `huffman-check` and `delta-check` against the install's jk2mp.exe: all agree |
| 2026-11-20 | Patches 1.03, 1.04 | Linux | `delta-check` against each install's jk2mp.exe: all agree; every game-files step on each (records `jk2-1.03/`, `jk2-1.04/`) |
