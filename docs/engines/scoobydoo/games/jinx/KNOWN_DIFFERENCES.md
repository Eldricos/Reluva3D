# Scooby-Doo! Jinx at the Sphinx: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

<!-- Each item: what the original does, what Reluva does, and why, with a
link to the page that has the details. Say whether a setting gives back
the original's way. -->

## By choice

<!-- Deliberate: conveniences, and what the original can't do on today's
systems (a CD check, a mode the hardware no longer has). -->
| The original | Reluva | Why |
|---|---|---|
| Loses a click whose press and release both come while it's busy, as it reads the buttons' latest state between frames | Gives the game one press or release at a time, the next once it can have read the last | Emulated, it is busy for longer than a click; no setting gives the original's way. [systems/running.md](systems/running.md#how-the-game-reads-the-mouse) |

## Bugs fixed

<!-- The original's own bugs that Reluva doesn't reproduce. -->
None yet.

## Not yet as the original

<!-- Known gaps: behaviour not done yet, or done differently for now. -->
None yet.

## Additions outside the game

<!-- What Reluva adds around the game: viewers, tools, settings. -->
| Addition | Where |
|---|---|
| Achievements of Reluva's own, and a fair play mode for them, in which the culprit can't be chosen. In the launcher's *More...*. | [systems/achievements.md](systems/achievements.md) |
| The game's controls (the pointer, its button and Escape) bound to any key, mouse button or controller input, the pointer moved by keys or a stick. In the launcher's Game Controls. | [systems/running.md](systems/running.md#in-reluva) |
| A viewer of the game's data: the scenes played with any sequence run in them, the films, the pictures, the sounds with their lips, and the scripts' entries and records. In `reluva-viewer`, not in the game. | [README.md](README.md#using-it) |
