# Dark Forces: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **How the text files are read:** which lines may be missing, what's
  passed over, and that numbers are cut off and not rounded
  ([inf.md](formats/inf.md)). It shows in phase 6. For the levels, objects and
  models it's settled, as they come out as in the original's memory.
- **The headlight and shots lighting the walls**
  ([drawing.md](systems/drawing.md#light)). They show in phase 7.
- **`QUARTER.VOC` at half its speed:** what follows from every sound playing
  at one rate ([voc.md](formats/voc.md#behaviour)). It isn't one of a cut
  scene's, so it hasn't been heard. It shows in phase 7.
- **What the cut scenes' files don't use:** the cuts 4 to 11, 15, 16, 18 to
  20, 24 and 25, and their colours 2 and 5
  ([cut-scenes.md](systems/cut-scenes.md#cuts)), four signs of the music's
  cues ([cutmuse-txt.md](formats/cutmuse-txt.md#behaviour)), and iMUSE's hook
  `0x80` ([imuse.md](../../../../common/audio/imuse.md)). A film or list made
  for it, played in the original, would settle each.
- **What an agent carries** and the supplies, by mission
  ([darkpilo-cfg.md](formats/darkpilo-cfg.md#record)): Reluva writes what the
  original has for a new agent. It shows in phase 7.
- **The settings no menu has,** and the numbers of the joystick
  ([jedi-cfg.md](formats/jedi-cfg.md#layout)). They show in phases 6 and 7.
- **The search order's place for the archives:** that the GOBs may be on
  the CD ([game-files.md](systems/game-files.md#in-reluva)).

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
- **Two of the keys in `JEDI.CFG`,** those for strafing in strafe mode
  ([jedi-cfg.md](formats/jedi-cfg.md#fourth-part-the-controls)): they have the
  turning keys at first. A mission played with others there would settle it.
- **A level's `MUSIC` line** isn't its music ([lev.md](formats/lev.md#head)).
  Playing a level in the original with another name there would settle it.

## Guessed

None yet.

## Settled

- **The loose `CUTSCENE.LST`** isn't what makes the opening play, and isn't
  one of the game's files (December 2026: the original run with it and
  without, [game-files.md](systems/game-files.md#the-opening-and-a-loose-cutscenelst)).
