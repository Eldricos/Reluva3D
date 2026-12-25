# Star Trek: New Worlds: plan

What's left of the fix plan that brought the engine in line with the
release (`STNW.exe` of 17 Aug 2000). The plan as it was worked, with its
dated findings, is in [research/release-check.md](research/release-check.md)
and the notes after it; the facts are on their pages.

## Goal

The English retail release played from its own front end as the
original plays it: the single-player campaign for each race and the
tutorials, each rule as `STNW.exe` has it, checked against recordings of
the original where they show it.

## Phases

1. **Groundwork** (done): the executable's tables read and checked
   (`exe-dump`, `exe-check`), resource ids in the archives
   ([exe-tables.md](formats/exe-tables.md)).
2. **Game flow and briefings** (done): the campaign chain, `game.ini`'s
   progress, the briefings as the exe's records
   ([front-end.md](systems/front-end.md), [briefings.md](systems/briefings.md)).
3. **Rules and mission data** (done): stances and tolerances, the build
   lists, starting objects, raids ([mission-scripts.md](systems/mission-scripts.md),
   [starts.md](systems/starts.md)).
4. **Portraits and models** (done) and **world rendering and sound**
   (done): tile slots, material lists, environment maps, planet records,
   sky, decor, ambient sounds ([rendering.md](systems/rendering.md),
   [sound.md](systems/sound.md)).
5. **Play against recordings** (in progress): movement and routing, bees,
   transports, combat and effects traced and matched one recording at a
   time ([movement.md](systems/movement.md), [bees.md](systems/bees.md)).
   Still open:
   - the burst's last pulse, and the construction bee's climb's end: the
     code and the recordings disagree
     ([research/traces-2026-11-13-to-20.md](research/traces-2026-11-13-to-20.md),
     [research/traces-2026-11-21.md](research/traces-2026-11-21.md));
   - the two routing rules kept as Reluva's, until the game's own rules
     clear J3's and J4's held units ([movement.md](systems/movement.md#routes));
   - the briefing camera's last details (a carrier's bays in its radius, a
     reused camera's orbit angle) ([briefings.md](systems/briefings.md));
   - the recordings' extra construction cycle a face
     ([construction.md](systems/construction.md#construction)).
6. **Next:** what each mission script can't express yet; multiplayer.
   The game-files test is done
   ([TESTING.md](TESTING.md#the-game-files-test)).

## Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-11 | The release's executable and recordings of play are the only sources | Clean-room: every value checkable in the player's own copy ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md)) |
| 2026-11 | Where the code and a recording disagree, follow the recording and say so | What the player sees is the test; the conflict stays open on its page |
| 2026-12 | The game has no saved games, so the launcher offers none | The player confirmed the original has none ([saves.md](systems/saves.md)) |
