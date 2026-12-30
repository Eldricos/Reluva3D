# Battleship: Surface Thunder: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

- 1.0 has no saving in Classic: the program registers no action for
  `classic.kef`'s "Save Classic Game" (F6), and F6 does nothing on the
  board. Nor in Arcade: its saved games' list is reached only by a
  choice the pause menu never gives. A later patch's notes would
  settle whether one was meant
  ([game-files.md](systems/game-files.md#what-it-writes-and-the-registry)).

## Seen running, not traced in the code

None yet.

## Inferred

- `classic.kef` and `ultimate.kef` are the keys of Classic and Arcade,
  read by the game: by their text, the controls' names and keys
  ([game-files.md](systems/game-files.md#the-cd-and-the-install)).

- `ultimate.kef`'s `JOY1_BUTTONn` is the joystick's button n - 1 as
  DirectInput counts them, so a gamepad's A is `JOY1_BUTTON1`: by the
  names alone. Pressing each button in a mission, or the code that
  reads the key files, would settle it
  ([running.md](systems/running.md#in-reluva)).
- An officer's `.buc` file's chunks other than the name (0x81) and
  the high score (0x86): what they hold is unknown, from a new
  officer's file and the same officer's after the first mission. The
  code that writes them would settle it
  ([running.md](systems/running.md#how-far-it-gets)).
- The officer's file's 0x82 chunks as a record for each mission
  reached, its number then 7 for won and 3 for open: by the files after
  the first and second missions won (0 and 7, 1 and 3; then 0 and 7, 1
  and 7, 2 and 3). The code that writes them would settle it
  ([running.md](systems/running.md#how-far-it-gets)).

- Arcade's first mission's objects
  ([running.md](systems/running.md#arcades-first-mission)): which is
  the transport, the prison, the guns, a raft, a port and a gate, by
  where they are and what happened to them as the ship sailed and
  fired; the HUD's ring as rafts aboard and its flag as rafts
  delivered, by their counts going up as those were; a raft delivered
  by passing a port within about 6, by where the ship was when the
  flag's count rose. The code that reads the objects' kinds would
  settle them.
- Arcade's second mission's objects
  ([running.md](systems/running.md#arcades-second-mission)): the flame
  turret, the guns, the barrels and their fires, the mines and the
  boats, by their names in memory where they have them, where they are
  and what happened near them; the fires as the mission file's
  "floaty napalm", by their life and spread. The code that runs each
  kind would settle them.
- Arcade's seventh mission
  ([running.md](systems/running.md#arcades-seventh-mission)): where a
  gate tower must lie for shells to hit it, from which positions held
  cost it health; the enemy sub unharmed by shells while under, by
  shells falling by it with its health unchanged; the sub's loss
  counted as a ship's and its kind-10 power-up as invincibility, by the
  count under the score and the health unchanged under fire; the
  invincibility crate's 310 frames as 100 at 10 a second; the basin's
  crates shown by the exit gate's script, by the ship taking one once the
  carriers had sunk. The code that moves a shell, runs the sub and the
  power-ups, and reads `SHOWGRP` would settle them.
- Arcade's eighth mission
  ([running.md](systems/running.md#arcades-eighth-mission)): which
  fall opens which gate, by when each was seen open; the shell's hit
  test, read in the code but its 7.2 to 7.6 off the side seen in play;
  the armour crate's 40000 as `ArmorPower`, by the health after it;
  hidden mines as harmless and fires put out by crates, by the health
  near them; the ranging turrets firing together, by their shells. The
  gate scripts and the code that runs the crates and the turrets would
  settle them.
- Arcade's ninth mission
  ([running.md](systems/running.md#arcades-ninth-mission)): what opens
  each gate, by when it was seen open and by the ids in its script;
  the `Gate2`'s box across its gap, by its heading and where the ship
  stuck; an armour crate lifting the most and not the health, by the
  health after it and after a health crate; the ship come back taking
  no Up until its keys were let go, by the runs where it did and
  didn't; the shelter by the gate, by its health held there. The code
  that moves a gate, runs the crates and brings the ship back would
  settle them.
- Network play ([running.md](systems/running.md#network-play)): a
  slot state of 3 in the session's `dwUser2` as a taken slot, by its
  change when a player joined. The code that writes it (the host's
  side of 0x417e30) would settle it. That a shot's hit is decided by the
  copy that fires and sent in its message (type 0x34), by eight shots
  whose 1 or 2 matched the fleet; the code that builds the message,
  before the send at 0x436503, would settle it.
- Missions past the twentieth
  ([running.md](systems/running.md#missions-past-the-twentieth)):
  `MSN DONE` as whether the officer has played a mission and `MSN GOOD`
  as whether they won it, by their names and mission select offering
  one more after each win; the ten maps as designers' tests, by their
  names, placeholder objectives and missing settings; the first three
  as drafts of one mission, by their scripts' names (guessed). The
  code of the two commands would settle the first.
- Arcade's twentieth mission
  ([running.md](systems/running.md#arcades-twentieth-mission)): the
  five far targets as what `ANYMSN` waits on, by the mark they alone
  have and the win coming when the last fell; each gate opened by the
  tower beside it, by which gates opened after which towers fell; the
  teleporters' scripts setting and reading a flag between pad and
  landing, by their commands' names and the ship moved; the broadsides
  leaving 20 degrees ahead of square, by the shells' velocity; a turbo
  holding the throttle, by its value through Down. The code of the
  scripts' commands and of the crates would settle them.
- Arcade's nineteenth mission
  ([running.md](systems/running.md#arcades-nineteenth-mission)): the
  whirlpool by the transports' Dalthazar as the first exit, by its
  script's name and the objective; the gate tower and the rocket as
  the ids the two gates' scripts name, by their groups and by each gate
  opening when its object fell; 0x8000000 as a gate's open flag, as in
  the eighteenth; the wait for every key to be let go at the mission's
  end, by the loop's code and the runs that stopped there. The code of
  the gates' scripts and of the end of a mission would settle them.
- Arcade's eighteenth mission
  ([running.md](systems/running.md#arcades-eighteenth-mission)): a
  ship come back not hurt for about 300 frames, and taking no
  invincibility crate meanwhile, by its health and the crate left;
  the invincibility lasting about 320 frames and the turbo about 310,
  by when the losses and the speed came back; 0x8000000 as the open
  flag of `Gate1` and `Dalthazar`, by the ship passing once it was set;
  0x100000 as a destroyer having found the ship, by its stopping and
  firing then; the life rafts as what the prison holds, by where and
  when they came up. The code that runs the crates, the gates and the
  destroyers would settle them.
- Arcade's seventeenth mission
  ([running.md](systems/running.md#arcades-seventeenth-mission)):
  `ANYMSN` as finding whether any object marked 0x4 at +0xd4 is left,
  by the gates opening as the last such radar fell; the dock as what
  cost the ship 6400 passing south of it, by nothing else near; the
  mines along the gates doing nothing once the ship was through, by
  its health. The code that runs `ANYMSN`, a dock's guns and the
  mines would settle them.
- Arcade's sixteenth mission
  ([running.md](systems/running.md#arcades-sixteenth-mission)): the
  `ComboTurret`s firing from 20 off, by when each one's flames came;
  the stop being the draw list run over, by the list's count and
  entry address overwritten in the frame before the fault, and two
  turrets' flames as what fills it, by the counts with the camera
  turned to and from them; `Peekaboo1`'s `DAMAGE` steps as shares of
  the base's health, by where it hid; the run that stopped after its
  fourth sinking as a lost game, by its lives at 0. The code that
  runs a turret's flames, the `DAMAGE` command and a lost mission
  would settle them.
- Arcade's fifteenth mission
  ([running.md](systems/running.md#arcades-fifteenth-mission)): the
  lives starting again with each mission, by the fifteenth's three
  after the fourteenth lost them all; the `Destroyer2` as what hit the
  ship from 27 away, by its keeping that far ahead through the hits;
  the destroyers' shells setting the napalm off, by its going off with
  the ship's guns quiet; the whirlpool's pocket reached only through
  its gate, by the ground's map. The code that sets up a mission, aims
  a ship's guns and runs a `napalm` would settle them.
- Arcade's fourteenth mission
  ([running.md](systems/running.md#arcades-fourteenth-mission)): the
  armour crates adding 10000 to the most health, by the health after
  them; the rocket crate taken in the north-east pocket being where
  the rockets came from, by its flags and no other rocket crate
  taken. The code that runs the crates and the power-ups held would
  settle them.
- Arcade's thirteenth mission
  ([running.md](systems/running.md#arcades-thirteenth-mission)): the
  `Destroyer2`s laying the mines, by the type's records and where the
  ship was hit; how long a mine lasts, by a later start meeting none;
  how near a raft and a port take the ship, by those taken and missed.
  The code that lays a mine and times it out would settle them.
- Arcade's twelfth mission
  ([running.md](systems/running.md#arcades-twelfth-mission)): the
  ships left at the start, by the count read after the extra life; the
  1700 taken a shot, by the health's steps; the 3000 lost coming back
  from a sub, by two runs; the dolphins' speed, by how they kept up at
  two throttles; the torpedoes passing the towers, by one tower and
  one sub's place. The code that brings the ship back, moves a
  dolphin and lands a torpedo would settle them.
- Arcade's eleventh mission
  ([running.md](systems/running.md#arcades-eleventh-mission)): how near
  the ship has to pass a raft to take it, by the rafts taken and left;
  what the turbo crate does to the throttle, by the throttle read
  after it; the port's distance measured from a point ahead of the
  ship, read in the code but its length for the kind not read. The code
  that takes a raft and runs the crates would settle them.
- Arcade's tenth mission
  ([running.md](systems/running.md#arcades-tenth-mission)): the gates
  shut by an enemy ship or met at a switch, by the radii read at +0xe4
  and +0xe8 and where the ship stopped; the sub passed over by the
  gate's search, by the sub going through; where the battleship comes
  back when the sub's air runs out, by the places it came back; a crate
  taken only once the ship moves, by when it was taken. The code that
  brings the ship back and takes the crates would settle them.
- Arcade's sixth mission
  ([running.md](systems/running.md#arcades-sixth-mission)): the bar
  under the health as the sub's air and +0x1cc as its value, by its
  falling 3 a second to the battleship's return; only one power-up of
  a kind held at once, by the crate the battleship passed and left
  while it held one; the sub passing the mines, by none going off
  under it. The code that runs the sub and picks up crates would
  settle them.
- Arcade's fifth mission
  ([running.md](systems/running.md#arcades-fifth-mission)): the exit's
  timer as the 90 seconds, by when its gate shut with no input; how
  near a switch the ship must come, from the distances at which one
  flipped and one didn't; the speed crates as 2500 more top speed, by
  the throttle reading 15000. The code that runs `GTLESS`, `ENCOUNTER`
  and the speed power-up would settle them.
- Arcade's fourth mission
  ([running.md](systems/running.md#arcades-fourth-mission)): the
  mines going off only within about 1, by which ones the ship passed
  and which cost it health; the guns' fire radii as the range their
  shells fall at, and a broadside as two large guns and a small, by
  where the radar was hit from and for how much; the cliff tiles, by
  where the ship stopped against them. The code that moves a shell and
  tests a mine would settle them.
- Arcade's third mission's air rockets
  ([running.md](systems/running.md#arcades-third-mission)): that a
  rocket flies straight ahead and hits only what the bow points at, by
  which shots downed a zeppelin and which missed; two hits to down one,
  by the rockets' damage and the zeppelins' health. Where the power-ups'
  rounds left are kept wasn't found: the slots at 0xbf2b28 weren't seen
  changing. The code that fires a power-up would settle both.
- The mission scripts' node layout ([gle.md](formats/gle.md)): which
  of each node's numbers is its argument and which its next nodes, by
  the second mission's gate scripts against what the gates did and
  the two commands' handlers read, so for the other commands by
  likeness. The program's script reader would settle it.
- The scripts' labels ([gle.md](formats/gle.md)): the words after
  the nodes as the labels' nodes and `GOTO n` as going to `LABEL n`,
  by 30 of 34 files matching and every `GOTO` naming a label. The
  program's script loader would settle it.
- What the scripts' commands do ([scripts.md](systems/scripts.md)):
  every command of the four tables read in its code, but only `MAX
  RESCUE`, `GATE OPEN` and `GATE CLOSE` seen doing it. Among them, that
  Captain and Admiral pick their shots by the settings
  `[ClassicCaptainAI]` and `[ClassicAdmiralAI]`, and that the menus'
  scripts never run. Classic played on each level, and a mission's
  commands watched as they run, would settle them.
- One more script run each frame after the objects' as the mission's
  own ([gle.md](formats/gle.md#how-a-script-runs)), by where it is
  run, not by what it holds.
- Arcade's rules of play ([arcade-play.md](systems/arcade-play.md)):
  the results' counts, the crates, the shots, the comebacks and the
  sub read in the code and held against the missions' runs and dumps,
  but the shells' reach beside the ship, the raft's 1.0, the iceberg
  and gate collisions that held a ship come back, and the seventeenth
  mission's mines as a wall worked out, not seen. Runs logging the
  shells, the comebacks and the counters would settle them.

## Guessed

- That 0xbb4340, which doubles or halves `CrateHalfHealth`'s 3000 and
  scales ships' most, is the difficulty
  ([arcade-play.md](systems/arcade-play.md#crates)).
- That the fourth mission's 390 frames of invincibility were two
  crates ([running.md](systems/running.md#what-the-missions-runs-left-answered)).

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
- December 2026: the formats' fields once unknown or guessed, read in
  the program's readers and the code that uses what they read. The
  grids' tiles are a 12-bit kind, a quarter turn and a mirror, not a
  turn of 0 to 7, placed as once inferred, and their floats never read
  ([geo.md](formats/geo.md)); a model's face normal is at +0x18, not
  +0x14, which Reluva's reader had wrong ([npf.md](formats/npf.md));
  a picture's colour word is never read, the files marking a pixel to
  leave out with 0x8000 ([mgp.md](formats/mgp.md)); an archive's words
  at 0x04 and 0x06 must be 1 and 1 ([mgf.md](formats/mgf.md)).
- December 2026: the command table's parameter kinds, once read from
  the descriptions alone, checked in the handlers of commands of each
  kind; kind 6 is a variable's number, not a unit's, as once written.
  The program reads the kinds only for its log
  ([sai.md](formats/sai.md#the-commands)).
- December 2026: how the mission scripts run, read in the program's
  script runner (0x4406b0) and watched: each object's script once a
  frame, from `START` to the next `END`, its flags (`FLAG SET`, 20 to
  a script) kept from frame to frame; the exit script's flags were
  seen set as its steps came due. The first gate's trigger boxes are
  objects in the table with the gates until their scripts' `KILL`
  removes them ([gle.md](formats/gle.md#how-a-script-runs)).
- December 2026: the second mission's exit gate is in its map, where
  it was once thought not to be, with its own script,
  `OverallMissoinReward`, which opens it past 17 rafts delivered: read
  from the objects in memory and the script
  ([gle.md](formats/gle.md)). The `@` once read before the first
  gate's scripts' names is a byte of the number before them; those
  scripts are on two trigger boxes of the gate's group.
- December 2026: the 80 bytes after some scripts' nodes aren't more
  places to start, as once guessed, but their labels' nodes
  ([gle.md](formats/gle.md)).
- December 2026: the game runs from an import's own `Resource\` folder,
  standing as its CD: the hosted 1.0 release plays its intro movies from
  there ([running.md](systems/running.md)).
- December 2026: the officer's file's 0x82 chunks aren't the missions'
  rafts, as once guessed: after the first mission won with six rafts
  the first still held 7, and after the second the second held 7 too
  ([running.md](systems/running.md#how-far-it-gets)).
- December 2026: a ship sunk in Arcade keeps its rafts aboard while it
  has ships left, where the first mission's page had them lost: the
  sinking code (0x4350a0) clears them only with the last ship, and the
  second mission's runs kept them
  ([running.md](systems/running.md#arcades-second-mission)).
- December 2026: the 40000 health after the second mission's last
  rafts was a health crate sailed over, not a reward for rescuing them
  all ([running.md](systems/running.md#arcades-second-mission)).
