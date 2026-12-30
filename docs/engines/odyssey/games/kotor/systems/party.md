# Knights of the Old Republic: the party

> **Status:** partial · **Code:** `src/engines/odyssey/world/routines.cpp`, `src/engines/odyssey/world/world.h`, `src/engines/odyssey/game/area_play.h` · **Checked against:** the 1.0 release's `nwscript.nss` and the Endar Spire's scripts, `k_pend_traskdl29` most of all · **Confidence:** the scripts' calls from the code; what the routines do inferred by their names and comments, and how members follow guessed

## Overview

Up to two party members go with the player. Nine can join in the game,
each by a number of `nwscript.nss`; a script makes one available, the
party selection screen chooses who goes, and those chosen follow the
leader.

## How it works

`nwscript.nss` numbers the members `NPC_BASTILA` 0 to `NPC_ZAALBAR` 8,
and the player `NPC_PLAYER`, -1 *(from the code)*.

On the Endar Spire, Trask is made a member by his conversation's script
`k_pend_traskdl29` *(from the code)*:

1. if `IsAvailableCreature(0)` is false,
   `AddAvailableNPCByTemplate(0, "end_trask")`: he takes Bastila's
   number, made from his UTC;
2. `SetAreaUnescapable(0)`;
3. `ShowPartySelectionGUI("k_pend_reset", 0, -1)`, the screen with NPC 0
   forced into the party and `k_pend_reset` its exit script, by the
   routine's arguments in `nwscript.nss`;
4. then, after a tenth of a second, `DestroyObject` on itself, the Trask
   the GIT placed, with no fade.

So the member who follows isn't the creature placed, but one made from
the template *(inferred)*. Of the 245 scripts in the Endar Spire's two modules, `SetPartyLeader`
is called by 18, `RemovePartyMember` by 4 and `ActionFollowLeader` by 4
*(from the code)*.

## In Reluva

- The world keeps the template each NPC number was made available by,
  and the party besides the player. `AddAvailableNPCByTemplate`,
  `IsAvailableCreature`, `IsNPCPartyMember`, `AddPartyMember`,
  `RemovePartyMember`, `GetPartyMemberByIndex`, `IsObjectPartyMember`
  and `ShowPartySelectionGUI` are written; `GetPartyMemberByIndex(0)`
  is the player, then the members as they joined *(guessed)*.
  `SetPartyLeader` succeeds only for `NPC_PLAYER`, as only the player
  can be played *(guessed)*. `DestroyObject` takes the object out at
  once, the delay and fade not taken *(guessed)*.
- The party selection screen isn't drawn yet: the members it forces
  join, and its exit script runs as the player *(guessed)*.
- A member joining is made from its template a metre behind the player
  *(guessed)*, drawn by its UTC's appearance as the area's creatures
  are ([creatures.md](creatures.md)). More than 2.5 metres from the
  player it runs to them at the player's rate, by the player's steps
  ([moving.md](moving.md)), until 1.5 away *(guessed)*. A creature a
  script destroys is no longer drawn.
- The render tool's `run:<script>@<tag>` runs a script as the object
  tagged, for what a conversation would run before conversations are
  played.
- Not yet: the party selection screen, the party kept from one module
  to the next, a member made leader, `ActionFollowLeader`, and
  `SetAreaUnescapable`.

## Sources and checks

- **Sources:** the game's files: `nwscript.nss`, the Endar Spire's
  scripts disassembled by `reluva-tool odyssey ncs`.
- **How it was checked:** `odyssey.unit.scripts`' "world party" case
  runs a script calling the three routines as Trask's does, then makes
  him a member; `reluva-tool odyssey mainmenu ... key
  run:k_pend_traskdl29@end_trask open:end_door01 hold:w:1500` draws
  Trask following the player through the bunk room's door, and the
  placed Trask gone from beyond it. Not yet set beside the game.

## Open questions

- Where a member made from a template appears, and how members keep up
  with the leader and go round each other.
- What the party screen's exit script runs as.
