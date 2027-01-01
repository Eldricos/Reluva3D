# Parker Brothers Classic Card Games: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** an image of the English CD, and an install made
  from it by the game's own installer
  ([research/files.md](research/files.md)).
- **The executable:** `ClassicCard.exe`, its headers, its import table,
  its strings and its disassembly
  ([research/program.md](research/program.md)).
- **The program running** in Reluva's x86 emulator, in a throwaway host
  ([research/trial.md](research/trial.md)). The original on Windows was
  only seen in recordings.
- **Recordings** of the original, a player's videos of each of the nine
  games ([research/recordings.md](research/recordings.md)).
- **Published:** the
  [ESRB's rating](https://www.esrb.org/ratings/3962/parker-brothers-classic-card-games/)
  (title, platform, Everyone) and Wikipedia's
  [list of Hasbro Interactive's games](https://en.wikipedia.org/wiki/List_of_Hasbro_Interactive_video_games)
  (the board games' title, year and developer). No write-up of the game's
  own file formats was found, and no other project's code was read.

## Methods

- **File layouts** were worked out by comparing the files with one another
  in short scripts: a field is taken as known once it agrees with every
  file. The engine's reader of each takes every file to its end.
- **Pictures and the palette** were checked against the program itself:
  drawn from the files at the places stored in them, and compared pixel
  by pixel with what it showed in the trial.
- **The program's own code** was read with `objdump`, from the strings a
  part uses to the function that uses them. Addresses in these pages are
  in the `ClassicCard.exe` whose MD5 is in
  [research/README.md](research/README.md).
- **What the program needs of Windows** came from its import table, and
  from running it until a call was missing.
- **The saved games and the players** were read from the program's own
  code for writing them, then checked on files it wrote. When a game may
  be loaded over was found from each game's own functions, and by
  watching their values as it dealt.

## The tools

`reluva-tool help hasbroclassic` lists the engine's commands
(`src/engines/hasbroclassic/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool hasbroclassic files <game folder>` | Lists the game folder's files, with their sizes |
| `reluva-tool hasbroclassic verify <game folder>` | Checks the game's files as Verify Game Files does, and says what of its CD's isn't there |
| `reluva-tool hasbroclassic pictures <game folder>` | Unpacks every picture of every file, with each file's checksum; with a file, a number and a `.png`, saves one |
| `reluva-tool hasbroclassic menus <game folder>` | Lists every menu and part, with their pictures and texts |
| `reluva-tool hasbroclassic sounds <game folder>` | Unpacks every sound, and lists each character's voices; with a name and a `.wav`, saves one |
| `reluva-tool hasbroclassic movies <game folder>` | Lists the CD's movies, with their size and length |
| `reluva-tool hasbroclassic page <game folder> <page> <out.png>` | Draws a page of the data viewer after the keys given |
| `reluva-tool hasbroclassic play <game folder> -save <folder>` | Plays the game with no window, with clicks, keys and pictures at the times given |

## Working files not included

- **The disassembly:** `objdump -d -M intel ClassicCard.exe` makes it
  again.
- **The cabinets' files:** `reluva-tool import` gets them from the CD's
  `Card/data1.cab` and `Shared/data1.cab`, whose layout is in
  [installshield.md](../../../../common/installshield.md#installshield-5).
- **The scripts and the trial's host** were one-off and aren't kept. The
  engine's own readers and tools take their place as they're written, new.
