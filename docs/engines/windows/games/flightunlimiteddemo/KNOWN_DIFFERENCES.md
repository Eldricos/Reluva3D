# Flight Unlimited Demo: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Its writes.** The demo writes its pilot's logs into its own folder.
  Reluva keeps them in the game's saves folder, and leaves the game's
  folder as it was ([how it runs](../../README.md#how-it-runs)).

## Bugs fixed

- **Quitting.** The demo's exit function is called again while its exit
  list runs, from the list's last entry, so the list would run twice and
  call through its empty entries. Reluva ends the program at the second
  call, as ExitProcess would ([the guard](../../records.md#the-exit-lists-guard)).
  How Windows 95 would end it isn't known *(inferred)*.

## Not yet as the original

- **Flying.** The lessons and flying haven't been reached in Reluva. The
  tour of the office stays at its fusebox, and nothing past it has been
  tried. What the demo's flying needs of Windows may not be there yet.
- **Sound.** Its sound plays through Reluva's DirectSound and mixer, but
  hasn't been heard: the runs checked had no sound output.
- **Pause.** Losing the window's focus pauses the program, but how the
  demo takes the time it lost hasn't been checked.

## Additions outside the game

None yet.
