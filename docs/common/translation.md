# Reluva: translations

A plan for translating a game's text and subtitles into another
language, and for subtitles over games that have none. It starts with
Murder on the Orient Express and Latin-script languages, as the owner
chose on 2026-12-23. Other scripts, other games and subtitles drawn over
a game come after it works there.

Status: the first phase (T1 to T7, Orient Express in Latin-script
languages) accepted by the owner on 2026-12-24.

## What it is

A player chooses a language for a game, and a translation pack
someone made shows the game's text in it:

- the dialogue, the movies' subtitles, the journal, the items and the
  menus;
- the game's files never changed, as for mods;
- the pack shared, ordered and checked as mods are (where it came from,
  its signer);
- a translator given every line to translate, with the English beside
  it, and told what is missing, out of date, too long for its box, or
  in letters the game's fonts lack.

Not in it: text in pictures (buttons, signs, the newspaper's photos),
the voices, and translations themselves. Packs are the community's, as
mods are, and never committed here.

## What Reluva supports

The pack and a profile's choice of it (T2), shared by every engine,
Orient Express's text in it (T3), the translator's two commands for it
(T4), and the launcher's choice of it, with profiles shared with their
language (T5). Every other game, And Then There Were
None included, says it can't show a translation, and a profile that
chooses one doesn't start.

### Orient Express

A pack is applied as the game reads its files (`awe/translation.h`):
over the files as the profile's mods leave them, each table the pack
has lines for is read with those lines in its Translation cells, quoted
where a cell needs it, every other byte as it was. So the game's own
reading shows them, and a mod's change to any other column of the same
table stands. What the start shows, and what it can't, goes in the
game's log: how many of the game's lines are shown, how many are out
of date, how many name text the game hasn't got.

The lines a pack can translate are each cell of a column followed by a
Translation column, in every table under `Text\`, but for `0` and empty
cells. Their keys:

| Table | Key | Columns |
|---|---|---|
| `Dialogue\`, `Movies\` | Name, Conver., Thread and Nest, joined by ` / ` | Line |
| any other | its first cell | each column of text, by its heading |

The second row with the same key adds ` #2`, the third ` #3`, in the
table's order: a thread's lines share their four cells. An item's name
as `itemlist.txt`'s *Flipped Description* isn't a line: it is a print
card's match, which the magnifier compares (T7, [Played with a made-up
translation](#played-with-a-made-up-translation)). With the English 1.0
install that is 4,610 lines, no key twice: 3,191 of dialogue, 214 of
the movies' subtitles, 720 of the journal, 369 of the items, 59 exits'
labels and 57 of the interface (4,621 until T7 left out the 11 print
cards' matches). Each was filled with a
marked translation and read back from its own cell
(`awe.unit.translation`, and once with the real install on
2026-12-23).

Each line's font is the use `Text\fonts.txt` gives it: *dialogue* for
the dialogue and movies, *inventory item descriptions*, *journal text*
and *location descriptions* for the exits; none for the interface,
whose strings are drawn in several.

Reluva draws no English of its own in the game's screens: its messages
come from `interface.txt` (the placard's *Save Game* is `ingamemenu2`).
The names of the game's controls and Reluva's error messages are
Reluva's interface, not the game's, and stay as they are.

### A translation pack

A folder, added to the library as a mod is, whose `reluva.mod.ini` says
what it is:

```ini
[mod]
schema = 1
id = motoe-french
name = Français
version = 1
type = translation

[compatibility]
engine = awe
game = motoe

[translation]
language = fr
```

The engine and game are required, since a pack's keys are one game's
text; the language is a tag of two or three letters and up to three
subtags (`fr`, `pt-br`, `sr-latn`). Only a translation names a language.

Its tables are every `.tsv` file in the folder, read in the order of
their names: UTF-8, tab-separated, the first line the headings `file`,
`key`, `column`, `english`, `translation`, then one line of the game's
text each:

```text
file	key	column	english	translation
text/itemlist.txt	knife	In-game Item Description	A kitchen knife.	Un couteau de cuisine.
```

- `file` is the game's file, as the game names it (`Text\itemlist.txt`
  is `text/itemlist.txt`); `key` and `column` name the row and column,
  as the engine's adapter keys them (T3).
- In every cell but `file`, `\t`, `\n` and `\\` stand for a tab, a line
  end and a backslash. Lines that are empty or start with `#` are
  skipped.
- An empty `translation` is a line not translated yet. The same file,
  key and column in two lines is refused, naming both.
- At most 16 MiB a table and 500,000 lines a pack.

### Held up to the game

`checkTranslation` (`common/translation.h`) holds a pack up to the
game's text, as the engine's adapter lists it with the font each line
is drawn in. It shows a translation only where the game has that line
and its English is the one the translation was made from. It reports:

- **untranslated**: the game's lines the pack doesn't translate;
- **unknown**: the pack's lines for text the game doesn't have;
- **out of date**: made from other English than the game's, after a
  patch or a mod changed it. The game's English is shown there until the
  translator updates the line;
- **missing letters**: letters the line's font can't draw, each once. The
  line is still shown.

### The translator's tools

Two commands of the awe tool, for Orient Express (any other AWE game is
refused, as it can't show a pack yet):

```bash
reluva-tool awe translation-export <game folder> <pack folder> -language fr
reluva-tool awe translation-check <game folder> <pack folder>
```

`translation-export` writes the pack's tables from the game's text,
every line with its English and an empty translation, in six tables by
where the text is shown: `dialogue.tsv`, `movies.tsv`, `journal.tsv`,
`items.tsv`, `interface.tsv` and `exits.tsv`. A new pack gets a
`reluva.mod.ini` for its language (`-language`, needed only then). Run
over a pack, it keeps every line the pack has as it is, the out-of-date
and unknown ones included, which are the translator's to update or
delete, and adds the game's lines it hasn't got, untranslated, after
them (`exportTranslation`). So a pack is brought up to a patch or a mod
that adds lines without losing any work.

`translation-check` holds the pack up to the game, as the start does,
and lists, the first ten of each unless `-list` is given:

- the lines untranslated, out of date, and not the game's text;
- the letters each line's font can't draw, by the fonts
  `Text\fonts.txt` names;
- lines too long for where they are drawn (`overlongTranslations`): a
  dialogue line or subtitle needing more rows at the dialogue box's
  width (944 pixels, `DialogueTables::wrap`) than any of the game's own
  English lines takes, 4 in the English 1.0 release, or an exit's label
  wider than the widest English one (224 pixels). The game's boxes were
  made for its English, so its longest is the limit taken, not a size
  traced in the original program. Other text isn't measured.

It ends with `translation check: N problem(s)` and fails if there are
any; untranslated lines aren't problems.

With the English 1.0 install (2026-12-23): the export writes all 4,621
lines in six tables (4,610 since T7), and again over itself adds none and changes no
byte; the check of a pack with a line of each kind found each: a line
made from changed English, one for an item the game hasn't got, seven
Polish letters Calisto MT lacks (its `ó` is there), a dialogue line of
9 rows and a label of 530 pixels. The `translation` step of the
game-files test does the export, the second export and the check
([motoe's TESTING.md](../engines/awe/games/motoe/TESTING.md)).

### Letters the font lacks

Calisto MT, the font of nearly all the game's text, has 6 of Latin
Extended-A's 128 letters ([Sources and checks](#sources-and-checks)).
For the rest (T6), in this order:

1. **The pack's own font.** A font file in the pack under
   `Interface/Fonts/`, named as one of the game's (`calist.ttf`,
   `arial.ttf`, `arialn.ttf`), is read in the game's place
   (`packFonts`, `translatedFiles`), and drawn wherever `Text/fonts.txt`
   names that font. One the game hasn't got is left out: no row could
   name it. The start's log names each one used. Its letters are the
   translator's choice, and so are its sizes: a font made to other
   measurements sets and wraps the text otherwise.
2. **Made of the font's own letter and accent.** A Latin Extended-A
   letter the font lacks, but whose base letter and spacing accent it
   has, is drawn from those two (`Font::setComposedLetters` in
   `graphics/truetype.h`): `ż` of `z` and `˙`, `Č` of `C` and `ˇ`, `ő` of
   `o` and `˝`. Calisto MT has every spacing accent (`´ ¸ ¨ ˆ ˇ ˘ ˙ ˚ ˛ ˜
   ˝ ¯`) and a dotless `ı`, so all but a few of Extended-A's letters
   are drawn in its own style:
   - an accent above sits over the base's middle, raised over a
     capital or a tall letter by as much as its top is above the
     x-height;
   - a macron at the acute's height and cut to its letter's width, as
     Calisto MT's `¯` is a bar the width of a letter's whole advance,
     at an overline's height;
   - a cedilla under the middle, an ogonek at the right edge;
   - the caron of `ď`, `ľ`, `ť` and `Ľ` as an apostrophe after the
     letter.
3. **Arial.** A letter that can't be made so is drawn in the game's own
   Arial (`Font::setFallback`), which has all of Latin-1 and Extended-A,
   at Calisto MT's em size, on its baseline: the stroked letters `ł`,
   `đ`, `ħ`, `ŧ`, and `ĳ`, `ĸ`, `ŀ`, `ŉ`, `ŋ`, `ſ`, `ĵ`, `ģ`, Latin-1's
   `·`.

None of this touches the game's own text: no English line has a letter
its font lacks (checked with the English 1.0 install, every line in the
font its use names), and the composing and the fallback only draw
letters the font hasn't got. The fonts of other engines don't compose
or fall back. A letter none of them has (an emoji, Cyrillic) is still a
*missing letter*.

`translation-check` counts a composed letter as the font's own, and
lists the lines with letters drawn in Arial apart (*letters drawn in
Arial, as their font lacks them*), as they may look out of place beside
the font's own: not a problem.

Seen with the English 1.0 install (2026-12-24), drawn by
`GameFonts` in the dialogue's style: *Zażółć gęślą jaźń*, *Příliš
žluťoučký kůň úpěl ďábelské ódy*, *Árvíztűrő tükörfúrógép* and every
composed capital and small letter, magnified. The accents are Calisto
MT's and sit clear of their letters; `ł` in Arial is a little lighter
than Calisto MT's strokes. No player has read it yet.

### Played with a made-up translation

T7 played the game through with a translation of every line, made up
from the player's own install, no translator's text needed:

- `translation-export -made-up` fills each untranslated line with
  `madeUpTranslation` (`common/translation.h`): each Latin letter
  accented, the rest as it was, between brackets, a third longer with
  tildes. *Monsieur Poirot!* is *[Mőńśíëůř Pőířőť!~~~~~]*. The accents
  are Latin-1's and Latin Extended-A's of each kind T6 draws: the
  font's own, composed, and Arial's `ł`. A line shown in English, cut
  short, or in a letter the font lacks stands out. It is a test, not a
  language: its tag is `qps`, a private-use one.
- `game-run -play <route> -translation <pack>` plays the route with the
  pack applied to the files as a profile's language is
  (`applyTranslationFolder`). It counts each line said, as the dialogue
  logs it, as the pack's or the game's English.
- `translation-check -over <folder>` lays a folder of files over the
  game's, as an add-on's official layer is (`openFilesUnder`), to see
  what a patch or a mod puts out of date.

The gamedata step `translation-play` does the first two, and `patch`
holds a made-up pack up to Patch 1's files.

**Found: the print cards.** The first run stopped in act 6b, 142
actions short of the credits. Antoinette's report to Poirot didn't offer
*The footprints in the snow belong to Foscarelli*, so its required line
was never said and the act couldn't end. That choice's condition,
`tag printfoscarelli=printsill`, is set when the magnifier matches two
print cards. A card matches when its *Flipped Description* names the
other: `itemlist.txt`'s 11 `print…` cards hold another card's name
there (`printsill`'s is `printfoscarelli`), not a description. The pack
had translated those cells, so no card matched. The original's reader
takes a cell's Translation (`0x420c6e`), so a pack with those cells
translated likely breaks the original's puzzle too: which field its
magnifier compares (`0x41e2e0`) isn't traced. Reluva matches as before,
and those 11 cells are no longer lines: the export doesn't write them,
and a pack's line for one is *not the game's text*, left out. A
description that is an item's name (*Gun* for `gun`) is still a line.

Checked with the English 1.0 install (2026-12-24):

| What | Found |
|---|---|
| The made-up pack held up to the game | 4,610 of 4,610 lines translated, 0 out of date, 0 with letters no font has; 3,149 with letters drawn in Arial (`ł`); 59 too long: 9 lines of dialogue in 5 rows where the game's take at most 4, and 50 exits' labels wider than 224 pixels |
| The route played with it | 1,075 of 1,075 actions, to the credits; 2,221 lines said, every one the pack's |
| Seen on screen (the route with `-3d -sound`, `-shot <n>l<k>` and `<n>c<k>`) | the first line and a long one in the dialogue box, wrapped as the English is; a choice box; Mrs. Hubbard's line of 5 rows, its fifth over the box's bottom edge, as *too long* warns |
| The pack held up to Patch 1's files | 0 out of date: Patch 1 changes `Text/acts.txt`, two scenes and the program, but `acts.txt` has no Translation column, so no line a pack holds |
| The pack held up to a mod changing one line (*Monsieur Poirot!* to *Monsieur Poirot, wait!* in `Act01a.txt`, by hand) | that line out of date and untranslated, shown in English; the other 4,609 translated |

Not seen on screen: the journal, the inventory's descriptions, the
movies' subtitles and the menus with the pack, though their tables are
filled as the dialogue's are; and the exits' labels, which Reluva
doesn't draw. The made-up pack's lines a third longer than the English
are longer than most translations, so the 59 too long are more than a
real one would have.

### A profile's language

A profile plays in at most one translation, chosen apart from its mods
(`ContentManager::setTranslation`): a translation can't be enabled as a
mod, and only one registered for the profile's game can be chosen. It
is kept in the profile's own file (`translation` under `[content]`) and
reaches the game through its session (`ContentSession::translation`),
checked again as the game starts: its folder still there, still a
translation for this game, and the engine one that can show it
(`ContentSupport::translations`). Safe mode plays without it. Removing
the pack from the library is refused while a profile, or a profile's
previous copy, still names it.

### In the launcher

The Mods window has a **Language** section under Community Mods: a list
of **The Game's Own Text** and each translation added for the game, with
its language, choosing the selected profile's (`drawModsLanguage` in
`gui/launcher_mods.cpp`). A translation is added as a mod is, with **Add
Mod Folder...** or **Add Mod Package...**, and listed with the mods, but
has no box to turn it on there. Beside the chosen one, how far it is
with the game's text: *1,234 of the game's 4,610 lines translated; 3
out of date, shown in English*, and lines for text the game hasn't got
or with letters its font lacks, if any (`MetaEngine::translationProgress`,
counted as `translation-check` counts, against the game's release, not
the profile's mods). That is worked out on a thread of its own; with the
real install it takes about 60 ms. A game that can't show a translation
has no list, and says so.

### Shared profiles

A shared profile (**Export...**) names its translation as it names its
mods, in its list of mods after them, with its package and where it
came from. Its slot (`PortableContentProfile::translationIndex`) is kept
in a `[translation]` section that names a required feature,
`required_features = translation`, as per-resource choices are kept: a
Reluva that doesn't know it refuses the file, instead of enabling the
pack as a mod. On import, the copy chosen for that slot must be a
translation, and every other slot's must not; it becomes the new
profile's language. **Import Without Them** leaves the language out
with the slot. A per-resource choice can't name the translation's slot,
nor can the mod that runs as the game.

### The plan

The rounds of the first phase, each tested with synthetic data, then the
real game; all done, and the phase accepted on 2026-12-24:

1. **T1, audit** (done: [Sources and checks](#sources-and-checks)).
2. **T2, the pack** (done: [A translation pack](#a-translation-pack)): a translation pack as a kind of mod, with a
   `reluva.mod.ini` naming its game and language. It holds UTF-8 tables
   of `file`, `key`, `column`, the English and the translation. A
   profile chooses at most one language per game, above its mods. The
   pack is read and checked: every key known, the English it was made
   from still the game's (else *out of date*), and its letters drawn by
   the fonts the text uses.
3. **T3, Orient Express's text** (done: [Orient Express](#orient-express)): the tables' Translation cells filled
   from the pack as the game reads them, above any mod that changes the
   same tables. Each table's rows keyed by what names them (*Name* for a
   line, *Item Name*, *Tag*, a journal's heading and row). Exits'
   labels read from `navigation.txt`, if the original program does.
   Which Translation columns the original program reads, confirmed in
   its code.
   Reluva's own English, any drawn that isn't from the tables, found
   and listed.
4. **T4, the translator's tools** (done: [The translator's tools](#the-translators-tools)): two new commands of the awe tool.
   `translation-export` writes a pack's tables with every line in English and nothing
   translated; `translation-check` reports what is untranslated, out of
   date, too wide for its box in the font it's drawn in, or in letters
   the font lacks.
5. **T5, the launcher** (done: [In the launcher](#in-the-launcher), [Shared profiles](#shared-profiles)): a language list in the Mods window, the pack's
   progress shown with it, and a pack added as a mod is.
6. **T6, Central European letters** (done: [Letters the font lacks](#letters-the-font-lacks)): a font in the pack drawn in
   Calisto MT's place; else a missing letter made of the font's own
   letter and accent, or drawn in Arial.
7. **T7, acceptance with the real game** (done: [Played with a made-up translation](#played-with-a-made-up-translation)): a made-up translation
   generated from the player's own install, accented and lengthened
   (*[Ëñglïsh téxt~~~]*), played until it is seen on screen, as P9.4's
   mods were. Patch 1, which changes `Text/acts.txt` and two scenes,
   shows what *out of date* catches.

After it, in later phases: the other games whose text Reluva draws (And
Then There Were None, Clue, The Fallen, Generations, Harbinger), then
subtitles drawn over a game that has none, then other scripts.

### Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-12-23 | Orient Express first; Latin-script languages first | The owner's choice. Its text is in tables made for translation, Reluva draws it with TrueType fonts, and it already has subtitles |
| 2026-12-23 | Fill the tables' Translation columns, not replace the tables | The game reads those columns itself. The other columns are its scripts, which a mod may change; a pack that replaced whole tables would undo the mod's changes |
| 2026-12-23 | Packs as a kind of mod | Profiles, order, provenance, signatures and sharing come with it |
| 2026-12-23 | A pack's tables are tab-separated UTF-8 with the English beside each line | A spreadsheet or text editor opens them; the English shows the translator what to translate and the check what changed |
| 2026-12-23 | An out-of-date line isn't shown | Its English changed, so what it says may be wrong; the game's English is the safer thing to show until the translator looks |
| 2026-12-23 | A line with letters its font lacks is shown | The player chose the language; T6 gives such letters a font |
| 2026-12-24 | A pack's font is one of the game's by file name, not a new row of `fonts.txt` | Every row names Calisto MT, Arial or Arial Narrow: a file of that name takes the font's place everywhere it's used, with no table changed |
| 2026-12-24 | The first phase (T1 to T7) accepted | Orient Express shows a pack's text in Latin-script languages, played through to the credits with one |
| 2026-12-24 | A print card's Flipped Description isn't a line | It names the card it matches, which the magnifier compares: translated, the card never matches and act 6b can't end |
| 2026-12-24 | A missing letter made of the font's own letter and accent before Arial | Calisto MT has every spacing accent: the letter keeps its style; Arial's sans-serif letters stand out beside it |
| 2026-12-23 | Orient Express's packs fill the tables' Translation cells as the game reads them | The game's own reading shows them, as the original program's does; no table replaced, so the mods' other changes stand |
| 2026-12-23 | A line keyed by its row's naming cells and its place among rows that share them | No column names a dialogue row alone; the place among a thread's lines changes only if lines are added to that thread |
| 2026-12-23 | A shared profile's translation is one of its mods' slots | Matching, locating and drafts are the mods'; a section of its own, a required feature, keeps an older Reluva from enabling it |
| 2026-12-23 | The launcher's progress is the release's, not the profile's | A mod's change to the text would make it the profile's; the start's log says what the profile's mods leave |
| 2026-12-23 | A pack brought up to the game keeps every line it has | An out-of-date or unknown line is the translator's work; the check names it, and deleting it is theirs to choose |
| 2026-12-23 | Too long means longer than the game's own longest English | Where the original program cuts or overflows a box isn't traced; its English is what its boxes were made to fit |
| 2026-12-23 | Exits' labels left for a later round | The original reads them (`0x416ae3`), Reluva draws none yet: a gap in the game, not in the translation |
| 2026-12-23 | The language is the profile's own choice, not one of its mods | One language at a time, never mounted as files, and above whatever the mods change |

## Sources and checks

- **Confidence:** confirmed, for what the files hold (read from the
  English 1.0 install), and from the code, for what Reluva does with
  them; what the original program does with the Translation columns
  but the title's is inferred.

### What Orient Express has

Read from the English 1.0 install on 2026-12-23, with the format as
[motoe/formats/text.md](../engines/awe/games/motoe/formats/text.md)
gives it.

**The game was made to be translated.** Its text is in UTF-16 tables
under `Text/`, and each column of text has a *Translation* column beside
it, `0` throughout the English release. The columns not to translate are
headed *Do Not Translate*. Where a Translation cell isn't `0`, Reluva
shows it in place of the English (`translated` in
`game/scene_interface.cpp`, `DialogueTables::translation`). So does the
original program: each table's reader compares the cell with `L"0"`
(at `0x48b0a0`) before taking it, in those of `interface.txt`
(`0x4018be`, `0x402234`, `0x402298`, `0x416a46`), `navigation.txt`
(`0x416b9a`), the journal (`0x41edea` for `challenge.txt`), `itemlist.txt`
(`0x420b7d`, `0x420c07`, `0x420c6e`) and the act dialogue (`0x422615`).
Seven more such checks (`0x439635` to `0x439802`) aren't matched to a
table yet, likely the other journal tables. `navigation.txt`'s reader
takes a Translation only longer than one letter.
Filling those columns is enough for a translation, without replacing
whole tables, whose other columns are the game's scripts.

| Where | What | Translation column read by Reluva |
|---|---|---|
| `Text/Dialogue/` (17 tables) and `Text/Movies/` (23) | 3,405 spoken lines, 44,122 words: the dialogue box and the movies' subtitles | yes (*Line Translation*) |
| `Text/itemlist.txt` | 150 items: a description, an examined one and a flipped one | yes |
| `Text/Scrapbook/` (9 tables) | the journal: suspects, clippings, timetable, instructions | yes |
| `Text/interface.txt` | 57 strings of the menus and boxes, the window's title | yes |
| `Text/navigation.txt` | 60 exits' labels (*To Salon Car*) | filled, but not shown: Reluva doesn't draw exits' labels yet ([motoe's known differences](../engines/awe/games/motoe/KNOWN_DIFFERENCES.md#exits-labels)) |
| `Text/Dialogue/Events/` (561 files) | script events, no text | — |

**The letters.** The English lines already hold `àäçèéíñü‘…`. The text
is drawn in the game's own TrueType fonts, Calisto MT for nearly all of
it (dialogue, journal, menus, items), Arial and Arial Narrow for a
little, Times New Roman for the clippings:

| Font | Western European (Latin-1, 96) | Central European (Latin Extended-A, 128) |
|---|---|---|
| Calisto MT (`CALIST.TTF`) | 95 | 6 |
| Arial, Arial Narrow | 96 | 128 |

So French, German, Spanish, Italian, Portuguese, Dutch and the Nordic
languages need nothing more. Polish, Czech, Hungarian, Romanian,
Croatian and Turkish need the rest, which Reluva makes of Calisto MT's
own letters and accents, or draws in Arial, unless the pack brings a
font ([Letters the font lacks](#letters-the-font-lacks)). The one
Latin-1 letter Calisto MT lacks is `·`, which no English line has.

## Used by

The `awe` engine's
[Murder on the Orient Express](../engines/awe/games/motoe/README.md):
its start (`awe/translation.h`) and its tools
(`reluva-tool awe translation-export`, `translation-check`).
