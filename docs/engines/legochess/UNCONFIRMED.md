# LEGO Chess: unconfirmed items

What Reluva does that hasn't been checked against the original running on
Windows, which hasn't been tried: the program has only been seen in
Reluva's emulator. What the first look at the files left open is in
[the first survey](research/first-survey.md), with its own marks.

## Read from the code, not seen running

- **The stories go on without their films.** *Missing Content* says the
  game plays without them: the code passes over a film that isn't there,
  and the start-up was seen to, but no story has been played
  ([game-files.md](systems/game-files.md#without-the-cd)).

- **What the right button does.** One place looks at it (0x4167b7), which
  hasn't been reached. Reluva passes the button on
  ([controls.md](systems/controls.md#the-games-keys)).

- **What the faces' flags do** is read from the DirectX plug-in. Software
  and Glide may differ ([fmp.md](formats/fmp.md#a-surface)).

- **Each award's number in the player's file** and what wins it. The
  certificates were seen with the numbers set by hand
  ([lcs.md](formats/lcs.md#the-player)).

## Seen running, not traced in the code

- **Software's message boxes are black** (seen at 1024x768), where the other renderers' show
  the board through them ([running.md](systems/running.md#its-renderers-and-their-settings)).
  The plug-in draws them itself, so it's taken for the original's way.

## Inferred

- **An install can leave the `.res` archives on the CD.** *Discs Needed*
  is for such an install. None has been seen
  ([game-files.md](systems/game-files.md#the-install-and-the-cd)).
- **`Video Settings`' first number** is a window in place of the full
  screen. Reluva leaves it 0, as the program's own dialog does.

- **What the opening book's numbers mean** is told by their values
  ([bok.md](formats/bok.md)).
- **How far a capture's camera is rolled:** 65536 to a turn, by the few
  values there are ([cut.md](formats/cut.md#the-camera)).

## Guessed

- **Network games between two machines** work as on one, where they were
  tried ([network.md](systems/network.md)).
- **The certificate's page** is A4 at 150 dots an inch. The program goes by
  what the printer says, which was each player's own
  ([certificates.md](systems/certificates.md)).
- **The pieces' own animations play 30 frames a second** in the viewer, as
  the captures do ([ani.md](formats/ani.md#in-reluva)).
- **The controller's defaults and the pointer's speed.** The original takes
  no controller, and none was there to try.
- **The music's loudness against the effects'.** The effects are recorded
  as loud as they go and the music, through Reluva's synthesizer, is
  quieter; on the sound cards of the time it may have been otherwise.
- **Releases in other languages have the same names for the program and
  its text,** and the same films. They're looked for by those names, as an
  unknown release.

## Settled

None yet.
