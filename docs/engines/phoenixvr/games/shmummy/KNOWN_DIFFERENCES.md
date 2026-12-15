# The Mystery of the Mummy: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Pictures in 24-bit colour.** `game.exe` takes its pictures to the
  display's 16-bit colour, with error diffusion; Reluva keeps the 24 bits
  the codec gives, which look the same but for the dither's grain and
  banding ([vr.md](formats/vr.md#colour)).

## Bugs fixed

None yet.

## Not yet as the original

- **It starts at level 1**, not at the logos and the main menu
  (`Script.lst`), and ends with it.
- **Many commands do nothing:** sounds, music, movies, messages, the
  inventory, the puzzles and the saves are passed over
  ([interpreter.md](systems/interpreter.md#in-reluva)).
- **The game steps 30 times a second**, where the original steps as fast
  as it draws, its turning a step's
  ([interpreter.md](systems/interpreter.md#open-questions)).

## Additions outside the game

None yet.
