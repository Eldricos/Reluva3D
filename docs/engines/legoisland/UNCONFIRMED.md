# LEGO Island: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

None yet.

## Seen running, not traced in the code

None yet.

## Inferred

- In `WORLD.WDB`, an ROI taking a part's LODs names the part, perhaps
  with digits after. The data viewer's models come out whole drawn so
  ([formats/wdb.md](formats/wdb.md#a-model)). Settled by the game
  drawing them the same.
- In an SI animation, the camera is at its first list's point looking
  at its second's, placed by the root node. The game's camera is so
  through the middle of the escape, but up to 0.4 off before and after
  ([formats/obj.md](formats/obj.md#behaviour)). Settled by working out
  what moves it off, from another scene's frames or the code.

## Guessed

None yet.

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
- November 2026: an SI animation's model actor is the model of its name
  without `*` or digits, and a character the shared part's pieces named
  by its nodes: the escape's helicopter, jail and Brickster in the game,
  frame by frame. The game turns heads, poses arms and opens the jail's
  doors itself, and has hats the shared part hasn't; the camera's points
  are placed by the root node, which the viewer had missed
  ([formats/obj.md](formats/obj.md#behaviour)).
- November 2026: an SI animation's nodes go from key to key in straight
  lines, turns round the sphere as written (the long way, past a half
  turn, which the viewer had the shorter way), placed move, turn,
  scaling after their parents': the escape's helicopter in the game,
  frame by frame ([formats/obj.md](formats/obj.md#behaviour)).
- November 2026: a `WORLD.WDB` mesh's float is its alpha (0 opaque), not
  one minus it as the viewer had it, and its shading byte 0 flat and 1
  Gouraud: the game's own drawing, mesh by mesh
  ([formats/wdb.md](formats/wdb.md)).
- November 2026: a `WORLD.WDB` model's ROIs are placed by the nodes of
  their names, a move then a turn after their parents': checked against
  the game's own drawing, which showed the viewer turning them the wrong
  way, now fixed ([formats/wdb.md](formats/wdb.md#a-model)).
- November 2026: why the game smooths textures only on the hardware
  device: traced in its code, it takes a device's capabilities only from
  a hardware description ([systems/running.md](systems/running.md)).
- November 2026: an SI object's flag `0x08` is a still's transparency:
  with it cleared on the Information Center's radio, its transparent
  colour is drawn, a black box round it; the medium's 1 or 0 changes
  nothing there ([formats/si.md](formats/si.md#mxob-an-object)).
- November 2026: an imported game runs with `diskpath` and `cdpath` both
  its folder: it has, since it first ran
  ([systems/game-files.md](systems/game-files.md#importing-it)).
- November 2026: `savepath` is the install folder, as Reluva sets it:
  a player's registry, exported after the setup ran, holds it so
  ([systems/running.md](systems/running.md)).
