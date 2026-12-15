# The Fallen: playing a level

> **Status:** done · **Code:** `src/engines/unreal/game/level_play.cpp` · **Checked against:** the game running in Reluva, and a recording · **Confidence:** from the code unless marked

## Overview

The level's scripts run live with the player logged in, moving and
colliding against the level, steered from the keyboard and mouse and
seen from the game's own camera, cut scenes included.

## How it works

`LevelPlay` (`level_play.cpp`) is a level being played. It starts the
level as above and logs the player in. Then, as real time passes, it
ticks the level in steps of a thirtieth of a second, at most four a
frame: when the scripts can't keep up, the game slows down rather than
falling further behind. The Maps page plays one with Enter:

- **Controls** are the player's input axes and buttons, set each tick
  as the engine sets them from the keys (below). W/S and Up/Down move,
  A/D and comma/period step aside, Left/Right turn, PageDown looks
  down, and dragging the mouse turns
  and looks (`aMouseX`/`aMouseY`, used up by one tick). Space jumps
  (`bExtra1` and `aUp` held, and the `Jump` exec function called once).
  C crouches, as the game binds it to `Duck` (`bDuck` held and `aUp`
  down). Ctrl fires (`bFire` and `Fire`). The number keys call the exec
  functions the game binds them to (`[Engine.Input]` in User.ini, else
  DefUser.ini: 2 is `Rifle`, 0 `HolsterWeapon`).
- **The camera** is where the game puts it: the page calls the player's
  `PlayerCalcView` each frame, as the engine does before drawing. The
  Fallen's is third person, and all script: `CTVE_Camera.CameraAI`
  follows the player, swings aside as they run and pulls in out of
  walls, and follows the cut scenes' directors. With it come the field
  of view (`FovAngle`) and the HUD's letterbox. When the camera is
  ahead of the player, `CameraAI` writes its direction with the yaw
  turned round and the pitch past straight up (`Pitch = 98304 −
  Pitch`). So the page takes the view's facing from the rotation's
  direction, not its yaw and pitch alone, which would look straight
  down.
- **What's drawn** is the level's actors as their properties are now,
  read each frame (`LevelPlay::look`, through each class's property
  slots, found once):
  - Meshes where they stand, turned, scaled, in their render style
    (modulated: the player's floor shadow, a `CTV_Shadow` quad), posed
    where their animation is (`AnimFrame`, below). A character's
    animation from the shared sets is borrowed the first time it plays
    one its mesh lacks (the run, `runf`). While tweening into an
    animation, it's drawn blended from the frame the tween began at to
    the animation's first.
  - Sprites.
  - Movers where their scripts have moved them.

  Lighting is the level's lightmaps, as worked out when it loaded.

While playing, V lets the camera loose: the keys fly it round the level
as it plays on, the player standing, and V again gives it back to the
game.

### The player's input

`ScriptLevel::controls` (forward, strafe, turn, look up, each −1 to 1)
is what the keys would say. During play a key does what the game's own
[Engine.Input] binds it to, read at the press: the key is named as the
game's Console names it (its `KeyEvent`'s EInputKey enum, `IK_` taken
off), a movement, jump, duck or fire binding (read through the aliases)
holds that action until the key comes up, with Jump and Fire's exec
functions called on the press, and any other binding runs as the engine
would run it (`Button`s held, exec functions called; `Axis` commands
other than the movement ones do nothing). A key whose action the
launcher has moved does nothing; an unbound key is left to the developer
viewer's keys. Escape always opens the game's menu. The launcher's
default bindings (`LevelView::inputActions`) stand in only for a key
the game doesn't name. The free camera flies with its own keys. Whether those defaults are DefUser.ini's own is checked by the
`bindings` gamedata step ([TESTING.md](../TESTING.md)). The English
Windows release's DefUser.ini binds keys to aliases, not to commands:
W `MoveForward`, S `MoveBackward`, A `StrafeLeft`, D `StrafeRight`,
Left `TurnLeft`, Right `TurnRight`, Up `MoveForward`, Down
`MoveBackward`, Space `Jump`, C `Duck`, Ctrl `Fire`, comma and period
strafe, PageDown `LookDown`; E is `LookAround`, Q `Strafe`, V `Walking`,
F unbound and `LookUp` has no key. Beside the keys it binds the keypad,
the mouse and the joystick: NumPadPeriod `Duck`, GreyPlus `NextWeapon`,
GreyMinus `PrevWeapon`, LeftMouse `Fire`, RightMouse `AltFire`,
MiddleMouse `HolsterWeapon`, MouseWheelUp and Down `SelectNextWeapon`
and `SelectPrevWeapon`, Joy1 `Fire`, Joy2 `Jump`, Joy3 `AltFire`, Joy4
`Duck`, Joy5 `NextWeapon`, Joy11 to 13 `InventoryPrevious`,
`InventoryActivate` and `InventoryNext`, and the hat (JoyPovUp, Down,
Left, Right) `SwitchWeapon` 8, 5, 7 and 6; the mouse's and joystick's
axes drive `aMouseX`/`aMouseY` and `aBaseY`, `aStrafe`, `aTurn` and
`aLookUp`. The launcher's defaults are all these but the hat and the
axes (seen December 2026, from the `bindings` step's listing of the
game's DefUser.ini), the joystick's JoyN as `joybutton:N−1`.

Playing, the keypad's keys reach the game as the other keys do, as
Windows' virtual keys (0x60 the keypad's 0 to 0x6F its slash, as the
console names them). The right and middle mouse buttons, the wheel, the
first player's joystick buttons and its hat run what the game binds
them to, by those names; the left button stays the drag that looks, so
its `Fire` isn't run ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).
A button the launcher has given an action of its own is that action's.

The aliases' commands, as DefUser.ini spells them (spaces doubled in
places, speeds as `+300.0`):

| Alias | Command |
|---|---|
| MoveForward / MoveBackward | `Axis aBaseY Speed=±300.0` |
| StrafeLeft / StrafeRight | `Axis aStrafe Speed=∓300.0` |
| TurnLeft / TurnRight | `Axis aBaseX Speed=∓150.0` |
| LookUp / LookDown | `Axis aLookUp Speed=±100.0` |
| Jump | `Button bExtra1 \| Jump \| Axis aUp Speed=+300.0` |
| Duck | `Button bDuck \| Axis aUp Speed=-300.0` |
| Fire | `Button bFire \| Fire` |
| AltFire | `Button bAltFire \| AltFire` |
| LookAround / Strafe / Walking / Sneaking | `Button bLookKey` / `bStrafe` / `bRun` / `bSneak` |

Each alias besides the movement ones is a launcher action of its own
(`look_around`, `strafe`, `walking`, `sneaking`, `alt_fire`, `center_view`,
`next_weapon`, the inventory and phaser-frequency keys, `show_objectives`,
and the unbound `activate_hint`, `activate_translator`, `free_look`,
`look`, `look_toggle` and `view_team`), with the keys above as defaults.
So is each exec command bound straight to a key (seen December 2026):
the digits 0-9 holster and pick the weapons (`HolsterWeapon`,
`PhaserOrBatleth`, `Rifle`, `Mines`, `GrenadeLauncher`,
`CardassianDisruptor`, `M4Rifle`, `Shockblade`, `PlasmaThrower`,
`EMPulseRifle`), H `UseHealthItem`, F1 `Communicator`, F2 and T
`Tricorder`, F3 `FlashLight`, F4 `Breather`, F5 `QuickLoad`, F6
`QuickSave`, F8 `SkipLevel`, F9 `SShot`, F10 `ToggleHidden`, F11
`Brightness`, Backspace `RestartLevel` and Tab `Type`; `PrevWeapon`,
`SelectNextWeapon` and `SelectPrevWeapon` are actions with no key.
Escape (`ShowMenu`), Pause and Delete (`DeleteFile | LookUp`, a compound
no action matches) stay native.
Pressing one runs the game's alias or command as a key bound to it would (`Button`s
held while down, exec functions on the press). In play these keys take
precedence over the Maps page's viewer keys, except that with developer
keys V still lets the camera loose and Enter still ends play.

With native synchronization turned on for the target in the launcher
(`FallenBindingAdapter`, `game/native_bindings.cpp`), the launcher's
bindings and the game's own [Engine.Input] are kept in step as play
starts and after it ends, through the shared coordinator. A key's
binding is an action's when it is that action's expression (the
movement aliases, the command actions' commands; case and outer spaces
aside) or, for movement, jump, duck and fire, when it does what the
action does. Keys are named by the game's Console from their EInputKey
codes: letters, digits, F1-F12, the arrows, Space, Enter, Tab,
Backspace, Insert, Delete, Home, End, Page Up and Down, comma, period,
minus, equals, slash and the brackets. The keypad (NumPad0-9,
NumPadPeriod, GreyPlus, GreyMinus, GreyStar, GreySlash), the mouse's
buttons and wheel (LeftMouse, RightMouse, MiddleMouse, MouseWheelUp,
MouseWheelDown), the joystick's buttons (Joy1-Joy16, `joybutton:0` to
`15`) and its hat (JoyPovUp, Down, Left, Right) go by those names
instead (`inputButtonTokens`), each taking part only if the Console's
enum has it. The game's one Shift, Ctrl and
Alt are both of the launcher's, so a launcher list must hold both or
neither to be written. The keypad's Enter is the game's Enter, so it
can't be written; nor can player 2's joystick or a pad's named buttons.
The mouse's and joystick's axes are kept as the game has them, and a key
or button bound to anything no action is (Escape, Pause, Delete, the
hat's `SwitchWeapon`s) can't be given one. Writes go to the player's own
User.ini in Reluva's settings folder, a key the game's files give its
binding getting an entry of its own there, as one checked transaction
(`Vm::beginInputTransaction`). The actions both sides then agree on are
left to the game's bindings in play.

Jump and Fire name themselves: inside their own alias they are the exec
functions. Alias slots 31-39 hold `(Command="",Alias=None)`. The look
action drives `aLookUp` at the look aliases' speed, 100.

Each tick `ScriptLevel` sets the input axes the way the engine does from DefUser.ini's bindings, 20 times their speeds as UE1's
input scales a held key: `aBaseY` ±6000 for `MoveForward` (Speed 300),
`aStrafe` ±6000, `aBaseX` ±3000 for `TurnLeft`/`TurnRight` (150),
`aLookUp` ±2000 (100), and the rest 0. Walking caps its acceleration, so only
turning and the scripts' own factors (climbing) feel the scale; at 1x
the keys turned 20 times too slowly and ladders climbed at 6 a second. Then come `PlayerInput` and `PlayerTick`. The
Fallen's scripts work out the rest:
- `CTVE_PlayerPawn.PlayerInput` turns `aBaseY` into `aForward` and
  `aBaseX` into `aTurn`. It zeroes them all while the HUD's letterbox is
  up, in a cut scene.
- `PlayerWalking.PlayerMove` takes 0.4 of them for the acceleration (a
  walk: 96 units a second).
- `UpdateRotation` turns her.

`reluva-tool unreal run` reports what moved on each map. A test harness
walking a player forward, turning, forward again, then strafing, on
TrainingRoom, M01_KiraL2, M03_WorfL1, M04_SiskoL1 and M01_KiraL1A after
its opening: she walks, turns, stops at walls and in corners, slides
along them, steps down off slopes, and doesn't leave the level.

## In Reluva

`reluva-tool unreal play` plays the page without a window, through a
software renderer (`engines/unreal/tools/soft_renderer.cpp`: textured, depth tested,
blended triangles, enough to see a frame), driven by steps:
`play`, `wait <s>`, `hold <key> <s>`, `down`/`up <key>`, `press <key>`
(letters, `left` `right` `up` `down`, `space`, `enter`, `escape`, `f1`...),
`travel <url>` (as the game's `ClientTravel`: "CM_SpaceStation/intro",
"?load=QuickSave.dsa"), `saves <dir>` (where games are saved),
`savegame <name>` (saved now: `QuickSave`, else the next `Save<n>`),
`wav <file>` (the sound heard since the last, mixed offline), `sounds`,
`watch <actor>` (the camera let loose in front of a live actor),
`teleport <actor> <dx> <dy> <dz> <yaw>` (the player put by an actor,
facing yaw degrees, falling), `where` (the player's place, velocity,
state, physics and animation), `actor <name>` (a live actor's place,
state, collision and look), `lines` (the dialogue lines said so far),
`view` (the game camera's place, turn and field of view, and whether
it's in solid), `prop <actor> <property>` (a live property as text, a
struct's fields listed), `console <command>` (as the player types it: `set
DS9_FederationPhaserRifleAmmo AmmoAmount 20`),
`drag <dx> <dy>`, `click <x> <y>`, `shot <file.ppm>`. Checked that way:
- **M01_KiraL2:** Kira runs down the stone corridor from behind, the
  camera swinging to her side, and turns into the wall with the camera
  pulled in beside her.
- **M04_KiraL1:** she rides the lift down from her start and stands in
  the turbolift.
- **M01_KiraL1A:** the opening's directors fly over the monastery
  bridge, then follow her and a monk, letterboxed.

**Speed** (`unreal play`, 20 s of play, 600 frames; November 2026). `unreal play`
prepares each frame for drawing as the Maps page does: it poses, lights
and uploads the characters and runs the HUD. Only the drawing itself is
left out.
- M10_WorfL1A, the slowest map, takes about 12.5 to 15 s; M03_KiraL2
  about 5 s.
- The scripts alone (`unreal run -all`, no drawing at all) take 128 s for
  all 74 maps. The slowest is M11_WorfL1, at 2.9 s for its 20 s.
- What's done for it:
  - **Fire, water and the other procedural textures** tick only when
    they're drawn, as UE1's do. Engine.dll's `UTexture::Update(Time)`
    ticks a texture by the time since it last updated, and the renderer
    gets each texture it draws through `UTexture::Get`, which calls it.
    The Maps page notes which textures each frame draws
    (`TextureUseRecorder`) and ticks only those.
  - **The water texture's step and slopes** read their rows directly,
    without a modulo for every cell. The picture is the same.
  - **Packages are read whole at once.** Read a byte at a time through
    stream iterators, they would take a fifth of a level's start.
  - **Answers kept:**
    - `VmObject::find` with a string literal remembers its slot for each
      class.
    - The level's walls between a light and an actor (`wallBetween`) are
      remembered for the same two places, since the BSP doesn't move. A
      character standing still asks it of every light each frame.
  - **The overlay:** only the rows drawn on the frame before are
    cleared, not all 2.7 MB of it.
- What's left most, from callgrind on M10_WorfL1A:
  - Posing, lighting and uploading the characters for drawing: about
    half, the IK's reaches (worked out twice a tick for each character
    holding a gun) among it.
  - The HUD's scripts: a tenth.
  - The viewer's own text box: a tenth.
  - Sounds decoded from MP3 the first time each is heard, and meshes
    read as they first come into view: once each.

For the biggest maps' ticks, profiled on M03_KiraL2 (callgrind, then
stack samples later in the run; 20 seconds of play in about 10.7 s):
- The moves' loops (blocking, touching, traces) go through only the
  actors that collide with actors: a list made each tick (again when
  `SetCollision` changes one), not all 4,000. Traces read the classes'
  collision slots rather than asking `isA` by name.
- Movers far from a move are passed over by their brush's bounding
  sphere before the costly test in their own space. That also matters
  for a flat mover brush (a force field's sheet), which makes a BSP of
  one plane, solid all the way behind it: without it, CM04_Lab refuses
  301 placings 2000 units from one. Overlaps are also kept inside the
  brush's box.
- Names are lower-cased on the stack; a struct's properties are found by
  an index; a native's code, whether a function is `&&` or `||` and
  whether it has out parameters are found once; frames make their
  temporaries' list only when needed; vectors are written in place;
  values copy their string and fields only when they have them.

The effects' and Core's random numbers start again with each level, so
a map runs the same alone or in `unreal run -all`.

## Sources and checks

- **Where the facts come from:** the engine's input as set up in
  DefUser.ini and User.ini, and the game's own scripts (its camera).
- **How it was checked:** with `reluva-tool unreal play` (above), and
  against a full playthrough's recording
  ([research/playthrough.md](../research/playthrough.md)).
