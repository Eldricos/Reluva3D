# Evil Under the Sun: characters' heads, eyes, faces and poses

> **Status:** partial · **Code:** `src/engines/awe/game/scene_page.cpp` (`bodyVerb`), `src/engines/awe/game/actor.cpp` (`playOn`, `turnHead`), `src/engines/awe/game/animator.cpp` (the layers) · **Checked against:** the code (`euts.exe`), the English install's scenes and dialogue event files · **Confidence:** from the code unless marked

## Overview

Orient Express turns a character's head with `turn` and its eyes with
`look`. Evil Under the Sun drops both for five verbs, used in nearly
every line's events: `head`, `eyes`, `face`, `pose` and `home` (1,562,
697, 1,341, 904 and 148 uses in the scenes and events).
Each plays on a layer of its own over the body: slots 4 (head), 5
(eyes), 6 (face) and 7 (pose) of the character's animation object, laid
over the body in that order (`0x429b04`). The game's model files carry
the animations: `HeadLeft`, `EyesLeft`, `fAngry`, `aCross` and the like.

## How it works

### Options

`w=` (a weight) and `t=` (seconds) may follow the words. A consumed
option is blanked, so the words around it read as if it weren't there
(`0x442360`).

### `head`

`0x442360`, by its words:

| Words | What |
|---|---|
| `up`, `down` | `headup`, `headdown` at `w=` (0.5 if none; more than 1 is 0.99) |
| `<n> <n> [up\|down]` | toward the grid cell's centre (`0x4428d0`) |
| `home` | the head's animation eases out over `t=` (each its own if none) |
| `<name> [up\|down]` | toward the first object whose name starts `<name>_model` (`0x437850`), a character |
| `<degrees> [up\|down]` | that many degrees from the body's heading, more to its left (`0x442930`) |

The turn itself (`0x442620`) is Orient Express's: the shorter way round,
`headleft` or `headright` (with `up` or `down` added) at a weight of a
degree in 90 counted until within 2 degrees (30 counts 29), at most 45;
within 2 degrees of the body nothing changes. It eases in over `t=`, else 0.25 seconds, not 0.5; `w=` has no
effect on a turn.

### `eyes`, `face`, `pose`

`eyes <dir>` plays `eyes<dir>` (`eyesleft`), `face <name>` and `pose
<name>` the name as written (`fangry`, `across`); each at `w=` (0.99 if
none). What played on the layer eases out over `t=` (each its own if
none), then the new one eases in over `t=` or 0.25 seconds and holds
(`0x442190`, `0x442210`, `0x442290`, through `0x42c240`). `face home`
and `pose home` play nothing new; `eyes home` asks for `eyeshome`, which
no model has, to the same effect.

### `home`

`home all`: every character's head, eyes, face and pose (`0x4381c0`);
`home eyes`, `home face`, `home head` that one; anything else, all four
of the character's. `t=` is the ease out. `home pose` hands the face's
routine the name `pose` (`0x40b429`): the face goes home and the pose
stays. Reluva does the same.

### `anim`

`anim <name> [loops] [w=weight] [t=seconds]` (`0x40d3ec`), not Orient
Express's `anim <name> [weight] [loops] [ease]`: any word holding `w=`
or `t=` is that option, read from its third character (`0x43fb40` looks
for it anywhere in the word); any other is the loops. Without them, one
loop at 0.99, easing in over 0.25 seconds (`0x404d70`). It waits for the
end as Orient Express's does (`0x405260`); `anima` doesn't. Gestures
still playing ease out over 0.25 seconds first (`0x404ae0`, over 15
slots; Orient Express's `0x4048f0` 0.3 seconds over 10). The same
routine runs as a line starts (`0x4048e0`). A weight of exactly 1,
which no script uses, plays it as the body's base (slot 0, `0x404ec9`).

A talking idle that another replaces eases out over its own ease in
(`0x404588`, an ease of 0: `0x42bea0` then takes the slot's own);
Orient Express's over 0.3 seconds (`0x4043af`).

### Hidden, and where it comes back

`hide` and `show` find their object as Orient Express's do: the first
in the scene whose file has the word in it, in any case (`0x40b22b`
calls `0x437750`, which tests each object's file at +0xd4 with
`0x43fb40`). So `hide will` hides `models\will\will_model.gr2`; 10 of
the 16 names hidden in the scenes and conversations are a character's
short name like this.

Leaving a scene keeps where its characters stand (`0x441990`, as Orient
Express's `0x4409e0`), but only those shown: `0x44193f` tests +0xd04
first, which Orient Express doesn't. One hidden there comes back where
the scene's file puts it. Will, in act 4, walks off through the
garage's back door at (900, −660) and hides; when `talk 4wjhg02 a`
brings him back, he stands at (265, −390) again, on the screen, where
Poirot can click him for the ride to the island.

The kept positions are a table of scene, character file and position,
in the game's state object (`0x499da4`):

- **Written** on leaving a scene, for those shown (above), and on saving
  a game: `0x413d80` calls `0x4251c0`, which for every scene still held
  calls `0x437ea0`, which writes every `NPCX` (`0x441990`), shown or
  not. The table goes into the save and comes back from it (`0x414cc4`
  calls `0x413910` for each entry read).
- **Not written** while a save loads: its reader sets the state's
  +0x2c0, `0x413910` writes nothing while it is set, and the `load` that
  ends loading clears it (`0x423c9b`).
- **Read** on entering a scene (`0x441620` with 1), after the walk
  point: `0x441560` puts a character with walk points at the one with
  the number the scene was entered by, and then the table isn't read
  for it. Failing that, it is put at its first walk point and the
  table, if it has an entry, moves it (`0x413a10`). A follower never
  uses the table (`0x441000`); the player's entry is removed once used
  (`0x413870`).

So a save made after Will hid holds him at the back door, but he comes
back in by his walk point: the garage is entered from
`Leather.Garage_Interior01` by `scene leather.garage_interior02 1`, and
Will's one walk point is number 1, at (265, −390). A longplay of the
English release shows the same: once the engine is mended, Will meets
Poirot outside the village garage, and when Poirot goes back in, Will
stands by the red car to be asked for the ride.

### While dialogue fast-forwards

`eyes`, `head` and `face` are logged and skipped (`0x40a9ab`).

## In Reluva

`Animator` has two more layers, `kFace` and `kPose`, laid over the body
after the head and eyes. `Actor::playOn` is the eyes', face's and
pose's routine; `turnHead` and `headAnimation` take the ease. The verbs
are read in `ScenePage::bodyVerb`; `anim`'s words by
`GameInfo::animOptions`, which also puts an `anim` at a weight of 1 in
the base's slot. `GameInfo::gestureEase` (0.25) and `talkIdleEase` (−1,
their own) reach the actors by `Actor::setEases`.

`ScenePage::showObject` takes an object's own name or file first (for
`hide this`), then the first file with the word in it.
`GameFlow::keepsShownPlaces` keeps the places of shown characters only.
A save keeps every character of the scene, shown or not
(`ScenePage::captureSave`), and entering by a walk point's number puts a
character there before any kept position (`ScenePage::load`).

`Animator::setLayerRules` (`GameInfo::animationSlots` 15,
`summedLayers`) gives the 15 slots and the layers laid on as below.

### The layers over the body

Each layer above the body (head, eyes, face, pose) is sampled on its
own and laid over the body (`0x429b04`). Orient Express goes by the
layer's strongest slot: its mask, times its weight over its ease time.
Evil Under the Sun:

- **Weight:** the sum over the layer's slots of each one's eased weight,
  times the weight it was played at when that is under 1 (`0x429b28`).
  The sum is capped at 1, and a layer at 0 is skipped.
- **Mask:** 1 on every bone the layer's latest animation has a track
  for, and 0 elsewhere. It is made again at each play onto the layer
  (`0x42c500`, from `0x42c4df`).
- **The layer's own pose:** each animation is sampled with no mask of
  its own (`0x42c40e`). The install's head animations have one track,
  `Bip01 Head`, so only the head moves.

## Sources and checks

- `euts.exe`'s code at the addresses above.
- The verbs' uses counted with `script-check` and from the event files.
- `tests/engines/awe/unit/characters.cpp`: a face and the eyes played,
  the face sent home; a gesture easing the last out over 0.25 seconds,
  one at a weight of 1 in the base's slot; two head turns at 0.5 summed
  to a full turn, fifteen slots.
