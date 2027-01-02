# Star Trek: Legacy: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **No DirectX setup.** The original's setup runs Microsoft's DirectX
  setup from the install's `DirectX/` folder once it has copied the game.
  Reluva stands in for DirectX itself, so *Import Game...* leaves that
  folder out ([systems/game-files.md](systems/game-files.md#importing-it)).
- **The DVD's import copies the files and nothing else.** The setup
  also writes `ProductLanguage` (`EN`) under HKLM `Software\Bethesda
  Softworks\Legacy\Settings`, makes the Start menu's shortcuts, records
  the product with Windows Installer and runs DirectX's setup. Reluva
  does none of these; the launcher offers the documents the shortcuts
  lead to ([systems/game-files.md](systems/game-files.md#importing-it)).
- **The patches' import copies their files and nothing else.** Each
  patch's setup (1.1's and 1.2's) also records the patch as a product of
  its own with Windows Installer, which lists it in Add or Remove
  Programs and keeps a copy of its database; runs InstallShield's check
  for updates (`CheckForProductUpdates`, its update service's
  `agent.exe`) and its custom actions that set its own settings; and
  makes `INSTALLDIR` for its `EnglishOnly` or `GermanOnly` component,
  which has no files. It writes no registry value, shortcut or file
  outside the game's folder: those tables are empty. Reluva lays the
  patch's files over the game's and does none of the rest
  ([systems/game-files.md](systems/game-files.md#patches)).
- **Any other release is taken, as an unknown one.** A folder holding
  `Legacy.exe`, `NetworkManager.dll` and `db.pak` whose files match no
  release Reluva knows (by those three and `I AM AN ENGLISH FILE.txt`) is
  still added and imported, said to be an unknown release
  ([systems/game-files.md](systems/game-files.md#recognising-it)).

- **Damaged data is refused, not read on.** A `db.pak` that doesn't
  start `MDPK`, or whose offsets run past its end, is refused, where the
  program checks nothing ([formats/pak.md](formats/pak.md#in-reluva)).
  An ODF `#include` with no name in quotes after it is an error, where
  the program faults on it; an include of a file being read already is
  passed over, where the program would recurse until its stack ran out
  ([formats/odf.md](formats/odf.md#in-reluva)). No game file has any of
  these.

## Bugs fixed

- **An ODF key's blanks are walked back only to its line's start.** The
  program walks back over the spaces and tabs before an `=` with no stop
  (0x62e100), past the line's start on a line of only blanks and `=`.
  No game file has such a line ([formats/odf.md](formats/odf.md#in-reluva)).

## Not yet as the original

- **The game isn't played yet.** Started, it says so. What comes next is
  in [PLAN.md](PLAN.md#phases). In developer mode, *Developer: Native
  Game* starts the native game's skeleton
  ([systems/native-game.md](systems/native-game.md#not-as-the-game-does-it)):
  the campaign's first mission without the shell, the HUD, sound or
  saves; only the crafts the mission orders move, by the program's
  flight and warp, going round only still planets, and without the
  orders a stopped warp gives; the player's ship is flown by the keys
  input.map binds to the flight's channels, but Reluva's own way, the
  program's going through its interface's events; F, Q and the pointer
  are the program's (the crosshair, F's timer and default order, the
  context menu's Scan, Q's warp) only as `stlegacy play -compare`
  replays a hosted run's input: the game window doesn't give the game
  its pointer, the menu isn't drawn and does only Scan, the default
  command orders only a planet's orbit or an enemy's attack, the orbit flown as
  the program's does (within 0.09 in STL12) but for a heading 6e-5 of
  a radian off on 1.1 and 1.2 that its warp after makes up to 1.2
  units, the planets turning by Reluva's own draws but in a comparison; the
  HUD's calls are answered as state (`+0x328`'s count, the objectives'
  screen, the trackers) and nothing of them is drawn; the options' tutorial is on,
  with no way to turn it off but `stlegacy play -tutorial off`; the asteroids don't drift as
  the program's do, and craft with no orders level out and stop,
  without the program's small moves; six
  models' centres are up to a unit from the program's; every interface
  slot it doesn't answer yet gives 0, and with no sound the mission
  waits at its first speech; a cinematic's camera is the program's, but
  what a cinematic does to the teams, the crafts and the interface isn't
  made, nor a skip, and the fade isn't drawn and moves on by the cycles,
  not the frames ([systems/camera.md](systems/camera.md#in-reluva));
  between cinematics the camera is the game camera's, behind the first
  craft of team 1, without its shaking on hits, and the context menu's
  turns to its object two passes early
  ([systems/camera.md](systems/camera.md#in-reluva)); the editor's
  markers are drawn. An object
  the mission spawns isn't drawn, and one removed is drawn until the
  scene starts again; a craft moved to another team (`+0x388`) is left
  with no order, where the program gives it one of its own
  ([systems/native-game.md](systems/native-game.md#not-as-the-game-does-it)).
- **The native torpedoes are Reluva's.** The native game takes a hit,
  recharges shields, repairs and kills a craft as the program does, and
  the AI chooses its beams and pulses, its pulse cannons fire, wait and
  reach, its beams are held and hit, and the weapons system's energy is
  kept, as the program's; but torpedoes fly straight, their hit chances
  are drawn from Reluva's own random numbers and spend no energy, the
  AI fires them whenever they can, and a pulse flies straight at where
  its target was. An enemy is any craft not of team 0 or the firer's.
  `stlegacy play -hosted-hits` gives a comparison the program's hits
  instead ([systems/combat.md](systems/combat.md#in-reluva)).
- **The AI only attacks**, as the program's does by the flyby and the
  cloverleaf ([systems/ai.md](systems/ai.md)); its circle and chase fly
  by instead, and it doesn't wait for, look for or retreat from
  targets. Its draws are taken from the program's generator with the
  hits, which the program also draws from for things Reluva doesn't,
  so they are other draws than the program's but in a comparison with
  `-hosted-draws`. The mission's cloak (`+0x2a4`, `+0x2ac`) is only
  noted, and `+0x288`'s flag does nothing.
- **The crafts' turning is worked in doubles** where the program makes
  its curve in the world's floats (0x4beef0), so a craft's flight can
  part from the program's where a bend is near nothing: in STL12's
  ambush on 1.0 the Enterprise's, from 4,151
  ([systems/native-game.md](systems/native-game.md#flight)).
- **The native game's cycle is a fixed 20 ms**, the menus' fixed step
  (`cfg_MainMenuFakeDtPC`, 0x74df6c), where the single player's is the
  frame's own time, 1 to 200 ms (0x5be5a1 to 0x5be5cb): a run goes the
  same way each time. A slow frame slows the game, at most ten cycles
  between two frames
  ([systems/native-game.md](systems/native-game.md#the-game-cycle)).
- **Patches only over a release Reluva knows.** The official patches go
  only on English 1.0 or 1.1 (and 1.2 on 1.1); on an unknown release
  they're refused, where their setups install over any folder
  ([systems/game-files.md](systems/game-files.md#patches)).
- **Verify Game Files names the missing files it can.** It finds every
  file of the release missing or damaged, but names a missing one only if
  it's one of the four detection knows the game by; others are counted by
  their folder, as the table built in names no file
  ([systems/game-files.md](systems/game-files.md#checking-it)).
- **Maps only as the install has them.** Reluva reads a map in binary
  mode, with a multiplayer description of version 5, not a saved game;
  the program also reads text mode, older descriptions and saved games.
  The install has none of them ([formats/sol.md](formats/sol.md#in-reluva)).

### Effects

Drawn by Reluva's programs in the effects' place
([systems/effects.md](systems/effects.md#not-as-the-game-draws-them)):

- **The shadow map's view takes another up** where the light lies along
  the world's up, where the program's `D3DXMatrixLookAtLH` (0x5803d0)
  would make no view.
- **The specular lookup texture is white:** the program sets it from a
  table by the material (0x56a2e5) whose textures aren't traced.
- **The distortions' mirrored reads are worked out in the shaders**, not
  by the samplers' `Mirror` addressing.
- **The viewer's shadows:** on the Models and Chunks pages each model
  its own map's only caster and its receiver, by the key light, drawn
  when the model is 100 pixels or more on the screen
  ([systems/viewer.md](systems/viewer.md#in-reluva)).
- **A map's scene on the Maps page** ([systems/scene.md](systems/scene.md#not-as-the-game-does-it)),
  by stand-ins for what isn't traced: the shadows cast by the brightest
  directed light (else point light); a point light's colour its
  integers over 255; every object with a model a caster and a
  receiver, none flagged, so a receiver under the cutoff gets no map;
  each model at its first level of detail; maps only for the objects in
  the view; the starfield, the background and objects with no model
  found not drawn.
- **The bright pass reads the scene as drawn that frame.** The program
  reads `3DSceneTexture`, which only its save-the-scene command fills
  (0x5658a0); Reluva copies the scene into it each frame.
- **Two of the chain's lists aren't drawn:** the old glows' (+0x130 of
  the scene) and the one drawn into the bloom target over its
  transparent clear (0x564020), whose items aren't traced; the bloom
  target is cleared as the game clears it and adds nothing.
- **Screen passes sampled half a pixel up and left**, as Direct3D 9
  centres pixels on whole coordinates: an offset of the programs'
  (`EffectInputs::pixelOffset`), not Direct3D's rasteriser.
- **Every program clamps its colours where Direct3D 9's shader models
  would:** a `vs_1_1` shader's colour outputs to 0 to 1, a `ps_1_1`
  shader's results to its range, as Reluva's programs compute in
  floats otherwise *(inferred)*.

## Additions outside the game

- `reluva-tool stlegacy verify`, Verify Game Files from the command line
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)), and
  `release-files`, which makes the table it checks by, and `patch`, a
  patch's files as Reluva takes them out of it
  ([systems/game-files.md](systems/game-files.md#checking-it)).
- `reluva-tool stlegacy pak`, `odf`, `xml`, `headers`, `config` and
  `tables`, which read and check every file of the game's text-like data
  ([systems/game-files.md](systems/game-files.md#reading-the-games-data)).
- `reluva-tool stlegacy spr`, `maps` and `models`, which read and check
  every sprite table, map and model.
- The data viewer, `reluva-viewer`, and `reluva-tool stlegacy pages` and
  `page`: the game's files shown a page for each kind, drawn by Reluva,
  not as the game draws them ([systems/viewer.md](systems/viewer.md)).
- `reluva-tool stlegacy start`, how far the program's start gets in the
  x86 interpreter, and `reluva-tool stlegacy mission`, the missions' DLLs
  run against the game's objects made up: probes, not play
  ([systems/running.md](systems/running.md#in-reluva)).
- `reluva-tool stlegacy run -interface`, a trace of what the missions
  ask the hosted program's interface, and `stlegacy play -interface` and
  `-compare`, the native game's, compared with it call by call; and
  `-hosted-speech`, which gives the native game the hosted program's
  answers to the speech's slots for a comparison, as there's no sound
  yet
  ([systems/native-game.md](systems/native-game.md#the-interfaces-trace)).
- `reluva-tool stlegacy effects`, which holds every effect's techniques
  for every Graphics Detail against Reluva's table of them, the `-gpu`
  and `-detail` of `pages` and `page`, which draw the Models and Chunks
  pages on the GPU at a Graphics Detail, and `bench`, which times them
  ([systems/effects.md](systems/effects.md#in-reluva)).
- The viewer's models and chunks through the effects, lit by two lights
  of the viewer's own, with the glows and the bloom
  ([systems/viewer.md](systems/viewer.md#in-reluva)).
