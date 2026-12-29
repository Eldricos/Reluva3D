# Unreal Tournament 2003 Demo: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Its writes.** The demo writes its settings (`System/UT2003.ini`,
  `User.ini`) and its log into its own folder. Reluva keeps them in the
  game's saves folder, and leaves the game's folder as it was
  ([how it runs](../../README.md#how-it-runs)).

- **Its copy of memory.** The program's own copy (`UT2003.exe+37f0`)
  runs as Reluva's, for speed. It writes the same bytes; the registers
  its callers don't read (EAX, ECX, EDX, the flags but DF, and the MMX
  registers) are left otherwise
  ([replaced functions](../../../../common/x86/replaced-functions.md)).

## Bugs fixed

None yet.

## Not yet as the original

- **Sound.** ALAudio.dll's sound goes through Reluva's DirectSound and
  mixer, but hasn't been heard: the runs checked had no sound output.
- **Network play.** Internet and LAN play haven't been tried, nor its
  master server list.
- **Speed.** Under emulation the demo draws about 15 frames a second
  in a match. On a Pentium III of the readme's 733 MHz it would draw
  more.
- **The other maps.** BR-Anubis, CTF-Citadel and CTF-Orbital2 haven't
  been played.
- **Windows' own controls.** The common controls and the rich edit box
  the demo's log window and editor dialogs ask for are drawn as plain
  windows; the demo itself shows none of them while it plays
  ([the stand-ins](../../../../common/x86/windows.md#windows-xps-calls-providexpcalls)).

## Additions outside the game

None yet.
