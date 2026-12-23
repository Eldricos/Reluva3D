# LEGO Loco: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

<!-- Each item: what the original does, what Reluva does, and why, with a
link to the page that has the details. Say whether a setting gives back
the original's way. -->

## By choice

- **The game's folders:** the program sees the copy as drive C:, itself
  as `C:\Exe\Loco.exe`, and reads a copy of `LEGO.INI` from the save
  folder whose folders are C:'s, where the original's name the folder it
  was installed in. The player's own settings in it are kept
  ([systems/running.md](systems/running.md)).
- **Network play** goes between copies of Reluva, over UDP with a
  protocol of Reluva's own, under the game's DirectPlay calls. With the
  engine's "Find Games of the Original on Windows" setting (off unless
  set), Reluva speaks DirectPlay's own published protocol instead, so
  that it and the original can find and join each other's games; a game
  holds copies of one kind or the other, not both. If the host leaves
  such a game, another takes over where the game allows it, as
  DirectPlay's protocol says. That has worked between copies of Reluva,
  but not yet against Windows: tried with the original on one computer
  and Reluva on another, neither found the other's game (December
  2026), and why isn't known yet. IPX is offered as
  the original offers it, and is the same network as TCP/IP. A
  meeting server (the `meeting_server` setting) and the router's port
  being opened while hosting are Reluva's
  ([common/x86/dplay4.md](../../common/x86/dplay4.md),
  [systems/running.md](systems/running.md#network-play)).
- **The screen's size:** the game fills the desktop at whatever size it
  is. Reluva gives it 1024 by 768, as a recording of the original was
  played, where a board (64 by 48 squares) fits without scrolling; the
  engine's "Screen size" setting gives 800 by 600 instead, the boards
  then scrolled, or 1280 by 1024, a board of 80 by 64 squares with the
  layouts in its middle, as recordings of the original show it
  ([systems/running.md](systems/running.md#in-reluva)). Other sizes the
  original's players had aren't offered.
- **The text's font:** the game's text asks for Arial (bubbles bold with
  a cell of 16, the name box bold of 12, `0x446113`). Arial isn't
  Reluva's to ship: the player's own is used where it's installed (the
  engine's "Text font" setting, "Arial if installed"); otherwise, or set
  to "Liberation Sans", Reluva's built-in Liberation Sans, as wide as
  Arial, at sizes matched to a recording of the original so its lines
  break as there, its letters' shapes a little different
  ([common/x86/gdi.md](../../common/x86/gdi.md)).
- **Windows' colours:** where the game shows Windows' own (the name box's
  selection, the windowed mode's frame, the desktop around it), Reluva
  gives Windows 98's standard scheme, of the game's time; the recording
  of the original was made on Windows XP, whose selection is a brighter
  blue. The engine's "Windows colours" setting gives XP's instead.
- **Windows' arrow:** where the game shows Windows' standard arrow
  rather than its own hand (over the scroll bars and frame, and after
  saving where its hand is off), Reluva shows an arrow of its own
  drawing, as Windows' picture isn't Reluva's to have
  ([common/graphics/cursors.md](../../common/graphics/cursors.md)). The
  busy pointer is the game's own file, as the original shows it.
- **Windows' Open and Save dialogs:** where the game shows them (a
  postcard's attachment, "Select Attachment", all files, as a recording
  of the original shows), Reluva shows the system's own,
  and the folder of the file picked is the game's drive X:; Windows
  98's dialogs aren't Reluva's to draw
  ([common/x86/windows.md](../../common/x86/windows.md)).
- **Web pages:** where the game opens one in the player's browser
  (`ShellExecuteA`, `0x43ca68`), Reluva asks the player first.
- **Pausing:** the original goes on in the background when another
  window is in front; Reluva holds it while its window is out of focus,
  and on Pause/Break, as it does every game: its thread, and with it
  its clock, timers and movies, stop, and go on where they were. Not in
  a network game, which the other players' copies go on with. The
  computer's date, which the game's hours of work and openings go by,
  isn't held, as it isn't when the game is closed and started again; a
  button held when the focus goes is let go where the pointer was
  ([systems/running.md](systems/running.md#in-reluva)). The launcher's
  "Pause on focus loss" turns the first off.
- **The default player's name:** the original names a new player by
  Windows' user name (`GetUserNameA`; `User` in the recording), so on
  the player's own computer it's their login; Reluva's is always
  `Player`, keeping the computer's user name out of the game and the
  network games it's shown in. A name of the player's own can be set as
  `LEGO.INI`'s `[USER]` `Name` in the save folder.

## Bugs fixed

<!-- The original's own bugs that Reluva doesn't reproduce. -->
None yet.

## Not yet as the original

<!-- Known gaps: behaviour not done yet, or done differently for now. -->
- **The window:** the original runs on the desktop, in windows filling
  it; Reluva shows its desktop as the game's window, with nothing of
  Windows around it ([systems/running.md](systems/running.md)).
- **The windowed mode:** the original frames its window inside Windows'
  desktop, at 700 by 500; in Reluva its switch (the W key, the Toybox's
  button) puts Reluva's own window between the whole screen and a
  window instead, the game filling it either way, so the game's frame
  isn't shown ([systems/running.md](systems/running.md)).

## Additions outside the game

- The data viewer, in `reluva-viewer` only
  ([systems/data-viewer.md](systems/data-viewer.md)).
- `reluva-tool legoloco` commands for studying the game's files
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
