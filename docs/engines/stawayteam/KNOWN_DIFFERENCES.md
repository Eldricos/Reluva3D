# Star Trek: Away Team: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

<!-- Each item: what the original does, what Reluva does, and why, with a
link to the page that has the details. Say whether a setting gives back
the original's way. -->

## By choice

<!-- Deliberate: conveniences, and what the original can't do on today's
systems (a CD check, a mode the hardware no longer has). -->
- **No CD check.** The original asks for its CD while it runs (*"Please
  insert the original Star Trek Away Team CD now."*,
  [research/file-survey.md](research/file-survey.md#the-install)); Reluva
  plays from the install alone.
- **A developer setting for the first mission.** In a build with
  developer keys, "Developer: First Mission" starts a new game at a later
  mission, to reach its team selection
  ([systems/team-selection.md](systems/team-selection.md#in-reluva)).
- **The camera's and zoom's steps at 30 a second.** The original takes
  one each frame it draws, as fast as the machine draws; Reluva takes 30
  a second, the original's longest step, whatever its frame rate
  ([systems/maps.md](systems/maps.md#in-reluva)).
- **Opening movies as a setting.** The original always plays them;
  Reluva's "Opening Movies" setting can leave them out
  ([systems/startup.md](systems/startup.md)).

## Bugs fixed

<!-- The original's own bugs that Reluva doesn't reproduce. -->
None yet.

## Not yet as the original

<!-- Known gaps: behaviour not done yet, or done differently for now. -->
- **Network games:** Reluva's own protocol between copies of Reluva, not
  the program's DirectPlay, so the original can't be met; there's no IPX;
  the host sends the joined copy the game whole, as what's changed, where
  the program sends its own messages for each change, and the joined
  copy runs its maps between the host's worlds. How the program plays them, and Reluva's, are in
  [systems/network.md](systems/network.md#a-mission-over-the-network).
- **Saved games** are Reluva's own, with the game's written beside each:
  Reluva reads the game's, and a game's save comes back in part; the
  one Reluva writes for the game has no officer's order under way, as
  [systems/menus.md](systems/menus.md#writing-the-originals-saves) says.
- **Keys' names** off Windows: a key that types something is named as
  the player's layout names it, as in the game; the others (Shift, Num
  +, Left) keep Windows' English names, as only Windows names them in
  the player's language. On Windows they're Windows' own, as the game's
  ([systems/menus.md](systems/menus.md#the-keyboard-screen)).
- **Actions set in Game Controls** are Reluva's, read by what a key
  types rather than its place, and a stick there held past half its
  travel; the game's own keys for them do nothing, though its keyboard
  screen still shows them while sync is off
  ([systems/menus.md](systems/menus.md#game-controls)).
- **A character joining the team with its `CBorgAI`** loses it, where
  the program keeps it running. No map of the game's shows it: each
  takes its joiner's `CBorgAI` off first, as Mission 05 does Data's, or
  the joiner has none
  ([systems/maps.md](systems/maps.md#in-reluva)).

## Additions outside the game

<!-- What Reluva adds around the game: viewers, tools, settings. -->
- **The game's options** are kept in `options.ini` where Reluva keeps
  the game's files, not where the game keeps them
  ([systems/menus.md](systems/menus.md#the-settings-window)).
- **Saved games** are kept where Reluva keeps the game's files: its own
  in `Save Games`, and each again in the original's format in `Save
  Game`, not in the game's folder as the original keeps them (`0x640008`).
  The original's saves in the game's folder are still listed to load;
  to play Reluva's in the original, copy its `Save Game` files into the
  game's ([systems/menus.md](systems/menus.md#in-reluva)).
- **A voice-over playing as the game's saved** goes on from where it
  was as Reluva's save is loaded; the original's saves name none
  ([systems/menus.md](systems/menus.md#in-reluva)).
- **The data viewer** (`reluva-viewer`): the game's pictures, sequences,
  models, fonts, sounds and objects, a page each
  ([README.md](README.md#using-it)).
- **`reluva-tool stawayteam` commands** for studying the game's files
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
