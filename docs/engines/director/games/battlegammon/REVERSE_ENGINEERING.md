# Battlegammon: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- **Other players' code isn't copied.** ScummVM's Director engine and
  ProjectorRays may be read as a last resort, for a fact nothing else
  settles, which its page then marks *published*. Neither was opened for
  what is here.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** the image of the English release's CD, a folder it
  was installed to, and the manual there.
- **`Xtras/Notify.x32`** (229,376 bytes, MD5
  `823cac8ceb357f27b63adbcb19f9fc0a`), disassembled. Addresses in these
  pages are in it, loaded at 0x10000000.
- **`Battlegammon.exe`** (1,920,841 bytes, MD5
  `0e5a768a79f5b3b87836e6fe38569f23`), Director 6's player, for what the
  movies leave to it: its palettes, its inks, tempos and waits, and the
  order of its events. Addresses on Director's own pages are in it, loaded
  at 0x400000. Its Macintosh resources are a resource fork at offset
  0x136db9 in the file.
- **Published descriptions of Director's files:** Tonguetwister's format
  notes and Team Earthquake's documentation, both named in
  [movies.md](../../formats/movies.md#sources-and-checks). Their text was
  read, not the programs published beside them.

- **A recording of the original,** found on YouTube and looked at here
  from a copy.

### The recording

"Battlegammon (PC gameplay) [1999 Windows game]", `6dJbtNUFZ64`: 14
minutes 56 seconds, 1280 x 720, 30 frames a second, with sound. It has the
opening, the options, a game begun on each board, and the credits. The
canyon is in 2-D, the spaceship and the castle in 3-D. Pieces are hit on
all three; no double is offered and no game is won.

- **Where the stage is:** at 164 to 1116 across and 3 to 717 down from
  2:30 on. Before, it is shown at less than half that size.
- **Its computer** is a German Windows' of about 2010, far faster than
  those of 1999. What only the computer's speed held back, a sliding piece
  and a dying one, went faster than on those.
- **The opening film has hardly any red** in it, on that computer: it is
  in the film's file, in the menu that follows, and in the six other
  films.
- **It was cut and laid over in places:** a fade at 6:21, a picture of
  another game at 14:41.

## Methods

- **Director's files** were read with scripts of our own, each part to its
  last byte in all 15 files before it was written down: the map, the
  members, the pictures, the score's frames, the scripts' instructions.
- **Pictures** were checked by drawing six frames of the main movie: the
  menu, a board on each island in 2-D or 3-D, the setup page and the dice;
  then all 3,569 on one sheet, small. A picture can be read to its last
  byte and still be wrong, and only looking shows it: the plain 16-bit
  ones were found so.
- **Sounds** were checked by how far neighbouring samples lie apart, for
  each way they could be stored, and by their loudest and quietest.
- **The scripts** were disassembled with the names that are in the files.
- **The library** was disassembled with `objdump` and split into functions
  by what is called. Its messages and the names of its commands say what
  many of them are for. The saved game on the CD gave the state's fields.
- **The rules** were written from that, then compared with the library run
  in the x86 emulator. Where they differed, the first command that did
  showed what had been missed: the computer's reading past its lists was
  found so.

## The tools

`reluva-tool help director` lists the engine's commands
(`src/engines/director/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool director files <folder>` | lists every file, with its size |
| `reluva-tool director check <folder> [-v]` | reads all of every movie and cast, says what can't be and what they name that isn't there; `-v` adds a line for each file, with a checksum |
| `reluva-tool director chunks <file>` | lists a file's chunks |
| `reluva-tool director members <file>` | lists its cast members |
| `reluva-tool director extract <file> <member> <out>` | writes a picture as a PNG, a sound as a WAV, a field as text |
| `reluva-tool director score <file> [frame]` | lists the score's frames, or one frame's channels; for a cast, `score <file> <film loop> [frame]` |
| `reluva-tool director play <file> <label> [folder]` | plays the score without its scripts to a label, faster than real time, and lists each frame's time and a checksum of what it showed; `folder` gets each one's last picture |
| `reluva-tool director run <game folder> <saves folder> <step>...` | plays the game with its scripts, faster than real time, with a mouse and keys given as steps (`to:Start click:75,447 wait:500 screen:a.png`), and lists each step's frame and a checksum of the stage; `game:<seed>[,<folder>]` plays a game to its end, with a picture of each piece's film in the folder, and `tour:` changes the view in play too; `open:<saved game>`, first of all, begins as Continue Game does, and `cap:<number>` draws as the launcher's *Maximum FPS* would |
| `reluva-tool director rules <game folder> [games [first]]` | plays games by our rules and by `Notify.x32`'s own code, and says where they differ first; `first` picks other games |
| `reluva-tool director scripts <file> [handler]` | lists the scripts' instructions |

`reluva-viewer <folder>` shows the same in a window: *Tab* goes from the
members to the scores and the scripts, *Enter* to the next file.

## Working files not included

- The disassembly of `Notify.x32`:
  `objdump -d -M intel Notify.x32` on your own copy.
- The disassembly of `Battlegammon.exe`, made the same way.
- The scripts that first read Director's files, and the one that took the
  palettes out of the player. The pages in the engine's
  [formats/](../../formats/) say all they knew, and the commands above do
  what they did.
