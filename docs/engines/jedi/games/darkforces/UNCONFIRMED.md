# Dark Forces: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **Settings of the machinery that no level uses**
  ([machinery.md](systems/machinery.md)).
- **Esc when the player is dead** starts them again. It may also open the menu in the
  original ([moving.md](systems/moving.md#dying)). Trying it there would settle it.
- **The mouse in a mission, a joystick's clicks, the words, and how loud its sounds are**
  ([moving.md](systems/moving.md#how-it-works)): from the code, and not heard or
  seen beside the original. A recording of it played would settle them.
- **That the bosses' tunes are never played,** and that the menu holds the music where it
  is ([music.md](systems/music.md)). A boss fought in the original, and its sound recorded as the
  menu opens, would settle them.
- **`QUARTER.VOC` at half its speed:** what follows from every sound playing
  at one rate ([voc.md](formats/voc.md#behaviour)). It isn't one of a cut
  scene's, so it hasn't been heard: it sounds as a super charge ends.
- **What the cut scenes' files don't use:** the cuts 4 to 11, 15, 16, 18 to
  20, 24 and 25, and their colours 2 and 5
  ([cut-scenes.md](systems/cut-scenes.md#cuts)), four signs of the music's
  cues ([cutmuse-txt.md](formats/cutmuse-txt.md#behaviour)), and iMUSE's hook
  `0x80` ([imuse.md](../../../../common/audio/imuse.md)). A film or list made
  for it, played in the original, would settle each.
- **What an agent carries** and the supplies, by mission
  ([darkpilo-cfg.md](formats/darkpilo-cfg.md#record)): an agent who has come some
  way with more than at first, taken from each to the other, would settle it.
- **The settings no menu has,** and the numbers of the joystick
  ([jedi-cfg.md](formats/jedi-cfg.md#layout)).
- **The search order's place for the archives:** that the GOBs may be on
  the CD ([game-files.md](systems/game-files.md#in-reluva)).
- **What a *Standard* install holds.** Its size, and what it leaves on the CD, are published; which of the `LFD`
  files it has is taken from the names in `INSTALL.EXE`. Such an install would settle it.

## Seen running, not traced in the code

- **Which keys and clicks the menus take,** for the most part: what each does
  was tried, not every way there read ([menus.md](systems/menus.md)).

## Inferred

- **The English release as it was sold.** It's recognised by `DARK.EXE`,
  which is at hand, and by `DARK.GOB`'s size, which is from two published
  listings, as is the MD5 that Verify Game Files checks it with
  ([game-files.md](systems/game-files.md#telling-the-releases-apart)). A
  copy with that `DARK.GOB` would settle it.
- **Other releases.** The other languages, and an earlier CD if there was
  one, are taken for the game by its files' names, and called an unknown
  release. A copy of one would settle it.
- **How far the mouse turns the player** ([moving.md](systems/moving.md#keys-and-mouse)):
  the program gives DOS's mouse driver a sensitivity (`0x1800b`), and what that does is
  the driver's. Reluva takes 50 of 100 as the mouse's own steps, and the others in
  proportion. The same hand's moves in both would settle it.

## Guessed

None yet.

## Settled

- **How the text files are read,** that numbers are cut off and not rounded, and the
  keys for strafe mode (December 2026: the levels and their machinery come out as in
  the original's memory, and stay so as they're walked through).
- **The loose `CUTSCENE.LST`** isn't what makes the opening play, and isn't
  one of the game's files (December 2026: the original run with it and
  without, [game-files.md](systems/game-files.md#the-opening-and-a-loose-cutscenelst)).
