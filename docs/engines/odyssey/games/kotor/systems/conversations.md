# Knights of the Old Republic: conversations

> **Status:** partial · **Code:** `src/engines/odyssey/world/conversation.cpp` · **Checked against:** the Endar Spire's opening, `m01aa_c01`, and every module started for 3 seconds · **Confidence:** published where marked, guessed elsewhere

## Overview

A conversation is a [DLG file](../formats/dlg.md) played between its
*owner* and the one it's *with*, most often the player. Its scripts run
as the owner. It starts by one of these:

- `ActionStartConversation(oObjectToConverse, sDialogResRef, ...)`,
  queued as the owner's action. `sDialogResRef` "" is the owner's own,
  its template's `Conversation` ([objects.md](objects.md)).
- `BeginConversation(sResRef, oObjectToDialog)`, at once.

The Endar Spire opens with one. The area's `OnEnter`, `k_pend_area01`,
holds code for Trask that queues
`ActionStartConversation(GetFirstPC(), "m01aa_c01")`, with
`bIgnoreStartRange` true *(confirmed)*.

## How it works

- **The start.** The starts are tried in order. The first whose script
  says true, or that has none, is taken; the scripts after it aren't
  run *(published)*. If none is taken, there's no conversation.
- **An entry.** It's said by the creature or placeable its `Speaker`
  tags, or by the owner if that's "". It's said to the one its
  `Listener` tags, or to the one the conversation is with *(published)*.
  Its `Script` runs as it's said *(published)*. Each of its replies'
  links is then tried in order; those whose script says true are the
  replies the player may give *(published)*.
- **A reply given.** Its `Script` runs. Then its links are tried in order,
  and the first entry whose link says true is said next *(published)*.
  If none is, or the entry had no replies to give, the conversation
  ends.
- **The end.** Ending runs `EndConversation`; breaking off runs
  `EndConverAbort` instead *(published)*.
- **To scripts.** While a conversation goes on, `GetPCSpeaker` is the
  one it's with *(published)*. `GetIsInConversation` is true of its
  owner, of the one it's with, and of its line's speaker and listener
  *(guessed)*.

### The Endar Spire's opening

`m01aa_c01`'s four starts choose Trask's first words by the player's
class (`GetLevelByClass`) and gender (`GetGender`) *(confirmed)*:

| Start's script | Who it's for | Entry |
|---|---|---|
| `k_pend_bedtal` | a male soldier | 14 |
| `k_pend_bedmed` | a male scout or a female soldier | 9 |
| `k_pend_bedsml` | a male scoundrel or a female scout | 4 |
| `k_pend_bedtny` | a female scoundrel | 0 |

The names say *tall*, *medium*, *small* and *tiny*. They seem to be the
sizes of the player's body, by class and gender, which Trask's first
line fits *(inferred)*. `k_pend_cut09` runs when the conversation ends or
is broken off.

The player's gender is their portrait's `sex` in `portraits.2da`, 0 or
1, the same as the scripts' `GENDER_MALE` and `GENDER_FEMALE`
*(inferred)*. A creature's is its template's `Gender`.

## In Reluva

- `World` holds the conversation going on (`World::conversation()`): its
  DLG, owner, the one it's with, the entry it's on with its speaker and
  listener, and the replies offered. `chooseReply` gives one,
  `endConversation` ends it or breaks it off, and `startConversation`
  starts one.
- Only one goes on at a time; another asked for meanwhile isn't
  started. The start range isn't walked: the conversation starts where
  they stand *(guessed)*.
- A start's or link's script that can't be had is taken as true
  *(guessed)*. A conditional script says true when it finishes with a
  non-zero int at the bottom of its stack.
- Its lines aren't shown yet, nor its voices, cameras or animations.
  With nothing to answer it, the Endar Spire's opening stays on its
  first entry.
- The startup command (`reluva-tool odyssey startup`) plays a male
  soldier and gives the world its templates. The log shows the starts'
  scripts tried and the conversation started on entry 14, with its
  reply.
- Started for 3 seconds, the 117 modules start 21 conversations
  between them.
- `odyssey.unit.conversations` plays a conversation built in the test:
  queued by its owner, a refused start passed over, the replies its
  scripts let through, `GetPCSpeaker` and `GetIsInConversation` from a
  link's script, a reply given and the entry it leads on to, its end
  script, and one broken off ([TESTING.md](../TESTING.md)).

## Sources and checks

- *(published)*: BioWare's description of the Aurora engine's
  conversation format, written for Neverwinter Nights, and the comments in
  `nwscript.nss` on `ActionStartConversation`, `BeginConversation` and
  `GetPCSpeaker`.
- *(confirmed)*: `k_pend_area01` and the four `k_pend_bed*` scripts,
  disassembled with `odyssey ncs`, and `m01aa_c01` read with `odyssey gff`.
- *(guessed)*: the rest, not traced in the program.

## Open questions

- Where the program decides a missing condition script, and what
  `GetIsInConversation` counts as in it.
- What happens to a second conversation asked for while one goes on.
- How the start range is walked when `bIgnoreStartRange` is false.
