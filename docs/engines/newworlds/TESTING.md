# Testing (Star Trek: New Worlds)

## Automated checks

### Unit tests

`tests/engines/newworlds/unit.cpp`, without the game's files:

| Suite | What it checks |
|---|---|
| `newworlds.unit.archives` | `.cat` names, reading, and rejecting damaged archives |
| `newworlds.unit.files` | String tables, textures, `.geo`, `.gmf`, `.mdl`, `.arf`, `.fif`, `level.dat`, model textures |
| `newworlds.unit.game` | Briefings, the mission scripts (every recorded mission's walkthrough), the colony, star systems, model poses, the economy, the world |
| `newworlds.unit.render` | The rasterizer |

### The engine test

`tests/engines/newworlds/engine.cpp` (`newworlds.engine`), without the
game's files: a made-up install (the 24 archives, one with the tutorial's
map and one with the cursors; `level.dat`; a stand-in `STNW.exe` with the
front end's four dialogs and their art) played through the engine on a
headless system. Game Options' Accept Settings, Single Player Campaign,
the tutorial's briefing to play, a few of play's keys and buttons, Ctrl+X
and Exit. It checks that `game.ini` is written in the saves folder and the
install is left as it was, and records the screens and cursors in
`data/engine-record.txt`. The same run with the briefing's Next moved to
another key in Game Controls goes the same way; with the old key, held
back, it doesn't. Its other cases: Verify Game Files on the made-up
install (`STNW.exe` gone and an archive damaged are each named, and an
empty `level.dat` is), and Game Controls' translation of moved actions to
the game's own keys and buttons.

### Not there yet

- **The game-files test**: see
  [DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests) for what it is.
- **Pause and the frame rate by hand:** the launcher's pause (Pause/Break,
  and on losing the focus) and frame limits, checked in play with the
  game's files.

### With the game's files, by hand

- `reluva-tool newworlds cat-probe` on the install: all 24 archives of the
  retail install pass ([cat.md](cat.md#verified)).

## Against the original

What to play and record in the original to check Reluva against it, and
fill what's still unknown: [vm-checklist.md](vm-checklist.md). What's
unconfirmed so far: [UNCONFIRMED.md](UNCONFIRMED.md).
