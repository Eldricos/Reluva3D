# Galaxy Angel: testing

## Automated checks

### Unit tests

`tests/engines/ikusa/unit/`, a file per topic, each a suite
`ikusa.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `ikusa.unit.archives` | An archive's ids, its entries plain, compressed and damaged, a movie refused; tables, whole, cut short and with a wrong hash |
| `ikusa.unit.detection` | The engine is there, and takes an empty folder for no game |
| `ikusa.unit.import` | Four made-up CDs, as folders and as images: imported together and one at a time, which are still wanted, both sets of movies, another game's CD and damaged voices refused; missing content; damaged files named |
| `ikusa.unit.pictures` | Each kind of picture's colours, pieces and clear parts, several frames, a shape, and an animation; ones cut short or that don't add up refused |
| `ikusa.unit.scripts` | Every kind of line, text with a backslash for a second byte; and, on a small made-up game, the lists of scenes, movies and battles, and entries' names |

### The basic engine test

`ikusa.engine` (`tests/engines/ikusa/engine.cpp`), without the game's
files, against its record (`data/engine-record.txt`): an empty folder isn't
taken for a game; the emulated PC is a Japanese one; a file of the game's
that the program writes to is changed in the save folder alone; and the
player and the engine say what's wrong without the game's files, or with
made-up ones.

### The game-files test

`tests/engines/ikusa/gamedata.cmake`, against its records in
`data/gamedata/japanese-1.00/`:

```sh
RELUVA_GALAXYANGEL=<the game's folder> RELUVA_GALAXYANGEL_CDS=<a folder of its CDs> \
    ctest --test-dir build -L gamedata -R ikusa
```

| Step | What it checks |
|---|---|
| `release` | The folder is recognised |
| `files` | Every file the game needs, whole, by its MD5 (`reluva-tool ikusa check`) |
| `import` | The game imported from its four CDs, folders or images, with each set of movies, and every file of both checked the same way. It needs 2 GB free in the build's folder |
| `data` | Every entry of the archives read and decoded, and the lists of scenes, movies and battles |
| `viewer` | Each page of the data viewer, a few keys pressed |
| `story` | The game run on a fixed clock from a new save folder: a new game, its prologue and first conversation clicked through to frame 2,400, a picture every 200, the saved game, and what it plays (about half a minute) |
| `sound` | The settings' volumes: voices, effects and music, each at its quietest and loudest, as played |
| `screens` | The settings, the list of saved games, and the way out, which ends the program |

### What the automated checks don't cover

- **The game past its first conversation**, and its movies.
- **Reluva's window:** the tests run the game without one.
- **Whether the sound is right.** As with a screen, a checksum says only that
  it changed. What it was compared with is in
  [sound.md](systems/sound.md#sources-and-checks).
- **Copies of the CDs that aren't images.** The import from folders is
  checked with made-up CDs only.
- **Whether text is right.** Wrong Japanese is easy to miss for someone
  who can't read it. A checksum of a screen says that it changed, not that
  it's right.
- **Whether the data viewer's pictures are the game's.** They were looked
  at, not compared with it, and the viewer's sound hasn't been heard.

## A playthrough by hand

1. Start the game from the launcher. Its title screen comes up in a few
   seconds, with its own pointer.
2. Open 設定 (settings) and つづきから (the saved games), and close each. In the
   settings, each step of BGM, 音声 (voices) and SE (effects) is louder than the
   one before, and a voice or an effect is heard at it; 消音 mutes it.
3. はじめから (a new game): the prologue's pages, then the bridge of a ship and
   a conversation. Click to go on. The text stays inside its boxes, with no
   missing characters or rows of odd symbols. Each page has its voice, over
   music from the second scene on.
4. Click another window while a voice speaks: the picture dims, and the game
   and its sound wait. Click back: the voice goes on from where it was.
5. Close the window: Reluva asks first.
6. Start again and leave by 終了, answering はい.

### The data viewer

`reluva-viewer <game folder>`. Tab goes from page to page, and Esc leaves:

| Page | What it shows |
|---|---|
| Scenes | Every block of the scripts: what it says, shows and leads to, and where on the map it waits |
| Movies, Battles | Each, with the scenes that start it |
| Pictures | Each where it goes on the screen, over a checkerboard where it's clear |
| Animations | Their objects and keys, as text |
| Sounds | Music, voices and effects: Space plays or stops one |
| Scripts, Tables, Models | As text; of a model, its parts |

Up, Down, Page Up, Page Down, Home and End choose; Left and Right go
through a long text.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | Japanese 1.00 | Linux | Imported from images of the four CDs, with each set of movies. The launcher's list, details, icon and Import Game window, by pictures of them, the smaller movies picked with the mouse |
| December 2026 | Japanese 1.00 | Linux | The playthrough above, in Reluva's window with no sound device, but for closing the settings and the saved games |
| January 2027 | Japanese 1.00 | Linux | The title screen and the prologue in Reluva's window, its sound kept in a file and compared with the game's: music, voices, and a pause while one spoke. Nobody has listened to it |
