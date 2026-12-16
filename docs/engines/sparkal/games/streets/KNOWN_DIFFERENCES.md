# Streets of SimCity: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

<!-- Each item: what the original does, what Reluva does, and why, with a
link to the page that has the details. Say whether a setting gives back
the original's way. -->

## By choice

<!-- Deliberate: conveniences, and what the original can't do on today's
systems (a CD check, a mode the hardware no longer has). -->
None yet.

## Bugs fixed

<!-- The original's own bugs that Reluva doesn't reproduce. -->
None yet.

## Not yet as the original

<!-- Known gaps: behaviour not done yet, or done differently for now. -->
- **The game runs only in a tool:** `reluva-tool sparkal host` runs its
  program to the main menu, but it gets no input and isn't shown in
  Reluva's window, and nothing past the menu has been tried
  ([systems/hosting.md](systems/hosting.md)).
- **Its text is in Reluva's own font:** the game adds `Hatten.ttf` and
  writes its menus in it; Reluva draws GDI's text in its built-in bitmap
  font, scaled, as it has no TrueType renderer for GDI
  ([common/x86/windows.md](../../../../common/x86/windows.md#what-reluva-supports)).
- **No 3dfx board, nor OpenGL:** the game is told there's no board, so
  it draws with its software renderer; its Glide and OpenGL renderers
  aren't run ([systems/hosting.md](systems/hosting.md#in-reluva)).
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
- **Importing** from the CD into one folder, so the game is to run
  without it ([systems/game-files.md](systems/game-files.md#importing-it)).
