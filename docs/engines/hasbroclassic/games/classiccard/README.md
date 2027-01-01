# Parker Brothers Classic Card Games

Nine card games against the computer or other people: Gin Rummy, Free
Parking, Spades, Rack-O, Hearts, Rook, Cribbage, Mille Bornes and
Solitaire. It was made by Random Games Inc. and published by Hasbro
Interactive in 1999. Game id `classiccard`, on the
[Hasbro Classic Games engine](../../README.md). Its code is in
`src/engines/hasbroclassic/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English, Windows CD (`ClassicCard.exe` linked 9 March 1999) | `ClassicCard.exe` and `Menu/ClassicCard.mnu`, by hash and size ([systems/game-files.md](systems/game-files.md#telling-a-release-apart)) | Imported and played |
| Any other | The names of the same two files | Shown as "(unknown release)"; none has been seen |

## Where it stands

Reluva recognises the game and imports it from its CD, the CD's image or an
install, and plays it by running its own program
([systems/running.md](systems/running.md)). The movies, the menus, the
tutorials, saving, loading and quitting, and *Continue Game* have been
seen to work, and each of the nine games was played to its end, in all its
variations, by tests that click. Two copies play together over a network
([systems/network.md](systems/network.md)). Its speed, pictures and sound
agree with [recordings of the original](research/recordings.md). No person
has played one through or listened to the sound, and no two computers have
been tried. Over a network Free Parking's scores can come apart. The plan is in [PLAN.md](PLAN.md).

## Using it

- **From the CD:** *Import Game...*, and choose the CD, a copy of it, or
  the folder its `.iso` is in. The game and what it plays from the CD are
  copied to one folder, about 330 MB.
- **From an install:** *Add Game...* takes it as it is, without the CD's
  movies and music, and the game's details say so under *Missing Content*.
  To have them, use *Import Game...* on the install, then *Add CD or
  Installed Game...*.
- **From the command line:**
  `reluva-tool import <source> <the game's new folder>`.

What each does is in [systems/game-files.md](systems/game-files.md).

**Playing:** with the mouse; the keyboard types names. Escape skips a
movie. The **?** at the bottom left opens the menu to save, load, change
the volumes and quit.

**Continue Game** goes straight to the newest saved game, and *Saved
Games...* to any other. The program keeps one for each player and game.

**Settings:** *Play Opening Movies*, off, leaves out the two at the start
and Ace's for a new player. With *Manual Pause* on, Pause/Break holds the
game, but not one over a network.

**Several people** play at one computer by *Multiplayer*, then *Hot Seat*:
they take turns with the one mouse. The program doesn't let such a game
be saved.

**Over a network,** each player with a copy of Reluva and of the game:

1. Everyone chooses the same card game, *Multiplayer*, then *TCP/IP*.
2. One leaves *Host* chosen and goes forward.
3. The others choose the host's game under *Current Games*, and go
   forward. If it isn't there, *Refresh* looks again.
4. When all are there, the host goes forward. Computers play the seats
   left over.

A host on another network isn't listed until its address is typed in *IP
Address*, as four numbers, and **Enter** pressed. The host's router has to
pass UDP port 47624 on to the host's computer. What's typed during a game
is chat. Such a game can't be saved.

**What its files hold** is shown by `reluva-viewer <the game's folder>`:
its menus, pictures, fonts, sounds, movies and texts. Tab goes to the next
page.

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [PLAN.md](PLAN.md) | The phases of the work, and the decisions taken |
| [systems/game-files.md](systems/game-files.md) | Where its files are, on the CD and in an install; recognising and importing it |
| [systems/running.md](systems/running.md) | Its program in the emulator: its loop and clock, the movies, what it writes, quitting, *Continue Game* |
| [systems/network.md](systems/network.md) | Playing over a network: its screens, its messages, how two copies meet |
| [systems/scores.md](systems/scores.md) | When each game is over, and what the high scores count |
| [formats/obj.md](formats/obj.md) | The pictures (`.obj`, `.spr`) |
| [formats/col.md](formats/col.md) | The palette (`Classic.col`) |
| [formats/fnt.md](formats/fnt.md) | The fonts (`.fnt`) |
| [formats/eng.md](formats/eng.md) | The texts (`.eng`), the characters' voices and the credits |
| [formats/ds.md](formats/ds.md) | The sound effects (`classic.ds`) |
| [formats/mnu.md](formats/mnu.md) | The menus (`ClassicCard.mnu` and its `.inc` files) |
| [formats/sav.md](formats/sav.md) | The saved games (`Tom.rmy`), as far as *Continue Game* needs |
| [formats/dat.md](formats/dat.md) | The players (`Player_Card9.dat`) |
| [research/](research/README.md) | Working notes: the CD's files, the program, and its trial in the emulator |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Terms

- **Character:** the picture and voice a player takes, one of ten: Garbonzo,
  Loddy Doe, Jeckyl and Clyde, Guy Spy, Mary Lynd, Suzie Little, Gunney, El
  Rosso, Cleatus and the King of Clubs.
- **Variation:** another set of rules for a game, chosen before playing:
  Rook, Rack-O and Solitaire have them.
- **Hot Seat:** several people playing in turn at one computer.
- **Core:** see the engine's [Terms](../../README.md#terms).
