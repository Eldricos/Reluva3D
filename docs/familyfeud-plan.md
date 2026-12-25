# Family Feud: plan

A draft, for review before any code is written. It becomes the engine's
own `PLAN.md` in phase 1: the template that starts an engine
([ADDING_AN_ENGINE.md](ADDING_AN_ENGINE.md)) won't run where the engine's
docs folder is there already.

## Goal

Family Feud (ShareData, 1987, DOS), played from a copy of its files, with
no emulator and no DOS: one family against the computer's, or two families
at one keyboard, through its four rounds, Fast Money and the list of
champions.

"Done" is both kinds of game played from the title to the ending by a
person, with the original's rules, pictures, timing and sound, and every
item of the [launcher checklist](launcher-integration.md#checklist) done or
explained.

### What the files show

From a first look at the player's copy, with prototypes that aren't in the
repository. Each fact moves to its own page, with its source, as its phase
is done. Addresses are in `menu.exe`, from the start of its code.
Confidence: from the code unless marked.

- **The game is one small DOS program.** `menu.exe` is 69,372 bytes, in
  real-mode 16-bit code, built with Lattice C 3.00 and not packed. The
  game's own code is its first 32 KB (`0x02f9` to `0x830c`); the rest is a
  graphics library and C's runtime.
- **93 files, 90 of them the game's.** `champs.lst` and `flags.ff` are
  written by playing, so they differ from copy to copy, and `start.bat`
  only starts `menu.exe`. Detection must not rest on those three.
- **Questions** (`qs1.ff` to `qs46.ff` for the rounds, `fq1.ff` to
  `fq30.ff` for Fast Money) hold two sets of five each: 460 and 300. Every
  character is stored with 33 added. A question has a number for how it
  opens ("NAME A" and so on), its answers and each one's points. All 76
  files read to their last byte. *(confirmed)*
- **Answers are patterns.** A small letter stands for any one letter, `~`
  parts other wordings, and `+` marks words that are enough by themselves.
- **A typed answer gets several tries** (`0x7b04`): as it is, with pairs of
  letters respelt from a table, with single letters exchanged, with doubled
  letters made one, with neighbours swapped, and without punctuation. The
  order decides which answer wins, oddities included: `POLITCS` counts as
  a question's answer about litter, not its one about politics.
  *(confirmed)*
- **The rounds:** four, the third for double points and the fourth for
  triple (`0x1a1e`).
- **The question sets** are drawn from those `flags.ff` doesn't mark as
  used. In one game in three the set's fifth question takes the first's
  place (`0x3215`): seen in the running game too, and not on the published
  page.
- **The computer's family,** on its turn in a round, gives an answer three
  times in five: any one that isn't on the board yet, whatever its points
  (`0x2099`). How it plays a face-off isn't read yet. It never plays Fast
  Money, and makes an excuse instead (`0x27ef`).
- **Random numbers** are a 16-bit formula of Lattice C's, seeded from the
  PC's clock just before most draws (`0xbc73`).
- **Time** is a 64 Hz clock the game sets itself (`0x793a`), not the
  processor's speed. A family has 30 seconds for an answer in a round.
  *(confirmed)*
- **Sound** is the PC speaker's: tunes and effects are lists of a pitch
  and a length inside `menu.exe`, played on that clock (`0x7a4b`).
- **Pictures** (`.cut`) are CGA's, 320 x 200 in black, green, red and
  yellow, 2 bits a pixel, even rows first and then odd ones. A file holds
  several pictures one after another; their sizes and places are in
  `menu.exe`. The title's picture, drawn this way, looks as it does on the
  original's screen; the other files' sizes are still to be read.
- **Fonts** (`.esi`) are a published format, which other companies' games
  used too. Both decode exactly. *(confirmed)*
- **`champs.lst`** is text: a name, then its winnings. The copy at hand has
  one name of 16 letters, run together with bytes that aren't text. The
  game lets nobody type that, so it was likely edited by hand *(inferred)*,
  and the reader has to take it.
- **Two words on the command line:** `off` starts it without sound, and
  `mono` changes the colours of its text. F1 turns the sound on and off.

### What Reluva has, and what's missing

| Needed | Where it stands |
|---|---|
| 8-bit drawing, palettes, the mixer, streams, typed text, input actions | In `src/graphics/`, `src/audio/` and `src/common/` |
| PC speaker sound | Missing. Shared code: the `engine/paganitzu-start` branch plans it too, so whichever comes second uses the first's |
| `.esi` fonts | Missing. Shared code, as the format isn't this game's alone |
| `.ff`, `.cut`, `champs.lst`, `flags.ff` | Missing. Kept in the engine |

### The game's text, tunes and tables stay out of the repository

Its messages, tunes, picture sizes and respelling tables are in `menu.exe`,
not in files of their own. [CONTRIBUTING.md](../CONTRIBUTING.md) allows no
game's text or audio in the repository, so the engine reads them from the
player's `menu.exe` as it starts, at addresses kept for each release in the
detection table. A `menu.exe` that isn't in the table is searched for the
same tables, and the player is told why if they can't be found.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (next): the template, engine `familyfeud`; its
   standard pages; this page moved; detection by `menu.exe` and the data
   files; the game's metadata. *Gate:* **Add Game...** finds the game in
   its folder, a played and an unplayed copy alike, and the tests pass.
2. **The files:** a reader for each format and for the data in `menu.exe`,
   with its page, its unit tests on made-up data, a command that checks it,
   and pages in the data viewer. Fonts go in as `common/` work of their
   own. *Gate:* every file reads to its end, and each picture matches the
   original's screen.
3. **The program, read to the end:** every routine of the game's 32 KB
   named, in `research/`; the rules written up in `systems/`: face-offs,
   passing and stealing, strikes, scoring, the computer's family, Fast
   Money, champions. *Gate:* no rule left that phase 4 would have to guess.
4. **The rules, without a screen:** the answer matcher, the choice of
   questions, random numbers, scoring and the computer's family. *Gate:*
   the matcher agrees with the original's own (see
   [Checking against the original](#checking-against-the-original)) on
   every question.
5. **The rounds played:** the title, family names, face-offs, the board,
   the families, the clock, strikes, and the PC speaker. *Gate:* the same
   questions and keys give the same screens and scores as the original,
   for one family and for two.
6. **The whole game:** Fast Money, winnings, champions, playing again.
   *Gate:* played from title to ending both ways.
7. **The launcher checklist and playthroughs:** the game-files test, and a
   whole game of each kind by a person.

### Checking against the original

- **The matcher is checked by the original's own code.** A prototype loads
  the player's `menu.exe` into a bare 16-bit processor and calls the
  matcher with any answer: thousands of calls a second, with no DOS. What
  it said of `POLITCS` was then seen in the game itself. The rebuilt
  matcher will be run beside it over all 760 questions, with every answer
  misspelt in each way the matcher forgives, and in ways it doesn't.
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
| Remapping controls | The sound key, Return and Esc. Names and answers are typed, so letters stay letters. The game has no controls menu |
| Players | One set of controls: two families take turns at one keyboard |
| Continue Game | Not offered: the original can't save a game under way |
| Options | Sound, and `mono`'s text colours, in place of the command line's words |
| Pause | Offered if phase 5 finds it safe, with the picture black, so that a question can't be thought over with the clock stopped |
| Frame rate | To be decided in phase 5: the 64 Hz clock should make any rate safe *(inferred)* |

### Risks

- **The matcher's oddities.** A cleaner one would be easy to write, and
  wrong. The check against the original's code is what guards this.
- **The face-off and Fast Money are only partly known.** The face-off's
  routine is the largest, 6 KB (`0x5f4e`), and has only been looked at from
  outside; Fast Money (`0x231f`) hasn't been seen running yet. Both are
  read in phase 3 before any of either is written.
- **Only one release is at hand.** Another's `menu.exe` would have its
  tables at other addresses.

### Sources

- The player's copy: `menu.exe`, MD5 `b2419a8e5a75b5ab3569374b194da564`,
  read with a disassembler and run in DOSBox. The other files' hashes go in
  the engine's detection table in phase 1.
- ModdingWiki's [Family Feud](https://moddingwiki.shikadi.net/wiki/Family_Feud),
  [question](https://moddingwiki.shikadi.net/wiki/Family_Feud_Question_Format),
  [flags](https://moddingwiki.shikadi.net/wiki/Family_Feud_Question_Flag_Format)
  and [champions](https://moddingwiki.shikadi.net/wiki/Family_Feud_Save_Game_Format)
  pages, by TheAlmightyGuru and the CTPAX-X Team. The files had been worked
  out from `menu.exe` first, and the pages agree.
- ModdingWiki's [ESI Format](https://moddingwiki.shikadi.net/wiki/ESI_Format)
  page, by TheAlmightyGuru, the CTPAX-X Team and Nyerguds, for the fonts.
  Checked on both files. The page has a viewer's code; it was read only as
  a description of the layout, and none of it is to be used.

A web search turned up no published source code of the game. None has been
read, and none is to be.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | No import | Asked for by the project's owner: the game came on floppies, and its folder is the game |
| December 2026 | Proposed: write the game anew, rather than host its program | Hosting would need a real-mode PC, with its CGA, timer and speaker, which the [16-bit emulator](common/x86/cpu16.md) leaves out. The game's own code is 32 KB |
| December 2026 | Proposed: an engine for one game, `familyfeud` | ShareData's other game shows may share code, but none is at hand to compare. If one does, the engine moves to the layout for several games |
| December 2026 | Proposed: the original's oddities kept | Which answers count is the game. Any that's fixed is listed in the engine's known differences |
| December 2026 | Proposed: text, tunes and tables read from `menu.exe` | The repository may hold none of a game's own |
| December 2026 | Proposed: the matcher before the screens | It's the part most easily got wrong, and can be checked whole without them |
