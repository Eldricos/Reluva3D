# Streets of SimCity: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

<!-- Each item: what the original does, what Reluva does, and why, with a
link to the page that has the details. Say whether a setting gives back
the original's way. -->

## By choice

<!-- Deliberate: conveniences, and what the original can't do on today's
systems (a CD check, a mode the hardware no longer has). -->
- **Reluva's own file dialog:** where the game opens Windows' Open
  dialog (Player's Choice's city), Reluva shows a list of the same
  files over the game, in the green of its menus; it has no folders to
  go through, nor types of file to choose
  ([systems/playing.md](systems/playing.md#in-reluva)).
- **The help over the game, which waits:** F1 opens the game's help in
  Windows' viewer, in a window of its own, which in full screen leaves
  the game for the desktop. Reluva shows the same help in its own
  viewer over the game, in its own fonts, and the game stands still
  until it's closed, a drive's clock too
  ([systems/driving.md](systems/driving.md#the-help)).
- **Remapped controls:** *Game Controls* binds the game's keyboard
  commands to other keys, the mouse's buttons and wheel, and a
  controller's buttons, sticks and triggers. The game's Controls page
  holds keys and joystick inputs, so in a drive Reluva sends the game's
  own key for a command while its input is held: a stick or trigger
  past half way, a wheel's turn for one frame. A controller input bound
  so doesn't reach the game's joystick. The menus and the settings
  panel get the keys as they are. Sync with `input.cfg` takes the
  page's keyboard keys only ([formats/input-cfg.md](formats/input-cfg.md#in-reluva)).
  Tested by `sparkal.unit.controls` and the game-data `controls` step;
  the remapping in a drive isn't yet tried by hand.

## Bugs fixed

<!-- The original's own bugs that Reluva doesn't reproduce. -->
None yet.

## Not yet as the original

<!-- Known gaps: behaviour not done yet, or done differently for now. -->
- **Its Arial is this computer's:** the game's own Haettenschweiler is
  drawn from its `Hatten.ttf`, but Arial is Windows', so Reluva uses
  this computer's Arial, or Liberation Sans, made to Arial's widths,
  which Linux has where Arial isn't; their letters differ a little in
  shape. With neither, the text is in Reluva's built-in font, wider,
  and runs into what's beside it in places
  ([systems/playing.md](systems/playing.md#the-games-text)).
- **A 3dfx board only when asked for:** with the
  Renderer setting on Software, the default, the game is told there's
  no board, so it draws with its software renderer; on 3dfx it finds a
  Voodoo Graphics and draws its drives with Glide
  ([systems/glide.md](systems/glide.md)). On OpenGL it's run with its
  own `-o2`, and draws its drives with OpenGL
  ([systems/opengl.md](systems/opengl.md)).
- **Glide drawn by the computer, slower:** the Glide stand-in draws
  its frames on the GPU where there's one that can, else on the
  processor: in a drive about 15 a second on a GeForce RTX 2080,
  against 10 on that machine's processor, where the board drew them
  itself. Either way the game waits while a
  frame is drawn
  ([systems/glide.md](systems/glide.md#in-reluva)).
- **OpenGL in software, slower:** the OpenGL stand-in draws on the
  processor, about 13 frames a second in a drive, where a card's driver
  drew them on the card. Its frames are drawn as the OpenGL
  specification takes the game's calls, so without fog, the text on
  black and the dashboard's map screen without its map; how a period
  driver drew them isn't known
  ([systems/opengl.md](systems/opengl.md#what-the-games-calls-draw)).
- **No Ctrl-F9:** 3dfx's driver's hot key out of a 3dfx mode that
  seems frozen, which the readme gives, does nothing; Esc's panel
  leaves Glide as on the board
  ([systems/glide.md](systems/glide.md#ctrl-f9)).
- **Network play between copies of Reluva only, over TCP/IP:** the
  game's DirectPlay goes through Reluva's stand-in, whose protocol is
  its own, so a copy on Windows can't join; there's no IPX, modem or
  serial connection, and the host's address, where Windows asked for
  it in a box, is the *Join Address* setting (`joinaddress`)
  ([systems/network.md](systems/network.md#in-reluva)).
- **The network thread's turns:** it runs below normal priority and
  never waits; Reluva lets it run once it has waited 20 ms, which is a
  guess at Windows' scheduler
  ([systems/network.md](systems/network.md#the-network-thread)).
- **Palettes realized entry for entry:** a palette realized on the
  8-bit screen becomes the screen's colours as they are; Windows would
  keep its twenty colours at the ends, which the game's palettes leave
  alone anyway *(inferred)*
  ([systems/hosting.md](systems/hosting.md#the-intro-movie)).

## Additions outside the game

<!-- What Reluva adds around the game: viewers, tools, settings. -->
- **The data viewer** (`reluva-viewer`), showing the game's files: so
  far its cities ([formats/sc2.md](formats/sc2.md#in-reluva)) and its
  models ([formats/max.md](formats/max.md#in-reluva)) and pictures
  ([formats/textures.md](formats/textures.md#in-reluva)) and fonts
  ([formats/fonts.md](formats/fonts.md#in-reluva)), SCURK's tiles
  ([formats/tiles.md](formats/tiles.md#in-reluva)), and the scenarios
  and cars ([formats/miff.md](formats/miff.md#in-reluva)).
- **The host tool's input** (`reluva-tool sparkal host -input`), to
  take the game through its menus by script
  ([systems/playing.md](systems/playing.md#in-reluva)).
- **Importing** from the CD into one folder, so the game is to run
  without it ([systems/game-files.md](systems/game-files.md#importing-it)).
