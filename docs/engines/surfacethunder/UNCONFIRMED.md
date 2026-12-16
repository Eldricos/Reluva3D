# Battleship: Surface Thunder: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

- 1.0 has no saving in Classic: the program registers no action for
  `classic.kef`'s "Save Classic Game" (F6), and F6 does nothing on the
  board; `SavedGames\*.sav` is among Arcade's strings. Arcade's saving,
  once it runs, or a later patch's notes, would settle it
  ([running.md](systems/running.md#how-far-it-gets)).

## Seen running, not traced in the code

None yet.

## Inferred

- `DisplaySettings.ini`'s renderer type 1 is the game's software
  renderer and 2 Direct3D, `RendererID` the device's place in Direct3D's
  list: the program writes 2 and 1 (the HAL, listed second) when
  DirectDraw gives it `IDirect3D3`, 1 and 0 when it doesn't, and draws
  through DirectDraw alone with type 1, through Direct3D 6 with 2. The
  code that reads them would settle it
  ([running.md](systems/running.md#what-the-program-does-at-start)).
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

- Arcade's first mission's objects
  ([running.md](systems/running.md#arcades-first-mission)): which is
  the transport, the prison, the guns, a raft, a port and a gate, by
  where they are and what happened to them as the ship sailed and
  fired; the HUD's ring as rafts aboard and its flag as rafts
  delivered, by their counts going up as those were; a raft delivered
  by passing a port within about 6, by where the ship was when the
  flag's count rose. The code that reads the objects' kinds would
  settle them.

## Guessed

- The officer's file's 0x82 chunks, added once the first mission is
  won (0 and 7, 1 and 3), as a record each for a mission: the first
  with its seven rafts, the second now open. By their numbers alone;
  the file after the second mission, or the code that writes it,
  would settle it ([running.md](systems/running.md#how-far-it-gets)).

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
- December 2026: the game runs from an import's own `Resource\` folder,
  standing as its CD: the hosted 1.0 release plays its intro movies from
  there ([running.md](systems/running.md)).
