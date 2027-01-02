# Knights of the Old Republic: conversations

> **Status:** partial · **Code:** `src/engines/odyssey/world/conversation.cpp`, `src/engines/odyssey/game/dialog_screen.cpp` · **Checked against:** the Endar Spire's opening, `m01aa_c01`, beside two screenshots of the original at 800 by 600, and every module started for 3 seconds · **Confidence:** published where marked, guessed elsewhere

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

The four entries have no words and no voice, and each has one reply
with no words. They're silent beats, each running a script, such as
`k_pend_rumble01` on entry 14 *(confirmed)*. It's an animated cut-scene,
in which the player wakes on the bunk
([Animated cut-scenes](#animated-cut-scenes)). Trask speaks in the next
conversation, which `k_pend_cut09` queues: entry 55 of it is "We've been
ambushed by a Sith battle fleet!", with two replies.

The player's gender is their portrait's `sex` in `portraits.2da`, 0 or
1, the same as the scripts' `GENDER_MALE` and `GENDER_FEMALE`
*(inferred)*. A creature's is its template's `Gender`.

### The screen

`dialog.gui` lays out one panel, 544 by 100, at (48, 378) of 640 by 480.
`LBL_MESSAGE`, the line, and `LB_REPLIES`, the list of replies, both
sit at its top left, so the program places them itself *(confirmed)*.

- **The bars.** The area shows in a band 3/7 of the window's width
  high, with black bars above and below it. The program multiplies the
  width by −0.428571 (0x74d69c) and truncates the product (0x6f56cc,
  0x6a5a68) *(from the code)*. At 800 by 600 that's 342 rows, between
  bars of 129. The original's screenshots have the same *(confirmed)*.
- **The panel.** Its top is the bottom bar's top, (height + 342) / 2;
  its left is a margin from each side, and it's 100 high (0x6a5a7b to
  0x6a5a9c) *(from the code)*. The margin is the layout's own 48: the
  replies begin 16 to the right of it, at 64, as the list's rows do
  *(seen, not traced)*.
- **While the line is said,** it shows centred in the bottom bar, and
  there are no replies *(seen, not traced)*.
- **Then** the line moves to the top bar, centred, its last row near the
  bar's foot. The replies are listed in the bottom bar, numbered from 1,
  one under another, with the first highlighted *(seen, not traced)*.
- **The colours.** The line and the replies are blue, about (0, 166,
  247); the highlighted reply is yellow, about (247, 252, 0) *(seen,
  not traced)*. The program copies its colours from two it keeps at
  0x799164 and 0x7991b8. It sets them as it runs, so the file doesn't
  hold their values *(from the code)*.
- **The font.** The original draws `fnt_d16x16`, mixed case and bold
  *(seen, not traced)*.

### Cameras

A line's `CameraAngle` says what it's seen through. Over the 1,043
names, entries and replies together: 0 in 41,848, 1 in 1,799, 2 in
267, 3 in 253, 4 in 224, 5 in 40 and 6 in 3,441. The program reads a
line's camera fields as it begins (0x59e570, called at 0x5a29c9 and
0x5a2c32) *(from the code)*.

The camera is chosen at 0x62a889 *(from the code)*:

- **On the conversation's screen.** The conversation keeps the screen
  it shows at +0x3c: the one of `dialog.gui` it made at 0x627ede (kept
  at +0x40) or the computer's of `computer.gui` made at 0x620c69 (kept
  at +0x44). On the first, a line goes to the cut-scene's camera
  (0x6244e0) or else to 0x628ee0, with its angle and five more of its
  values. On a computer's screen only angle 6 is taken, through its
  placed camera (0x6245a0). The conversation keeps
  the line's speaker at +0x170 and listener at +0x174, and the last
  line's at +0x178 and +0x17c.
- **Angle 5** puts the last line's speaker and listener back, so the
  shot frames them as it did (0x628f77).
- **Angle 6** looks through the placed camera, found by its number
  among the area's 50 at most (0x62996a).
- **Angle 1** first reads `cu_pb_range` from `dialoganimations.2da`
  for the animation the speaker plays, its row the number less 10000,
  Talk_Normal's 38 if the line gives none (0x6297b6). Values within
  0.001 of 0 count as 0. It's a distance the shot pulls back by, such
  as 1.5 for Bow and Talk_Pleading and 2.6 for Worship *(inferred)*.
- **Angles 0 to 4** then go to the conversation camera's method at
  0x6b75c0, with the speaker, the listener, the angle and that
  distance. It skips a line whose angle is 3 after a line of 3, which
  keeps the shot, and the angle 6. For each speaker-and-listener pair
  it keeps the side the camera stands on, for up to four pairs
  (0x6b7220).
- **The side** is chosen at 0x6b6960 by trying shots of angles 2 and 3
  on both, and counting the sight lines from each shot's eye to the
  two that the area blocks (the scene's method at +0x38; a count of
  blocked is inferred from the flag at +0x34 it sets). The first side
  is taken only when the second's count is the higher, so with nothing
  in the way it's the second.
- **The shot** is placed by 0x6b5b10 between two points: the speaker's
  and the listener's `camerahook` nodes where they stand, or where the
  object has none, 0.1 m above its position and a height it gives
  (0x6b7a3e). A creature's is its `CAMERAHOOK`'s height in its model,
  or without one its `HEAD_G`'s if above 0, or else its appearance's
  `height` in `appearance.2da`, 1 or 1.6 m, kept at +0x28 (the class
  whose table is at 0x747028: 0x60b3b0, 0x693f80, 0x693e60, and the
  table read at 0x695965). A door's and a placeable's is 1.5 m (0x613460, in the
  tables at 0x74b420 and 0x74b278, told apart by the names their code
  reads, such as `opening` and `LightNode`). Conversations with `OldHitCheck` set, 23 of 712, take
  another path that tests what the camera can see (0x6b5c77); the rest
  are placed as below *(from the code)*. Each frame the camera's update
  places it again (0x6b74df), so the shot follows the two as they move.

Of the shot, all *(from the code)* but where said: the speaker is S,
the listener L, d the distance between them, and a turn is about the
up axis (0x4ac340, by quaternion, in degrees): anticlockwise, seen from
above, for the first side, and clockwise for the second, which negates
the angle (0x6b5c5d, 0x6b668e).

| Angle | Where it looks | Where it stands |
|---|---|---|
| 1, the face | 0.2 m in front of S toward L, 0.04 m lower | 0.5 m back from there, plus the pull back, toward L turned 30°, at that height |
| 2, the shoulder | 30% of the way from L to S, with S lowered 0.1 d and L 0.05 d first | 0.8 times S − L turned 30° back from there, and 0.15 m further |
| 3, the two | Midway, 0.2 d lower | 1.5 times S − L turned 90° back from there, 0.3 d higher |
| 4 | At S | Where it stands already (0x6b6682) |

Angle 1 looks a fifth of its pull back lower, so a bow is seen a little
from above. `TarHeightOffset` raises where any shot looks, and
`CamHeightOffset` where it stands. With S and L at one point, L is taken
as 1.5 m off on both flat axes and 0.1 m up, and the face's shot used
without its pull back. Only a placed camera sets where the camera
stands (0x6b58f0, called only for angle 6), so angle 4 looks from the
last placed camera's eye *(from the code)*.

A line at angle 0 never reaches the shot as 0: the server chooses 1, 2
or 3 for it as it sends the line (0x5a1471) *(from the code)*:

- **The first line** of a conversation takes 2, by a flag its start
  sets (0x5a25ed) and every line sent clears (0x5a14a3).
- **The others** take the next of a table of 19 the conversation keeps
  at +0xa8: 1, 3, 1, 3, 2, 2, 1, 3, 1, 2, 1, 2, 1, 3, 2, 3, 1, 1, 1
  (0x5a0a54). The place is read, then moved by the step, forward or
  back, and past either end goes on from the other (0x5a141b).
- **The walk** starts where the conversation's resref says (0x59ecf0):
  its characters, the i-th times 10 to the i plus 1, summed in 32 bits;
  the sum's remainder by 19 is the place, its lowest bit the direction,
  forward if set, and its remainder by 5, plus 1, the step.
- **The player's replies** move the walk too, as if sent as a line of
  their own, and are shot while they're listed: with the player as
  speaker and the line's speaker as listener, at the first reply's
  angle, as the recording shows the player's face over replies whose
  angle is 1 *(inferred)*. The program's path for them isn't traced;
  counted so, Trask's first conversation, whose
  resref `end_trask01` starts the walk at 9, forward, by 1, is shot as
  a recording of the game shows: "We've been ambushed" over the
  player's shoulder, "Now hurry up" from the side, and "Bastila's the
  commanding officer" and the line after at his face *(confirmed)*. That
  the resref is what's hashed is inferred the same way.
- **Each conversation walks afresh:** the owner's conversation at +0x34
  is made only while it has none (0x4cef51), 0x12c bytes (0x4cf027),
  and loaded by 0x5a25b0, which starts the walk (0x59ecf0) and sets the
  first line's flag at +0xf4 *(from the code)*. So Carth's call, which
  starts `end_trask01` again at entry 32, walks from 9 again: counted
  as above, its entry 35, "There's a map of the Endar Spire", takes the
  walk's seventh place, 3, from the side, where the recording shows
  Trask at his face. Skipping the silent replies' lists would give it
  1, but then the first conversation's "We've been ambushed" wouldn't
  be over the shoulder. No count of entries, lists and replies tried fits both
  *(inferred)*.
- **A blocked shot of 2 or 3** is placed as a 1. Once 0x6b75c0 has
  placed a line's shot, it tries sight lines from its eye: a 3's to
  where it looks and to both hooks, only the first when the
  conversation has `OldHitCheck`, and the others' to the speaker's
  (0x6b7b16 to 0x6b7c25). The scene's test meets its models' boxes,
  then the models, skipping those the camera is given, the speaker
  and the listener (0x456840, 0x46b990). Any met sets the flag at
  +0x34 (0x6b7c88), which every placement after reads: a 2 or 3 goes
  to the face's path (0x6b63f8) and takes no pull back (0x6b67ff)
  *(from the code)*. The flag is cleared as the next line is placed
  (0x6b7642). At Carth's call, though, entry 35's shot of 3 has its
  eye inside the corridor, over no floor, and nothing of the rooms'
  models between it and the two, so it isn't that.

The Endar Spire's lines: `end_trask01` has 53 entries at angle 0, 19 at
1 and 2 at 6; `end_room3`'s entry 4, "These Sith must be the advance
boarding party!", is at 2 *(confirmed)*.

Angle 6 looks through the placed camera whose `CameraID` it gives, one
of the GIT's `CameraList` *(inferred)*. The Endar Spire places 40. Each
has these fields:

| Field | Type | What it is |
|---|---|---|
| `CameraID` | int | Its number, as lines name it |
| `Position` | 3 floats | A point on the floor beneath it |
| `Height` | float | The eye's height above `Position` |
| `Orientation` | 4 floats | Its turn: only the first and last are set |
| `Pitch` | float | Degrees from looking straight down; 90 is level |
| `FieldOfView` | float | Its view angle in degrees: 55 in all 40 |
| `MicRange` | float | 0 in most; what it does isn't known |

`Orientation`'s first part is taken as w and its last as z, turning
anticlockwise a camera that looks north at rest, as one that looks down
its −z would once pitched level *(inferred)*. Two of the Endar Spire's
cameras fit it, as a recording of the game shows *(confirmed)*:

- Camera 17 frames Trask's first line, entry 54 of `end_trask01`.
  Turned so, it looks 36.6° from east, with the player at the left and
  Trask's door right of the middle.
- Camera 1 frames Carth's call, entry 32, from the bridge, at 93.2°,
  with Carth 14° off the middle before the window.

Read as turning clockwise from east, camera 17 would look at the player
and camera 1 along the bridge, away from Carth. `Pitch` is read as the
follow camera's is ([camera.md](camera.md)) *(inferred)*.

Entry 54 has a `Delay` of 0. Its script, `k_pend_traskdl40`, opens the
bunk room's door, then queues `ActionPauseConversation`, a move and
`ActionResumeConversation` for Trask *(confirmed)*. A paused
conversation holds its line until the resume's turn comes, as
`nwscript.nss` says *(published)*. The move's target is
`GetObjectByTag("")`, which finds the player, whose tag is empty, so Trask
runs up to the player before his next line, as a recording of the game
shows *(confirmed)*. The program's lookup (0x53bf60, then 0x4c5a20) finds
the first entry of the module's list of tags, kept in order of tag at
+0x130, 40 bytes each with the object at +0x24, and steps on by the
number asked; an empty tag is looked up like any other *(from the
code)*. The list is filled by 0x4c7820, which puts an object after those
with the same tag, and is called from the objects' own code, not the
module's, so the module, whose `Mod_Tag` is empty in `m01aa`, isn't in it
*(inferred)*.

### Turning to each other

As a line begins, its two sides turn to each other: the object at the
conversation's +0x174 to the one at +0x170, then the other way
(0x628fc8, 0x6293a0) *(from the code)*; which is the speaker isn't
traced. Each turn is by 0x4ccbb0, the one `SetFacing` and
`SetFacingPoint` use (0x542510). One is skipped when:

- `SetLockOrientationInDialog` locked it: routine 505 (0x546dc0) keeps
  it in a list at +0xb44, tested by 0x627a80;
- it isn't a creature, or a value at its creature's +0x20c, not
  known, isn't above 0.

Before it turns, one whose head `SetLockHeadFollowInDialog` (routine
506) didn't lock, in the list at +0xb48 tested by 0x627bf0, is asked to
look at the other within 10 m (0x62930a). That's 0x610be0, which looks
only if the `headtrack` of its `appearance.2da` row is set and the other
is within the range. It then turns the bone that `headbone` names, or
`hturn_g`, to the other's `camerahook`, within `head_arc_h` across and
`head_arc_v` up or down, 40 and 30 degrees without them (0x60a540,
0x60a5f0). It passes 0.25 with them, not known *(from the code)*. One
that looks turns only when the angle between its facing and the other
is more than `head_arc_h`, and then by that angle less the arc and one
more degree (0x6291a1); one that doesn't look turns all the way
*(from the code)*.

In `appearance.2da`, 111 rows track, the party's and the player's among
them, `headbone` is empty in every row, and the arcs are 30 across and
15 up and down, but for one row. Trask, at the end of his walk, faces
the player, and the player's face is seen over the replies, as the
recording shows *(confirmed)*.

### Animated cut-scenes

A conversation whose `AnimatedCut` is 1 plays animations made for it,
20 of the 1,043. Its `CameraModel` is a model of a dummy and a
`camerahook` node; its `StuntList` gives some participants a stunt
model *(confirmed)*. The Endar Spire's opening, `m01aa_c01`, has the
camera `m01aa_c01_cam` and the stunt `m01aa_c01_char01` for PLAYER.

- **The names.** A line's `CameraAnimation`, and its participants'
  `Animation`, give a number from 1000 to 1727 that the program turns
  into a name (0x620ea0): 1000 is `cut001`, 1200 `cut001w`, 1400
  `cut001l` and 1600 `cut001wl`, 128 of each *(from the code)*. The 29th
  of each, such as 1228, names `cut039w` and the like, not `cut029w`; no
  conversation names one. The models' animations are named in capitals,
  `CUT015W`, and matched without regard to case.
- **The camera.** The program hangs the camera on the model's
  `camerahook` and plays the animation the line names (0x639cf4)
  *(from the code)*. All 224 lines with a `CameraAnimation` have the
  `CameraAngle` 4, and no other line has 4 *(confirmed)*. The hook looks
  down its −z with its +y up, and the model stands at the area's origin
  *(inferred)*: so placed and turned, `m01aa_c01_cam`'s rest looks within
  4° of the bunk, where the stunt lays the player.
- **The keys.** The hook's position keys are bezier: nine values a key,
  its point first, then two tangents, each the other's opposite across a
  key *(confirmed)*. They're added to the hook's own place, as other
  models' are. `CUT001W` starts at (0, 0, 0), with the hook's rest turn.
- **The stunts.** `m01aa_c01_char01` is a skeleton of `S_Male02`, the
  male body's supermodel, none of it drawn. Its animations have the same
  names as the camera's and key `cutscenedummy` at the bunk, (17.23,
  16.29, −1.16) *(confirmed)*. So the participant's own model plays the
  stunt's animation by its nodes' names, placed at the area's origin
  *(inferred)*. A line's stunt and camera animations last as long as
  each other: 1220, `cut021w`, plays on the player while 1210,
  `cut011w`, plays on the camera, both 3.867 seconds.
- **The four starts.** The opening's sets of four, `CUT001W` to
  `CUT004W` and on, differ only in the heights of their keys, by the
  body sizes the starts choose *(inferred)*. The second stunt model,
  `m01aa_c01_char02`, is named by no conversation.

### Fights in a conversation

The Endar Spire's second door, `end_door02`, opens on a fight played as
a conversation, `end_room3`: its four first entries have no words, each
a placed camera, and each entry's script has the Republic's soldiers
and the Sith shoot at each other by `CutsceneAttack`. `k_pend_cut1_1`
pauses the conversation and has a Sith hit `end_soldier2` for 40; he
has one hit point. His template's `ScriptUserDefine`, `k_pend_ud_cut1`
and its like, resumes it on event 1007, which the default death script
`k_def_death01` sends through `k_ai_master`. So the conversation goes
on only once he's dead, to Trask's "These Sith must be the advance
boarding party!" and "For the Republic!", as a recording of the game
has it.

- **The attack.** Routine 503 (0x52e570) calls the attacker's 0x4f9d80,
  which keeps the target, the animation, the `ATTACK_RESULT_` and the
  damage as an attack of the attacker's combat round (0x4d3230), then
  queues its combat action, number 63 *(from the code)*. The blow's time
  in the round is (0x829534 + 3000) / 2 milliseconds, the global not
  traced. The animation's numbers, 239 and 163 on the Endar Spire,
  aren't the scripts' `ANIMATION_` numbers, and where the program turns
  them into a model's animation isn't traced.
- **The second.** Past the fourth room, `end_door10_cut2`'s `OnOpen`,
  `k_pend_room5_02`, plays the fight of `end_room5` only when
  `GetLastOpenedBy` is of the party. Its entries kill a soldier and a
  Sith by `CutsceneAttack` as the first fight's do. Its sixth has a
  Sith throw a grenade, `TalentSpell` 87 used where `end_grenade`
  stands. The blast's deaths aren't the grenade's own: the same script
  lets three of them die by `SetMinOneHP` and kills them by
  `EffectDeath`, applied at once, between 2.8 and 2.95 seconds on. Its
  first entry, `k_pend_jump`, has put the player and Trask beyond the
  door by `JumpToLocation`, at `end_jump_pc` and `end_jump_trask`, so
  the fight left behind is played from there.

The Jedi's duel, `end_cut04`, is a conversation with a fight the
program's combat plays, as the game's scripts show *(inferred)*:

- `end_door16`, beyond the second fight, is locked. The Sith of that
  fight left to the player, `end_cut2_sith1`, `_sith2` and `_sith4`,
  count their deaths in the global `END_ROOM5_DEAD` by `k_pend_sith2_d`,
  their user event 1007; the third unlocks the door.
- Opening it runs its OnOpen, `k_pend_door16`, which starts `end_cut04`
  on `end_jedicut`. Its first entry, Trask's "It's a dark Jedi!", jumps
  the party back (`k_pend_cut31`); the next two set off blasts at
  `wp_cutblast01` and `02`.
- Its third, `k_pend_cut19`, lets the Dark Jedi, `end_darkjedi01`, die
  and pauses. Nothing in it resumes: the Jedi, `end_jedi01`, kills the
  Dark Jedi in the fight, and the Dark Jedi's death script,
  `k_pend_cut21`, resumes the conversation. So the duel waits on combat.
- The fourth, `k_pend_cut20`, kills the Jedi by `EffectDeath` after a
  blast at `wp_cutblast03`. The last, Trask's "That was one of the Jedi
  accompanying Bastila", makes two Sith, `end_reinforce1` and `2`, at
  `wp_end_reinforce1_1` and `2_1` by `CreateObject` (`k_pend_reinfrc03`).

Trask's talk after the bridge, `end_trask01`, comes of the fights
after the duel, as the game's scripts show *(inferred)*:

- The two reinforcements count their deaths in `END_ROOM8_DEAD`, their
  user event 1007 (`k_pend_reinfrc08`, `09`).
- The bridge door, `end_door08`, is locked, and only its
  `OnFailToOpen`, `k_pend_door20`, lets them in: with both dead, it
  fades and jumps the party to `wp_end_room7_1` if the player stands
  more than 10 m away, makes the bridge's Sith (`end_bridgesith1`, `2`)
  and opens it; their scripted fire kills them and the Republic soldiers
  there (`k_pend_bridge02`, `03`).
- The bridge's two `SithSoldier`s count theirs in `END_ROOM7_DEAD`
  (`k_pend_room7_01`). With both dead, and the player and Trask on the
  bridge (`END_PC_ON_BRIDGE`, `END_TRASK_ON_BRIDGE`, which its triggers
  set), the door is shut and locked and the bridge sealed
  (`END_BRIDGE_SEALED`), and Trask begins `end_trask01`: "Bastila's not
  here on the bridge". The bridge door won't open again: its
  `OnFailToOpen` then gives `end_bridgeseal`, "[This door has been
  damaged and will not open.]"
- The way on is `end_door15`, locked, its `OnFailToOpen`
  `k_pend_door15`. With the bridge's Sith dead, a player above level 1
  has it unlocked and opened; one still at level 1 is faded and jumped
  there if more than 10 m away, and Trask begins `end_levelup`, "[You
  have enough experience to level up. You must level up before you pass
  through the door.]" Its entry's script, `k_pend_xpboost`, sets a
  level 1 player's experience to 1000 if it's less, jumps the party to
  `wp_end_room8_1`, each facing as it was, and heals them.

### Subtitles

The Subtitles option is bit 4 of the options' flags, read from
`swkotor.ini` at 0x6743b7 *(from the code)*. As a line begins, the
screen sets its words in the message's label only if that bit is set,
or if it's been told to once, which it then forgets (0x6a3eb0) *(from
the code)*. The conversation tells it when neither of the voice's two
files opens, with `fopen` and `"r"`, but only if two other things hold,
a value on its stack and a test of two of an object's fields that are
equal and not 0 (0x5a4141 to 0x5a41a7) *(from the code)*. What those
two are isn't traced. So with Subtitles off a voiced line shows no
words, and one without a voice shows its own *(inferred)*.

### Computers

A conversation of `ConversationType` 1 takes the computer screen's way
as it's read (0x5a29a8) *(from the code)*: the computers, consoles and
droids worked through a menu ([dlg.md](../formats/dlg.md)). 102 of the
1,043 are. Their screen is `computer.gui`, a panel of 640 by 480:

| Control | Place | What it holds |
|---|---|---|
| `LB_MESSAGE` | (112, 50), 414 by 120 | The line, in its row at (131, 53), 392 wide, `fnt_d16x16` |
| `LB_REPLIES` | (112, 174), 414 by 112 | The replies, its rows at (131, 177), 19 high, `fnt_d16x16` |
| `LBL_COMP_SKILL`, `LBL_COMP_SPIKES`, `LBL_REP_SKILL`, `LBL_REP_UNITS` | (129, 357) and on | Computer Use, spikes, Repair and parts, each with an icon and a `_VAL` beside it |
| `LBL_OBSCURE` | (49, 346), 395 by 95 | `lbl_compover`, over those four |
| `LBL_STATIC1` to `4` | the screen's frame | `lbl_static` |

Both lists' text is (0.67, 0.56, 0.87), a lavender, in the file
*(confirmed)*. When `LBL_OBSCURE` is drawn, and what puts the player's
skills in the `_VAL` labels, isn't traced.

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
- `DialogScreen` draws [the screen](#the-screen) over the area while a
  conversation goes on. The main interface goes, and the player and
  the party's members stand still, one running stopping to stand
  *(guessed: a recording of the game has Carth's call, which starts as
  the player runs into `end_trig02`, show Trask and the player upright)*.
  A member is shot, turned and animated as the area's creatures are
  ([party.md](party.md)). A click or a key ends a line before its replies
  show *(guessed)*. Then a click on a reply, its number's key, or Return
  on the highlighted one gives it; Up and Down move the highlight
  *(guessed)*.
- A line's or a reply's `<FullName>` is the player's name as given, as
  the Endar Spire's "[SWITCHING <FullName> BACK TO PARTY LEADER]" hands
  back to them *(inferred)*; the other tokens aren't filled in.
- A line ends of itself after its `Delay`. With none and no voice, it
  lasts 3 seconds and a twentieth of a second for each letter
  *(guessed)*. A line whose
  only reply has no words goes on to that reply by itself, and a line
  with no replies ends the conversation *(guessed)*. That carries the
  opening's four silent beats on to Trask.
- An entry's voice plays as it's said, its
  [`Sound` or `VO_ResRef`](../formats/dlg.md#the-voice), in the speech
  volume. It isn't placed in the area. The line then lasts as long as
  the voice, unless its `Delay` says otherwise. The voice stops when
  the line is ended early *(guessed)*. Replies aren't voiced.
- A line of angle 6 is seen through its placed camera, with that
  camera's view angle. Angles 0 to 4 are shot as the program shoots
  them, between the speaker's and listener's camera hooks, each frame,
  or without one a creature's head or appearance's height, or 1.6 m
  above a door or a placeable. Angle 0 takes 1, 2 or 3 from the
  conversation's walk, each entry and its replies moving it. A 2 or 3
  whose sight lines meet a face the rooms' models draw is shot as a 1
  without its pull back; the program's test also meets the area's
  other models, which aren't tried *(guessed)*. The side is always
  the second, as with nothing in the way. The
  replies, while listed, are shot with the player speaking to the
  line's speaker, at the first's angle *(inferred)*. Each line, and
  the replies, turn their two sides to each other as above, the turn
  toward the other *(inferred)*, and +0x20c isn't tested. A head turns
  to its look at once, about up then about its right, and stops
  looking when the conversation ends *(guessed)*. A creature walking
  faces where it goes. Angle 4 stands
  where the last line's camera stood, where the program stands at the
  last placed camera's eye; the two agree after a line of angle 6
  *(guessed)*. A 5, and a 3 after a 3,
  keep the last shot. A computer's screen takes only placed cameras.
  The camera stands on the second of its two
  sides, as the program does with nothing in the way; nothing is
  tested for what it can see.
- `ActionPauseConversation` and `ActionResumeConversation` are run as
  their turns in the queue come. While paused, a line doesn't end of
  itself, and a click or key doesn't end it *(guessed)*.
- `CutsceneAttack` queues the attack as the attacker's own. Its turn
  takes three seconds, and its blow comes at one and a half; the
  attacker turns to the target first *(guessed)*. A blow of result 1 to
  3, a hit, takes its damage from the target's `CurrentHitPoints`; a
  miss, or a hit of no damage, does nothing. A creature hurt but alive
  runs its `ScriptDamaged`. One with none left, unless `SetMinOneHP`
  keeps it at one, dies: it drops what it was doing, lies in
  `ANIMATION_LOOPING_DEAD`'s pose, and runs its `ScriptDeath`
  *(guessed)*. Played through, `end_room3`'s soldier falls, and Trask's
  lines follow, as the recording has them.
- **Hit points.** A template's `HitPoints` and `CurrentHitPoints` leave
  out Constitution: reading one, 0x5b0dc4 adds its modifier once a
  level to the current, giving at least a point a level, and doesn't
  read `MaxHitPoints` *(from the code)*. The most is taken as
  `HitPoints` with the same added, and the modifier as the d20's,
  (Con − 10) / 2 rounded down *(guessed)*. So Trask, 30 of 36 in his
  template with Con 12 at level 3, is 33 of 33. The Sith's death script,
  `k_pend_room3_01`, has him speak of medpacs once the fight is over
  only if he or the player is hurt; unhurt, he says nothing, and the
  fight's door, `end_door05`, is unlocked, as the recording has it.
  `GetCurrentHitPoints` and `GetMaxHitPoints` give them. The player's
  are 0 until combat's rules give them.
- `GetLastOpenedBy` gives the one played for a door opened by a click
  or a container opened, and whoever's `ActionOpenDoor` opened a door.
  So `end_room5` plays from the door as the recording has it.
- `EffectDeath` and `EffectDamage` make effects, and
  `ApplyEffectToObject` applies an instant one, `DURATION_TYPE_INSTANT`:
  a death as damage of all the hit points left, so `SetMinOneHP` holds
  it off *(guessed)*. Other effects' makers aren't written, and
  `ApplyEffectToObject` is given nothing for them.
- `JumpToLocation`, at once, and `ActionJumpToLocation` and
  `ActionJumpToObject`, as their turn comes, put a creature at the
  place, facing its way, and drop what it was doing; to an object, where
  it stands and facing as it does *(guessed)*. The one played and the
  members following go there too. Played on, `end_room5` ends with the
  player and Trask beyond the door, and the camera kept out of the door
  at their backs ([camera.md](camera.md#kept-out-of-walls)), as the
  recording has them.
- `CreateObject` makes a creature of its template (`OBJECT_TYPE_CREATURE`,
  1) at the place, facing its way, and runs its OnSpawn script; the
  area draws it as it does the GIT's, standing on the ground there.
  Other kinds aren't made, and whether it comes in by its appearing
  animation isn't shown *(guessed)*. So `end_cut04`'s last line has the
  two Sith where the recording has them.
- The render tool's `kill:<tag>` kills each living creature of that tag
  as if hurt by all its hit points, to play on past a fight before
  combat is played: the Sith of the second fight, and the Dark Jedi of
  the duel, whose first shot, the Jedi left of the Dark Jedi and the
  party seen through the door, is as the recording's. The fight itself,
  its lightsabers and the blasts' effects aren't played. Killing the
  reinforcements, trying the bridge door (`try:end_door08`) and killing
  the bridge's `SithSoldier`s plays on to `end_trask01`, its shot
  Trask's face over the player's shoulder as the recording's, though
  there the two stand in the corridor the recorder fought from. Then
  walking to `end_door15` and trying it plays `end_levelup` with its two
  replies, "Okay." and "How do I level up?", as the recording has; the
  level-up screen they lead to isn't played yet. The recording has
  Trask stand beside the player at the door, where here both jump to
  the same point of `wp_end_room8_1`: how the game keeps creatures
  apart isn't traced.
- Not yet, for combat ([PLAN.md](../PLAN.md)): the attacker's animation,
  its shots and their sounds, the dying animation before the pose, and
  the fight after: the Sith walk up rather than fight.
- Each animation of a line's `AnimList` plays as the entry is said or
  the reply given ([dlg.md](../formats/dlg.md#animations)).
- The speaker's mouth moves with its voice, by the LIP of the voice's
  name ([lip.md](../formats/lip.md#in-reluva)).
- A conversation of type 1 shows on the computer's screen in the middle
  of the window, with no bars. Its line shows with its replies at once,
  and they're chosen as on the bars, the highlighted one yellow
  *(guessed)*. A line with no reply to choose lasts its time, as on the
  bars. The cover over the skills is drawn unless the file's
  `ComputerType` is 1 *(guessed)*. The `_VAL` labels keep the file's 0.
- The text is drawn in `dialogfont16x16`, in small capitals, for the
  reason [the GUI page](../formats/gui.md#in-reluva) gives. The lines are wider than
  the original's, so they break in other places.
- `reluva-tool odyssey mainmenu ... key ms:20000`, at 800 by 600 with
  a male soldier, draws Trask's line in the bottom bar. At `ms:40000`
  it draws the line in the top bar and the two replies below, the
  first in yellow. Both were set beside the original's screenshots:
  the bars, the line's places and the replies' match. The font and the
  camera don't.
- Drawn with `... key ms:300 key ms:300 key ms:300 key ms:200`, the
  opening's last silent beat ended, Trask's first line shows through
  camera 17: the player before the bunk room's round door, still dark
  from the fade. Not set beside the original.
- `reluva-tool odyssey mainmenu` prints each voice begun. For the
  opening it printed `voice: nm01aatras02000_, 5.62 seconds` for Trask's
  first line, which lasted that long. The voices weren't listened to
  beside the original's.
- Gone through with the first reply each time, Trask's conversation
  ends after 17 lines and replies. On the way, `k_pend_traskdl40` opens
  the bunk room's door and `k_pend_traskdl41` closes and locks it
  *(confirmed)*. The game-files test's `enter` step now goes through it
  that way, so the door it clicks stays shut.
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
- `odyssey.unit.menus`'s `dialog` case opens the screen on a layout of
  `dialog.gui`'s shape at 800 by 600. It checks the bars, the panel's
  place, the keys before and after the replies show, and the bars
  drawn.
- `odyssey.unit.conversations` also pauses and resumes a conversation
  by its owner's queue, and reads camera 17's fields into the place
  and direction it looks from.
- With Subtitles off, a line whose voice plays is shown without its
  words; one without a voice keeps them, the two untraced conditions
  taken as holding, and replies always show *(guessed)*. The option is
  read when an area opens. `odyssey.unit.conversations`'s `subtitles`
  case checks the four ways.
- An animated cut-scene loads its camera model and its stunts through
  the area's models. Each stunt lends its animations to the
  participant's model (`SceneModel::lend`), which stands at the area's
  origin while the cut-scene runs, and is put back where it stood, at
  rest, when it ends. A line plays its camera's and stunts' animations
  once, from their start, each holding its last frame. With angle 4 the
  view is the hook's, at the follow camera's view angle *(guessed)*; the
  hook's roll isn't kept. A line with no voice and a `Delay` of −1
  lasts as long as the longest of its animations *(guessed)*.
- The opening drawn: 5 seconds after its loading screen, the camera
  stands at (12.87, 24.33, 0.83), looking at the player asleep on the
  bunk; at 12 seconds, close on them sitting up; at 24 seconds, back on
  their feet at the module's entry for Trask's first words. Not set
  beside the original.
- The render tool's `talk:<conversation>[@<tag>]` starts one with the
  player. In `end_m01ab`, Carth's message passed, `talk:end_securitycomp
  ms:6000 move:300,276` drew the security computer: "System loading...
  complete, enter command" in the message list, and its three replies,
  the third yellow under the pointer. In `end_m01aa`, `end_comp01`'s
  starts lead to "Maintenance droid alerted... logging off", with
  nothing to choose. Not set beside the original.
- `odyssey.unit.menus`'s `dialog` case also opens a layout of
  `computer.gui`'s shape. It checks that no bars are drawn, and that
  the replies are chosen by key.

## Sources and checks

- *(published)*: BioWare's description of the Aurora engine's
  conversation format, written for Neverwinter Nights, and the comments in
  `nwscript.nss` on `ActionStartConversation`, `BeginConversation` and
  `GetPCSpeaker`.
- *(confirmed)*: `k_pend_area01` and the four `k_pend_bed*` scripts,
  disassembled with `odyssey ncs`, and `m01aa_c01` read with `odyssey gff`;
  `m01aa_c01_cam` and `m01aa_c01_char01` read with `odyssey model -keys`,
  every value of the hook's keys printed.
- *(from the code)*: the camera's choice at 0x62a889, 0x628ee0,
  0x6b75c0 and 0x6b5b10, its update at 0x6b7280, its turns at
  0x4ac340 and 0x4ac1e0, `OldHitCheck` read at 0x5a27eb, and the placed
  cameras kept by 0x623250 from the GIT's reader at 0x505c7d and set at
  0x6b58f0; `dialoganimations.2da` read with `odyssey 2da`.
- *(from the code)*: the turns at 0x628fc8 and 0x6293a0, the locks'
  routines at 0x546dc0 and 0x546e40, the arcs read at 0x60a540 and
  0x60a5f0, and the head's look at 0x610be0.
- *(from the code)*: the Subtitles bit read at 0x6743b7 and tested at
  0x6a3eb0 and 0x5a4173.
- *(from the code)*: the cut-scenes' names at 0x620ea0, its table of
  728 cases read from the file, and the camera hung on its hook at
  0x639cf4.
- *(from the code)*: the screen's construction at 0x6a5950, and the
  computer's way at 0x5a29a8, read in the disassembly.
- *(confirmed)*: `computer.gui` read with `odyssey gff`.
- *(seen, not traced)*: two screenshots of the original at 800 by 600,
  one while Trask's first line is said and one with its replies. They
  were measured, not kept.
- *(guessed)*: the rest, not traced in the program.

## Open questions

- The two other conditions for a voiceless line's words with Subtitles
  off, and the third test of the bit, at 0x62a75d.

- Which side of a line is at +0x170 and which at +0x174; what +0x20c
  is; what the look's 0.25 is, and when a look ends; whether the
  replies' list turns anyone.
- The camera's path for `OldHitCheck`; which of a model's meshes the
  scene's sight test meets (0x46b140); why Carth's call has entry 35 at
  Trask's face.
- Where the program places a cut-scene's camera model and its stunts,
  and how wide the hook's camera sees; what `cut001` and the `l` names
  are for, which no conversation names.

- Where the program decides a missing condition script, and what
  `GetIsInConversation` counts as in it.
- What happens to a second conversation asked for while one goes on.
- Where a jump puts a creature when another stands at the place, as
  `k_pend_xpboost` jumps the player and Trask to one waypoint: the
  recording has them apart. The jump routines queue action 5
  (0x52caa0, by 0x4ce480); what carries it out isn't traced.
- How the start range is walked when `bIgnoreStartRange` is false.
- How long a line without a voice lasts, and what moves it on; whether a
  voice is heard from its speaker's place, and what the program does
  when one isn't found.
- How the program reads `fnt_d16x16`, whose TXI doesn't fit its picture.
- The values of the colours at 0x799164 and 0x7991b8, and where they're
  set.
- What the computer's screen shows of the player's skills, when its
  cover is drawn, and whether its line and replies show at once.
- Whether `Orientation`'s turn is read as above for every placed camera,
  and what `MicRange` does.
