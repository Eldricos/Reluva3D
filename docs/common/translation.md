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

Nothing of it yet: what is below is the plan. What Reluva already does,
for Orient Express, is show a table's Translation cell in place of the
English, as [Sources and checks](#sources-and-checks) says, so a mod
that replaces a table with its Translation cells filled translates
that table today, undoing any other mod's change to it.

### The plan

The rounds of the first phase, each tested with synthetic data, then the
real game:

1. **T1, audit** (done: [Sources and checks](#sources-and-checks)).
2. **T2, the pack** (next): a translation pack as a kind of mod, with a
   `reluva.mod.ini` naming its game and language. It holds UTF-8 tables
   of `file`, `key`, `column`, the English and the translation. A
   profile chooses at most one language per game, above its mods. The
   pack is read and checked: every key known, the English it was made
   from still the game's (else *out of date*), and its letters drawn by
   the fonts the text uses.
3. **T3, Orient Express's text**: the tables' Translation cells filled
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
