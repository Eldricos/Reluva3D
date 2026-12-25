# Star Wars Battlefront: battles

> **Status:** partial · **Code:** `src/engines/zero/battle/conquest.cpp`, `src/engines/zero/swbf/mission_script.cpp` · **Checked on:** English 1.0, all 44 missions' scripts, `nab1` fought to its end · **Confidence:** confirmed unless marked

## Overview

The rules of a battle: teams, command posts, reinforcements, who comes
onto the map when and where, and who wins. How the computer's soldiers go
about it is in [computer-soldiers.md](computer-soldiers.md).

## How it works

### What a mission's script sets up

A mission is a script in `mission.lvl` ([scripts.md](../formats/scripts.md)),
named after its map and era: `nab1c`. The program calls its `ScriptInit`,
which says everything by functions of the program's (the table is at
0x6d5768):

| Function | What it gives |
|---|---|
| `SetTeamName(team, name)` | Its name, by which its side is known (0x4fd340): Alliance, Empire, Republic, CIS, or for any other, such as *Gungans*, locals |
| `AddUnitClass(team, class, most)` | A class of soldier, and how many the computer has of it |
| `SetHeroClass(team, class)`, `ActivateBonus(team, "HERO")` | See [Heroes](#heroes) |
| `SetTeamIcon(team, texture)` | |
| `SetUnitCount(team, n)` | How many it has on the map at once |
| `SetReinforcementCount(team, n)` | How many it has in all |
| `AddBleedThreshold(team, value, rate)` | See [Bleeding](#bleeding) |
| `SetTeamAsEnemy`, `SetTeamAsFriend`, `SetTeamAsNeutral` `(team, other)` | How one takes the other |
| `SetTeamAggressiveness`, `SetAttackingTeam` | |
| `SetSpawnDelay(period, step)` | See [Waves](#waves) |
| `AddDeathRegion(name)` | A region that kills whoever is in it |
| `SetPlayerTeamDifficultyEasy` and its like (0x4267f0) | What's added to how good a side is |
| `SetAttackerSnipeRange`, `SetDefenderSnipeRange` | |
| `SetStayInTurrets(1)` (0x4267b0) | The computer's soldiers stay at guns with nobody about, and go any distance for one |
| `AddCameraShot(w, x, y, z, px, py, pz)` | A view of the map from before the player is on it |
| `AddMissionObjective(team, colour, text)` | |
| `SetAmbientMusic(team, count, stream, stage, fraction)` | See [Voices and music](#voices-and-music) |
| `SetVictoryMusic`, `SetDefeatMusic`, `SetBleedingVoiceOver`, `SetLowReinforcementsVoiceOver`, `SetOutOfBoundsVoiceOver` | |
| `SetSoundEffect(name, sound)` | A sound of the screens' |
| `ReadDataFile`, `OpenAudioStream` | What to load |

A team is at first every other's enemy, but 0, which is neutral
(0x4fddf0). Teams 3 to 7 are locals. They never run out (0x4fc07e).
Without `SetSpawnDelay` the period is 15 and the step 0.5 (0x4fc0b4).

### Command posts

A post is an object of base `commandpost`. Its settings, its class's and
then its own (defaults from 0x4f22d0):

| Setting | |
|---|---|
| `Team` | Whose it is at first; 0 is nobody's |
| `CaptureRegion` | Where it's taken from |
| `CaptureTime`, `NeutralizeTime` | Seconds; 10 and 6 if not given |
| `SpawnPath`, `AllyPath` | Where its holders come from, and their allies |
| `AllyCount` | How many allies it's good for |
| `ValueBleed` | See [Bleeding](#bleeding); 100 if not given |
| `Value_ATK_<side>`, `Value_DEF_<side>` | How much the computer wants it |

Each moment (0x4f45c0) the living in its region are counted by side. Those
whose class has `CapturePosts` 0, the heroes, don't count, nor do locals
that aren't the friends of just one side (0x4fd5c1).

- One soldier goes at speed 1. The next adds a half, the next a quarter,
  and so on.
- **Nobody's:** with one side there, it charges for them, and at
  `CaptureTime` it's theirs. If another side had begun, that's undone
  first. With both there, or neither, it stays as it is.
- **Somebody's:** any enemy there wears it down, with its own there too.
  At `NeutralizeTime` it's nobody's. When the enemies are gone it's whole
  again at once.

### Bleeding

Each side adds up `ValueBleed` over its posts, and 1 for each of nobody's
(0x4fe076). The first of its thresholds, from the lowest up, that this
isn't above gives its rate; above them all it's 0. Each second adds the
rate, and at 4 the side loses a reinforcement.

A side with no more left than are on the map doesn't bleed. After 900
seconds of that, its worst soldier of the computer's is killed, and
another every 15 seconds (0x4fe0e1).

A side whose sum is 0 has 20 seconds, then loses all it has left. The
clock is wound back once it holds a post.

### Dying and coming back

A death (0x4eeae0) costs a reinforcement, and the dead wait 4 seconds.
Then:

1. The computer's choose a class (0x4fd9f0), at random by how many more of
   each it may have, and a post they can come from. They wait while their
   side has nobody left beyond those on the map. The player chooses both.
2. They get a place in the next wave, after others from the same post.
3. They come, at a random node of the post's path.

A post can be come from (0x4f3a50) by its holders if it has a `SpawnPath`,
and by their friends if it has an `AllyPath`. No more locals are on the
map than the `AllyCount`s of the posts they can come from add up to.

#### Waves

Waves (0x4fcf40) are the script's period apart. The first few come 1
second apart where a flag is set, which Reluva takes to be so in every
battle with the computer *(inferred)*. Within a wave, the first of every post comes at once, the second
a step later, and so on.

### Heroes

A hero comes to a side by a bonus (0x4f69a0): in every mission while the
profile has heroes on, and in a few because the script calls
`ActivateBonus`. The class then joins the side's others with room for one,
and the first class gets room for one fewer (0x4fd9a0). So one of the
computer's soldiers is the hero sooner or later, and whoever was comes
back as the hero again (0x4fd9f0). The player can't choose it
*(inferred)*. The other bonuses are
[Galactic Conquest's](single-player.md#bonuses).

### The map's bounds

A map's `bnd_` [settings](../formats/worlds.md#settings-sky_-prp_-bnd_) name
paths, each round open ground that bulges everywhere. Whoever is outside
all of them, or whose vehicle is, has 10 seconds to come back, then dies
with the vehicle (0x4eed00). The player hears `SetOutOfBoundsVoiceOver`'s
voice, and sees [a warning](hud.md). Yavin's two maps have no bounds.

### The end

A side with no reinforcements left has lost (0x4fcc30). The battle goes on
for 2 seconds (0x55c36d), then says who won.

### Voices and music

By 0x500130:

- While a side bleeds, each side hears its `SetBleedingVoiceOver` for it,
  again every 30 seconds.
- `SetLowReinforcementsVoiceOver` is heard once, when no more than that
  many are left; with a true last argument that's a fraction.
- `SetAmbientMusic` has a stage for each part of a battle. The music goes
  to a stage once a side has no more left than it says (0x4ffd80), and
  never back.

## In Reluva

`Conquest` has the rules, and is told what happened in the `Battle`. The
scripts write a `MissionSetup`. `BattleVoices` plays the music and voices,
and what a post sounds as it's taken: its class names all of them. What the
player sees is in [hud.md](hud.md). `reluva-tool zero battle` fights a
mission out as fast as it goes.

A player who changes sides is one more on the other, and one fewer on their
own, whoever is on the map *(guessed)*.

## Sources and checks

- The program, at the addresses given.
- The missions' scripts, and the maps' objects.
- `ctest` topics `zero.unit.conquest`, and the gamedata step `battle`.

## Open questions

- How an offset from a path's node is chosen for each who comes. Reluva
  takes up to 1.5 metres either way *(guessed)*.
- How long the dead lie there: Reluva takes 10 seconds *(guessed)*.
- `SetTeamAggressiveness` and the snipe ranges aren't used yet.
