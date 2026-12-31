# X-Wing Alliance: missions and skirmishes (`.TIE`, `.SKM`)

> **Status:** partial · **Code:** `src/engines/xwing/formats/mission.cpp` · **Checked on:** English 1.0, all 61 missions and 24 skirmishes · **Confidence:** from the code and confirmed on the files unless marked

## Overview

A `.TIE` is a mission: its craft in groups, their orders and goals, what's
said in it, its briefing and its texts. Every part's place and size is
known, and in them the fields below. `MISSIONS/` has the campaign's
53, `MELEE/` seven, and `SKIRMISH/TEMP.TIE` is the last skirmish flown
*(inferred)*. An `.SKM` is a skirmish's setup, from which the front end
makes a mission.

The program reads missions in two places, the front end's (`0x525580`)
and flight's (`0x4208e0`), and writes them in one (`0x5721e0`).

## Layout

A mission is its parts one after the other, to the file's last byte:

| Part | Size |
|---|---|
| Version: 18. The game takes 17 too, without the notes; no file has it | 2 |
| How many groups, and how many messages | 2 each |
| [Header](#header) | 9194 |
| [Groups](#a-group) | 3646 each |
| [Messages](#messages-goals-and-teams) | 162 each |
| Goals of each of 10 teams | 2, and 122 a goal |
| The 10 teams | 2, and 485 where the first aren't 0 |
| [Two briefings](#briefings) | |
| The designers' notes, which the game passes over (`0x420e5f`) | 32768 |
| [Short texts](#texts) | |
| Three long texts | 4096 each |

### Header

Offsets in the file:

| Offset | Size | Field |
|---|---|---|
| 20 | 4 × 20 | The names of the sides from 2 on |
| 100 | 4 × 132 | The four regions, each starting with its name |
| `0x274` | 16 × 140 | Cargoes that groups share, each starting with its name |
| `0xb34` | 32 × 87 | The names of the global groups |
| `0x1614` | 87 each | The names of the global units |
| `0x23ac` | 1 | What it's for: 0 a melee, 6 a battle's mission, 7 a family mission. One file each has 4 and 5 |
| `0x23ad` | 1 | Not known: it goes with winning and losing *(inferred)* |
| `0x23ae` | 1 | Time limit, in minutes; 0 for none |
| `0x23af` | 1 | 1 where it ends once its goals are met (`0x4ef33a`) |
| `0x23b0` | 1 | Which officer speaks (`0x4396ec`) |
| `0x23b3` | 1 | `0x62` where the briefings have room for more events, as in every file |

### A group

Craft that come and act together. Offsets in the group:

| Offset | Size | Field |
|---|---|---|
| 0 | 20 | Name |
| `0x14` | 4 | What it is to a team, and to which: two teams, or `0xff`, and two roles (`0x4175b0`) |
| `0x19` | 2 | Which of the header's cargoes it carries, and the special craft; `0xff` for none (`0x41b3c2`) |
| `0x28` | 20 | Cargo, if not one of those |
| `0x3c` | 20 | The special craft's (`0x41b3e3`) |
| `0x50` | 20 | Role *(inferred)* |
| `0x69` | 1 | Which craft is the special one (`0x417c10`) |
| `0x6a` | 1 | 1 to pick it by chance |
| `0x6b` | 1 | The craft: its number in `SHIPLIST.TXT` ([text.md](text.md)). 183 is a backdrop |
| `0x6c` | 1 | How many |
| `0x6d` | 1 | [Status](#status) |
| `0x6e`, `0x6f` | 1 each | Warhead, and beam (`0x41609c`) |
| `0x70` | 1 | Side |
| `0x71` | 1 | Team |
| `0x72` | 1 | How well it's flown, 0 to 5: one less on easy, more on hard (`0x416707`) |
| `0x73` | 1 | The colour of its markings, 0 to 3 (`0x41aec9`) |
| `0x74` | 1 | Whom it answers by radio: 0 nobody (`0x4feeae`) |
| `0x76`, `0x77` | 1 each | Formation, and how far apart (`0x419f7f`) |
| `0x78` | 1 | Global group |
| `0x7a` | 1 | Waves after the first |
| `0x7c` | 1 | When waves stop: 1 once one is lost, 2 once its team has won, 3 once it has lost (`0x418b63`) |
| `0x7d` | 1 | The player who flies it, from 1; 0 for none |
| `0x7e` | 1 | 1 if it only comes with a person to fly it (`0x418912`) |
| `0x7f` | 1 | Which of its craft is the player's (`0x41ab09`) |
| `0x80` | 3 | Yaw, pitch and roll, for one with nowhere to fly to (`0x419c4e`) |
| `0x87` | 1 | When it's in: 0 always, 1 on easy, 2 medium, 3 hard, 4 medium and hard, 5 easy and medium, 6 and 7 never (`0x417939`) |
| `0x88`, `0x98` | 16 each | What it comes for: [two pairs of triggers](#a-trigger) (`0x418897`) |
| `0xa8` | 1 | 1 where either pair is enough |
| `0xa9`, `0xbf` | 1 each | Up to so many minutes and seconds more, by chance (`0x418920`) |
| `0xaa` | 2 | How long after, in minutes and seconds |
| `0xac` | 16 | What it leaves for: a pair (`0x418b1d`) |
| `0xbc` | 2 | How long after, in minutes and seconds (`0x4b8129`) |
| `0xbe` | 1 | [How hurt it leaves](#leaving-hurt) |
| `0xc2`, `0xc3` | 1 each | The ship it comes from, and how: 0 from hyperspace, 1 from that ship, 2 through a buoy from another region (`0x419cac`) |
| `0xc4`, `0xc5` | 1 each | The ship it leaves to, and how |
| `0xc6`, `0xc7` | 1 each | The same if that one's gone (`0x4b58d9`) |
| `0xc8`, `0xc9` | 1 each | The same for a craft that's captured (`0x4b5866`) |
| `0xca` | 16 × 148 | [Orders](#an-order): four for each region |
| `0xa0a` | 16 × 16 | What has each order skipped to: a pair (`0x4b84c3`) |
| `0xb0a` | 8 × 80 | [Goals](#a-groups-goal) |
| `0xd8a` | 4 × 8 | Where it can start: x, y, z, and 1 where used, 2 bytes each |
| `0xdaa` | 4 | The region of each start |
| `0xdc4` | 1 | 1 for craft shown without a number (`0x46fb25`) |
| `0xdc5` | 2 | When it leaves whatever happens, in minutes and seconds (`0x4b7fe9`) |
| `0xdc7` | 1 | Countermeasure |
| `0xdc8` | 1 | How many seconds it takes to blow up (`0x411978`) |
| `0xdc9` | 1 | A second status |
| `0xdca` | 1 | Global unit: its groups' craft are numbered as one (`0x41afdf`) |
| `0xdcc`, `0xdd4`, `0xdda` | 8, 6, 4 | The warheads, beams and countermeasures its player may choose (`0x4533b0`) |
| `0xdde` | 1 | Whether the player may choose the craft, and from what (`0x4531b6`) |
| `0xddf`, `0xde9`, `0xdf3` | 10 each | The craft to choose from, how many of each, and in how many waves |
| `0xdfd` | | A name for its voice (`0x4383a7`) |
| `0xe12` | 4 | Which picture a backdrop is (`0x416cb9`) |

A unit of the points is 256 of the program's own, and their y is the
other way round (`0x41d919`); about 160 make a kilometre *(inferred)*.

### Status

`0x6d` and `0xdc9` each change something of what the craft starts with
(`0x41bc5d`, `0x4d358b`):

| Value | Change |
|---|---|
| 1, 2 | Twice the warheads; half |
| 3, 4 | No shields; half |
| 5, 14 | No lasers *(inferred)* |
| 6, 9 | Hyperdrive taken from a craft that has one or given to one that hasn't; given |
| 7, 8 | Shields down at the start; shields for a craft that has none |
| 12, 18 | Twice the shields |
| 13, 19 | Half |
| 16 | Shields and hyperdrive both given |
| 20 | It can't be hurt, and the score is a twentieth (`0x40f322`) |
| 21 | Its ammunition doesn't run out, and the score is a tenth (`0x48defe`) |
| 27 | It isn't counted in goals and triggers |

22 and 24 to 26 do something too that isn't known.

### Leaving hurt

| Value | It leaves with (`0x4b64b5`) |
|---|---|
| 1, 6, 7 | No shields; half; a quarter |
| 3 | No warheads |
| 8, 4, 9 | Three quarters of the hull; half; a quarter |
| 5 | An attack on it |

2 isn't known.

### A trigger

Something that has to be so, in 6 bytes (`0x4d1bf0`): the
[condition](#conditions), what the next is a number of, that number, how
much of it, and 2 bytes more for some conditions: a region or a
distance. Two of them make a pair of 16 bytes; the byte at 14 is 1 where
either is enough (`0x4d1b80`).

| Kind | The number is |
|---|---|
| 1 | A group |
| 2 | A type of craft, one less than in `SHIPLIST.TXT` |
| 3, 4 | A class, or a family, of craft |
| 5 | A side |
| 6 | An order: the groups with it first |
| 7 | How it's flown |
| 8 | A global group |
| 9 | How well it's flown |
| 10 | A status |
| 11 | Everyone |
| 12 | A team |
| 13 | A player *(inferred)* |
| 15 to 21 | All but such a one of 1 to 5, 8 and 12 |
| 23, 24 | A global unit; all but one |
| 25, 26 | One of the header's cargoes: who carries it; who doesn't |
| 27 | A message |

| How much | Of the group's craft (`0x4d3480`) |
|---|---|
| 0 to 3 | All; 75%; half; 25% |
| 4, 5 | At least one; all but one |
| 6, 7 | The special craft; all but the special craft |
| 8, 9 | None |
| 10 to 15 | As 0 to 5, of those that have come |
| 16, 17 | 66%; 33% |
| 18, 19 | In a bonus goal: the points are given for each as it happens (`0x4d0a7b`) *(inferred)* |

### Conditions

By the switches at `0x4d3444` and `0x4d34fc`. *Seen* are those that the
goals' own texts in the missions say too: "Picked up by Ace",
"Delivered to Azzameen Home Base", "must be driven off"; and a message
of the first mission, "within 0.2 km", waits for 49 with 2.

| Condition | So once it's | Seen |
|---|---|---|
| 0, 10 | Always; never | |
| 1, 2, 3 | Arrived; destroyed; attacked | Yes |
| 4, 5, 6, 7 | Captured; inspected; boarded; docked | Yes |
| 8, 9 | Disabled; still there | |
| 12 | Done with what it came for | Yes |
| 13, 14 | A team that has done what it must; failed to | |
| 17, 18 | The same of its bonus | |
| 20 | A team that called for reinforcements *(inferred)* | |
| 21, 34, 35 | Without shields; down to half; to a quarter | Yes |
| 22, 36, 37 | Down to half its hull; three quarters; a quarter | Yes |
| 23, 24 | Out of warheads; its systems disabled | |
| 25 to 29 | Not arrived, attacked, disabled, captured, inspected | Yes |
| 30, 31 | Being boarded; not boarded | Yes |
| 32, 33 | Being docked with; not docked | |
| 41, 42 | Flown by a player; not | |
| 43 | Come and gone | Yes |
| 44 | Lost in any way: "containers stolen" *(inferred)* | Yes |
| 45, 46 | Withdrawn; carried away | Yes |
| 47, 48 | Arrived in the region given; gone from it | Yes |
| 49, 50 | Near the first group's craft, or those of a group less 5 in the last 2 bytes; not near. How much is then how near: up to 10 in tenths of a kilometre, then in halves (`0x4d31d9`) | Yes |
| 52, 54 | Unloaded; delivered | Yes |
| 56, 59 | A message that was said; that wasn't | |
| 57, 58 | Not identified; identified *(inferred)* | Yes |

19 and 53 are in a few files, but the program has nothing for them: they
are never so.

### An order

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | What to do, or 0 for no order |
| 1 | 1 | Throttle: 0 to 10, tenths or nearly (`0x5a3de8`) |
| 2 | 3 | Three numbers, as the command has them |
| 6, 8 | 2 each | Whom to do it to, second: two kinds, as a trigger's, and their two numbers |
| `0xa` | 1 | 1 for either; 0 for those that are both |
| `0xc` | 4 | Whom to do it to, first: a kind and its number, twice |
| `0x10` | 1 | 1 for either; 0 for those that are both |
| `0x12` | 1 | Speed in fives, 0 for the throttle's (`0x4a7d73`) |
| `0x14` | 8 × 8 | Points on the way, as a start's |

A command starts one of the computer pilot's plans
([small-files.md](small-files.md#the-pilots-plans-paiplanpln-paiplanplo)),
by the table at `0x5a4740`:

| Command | What to do |
|---|---|
| 0, 28 | Stay |
| 1, 50, 29 | Fly home; into hyperspace, a starship too |
| 2, 3, 21 | Fly the points; evading; as a starship |
| 4 | Meet up, in formation |
| 5, 44 | Lie disabled |
| 6 | Wait to be boarded |
| 7, 8, 42 | Attack; attack escorts; attack whoever's there |
| 9, 10 | Go after attackers; escort |
| 11, 27 | Disable; as a starship |
| 12 to 16, 31, 32 | Board to give, to take, to exchange, to capture, to destroy; to meet; to repair |
| 17, 18, 39, 40 | Pick up; drop off; let go; deliver |
| 19, 20, 22, 23 | Wait; as a starship, for craft to return and to launch |
| 24, 25, 26 | As a starship: protect; attack |
| 36, 37 | Blow itself up; ram |
| 38, 43, 57 | Orbit; back up; park |
| 45, 46, 47, 52 | Repair itself; change sides; give itself up; pass on cargo |
| 49 | Go through a buoy |
| 53, 61 | Inspect; work on |
| 59 | Start again from the first order |
| 63, 64 | Follow; home in on |

The three numbers, by the plans' code (`0x4a05e0` to `0x4a11c8`):

- The first is how many times to do it, for commands that fly and fight;
  a time, coded [as a message's](#messages-goals-and-teams), for those
  that board, wait, back up, park and work on; the new side for 46.
- The second is how many craft to dock with, the group dropped off, the
  way round an orbit, how far to back up, or the part to work on.
- The third is how many to drop off, or how a starship picks targets
  (`0x4a4106`).

### A group's goal

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 0 what must be so, 1 what mustn't, 2 what earns a bonus, 3 what only gives points *(inferred)* |
| 1 | 1 | The condition: 0 and 10 for a goal not used |
| 2 | 1 | How much of the group |
| 3 | 1 | Points, in 250s, below 0 to lose them (`0x4d1b51`) |
| 4 | 10 | 1 for each team it counts for |
| 14 | 1 | How many players it takes *(inferred)* |
| 15 | 1 | Its place in the list of goals; from 7 on, listed only once met or failed (`0x451d14`) |

### Messages, goals and teams

A message is its number (2 bytes) and 160 bytes (`0x420b89`):

| Offset | Size | Field |
|---|---|---|
| 0 | 64 | Its words |
| `0x50` | 10 | 1 for each team that hears it |
| `0x5a`, `0x6a` | 16 each | What it's said for: two pairs of triggers |
| `0x7a` | | Its sound's name *(inferred)* |
| `0x82` | 1 | Who says it: not said once that group is gone (`0x4d1853`) |
| `0x8a` | 1 | How long after, in coded seconds |
| `0x8b` | 1 | 1 where either pair is enough |
| `0x8c` | 1 | Colour |
| `0x8e` | 16 | What has it never said: a pair (`0x4d17e0`) |

Coded seconds (`0x4d64c0`) are the seconds themselves below 20; below
196, five for each and less 80; and from there ten for each, less 1060.

A team has a goal for each of what must be done, what must not happen,
and what earns a bonus, in that order. A mission is won once all that must be done is (`0x4d0b24`). Offsets in
one:

| Offset | Size | Field |
|---|---|---|
| 0, 16 | 16 each | Two pairs of triggers |
| 49 | 1 | 1 where either pair is enough |
| 51 | 1 | Points, in 250s |
| 56 | 1 | Its place in the list of goals (`0x4d164f`) |

A team starts with its name. From `0x18` on are the teams it's friends
with *(inferred)*, and from `0x22` six messages of 64 characters: two
for winning, two for losing, two for its bonus (`0x4d1231`).

### Briefings

| Part | Size |
|---|---|
| Events | 12810, or 3210 where the header's `0x23b3` isn't `0x62` |
| Icons | 192 × 24 |
| Which teams see it | 10 |
| 128 labels on the map, then 128 texts | 2, and that many characters, each |

The events are words of 2 bytes. The first five are how long the
briefing is, where its editor last stood *(inferred)*, two counts of the
words used, of which the second is the one to go by, and 0. An event is
its time in ticks, what happens, and as many numbers as that takes, by
the program's table at `0x5eec90` (`0x526130`):

| Event | Numbers | What happens |
|---|---|---|
| 1 | | A stop |
| 3 | | A new page: both texts go |
| 4, 5 | Text | The title; what's said below the map |
| 6 | x, y | The map moves there, at once at time 0 |
| 7 | x, y | It's drawn so large |
| 8 | | The icons' marks go |
| 9 to 16 | Icon | One of eight marks is put on an icon |
| 17 | | The labels go |
| 18 to 25 | Label, x, y, colour | One of eight labels is put up |
| 26 | Icon, craft, side | An icon is what it is |
| 27 | 1 or 0, icon | A craft's own picture, up or away |
| 28 | Icon, x, y | An icon is put there |
| 29 | Icon, 0 to 4 | It's turned |
| 30 | Region | The map is another region's, with its own icons |
| 31 | One | Not used in the files |
| 34 | | The end, at time 9999 |

An icon is its craft (1 byte), side (1 byte), x, y and heading (2 bytes
each) at its start, and more that isn't known.

### Texts

Each short text is a zero byte for none, or 64 bytes: three for each of a
group's eight goals, 840 for the teams' goals, and 3072 for the orders of
192 groups, however many there are. The long texts are the debriefing,
the hints and the description. In all of them `$` is a new line.

### A skirmish

5192 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 64 | Name |
| `0x40` | 4 | 6 in every file |
| `0x48` | 16 × 20 | Groups: number, craft (0 for none), 2 bytes each, and more: small numbers from 13 on, such as how many and how well they're flown *(inferred)* |
| `0x188` | 16 × 276 | More of each group |
| `0x12c8` | 15 × 4 | Options: the first is how many teams, the fourth how many craft in each *(inferred)* |
| `0x1304` | 16 × 20 | The groups' names |

## In Reluva

`parseMission` and `parseSkirmish` (`src/engines/xwing/formats/mission.h`)
read the main of the fields above, and refuse a file that doesn't end
where its parts do, or whose briefing has an event the game hasn't;
version 17 isn't read. The data viewer's Missions page maps where the
groups of a region start, and shows the words, and what each group comes
for, does and is to the goals, in words of its own
(`formats/mission_words.h`), craft by their names in `SHIPLIST.TXT`.
`reluva-tool xwing formats <install> -only .tie` reads them all.

## Sources and checks

- **Where the facts come from:** the program's readers and its writer, at
  the addresses above, and the files.
- **How it was checked:** all 61 missions end at their last byte with
  these sizes. Every group's craft is one of `SHIPLIST.TXT`'s, and names
  agree with it: the *PES Enkidu* of the prologue's fourth mission, a
  Pursuer, has the Pursuer's number. The points' last number is 0 or 1 in
  every order and start. The briefings' events fill the words they say
  they do in all 61, with nothing over. Conditions that the goals' texts
  speak of agree with them. `xwing.unit.missions` reads one of each made
  in the test.

## Open questions

- A group's bytes at `0x18`, `0x7b` and `0xe29` to `0xe37`, a few
  values of its status, and `0x23b1`, `0x23b4` and `0x23b5` of the
  header.
- How long a tick of the briefings is, and the rest of an icon.
- What each of a skirmish's bytes is.
