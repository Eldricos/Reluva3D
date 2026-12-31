# SimAnt: unconfirmed items

What Reluva does that hasn't been checked against the running original:
it hasn't been seen running on Windows 3.1.

## Read from the code, not seen running

- **What 0, 1 to 4 and X do** ([controls.md](systems/controls.md)), from
  the routines each key calls and their names in the game's symbol file.
  In a few states (a queen starting a nest, playing the spider) the same
  keys do other things, which weren't followed.

## Seen running, not traced in the code

- **The game's speed.** Its clock is Windows', in milliseconds, and its
  timers come by the PC's, 18.2 times a second at most, but how fast it ran on a computer of the time hasn't been
  compared. At Ultra the program runs as fast as it can, so it's faster here
  than it was then.

## Inferred

- **Windows hands out the selector freed last first**, which the game's
  sound effects rely on: [cpu16.md](../../common/x86/cpu16.md).

## Guessed

- **Help for something with no topic** opens at the contents. What
  Windows 3.0 did with a number that isn't in the file wasn't checked.

## Settled

None yet.
