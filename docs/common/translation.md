# Reluva: translations

A plan for translating a game's text and subtitles into another
language, and for subtitles over games that have none. It starts with
Murder on the Orient Express and Latin-script languages, as the owner
chose on 2026-12-23. Other scripts, other games and subtitles drawn over
a game come after it works there.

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

The pack and a profile's choice of it (T2), shared by every engine. No
engine shows one yet: that is T3 for Orient Express. Until then a game's
engine says it can't show translations, and a profile that chooses one
doesn't start. What Reluva already does, for Orient Express, is show a
table's Translation cell in place of the English, as
[Sources and checks](#sources-and-checks) says, so a mod that replaces a
table with its Translation cells filled translates that table today,
undoing any other mod's change to it.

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
previous copy, still names it. A profile with a translation can't be
shared yet (T5).

### The plan

The rounds of the first phase, each tested with synthetic data, then the
real game:

1. **T1, audit** (done: [Sources and checks](#sources-and-checks)).
2. **T2, the pack** (done: [A translation pack](#a-translation-pack)): a translation pack as a kind of mod, with a
   `reluva.mod.ini` naming its game and language. It holds UTF-8 tables
   of `file`, `key`, `column`, the English and the translation. A
   profile chooses at most one language per game, above its mods. The
   pack is read and checked: every key known, the English it was made
   from still the game's (else *out of date*), and its letters drawn by
   the fonts the text uses.
3. **T3, Orient Express's text** (next): the tables' Translation cells filled
   from the pack as the game reads them, above any mod that changes the
   same tables. Each table's rows keyed by what names them (*Name* for a
   line, *Item Name*, *Tag*, a journal's heading and row). Exits'
   labels read from `navigation.txt`, if the original program does.
   Which Translation columns the original program reads, confirmed in
   its code.
   Reluva's own English, any drawn that isn't from the tables, found
   and listed.
4. **T4, the translator's tools**: two new commands of the awe tool.
   `translation-export` writes a pack's tables with every line in English and nothing
   translated; `translation-check` reports what is untranslated, out of
   date, too wide for its box in the font it's drawn in, or in letters
   the font lacks.
5. **T5, the launcher**: a language list in the Mods window, the pack's
   progress shown with it, and a pack added as a mod is.
6. **T6, Central European letters**: a font in the pack, named by
   `Text/fonts.txt`'s rows (a mod's change to that table), drawn in
   Calisto MT's place; or Reluva drawing a missing letter from a
   fallback font, if that looks right.
7. **T7, acceptance with the real game**: a made-up translation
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
`game/scene_interface.cpp`, `DialogueTables::translation`). The
original program does so for its window's title (`0x4017c0`); that it
does for the rest is likely, not yet confirmed.
Filling those columns is enough for a translation, without replacing
whole tables, whose other columns are the game's scripts.

| Where | What | Translation column read by Reluva |
|---|---|---|
| `Text/Dialogue/` (17 tables) and `Text/Movies/` (23) | 3,405 spoken lines, 44,122 words: the dialogue box and the movies' subtitles | yes (*Line Translation*) |
| `Text/itemlist.txt` | 150 items: a description, an examined one and a flipped one | yes |
| `Text/Scrapbook/` (9 tables) | the journal: suspects, clippings, timetable, instructions | yes |
| `Text/interface.txt` | 57 strings of the menus and boxes, the window's title | yes |
| `Text/navigation.txt` | 60 exits' labels (*To Salon Car*) | no: Reluva doesn't read the table at all, to be looked into |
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
Croatian and Turkish need a font with those letters in Calisto MT's
place.

## Used by

Planned for the `awe` engine first
([Murder on the Orient Express](../engines/awe/games/motoe/README.md)).
