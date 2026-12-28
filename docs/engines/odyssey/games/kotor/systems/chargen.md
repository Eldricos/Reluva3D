# Knights of the Old Republic: character creation

> **Status:** partial · **Code:** `src/engines/odyssey/kotor/chargen.h` · **Checked against:** `swkotor.exe` read as a file, the 1.0 release's `classes.2da`, `skills.2da` and `dialog.tlk`, and the game's manual · **Confidence:** the abilities from the code, the skills guessed

## Overview

A new game starts with the player's character made in a run of screens
([gui.md](../formats/gui.md)): the class, from Soldier, Scout and
Scoundrel, each male or female (`classsel`); Quick or Custom
(`qorcpnl`); the portrait (`portcust`); then, for Custom, the abilities
(`abchrgen`), skills (`skchrgen`) and feats (`ftchrgen`); and the name
(`name`). The manual (pages 21 to 23) names the three classes, says Jedi
classes come later in the game, and gives each class's traits; it gives
no figures.

## How it works

### Classes

`classes.2da`'s rows 0 to 2 are Soldier, Scout and Scoundrel, with
`playerclass` 1 and `spellcaster` 0; the other rows with `playerclass`
1 are the three Jedi classes and Minion, a copy of Soldier. Each row
gives the class's name and description strrefs, its hit die (10, 8 and
6, as the manual's vitality a level), `skillpointbase` (2, 6, 8), its
recommended scores (`str` to `cha`) and `skillstable`, the prefix of
its two columns in `skills.2da`: `sol_class` marks a class skill with 1,
`sol_reco` numbers the skills in the order Recommended raises them, with
`****` for one it leaves out.

### Abilities

A new character has 30 points to spend (0x643e79 sets them) and every
score starts at 8. The screen lists them Strength, Dexterity,
Constitution, Intelligence, Wisdom, Charisma (Recommended fills them in
that order from the class's columns, 0x6f1d63).

- **Raising** a score from *s* costs 1 point up to 13, 2 at 14 and 15,
  and 3 from 16 (0x6f14b0). With too few points nothing changes and
  nothing is said (0x6f2f5e). At 18 it says 42181, "Attribute scores
  cannot be raised above 18 during character generation." (0x6f2ef4).
- **Lowering** a score to *s* gives back what raising it from *s* cost
  (0x6f1460). At 8 it says 42180, "Attribute scores cannot be reduced
  below 8." (0x6f2d07).
- The minus button is greyed at 8 and the plus at 18 (0x6f2a99).
- At a level-up the same screen gives 1 point every 4 levels, each
  costing 1 (0x6f2b92, 0x6f14b0's other path) *(from the code)*.

Each class's recommended scores cost the 30 exactly *(confirmed: the
game-files test's `menus` step)*. An ability's modifier is half its
difference from 10 rounded down, d20's rule *(published)*.

### Skills

How many skill points a new character has, and what a rank costs, is
worked out in the program's five encrypted pages (0x6f3000 to 0x6f7fff,
[REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-encrypted-pages)),
which can't be read as a file: the skill screen's code reads the class's
`skillpointbase` at 0x6f39e4, inside them.

## In Reluva

- `creationClasses()` (`kotor/chargen.h`) reads the three classes, their
  class skills and recommended skills.
- `AbilityPoints` buys the scores as the program does, with its
  complaints' strrefs, and `recommend()` sets a class's.
- `SkillPoints` buys skill ranks, and `recommend()` spends them in the
  class's order. **What's guessed:** the points, `skillpointbase` plus
  the intelligence's modifier, at least 1 (2 for a recommended Soldier,
  8 for a Scout and 10 for a Scoundrel); a class skill's rank costing 1
  and another's 2; and at most 4 ranks in a class skill and 2 in
  another.
- Not yet: the screens, the feats, the portraits, the name, and the
  character that comes of them.

## Sources and checks

- **Where the facts come from:** `swkotor.exe` read as a file, at the
  addresses above; the 1.0 release's `classes.2da`, `skills.2da` and
  `dialog.tlk`; the manual, `docs/KotOR Manual.pdf` in the install.
- **How it was checked:** `odyssey.unit.chargen` with tables of the
  game's shape; the game-files test's `menus` step reads the game's two
  tables and checks every class's recommended scores cost the 30. Not
  yet set beside the game's own screens.

## Open questions

- How many skill points a new character has, what a rank costs, and how
  many ranks a skill can have: the numbers on the original's skill
  screen for each class would settle them.
- Where the program takes the three classes from: rows 0 to 2, or its
  own list.
