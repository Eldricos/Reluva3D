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
- **Many commands do nothing:** the notebook, the menus,
  the puzzles and the saves are passed over
  ([interpreter.md](systems/interpreter.md#in-reluva)).
- **The inventory is partly there**
  ([inventory.md](systems/inventory.md#in-reluva)): putting one item to
  another does nothing, as the special items' callbacks aren't there;
  the menus, the letters and the notebook's panels show nothing; no
  item is kept from one level to the next; the screen sprites aren't
  cleared when a panel is shown.
- **A movie's sound track isn't chosen**: `SH_Play_Movie`'s second
  number is passed over, the first track played; no script gives one
  and no movie has two ([movies.md](systems/movies.md#in-reluva)).
- **Clicks are taken when the button is pressed**, where the original
  takes them when it's let go.
- **The game steps 30 times a second**, where the original steps as fast
  as it draws, its turning a step's
  ([interpreter.md](systems/interpreter.md#open-questions)).

## Additions outside the game

None yet.
