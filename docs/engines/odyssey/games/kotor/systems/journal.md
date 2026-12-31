# Knights of the Old Republic: the journal

> **Status:** partial · **Code:** `src/engines/odyssey/world/journal.cpp` · **Checked against:** `global.jrl` and every conversation's lines · **Confidence:** published where marked, guessed elsewhere

## Overview

The journal keeps the state of each quest the player has met, the ID of
one of its entries in [`global.jrl`](../formats/jrl.md). A quest is
put at a state two ways:

- `AddJournalQuestEntry(szPlotID, nState, bAllowOverrideHigher)` puts
  it at `nState`. It won't go to a lower state unless
  `bAllowOverrideHigher` is true, as `nwscript.nss` says *(published)*.
- A conversation's line with a `Quest` and a `QuestEntry` puts that
  quest at that entry as it's said, as the Aurora conversation format
  says *(published)*.

`GetJournalEntry` gives a quest's state, 0 if it has none, and
`RemoveJournalQuestEntry` takes it out *(published)*.

## How it works

- Over the 1,043 conversations, 772 lines name a quest. Every one names
  a quest of `global.jrl` and one of its entries *(confirmed)*. The
  Endar Spire's are `end_attack`'s.
- What the player is shown when a quest changes isn't traced.

### The screen

The in-game menu's journal tab, `BTN_JOU` on the top bar and on the
interface, opens `journal.gui`, a panel of 640 by 480 *(confirmed)*:

| Control | Place | What it holds |
|---|---|---|
| `LBL_TITLE` | (78, 87), 485 by 21 | 32178, Active Quests |
| `LB_ITEMS` | (54, 115), 269 by 261 | The quests, its rows a button of 243 by 39 at (75, 120), `dialogfont16x16`, centred |
| `LBL_ITEM_DESCRIPTION` | (324, 115), 261 by 261 | A list, `fnt_d16x16` |
| `BTN_QUESTITEMS` | (113, 378) | 32182, Quest Items |
| `BTN_SWAPTEXT` | (321, 378) | 32177, Completed Quests |
| `BTN_SORT` | (113, 410) | 32173, by Order Received |
| `BTN_EXIT` | (393, 410) | 1582, Close |

The strings after 32173 are 32174 by Name, 32175 by Priority and 32176
by Planet, so the sort button goes through those four *(inferred)*.
32177 and 32178 name the two lists, so the swap shows one, then the
other *(inferred)*.

## In Reluva

- `World` keeps each quest's state by its tag, case ignored:
  `journalState`, `setJournalState` and `removeJournalState`, with the
  three routines. A line's quest is set as an entry is said, or as a
  reply is given, as `AddJournalQuestEntry` without its override
  *(guessed)*. Setting the state it already has changes nothing
  *(guessed)*.
- Each change is logged, `journal: end_attack at 10`.
- The journal isn't saved with the game yet, nor is there a message
  when it changes. The experience a quest gives isn't given.
- The journal's screen lists the quests met, named as `global.jrl`
  names them, the first selected and lit. The words of the entry each
  is at fill the description. A quest at an entry that's an end is
  listed under Completed Quests, the others under Active Quests; the
  swap shows the other list, the title and the button changing places
  *(guessed)*. The sort goes on to the next order at each click: by
  order received, name, priority (0 first, as the Aurora journal's 0 is
  the highest, *published*) and planet (none last) *(guessed)*. A
  quest the journal lacks is shown by its tag, with no words. Quest
  Items does nothing yet, and the list doesn't scroll.
- Drawn after Trask's conversation, with `click:718,20` on the
  interface's journal button, it lists "Attack on the Endar Spire", its
  words beginning "The Endar Spire is under attack." Not set beside the
  original.
- `odyssey.unit.menus` opens the page on a layout of `journal.gui`'s
  shape: a row clicked, the four sorts, and the swap to the finished.
- `odyssey.unit.conversations` sets a quest by a line of a conversation
  built in the test, and raises, refuses to lower, lowers when asked and
  takes out another ([TESTING.md](../TESTING.md)).

## Sources and checks

- *(published)*: the comments in `nwscript.nss` on the three routines,
  and BioWare's description of the conversation format's `Quest` and
  `QuestEntry`.
- *(confirmed)*: `global.jrl`, `journal.gui` and the conversations read
  with `odyssey gff`, every line's quest and entry looked up in the
  journal; the screen's strings read with `odyssey tlk`.
- *(guessed)*: the rest, not traced in the program.

## Open questions

- Whether a line's quest is set as it's said, or once it's finished.
- What the player sees when a quest changes; how the original orders
  its lists, what the sort button does, and how a finished quest's
  words are shown.
- How `GetJournalQuestExperience` and the entries' `XP_Percentage` give
  experience.
