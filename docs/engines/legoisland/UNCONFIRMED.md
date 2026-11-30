# LEGO Island: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

None yet.

## Seen running, not traced in the code

None yet.

## Inferred

- In `WORLD.WDB`, an ROI is placed by the animation node of its name:
  its first move, then its first turn (a quaternion w, x, y, z), after
  its parents'; an ROI taking a part's LODs names the part, perhaps
  with digits after; a mesh's transparency is one minus its alpha, and
  its shading byte flat (0) or smooth (1). The data viewer's models come
  out whole drawn so ([formats/wdb.md](formats/wdb.md#a-model)). Settled
  by the game drawing them the same.
- An SI animation's nodes go from key to key in straight lines (round
  the sphere for turns), placed move, turn, scaling, after their
  parents'; a model actor is the model of its name without `*` or
  digits; a character is the shared part's pieces named by its nodes;
  the camera is at its first list's point looking at its second's. The
  viewer's scenes come out whole and moving so
  ([formats/obj.md](formats/obj.md#behaviour)). Settled by the game
  playing them the same, in a recording.

## Guessed

None yet.

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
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
