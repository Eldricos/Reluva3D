# Star Trek: Starfleet Command II: campaign databases (`.sds`)

> **Status:** partial · **Code:** `src/engines/sfc/formats/campaign_database.cpp` · **Checked on:** English retail 1.0 (400 databases from played campaigns) · **Confidence:** confirmed unless marked

## Overview

A campaign's state: `MetaAssets/db/Sfc2Spd.sds` in the game's folder,
and a copy in each save (`MetaAssets/db/saves/<name>/`), which LOAD GAME
copies back ([hosting.md](../systems/hosting.md#its-missions)). It holds
the Dynaverse's hexes (copied from the era's map, [mvm.md](mvm.md)), its
characters (the player and the computer's captains), their ships, the
news, the campaign's settings and the mission matcher's state.

Reluva reads only the player's character, to show or change the
prestige and the next story mission: a save can then start at any
mission of the story, rather than replaying the ones before it.

## Layout

Little-endian. The file starts with `SDS0` and two words *(seen, not
traced)*, then records one after another. Each record:

| Field | Size | Meaning |
|---|---|---|
| word | 4 | differs from record to record *(seen, not traced)* |
| size | 4 | the record's bytes from this field on |
| size | 4 | the same again |
| length | 4 | of the class name |
| class name | length | the record's C++ class as Visual C++ names it: `.?AVtServCharacter@@` |
| body | to the end | the class's fields |

The classes in a played Federation campaign: `tShip` (1,386),
`tServCharacter` (694), `tMetaMapHex` (420, one a hex), `tNewsStory`,
`tNotify`, and one each of `tCampaignInfo`, `tTurn`, `tMetaMapDesc`,
`tPoliticalTensionMatrix`, `tMissionMatcherRelayS` and `tMapRelayS`.

### A character (`tServCharacter`)

Strings are a length word then the letters, no terminator. After some
words holding the record's ID (the database's tag, 0x09b6b291, and a
number) *(seen, not traced)*, in order:

- the ship's class (`F-BB`), `1.0` as a float, the ship's name;
- a word (1 seen), the commander's name ("Player" for the player);
- prestige, a word;
- more words and a `JE\` marker *(seen, not traced)*;
- the commander's name again, two zero words;
- **the next story mission:** the script's name without `.scr`
  (`Uni_2Promises`), then a word, 350, 400 or 450 seen. The story
  scripts keep a name and 350 side by side to hand over when won *(seen,
  not traced)*; Desecration, lost, left `Uni_2Dance` and 400 *(seen, not
  traced)*. The word is the chance in 1,000 that a move offers that
  mission ([scr.md](scr.md#how-a-story-mission-is-offered)) *(from the
  code)*. Forfeiting the mission empties it: length 0, then 0.

The player's record is the one character whose next-mission field
holds a name or is empty; the computer's captains have none there, as
the 400 databases had one each *(inferred)*. `tCampaignInfo` holds
"Player" too, with 0, 800 and `Uni_1Peace`: the campaign's
`TriggerPrestige` and `TriggerMission` from its `.mct`
([settings.md](settings.md)), not the player's state.

### A ship (`tShip`)

Offsets from the record's start (its first word):

| Offset | Size | Meaning |
|---|---|---|
| 32 | 4 | the ship's id |
| 45 | 4 | the id of the character that owns it; 0 for the shipyards' stock |
| 50 | 4 | the empire, 6 for the ISC *(seen, not traced)* |
| 54 | 4 | the class type, in `Economy.gf`'s order of `eClassType`: 3 a frigate, 9 a heavy battlecruiser, 11 a dreadnought *(inferred)* |
| 58 | 4 | the BPV (220 for an I-CC), then the same again |
| 66 | | the class (`I-CC`) and the ship's name, each a length and its letters |

A word follows the name. In the ISC save it was 0x32 in every stock
ship and 0x31 in every owned one; in a Federation save it was 0x219 in
the player's ship and 0x21C in a computer captain's, and it rises
through the file *(seen, not traced)*. It may be the turn the ship was
made or last changed *(inferred)*. The rest holds the systems' state
*(seen, not traced)*.

The ships nobody owns are the shipyards' stock, in runs of ids by
empire. The ISC's seven were the first seven rows of the ISC shipyard,
in the same order. The rows after them weren't in the file.

### Changing it

A longer or shorter mission name moves the rest of the file: both size
words change by the difference, and nothing else in the file points
into it. The game loaded every save changed this way.

A ship's record can be replaced by another's of a different length in
the same way. A copy of a computer captain's I-DN, given a stock ship's
id and owner, was listed only once the word after its name was 0x32.
It was listed with its own BPV and price. A copy given the player's
ship's id and owner joined the fleet as the player's ship. The class
named in the player's record (`tServCharacter`) was changed to match,
with its sizes 1 smaller. This was done by a script outside Reluva.

The record's first word has to be the replaced record's, not the
copied one's (0x16 in the Federation player's ship, 0x01 in stock
ships). With the copied one, a Federation save with the player's F-SCS
replaced by a copy of an F-BB stopped loading with `tOutOfBounds`; with
the old word kept, it loaded and the player had the battleship
*(confirmed)*.

The name is honoured only for scripts in the campaign's `.mct`: the
Federation's (`ISC-Fed.mct`) lists 22 story missions, `Uni_1Peace` to
`Uni_X5M2Sake`; Interceptor (`Uni_X2M1Interceptor`), only in the
Gorn's, Klingons', Lyrans' and Mirak's, gave a Patrol in its place (its
player's side can't be the Federation: [scr.md](scr.md#its-sides)). And
it is offered only when the mission matcher chooses it: from the
battleship's save at Promises to Keep, Nor Iron Bars A Cage, J'Accuse
and The Grim Resolve were offered on the second move, as Promises was,
but Temple In The Sky and Thief were offered on none of the moves
tried; Temple was offered from the save in its own story place, on the
fourth move ([battle.md](../systems/battle.md#a-stronger-ship-before-the-story)).
Their specs ask for no particular hex, as no story mission's does
([scr.md](scr.md#where-it-may-be-played)), so why isn't known.

## In Reluva

- **Reading it:** `CampaignDatabase`
  (`src/engines/sfc/formats/campaign_database.h`): the player's
  commander, prestige and next story mission, each one changeable, the
  rest of the file kept byte for byte.
- **Commands:** `reluva-tool sfc campaign <save folder or .sds>` shows
  the player's prestige and next story mission in every `Sfc2Spd.sds`
  under the folder (the game's and each save's); `-mission <script>
  [number]` names a mission (`.scr` may be given; the number 350 unless
  given) and `-prestige <n>` sets the prestige, written back to each
  file.

## Sources and checks

- **Where the facts come from:** the databases of campaigns played in
  the hosted game, compared before and after a mission, a purchase and
  a forfeit; the campaigns' `.mct` files.
- **How it was checked:** all 400 databases from the campaigns played
  read, each with one player's record: 338 naming a story mission with
  350 or 450, 62 none. Saves changed with the command and loaded in the
  game, each mission offered as above.
- **Unit test:** `sfc.unit.formats` (campaign database): a database
  built in the test with two characters and another record, its
  prestige and mission changed (the file 2 bytes longer, then the same
  as one built with them), the mission emptied, a file with no player.

## Open questions

- The file's header words, each record's first word, and the rest of a
  character's fields.
- What the number after the mission name does.
- Why the matcher didn't offer Temple In The Sky or Thief when named.
- What a ship's word after its name means, and the rest of its fields.
