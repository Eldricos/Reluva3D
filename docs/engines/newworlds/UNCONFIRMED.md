# Star Trek: New Worlds: unconfirmed items

What Reluva does that hasn't been checked against the running original.
Each page's open questions say more; the dated notes in
[research/](research/README.md) say what was traced and recorded when.

## Read from the code, not seen running

- **Most of play's rules** are traced in `STNW.exe` and checked against a
  recording only where a recording shows them: each system page marks
  which ([systems/](systems/)).
- **Where the code and a recording disagree:** the burst's last pulse
  ([combat.md](systems/combat.md#open-questions)) and the construction
  bee's climb's end ([research/traces-2026-11-21.md](research/traces-2026-11-21.md)),
  both left open.

## Seen running, not traced in the code

- **How fast the bees carry ore** (about 2 t a second from each mine, from
  the training missions' timings) ([economy.md](systems/economy.md#still-open)).
- **The recordings' extra cycle a face** in construction, which the code
  read doesn't explain ([construction.md](systems/construction.md#construction)).
- **Map positions** are eighths of a block, row first, as the mines
  reported exhausted showed ([gmf.md](formats/gmf.md#map-positions-in-the-game)).
- **The six ores' deposit kinds** as the Tricorder named them in the
  Romulan recordings; magnesite's only partly read
  ([gmf.md](formats/gmf.md#resource-deposits)).

## Inferred

- **The terrain codes as heights:** the tile reader skips them, so what
  the game uses them for isn't known ([gmf.md](formats/gmf.md#terrain-codes)).
- **The font blend** by each pixel's brightness; the game's isn't traced
  ([fif.md](formats/fif.md#in-reluva)).

## Guessed

- **`.mmb`'s second byte** as the number of levels ([lbp.md](formats/lbp.md#texture-sets)).
- **`ksmile_m.lbp`** as an unused test sprite ([lbp.md](formats/lbp.md#colour-keyed-textures)).

## Settled

- **2026-11 to 2026-12:** the placeholders of the first play layer, the
  starting colonies placed from recordings, the tile numbering fitted by
  hand, and the interface drawn from recordings were all replaced by the
  exe's own tables and code; what they were is kept in
  [research/game.md](research/game.md), [research/colony.md](research/colony.md),
  [research/map-tile-fit.md](research/map-tile-fit.md) and
  [research/interface-from-recordings.md](research/interface-from-recordings.md).
