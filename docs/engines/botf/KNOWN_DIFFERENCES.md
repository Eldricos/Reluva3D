# Star Trek: Birth of the Federation: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **No CD check, no SafeDisc.** The original won't start without its CD
  and the SafeDisc driver; Reluva reads the game's files from its folder,
  and from the CD's files wherever they are
  ([systems/game-files.md](systems/game-files.md)).

- **Esc on the main menu leaves the game,** as Quit Game does, or,
  with a game in progress, goes back to it as Continue does.
- **Escape on the galaxy and system screens goes back to the main menu,**
  as the game menu's main menu button does (a right click opens the game
  menu), and closes the game menu when it's open.

- **Saves and `Stbof.ini` are written to Reluva's folder for the game,**
  not the install, where the game keeps them: `gameN.sav` from Save Game,
  and `Stbof.ini` with the options and the last game's setup, its first
  copy the install's. So Backup and Restore takes them. Each is read
  from there first, then from the install, so the install's saves still
  show; the original doesn't see what Reluva saved until it's copied in.

## Bugs fixed

None yet.

## Not yet as the original

- **On the main menu,** Retire can't be used, and Save Game only once a
  game has been loaded: a game can't be started yet.
- **A selected task force's** Cloak, Redeploy and Orders buttons do
  nothing yet.
- **The game menu** leads only to the galaxy and system screens and the
  main menu: its research, diplomacy and intelligence buttons close it, as
  those screens aren't there yet.
- **The system screen** shows its five tabs; Build adds the Build List's
  or Shipbuilding's chosen row to the queue and a click on a queued item
  takes it off, both guesses at the game's controls, and an upgrade can't
  be queued yet. The Production tab's arrows, the Energy tab's buildings,
  Buy and Systems do nothing yet. The Energy tab puts the buildings outside the defense
  category under Special, a guess; an armed ship's weapons read "Beam
  Weapons" and "Torpedoes" with their count and damage, Reluva's own
  wording; the lists' scroll bar shows past ten rows, a guess. Its credits
  after the first turn are the save's figure, which is less than the
  game's (Xerxes' 3 for its 7), and an item of more than one shows its
  count before its name ("2 Mark I Fabricator"), a guess; the build mode
  is always "MANUAL"
  ([systems/system-screen.md](systems/system-screen.md#production)).
- **A loaded game is only shown:** Load Game's Accept and Continue open
  the galaxy screen with the save's map, zoomed out or in, the empire's
  panel and the selected sector's strip (a click on the map selects
  another), but its other buttons and playing the turn are still to
  come; the Ferengi's and Cardassians' claims aren't drawn on the map. A
  new game's first turn shows "2 Events" where the game, before it's
  saved, shows "No Events"; on a turn a ship was built or a colony
  founded, the count can be too high
  ([systems/galaxy-screen.md](systems/galaxy-screen.md#the-empires-panel)).
  The strip
  leaves out a system's growth rate and orbitals, and the people's word
  for races other than the Federation's
  ([systems/galaxy-screen.md](systems/galaxy-screen.md#the-strip)).
- **No multiplayer:** Multiplayer Setup is there, but its Connect does
  nothing: Reluva can't play over a network, modem or serial cable yet,
  nor with the original game.
- **The Hall of Fame starts empty.** The game's list after a fresh install
  holds ten games ("Yobo the Tyrant" ...), which aren't in any of its files
  but its encrypted executable, so Reluva doesn't have them. Its own list
  will fill as games are won, once it can play them
  ([systems/screens.md](systems/screens.md)).
- **Nothing is saved:** Save Game's screen is there, but as in the game
  it needs a game in progress, which there can't be yet, and nothing
  would be written.
- **Accepting an empire comes back to the main menu:** there's no game to
  start yet ([systems/screens.md](systems/screens.md)).
- **The menu's sounds** are the ones a recording shows, but where the
  game has the same sound in several entries Reluva plays the first, the
  voice volume picks among only the three lines heard, and the video
  volume's sample is scaled by the effects volume too
  ([systems/sound.md](systems/sound.md)).
- **`Stbof.ini` is edited, not rewritten:** Reluva sets the options' and
  the last setup's keys in it as the game does, but leaves the rest of the
  file as it is, where the game writes all of it out in its own order
  ([systems/game-files.md](systems/game-files.md)). The volumes set the
  music, speech, effects and the opening movie; there are no tool tips
  yet to set.

## Additions outside the game

- **The data viewer** (`reluva-viewer`): the pictures, fonts, sounds, text
  and data tables, and window layouts ([README.md](README.md#using-it)).
- **`reluva-tool botf` commands:** `alt-list` and `snd-list` list and
  extract the two archives ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
