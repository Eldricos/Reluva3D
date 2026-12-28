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

### The screens

- **The class** (`classsel`): six buttons, `BTN_SEL1` to `BTN_SEL6`,
  each with a 3D model of the class (`3D_MODEL1` to `3D_MODEL6`). The
  program's table at 0x799444 gives each button 8 bytes: the class, the
  sex (0 for the first three, 1 for the last three), another byte, and
  the description's strref: 32109 (Scoundrel's), 32110 (Scout's) and
  32111 (Soldier's) for the first three, then the same in the reverse
  order. Its class bytes are 0 in the file, so they're filled in as the
  program runs; by the descriptions the buttons are a male Scoundrel,
  Scout and Soldier, then a female Soldier, Scout and Scoundrel
  *(inferred)*. Over a button `LBL_CLASS` shows 646 "Male" or 647
  "Female" and the class's name, and `LBL_DESC` its description
  (0x6d64c0). Each button takes a random portrait of its sex from
  `portraits.2da`'s rows with `forpc` 1, no two the same (0x6d7400);
  there are 15 of each.
- **The summary** (`maincg`), with a panel on its right: `qorcpnl`
  offers Quick Character (239) and Custom Character (240); `quickpnl`
  has the steps Portrait, Name and Play; `custpnl` Portrait,
  Attributes, Skills, Feats, Name and Play.
- **The portrait** (`portcust`): its arrows go through the portraits of
  the character's sex.
- **The abilities** (`abchrgen`), **skills** (`skchrgen`), **feats**
  (`ftchrgen`) and **name** (`name`), each with OK and Cancel; the
  abilities and skills with Recommended, the name with Random Name.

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
- `CharacterCreation` (`game/chargen_menu.h`) runs the screens from
  the main menu's New Game: a class chosen, Quick or Custom, then each
  step's screen, to Play, which gives the character made. A Quick
  Character takes the class's recommended scores and skills. Cancel on
  the class screen goes back to the main menu.
- **What's guessed:** the screens on black, centred as 640 x 480 ones;
  only the next step, or one done, can be chosen, and choosing one again
  undoes those after it; a step done is drawn lit; a name is needed, at
  most 24 printable characters, with a caret after it; the summary's
  vitality (the hit die and Constitution's modifier) and defence (10
  and Dexterity's); a level-up's old and new values hidden.
- Not yet: the class screen's and summary's 3D models (with creatures,
  in phase 8), the feats (the screen opens and OK goes on), the ability
  and skill descriptions, the limits' messages, Random Name, and the
  game starting with the character: Play shows the first module's
  loading screen ([loading.md](loading.md)).

## Sources and checks

- **Where the facts come from:** `swkotor.exe` read as a file, at the
  addresses above; the 1.0 release's `classes.2da`, `skills.2da` and
  `dialog.tlk`; the manual, `docs/KotOR Manual.pdf` in the install.
- **How it was checked:** `odyssey.unit.chargen` with tables of the
  game's shape; the game-files test's `menus` step reads the game's two
  tables and checks every class's recommended scores cost the 30, and
  makes a Quick Character by clicks; the screens drawn with
  `reluva-tool odyssey mainmenu ... click:<x>,<y> type:<text>` and
  looked at. Not
  yet set beside the game's own screens.

## Open questions

- How many skill points a new character has, what a rank costs, and how
  many ranks a skill can have: the numbers on the original's skill
  screen for each class would settle them.
- Where the program takes the three classes from: rows 0 to 2, or its
  own list; and which button is which class.
- What the program draws behind the screens, and how the steps are
  chosen and shown done.
