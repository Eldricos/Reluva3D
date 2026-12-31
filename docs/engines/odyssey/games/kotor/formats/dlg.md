# Knights of the Old Republic: conversations (`.dlg`)

> **Status:** partial · **Code:** `src/engines/odyssey/formats/dlg.cpp` · **Checked on:** US 1.0, all 1,167 DLG files (1,043 names) · **Confidence:** confirmed unless marked

## Overview

A conversation is a [GFF](gff.md) of kind `DLG `, version `V3.2`, resource
type 2029. It holds the lines the other side says, its *entries*, and
the player's, its *replies*. Each line links to the lines that may come
after it: an entry to replies, a reply to entries. Each link has a
script that must say true for the link to be taken *(published)*. The
conversation starts at the first of its starts whose script says true
*(published)*.

- 1,167 files of 1,043 names. 32 are in `data/templates.bif`, the
  conversations not bound to one module, such as `banter` and
  `g_cheatbot`. The other 1,135 are in the modules' RIMs.
- A creature's, door's or placeable's blueprint names its conversation
  in `Conversation` ([objects.md](../systems/objects.md)).
- Every file holds every field the program reads, save those listed under
  [Fields some files leave out](#fields-some-files-leave-out).
- Every link leads inside its list. Over the 1,167 files there are 24,339
  entries, 27,465 replies, 3,816 starts and 68,521 links. Of those links,
  20,533 are second ways to a line (`IsChild`), as `odyssey formats`
  counts them.

## Layout

The counts below are over the 1,043 names, each read once.

### The conversation

The root struct, read by 0x5a25b0 *(from the code)*:

| Field | Type | What it is |
|---|---|---|
| `EntryList` | list | The entries: [a line](#a-line) each |
| `ReplyList` | list | The replies: [a line](#a-line) each |
| `StartingList` | list | The starts, in the order they're tried: [a link](#a-link) each, into the entries |
| `EndConversation` | resref | Run when the conversation ends *(published)*; set in 85 |
| `EndConverAbort` | resref | Run when it's broken off *(published)*; set in 74 |
| `Skippable` | byte | Whether its lines can be skipped *(inferred)*: 1 in 979, 0 in 64 |
| `ConversationType` | int | 0 a conversation (670), 1 a computer's screen (102), 2 another kind (132) *(inferred)* |
| `ComputerType` | byte | 1 in 8: `dan15_compb`, `dan15_compw` and the six `k_sta_gen_*` droids, all of type 1 |
| `CameraModel` | resref | Set in 22 |
| `AmbientTrack` | resref | Music played under it *(guessed)*; set in 17 |
| `VO_ID` | string | The folder its voices are in: `nm45adc01001000_` is in `streamwaves/m45ad/c01001`, the module's folder and then this *(inferred)*; set in 806 |
| `AnimatedCut` | byte | 1 in 20: an animated cut-scene ([conversations.md](../systems/conversations.md#animated-cut-scenes)) |
| `OldHitCheck` | byte | 1 in 23 |
| `UnequipItems` | byte | 1 in 30 |
| `UnequipHItem` | byte | 1 in 20 |
| `StuntList` | list | Participants' models swapped for the conversation *(inferred)*: `Participant`, a tag, and `StuntModel`, a resref. In 22 files |
| `DelayEntry`, `DelayReply` | dword | 0 in all |
| `NumWords` | dword | A word count, 0 to thousands; not read for play *(guessed)* |

Type 2 sets a flag of its own at +0x110 as it's read (0x5a2837), and type 1
takes the computer screen's way (0x5a29a8) *(from the code)*. Type 1's
files are the computers, consoles and droids you work through a menu
(`end_comp01`, `end_securitycomp`, `k38b_plc_console`), so type 1 is the
computer's screen *(inferred)*
([conversations.md](../systems/conversations.md#computers)). Type 2's are ordinary people (`dan13_vrook`,
`dan13_juhani`, `dan15_bastila`); what sets them apart is open.

### A line

An entry or a reply, read by 0x59f0c0, with its camera read by 0x59e570
*(from the code)*:

| Field | Type | What it is |
|---|---|---|
| `Speaker` | string | Entries only: the tag of who says it; "" the conversation's owner *(published)*. Set in 5,095 of 22,572 entries |
| `Listener` | string | The tag of who it's said to; "" the player *(inferred)* |
| `Text` | localized string | Its text, by string reference into [the talk table](tlk.md) in every line |
| `Script` | resref | Run as it's said *(published)*; set in 3,678 entries and 2,219 replies |
| `VO_ResRef` | resref | Its voice-over; set in 18,999 entries and 18,038 replies |
| `Sound` | resref | Its voice, in place of `VO_ResRef`; set in 6,714 entries and 1 reply |
| `SoundExists` | byte | 0 to 3; 0 when neither `Sound` nor `VO_ResRef` is set |
| `Delay` | dword | Seconds to wait before the next line; 0xffffffff, in 21,396 entries and 24,386 replies, for as long as its voice or text takes *(inferred)* |
| `WaitFlags` | dword | 0, 1, 8 or 9 |
| `Comment` | string | The writer's note |
| `Quest`, `QuestEntry` | string, dword | A journal entry set as it's said: its tag and its number *(published)* |
| `PlotIndex`, `PlotXPPercentage` | int, float | The experience it gives: a row and a share of it *(inferred)*. −1 and 1 in all but 109 entries and 13 replies |
| `CameraAngle` | dword | 0 to 6; 6, in 3,034 entries and 407 replies, is a placed camera, one of the GIT's `CameraList` ([conversations.md](../systems/conversations.md#cameras)) |
| `CameraID` | int | The placed camera's number, kept only when `CameraAngle` is 6 (0x59e6b7) *(from the code)*, which is the only time the files set it |
| `CamHeightOffset`, `TarHeightOffset` | float | Metres added to the height the camera stands at and the one it looks at (0x6b689b, 0x6b6772) ([conversations.md](../systems/conversations.md#cameras)) *(from the code)* |
| `CameraAnimation` | word | The camera model's animation, 1200 to 1274, named as [conversations.md](../systems/conversations.md#animated-cut-scenes) says; set in the 224 lines whose `CameraAngle` is 4 |
| `CamVidEffect` | int | −1, or 0 in 39 entries |
| `CamFieldOfView` | float | Degrees; 0 or less, or no field, is the camera's own, kept as −1 (0x59e69f) *(from the code)* |
| `FadeType` | byte | 0, 1, 3 or 4 |
| `FadeDelay`, `FadeLength` | float | Seconds |
| `FadeColor` | 3 floats | Black, or white in 3 entries |
| `AnimList` | list | Animations played as it's said: `Participant`, a tag, and `Animation`, a word |
| `RepliesList` (entries) | list | The replies that may follow: [a link](#a-link) each |
| `EntriesList` (replies) | list | The entries that may follow: [a link](#a-link) each |

An entry with no replies ends the conversation *(published)*: 985 entries
have none. A reply with no entries ends it too: 3,208 replies have none.

#### Animations

An `Animation` from 10,000 up is the program's own animation number, as
[animations.md](../systems/animations.md) gives them. 10040 is
`tlkforce` and 10042 `tlksad`, the commonest, with 872 and 470 uses
*(inferred)*. 2,622 of the 4,032 uses are numbers a script's animation
reaches. The rest are 35 to 70, 1200 to 1274 and 2000, and program
numbers no script's reaches, such as 10148 (79 uses) and 10001 (39);
what those name is open.

`Participant` is never empty. `OWNER`, in 1,295, and `PLAYER`, in 571,
name the conversation's two sides; no object is tagged either
*(inferred)*. The rest name a tag, as `Bastila` (142) and `Carth`
(104) do.

In Reluva, each animation of a number a script's reaches plays once, at
its own speed, as the line is said *(guessed)*. One for an object not
found, or for any other number, is passed over.

### A link

A start, or a line's link to one that may follow it:

| Field | Type | What it is |
|---|---|---|
| `Index` | dword | Into the entries for a start or a reply's link, into the replies for an entry's |
| `Active` | resref | The script that must say true for it to be taken; "" for always *(published)* |
| `IsChild` | byte | Links only: 1 for a second way to a line *(published)* |
| `LinkComment` | string | Links only: the writer's note on a second way |

A second way is a link to a line that a first way already reaches. It is
shown with its own note, not with the line's own fields *(published)*.
Of the 19,523 second ways over the 1,043 names, 278 lead to a line that
no first way reaches.

### Fields some files leave out

These go missing in some files:

- `ConversationType`, `AmbientTrack`, `UnequipItems`, `AnimatedCut`,
  `UnequipHItem`, `ComputerType` and `OldHitCheck`, in older files.
- A line's `PlotIndex`, `PlotXPPercentage`, `QuestEntry`, its fade's
  times and colour, and its camera fields other than `CameraAngle`.

The program reads each one it leaves out as 0 (0x59f290 and on) *(from
the code)*, except two:

- `CamVidEffect`, which it reads as −1.
- `CamFieldOfView`, which is −1 when missing, as above.

### The voice

A line's voice is its `Sound`. If that's "", it's its `VO_ResRef`
instead. If both are "", `SoundExists` is set to 0 (0x59f3dd to
0x59f40d) *(from the code)*. Either is opened as a voice stream, by the
path [resources.md](resources.md) gives. A name of 16 characters
starting `n`, whose second isn't `_`, lies two folders down: Trask's
`nm01aatras02000_` is `streamwaves/m01aa/tras02/`.

Over the 1,043 names, by that rule:

| | Name a voice | Found | Not found |
|---|---|---|---|
| Entries | 20,275 | 19,219 | 1,056 |
| Replies | 18,039 | 1 | 18,038 |

The player isn't voiced, so their replies' names lead nowhere. Many
entries not found are computers' lines, such as `man26_bigcomp`'s. Some
entries' `VO_ResRef` names a file at `streamwaves`' top while their
`Sound` names the one played, as Trask's lines do *(confirmed)*.

## In Reluva

`Dialog::read` reads a DLG tree into its entries, replies, starts and
stunts, with the root's fields, the same defaults as above. It refuses a
GFF of another kind, and a link or start leading past its list.
`odyssey formats` reads every DLG it finds and counts what's in them on
its `dlg:` line. That count is checked by the game-files test's `formats`
step and by `odyssey.unit.conversations` ([TESTING.md](../TESTING.md)).

## Sources and checks

- The fields, their types, and which files hold them come from the
  1,043 files read by `odyssey gff`, and the 1,167 read by `odyssey
  formats` *(confirmed)*.
- The fields the program reads, and its defaults, come from its reader at
  0x5a25b0, 0x59f0c0 and 0x59e570 *(from the code)*.
- What a start, a link's script, an entry's speaker, the end scripts, the
  journal fields ([journal.md](../systems/journal.md)) and the second
  ways mean: BioWare's description of the
  Aurora engine's conversation format, written for Neverwinter Nights,
  whose files share these fields *(published)*.

## Open questions

- What conversation type 2 changes.
- What `Animation` numbers below 1000 and 2000 name: 35 to 70, and
  2000. 1200 to 1274 are the cut-scenes'
  ([conversations.md](../systems/conversations.md#animated-cut-scenes)).
- What `WaitFlags`, `FadeType`, `CamVidEffect`, `SoundExists`,
  `ComputerType` and the two unequip fields do in play, and how
  `OldHitCheck`'s camera tests what it can see.
