# Star Trek: Starfleet Command II: mission scripts (`.scr`)

> **Status:** partial · **Code:** `src/engines/sfc/host/mission_spec.cpp` · **Checked on:** English retail 1.0 (104 scripts) · **Confidence:** confirmed unless marked

## Overview

Every mission is a script, `Assets/Scripts/<name>.scr`: a Win32 DLL built
with Visual C++, exporting `ScriptEntry`, which runs the mission, and
`MissionSpecEntry`, which describes it ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md)).
The names say what they're for: `Met_` the Dynaverse's own missions,
`Uni_`, `ISC_` and `Mir_` a campaign's story, `Tut_` the tutorials, `Ski_`
skirmish, `Mul_` multiplayer, `Gen_Playback` the Film Room.

When a campaign starts the game loads every script and calls its
`MissionSpecEntry` with its version, 22.0 as a float, and keeps a copy of
the spec it returns (0x55dc62 calls it, 0x50e27a copies it; 103 calls seen
in a hosted run). The mission matcher chooses from those copies. The
script itself is only run when the mission is played.

## Layout

`MissionSpecEntry(float version)` returns a spec of 0x130 bytes, null for
another version. Its strings are a pointer, a length and a capacity.

| Offset | Field |
|---|---|
| +0x0 | the version, 22.0 |
| +0x18 | the script's name for itself (`Uni_X3M1ATemple`) |
| +0x28 | a summary of the briefing; a multiplayer mission's rules |
| +0x44 | its kind: 0 the Dynaverse's (`Met_`), 1 a story's, 2 a tutorial, 4 a skirmish, 5 multiplayer, 8 the playback, as the scripts that give each are *(inferred)* |
| +0x4c | its location, a `tMetaLocationSpec`, three words at +0x58, +0x5c, +0x60 (below) |
| +0xd8 | pointers to its sides, `tTeamSpec`s, as many as +0x128 says |

### Where it may be played

The matcher scores each mission against the hex the player is in, by the
location's words (0x55a3xx–0x55b3ea, its weights in `MissionMatching.gf`'s
`[TerrainScoring]` and `[PoliticsScoring]`):

- **+0x58**: 0 or 1. Its use isn't traced. 1 in the ISC war's main line
  and all but two `Met_` missions; 0 in the Mirak war's story and in three
  of the ISC war's branches (Smuggler's Blues', Orion Moon's, and
  Bleeding the Apes).
- **+0x5c**: whose hex it may be in, by bits. 0x1, 0x2 and 0x4 are scored
  apart, the bits from 0x8 to 0x800 together *(from the code)*; which side
  each is isn't traced. Every story mission gives 0xfff, all of them.
- **+0x60**: what the hex may hold, by bits *(from the code: each bit as
  0x55b5ef, 0x55b672 and 0x55b6db pair it with the hex's own)*:
  - **terrain**, 0x1 to 0x20, six kinds, each paired with a group of the
    hex's terrain bits; which kind is which isn't traced;
  - **bases**, 0x40 base station, 0x80 battle station, 0x100 starbase,
    0x200 weapons platform, 0x400 listening post;
  - **planets**, 0x800 homeworld, 0x1000 core world, 0x2000 asteroid
    base, 0x4000 colony.

  The names are the maps' lists ([mvm.md](mvm.md)) in their order, each
  bit paired with a hex's base or planet of that index *(inferred)*. The
  `Met_` missions bear them out: Homeworld Assault gives 0x800 alone,
  Planetary Assault the other three planets, Base Assault the five bases,
  Shipyard Assault every base and planet, Starbase Construction none. A
  mission that asks for a planet or base the hex hasn't is scored down;
  one that asks for none isn't *(from the code)*.

Every story mission (`Uni_`, `ISC_`, `Mir_`) gives the same location:
0xfff and 0x3f, any hex. Where a story mission is offered isn't decided
by its spec's location.

### Its sides

Each `tTeamSpec` (0x10c bytes) is one side: its name (+0x8: "Player
Team", "Enemy Team", "Transport Team"), its number (+0x14), the empires
it may be (+0x50, a bit an empire in the ship list's order, bit 0 the
Federation to bit 7 the Mirak, higher bits the Orions and the rest:
[shiplist.md](shiplist.md)), the mission's title as that side sees it
(+0x58; "Mystery?" for a side no one plays), and a briefing for each
empire (+0x68, 16 bytes each, bit order). The first side is the
player's. At +0x28 is its ships: the least (+0x34) and the most
(+0x38), and a list of slots, 0x28 bytes each (+0x3c to +0x44), each
with two factors for its BPV (+0x1c, +0x20) *(from the code:
0x5589e5 to 0x558a1a)*. Set-up replaces the range with 1 to the number
of the player's ships, held to 1 to 3 ([hosting.md](../systems/hosting.md#its-missions)).

The player's empires decide who can be given it. Interceptor's player
side is Klingon, Lyran, Gorn or Mirak, so it can't be the Federation's
mission, which is why naming it in a Federation save gave a Patrol
([sds.md](sds.md)). Temple In The Sky and A Thief In The Night take the
Federation, Klingons, Hydrans or Gorn, with an ISC enemy, as Promises to
Keep takes any empire but the ISC with an ISC enemy.

## Behaviour

### The story's order

A story script names the scripts that may follow it, in its text, and
on winning writes one into the player's record with a number
([sds.md](sds.md)). The main line's scripts write 350 (0x15e), the
branches' (`Uni_X...`) 450 (0x1c2), whichever they name, by the word
they store beside the name (+0x170, the name at +0x174; in all 24 of the
ISC war's that name one) *(from the code)*. Desecration, lost, left
Dilithium Dance named with 400 *(seen, not traced)*. The Federation's (the scripts each
names, by `reluva-tool sfc missions`):

| Mission | Script | Names |
|---|---|---|
| Peace In Our Times | `Uni_1Peace` | Promises |
| Promises to Keep | `Uni_2Promises` | Iron Cage, Temple |
| Nor Iron Bars A Cage | `Uni_3IronCage` | Resolve, Thief |
| The Grim Resolve | `Uni_4Resolve` | J'Accuse, Smuggler, Interceptor |
| J'Accuse | `Uni_5Accuse` | Immunity, Interceptor |
| Diplomatic Immunity | `Uni_6Immunity` | Battle Grave, Interceptor, Moon |
| Battle At The Grave Of Thoughts | `Uni_7BattleGrave` | Hammer |
| Dropping The Hammer | `Uni_8Hammer` | Tyr, Welcome |
| Operation Tyr, Where You're Not Welcome | `Uni_9A1Tyr`, `Uni_9C1Welcome` | Criminals |
| The War Criminals | `Uni_10Criminals` | none: the end |
| Temple In The Sky | `Uni_X3M1ATemple` | Iron Cage |
| A Thief In The Night, Cuckoo's Egg, All Doors Must Open | `Uni_X4M...` | each the next, then Resolve |
| Smuggler's Blues, Insurrection, Trial Run, Poison | `Uni_X1M...` | Trial or Insurrection, then Poison, then J'Accuse |
| Interceptor, Reclamation, Bleeding the Apes | `Uni_X2M...` | each the next, then J'Accuse, Immunity or Battle Grave |
| Orion Moon, The Pyre, For Enyl's Sake | `Uni_X5M...` | each the next, then Battle Grave |

Between two, the script decides as it ends: Promises names Iron Cage for
a draw or defeat, and otherwise Temple on a roll of 1 to 5 in 20
([hosting.md](../systems/hosting.md#its-missions)); the others' choices
aren't traced.

### How a story mission is offered

Each move the matcher (0x558f55) takes every mission of the campaign's
list (31 in Hydran vs Mirak) and looks for one to offer alone, in this
order *(from the code)*:

1. **Starbase Construction**, when a flag of the character's
   (0x52e844) is set and a value of its (+0xe8) matches one the matcher
   holds (0x518222) (0x5594eb). With the flag set and the values
   different, the move offers nothing at all; what the two values are
   isn't traced. With a base station in the fleet (an ISC I-BTSF+, a
   Romulan R-BS+) it was offered unnamed and unpatched *(confirmed:
   [hosting.md](../systems/hosting.md#its-missions))*, so the flag is
   likely the fleet's base station *(inferred)*.
2. **The campaign's first mission**, while the character's record says
   the story hasn't begun (bit 8 of +0xec) and its prestige (+0x110) is
   at least the `.mct`'s `TriggerPrestige` (0x55937d). The mission's
   name is its `TriggerMission`.
3. **The mission named in the player's record** (0x559235). The number
   written beside the name (+0x80) is a chance in 1,000: the C library's
   `rand()` (0x6c4f1b) modulo a total of 1,000 (+0x118 of a server
   object) at or below the number picks the named mission
   *(confirmed: 0x2cc6, 11,462, drew 462 against 350 and nothing was
   picked)*. So 350 gives a 351 in 1,000 chance each move, 400 a 401 and
   450 a 451.

A mission picked by one of these is offered alone if it can be set up
for the hex (0x559703); if none is picked, the move offers a random
count of the generic missions instead. Written with 1,000 by `reluva-tool
sfc campaign -mission <script> 1000`, the named mission is picked on
every move: Tug of War, Massacre and The Battle of Claw's Edge were each
offered on the first move from such a save *(confirmed)*.

A generic mission named that way is not always offered. Base Assault
(`Met_7BaseAssault`) was offered on every move, but with two ships in
the fleet its ACCEPT ended the run with an `std::out_of_range`. Set-up
gives every side as many ships as the player has, up to 3, and its
Starbase Team has a slot for one; with one ship it was played and won. Deep Space Encounter, Ambush the
Enemy! and Data Recovery were offered on none of the moves tried, in the
Romulans' hexes or an ISC one *(confirmed:
[hosting.md](../systems/hosting.md#its-missions))*. Nor was Starbase
Construction, on five moves. Watched on one of them, the matcher took
the named step (0x559235), which gave entry 19 of the list, and its
set-up for the hex succeeded (0x559bfe, the entry passed on at
0x559bf9); yet MISSIONS stayed grey and NEWS had nothing new
*(confirmed)*. So a named mission can be set up and still not be
offered, by a step after the matcher. That entry 19 is Starbase
Construction is *(inferred)*.

What holds it back is a word of the spec's own, at +0xd4, just before
its team pointers (+0xd8), which each script sets as it builds its spec
(Starbase Construction's `mov dword [ebp+0xd4], 0x62`, at file offset
0x4ce7) *(from the code)*. With a mission set up, the move goes on to
0x553830, which looks through the missions it holds (+0x124, 0x74 bytes
each) for one whose object at +0x18 has bit 0x1 of +0xd4 set
(0x553853). With one, it sends message 9 (0x5538c9) and the list is
pushed to the player after (`PushMissionListToMainPlayer`, 0x553909,
from 0x555987): Homeworld Assault went this way and was offered. With
none, it pushes the list at once and nothing is shown: Starbase
Construction went this way *(confirmed)*. That +0x18 is the mission's
spec is *(inferred)*. The word, by script:

| +0xd4 | Scripts | Offered when named |
|---|---|---|
| 0x61 | Base Assault, Planetary Assault, Homeworld Assault, Monster, Patrol (`Met_10Patrol`), `Met_14Enigma`, `Met_3Ambushee` | Base, Planetary and Homeworld Assault and Monster were |
| 0x60 | Data Recovery, Ambush the Enemy!, Deep Space Encounter, Shipyard Assault, `Met_15BaseDefense`, `Met_16ShipDefense`, the convoy missions, `Met_17Patrol`, `Met_6Patrol`, Scan, Scout | Data Recovery, Ambush and Deep Space Encounter weren't; Shipyard Assault was. Data Recovery, Ambush, Deep Space Encounter, both defences, both convoys, `Met_17Patrol`, Scan and Scout were offered with 0x61 |
| 0x62 | Starbase Construction | wasn't; offered unnamed with a base station in the fleet |

With the byte changed to 0x61 in a copy of its script, Starbase
Construction was offered on the first move from the same save
*(confirmed)*. Bit 0x1, then, lets the player be offered the mission.
Shipyard Assault, offered without it, came only some
hundreds of frames after the move, not at it; by which way isn't traced.

### How a script decides the end

A script is told of what happens to the battle's objects by a number,
which it reads from what it's given (0x1001ba30 in Massacre, 0x10020340
in Claw's Edge). The numbers come in hundreds, one hundred to a side:
100 to 102 for the player's (side 0), 200 for side 1, 300 for side 2
and so on, the last two digits what happened *(from the code; which
happening each low number is, inferred)*. In Massacre, 300 is the
Science Station (side 2) destroyed and 500 the transport (side 4); in
Claw's Edge 200 and 300 are a ship of the strike force or the second
task force lost. On each, a script asks the side how many of its ships
are left (0x1001d4b0, 0x1001bfa0), and ends the mission when a side it
cares about has none. It keeps what happened in flags of its own
(+0x104c0 on), and when asked for the outcome returns 0 for a win, 4
for a loss and -1 for neither *(from the code; the meanings inferred
from the debriefings)*:

- **Massacre** (`Uni_8Massacre`): every Mirak ship of side 1 gone
  before the evacuation starts (its timer, 0x3eb, at 11 units) is a
  win at once: "The Mirak forces have been stopped", and both
  reinforcement timers (0x3ec, 0x3ed) are set to come now
  (0x100024a8). The station destroyed (300) ends the mission as a
  loss unless the evacuation has begun. The other win is a number
  about the transport (500) with the station standing; by the
  debriefings, its getting away *(inferred)*. Seen as the Lyrans, the
  transport getting away never won: with the station standing and the
  Mirak gone it was "Forfeit", with the station captured "Devastating
  Defeat" ([hosting.md](../systems/hosting.md)) *(seen, not traced)*.
  The player's ships all
  lost ends it as a loss *(from the code)*.
- **The Battle of Claw's Edge** (`Uni_9Edge`): the win is sides 3 and
  4 both empty, the six Mirak by the planet and the four to the south,
  checked on each loss of theirs (400 to 405, 500 to 505): "We've done
  it, [PLAYER_RANK]. Claw's Edge is ours!" (0x10001d4d). The number
  800 wins as well; what it stands for isn't traced. A hail of the
  relay (side 6), answered as hail 8, sends the second task force
  (side 2, 0x10002f50, 0x10003da0): "Strike Force Two Commander:
  Message received; we're on our way" *(from the code)*.

### Its characters' lines

A script's lines are text in its file, each starting with who says it
("Science Officer: All ISC ships have been defeated. Secondary mission
objective accomplished."). Those that end a mission say so: "Primary
mission objective accomplished", "Mission complete", "Mission aborted",
"We have failed". They are the quickest way to see what a mission wants
won without playing it; when each is said is the script's code, read
mission by mission ([hosting.md](../systems/hosting.md#its-missions)).

## In Reluva

- **Reading it:** `readMissionSpec` (`src/engines/sfc/host/mission_spec.h`)
  loads a script into an emulated process of its own, starts its C
  runtime, calls `MissionSpecEntry` with 22.0 and reads the spec;
  `scriptLines` and `namedScripts` read its text.
- **Commands:** `reluva-tool sfc missions <game folder> [script]...`
  shows each script's title and kind, where it may be played, its sides
  and their empires, its summary, the scripts it names, and its
  characters' lines.

## Sources and checks

- **Where the facts come from:** the spec as the scripts return it, run in
  the emulator; the game's code that loads, copies and scores it, at the
  addresses given; the RTTI names in the scripts (`tMetaLocationSpec`,
  `tTeamSpec`); the ship list's empires.
- **How it was checked:** all 104 scripts of 1.0 read, each spec at
  version 22.0; the hosted game seen calling `MissionSpecEntry` 103 times
  as a campaign loaded; the Federation's story order compared with the
  missions offered in the campaign played ([battle.md](../systems/battle.md)).
- **Unit test:** `sfc.unit.formats` (mission script text): lines, named
  scripts and the bits in words from a file built in the test; a file
  that isn't a DLL refused.
- **Engine test with the game's files:** the `formats` step reads every
  script's spec (`missions` in its record).

## Open questions

- What the location's first word does, and which side each of the
  second's bits is.
- Which terrain each of the six terrain bits is.
- Whether Temple In The Sky and A Thief In The Night, not offered on the
  moves tried when named in the save, were only the chance above, or
  failed to be set up for the hex (0x559703).
- How Shipyard Assault, without bit 0x1 of its +0xd4 word, came to be
  offered; what the word's other bits (0x2, 0x20, 0x40) are.
- What each low number of a script's event stands for (100, 101,
  102, up to 207 in Massacre), and the 800 that wins Claw's Edge.
- What the check for Starbase Construction compares (0x52e844, 0x52e9fe
  and the hex's +0x30).
