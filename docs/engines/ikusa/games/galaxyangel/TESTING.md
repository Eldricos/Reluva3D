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
| `ikusa.unit.movies` | Which files are movies, by name; their start scrambled and restored |
| `ikusa.unit.pictures` | Each kind of picture's colours, pieces and clear parts, several frames, a shape, and an animation; ones cut short or that don't add up refused |
| `ikusa.unit.saves` | A file packed as the game packs its saves, and a saved game: written, read back the same, and refused when damaged or cut short |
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
| `films` | Every movie decoded: its size, and checksums of its pictures and its sound |
| `viewer` | Each page of the data viewer, a few keys pressed |
| `story` | The game run on a fixed clock from a new save folder: a new game, its two movies, its prologue and first conversation clicked through to frame 2,700, a picture every 200, the saved game, and what it plays (about half a minute) |
| `opening` | The publisher's logo and a new game's first movie, whole, then the start of its second, a picture every 400 frames, and their sound |
| `sound` | The settings' volumes: voices, effects and music, each at its quietest and loudest, as played |
| `screens` | The settings, the list of saved games, and the way out, which ends the program |
| `battle` | A new game clicked through its story to the first battle, which the ships win by themselves, and on into the story: a picture every 500 frames, the saved games, and what it plays (about six minutes) |
| `saves` | The game saved from the page between two parts, the settings changed and the saved game loaded; then the game run again, its settings as they were left (half a minute) |
| `orders` | Chapter 5's first battle, with orders: the pilots make their special attacks and go for repairs, till it's won and the story goes on (about three minutes) |
| `endings` | The five pilots' endings and the common one, from after the last battle to the credits and the title screen; then the album that opens (about six minutes) |

### What the automated checks don't cover

- **The whole game in one go.** It takes hours, and its battles are won or lost
  by chance, so it isn't a step; [`run -play`](systems/running.md#in-reluva)
  does it.
- **Every pilot's chapters,** for the same reason: the steps have the endings
  only.
- **The smaller movies in the game.** With them, the steps that run it are
  skipped, and `films` too: their records are of the larger.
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

1. Start the game from the launcher. The publisher's logo plays, with a
   voice or music, then the title screen comes up, with its own pointer.
2. Open 設定 (settings) and つづきから (the saved games), and close each. In the
   settings, each step of BGM, 音声 (voices) and SE (effects) is louder than the
   one before, and a voice or an effect is heard at it; 消音 mutes it.
3. はじめから (a new game): a movie in space, then the opening with its song.
   Each plays to its end, and a click or Esc leaves it. Then the prologue's pages, then the bridge of a ship and
   a conversation. Click to go on. The text stays inside its boxes, with no
   missing characters or rows of odd symbols. Each page has its voice, over
   music from the second scene on.
4. Click another window while a voice speaks, and during a movie: the picture dims, and the game
   and its sound wait. Click back: the voice or movie goes on from where it was.
5. Close the window: Reluva asks first.
6. Go on through the conversation, choosing as you like, to the page with
   ロード, セーブ and 設定. Save, go back to the title screen and load it from
   つづきから. 次に進む, then はい, goes on to the battle.
7. The battle: the ships, their trails and the asteroids are whole and
   textured, and the pilots' portraits and words come and go. Turn and zoom
   the view, pick another ship, give it an enemy to attack, and
   watch that it goes. No order has to be given to win. The story goes on
   after.
8. Start again and leave by 終了, answering はい.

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
| January 2027 | Japanese 1.00 | Linux | The logo and a new game's two movies in Reluva's window, and their sound, which was kept in a file and compared with the files' own: paused and gone on with, and left by a click and by Esc. Nobody has listened to it |
| January 2027 | Japanese 1.00 | Linux | From a new game to the first battle won and the story after it, by `reluva-tool ikusa run`: pictures looked at by eye. No order was given in the battle |
| January 2027 | Japanese 1.00 | Linux | In Reluva's window: a saved game loaded, and the first battle's opening and first half minute, its clock keeping real time |
| January 2027 | Japanese 1.00 | Linux | By `reluva-tool ikusa run -play`, its answers picked by chance, some of its pictures looked at by eye: a whole game, from a new one through Ranpha's chapters to her ending, gone on with from its saves as the tool got better; from its save, Milfeulle's chapters to the end, and the other three's to the last battle; and each ending from after that battle. All 22 battles were won, one of them (922) only with the pilots' mood raised in the saved game |
| January 2027 | Japanese 1.00 | Linux | Each order and most keys in battles, the saved games, settings and album, by commands to `reluva-tool ikusa run` |
