# Scooby-Doo! Jinx at the Sphinx

A point-and-click mystery for children, set in Egypt. It was made by
ImageBuilder Software and published by The Learning Company and Warner
Bros. Interactive in 2001, and later in Britain by GSP. Game id `jinx`, on
the [Scooby-Doo engine](../../README.md). Its code is in
`src/engines/scoobydoo/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English, Windows, GSP CD (`Scooby.exe` linked 19 September 2001) | `Scooby.exe` (MD5 `2df7a8e242d525e589abbd2372a80824`, 847,872 bytes) with `Mummy.mms` (`17d996eb0ed078a90ce9ab76357e81b9`, 887,171 bytes) | Recognised, imported and playable |
| Any other | `Scooby.exe` and `Mummy.mms` by name | Shown as "unknown release"; not checked |

The CD keeps the program and a smaller copy of the art, sound and films
in its `Jinx` folder. The installer copies that folder to the disk. The
full-size resources stay in the CD's root
([systems/game-files.md](systems/game-files.md)). The hashes are those of
the first 5,000 bytes, as `reluva --hash` prints them.

## Where it stands

The English release is recognised in a folder it runs from, and
imported from its CD, a copy or an image of it, or an install with the
CD added ([systems/game-files.md](systems/game-files.md)). Its resource
files are read, their checksums checked
([formats/mmfw.md](formats/mmfw.md)), and their pictures, sounds, films
and scripts decoded ([formats/mmp.md](formats/mmp.md),
[formats/mma.md](formats/mma.md), [formats/mmf.md](formats/mmf.md),
[formats/mms.md](formats/mms.md)). The engine runs `Scooby.exe` in the x86 interpreter, shows what it
draws and passes on the mouse and keys
([systems/running.md](systems/running.md)). It plays the three logos'
films and shows the title and the Sign In screen, where a name can be
typed or clicked in; Quit and its *Quit?* screen work. Its sound plays
through the mixer, and has been listened to: the speech, the films, the
music, the games' effects and the Sound screen's volumes
([systems/running.md](systems/running.md#the-sound-listened-to)). Play
makes the player's save and starts a game: the difficulty screen, the
opening film and the first scene, where things can be picked up, and
from there the market, its shops and its fruit stall's catching game. A
game quit and started again comes back as it was left. A Scooby Snack
given to Shaggy takes the gang on to the Sphinx, its rear and the boat
dock, and at the rear Starry Skies' mini computer game gives the first
clue. Snacks won at the fruit stall open the pyramid, where Helmut Pith
gives the second, a chase down a secret passage finds Daphne again,
and Joseph lends a flashlight. Joseph's rug game gives the third, a
pulley puzzle on the boat the fourth, and a map traced in the pyramid
finds the Poinsettia Stone at the dig site, which opens a door in the
Sphinx. The prize machine at the pizzeria gives the scarab's other
half, the bottle game the fifth clue, and inside the Sphinx the whole
scarab opens the hidden chamber; Starry Skies, named at the finale, is
unmasked, and the credits end the game. That game was at *Spooky*;
games at *Spookier* and *Spooktacular* were played to the end too, and
a published recording of the original matched what it showed
([systems/running.md](systems/running.md#compared-with-a-recording)).
A game-files test plays a new game and its load on a fixed clock, so
that a run repeats ([TESTING.md](TESTING.md#the-game-files-test)). Its
saves are read
([formats/sav.md](formats/sav.md)), and its `Scooby.ini` choices given
from the launcher's settings. The game's scripts have been
read far enough to find what each place needs, and its pictures to draw
any place from them and play it, the gang standing and fidgeting, and
its sequences run in it, the gang acting and speaking in turn, their
lines and films' sound written out
([systems/scripts.md](systems/scripts.md#running-a-sequence)). Mods are
read over both its drives, with patches to its program
([systems/content.md](systems/content.md)), and a translation pack's
subtitles are drawn over its spoken lines
([systems/translation.md](systems/translation.md)). The plan is in
[PLAN.md](PLAN.md).

## Using it

Played to the end at each of its three levels, *Spooky*, *Spookier*
and *Spooktacular*. To import it, choose
**Import Game...** and select the CD, a copy of its files, the folder
with its image, or the folder the game was installed to. An install
needs its CD added too, with **Add CD or installed game...**: the game
reads most of its pictures, sounds and films from the CD.

Its settings in the launcher: **Culprit** picks who the mummy turns
out to be in each new mystery, chosen at random by default, as the
game does; developer builds add **Developer: Start At**, to start past
the logos. Both are the game's own `Scooby.ini` choices
([systems/running.md](systems/running.md#scoobyini-and-the-sound-screen)).
The volumes are the game's Sound screen's, kept with each player.
`reluva-tool scoobydoo save-dump <file.sav>` shows a player's save
([formats/sav.md](formats/sav.md)).

A viewer of the game's data opens in `reluva-viewer`, not in the game:
from its list, or as `reluva-viewer <name>` (a game added in the
launcher) or `reluva-viewer <folder>`. **Tab** goes to the next page,
**Esc** leaves it.

- **Scenes**, played from the scripts as
  [systems/scripts.md](systems/scripts.md#playing-a-scene) says, with
  their lines and films heard: **Left/Right** the previous or next
  scene, **Up/Down** the previous or next sequence (**PageUp/PageDown**
  ten at a time), starting at the one named most like the scene,
  **Enter** runs it, **Space** pauses, **R** opens the scene again.
  **A** plays the scene's first arrival, **E** its entrance from each
  of its places in turn, **X** its exit to each, staying, and **F** its
  fright; an exit clicked, or a sequence's step 9, goes on to the
  place's scene, as the game picks it;
  a click clicks what is under the pointer, as the game takes it, using
  the item **I** holds, the next of those the scene's rules name
  ([systems/scripts.md](systems/scripts.md#what-a-click-is-on)).
  **H** starts or ends help mode, as Scrappy's button does, in which a
  click has Scrappy say what it is
  ([systems/scripts.md](systems/scripts.md#help-mode)), and **S** takes
  a Scooby Snack, or puts it back, for a click to give
  ([systems/scripts.md](systems/scripts.md#scooby-snacks)). The
  toolbar is drawn along the bottom, with the items the sequences have
  given, the Snacks and Scrappy, down as a scene starts, and a click on
  it works its buttons: the van, which slides it up or down, Scrappy,
  the Snack box, and a slot, whose item it holds
  ([systems/scripts.md](systems/scripts.md#the-toolbar)). Its poster
  opens the Suspects and Clues board, and its diary the diary, played
  as the game plays them, as is the dig site's large map
  ([systems/screens.md](systems/screens.md)), and the Sphinx's door
  puzzle, from the rear's hieroglyphs with the Poinsettia Stone held,
  the pizzeria's bottle game and prize machine, Starry's mini
  computer, Joseph's rug game, the dock's pulley puzzle and the
  fruit stall
  ([systems/activities.md](systems/activities.md)). Its main menu
  button opens the main menu, which leads to the Sound, Quit, Sign In
  and level screens ([systems/menus.md](systems/menus.md)). Their saves
  are the hosted game's own, in its save folder, so a player signed in
  plays on from where either left off. **Backspace** is the
  game's Escape, as the viewer quits on Escape: it ends help mode,
  closes the diary and the map, and skips the main menu button's wait. The
  pointer is the game's cursor for what is under it, or for the item
  held, and hidden while a sequence plays ([systems/scripts.md](systems/scripts.md#the-cursor)). The
  info line names the scene and the sequence, and what the sequence did
  last.
- **Films**, with their sound: **Left/Right** the previous or next,
  which plays at once, **Home/End** the first or last, **Space** or
  **Enter** plays it again or stops it.
- **Pictures** of `HD.MMP` and the CD's `Mummy.MMP`: **Left/Right** the
  previous or next, **PageUp/PageDown** ten at a time, **Home/End** the
  first or last, **Up/Down** the other file, **Z** zooms, **B** changes
  the background.
- **Sounds** of `HD.MMA` and the CD's `Mummy.MMA`, a line's lips drawn
  under the list as it plays: **Up/Down** the previous or next,
  **PageUp/PageDown** a page at a time, **Space** or **Enter** plays or
  stops, **A** plays each as it's chosen.
- **Scripts**, the entries of `Mummy.mms` with their classes: **Up/Down**
  and **PageUp/PageDown** move, **C** goes to the next entry of another
  class, **Enter** shows the entry's records, references written as the
  entries they name, and goes back.

`reluva-tool scoobydoo page <game folder> <page> <out.png> [key...]`
draws a page after the keys given, without a window; `at590,345`
clicks there, and `move590,345` puts the pointer there, drawn as the
page shows it.

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [formats/](formats/) | The game's own files, a page each: [MMFW resource files](formats/mmfw.md), [pictures](formats/mmp.md), [sounds](formats/mma.md), [films](formats/mmf.md), [scripts](formats/mms.md), [the scripts' classes](formats/mms-classes.md), [EPAC, the sounds' codec](formats/epac.md), [saved games](formats/sav.md) |
| [systems/](systems/) | How the game behaves, a page per part: [the game's files](systems/game-files.md), [running the game's own program](systems/running.md), [the scripts](systems/scripts.md), [the board, the diary and the map](systems/screens.md), [the puzzles and games](systems/activities.md), [the menus](systems/menus.md), [mods](systems/content.md), [translations](systems/translation.md) |
| [research/](research/README.md) | Working notes: [the files on the CD](research/files.md) |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Terms

- **Mummy:** the game's working name, which its program's classes
  (`MummyApplication`) and its files (`Mummy.mms`) keep.
- **MMFW:** the framework the game is built on (see the
  [engine's Terms](../../README.md#terms)).
