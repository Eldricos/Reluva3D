# Scooby-Doo! Jinx at the Sphinx: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

None yet.

## Seen running, not traced in the code

None yet.

## Inferred

- **A bottle in the bottle game is clicked where its first struck
  picture shows.** Rests on the game making each bottle's clickable from
  its animation (0x454173, 0x42fab0), not traced further. Clicks at a
  bottle's edges in the hosted game would settle it
  ([systems/activities.md](systems/activities.md#in-reluva)).
- **A rug in the rug game is clicked where its picture shows.** Rests on
  the game giving each rug a click handler from its animation
  (0x458640), its area not traced. Clicks at a rug's edges in the hosted
  game would settle it
  ([systems/activities.md](systems/activities.md#in-reluva)).
- **The *Quit?* screen's answer is done at its part's cue.** Rests on
  each of Scooby's two answers ending in a cue, and the scene hanging
  what the answer does on his animation (0x455ea0), not traced through.
  A Yes or No in the hosted game, timed against the part, would settle
  it ([systems/menus.md](systems/menus.md#the-quit-screen)).
- **The Sign In name's letters are spaced by their pictures' widths.**
  Rests on the text's drawing (0x432440) adding a width from each
  letter's picture. A screenshot of a name typed in the hosted game
  would settle it ([systems/menus.md](systems/menus.md#sign-in)).
- **A Sound screen slider's knob is drawn with its corner at the
  track's point for its value.** Rests on the record giving that point
  for the knob's picture (0x4332ee). A screenshot of the screen in the
  hosted game would settle it
  ([systems/menus.md](systems/menus.md#in-reluva)).

## Guessed

- **The prize machine's lights and coin sign are drawn behind its
  prizes, at depth 101.** Rests on nothing traced: the scene sets no
  depth for them (0x4569e4, 0x456b6c), and they don't overlap the
  windows on screen. Where the animation's own depth comes from, traced
  through 0x405f10, would settle it
  ([systems/activities.md](systems/activities.md#in-reluva)).
- **The door puzzle takes no presses while its two lines on coming in
  play.** Rests on nothing traced: the states that play the lines
  weren't read for clicks. A click on a group during the lines, in the
  hosted game, would settle it
  ([systems/activities.md](systems/activities.md#in-reluva)).

- **The viewer's Sign In scroll lists the saved players by name.**
  Rests on nothing traced: the game lists the save folder's files in the
  order `FindFirstFileA` gives them, which wasn't followed. Two saved
  players and a screenshot of the hosted game's scroll would settle it
  ([systems/menus.md](systems/menus.md#in-reluva)).
- **A click on a Sign In row chooses it, and one on the row chosen
  plays.** Rests on two handlers, one choosing a row and one choosing
  it and playing (0x44fbd0, 0x44fc60), what calls them not traced. A
  click and a double click on a saved player in the hosted game would
  settle it ([systems/menus.md](systems/menus.md#in-reluva)).

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->

- **How a Sound screen slider follows the mouse** (December 2026), by
  its handler's code: only the knob takes the mouse, dragged from where
  it was taken hold of, not a click on the track as guessed; Music is
  set as it moves, the others as it is let go
  ([systems/menus.md](systems/menus.md#the-sound-screen)).
- **The main menu comes once its button's sound ends** (December 2026),
  by `WaitForSoundToFinishState`'s code and a run of the game: the
  menu's wipe began 2.4 s after the click, and at once on Escape;
  clicks during the wait did nothing
  ([systems/scripts.md](systems/scripts.md#the-main-menu-button)).

- **What the scripts' records mean** (December 2026): each class's
  fields were traced to the code that reads them
  ([formats/mms-classes.md](formats/mms-classes.md)). Most held as the
  names said; the fright is a clickable's, not an exit's, and the boat
  puzzle's baskets and barrels are points.
- **A click on the diary's book or on the large map does nothing, and
  one elsewhere closes them** (December 2026), by the hit test: the
  first picture hit takes the click, the book's have no handler and the
  map's does nothing, and the diary's and the map's button 0 is the
  place's picture behind them all (0x4103e0, 0x449f99, 0x434310)
  ([systems/screens.md](systems/screens.md#what-a-click-on-a-screen-is-on)).
  In the hosted game, a click off the diary's book, and Escape, closed
  it ([systems/screens.md](systems/screens.md#sources-and-checks)).
- **An animation's kind 11 is a jump to the first frame with its mark**
  (December 2026), by the code that runs an animation's records, the
  same that starts a part at its mark (0x406f62, 0x406c00)
  ([systems/scripts.md](systems/scripts.md#animations)).
- **A film's sound is 22,050 samples a second, and its kind 8 chunks
  leave the frame shown as it is** (December 2026): the game, run to
  its opening film, made its tracks' buffers at that rate; kind 8 sets
  the film's clock but counts no frame, and no film's frame changes
  after one before the next time
  ([formats/mmf.md](formats/mmf.md#the-entries)).
- **A film's SoundBytes runs go on from the track's last sample**
  (December 2026), corrected: they were guessed to start from 0. Each
  track's decoder is made once, as the film opens (0x40a938); the
  game's 76 films sound the same either way
  ([formats/mmf.md](formats/mmf.md#the-sound)).
- **The culprit is chosen at random, and kept in variable 7**
  (December 2026), not with the clues: the program picks it from its
  random numbers at 0x401531, unless `Scooby.ini` names one, as the
  save's variables showed
  ([formats/sav.md](formats/sav.md#the-variables)).
- **A speaker plays part 6 while their line plays** (December 2026):
  the step that starts a line asks for that part, at 0x440575
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).
- **Scooby starts a line at cue 1 in his animation** (December 2026):
  at the souvenir stall his idle lines started 0.34 and 0.08 seconds
  after the tick, Daphne's on it
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).
- **The idle timer's fidgets and lines** (December 2026): two minutes
  at the souvenir stall had lines on the fifth, tenth and fifteenth
  ticks, the stall's own first, the timer going on through them, and
  Velma's parts 3 and 4 in turn
  ([systems/scripts.md](systems/scripts.md#playing-a-scene)).
- **How a sequence's wait ends** (December 2026): each line and part
  is done with when its character calls back, a part at its cue 0 or 2,
  a line at its sound's end, and every part a sequence asks for has one;
  Reluva had taken a part at a frame that waits as ended
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).
- **The steps after a film or a whole-screen animation wait for it**
  (December 2026), each by a flag the runner checks (0x440f3b,
  0x4406f7); Reluva had run on past the animation
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).
- **A speaker stands again when their line ends** (December 2026), at
  the sound's end, and a line always plays part 6, whatever the speaker
  was playing (0x441b00, 0x441728)
  ([systems/scripts.md](systems/scripts.md#lips)).
- **Scooby always waits for his cue** (December 2026): none of his
  parts waits on a frame, so he always comes back to standing; the way
  out Reluva had added is gone
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).
- **The level decides how many clues point to the culprit** (December
  2026): four at *Spooky*, three above it, the rest drawn from the
  other suspects', at 0x401700 and 0x40171e
  ([systems/scripts.md](systems/scripts.md#clues-and-the-finale)).
- **Who is busy, to the idle timer** (December 2026): Scooby while
  something waits in his queue, the others while their animation's
  thread runs; Reluva had taken anyone not standing as busy
  ([systems/scripts.md](systems/scripts.md#playing-a-scene)).
- **Who fidgets, and with which part** (December 2026): the game's
  idle timer picks a character at random, and each plays their own
  parts 3, 4 and 5 in turn (0x42ff30, 0x42f190); Reluva had picked the
  part at random too
  ([systems/scripts.md](systems/scripts.md#playing-a-scene)).
- **The gang fidget one at a time, five seconds apart, and not while a
  sequence runs** (December 2026). A recording of the original at
  *Spookier* showed both
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).
- **The prize machine's place 2 holds the sand statue or the
  sandburger** (December 2026): a recording showed each, in one game,
  and the code chooses one at random each time the machine is set up
  ([systems/scripts.md](systems/scripts.md#the-prize-machine-and-the-bottle-game)).
- **Every sound is 22,050 samples a second** (December 2026). The
  sounds' flags give each sound's rate by a code, read at `0x41dc80`
  and turned into 11,025, 22,050 or 44,100 at `0x41dd00`, and every
  sound's code is 1
  ([formats/mma.md](formats/mma.md#the-flags)).
- **The pictures' first byte, and their flags 4 and 8, change nothing
  in how they're drawn** (December 2026). The game never reads the
  first byte, and flags 4 and 8 say how a picture is clicked on, not
  drawn, as the program's reader and click test show
  ([formats/mmp.md](formats/mmp.md#the-first-byte)).
- **Play on the Sign In screen didn't need `Mummy_01.MMF`'s films**
  (December 2026). That had been the guess for why Play does nothing;
  with the CD's own file it still did nothing. The reason was its save
  folder, which it asks `SHFOLDER.DLL` for, as the program's code and a
  run with it stood in for showed
  ([systems/running.md](systems/running.md#playing-it)).
- **The CD's volume name is `JINX`** (December 2026). The program
  compares each drive's label with its string 475, `JINX`, to find its
  CD, as a run of it showed
  ([systems/running.md](systems/running.md#finding-the-cd-and-the-files)).
