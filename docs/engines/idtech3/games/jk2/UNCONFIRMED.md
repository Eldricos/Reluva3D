# Jedi Outcast: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- Game Controls' `forcenext`, `forceprev` and `saberAttackCycle` in
  single player: published, in the game's released source, not traced in
  `jk2sp.exe` or tried in it (multiplayer's `saberAttackCycle` is
  confirmed, [console.md](systems/console.md)).

- EAX: each level's environments, the morph between them, under water,
  and how each sound is muffled, from `jk2sp.exe`'s and `EaxMan.dll`'s
  code; not heard against the original on an EAX card
  ([eax.md](systems/eax.md)).
- Force feedback, 1.02a's and 1.03's, from the programs' code; not felt
  on a device against the original
  ([force-feedback.md](systems/force-feedback.md)).
- Curved surfaces collide as `jk2sp.exe` builds and traces them. Boxes
  dropped onto every up-facing patch of the 41 maps in `assets0.pk3`
  land on them as before, a little lower on bumps, where its grid is
  coarser. Against the original running (December 2026), the player
  dropped onto two curves came to rest where it did, to the unit: on a
  pipe in `kejim_post` (`setviewpos 1347 2507 -560 0`, sliding off to
  `viewpos 1342 2498 -547`) and on a ship's hull in `ns_starpad`
  (`setviewpos 628 451 -580 0`, `viewpos 628 451 -568`). Multiplayer's
  can't be compared with a player: its levels keep players off their
  curves. `ffa_bespin`'s dome lies under a player clip brush (contents
  0x30, from the dome to 1280), and a player put there with `setviewpos`
  stays stuck in it in both games; the other walkable-looking curves
  tried (in `ffa_deathstar`, `ffa_raven`, `ffa_bespin`) lie under a
  clip or a floor brush a few units above them
  ([bsp.md](../../formats/bsp.md)).
- The replacing Ghoul2 angle override (0x4) follows the GPL renderer;
  no 1.02a multiplayer screen shows it ([ghoul2.md](../../formats/ghoul2.md)).
- Surface sprites, light styles and the one-shot animMaps are drawn as
  the GPL Jedi Outcast renderer describes them, which isn't 1.02a's own
  code; Yavin's levels look as expected in `reluva-viewer`, but haven't
  been compared with the original running
  ([shader.md](../../formats/shader.md), [rbsp.md](../../formats/rbsp.md)).
- Single player's scene entity kinds are drawn as `jk2sp.exe`'s
  renderer does, read from its code; Ghoul2 models are seen drawn in
  `kejim_post`, electricity against a recording of force lightning, and
  the cloud layers in `bespin_undercity`. Every weapon's primary and
  alternate fire, and the saber's blade, glow and trail, are compared
  with a recording of the original in `yavin_swamp` (from
  `setviewpos -5914 -4174 1750 315`): the flashes, bolts, charges and
  explosions, and the trails' shape and fade, match; so does the gun
  turning the flash's colour the one frame its light lasts (the
  blaster's red over barrel, scope and body, the disruptor's gold).
  Galak's shield (`npc spawn Galak_Mech` there, from
  `setviewpos -5788 -4296 1750 315`) matches a recording too: rings at
  its top, bands round its sides; only whole, as neither was hit hard
  enough to bring it down. A recording on `doom_shields` (`npc spawn
  Galak_Mech` from `setviewpos 2151 -1380 60 -135`, then shot from
  `setviewpos 2280 -1256 60 -136`) shows it brought down, coming back,
  and the generator destroyed; Reluva does the same there. Rockets take
  100 each off the shield's 500, then hurt him; it comes back a few
  seconds later, once its 120-unit box (from 24 below his origin to 80
  above) starts clear of the world and bodies (`jk2gamex86.dll`
  0x20063bd7). With it down, a rocket aimed about 4° above his torso hits
  the antenna (`torso_antenna`, the generator): the generator explodes
  and the shield never comes back. In the swamp it stays down, as the
  ground rises 10 to 16 units within reach of his box. `notarget`
  doesn't stop it, but leaves him standing where it fails.
  `give all` hands out the saber only after `developer 1` and
  `helpUsObi 1`; without them, `yavin_swamp` starts with one
  ([systems/sp-interface.md](systems/sp-interface.md),
  [efx.md](../../formats/efx.md)).
- The network protocol's level changes, downloads and long matches, and
  a Reluva server's heartbeats to a real master, haven't been tried
  against the retail game ([systems/network.md](systems/network.md)).
- The weather (snow, misty fog, and multiplayer's) is drawn as
  `jk2sp.exe`'s and `jk2mp.exe`'s code says, but hasn't been compared
  with either running: no shipped multiplayer level has the "outside"
  brushes `r_we` needs, and no release has the fog's picture
  ([systems/weather.md](systems/weather.md)). Single player's rain was
  compared with a recording of yavin_swamp (December 2026, from
  -4378 -3610 1884, facing 122): drops fall in both, and lean in a wind
  that changes direction now and then. In the recording the lean swings
  between about 40 to 60 degrees either way and upright over 10 to 20
  seconds; Reluva's held one lean for 20 seconds and then turned. Gusts
  come every 200 to 449 frames, so the two games' frame rates alone make
  them differ, as do their random draws; and a wind blowing along the
  view leaves the drops upright on screen, however strong. The update
  (0x48e740) and the pass (0x48eca0) were traced again against Reluva's
  and match: the frame's time, the gust's count and direction, the wind
  turning and the fog told it. When the pass runs (after each scene in
  single player, once a frame in multiplayer, over the HUD) is read from
  the code; multiplayer's can't be seen in a shipped level, which has no
  "outside" brushes.

## Seen running, not traced in the code

- Single player's menus place text, draw multi values and sliders, scroll
  and double-click list boxes as Team Arena's menu code does, not traced
  in `jk2sp.exe`; side by side with the original's screenshots (below)
  they match ([systems/sp-menus.md](systems/sp-menus.md)).
- The console's typing line scrolls as the GPL source's does, not traced
  in `jk2mp.exe` (its width is, 0x40c366); single player's matched the
  original's screenshot ([systems/console.md](systems/console.md)).
- Side by side with the retail game's screenshots (November 2026, 800 x
  600, windowed): the main menu, Setup's Player and Video pages, Join
  Server, Create Server and Controls; the HUD, the scoreboard (a long
  name cut where the original cuts it), the message as a player joins;
  the console and a chat line; and Kyle posed with saber and pistol from
  behind, the front and the side, crouching and running. Fonts (Raven's
  and the console's), the menus' text and its shadows, and the Ghoul2
  poses all match. What differed and was fixed: the level twice as bright
  (in a window the original never brightens it,
  [rbsp.md](../../formats/rbsp.md#in-reluva)), the saber's glow not
  drawn ([efx.md](../../formats/efx.md)), and the video settings'
  defaults. Seen again with those fixes, both games started on their
  default settings: the level's brightness and the saber's glow match,
  and Create Server matches line for line. The Video page then differed
  in texture detail and filter; with `r_picmip` (1) and the filter
  (bilinear) taken from their registration (0x47edcf, 0x47f18c), not a
  quality preset, it matches too (a third shot).
- Single player side by side with the retail game's screenshots and a
  recording (November 2026, 800 x 600, windowed): the main and new game
  menus and the logo, the loading screen, the opening crawl and
  kejim_post's opening scene (subtitles and widescreen bars), the
  in-game save and load pages, the datapad's mission, weapons and Force
  pages, and yavin_canyon's and yavin_swamp's fog from six places. What
  differed and was fixed: the levels' empty sky black instead of the
  fog's colour, models unfogged, Raven's `GE192` alpha test unknown (the
  swamp's grass sprites hid what stood behind them), and list columns
  and edit fields limited by letters instead of pixels. The datapad's
  frame and the Force page's icons looked softer in the original at
  800 x 600; a second set of screenshots (December 2026, 640 x 480, the
  defaults but windowed) shows them as sharp as Reluva's there: the
  softness comes only with the larger window, for a reason not known. One
  difference remained, the Force bar's moving static sharp and speckled
  in Reluva: Reluva drew every picture without mipmaps, where the
  original's no-mipmap registration leaves scripted shaders to their own
  keywords ([shader.md](../../formats/shader.md)). Fixed, it matches.
- Item effects side by side with a recording of the retail game
  (December 2026, kejim_post): the thermal detonator's blast and ring,
  the detonation pack's blast, the trip mine's beam and blast match.
  Force Lightning's bolts, forks included, and the player's pose in
  third person (the hand raised forward at head height) now match too.
  In first person, holding a gun, the flash fills the left third of
  the view as the original's does: the near-white share of the picture
  while casting came to 7.8% on average in Reluva (peak 17.5%) and 5 to
  10% in the recording (peaks 9 to 25%). Its glow lives 30 ms
  (`force/lightningwide.efx`), so how many overlap, and so how far the
  white spreads, follows the frame rate: Reluva at 23 frames a second
  drew a third as much, matched with `timescale 0.35`. With the saber
  the game draws the body's arms in first person instead (its
  first-person saber skin), so the hand is seen in front of the flash.
- The network protocol beyond its tables and Huffman code (which are
  jk2mp.exe's own): a match played against the retail game both ways,
  on Windows (November 2026), Reluva hosting and joining
  ([systems/network.md](systems/network.md)).

## Inferred

- Text (`deformVertexes text0` to `text7`) on each surface, where the
  original, drawing a run of surfaces with one shader together, writes
  it once over the run; and autosprites on models facing the camera in
  the model's own space. Both from Quake III's GPL source; no shipped
  shader uses either ([shader.md](../../formats/shader.md)).
- 1.03's force feedback: an effect not starting again within `ff_delay`
  ms, the shake's duration taken as µs, and which of IFC's kinds of
  device a controller is
  ([force-feedback.md](systems/force-feedback.md)).
- EAX: how obstruction and occlusion are applied to a sound's two paths
  and their lows; that music gets no reverb; that multiplayer's EAX is
  single player's ([eax.md](systems/eax.md)).

## Guessed

Nothing at present.

## Settled

- Saved games go both ways: one of the original's loads in Reluva, and
  Reluva's (`kejim_post`, a save the player makes and an autosave) load
  in the original with their models drawn and their pictures the right
  way up (December 2026) ([systems/sp-saves.md](systems/sp-saves.md)).

- Single player's `GetBoltMatrix` (jk2sp.exe 0x452e70) doesn't turn
  its result, unlike multiplayer 1.02's. Reluva had turned it, and the
  client game, which measures the spine's twist from the motion bolt
  (0x200398e0), twisted every player and NPC by about 90 degrees split
  up the spine: Force Lightning's arm pointed to the side. Fixed, the
  third-person pose matches a recording of the original (December 2026)
  ([systems/sp-ghoul2.md](systems/sp-ghoul2.md)).

- Saving is refused only under an in-game cinematic: the check reads the
  flag `CL_PlayCinematic_f` (0x404920) keeps from its caller and the
  server's state, which a plain `cinematic` leaves running
  ([systems/sp-saves.md](systems/sp-saves.md)).

- A saber's trail's second triangle takes its alphas from the first's
  corners as jk2mp.exe (0x413d50) and single player's game DLL
  (0x200516e0) leave them ([efx.md](../../formats/efx.md)).

- `videoMap` textures play their video: kejim_post's Mon Mothma
  hologram (`textures/video/mon_mothma`) matched the original's
  screenshots ([shader.md](../../formats/shader.md)).
- The level's fog (`yavin_canyon`, `yavin_swamp`) covers everything,
  fogged by distance from the eye: six places compared with the
  original's screenshots matched once frames cleared to its colour
  ([rbsp.md](../../formats/rbsp.md)).
- Single player plays a level's music from its start. A recording of
  the retail game (November 2026: a new game, kejim_post) matched
  against the level's tracks: `impbaseb_explore` plays in step with it
  from within a few seconds of the level's opening scene starting, under its
  dialogue, and loops when it ends, as Reluva's first
  `S_StartBackgroundTrack` starts it. The original lets the files go
  after that call and starts the track again from its start at the
  first snapshot (0x402380, 0x475450, 0x427310). In a fight later
  (the recording's 280 to 300 seconds) the explore music stops; none of
  the level's tracks is heard clearly through the gunfire, and about
  20 seconds after the last shot the explore track comes back part way
  through. A second recording of each (December 2026, `developer` set,
  the same fight) matched against the tracks: the original's game asked
  for action at 29.9 s (`cs 907 "action"`), its action piece started
  0.7 s later, it asked for explore 7 s after that, action played on
  for 9 s more, and explore came back 69 s into its track. Reluva
  played action for 13 s and brought explore back 68.5 s in. A third
  recording of Reluva's (`s_debugdynamic 1`) shows each step as
  `dms.dat` has it: action from its start at once, explore asked for 6 s
  in, `action_tr1` taken at its 8.91 s exit (the lead counted), and
  explore back at its marker2, 69.81 s; but each switch was heard the
  0.74 s lead early, which Reluva now delays as the original's stream
  does ([systems/sp-music.md](systems/sp-music.md)). A fourth, with
  that delay (December 2026), matched against the tracks: action
  from its marker1 (30.23 s), `action_tr0` taken by its 38.22 s exit
  and heard 0.3 s before it (the window's edge), and explore back at
  its marker3, 119.97 s; each heard 0.91 to 0.94 s after its console
  line, where the third recording's were heard 0.16 to 0.17 s after
  theirs, so the 0.74 s lead is now heard and the rest is the
  recording's own lag.
- The game reads shader scripts in `shaders/` only, not `scripts/`:
  `jk2mp.exe` lists `shaders` for `.shader` files (0x490391, the only
  folder it names for them), and neither executable holds the name
  `scripts`; the paks have the 29 scripts there. Reluva reads only
  `shaders/` for it ([shader.md](../../formats/shader.md)).
- The multiplayer engine runs `mpdefault.cfg`, then the player's config
  (`jk2mpconfig.cfg`, unless in safe mode), then `autoexec.cfg`
  (0x429aac–0x429ad4); `jk2sp.exe` and Elite Force's engines run
  `autoexec.cfg` too ([systems/syscalls.md](systems/syscalls.md)).
- Multiplayer's bots use their own waypoints (`botroutes/*.wnt`), not
  Quake III's botlib areas: the paks hold no `.aas` file, and
  `jk2mpgame.qvm`'s only area-system call is 303, an entity's
  information, which needs no `.aas`
  ([systems/game-calls.md](systems/game-calls.md)).

- Multiplayer 1.02a has no Ghoul2 collision: hits and the saber's
  contacts are the entities' boxes. `jk2mp.exe`'s trace call (game call
  24, 0x44ae57) passes the game's ninth and tenth arguments on as the
  trace flags and level of detail, but the QVM pushes only seven, and
  the engine never reads them: its entity clipping (0x4508f0) and
  `SV_ClipToEntity` (0x450840) only trace the boxes and keep the
  nearest, and `CM_Trace` clears the trace's 16 Ghoul2 records
  (0x426aa1), so they come back all 0. Neither module makes a Ghoul2
  collision call (`qvm-info`: the client game's 278–299 and the game's
  582–599 are the instance, bolt and animation calls). The GPL source's
  Ghoul2 collision in `SV_ClipMoveToEntities` and the client game's
  `CG_G2TraceCollide` come from a later version.

- Multiplayer 1.02a speaks network protocol 15: `jk2mp.exe` registers
  `protocol` as 15 (the value pushed at 0x44dde9), as its recording's
  name (`demos/JK2FFA.dm_15`) suggested.
- The multiplayer engine registers the server's settings before any
  game, with the defaults its calls give (`sv_hostname` `noname`,
  `sv_maxclients` 8 latched and not archived, `fraglimit` 20...), read
  from `jk2mp.exe` ([systems/syscalls.md](systems/syscalls.md)).
