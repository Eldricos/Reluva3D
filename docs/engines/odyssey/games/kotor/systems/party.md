# Knights of the Old Republic: the party

> **Status:** partial · **Code:** `src/engines/odyssey/world/routines.cpp`, `src/engines/odyssey/world/world.h`, `src/engines/odyssey/game/area_play.h`, `src/engines/odyssey/game/party_screen.h` · **Checked against:** the 1.0 release's `nwscript.nss`, `partyselection.gui` and `swkotor.exe`, and the Endar Spire's scripts, `k_pend_traskdl29` most of all · **Confidence:** the scripts' calls and the screen's rules from the code; what the routines do inferred by their names and comments, and how members follow guessed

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

### The party selection screen

The screen is `partyselection.gui`, 640 by 480, its controls built by
0x6b9e5f's loop over nine places 0x454 bytes apart *(from the code)*.
For each NPC number `i`:

- `BTN_NPC<i>`, a toggle, is the place clicked; `LBL_CHAR<i>`, at the
  same place, shows the portrait, and `LBL_NA<i>` the layout's dark
  shape of them, such as `po_pbastila2` *(from the code)*. One not
  available shows the shape, and the others their portrait, portraits.2da's
  `baseresref` by their UTC's `PortraitId` *(inferred)*.
- A chosen member's button is drawn in green (0.28, 0.92, 0.11), and
  another's at an alpha of 0, its highlight yellow, by 0x6b86d0 *(from
  the code)*; which of the button's colours those are is a guess
  *(guessed)*.

`LBL_COUNT` is `"%d"` of two less the members chosen, by 0x6b8840
*(from the code)*, beside `LBL_AVAILABLE`'s "Available Slots" (1564);
`LBL_TITLE` is "Select Party Members" (1565). The one clicked shows in
`LBL_NPC_NAME`, its name, and `LBL_NPC_LEVEL`, written `"%s %d %s"`
(0x74e810) of "Level" (32154), a level and a class's name, by 0x6b9b13
*(from the code)*: "Level 3 Soldier" for Trask. That the class is the
last of the UTC's `ClassList` and the level all its classes' is from
the arguments 0x6b9b04 and 0x6b9b4a pass *(inferred)*. `LBL_3D` shows
the member's model.

0x6b9600, run for both a member's button and `BTN_ACCEPT` (on the one
shown), brings a member in or takes them out *(from the code)*:

- one forced can't be taken out: a message box says "This character
  must be a member of your party at this time." (42406);
- one not available can't come in: "The party member you have selected
  is currently unable to join the party." (42376);
- else one in comes out, and one out comes in while fewer than two are
  in.

`BTN_ACCEPT` reads "Add" (38455) or "Remove" (38456) by whether the one
shown is in, its text darker (0, 0.33, 0.49) when two are in already,
by 0x6b9020 *(from the code)*. `BTN_DONE` asks "Are you sure this is
the party configuration you want?" (38328), or, with fewer than two,
"You have less than 3 characters in your party. Are you sure you wish
to proceed?" (38329), by 0x6b98a4 *(from the code)*. With a member
forced, `BTN_BACK` says "You cannot cancel from this screen at this
time. You must accept the required party configuration." (42405), by
0x6b91d8 *(from the code)*.

## In Reluva

- The world keeps the template each NPC number was made available by,
  and the party besides the player. `AddAvailableNPCByTemplate`,
  `IsAvailableCreature`, `IsNPCPartyMember`, `AddPartyMember`,
  `RemovePartyMember`, `RemoveAvailableNPC`, `GetPartyMemberByIndex`,
  `IsObjectPartyMember` and `ShowPartySelectionGUI` are written; `GetPartyMemberByIndex(0)`
  is the leader, then the player and the members as they joined,
  without the leader *(guessed)*. `SetPartyLeader` makes a member of
  the party, or the player for `NPC_PLAYER`, the leader, and fails for
  one not in it. A leader who leaves hands back to the player, and each
  module starts with the player leading *(guessed)*. `GetFirstPC` stays
  the player, as the Endar Spire's door starts Trask's line with it and
  a recording of the game has him speak to the player.
  `DestroyObject` takes the object out at once, the delay and fade not
  taken *(guessed)*.
- **Leading:** a click on a member's portrait, `BTN_CHAR2` or
  `BTN_CHAR3`, makes them the leader, as the game's own tutorial line
  says ("Left-click my portrait now to switch me to the party leader").
  The one played and the camera go to them where they stand, and the
  one played before follows from where they stood *(guessed: how the
  program hands over isn't traced)*. What the one played opens, uses
  or walks into is theirs: a door's and a placeable's scripts run with
  them as the opener, and the triggers take them. On the Endar Spire
  the bunk room's door opens only for Trask leading
  ([doors.md](doors.md)), and his "Now that the door's open you better
  take the lead again" ends with a reply whose script hands back
  (`k_pend_traskdl32`, `SetPartyLeader(NPC_PLAYER)`).
- The screen shows `tutorial.2da`'s row 41 over it as it opens, the
  first time ([tutorials.md](tutorials.md#who-asks-for-one)).
- `ShowPartySelectionGUI` opens the screen over the area, which stands
  still behind it *(guessed)*, with the members in the party and those
  forced in. Its rules are the program's, above. A click shows a
  member, and a double click brings them in or out as Accept does, as
  0x6b9600 takes two of the button's events, 0x27 and 0x2d, not traced
  *(guessed)*. On Done and OK, those taken out leave the party and are
  no longer drawn, and those brought in join; on Back the party stays
  as it was. Either way the exit script then runs as the player
  *(guessed)*. With no painter, as for the tests that draw nothing, the
  members it forces join without it.
- A member joining is made from its template a metre behind the player,
  by the way the player faces as they last moved or turned, or where
  the player stands if no one can stand there, as on the Endar Spire's
  footlocker *(guessed)*. It's drawn by its UTC's appearance as the
  area's creatures are ([creatures.md](creatures.md)). More than 2.5
  metres from the player it runs to them at the player's rate, by the
  player's steps ([moving.md](moving.md)), until 1.5 away *(guessed)*.
  In a conversation members stand still, as the player does, and one
  running stops to stand; they turn, look and are shot as the area's
  creatures are ([conversations.md](conversations.md)) *(guessed: a
  recording of the game shows Trask so at Carth's call)*. A creature a
  script destroys is no longer drawn, and no longer found by its tag
  ([routines.md](routines.md)).
- Through a door to another module, the next module keeps the party,
  the NPCs available and the globals, the members made again behind the
  player as the module starts, before its scripts run *(guessed)*. Each
  member's UTC is read once, as they're made available, for the next
  module may not hold it: `end_trask` is `end_m01aa`'s *(guessed: the
  program keeps a member as a creature, which isn't traced)*.
  `RemoveAvailableNPC` leaves one in the party in it, as `nwscript.nss`
  says nothing of the party *(guessed)*.
- `end_m01ab`'s `Mod_OnModLoad`, `k_pend_modab`, calls
  `RemovePartyMember(0)` then `RemoveAvailableNPC(0)` *(from the code)*,
  so Trask, carried through the door, is taken out as the module starts.
- The render tool's `run:<script>@<tag>` runs a script as the object
  tagged, for what a conversation would run before conversations are
  played.
- Not yet: the member's model in `LBL_3D`, their hit points and the rest
  of them kept from one module to the next, a member leading into the
  next module, a member leading wearing what they're given, the
  message "<CUSTOM0> is now the Party Leader.", `ActionFollowLeader`, and
  `SetAreaUnescapable`.

## Sources and checks

- **Sources:** the game's files: `nwscript.nss`, the Endar Spire's
  scripts disassembled by `reluva-tool odyssey ncs`.
- **How it was checked:** `odyssey.unit.menus`' "party selection" case
  plays a small layout's screen through the rules above;
  `reluva-tool odyssey mainmenu ... run:k_pend_traskdl29@end_trask`
  draws the screen with Trask in, then a click on Done and its OK gives
  him as a follower. `odyssey.unit.scripts`' "world party" case
  runs a script calling the three routines as Trask's does, then makes
  him a member; `reluva-tool odyssey mainmenu ... key
  run:k_pend_traskdl29@end_trask ms:300 click:398,384 click:398,384
  click:400,484 click:398,340 open:end_door01 hold:w:1500`, at 800 by
  600, past the screen's tutorial window, draws
  Trask following the player through the bunk room's door, and the
  placed Trask gone from beyond it. The same with `open:end_door10`
  takes him on to `end_m01ab`, where `k_pend_modab` takes him out; the
  "world party" case also makes him in a module with no `end_trask`
  from what the last one kept, with its globals.
- **Set beside the game:** a recording of the Endar Spire played in the
  game, supplied by the person this work is for and not kept, played
  through in Reluva by its steps: the first conversation, the
  footlocker's Get Items, the clothing put on in the equip screen,
  Trask's "Okay, let's move out" after 20 seconds, the party screen and
  its two windows, the lockdown's line, the door opened and the walk to
  `end_trig02`. Trask then joins, follows, and at Carth's call says his
  next two lines close up and upright, the bunk room behind him, as the
  recording has it. Played on to the door instead: the door's line as
  the player, a click on Trask's portrait, the door opening for him,
  his line after, and the reply handing back, then the player played
  again with Trask behind, as the recording shows.

## Open questions

- Where a member made from a template appears, and how members keep up
  with the leader and go round each other.
- What the party screen's exit script runs as, and whether it runs on
  Back.
- Which of a member button's events, 0x27 and 0x2d, is a click and
  which a double click; and whether the area stands still behind the
  screen.
