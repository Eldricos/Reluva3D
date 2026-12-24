# Star Trek: New Worlds: mission scripts

> **Status:** partial · **Code:** `src/engines/newworlds/game/mission_script.cpp`, `src/engines/newworlds/game/mission_scripts.cpp`, `src/engines/newworlds/game/script_effects.cpp` · **Checked against:** the exe's code, and recordings of each mission played · **Confidence:** from the code unless marked

## Overview

The original keeps each mission's logic in STNW.exe, as a network of
script nodes in the mission's records: timers, raids (the watches on
scans, captures and destructions), spawners, materials top-ups, the build
lists' unlocks and the pass and fail lists. None of it is in the data
files. Reluva runs missions from scripts of its own, one file a mission
and side, that follow the game's logic as studied in the executable: the
same objectives and fail criteria (the mission's strings, by id),
triggers, conditions and delays, in Reluva's own format and words.

## How it works

### The script engine

- **Script nodes** are the mission records' 0x170-byte records (the side
  setup's arguments 2 and 3, [exe-tables.md](../formats/exe-tables.md#levels)),
  built by 0x57dd46, 0x57debb, 0x57ef3c and 0x57f3b3: raid 0x5810c4, scan
  0x57e637, spawner 0x580f34, materials top-up 0x5805e3. Each tick runs
  the nodes with the tick number before the world (0x52d260).
- **The build lists:** a script node message naming an entry, sent to
  `<Race>_Engineering_DB` (0x5b7f80, 0x5b7c00), opens one of its locks
  ([economy.md](economy.md#the-build-menu)). So scripts can only reveal
  entries, never hide them.
- **Stances:** each side's stance towards the others, with an attack
  tolerance: the hits a neutral side takes from an attacker before it turns
  hostile towards that attacker only (the setter 0x5cde40, the counter
  0x5cdec0, called from weapon fire at 0x5c2d47 and 0x5c2ef2); when a side
  becomes neutral its counter towards that attacker is reset. This applies
  to all sides. Values: mostly 1; the Taubat 5 in most missions; R1
  Romulans 3 towards the Taubat; F3 Klingons and Romulans 0 for slots 0–3.
- **The escape pods** (K7) are scan raids: destroying one only sends
  "lost" and doesn't fail the mission ([field-work.md](field-work.md#raids)).
- **Message faces:** each of the exe's mail strings names its sender's
  face, a number into the race's list of 40 (`~NNN~`, parsed at 0x52ea60;
  [crew.md](crew.md#messages-faces)).

### Timer script nodes (type 11)

A script node record is built by `0x57debb`:

| Field | Argument | Meaning |
|---|---|---|
| +0 | 0 | type |
| +4 | 1 | name |
| +8 | 2 | running from the start |
| +0xc | 3 | flag (not passed to the timer) |
| +0x10 | 5 | period, seconds |
| +0x14 | 6 | not yet known |
| +0x1c on | 7 on | message, then up to eight targets |

The timer is built at 0x5b1970, its period in ticks (×16), with vtable 0x624854.

**States:** 0 stopped, 1 started, 2 counting, 3 fired.

**Messages (0x5b1b60):**
- `Start_running` arms a stopped timer.
- `Stop_running` stops it.
- `Restart` re-arms it from any state.

**Tick (0x5b1a40):**
- A started timer schedules its firing one period on.
- When the time comes, a `Random Event` goes to one target at random and the timer counts again.
- Any other message goes to every target, and the timer stops.

A woken timer fires one period later (the random raids' first: the timer's
vtable 0x624854, messages 0x5b1b60, tick 0x5b1a40), and the scripts follow
that, the Klingons' and Romulans' alike.

### Script effects

- **Stock** given, taken and topped up; a group damaged, beamed up, driven
  along a route; units spawned; meteor and electrical storms over a zone;
  the disease. And the events the game's area, build-and-hold and disease
  monitors give: inside / outside `<who> <zone>`, beamed-up `<group>`,
  standing `<what> <seconds>`, infection `<percent>`, cured.
- **The disease,** a tick: the colony's plain crew (in its buildings and
  pools) visited one at a time, in turn, each with a health of 256 whole.
  While it spreads, one who's well catches it on a roll under 10, one who
  has it loses 10 on a roll under 4, and dies at none; once the cure has
  begun, one who has it gets 10 back on a roll under 60, up to what they
  had, then is cured. The percentage is of the crew when it began; the
  cure's end is when nobody has it.
- **Groups** count by class ([ai.md](ai.md#group-counts)).

### Meteors

- **Meteors** (the zone's 0x5b7360): one each period, landing at a random point of the zone; type 215 (constructor 0x587774), from 40000 up along (300, 400, −500) × s a tick, s from 0.5 to 1.5 (a fixed direction: towards +x and +y, 45° down; 2.7–8 s of flight); its sounds (the task 0x5fd830, handles from the table 0x64f458): meteor4 (fedactor.cat, −1800) once as it's made, following it down, and kliactor.cat's shield7 (−2000) once where it lands (0x5fdc7c; on a unit, only when the damage call returns false), with an explosion object, type 132 on the ground or 131 on a unit, both played out; neither sound nor the trail and explosion are hidden by the fog (only the head's model, for a slot other than the player's, 0x5d7ed0); sprites (glblgame.cat): meteor.lbp the head (64 × 64, one frame), metrail.lbp the trail's puffs (4 × 8 frames, fading), explode.lbp the impact (4 × 8: a flash, a fireball, debris, smoke). Reluva draws them, colour by alpha added; their sizes were first the recording's, since replaced by the exe's effect tables (below), and the impact's 32 frames run a frame a tick, 1.6 s (a recording of 2026-11-13 19:48 shows one bright for about 1.35 s and its smoke a little longer; Reluva had played them in 0.6 s). Reluva flies it so, plays both sounds (shield7 at 0.8 of the rumble's gain), draws the trail and impact whatever the fog, and lands its 30 damage at the end of the flight; its trail (fainter than the head) and, on a unit it hits, a yellow-green glow with a white core where it struck, fading over half a second before the debris, are drawn as a side-by-side recording of R8 shows them (they had been a flat green disc the size of the whole building). Traced since (the effect definitions built by 0x50b560; the trail emitter 0x5da670; the explosion objects 0x5dbd00, ground, and 0x5dba00, on a unit; the debris 0x5daac0): the head is a flare (0x52d0d0 -> 0x50bff0), meteor.lbp at size 0.2125, added over the world, half 10000 x size / sqrt(depth) pixels across, with 14 lens-flare ghosts (the flare's table 0x65fbd0; the meteor head's sizes 4 times the standard set's, flare_a's the standard): each one of lns_brn, lns_glow, lns_spec, lns_blue, lns_orng, lns_dot, lns_bgrn and lns_yell (lns_ring is in the archive but unused), centred at t along the line from the screen's middle to the flare (centre + (flare - centre) x t), half 100 x its size x the flare's size pixels across, its alpha min(1, 2 x strength x 33.94 / sqrt(depth)), added. 0x65fad8 is the white colour table the flares use, not a size table. The trail: a puff a tick, left where the meteor was, metrail.lbp's frames 3 a tick (11 ticks), 800 across, blended, not added. A ground impact: flare_a.lbp's yellow flare at size 0.85, 20 up, its strength by tick from 0x66f7b0 (0.85 down to 0.128, 16 ticks), and debris, a particle a tick for 16 ticks thrown out 45 degrees up at 50-200 a tick from 50 out, slowed by 1 / (1 + 0.001 speed) a tick, each explode.lbp's 32 frames a frame a tick, 800 across, added. A hit on a unit: the flare alone, no debris. The green on a struck building is no shield effect: it is the struck unit's race impact model (its damage component, 0x5c4e60 -> 0x5c50c0), played on any unit a meteor hits (0x5fdacb; a shield only halves the damage): fimpact blue (Federation), kimpact orange (Klingon), rimpact green (Romulan), mimpact and h_impact red, timpact magenta. Its mesh (geo/*/?impact.geo) is a shallow dish, a cap of a sphere scaled to 1.1 times the unit's radius and turned to face the strike; each quarter of the dish is mapped to a frame of the 4 x 4 sheet with the dish's middle at the frame's corner; a frame a tick, 16 ticks, blended by the sheet's alpha (a disc growing from the middle, then fading). Reluva draws it as that dish seen face on, at the unit's middle. Reluva draws them so; its sizes had been the recording's (head 350, puffs 250 every two ticks, impact 1350 at 1000 up, a yellow-green glow on a unit then debris).

### Reluva's scripts

A script is a text file in Reluva's own format, described at the top of
`src/engines/newworlds/game/mission_script.h`:

- **Objectives** are the mission's own strings, named by their id in its
  table (`objective 16` is `fed01.stb`'s string 16), so their text comes
  from the player's game data and none of it is copied. A `hidden`
  objective appears only when revealed; an `optional` one doesn't hold up
  the end.
- **Fail conditions** name the table's fail string: `lose 21 destroyed
  colony-hub`; `fail` loses 20 script seconds after the event.
- **Messages are Reluva's own words** for what the game's messages say,
  with the sender the game used and its face (`say science:20 "..."`).
- **Sites and zones** are named places and rectangles in map positions
  (eighths of a block, row first, [gmf.md](../formats/gmf.md#map-positions-in-the-game)).
- **Events** are what the game's nodes report (a building finished, a scan,
  a capture, a timer, a monitor's count, a rival's success), and **actions**
  what they do (objectives, messages, timers, stances, the computer's
  orders, stock, damage, spawns, meteors, storms, the disease).
- **Generic rules** (`mission generic`) are the messages every mission
  shares: a building finished, a mine exhausted at a position, short of
  power, resources or crew, a rival's hub destroyed or mission failed.

Each script ends with what it can't say yet ("Not expressible yet").

## In Reluva

The scripts are `.nws` files in `src/engines/newworlds/game/scripts/`
(listed in `src/engines/newworlds/game/scripts/scripts.cmake`), built
into the program (`cmake/EmbedFileTable.cmake`): `generic.nws`, then a file
for each mission and side. `src/engines/newworlds/game/mission_script.cpp`
reads and runs them, `src/engines/newworlds/game/script_effects.cpp`
carries out their effects in play. The data viewer's missions page plays a
mission's script a step at a time with **X** (**Z** stops).
`reluva-tool newworlds script-check` runs every mission's script headless.
Tests: `tests/engines/newworlds/unit/scripts.cpp`.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given, its
  mail strings matched to the scripts' lines by mission, side, sender and
  wording; recordings of each mission played for the order of events
  ([research/play.md](../research/play.md)).
- **How it was checked:** `script-check` and the full play check
  (`reluva-tool newworlds play-check`) over every mission and side.

## Open questions

- What each script can't express yet, listed at the end of its file.
