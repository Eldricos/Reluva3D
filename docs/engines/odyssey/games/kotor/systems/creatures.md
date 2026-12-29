# Knights of the Old Republic: how creatures look

> **Status:** partial · **Code:** `src/engines/odyssey/render/area.h` (`Area::creature`) · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `appearance.2da`, `heads.2da`, `portraits.2da` and texture packs · **Confidence:** the body's and texture's names from the code; the player's appearance from the code, its class bytes inferred

## Overview

A creature's look is a row of `appearance.2da`: its body model and
texture, chosen by the creature's body and texture variations, and its
head, a row of `heads.2da` put on the body's `headhook`. The player's
row comes from their portrait and class.

## How it works

### The body and its texture

0x694160 makes a creature's body model's and texture's names from its
row and two bytes, the body variation and the texture variation
*(from the code)*:

- The body variation is kept to 1 to 10 and taken as a letter, A to J
  (0x6941a2 to 0x6941fb). The model is the row's `Model<letter>`
  column (the string at 0x74c59c is `ModelA`, its letter replaced).
- The texture is the row's `TEX<letter>` column and the texture
  variation, at least 1, in two digits (`%s%02d`, 0x74c58c): row 153's
  `texa`, `PMBALB`, and variation 1 give `PMBALB01`.
- If neither a TGA (type 3) nor a TPC (type 3007, 0xbbf) of that name is
  found, it's the column with `01` (0x694337 to 0x69438f). An empty
  column gives no texture (0x6943b5).

A model's meshes name their own texture: `PMBAL`'s four drawn meshes
name `pmbal01`. A creature's texture is drawn on them in its place, as otherwise the
texture variations would show nothing *(inferred)*.

Rows of other model types (`modeltype` F, S, L and the like: droids and
beasts) take their `race` model. A few rows name textures the game
hasn't, in either form: `Party_NPC_Zaalbar`'s `P_Zaalbar01` (only
`p_zaalbar02` is in the packs) and `Sith_Soldier_02`'s
`N_SithSoldier0201`.

### The head

The row's `normalhead` is a row of `heads.2da`, whose `head` is the
head's model, put on the body's `headhook`; row 46 is `PMHB01`. The
other columns, `headtexe` to `headtexvvve`, are the head's textures as
the Dark Side shows on it, by their names, `D1` to `D3` *(inferred)*.

### The player

Each portrait of `portraits.2da` that's `forpc` names three rows of
`appearance.2da`: `appearance_s`, `appearancenumber` and
`appearance_l`, a small, middling and large body of the same person
(row 28, `po_pmhb1`, names `P_MAL_B_SML_01` to `P_MAL_B_LRG_01`, 151 to
153). Character creation takes the column by the class: 0 the large, 1
the middling, 2 the small, anything else the middling (0x6d7462 to
0x6d7568) *(from the code)*. By classes.2da's rows, a Soldier's body is
large, a Scout's middling and a Scoundrel's small *(inferred: the class
byte at 0x799444 is filled as the program runs, chargen.md)*.

## In Reluva

- `Area::creature` (`render/area.h`) makes a creature from its row and
  variations as above; a GIT's creatures are made from their UTC's
  `Appearance_Type`, `BodyVariation` and `TextureVar`, and stand in
  `pause1`. When neither name of the texture is found, the model's own
  are drawn *(guessed)*.
- `SceneModel::draw` takes `DrawOptions::texture` in place of each
  textured mesh's own; the head keeps its own.
- After the loading screen, the player stands where the module's IFO
  puts them, facing its way, with their portrait's body for their class,
  in the body's first variation and texture, as the Endar Spire starts
  them out of their armour *(guessed until equipment is worn, in
  phase 10)*, at rest in `pause1`, running as they move
  ([moving.md](moving.md)).

## Sources and checks

- **Sources:** `swkotor.exe` read as a file (0x694160, 0x6d7462,
  0x799444); the game's files above.
- **How it was checked:** `odyssey.unit.chargen` checks the class's
  column; every module's area loaded by the game-files test's `areas`
  step, with no texture not found that wasn't before; the player drawn in
  the Endar Spire with `reluva-tool odyssey mainmenu ... key` and looked
  at. Not yet set beside a screenshot of the game.

## Open questions

- What the program does when neither texture is found.
- How the program takes a model of a type other than B, and the head's
  Dark Side textures.
- What the player wears as the Endar Spire starts.
