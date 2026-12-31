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
- What the player is shown when a quest changes, and how the journal's
  screen lists the quests, aren't traced.

## In Reluva

- `World` keeps each quest's state by its tag, case ignored:
  `journalState`, `setJournalState` and `removeJournalState`, with the
  three routines. A line's quest is set as an entry is said, or as a
  reply is given, as `AddJournalQuestEntry` without its override
  *(guessed)*. Setting the state it already has changes nothing
  *(guessed)*.
- Each change is logged, `journal: end_attack at 10`.
- The journal isn't saved with the game yet, nor shown: there's no
  journal screen, nor a message when it changes. The experience a quest
  gives isn't given.
- `odyssey.unit.conversations` sets a quest by a line of a conversation
  built in the test, and raises, refuses to lower, lowers when asked and
  takes out another ([TESTING.md](../TESTING.md)).

## Sources and checks

- *(published)*: the comments in `nwscript.nss` on the three routines,
  and BioWare's description of the conversation format's `Quest` and
  `QuestEntry`.
- *(confirmed)*: `global.jrl` and the conversations read with `odyssey
  gff`, every line's quest and entry looked up in the journal.
- *(guessed)*: the rest, not traced in the program.

## Open questions

- Whether a line's quest is set as it's said, or once it's finished.
- What the player sees when a quest changes, and how a finished quest is
  shown.
- How `GetJournalQuestExperience` and the entries' `XP_Percentage` give
  experience.
