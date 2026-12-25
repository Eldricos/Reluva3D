# Star Wars Battlefront: vehicles, guns and recharge droids

> **Status:** partial · **Code:** `src/engines/zero/battle/vehicle_class.cpp`, `src/engines/zero/battle/vehicle.cpp`, `src/engines/zero/battle/riding.cpp`, `src/engines/zero/battle/fixtures.cpp`, `src/engines/zero/battle/computer_riders.cpp` · **Checked on:** English 1.0, every class of vehicle, and every map · **Confidence:** confirmed unless marked

## Overview

What soldiers ride in, the guns fixed on maps, and the droids that heal
and rearm: how each moves, aims, comes to a map and breaks. The settings
are [classes](../formats/classes.md).

## How it works

### Kinds

| Base class | What it is | Moves by |
|---|---|---|
| `hover`, `commandhover` | Speeders, tanks, the MTT | Springs, or a ray down (0x473250) |
| `flyer` | Fighters, bombers, gunships | Speed and turning (0x465650) |
| `walker`, `commandwalker` | AT-ST, spider walker, animals, AT-AT, AT-TE | Its own animations (0x499da0) |
| `armedbuilding` | Fixed guns | Nothing |
| `powerupstation` | Recharge droids | Nothing |
| `commandarmedanimatedbuilding` | The Gungans' fambaas | Stands, with animations |
| `trap` | Endor's logs that swing at an AT-ST | An animation, once set off |
| `animatedprop` | Bespin's carbonite lift | An animation, as somebody comes |

### Hovers

- With `AddSpringBody`, balls hold it up, each on a spring of
  `BodySpringLength`. Without, it's held `SetAltitude` over what's below.
  Water holds it up as ground does.
- It speeds up by `Acceleration` and slows by `Deceleration`. `Traction`
  says how soon it goes the way it points. It turns by `SpinRate` standing
  and `TurnRate` at full speed.
- A spring's push turns it, by `BodyOmegaXSpringFactor` and
  `BodyOmegaZSpringFactor`: positive is the nose down. Without them it's 1
  away from the side the ball is on, or nothing for a ball in the middle
  (0x472750). Its length without `BodySpringLength` is half its radius.

### Flyers

- Jump takes off, by `TakeoffTime`, `TakeoffSpeed` and `TakeoffHeight`, and
  lands again by the same of `Landing`. How fast it climbs in between is
  *(guessed)*. One left in the air lands by itself.
- Between `MinSpeed` and `MaxSpeed`, forward and back choose. Left alone it
  goes at `MidSpeed`.
- A mission's `SetMaxFlyHeight`, `SetMaxPlayerFlyHeight` and
  `SetMinFlyHeight` are heights of the map it can't leave.

### Walkers

- The bone `DummyRoot` of the walk's animations carries it. The next one is
  chosen as each ends (0x499580): `idle`, `idle_to_leftfoot`,
  `walk_leftfoot_rightfoot`, `walk_rightfoot_leftfoot`, one to stop from
  each foot, and `turnl` and `turnr`.
- It turns by `StoppedTurnSpeed`. `ForwardTurnSpeed` isn't used by this.
- In deep water it loses `WaterDamageAmount` each `WaterDamageInterval`.

### Seats and guns

- Settings after `FLYERSECTION`, `WALKERSECTION` or `BUILDINGSECTION` are for
  its body or a turret (0x4b03e0). Each is a seat. `PassengerSlots` adds
  seats without guns.
- `PitchLimits` and `YawLimits` are how far a seat turns. For a vehicle
  they're from the way it goes, for a building from how its turret stands.
  Positive pitch is down *(inferred: the limits of the fixed guns' seats and
  aimers only fit each other that way)*.
- A gun has aimers, each with barrels (0x4d1980). They turn to what the
  rider aims at by 2 radians a second across and 1 up and down, within
  `AimerPitchLimits` and `AimerYawLimits`. A barrel jumps back by
  `BarrelRecoil` and comes back, soon at first and then slower: a share of 4 a
  second.
- Shots come from each barrel in turn. A bomb falls on at the speed of what
  dropped it.
- A rider can be shot only where the seat's pose shows them. A soldier gets
  in within 2 metres of its side, and out beside it, or from under it in the
  air *(guessed)*.
- Its team is its riders'. An empty one that `AvailableForAnyTeam` says is
  anyone's is nobody's (0x4b2370), and so is an empty fixed gun.

### Damage

- What hurts it is scaled by its `HealthType`, as for soldiers
  ([weapons.md](weapons.md)). It heals by `AddHealth`, by a repair tool, and
  by who drives it, where `PilotSkillRepairScale` is set.
- Hitting something faster than `CollisionThreshold` costs it
  `CollisionScale` times the square of what's over that *(guessed)*. So does
  hurting those on foot it runs over: 20 for each metre a second over 5
  *(guessed)*.
- Broken, it takes its riders with it. A walker falls first, with
  `DeathAnimationExplosion`, and ends with `FinalExplosion`. The others end
  with `ExplosionName`, flyers after falling *(guessed)*.
- A building leaves `DestroyedGeometryName`. It's whole again after
  `RespawnTime`, or once a repair tool has given it all its health.

### Vehicles that come

A `vehiclespawn` on a map (0x4fee90):

| Property | Meaning |
|---|---|
| `ControlZone` | The post whose holders it's for; without one, `Team` |
| `ClassAllATK`, `ClassAllDEF`, `ClassAll` | What comes for the Alliance as team 1, as team 2, and as any. `Imp`, `Rep`, `CIS` and `Loc` are the other sides' (0x6dbaf0) |
| `ClassHisATK`, `ClassHisDEF`, `ClassHis` | The same for both teams, where the mission calls `SetHistorical` |
| `SpawnTime` | Seconds from when one is gone to the next, less `LandingTime` for flyers |
| `ExpireTimeEnemy`, `0x937e6a7d` | How long one stands alone before it's destroyed: while its post is the other side's, and anywhere else |

The names with `ATK`, `DEF` and `His` were found by trying words against the
hashes. The program takes team 1 for `ATK` and team 2 for `DEF`, whichever
attacks.

The first come at once, and after a post changes hands, after `SpawnTime`.
One comes once nothing is within 2 metres of its place. A flyer comes down
from half of `LandingTime` times `LandingSpeed` up (0x4fead0). One is alone
when nobody rides it or is within 10 metres, unless it's where it came and
its side still has the post (0x4ff060).

### Posts that move

`commandwalker` and `commandhover` are posts for their side as long as they
last: soldiers come from `SpawnPointLocation`, a place and an angle in
degrees. They count `ValueBleed` against bleeding. Nobody takes them.

### Recharge droids

Each `PowerupDelay` one gives everybody on foot within `Radius` 5 (the
vehicles' one, 15) `SoldierHealth` and `SoldierAmmo` clips, and vehicles
`VehicleHealth` and `VehicleAmmo` (0x4fad30, 0x4fb700). It can be destroyed
and mended.

### Traps

A `trap` (0x492b60, 0x493740) goes off when anything of `TriggerTeam` whose
radius is over `MinEnemyRadius` is within `TriggerRadius` of it. It plays
`TriggerAnimation`. `DeathTime` seconds into that, all that's so big and so
near is destroyed, whichever side's, with `DeathEffect` at
`DeathEffectOffset`. Then it's spent. A repair tool at `BuildPoint`, where a
hologram of `BuildModelOdf` shows, arms it again once it has given it
`MaxHealth`, and it plays `BuildAnimation`. Nothing else hurts it. Things
pass through one that's spent; the program has them bump into it again
after 10 seconds.

### Machines

An `animatedprop` (0x4815c0, 0x481cb0) plays the animation that
`AnimationTrigger` names while a soldier is as near as it says to the node
it names, then goes back to rest for `IdleDelay` seconds. One with
`DisableForCloneWars` stands still where the Republic and the CIS fight.
The program can also have one grab and kill whoever is there; the only one
on a map has no settings for that.

### Tow cables

The snowspeeder's rear seat shoots a cable (`towcable`, 0x4df090–0x4e1580).

- It flies straight, for `InitialCableLength` metres at most. It holds on
  only to shapes that a class names in `TowCableCollision`: an AT-AT's legs.
  It does no harm by hitting.
- While it holds, the seat can't shoot another. When the cable from the
  last leg to the speeder crosses another leg, it holds on there too.
- It's let go once there's more than `CableLength` between the last leg and
  the speeder, or when either is gone, with the weapon's `DetatchSound`.
- With 13 holds, three times round four legs, it's wound up: it leaves the
  speeder, and hurts the walker by `MaxDamage` at each step of the game.
  Reluva takes 30 steps a second *(guessed)*, which brings an AT-AT down in
  20 seconds.

Each `TowCableCollision` also has three numbers, by which the program tells
which way round a leg the cable may go (0x496560). Reluva takes any way,
and doesn't show a cable falling after it's let go. The computer's pilots
don't know to fly round a walker.

### Fambaas

Two beasts come for the Gungans in Naboo's historical battle, as posts that
move. They play `IdleAnimation`, and `DeathAnimation` as they die. Their
weapons are nobody's (`PilotType` `self`, `AutoFire`). One has a shield 60
metres to each side and 30 up. It stops shots from outside, but not
soldiers or shots from within. It has a strength of 100000 and loses as much
each second, and the other beast's weapon refills it within its
`LockOnRange` of 50. So it's on while both live *(inferred)*.

### The inside

In the first person a seat with a `FirstPerson` model shows it round the
eye. It turns after the view, by 1 − e^(−`CockpitTension` · *t*) of the way
in *t* seconds (0x43d79b), and in a walker it moves by a fifth of how far
`bone_root` has moved since they got in (0x43d8f8).

### Sounds

`EngineSound` is heard while somebody drives, by its speed, between
`TurnOnSound` and `TurnOffSound`. `TakeoffSound`, `LandSound`, `DeathSound`,
`VehicleCollisionSound`, `FootstepSound0` and `PowerupSound` are heard as
they say.

While a seat's gun turns, `TurretYawSound` is heard, and `TurretPitchSound`
while it goes up or down: as loud as its speed is of its fastest, coming in
within a third of a second, and as high, from `TurretYawSoundPitch` and
`TurretPitchSoundPitch` up (0x49e8c0). As a walker takes up a leg,
`HydraulicSound` is heard; Reluva plays it a quarter into each step
*(guessed)*.

## In Reluva

- `VehicleClass` is what a class says, and `Vehicle` one on the map. It's
  told what's in its way as `Obstacles`, so it knows nothing of the battle.
- `Battle` holds the vehicles beside the soldiers. Their numbers are from
  one count, so that a target or a culprit is one number.
- `Fixtures` puts on the map what it places: guns, droids, things to pick
  up, and each vehicle as its time comes.
- A soldier in a seat has the state `kRide`, and their controls are the
  vehicle's.

## Sources and checks

- **Where the facts come from:** the program, at the addresses given, and
  the classes' settings.
- **How it was checked:** the unit tests `zero.unit.vehicles`; the step
  `drive` of the game-files test, which drives, flies and shoots with every
  class ([TESTING.md](../TESTING.md)).

## Open questions

- How the computer's soldiers of the original choose a vehicle
  (`SetAIVehicleNotifyRadius`, `VehicleType`, `NoCombatInterrupt`).
- How far the original lets a soldier reach to get in.
- When exactly a leg's `HydraulicSound` is heard: by the foot's height over
  `HydraulicSoundHeight`, presumably.
- Whether enough shots at once bring a fambaa's shield down before it's
  refilled. In Reluva none do.
- What `ScanningRange` does.
- `all_fly_kwing` names a model that isn't among the files.
