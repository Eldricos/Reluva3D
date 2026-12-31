# Quake II Test: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **Its parts.** The XP era's calls and Winsock come from
  `windows-needs`' scan of the program; the network it needs, the
  counter and the memory from where it stopped
  ([how it was worked out](REVERSE_ENGINEERING.md)).

## Seen running, not traced in the code

- **Its screens.** What it shows (the recorded demo, the menu, a
  map) is as Reluva ran it. It hasn't been compared with the test
  on Windows 95.
- **The memory it needs.** 128 MB runs out while a map's models load;
  256 MB has been enough for the demo and a game. Between them hasn't
  been tried.
- **The OpenGL renderer's models.** Drawn by `ref_gl.dll` on Reluva's
  OpenGL, or its MiniGL alike, the player's weapon and hand are much brighter and yellower
  than the software renderer draws them; the walls aren't. Whether the
  test's own `intensity` setting does that on Windows hasn't been seen.
- **"GetProcAddress found no IsTNT".** Reluva's output has this twice
  as the test starts. Which of its libraries asks, and for what, hasn't
  been traced; it goes on.

## Inferred

- **The machine's own network** answers as a PC with its network
  software and no card: what such a PC answered to a datagram for
  another machine hasn't been seen
  ([Winsock](../../../../common/x86/winsock.md#the-machines-own-network)).

## Guessed

None.

## Settled

- **The error after the recorded demo.** The readme says the demo plays
  once and ends in an error, and the bytes after `demos/demo1.dm2` in
  the pak are the next file's: they're read as a message's length of
  over a billion.
