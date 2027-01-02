# Knights of the Old Republic: routines and a module's start

> **Status:** partial · **Code:** `src/engines/odyssey/world/world.h`, `src/engines/odyssey/world/routines.cpp` · **Checked against:** every module started, with a made-up player · **Confidence:** guessed unless marked

## Overview

A script does everything outside its stack through the program's
routines, numbered as `nwscript.nss` declares them
([ncs.md](../formats/ncs.md#calls-to-the-engine)). The file's comment on
each routine says what it does *(published)*, and Reluva writes them from
those comments. A module's objects ([objects.md](objects.md)) are what
the routines work on. Each object keeps its own variables and a queue of
actions; the game keeps its global variables, the code held for later
([scripts.md](scripts.md)), and the events sent. When a module starts,
its scripts and its objects' spawn scripts run.

How the program runs any of this isn't traced yet: the order of the
start-up scripts, when held code and events run, and how long an action
takes are all Reluva's guesses, kept to what the scripts need to run.

## How it works

### A module's start

The scripts run in this order *(guessed)*, each as the object named:

1. the module's `Mod_OnModLoad`, as the module;
2. each creature's `ScriptSpawn`, as the creature, in the objects' order;
3. the area's `OnEnter`, as the area, with the player as
   `GetEnteringObject()`;
4. the module's `Mod_OnClientEntr`, as the module, with the player
   entering.

Then whatever they leave to do runs, as below.

### What's left to do

Three things wait. Each is done in rounds until none is left
*(guessed)*:

- **The events sent** by `SignalEvent`, in the order sent. An event
  made by `EventUserDefined(n)` runs the object's user-defined script,
  with `GetUserDefinedEventNumber()` giving `n`. That script is
  `ScriptUserDefine` for a creature or trigger, `Mod_OnUsrDefined` for
  the module and `OnUserDefined` for the rest.
- **The held code** due: `DelayCommand`'s after its seconds, as the
  caller; `AssignCommand`'s at once, as the object given, after the
  script giving it ends.
- **Each object's first action.** `ActionDoCommand`'s code runs as the
  object. Every routine named `Action…` queues an action of its own, and
  `ClearAllActions()` empties the caller's queue.

### Variables

- **An object's own:** `GetLocalBoolean` and `SetLocalBoolean` take an
  index from 0 to 63, `GetLocalNumber` and `SetLocalNumber` one that
  `nwscript.nss` says runs "between 0 and 0" *(published)*. Reluva keeps
  any number's index, and a boolean's from 0 to 63.
- **The game's:** `globalcat.2da` names them, with a type each: 809
  `Boolean`, 369 `Number`, 5 `Location` and 2 `String`. A number is
  from -128 to 127 *(published)*; Reluva keeps one as a signed byte, so
  300 is 44.

### The routines written

150 routines are written, 12 of them actions the world runs as their
turn in its queue comes: the doors', items', animations', moves' and
conversations' ([conversations.md](conversations.md#in-reluva)). They cover printing, numbers and strings, the
maths, dice, vectors and locations, objects by tag, position, facing and
distance, events, held code and actions, the variables, the party
([party.md](party.md)), doors' locks ([doors.md](doors.md)), items
([items.md](items.md#in-reluva)), creatures' classes, skills, races,
factions and Force powers, their facing, and what they listen for and
how they die, kept for later. Where a
comment doesn't settle something, Reluva's choice is marked guessed in
`routines.cpp`:

- the trigonometry in radians;
- `GetObjectByTag` in the objects' order, case ignored, an empty tag
  finding the objects without one, such as the player, and never the
  module or the area ([conversations.md](conversations.md)); it,
  `GetWaypointByTag` and `GetNearestObjectByTag` never find one
  destroyed, as the Trask made when he joins is the one `end_trig02`
  sends Carth's call to, after the first is destroyed *(inferred, as
  the call comes in a recording of the game)*;
- a door's or placeable's facing from its bearing, the rest's from
  their orientation, in degrees anticlockwise from east;
- `Random(0)` and an unknown location giving 0;
- `FloatToString` as `printf` formats;
- `GetHasSkill` true for any rank above 0;
- the player at level 1 in the class character creation gave, with
  its skills; any other creature with its template's `ClassList` and
  `SkillList`. `GetHitDice` is the levels added up, as the hit dice
  are one a level *(inferred)*;
- the player human (`RACIAL_TYPE_HUMAN`, 6), as every portrait
  character creation offers is, and of faction 0, `repute.2da`'s
  `Player` *(inferred)*; any other creature of its template's `Race`,
  `SubraceIndex` and `FactionID`, a door or placeable of its `Faction`;
- `GetHasSpell` how many of the Force power or ability the creature
  has, from its classes' `KnownList0` and its `SpecAbilityList`, where
  the comment says only whether;
- `SetGlobalFadeOut` and `SetGlobalFadeIn` covering the screen: what
  was covered held for the wait, then the fade's colour going from none
  to all of it (out) or all to none (in) over its length, evenly, drawn
  over the area and its screens but under the tutorials' windows; the
  comments say only when it starts and how long it takes *(guessed)*. The Endar Spire's entry, `k_pend_area01`, cuts to black,
  plays `01A`, and fades in after 3 seconds over 1.5 *(confirmed)*;
- `PlayMovie` handing the film to the game, which plays it over the
  whole window as it plays the logos', the area waiting, a key or click
  ending it *(guessed)*; the render tool prints `film: <name>` instead;
- `SetReturnStrref` kept, for the map screen's return to the Ebon Hawk;
- the four move actions sending the creature, its next action waiting
  until it's there ([moving.md](moving.md#in-reluva)); without the
  area, as the startup command runs, it's put there at once, short by
  the range asked;
- `SetFacingPoint` turning the creature at once about the up axis, the
  area turning its model, and `SetFacing` likewise to its anticlockwise
  degrees from east, as the comment has them;
- `GetXP`, `SetXP` and `GiveXPToCreature` on a creature's experience,
  none to start, as no template of the game's has any *(inferred)*; only
  kept, as levelling up isn't played yet, and never below 0
  *(guessed)*; `GetIsEncounterCreature` false, as no
  encounter spawns one yet;
- `SetLockOrientationInDialog` and `SetLockHeadFollowInDialog` kept
  for the conversation's turns
  ([conversations.md](conversations.md#turning-to-each-other));
- `SetListening`, `SetListenPattern`, `SetMinOneHP` and
  `SetIsDestroyable` kept on the object, for when something is said
  aloud and creatures are hurt;
- `EffectDeath`, `EffectDamage` and `ApplyEffectToObject`'s instant
  ones, `JumpToLocation`, `ActionJumpToLocation` and
  `ActionJumpToObject`, and `CreateObject`'s creatures
  ([conversations.md](conversations.md#in-reluva));
- `GetLastOpenedBy`, a door's or container's last opener
  ([doors.md](doors.md#in-reluva));
- `CutsceneAttack`, with `GetCurrentHitPoints` and `GetMaxHitPoints`,
  as a conversation's fight
  ([conversations.md](conversations.md#fights-in-a-conversation));
- `GetGender` a creature's template's `Gender`, the player's their
  portrait's `sex`, and `GENDER_NONE` for anything else *(guessed)*;
- `ActionStartConversation`, as its turn comes, and `BeginConversation`,
  at once, starting a conversation, with `GetPCSpeaker` and
  `GetIsInConversation` answering from it
  ([conversations.md](conversations.md)).

`GetExitingObject` gives the
creature a trigger's `ScriptOnExit` is run for, as `GetEnteringObject`
does for `ScriptOnEnter` ([triggers.md](triggers.md)).

## In Reluva

- `World` (`src/engines/odyssey/world/world.h`) holds a module's objects
  and a made-up player, and is the script machine's host. A routine not
  written is counted by name and gives back its type's nothing.
- An action not written is counted when its turn comes and takes a tick,
  1/20 s, Reluva's own. Time passes in ticks, and held code runs at its
  own time within one. That keeps a script that queues an animation and
  then itself again, as the Endar Spire's welding droids' do, to once a
  tick.
- When a module is played after its loading screen (`AreaPlay`,
  `src/engines/odyssey/game/area_play.h`), its world is built and
  started so too, with the player where the IFO puts them, and time
  passes for it as the game runs; the player's place follows them as
  they move, crossing triggers ([triggers.md](triggers.md)). A door
  opened runs its `OnOpen` ([doors.md](doors.md)), and the doors'
  locks, opening and closing by scripts show in the area.
- `reluva-tool odyssey startup <game folder> <module> [seconds]` starts a
  module that way, its player a male soldier with the templates to hand,
  lets the seconds pass, and lists each script run, each fault, and each
  routine not written with its count. The Endar Spire, `end_m01aa`, with
  3 seconds: 343 runs, none stopped, 1,613 calls to 47 routines, 4 of
  them to the 4 not written: `ApplyEffectToObject`, `EffectAssuredHit`,
  and `PlayRumblePattern` and `SoundObjectPlay` from the conversation's
  first line. The area's `OnEnter` starts the opening: the film, the
  fades and Trask's conversation.
- Every one of the 117 modules started the same way, in turn: 14,628
  runs, none stopped, none looping and no global missing; 317,029 calls,
  2,335 of them to 48 routines not written. Since a creature's loop
  plays for the seconds its script asks ([animations.md](animations.md)),
  those that queue a loop and then themselves again, as Dantooine's
  kath hounds do, run less often in the 3 seconds.
- `reluva-tool odyssey scripts` counts the routines the install's scripts
  call: 465 of the 772, 125 of them written.
- `odyssey.unit.scripts` starts a module built in the test: a spawn
  script setting a local boolean, sending itself an event, holding code
  for a second and queuing two animations; its user-defined script; and
  the area's `OnEnter` reading the player entering, queuing code and
  calling a routine not written.

## Sources and checks

- **Where the facts come from:** `nwscript.nss`'s comments on its
  routines and constants *(published)*; `globalcat.2da`; the game's
  scripts, run.
- **How it was checked:** every module started by the startup command,
  the Endar Spire's run kept as a step of the game-files test; the unit
  test. `reluva-tool odyssey mainmenu ... key ms:<n>` at 800 by 600
  printed `film: 01A` and drew the first room black at 100 ms, part
  faded in at 3,500 and 4,000, and clear at 6,000. Nothing here has
  been compared with the program running.

## Open questions

- The order the program runs a module's start-up scripts in, and when
  it runs events and held code: at once, or a frame on.
- How long each action takes, and what one that can't be done does.
- What the routines give where their comments say nothing: angles'
  units, a tag's case, the objects' order.
