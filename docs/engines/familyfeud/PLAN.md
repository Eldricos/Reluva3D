# Family Feud: plan

What the engine is to do, in what order, and what's been decided. What works
now is in the [README](README.md).

## Goal

Family Feud (ShareData, 1987, DOS), played from a copy of its files, with
no emulator and no DOS: one family against the computer's, or two families
at one keyboard, through its four rounds, Fast Money and the list of
champions.

"Done" is both kinds of game played from the title to the ending by a
person, with the original's rules, pictures, timing and sound, and every
item of the [launcher checklist](../../launcher-integration.md#checklist) done or
explained.

### What the files show

The files themselves are in [their own pages](README.md#this-folder), and so
are the game's rules. The game's own code is the first 32 KB of `menu.exe`
(`0x02f9` to `0x830c`), and has been read whole
([addresses.md](research/addresses.md)); the rest is a graphics library and
C's runtime.

Where things are on the screen is in [screens.md](systems/screens.md).

### What Reluva has, and what's missing

| Needed | Where it stands |
|---|---|
| 8-bit drawing, palettes, the mixer, streams, typed text, input actions | In `src/graphics/`, `src/audio/` and `src/common/` |
| PC speaker sound | In `src/audio/` ([pc-speaker.md](../../common/audio/pc-speaker.md)) |
| `.esi` fonts | In `src/graphics/`, as [the format](../../common/graphics/esi-fonts.md) isn't this game's alone |
| `.ff`, `.cut`, `champs.lst`, `flags.ff`, `menu.exe`'s tables | In the engine ([formats/](README.md#this-folder)) |

### The game's text, tunes and tables stay out of the repository

Its messages, tunes, picture sizes and respelling tables are in `menu.exe`,
not in files of their own. [CONTRIBUTING.md](../../../CONTRIBUTING.md) allows no
game's text or audio in the repository, so the engine reads them from the
player's `menu.exe` as it starts, at the known release's addresses, and
checks that each table makes sense there. If one doesn't, the player is
told which ([menu-exe.md](formats/menu-exe.md#in-reluva)).

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template, engine `familyfeud`; its
   standard pages; this page moved; detection by `menu.exe` and the data
   files; the game's metadata. *Gate:* **Add Game...** finds the game in
   its folder, a played and an unplayed copy alike, and the tests pass.
2. **The files** (done): a reader for each format and for the data in
   `menu.exe`, with its page, its unit tests on made-up data, a command that
   checks it, and pages in the data viewer. Fonts went in as shared work of
   their own. *Gate:* every file reads to its end, and each picture matches
   the original's screen. How it was met:
   [TESTING.md](TESTING.md#against-the-originals-own-code).
3. **The program, read to the end** (done): every routine of the game's 32 KB
   named, in `research/`; the rules written up in `systems/`: face-offs,
   passing and stealing, strikes, scoring, the computer's family, Fast
   Money, champions. *Gate:* no rule left that phase 4 would have to guess.
   How it was met: a model of the rules plays whole games as the original's
   own program does ([TESTING.md](TESTING.md#against-the-originals-own-code)).
4. **The rules, without a screen** (done): the answer matcher, the choice of
   questions, random numbers, the rounds, the computer's family, Fast Money
   and the champions. *Gate:* the matcher agrees with the original's own on
   every question. How it was met, and whole games too:
   [TESTING.md](TESTING.md#against-the-originals-own-code).
5. **The rounds played** (done): the title, family names, face-offs, the board,
   the families, the clock, strikes, and the PC speaker. *Gate:* the same
   questions and keys give the same screens and scores as the original,
   for one family and for two. How it was met: every picture, wait and tune
   of whole games ([TESTING.md](TESTING.md#against-the-originals-own-code)).
6. **The whole game** (done): the screens of Fast Money, the winnings and the
   champions, their files written, and playing again.
   *Gate:* played from title to ending both ways. How it was met: every
   picture, wait and tune of whole sittings, and three games in the real
   window by scripted keys ([TESTING.md](TESTING.md#against-the-originals-own-code)).
7. **The launcher checklist and playthroughs** (under way): the game-files test
   and the launcher's list are done ([TESTING.md](TESTING.md#last-checked)).
   *Gate:* a whole game of each kind, against the computer and of two families,
   played by a person.

### Checking against the original

- **The rules are checked by the original's own code.** A script loads the
  player's `menu.exe` into a bare 16-bit processor, with no DOS and no
  screen, and calls the matcher with any answer, or plays whole games. The
  engine is held against it with `reluva-tool familyfeud match`, `play` and
  `watch` ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
- **The original runs here,** in DOSBox without a window, with scripted
  keys and screenshots. DOSBox is only a tool for looking; none of its
  code is read or used.
- **Questions can be forced:** a `flags.ff` with one set left unused makes
  the original ask that set, so both can be given the same game.
- **Random draws** depend on the clock at that moment. The rules take
  the seed from outside, so tests can set it.

### The launcher checklist, in short

| Item | Plan |
|---|---|
| Import, Discs Needed, Missing content | None: the game came on floppies, and its folder is all of it |
| Several games | One game |
| Name, metadata, verify | As every game. The ESRB began in 1994, so the rating stays blank |
| Icon | A DOS program has none: the generated one |
| Saves and backups | `champs.lst` and `flags.ff`, kept under the save path. The first run starts from the game folder's, and never writes to them |
| Remapping controls | Every key the game asks for by itself. Names and answers are typed, so there letters stay letters. The game has no controls menu |
| Documents | None: the folder holds no manual or readme |
| Players | One set of controls: two families take turns at one keyboard |
| Joystick events | Taken as they come, only through the bindings: the original knows no joystick |
| Continue Game | Not offered: the original can't save a game under way |
| Options | Sound, and `mono`'s drawing, in place of the command line's words |
| Pause | Offered. The picture is black where a question could be thought over with the clock stopped |
| Frame rate | A cap from 30 to 240: the game goes by its clock, not by what's shown |

### Risks

- **The matcher's oddities.** A cleaner one would be easy to write, and
  wrong. The check against the original's code is what guards this.
- **Only one release is at hand.** Another's `menu.exe` would likely have
  its tables at other addresses, and be refused until they're found.

### Sources

In [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#sources). The other
files' hashes are in `src/engines/familyfeud/familyfeud.cpp`.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | No import | Asked for by the project's owner: the game came on floppies, and its folder is the game |
| December 2026 | Write the game anew, rather than host its program | Hosting would need a real-mode PC, with its CGA, timer and speaker, which the [16-bit emulator](../../common/x86/cpu16.md) leaves out. The game's own code is 32 KB |
| December 2026 | An engine for one game, `familyfeud` | ShareData's other game shows may share code, but none is at hand to compare. If one does, the engine moves to the layout for several games |
| December 2026 | The original's oddities kept | Which answers count is the game. Any that's fixed is listed in the engine's known differences |
| December 2026 | Text, tunes and tables read from `menu.exe` | The repository may hold none of a game's own |
| December 2026 | The matcher before the screens | It's the part most easily got wrong, and can be checked whole without them |
| December 2026 | A `menu.exe` that isn't the known release's isn't searched for its tables | With no other release at hand, a search couldn't be tested. The tables are read where the known one has them, and checked, so another's is refused rather than misread |
| December 2026 | The picture stretched to 4:3 | A CGA monitor's shape, which the pictures were drawn for. Without it everybody is squat |
| December 2026 | Every answer starts covered, in every game | The one bug found that can hang the original: marks left from the game before ([questions.md](systems/questions.md#marks-left-from-an-earlier-game)). Nobody would want it kept |
