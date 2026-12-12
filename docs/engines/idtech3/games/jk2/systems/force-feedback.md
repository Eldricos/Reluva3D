# Jedi Outcast: force feedback

> **Status:** done · **Code:** `src/engines/idtech3/jk2/immersion_forces.cpp`, `src/engines/idtech3/formats/ifr.cpp`, `src/backends/platform/sdl3/sdl_controller.cpp` · **Checked against:** `jk2sp.exe` 1.03's and `IFC22.dll`'s code; the `fffx/` files · **Confidence:** from the code unless marked

## Overview

Single player gives forces to a force feedback joystick, wheel, pad or
mouse: the saber, weapons, landing, damage, Force powers, the menus.
Multiplayer has none.

Up to 1.02a it's Elite Force's system: 32 effects built into the engine
and played by number ([stvef's page](../../stvef/systems/force-feedback.md),
which gives both programs' addresses). The 1.03 patch replaced it with
Immersion's `IFC22.dll`: effects are named by path
(`fffx/weapons/saber/saberon`) and read from Immersion Studio projects
([ifr.md](../../../formats/ifr.md)) in `assets2.pk3`'s `fffx/`. This
page is 1.03's; addresses are `jk2sp.exe` 1.03's.

## How it works

### Starting and stopping

- **Started** as the client starts its parts (`CL_StartHunkUsers`,
  0x409a26), after the sound and before the menus: `CL_InitFF`
  (0x4b1220) creates `use_ff` and starts it if that's set, else shuts it
  down. It's shut down again in `CL_FlushMemory` (0x408a10), so it
  starts over at **every level load**, and at `vid_restart` and quit.
- **Start** (`FF_Init`, 0x4b18e0, and the system's 0x4c24b0): the cvars
  below (registered only the first time), `ff_stopall` and `ff_info`;
  then `fffx/fffx.cfg` is read, a set of effects chosen for each device,
  and `ff_channels` read. It fails if no device got a set. Last,
  `fffx/player/shake` is registered on channel 4 as the shake's handle.
- **Devices** (0x4bdeb0) print `Feedback devices:\n`, then
  `%d) %s\n` with each one's product name.

### Cvars and commands

| Cvar | Default | Flags | |
|---|---|---|---|
| `use_ff` | `"1"` | archived | 0 mutes every call, looked at each time |
| `ff_ensureShake` | `"1"` | temporary | the shake ensures rather than restarts |
| `ff_developer` | `"0"` | temporary | prints each call's outcome, and parse errors |
| `ff_channels` | `"0,0;1,0;2,0;3,0;4,0;5,0"` | archived | which device takes each channel, read at start |
| `ff_delay` | `"40"` | archived | each effect's start delay |

`js_ffmult` (`"3.0"`) is still registered with input (0x4400ad), and
never read.

- **`ff_restart`** (0x408f00): running, starts again keeping every
  handle's number (the names registered again in order; on failure, shut
  down). Not running, it restarts the video (or the menus), which starts
  force feedback afresh.
- **`ff_stopall`** (0x4b21a0): `stopping all effects\n` or
  `failed to stop all effects\n`.
- **`ff_info`** (0x4b21d0) takes `devices` (`[initialized devices]\n`,
  `%d) %s\n`), `channels` (`[available channels]\n`, then per channel
  `%d) %s  devices:` with ` %d` for each device, and `\n`) and, with
  `ff_developer`, `effects` (`[registered effects]\n`, `%s...\n` per
  device, `%3d) "%s" channel=%d\n` per effect as `set/file.ifr/effect`,
  then `Failed Registrants...\n` the same way). Without `ff_developer`,
  `effects` is taken and says nothing. With none, the usage:
  `Usage: ff_info [devices] [channels]\n`, or with `ff_developer`
  `Usage: ff_info [devices] [channels] [order] [files] [effects]\n`,
  though `order` and `files` aren't taken. Anything else:
  `invalid parameters:`, ` %s` each, then the usage.
- **With `ff_developer`**, the calls print `FF_Play: "<name>" `,
  `FF_Stop`, `FF_StopAll` and `FF_Shake: intensity=%d, duration=%d `,
  each followed by `[SUCCEEDED]\n` or `[FAILED]\n`.

### `fffx/fffx.cfg`

Parsed at 0x4b61a0 into two blocks; any other word at the top fails it
all.

- **`ffdefaults { <tech> { <type> <set> ... } ... }`**: for each
  technology (IFC's device technology: 2 full force feedback, 4
  vibration, 1 other), the set for each device type (1 other,
  2 joystick, 3 wheel, 4 pad, 5 and 6 mice). Numbers are read with
  `%d`, so `2.fff` is 2. Order matters: the first that fits wins.
- **`ffsets { <set> { includes { ... } devices { ... } } ... }`**: a
  set's included sets, and the product names that use it.
- With `ff_developer`, errors print `Parse error: %s\n%s\n%*c\n` (the
  message, the line, a caret under the word): `TechType fields should
  begin with integers`, `Redefinition of TechType index`, `DeviceType
  field should begin with an integer`, `Redefinition of DeviceType
  index`, `Invalid set parameter. Should be 'includes' or 'devices'`.

**Choosing a device's set** (0x4b7010): the set naming its product
exactly (the last by name, if more do); else the first technology the
device has whose table has its type. Then the sets it includes, depth
first: that's the order names are looked for in. 1.03's file gives
joysticks `fffx/joystick` and everything else `fffx/zmouse`, which
includes `fffx/ifeel` (named for two Logitech mice).

### Names and handles

- **Looking a name up** (`FFSet::Register`, 0x4ba0c0), in each set in
  order: the leading folders the name shares with the set's are left
  off (`fffx/weapons/saber/saberon` against `fffx/joystick` gives
  `weapons/saber/saberon`); then from the last `/` back, the part before
  is the project (`.ifr` added) and the rest the effect:
  `weapons/saber.ifr`'s `saberon`, then `weapons.ifr`'s
  `saber/saberon`. Each project is read once per set; a missing or bad
  one is remembered as none. With `ff_developer`: `...Adding file
  "%s"\n`, `...Corrupt or invalid file: %s\n`.
- **A new effect's start delay** is set to `ff_delay` (as IFC's
  compounds: the earliest part to that, the rest moved with it). IFC
  takes it as **microseconds** (IFC22 0x10008c30 passes it on as is).
- **Registering** (call 39, 0x4b1b00) gives 0 with force feedback off,
  not started, or an empty name; else a handle, never 0, even for a name
  not found: the same handle for the same effects on the same channel;
  a name not found gets the handle it failed with before, whatever the
  channel, else a new empty one. A channel outside 0-6 is 7, which no
  device takes. Bad handles are entry 0, which has nothing.
- **Channels** (0x4b5230; names at 0x4fe244): 0 `FF_CHANNEL_WEAPON`,
  1 `MENU`, 2 `TOUCH`, 3 `DAMAGE`, 4 `BODY`, 5 `FORCE`, 6 `FOOT`.
  `ff_channels` is `;`-separated `channel,device[,device...]`; bad or
  repeated ones skipped. By default the foot channel has no device, so
  footsteps never play. Channels only route: no limits.

### Playing

- **Start** (0x4bd5ca): not until the earliest part's start delay has
  passed since it last started, the delay counted against Windows'
  tick count in ms. So with `ff_delay` 40, an effect can't start again
  within 40 ms *(inferred)*. Each part plays as many times as the
  project says.
- **Ensure playing** (0x4bd690): nothing if all its parts are playing,
  else starts them all. **Stop** stops each; **stop all** (0x4be070)
  stops every project's effects.
- **Each frame** (`FF_Update`, 0x4bf1b0, after the sound): the plays
  asked for are played, each handle once however many times it was
  asked (0x4bf440); loops not asked for this frame are stopped, new ones
  started and marked playing even if they failed (0x4bf1e0). Pauses,
  menus and cinematics do nothing special; loops stop when the client
  game stops asking.

### The client game's calls

1.03 has six (handler 0x401570; [sp-interface.md](sp-interface.md)):

| Call | | |
|---|---|---|
| 35 | play(handle, client) | queued to the frame's end; only for client 0 or -2 (0x4b1260) |
| 36 | stop(handle, client) | at once (`FF_Stop`, 0x4b1f80), the same test |
| 37 | stopAll() | `FF_StopAll`, 0x4b1f10 |
| 38 | shake(intensity, duration) | `FF_Shake`, 0x4b2040 |
| 39 | register(name, channel) | returns the handle |
| 40 | loop(handle, client) | wanted this frame; asked again each frame |

The others return 0. The game module puts effect names in
configstrings 522 on (`"%d,%s"`, channel and name; `G_FFIndex`,
0x200bdbe0) for the client game to register.

**The shake** changes the shake effect's duration and gain, then plays
it (ensuring, with `ff_ensureShake`). As IFC's compounds do, each part
is moved by the difference from the largest (each part's duration by
the new duration less the longest, its gain by the new gain less the
strongest), the envelope's times scaled with the duration. The client
game (`CGCam_Shake`, 0x20023200) gives intensity × 625 (0-10000) and the
duration in ms, but IFC takes it in µs (IFC22 0x10008bb0), so a
1000 ms shake lasts 1 ms *(inferred)*.

### The menus

The menus' `itemFocusForce` (1.03's menus: `fffx/interface/menuroam`)
plays as an item takes the focus, an item's own `focusForce` in its
place (0x4a1dc4); `ffplay <name>` in a script (0x49ca40) plays one.
`menuEnterForce`, `menuExitForce` and `menuBuzzForce` are read too but
1.03's menus don't use them. They go on the menu channel, queued like
the client game's plays, with no client test (0x4a4390, 0x4a4380).

## In Reluva

`jk2::ImmersionForces` does it with the same names, handles, channels,
commands and messages. The single player page uses it when the game
has `fffx/fffx.cfg` (1.03 and on), else `raven::FeelForces`; it starts
it before the menus and at each level load, runs it each frame, and the
menus' `itemFocusForce`, `focusForce` and `ffplay` reach it.

The one device is the controller `System::readGamepad` gives, when it
can take forces. IFC's kind for it: full force feedback, or vibration
for a pad that only rumbles; a joystick, a wheel, else a pad
*(inferred)*. Each part becomes a `GamepadEffect`: levels times the
part's gain over 10000, µs as ms. The SDL backend plays them as haptic
effects, or as rumble on a pad that only rumbles.

## Sources and checks

- **Where the facts come from:** `jk2sp.exe` 1.03's code at the
  addresses above; `IFC22.dll`'s for how it takes the values; the
  menus and `fffx/` files in 1.03's `assets2.pk3`; Jedi Academy's GPL
  source (`code/ff/`) as a guide to the shapes of IFC's compounds, not
  copied.
- **How it was checked:** Reluva's reader against all 79 `.ifr` files
  1.03 has; unit tests (`idtech3.unit.input`, "immersion forces"). Not
  checked on a force feedback device against the original.

## Open questions

- How IFC sees a controller's technology and type; Reluva's choice for
  pads and joysticks is inferred.
- Whether the start delay and shake's duration really are taken as µs
  by every device (read from IFC22's code, not seen).
