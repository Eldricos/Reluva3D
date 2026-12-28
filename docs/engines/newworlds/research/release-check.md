# Star Trek: New Worlds: the fix plan, checked against the release files

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

**Sources.** The release install: STNW.exe (build of 17 Aug 2000), the .cat archives, level.dat and Media/, and recordings of the original being played. Every value in this plan comes from them; the names of the exe's records and fields are Reluva's own.

**Clean-room rule.**
- No code of the original is copied.
- The fixes are written as release behaviour and release data, and each comes with the exe address where it can be checked.
- The one-off analysis scripts are not in the repo; Phase 0.1 replaces them with `reluva-tool newworlds exe-dump`.

## What checking the release changed

Checking the release showed that on these points the rebuild already matches it. **Do not change any of the following:**

- **Resource top-ups.** Only J3 has them in the release, and their amounts are all 0.
- **Win conditions.** F14, K14 and R14 win on the Metar core scan alone; each success collator needs 1 input. R9 has no science-block fail monitor.
- **Per-mission numbers that already match.** These per-mission timers, thresholds and objectives match the release: F1, F2, F3, F8, F12, K1, K2, K7, K8, R1, R8 (supply vehicles and storm), R9, R12, and J1, J3, J4, J7, J8.
- **Stances.** All of them, in every mission.
- **Starting stock, including nitrium.** The release standard is 400 T, so the rebuild's 4000 units are right. Special stocks match: F12/K12/R12, J7, R2 and R8.
- **Build costs and vehicle build values.** All of them.
- **The four special vehicles.** Their need for the defensive weapon and artillery is genuine. They are not unlocked per mission, and neither are work bees.
- **Starting buildings of type 158/172** in F12, F14, K12 and K14.
- **The 20 Hz tick and the 0.8 s script second.**
- **The briefing hold-flag data** in `briefing_data.cpp`. The rows are right; only the playback ignores them.
- **The Romulan shield-generator sound.** It is fshield.wav in the release too.

## Phase 0: groundwork (do first, the later fixes depend on it)

**Status: done.** See [exe-tables.md](../formats/exe-tables.md).
- Added `exe_image`, `x86_calls` and `exe_tables` in `src/engines/newworlds/` (listed in `CMakeLists.txt`).
- `reluva-tool` gained `exe-calls`, `exe-dump` and `exe-check`; `cat-list` now shows resource ids.
- `exe-check` covers stances, starting stock and briefing steps for every campaign and joint mission: 187 tables with 4 differences. The differences are briefing pages the rebuild leaves out (J6 R step 4, K2 K step 3, R1 R step 6, R2 R step 3); fix them with 1.6.

**0.1 Put an exe table extractor in the repo.**
- The rebuild's data came from tooling that isn't in the repo (it mentions `scripts_out/*.json` and `docs/formats/newworlds/exe.md`, and neither is present).
- Add a `reluva_tool exe-dump` command, written fresh from the release analysis. It should:
  - Walk the static-initialiser code, using `push imm` followed by `mov ecx,obj` and `call ctor`, with the argument count taken from each callee's `ret N`.
  - Emit JSON per mission: sides, stances with tolerance, starting objects, AI unit orders, script nodes, materials, officers, briefing scenes and debrief scenes.
  - Emit the flow table, build lists, the cost table, portrait tables, tile, decor and sky tables, and planet records.
- Every later data fix should be generated from this output, not typed by hand.
- Key constructors and tables, all release addresses:

  | What | Address |
  |---|---|
  | level record | `0x4bda50` |
  | level data | `0x582c77` |
  | side setup (21 args) | `0x582acc` |
  | stances | `0x582912` |
  | stock unit / set | `0x5babf0` / `0x57ccff` |
  | materials set | `0x5bf630` |
  | starting object | `0x58229a` |
  | position | `0x408f20` |
  | script nodes (0x170 bytes) | `0x57dd46`, `0x57debb`, `0x57ef3c`, `0x57f3b3`, raid `0x5810c4`, scan `0x57e637`, spawner `0x580f34`, top-up `0x5805e3` |
  | research | `0x5821c4` |
  | build entry | `0x5b9140` |
  | cost setup | `0x57018f` |
  | briefing scene (15 args) | `0x4de050` |
  | planet | `0x4ddfc0` |
  | flow table | `0x659f60` |
  | portraits | `0x251264` (small) and `0x25175c` (large) |
  | tile tables | `0x25c058` |
  | decor | `0x25c404` (models), `0x25c6a0` (shadows), `0x25c9bc` (low-detail) |
  | sky | `0x25c0d0` |
  | dialog slots | `0x6580a0` |
  | default debrief | `0x827c08` |

- **Check:** re-generate the current tables and diff them against `ai_data.cpp`, `start_data.cpp`, `economy.cpp` and `briefing_data.cpp`. They should agree except where this plan says otherwise.

**0.2 Read resource ids in the .cat archives.**
- `CatEntry` (`cat_archive.cpp`) should keep the u32 id in entry bytes 4–7, containers included, and allow lookup by id.
- The id is `(archive# << 24) | seq`, where archive# is the position in the exe's archive list at `0x23be4c` (0 misc, 1 glblgui … 23 glblgame).
- Model descriptions (.mdl) live only in misc.cat.
- The exe refers to resources only by these ids, so Phases 3–4 need this step.

## Phase 1: game flow and briefings (largest effect on play)

**Status: done.**
- 1.1/1.2: `nextLevel()` holds the flow table, and `exe-check` checks it. After the report a won mission goes on to the next, and a lost one is played again.
- 1.2, progress: game.ini keeps it, as the release does (`campaign.{h,cpp}`).
  - FedLevel, KliLevel, RomLevel (and TauLevel, MetLevel, HubLevel) hold each side's furthest level, by its place in level.dat, counting from 1 and skipping comment lines. The flow table numbers levels the same way.
  - A win writes the next level's number if it is higher (0x4de3b0, called from 0x4ded6c).
  - The game's mission list offers a side the levels up to its number (0x419480). The tutorials are always offered, and a flag at 0x6abe18 unlocks everything.
  - The installed values 1, 2 and 3 are F1, K1 and R1.
  - The engine reads and updates the game folder's game.ini this way. The missions page marks levels a side hasn't reached yet.
- 1.3/1.4: the last scene stays up until MISSION, NEXT skips to the next scene, and steps carry the hold flag.
- 1.5: the debrief opens on the race's emblem, then shows the report.
- 1.6: pages are drawn in the game's dialog slots, and the four missing pages are back.
- 1.6, the scene dialog slot: it places dialog 101, which holds the briefing's second view (0x4d7cb5, 0x4d7d19).
  - Over a scanner step it shows the playfield; over the playfield and the other views, the scanner.
  - Reluva draws it in its slot. Over a relief step, the playfield is drawn once as the step begins, not live.
- 1.7: briefing models are lit in their own race's colour.
- 1.7, the ghost alpha of 0.333 (the renderer's alpha, set and then restored). The exe uses it in three places:
  - Views 2 and 3: the briefing's model, under its race's light (0x4d87a5).
  - View 3, the landscape too, lit (0, 0.5, 1) (0x4d868a). No release briefing uses view 3.
  - Play: the hologram of a building being placed, lit pure green where it can go and pure red where it can't (0x5416c0). Reluva now draws it that way.
  - **Done since:** the model views now follow the exe.
    - Every briefing model in a model view is drawn a third opaque, whatever its race, lit by its race's colour (ambient 0).
      - The alpha goes into every vertex on every draw path (renderer slot +0x7c, 0x568820), and a texture's own alpha only multiplies it (0x5682b0).
      - F1's and K1's temple is the same model with the same view code.
      - Checked since against the J6 Klingon recording's shield generator (2026-11-13): seen close up, the briefing's red grid shows through it across the whole model, and its brightness is that of a third over the dark wallpaper (a solid, flat-lit model would be about three times as bright), so the original draws it see-through as traced. Seen small, it had looked solid. The trace: 0x4d87a5 sets the renderer's alpha to 1/3 (+0x7c, 0x568820: +0xb0, and 0x55 into +0x2e0, every TL vertex's alpha) for the whole model draw, restoring it only after (0x4d88f5); blending stays on (both blend-off paths need +0xb0 >= 1), SRCALPHA/INVSRCALPHA, depth tested and written (mode 3). The side's wallpaper is drawn first (0x4d85a9, depth off) and nothing after, so a pixel is a third the model (texture x the side's colour) and two thirds the wallpaper; view 3 lays the terrain between, itself a third opaque, lit (0, 0.5, 1).
    - The exe's view 4 also shows single objects, solid (0x4d8931).
      - Six briefing steps do this: CD1's power station and Klingon BOP, CD2's Klingon hub and landing pad, J6 Klingon's Metar colony hub, and J7 Klingon's Hubrin.
      - The generated table had mapped them to the star system. Its rows are now patched by hand to show their object solid (`BriefingRow::solid`).
- 1.8: the movies already matched the release.

**1.1 Campaign chain**
- Change: add `nextLevel(shortName, side)` to `levels.cpp`, generated from the flow table at `0x659f60` (49 records of `{prev[6], next[6]}`).
  - **Federation:** F1 F2 F3 J1 J2 J3 J4 F8 J6 J7 F12 J8 F14 J9
  - **Klingon:** K1 K2 J1 J2 J3 K7 J4 K8 J6 J7 K12 J8 K14 J9 *(the earlier report was wrong: the Klingons do play J2 and J3)*
  - **Romulan:** R1 R2 J1 J2 J3 J4 R8 R9 J6 J7 R12 J8 R14 J9
  - **Training:** C1 stands alone; C4, C5, C6, C7 and C8 run as a chain.
  - **No next level:** J9, the bonus missions F15/K15/R15, the E levels and the D levels.
- Where: `levels.cpp/.h` and `mission_viewer.cpp` (`endFlow`).
- Check: a pass moves to the next level and a fail replays the same level.

**1.2 What happens after a mission**
- Change:
  - **Pass:** go to the next level and start with its briefing.
  - **Fail:** replay the same level, including its full briefing.
  - **Quit, J9, or no next level:** return to the main menu (the front end; the missions page when the run was started there).
  - **Progress:** on a pass, save the highest campaign level reached per race, the way the release writes `<Race>Level=<id>` to game.ini.
- Release address: `0x4decb0`, `0x4dfaf0`, `0x4de3b0`.
- Where: `mission_viewer.cpp` (around lines 3679–3690) and the launcher's config.

**1.3 How the briefing ends**
- Change:
  - Stay on the last step instead of calling `stopBriefing()`.
  - Add a **MISSION** button, which starts play, and a **NEXT** button, which skips to the next step and is hidden on the last one. Their tooltips are "Begin Mission" and "Skip to Next Scene".
  - A step ends only when its time is up *and* its voice clip has stopped.
  - Drop the 5 s fallback for rows that come from the exe table.
- Release address: `0x4e19c0`.
- Where: `mission_viewer.cpp` (around lines 3469–3560).

**1.4 The briefing hold flag**
- Change:
  - Add `bool hold` to `BriefingStep` and copy it from `BriefingRow` (`briefing.cpp:68-80`).
  - When a held step ends, the briefing stops and sends `<Fed|Kli|Rom>_scene_NN_clear` "done" to the mission script. It continues when the script sends "show"; a sender named `scene_N` jumps to step N.
  - The DSL needs a way to send and receive these messages.
- Release address: `0x4d8130`, `0x4d7620`.
- Where: `briefing.cpp/.h`, `mission_script.*`, `mission_viewer.cpp`.
- Check: the 7 held scenes (F1/F1006, F2/F2006, F3/F3006, J4R j4r005 and j4r009, R2/R2006, MarkL1).

**1.5 The debrief**
- Change:
  - Play the level's own pass or fail scene list. If it has none, play 5 s of the race emblem followed by 30 s of background plus report, then wait for Continue.
  - The win background is the emblem screen. The lose pictures are `f_/k_/r_lose01-06.lbp`, in glblgui.cat.
- Release address: default list at `0x827c08`; picture tables at `0x657eec` and `0x65800c`.
- Where: `mission_viewer.cpp`, `briefing_data.*` (the extractor should also emit the debrief lists).

**1.6 Briefing text boxes**
- Also fix the four pages `exe-check` reports as missing from `briefing_data.cpp`: J6 R step 4 page 3, K2 K step 3 page 3, R1 R step 6 page 3, R2 R step 3 page 4.
- Change:
  - Add the text-dialog slot and scene-dialog slot to `BriefingRow` (scene arguments 4 and 5).
  - Draw each box at 184×144 in one of 7 slots: (20,20), (220,40), (420,20), (20,180), (420,180), (20,340), (220,320). Positions are scaled from 640×480.
  - Centre the `~HEADING~` and wrap the body at 160×108.
- Release address: `0x6580a0`.
- Where: `briefing_data.*`, `mission_viewer.cpp` (around lines 1682–1720).

**1.7 What each briefing view does**
- Change:
  - The release numbers its views 0 SCANNER, 1 PLAYFIELD, 2–4 object views, 5 LOGO, 6 BACKGROUND. The rebuild's 0–5 numbering differs, so re-map it.
  - The compass shows only in views 0 and 1.
  - Sound effects play only in view 1.
  - The comms dialog shows only in view 5, and the background dialog only in view 6.
  - Ghosted models are drawn at alpha 0.333 with a tint by side: Fed (0.27,0.64,1), Klingon (1,0.64,0.5), Romulan (0.27,1,0.64), others (0.5,0.5,1). The ghosted landscape uses (0,0.5,1).
- Where: `briefing.*`, `mission_viewer.cpp`.

**1.8 Movies**
- Change:
  - Esc is the documented skip key (Readme). The player also ends a movie on '.' and pauses on Space (see "Movie skip keys"); Reluva has dropped its extra skip keys.
  - Startup plays LOGOS then STNW.
  - J9 ends with FEDWIN, KLIWIN or ROMWIN.
  - Drop any plan for a "noabort" rule; the release has none.
- Where: `movie_player.cpp`, `newworlds.cpp:153`.

## Phase 2: rules and mission data

**Status: partly done.**
- Done:
  - 2.1: attack tolerance, generated from the exe and counted per target and attacker.
  - 2.3: the advanced mining station can be built. Its creation code builds it from the same parts and figures as the mining station; only its hit points, model, sensor range, cost and requirements differ, so it mines the same.
  - 2.2: the labs and the Romulan vehicles' requirements now use the exe's names.
  - 2.4: in K7, a destroyed escape pod no longer fails the mission.
- Not needed: 2.7. The rebuild uses `transporter-pad` as its id for every race's landing pad, and only the portrait is wrong (Phase 3).
- Open:
  - 2.3, storage facility: **done** ([exe-tables.md](../systems/economy.md#the-build-menu)). It's first in every race's build list, free, and shown once its prerequisites stand: the resource processor (the Klingons' also the construction yard). No mission hides it. Reluva had kept it out of the menu; it's now orderable. Its build time is since the cycle estimate from its deconstructed model (see "Building times").
  - 2.5, the first random raid: settled (see "Still unknown"). A woken timer fires one period later, and the scripts now follow that.
  - 2.6, J1 and J6: **settled** ([exe-tables.md](../systems/economy.md#colony-size)). The Klingon landing pad (type 73) is already placed, as `transporter-pad`, and counted, as the exe counts it; the starting sizes are the recorded 35 and 47. The earlier note that adding it gave 36 and 48 was out of date.
- Starting objects, checked for every campaign and joint mission: these are the only gaps. The other differences are colony-hub variants.
- Map position from the exe's position records: a = 4y + ⌊sy/2⌋, b = 512 − 4x − ⌊sx/2⌋ (all three J4 hubs land exactly on their start_data positions with 512).
- Each actor type registers its creation function through 0x5ae4ab: (function, class mask, type, race, ..., ...). The class mask is the rebuild's `mask`. In the creation functions, 0x5c2180 sets the sensor range and 0x5bac20 a cargo hold's capacity.

**2.1 Attack tolerance**
- How it works in the release:
  - Each stance table has 7 pairs of (stance, tolerance).
  - When a side becomes neutral, its hit counter towards that attacker is reset and its threshold is set to the tolerance.
  - Each shot at a neutral side adds 1 to that side's counter for the attacker. When the counter reaches the threshold, the target turns hostile (3) towards that attacker only.
  - This applies to all sides, not just the player.
- Release address: `0x582912` (stances), `0x5cde40` / `0x5cdec0` (counter), shots at `0x5c2d47` and `0x5c2ef2`.
- Values: mostly 1; the Taubat 5 in most missions; R1 Romulans 3 towards the Taubat; F3 Klingons and Romulans 0 for slots 0–3. The checks disagree on a few rows (R2, J1 and J3 Taubat = 1?), so **generate them with 0.1**.
- Where: add `std::array<int8_t,7> tolerance` to `SideInfo` (`ai_data.h:77`); replace `touchyNeutral_` (`mission_sim.cpp:495`) with a counter per (target, attacker) pair.

**2.2 Romulan lab ids are mis-named**
- Change: the release names are 179 shield buffer, 307 tracking systems, 308 disruptor matrix, 309 energy lab, 310 sensor lab, 311 infiltration lab.
  - Romulan science vehicle 63: needs `{vy, sci, sensor-lab}`.
  - Romulan tank 148: needs `{vy, sci, disruptor-matrix}`.
  - Romulan cloaked tank 35: needs `{ext, energy-lab}`.
  - Romulan cloaked APC 230: needs `{hub3, dw, da, sensor-lab}`.
  - Remove lab-308 and lab-309.
  - Labs per race: tracking systems for all three races (the Federation has it too, as 293); disruptor matrix for Klingons and Romulans; sensor lab for all three.
- Release address: name table `0x671ab4`, id rows `0x671ce8`.
- Where: `economy.cpp` (labs block, `vehicleTypes()`).

**2.3 Missing buildings**
- Storage facility:
  - Requirements: Federation 122 needs 26; Klingon 32 needs 53 and 51; Romulan 66 needs 121.
  - Cost 0.
  - Raises storage capacity when built.
- Advanced mining station:
  - Federation 163 needs 162, 160, 26; Klingon 189 needs 192; Romulan 173 needs 176, 175, 121.
  - Cost {0,18,92,15|75|7,0,1600}.
  - Its output rate: **settled**, the same as the mining station's. The two creation functions (Federation 45 and 163, Klingon 52 and 189, Romulan 65 and 173) are identical but for hit points (900 against 400) and sensor range (1666 against 2500), and nothing in the mining code tests the advanced types. Reluva already mines it that way.
  - Map 163/189/173 in `start_data.cpp` to this building, not to the mining station.
- CFDs (118, 207, 208) must never be orderable. Missions place them through the spawners `*_build_CFD`.
- Where: `economy.cpp` (`buildingTypes()`), `start_data.cpp`.

**2.4 K7 escape-pod fail**
- Change: the pods are scan raids. Destroying one only sends "lost" and does not fail the mission. Change `on destroyed escape-pod-1/2` to `on beaten …`, which never fires (as in R9), or remove those lines.
- Release address: raid update at `0x5b64d0`, the futile message at `0x5b6a08`.
- Where: `mission_scripts.cpp` (K7 fails).

**2.5 When the first random raid comes**
- Change:
  - The Klingon scripts fire the first raid at delay D; the Romulan scripts fire it at D plus one period P, for identical data (K14 vs R14).
  - Read the type-11 timer script node's runtime code to see whether it fires when woken or after its first period, then make every mission's script consistent.
- Where: `mission_scripts.cpp` (all random-raid pairs).

**2.6 Missing starting objects**
- J1 and J6: add a Klingon landing pad (type 73), in play, at (54,85) in J1 and (226,297) in J6.
- J4 crates: **done.** They are each race's cargo pod, not pickups to collect. Types 19 (Federation, 80 t hold), 60 (Klingon) and 79 (Romulan, both 160 t) share class 0x20. Their "pickup" component (0x5beb50) is only a model attach point, like "muzzle". J4 places them with null cargo, labelled "Captured Colony" (Klingon) and "Wrecked Colony" (Romulan). The rebuild draws the 16 of them (`startPods` in `start_data.cpp`) with each race's pod model, where the fog has seen them, and nothing takes them in.
- Then check whether the extractor drops these types in the K and R missions too.
- Where: `ai_data.cpp`, `start_data.cpp`.

**2.7 Klingon type 73 name**
- Change: type 73 is the Klingon **landing pad** (its portrait is kief). Rename it from "transporter-pad" in `start_data.cpp:49` and in the portrait table.

## Phase 3: portraits and models

**Status: done.**
- 3.1: the APC portrait pairs are swapped back. Main had already fixed the Klingon building portraits.
  - Every small portrait the rebuild names now matches STNW.exe's table (`exe-check` with the GUI archives).
  - The building portraits match too, except the advanced mining stations' `fms2`/`kms2`/`rms2`. Those only matter once advanced mines can be built (2.3).
- 3.2: no change needed.
  - The exe's actor-type → model description table (0x65b51c) gives 55 `fedapc.mdl` and 56 `fedapcwt.mdl`, and they carry `fctp.geo` and `fapc2.geo` respectively, which is what main uses.
  - Every other type's model checks out the same way: 146 match, none differ.
  - 11 types have no model description in misc.cat. These are static-model buildings, so there is nothing to compare.

**3.1 Portraits**
- Change:
  - Swap the APC pairs: 55 → fapc_s, 56 → fapcwt_s, 40 → kapcwt_s, 88 → kapc_s.
  - Klingon buildings: 49 and 73 → kief; 75 → ka; 68 and 214 (accommodation) → kcho.
  - Better: load both portrait tables from the exe by id.
- Release address: `0x251264` (small), `0x25175c` (large).
- Where: `mission_viewer.cpp:30-56`.

**3.2 Fed APC types 55 and 56**
- Change: give each its own model description, `fedapc.mdl` for 55 (main part only) and `fedapcwt.mdl` for 56 (with turret and gun). Drive the turret only on 56.
- Where: `start_data.cpp:88-89`, `model_pose.cpp`.

## Phase 4: world rendering and sound

**Status: mostly done.**
- Done:
  - 4.1: tile slots come from the exe's tables. gmf-fit no longer flags the slots main's fitted order got wrong.
  - 4.2: ground textures come from the model descriptions' material lists for 275 of the 279 tile models; the rest keep the heuristic. The lists' forms are in [exe-tables.md](../formats/mdl.md#material-lists).
  - 4.3: environment maps.
    - The record is kind 0x10, not 0x0f. It always names glblgame's `ice_env` pair, and the game swaps in the planet's own pair by terrain (0x4e4d40).
    - Units and buildings whose model description list covers every slot now take their textures from it rather than by name. An animated sheet (a door) shows its first frame. Some models the name rule missed are now textured.
  - 4.4: `planet_data.{h,cpp}`, and each planet's own light in the map view, with the sky gradient towards the planet's fog colour.
  - 4.5: each planet's sky dome and band, textured from `mdl/sky/skymNN` and `skybNN`, drawn round the eye behind everything. The missions page's map view now gets its mission's planet (`WorldView::setPlanet`); before, it had neither the light nor the sky.
  - 4.6: decor models by decor slot, with their shadows (`tree_s`, `rock_s`) from the shadow table.
  - 4.7: ambient sounds, played as the play screen's per-tick update does (0x52d803):
    - each tick, a 1-in-100 chance of picking one of the four slots at random;
    - a sound there that isn't still playing plays once, at full volume, up to 16000 across and along from the view.
- Open:
  - 4.2: **done.** The four alpine tiles that fell back (water and the cracks) use a 24-byte record kind, 0x0f (a fixed environment map), that the list reader took as 16 bytes. All 279 tile models now take their textures from their lists.
  - 4.3: **done** ([exe-tables.md](../systems/rendering.md#environment-maps)).
    - The game draws the environment map first, unlit, then the slot's texture over it, blended by the texture's alpha. That was Reluva's guess; the map is no longer lit.
    - .eb0 and .eb1 are the upper and lower halves of the world seen in a reflection. Each face takes the half most of its corners' reflections point into.
    - The coordinates come from the eye's view reflected in the corner's normal, in a fisheye projection, replacing Reluva's view-space sphere map.
    - Settled since: the alpine water's fixed map reflects a level surface in world space, turning slowly with the game tick, unlit, with a teal tint near the camera in the exe (left out: a recording shows none; its map is filtered smooth); the layers' depth bias always puts the texture over the map.
  - 4.4, fog distances: **done** ([exe-tables.md](../systems/rendering.md#fog)). The exe fogs per vertex in software: linear in camera depth from 40960 to 90112 units, with the far plane at 90112, towards the planet's fog colour, the same on every planet. Reluva now does the same in the play views; the map browser and missions page stay unfogged.
  - 4.4, lighting: **done** ([exe-tables.md](../systems/rendering.md#lighting)). Play lighting is now the exe's: one-sided, min(1, ambient + diffuse × max(0, n·sun)), with a world sun 45° up circling once in 819 s, on a black clear. The volcanic worlds' darkness is their own data (diffuse 0.25). The sun starts due south (settled).
  - 4.6, low-detail textures: **done** ([exe-tables.md](../systems/rendering.md#decor-sprites-and-sizes)).
    - The table is each decor slot's far sprite (bush_l, rock_l, spec_l or tree_l). In play, decor is drawn as its model nearer than 40960 units and as an unlit, fogged sprite facing the camera beyond that. Reluva now does the same.
    - The low-detail tile and building models are loaded by the game but never drawn, so Reluva still doesn't draw them.
    - A decor word's bits 19–22 are its size (0.65 to 1.4 times), not a turn as Reluva had it; decor now stands unturned at its size.
    - Slopes: **done.** Bushes, rocks and specimens (slots 0–15) and every shadow lie on the ground's slope at their node, as the game's do; trees and the other solid decor stand upright. Decor on a lower layer (about 3%) sits on its own layer, by the tile model description's slot layers.
  - 4.6, blocking: done. Groups 4–7 close their node of the movement grid (see "Still unknown").
  - 4.7: **settled** ([exe-tables.md](../systems/game-tick.md#the-game-tick)). The game ticks 20 times a second, as Reluva does, and the ambient check runs once a tick. The script objects ticked 16 a second and now tick 20.

**4.1 Tile slot to model**
- Change: replace the guessed places list with the six per-terrain tables of 60 slots. Use the shared slots and the terrain-specific slots 19, 20, 25 and 41–54 as the release has them; no table uses "concact".
- Release address: `0x25c058`.
- Where: `gmf.cpp:164-201`.

**4.2 Ground textures**
- Change:
  - Each tile .mdl in misc.cat carries its own material list: records `{kind, 0, 0, texture-set id}`, in normal and low-detail sets.
  - Bind textures from that list and delete the role heuristic in `ground_textures.cpp`.
  - Walk the .mdl structure; don't pattern-match it, because its header varies.
- Where: `mdl.cpp`, `ground_textures.cpp`, `map_viewer.cpp`.

**4.3 Environment maps**
- Change: material kind 0x10 (not 0x0f, as first thought) is environment-mapped. Use the planet's `lbp/txr/<terrain>_env.eb0/.eb1` from glblgame.
- Release address: chosen per terrain at `0xe4d40`.
- Where: `model_render.cpp`, `model_textures.cpp`. Applying the same .mdl material lists to actor models could also replace the guessed texture names.

**4.4 Planet table**
- Change:
  - Add a planet table: terrain, sky id, decor sets, star-system model, ambient sounds, fog, ambient light and diffuse light.
  - Read it from the planet records, then use it in `map_viewer.cpp` (sky, light, fog), in `model_render.cpp:68`, and in `star_system.cpp` (the planet comes from the level record, so the string-table guessing goes).
  - Colours are stored in memory as R, G, B.
- Release address: records at `0x8294a0` (stride 0x38), built at `0xe38e0`.

**4.5 Sky**
- Change: replace the gradient with the sky models `skym/skyb NN` from misc.cat, using the textures in `lbp/txr/sky/skyNN/`.
- Release address: `0x25c0d0`.
- Where: `map_viewer.cpp:1061-1070`.

**4.6 Decor**
- Change:
  - Read the decor slot as `(raw >> 12) & 31`. Only groups 1, 2, 3, 4 and 7 occur.
  - Take the models, shadows and low-detail textures from the release tables.
- Release address: `0x25c404`, `0x25c6a0`, `0x25c9bc`.
- Where: `gmf.h:56`, `map_viewer.cpp:526`, `ground.cpp` (blocking).

**4.7 Ambient planet sounds**

| Terrain | Sounds |
|---|---|
| Desert | dgust1-3 |
| Alien | mrwind1-3 |
| Red | steam1-3 |
| Volcanic | lavafl, lavasp |
| Alpine | crix1-3 |
| Ice | none |

- These come from the planet records and are in the world archives. Loop them during play.
- Where: `mission_sim.cpp` and the audio code.

## Still unknown (find in the release code before guessing)

- **Building times: sections done, weighed by the bee's cycles** ([exe-tables.md](../systems/construction.md#construction)).
  - Each building's four sections are read from its deconstructed model and weighed by its bee's cycles: a cell of a face each, 800 × 1200. Fewer than four bees leave sections waiting, as the game's do.
  - A cycle is 18 ticks (0.9 s). But the largest section's cycles × 0.9 s still misses the recorded times by about 10 s either way, so the timed buildings keep their recorded times.
  - Every untimed building with a deconstructed model now takes an estimate from its cycles: 12.9 s + 0.696 × (the largest section's cycles × 0.9 s), the line through the 18 timed buildings (within 6.8 s of them). That covers the storage facility, transporter pad, farm, accommodation, advanced generator, advanced mining station, Federation sickbay, and the hub and yard upgrades (`kEstimated` in `economy.cpp`).
  - The Federation's accommodation comes out at 116 s; its model is the largest (165 cycles), beyond the timed buildings' range.
  - **Since, from a recording** (eight Federation builds): the accommodation took 114 s from its first piece, confirming the estimate; but a cycle is about 0.69 s, not 0.9, and the recorded times had counted the bees' trip twice (they ran from the click; Reluva's clock starts at the bees' arrival). Reluva now takes the recording's nine (the power generator too) as timed, the other recorded times less 5.5 s, and the rest at 3.5 s + 0.67 s a cycle, every race alike (the Let's Plays' times fit the same line). Bees move to the next site one by one as their sections finish, as the recording shows (exe-tables.md#construction).
  - No placeholders left: labs, wards, plants and the upgrades without a model of their own are built from their model descriptions' deconstructed models (the advanced stages sharing a type rebuild the improved model), so they take the cycle rule too. Faces now count as cells do (4.3 s + 0.525 s a cycle), which fits the generators (exe-tables.md#construction).
  - Settled since: a piece is 11 ticks in the exe (max(10-tick hop, 7-frame arm) + 1), as the recordings' 10.5. The exe counts a face's cells only; the recordings' extra cycle per face has no source in the code read, so the times keep the recordings' rule (exe-tables.md#construction). Checked since with fewer bees (recordings of 2026-11-15 20:19 and 20:22, a Federation power generator, fpgs_d, its sections 34, 22, 49 and 30 cycles: 19.4, 12.6, 28 and 17.1 s of a bee's work at the timed 28 s): one bee from its first piece (24.5 s), a second joining 43.5 s later once its own site was done, the generator complete 58.5 s after the first piece; Reluva's schedule (a bee to each of the first unfinished sections) gives 60.6 s. The second recording's generator, its second bee 44 s in, finished out of view 55-63 s after its first piece (Reluva 60.6). So the rule holds with one and two bees.
  - The exe's tick rate is 20 a second, as Reluva's ([exe-tables.md](../systems/game-tick.md#the-game-tick)).
- **Movie skip keys: done** ([exe-tables.md](../formats/media.md#movies)).
  - The unpacked BINKPLAY.EXE gives the answer: `/I102` is a borderless, always-on-top window and `/R` a black background.
  - Esc and '.' end a movie, Space pauses or resumes, and Return resumes. A click does nothing, and losing the focus pauses.
  - Reluva now does the same; before, Space, Return and a click all skipped.
- **Decor blocking, done with the movement grid** (see "Settled since").

- **Placeholders checked against the exe:**
  - An APC capturing a building now stops within 1000 of the building's dock DEPARTURE point (0x5fe893, through the dock component's getter 0x5bd640), not 7000 from its middle. The middle is still the fallback where a model has no dock.
  - A scan's and a meteor's target size is now the target's model bounds radius (`World::radiusOf`), not 6000 or 1000. Officers board from, and leave for, buildings within reach of that radius too.
  - A path step is one movement node, 1024 units.
  - Not found at first, all settled since (see "Movement placeholders"): a waypoint is reached at its node exactly; units keep apart by node reservations; there's no beam-down; a site is named by the object's own label. A native side's building going up in 40 s, Reluva's own, traced since: in the game no native side ever builds (no native slot has a build order; every order goes to its side's colony and bees, 0x5e12f0 -> 0x5f0a60), and the player's own side's orders (CD1's, MarkL1's) go to the player's colony: Reluva's now do (`AiSides::setPlayerBuild`), and the 40 s is left for a case no mission reaches.
  - The other approach distances are matched (see "Docking approaches"): 3000 is the dock-in's pathing threshold (0x5ef7ba) and the personnel transport's stop (0x602165), 10000 the long approaches (0x60260d, 0x603c9b).

- **Map fields** ([exe-tables.md](../formats/gmf.md#map-tiles-and-decor-words)):
  - The tile record is mapped.
  - Reluva's "underlay" flag was the pad flag. Its guessed ground texture, drawn through every concrete tile's alpha, is gone.
  - Decor bits 8–11 have no effect, 12–16 are the slot, and 23 is "present".
  - Faces' layers: each ground tile's model description ends with its texture slots' node layers, numbered as the movement nodes' layers are (14,314 of 14,317 open nodes have a face of their layer under them). Units are drawn on their own layer's ground, so one under a bridge stands on the riverbed, not the deck. Shots still take heights from the top surface. Decor now sits on its own layer's surface (the 3% under overhangs and on bridges). The five terrain-code layers are the Tricorder's, one per scanner sheet (0x531a50), as Reluva already draws them.
- **Starting concrete:** the colony's pad is the map's own concrete. The pad-flagged tiles are concrete models (F1: 22 round the hub, K1: 23), drawn with their own textures. Reluva's overlay, which painted the planet's concrete over the flat ground within two tiles of the hub, is gone.
- **Shot hit test** (0x5ca730, 0x5ca870):
  - The same sphere test as Reluva's: the model bounds radius, the path stretched a quarter each way.
  - Every kind of shot is tested in three dimensions, bolts and pulses included. Candidates are those whose middle lies within their radius of the box round the tick's path. Reluva now does both.
  - The line of fire also skips objects of class bit 14 (0x5ce6de).
  - The order: the game takes the first object its spatial index lists (0x5ca847), not the nearest. The index is a quadtree used at a fixed depth of 8: a 256 × 256 grid of 65536-unit cells, offset by (2605056, 4276224) (0x5ce038), each a list in the order objects entered it (a new one, or one moved into another cell after its update, goes to the end: 0x5ce980, 0x5cee10). The query walks the cells the path's own box covers, row by row (y, then x), each list from its oldest. Reluva does so (`Unit::cellEntry`, refiled before the shots each tick). Checked since: the game's world origin is the map's middle on both axes (0x4f62e0: a block's middle at (bx - W/2 + 0.5) x 16384, y alike with H; the level records' positions converted the same way, 0x5a64b0), so the index's cells sit (W x 8192, H x 8192) further on than Reluva's corner origin had put them, the same only on maps whose width and height in blocks are multiples of 8; Reluva's `indexCell` now shifts by half the map (state version 35). The order objects update in (the tick 0x52d260; the object loop 0x5ce3f0 -> 0x5cfb40) differs from Reluva's and is kept: the game walks the index's occupied cells in the order each was first occupied, each cell's objects in their entry order, and runs each object's whole update at once (its tasks: movement, firing, a projectile's flight; then its components), refiling it in the index straight after (moved on into a later cell, it isn't updated twice: a tick stamp stops the cell); the sides' and AIs' parts run after every object, their orders taking effect the next tick. Reluva had run every unit's movement, then every unit's combat, then the projectiles, in creation order, refiling once. It now walks the index as the game does (`World::combatTick`, `cellOrder_`): the occupied cells in first-occupied order, a cell leaving the list when the walk finds it empty; each cell's objects in entry order; each unit updated whole (where it was kept, its move, its firing) and refiled at once, a stamp stopping a cell at an object already updated this tick; projectiles are objects in the same walk (a new one at its cell's end, flying the same tick if the walk reaches it), and the sides' and AIs' parts run after the world (`MissionSim::step`). The dead go at their own turn in the walk, as the game's (one struck down after its turn goes at its turn the tick after). State version 37; the headless check unchanged in its stuck units (none) and its time.
  - The hub shielding tanks parked beside it (J2, J9) is gone: a recording of J2 shows the starting vehicles parked on the open ground south of the colony, not by the hub (below).
- **Deposit kinds:** confirmed as kinds 1–6 = dilithium, talgonite, silicon, kelbonite, magnesite, dolamide (the Tricorder's names, 0x530313). Each refines into the material in the same place (0x5bb2b0), with the mixed-ore cycle of 8 (0x60457b). Reluva already had all of this.
  - The cycle counter is now one for every mine of every side, as the exe's single global (0x85fab0); the mission keeps and saves it (state version 17).
- **Message portraits:** each of the exe's mail strings names its sender's face, a number into the race's list of 40 (`~NNN~`, parsed at 0x52ea60). Reluva's per-mission officer numbers already used these lists.
  - Where a mission gives none, the fallback is now each section's usual face, as the lists are laid out: command 1, intelligence 2, engineering 3, security 4, science 5, communications 6, medical 7; Taubat 11, Hubrin 12, Metar 13, Orion 14; Starfleet 27.
  - The Romulan recordings agree.
  - Per message: Reluva's script lines were matched to the exe's mail strings by mission, side, sender and wording (715 of 754 confidently). The 45 whose face differs from the mission's default for their section now name it (`say science:20 "..."`). For example, F1's and F2's scan replies come from officers, and J6's surveys from mission-specific ones.
  - The rest were matched by hand: 37 of 38 have an exe original, 8 more needed a face, and 3 of the first round's J6 faces were corrected (each side has its own specialist: the Federation's 18, the Klingons' 13, the Romulans' 26). R9's "The device study is finished" has no exe original and keeps its section's face.
- **Speech routing:** one stream player, three channels (0x84f0c4): 2 music, 1 speech, 0 announcements.
  - A message's own clip cuts in on channel 1.
  - Won or lost cuts in on channel 0.
  - Objective met, low power and buildings finished are dropped while channel 0 plays; officers' reports while channel 1 plays.
  - A message without a clip leaves both alone. Reluva now routes them so; before, the announcements cut in on the officers' channel.
- **Tricorder:** its relief layers' spacing and each view's camera come from the exe's scanner models and camera constants ([exe-tables.md](../systems/tricorder.md#the-tricorder)). Starship looks straight down with world +x at the top (a recording of J1); Relief fixed looks along −y; the orbit turns per drawn frame (one turn in 12.8 s at 20 frames a second). Sheet k is terrain-code layer k. A recording (F1) settled the full-screen Relief's look: a bounded 64-tile sheet on a black, grid-lined screen, the whole screen wide, a focal of 1.5 screen heights with the cross 10 tiles beyond the sheet's middle, and blips in side colours (exe-tables.md#the-tricorder). Not measured: the other views' and zooms' scale.
- **Cliff walls:** gone. Built as the exe places them, neighbouring ground tiles meet: 96.6% of the 982,059 shared edges have the same vertices, and 99.993% meet once a vertex on the other's edge counts.
  - Reluva's walls came from two sources. One was its edge sampling: the ice cave's arch vertices lie on the same cliff face as its top edge, so walls were drawn where nothing is missing. The other was about 30 real holes in the map data, where a crack's trench or a ramp's side meets a flat edge.
  - The game draws only the tile models (0x4f3c64), so those holes show as holes there too.
- **Crew from orbit:** there is no beam-down timer.
  - The first colony hub takes the whole roster in orbit the moment it's made (the barracks task, 0x5e9900, through 0x5dea30, uncapped). Its update then posts "All available personnel have now beamed down" (0x5e9090).
  - After that, crew only move between buildings, and the transporter pad beams no one.
  - Reluva had beamed crew from orbit to buildings through the pad after a 20 s placeholder; now a building with no pool to draw from waits, and a hub built in play takes the roster.
  - Re-checked: nothing refills the roster later. The "Build accommodations and a Transporter Pad to beam more crew down" text is only the vehicle yard's no-crew warning (0x5f0662). "Cleared the transport vessel" is the demo level's script narration.
- **Smaller items 1–6** ([exe-tables.md](../systems/economy.md#colony-size)):
  - Tricorder field of view: the exe's 40° is a culling cone recomputed each frame, not a field of view. The Tricorder projects as the main view does at zoom 1, as Reluva's already does. Settled since: the display driver's descriptor (0x616480) sets the focal to 0.8 × the drawing region's own width (height plays no part), the Tricorder's zoom staying 1; so the small box's is 0.8 × its 138-pixel widget, and Reluva's matches (exe-tables.md#the-tricorder).
  - "Vehicle Manufacture Delayed! Insufficient crew": a finished yard without its crew, with orders waiting, now reports it (short-crew and the officer's 001) at most every 600 ms, on its own clock.
  - Briefing lights: by the named object's owner slot (the step's name looked up in slots 0–6, 0x582ccc; the slot's colour at 0x4d87a5: 0 Federation, 1 Klingon, 2 Romulan, else (0.5, 0.5, 1)). Reluva lights by the first slot placing the row's type (briefing.cpp), which gives the same slot for every shipped row: each named type sits in one slot. The containment devices agree too: F14007's "CFD" is slot 0's (Federation), R14007's slot 2's (Romulan); K14's step naming it is a map view, unlit. View-4 solid objects keep the view's own light.
  - Docking: the wait before docking and the skipped drive to ARRIVAL are both crew parties' (class 0x1000), which Reluva models as walking timers; nothing changes for vehicles or bees.
  - Bees: a long approach (more than 10000) to a dock's ARRIVAL or a pod flies first to 2500 short of it, then on, two legs each easing in and out.
  - Crew let go: STNW.exe never walks them back; an unarmed APC fetches them. With no hub, they now wait in their building, off its crew, and die with it (the 20 s walk is gone). Without transports Reluva still walks them to the hub, now timed by distance; people turning back from a removed building walk as far as they'd come. Crew parties: the cap of 10 is the transporter pad's top-up's (below); a building's request goes as one message, split into one-person parties (0x5ea270), handed over at once from a hub (see "Crew asked for from a hub").
- **Where the starting vehicles park:** a recording of J2 (Federation) shows its ten starting combat vehicles, the eight whose records lie on the Klingon hub's point among them, parked in rows of 4, 4 and 2 on the block of open ground just south of the colony, nothing by the hub or at the Klingon base, and no fight at first. That's STNW.exe's parking block (the ring search 0x4f8800: the nearest block of open ground, no pad or building ground, nothing built). Reluva had parked them on the hub's own block; now `rallySpot` uses `parkingBlock`, for the starting vehicles and the rally point alike. The exe's parking groups are now traced and followed (exe-tables.md, the starting vehicles' parking); a recording of F1 and F3 then showed every starting vehicle parked (F1's eight in 4+4 south of the colony, F3's seven in 4+3), so they now park; then R8, recorded side by side with Reluva, showed nine of its fourteen vehicles at the abandoned base's posts and the other five parked by the hub: the nine are the ones its four prepositioner orders take, a vehicle going first to an order waiting for one. Reluva now gives the orders going at the start their vehicles first, on their posts, and parks the rest. R8's own buildings outside the colony (the abandoned base) weren't drawn at all; they are now. Two J6 recordings timed the defences from the click: the Federation's defensive weapon 25.6 s, the Klingons' 29.4 s, their artillery 38.3 s. Less the bees' 4.6 s trip, which matched, that's 21, 25 and 34 s of building where the cycle rule gave 23, 30 and 25; Reluva now uses the timed ones.
  - The headless check now says when a target mends as fast as it's hit (F2's Orion pirate on the hub, once the hub's neighbours no longer took its shots): waiting, as the game's.
- **J6's mining-station order:** the Klingons' order (block 32,32) never places, in the game too. STNW.exe's build-order task (0x5e1260) tests the same spot every tick with the hologram's mine test (0x4fbe30), and one of the block's tiles isn't open ground; it never searches elsewhere ([exe-tables.md](../systems/construction.md#building-placement)). Reluva's placement already matched; the headless check now reports it as waiting, as the game's, not stuck.
- **Accommodation:** it raises the colony's limit by 5 (to at most 90) and staffs 8 crew; nothing ever puts people in its pool (exe-tables.md#colony-size). Reluva had moved the hub's whole pool into the first block and ridden crew out of it; now the hub keeps everyone, crew asked for walk from the hub, and the only rides are crew sent home to a hub with room for ten and evacuations. The transporter pad now takes everyone it has room for from the hub's pool once finished, then tops up 10 at a time walking over (exe-tables.md#colony-size).
- **Docking approaches:**
  - A building's dock-in (0x5ef710) sends a vehicle to the dock's ARRIVAL point, pathing only from 3000 or more away, then docks ARRIVAL → CAPTURE → LOCK (0x602360).
  - A long approach, more than 10000, goes first to a point 2500 short of ARRIVAL (0x60260d). The bees' pod pickups do the same (0x603c9b).
  - The personnel transport's task (0x601ff0) stops within 3000 of DEPARTURE.
  - Reluva's bees now fly to the dock's ARRIVAL point before docking, not to the building's middle. The 2500-short first leg on long approaches is done too (`Economy::fly`).
  - **The colony transport's stop (0x5e7e70):**
    - At a vertical dock (CAPTURE straight above LOCK, 0x5bcf60: the mines and the Federation sickbay), it docks from ARRIVAL, waiting 80 ticks while the dock is busy.
    - At a level dock it drives to DEPARTURE, waits until no one else is within 1.5 × its radius, and stops.
    - Reluva now pulls up at those points; without dock points, twice the building's radius out as before.
    - **Boarding and stops** (traced since): no per-person, door or fixed stop time; the only wait is the busy vertical dock's 80 ticks. It's there within 100 of its stop (0x61c494), else sent to it again. Setting down at a level dock is instant, a party a person walking in (0x5eebe8); picking up, the parties dock out in turn and it leaves on the last's arrival (0x5e8c50, 0x5e8100). Capacity 10 (0x5bb4b0). Reluva now sets down at once and staggers a pickup a tick a person; the dock legs' own pace isn't decoded. The crew party's walk is 19 units a tick, 380 a second, from its own mover (0x5f81aa), as Reluva had it.
    - **Crew asked for from a hub** aren't walked at all: they're in the building at once (exe-tables.md#colony-size, crew answering a request), unless the hub is left with none, when they ride. Reluva had walked them over, a tick apart.
    - **Between jobs** it stays on the map (0x5f1540): a ride waiting for one takes it; else a hub with room for ten and no transport takes it, parked outside at its stop (0x5e9f50, 0x5e9ed0); else it stands where it stopped (0x5cab90). Reluva does the same, the nearest idle one answering the next ride; the starting ones still wait in the hub till first called.
- **Movement placeholders:**
  - **Waypoints:** a ground unit reaches each path node exactly (snapping within 10, 0x5f8420), and an AI group's leg ends when every member's move is done (the group commander, 0x5e5800). Reluva's 0.6-block "near enough" distance is gone; a leg ends when no member is still driving or fighting.
  - **Units keeping apart** (node reservations, block lists 0x4f9d50 → 0x4f9f00): a ground unit holds a box of 512 half-size round node middles, touching counting, so no two within a node of each other; buildings, bees and fliers hold none. Reluva now does so (`Unit::holds`, `World::reservedNear`): a ground unit holds nothing till its first move (the game's placement reserves nothing; its first order reserves its node if free, 0x5f8bd0), then the node it enters and the two behind it while moving (the game's window: two behind, the two it's between, one ahead, 0x5f5c20), and the node it stopped on. Next node taken: it waits five nodes' driving, then re-plans round the others' nodes (0x5f5610), waiting again if it can't. A unit held up is planned round the others whatever plans its way (a chase, an order). Traced since: a step is free only if no other unit holds a node within one of the node it enters (0x5f5c20 -> 0x4f9d50 -> 0x4fba00: boxes of 512 half-size, touching counting, in 3-D; only its own skipped), so a unit beside another moves off no more freely than nearer, and waits and goes round as any held up; the re-plan round others (mode 5, its node hook 0x4ff280 -> 0x4fa0f0) shuts every node within one of another's, the goal included (a goal beside another's node: no way round, so the crossing is shut, mode 6), the start untested. Reluva's had let a unit within a node of another move off or along, and its re-plan cross nodes beside others'; both now as the game's (`World::holderNear`). Followed since: the boxes' height (each a cube of 512 half-size round its node's middle at that node's surface on the layer it was taken on, 0x4f60a0: so nodes more than 1024 apart in height don't block, as on a bridge over a road; the mover's own height never enters) and the game's gap (0x4f9f00 reads the node's own block's list and, near an edge, the one beside it each way, never the diagonal one, so two units can hold nodes touching diagonally across a block's corner); Reluva's held nodes keep their heights (`Unit::holdZ`) and its ground knows each layer's surface headless too (`Ground::height` with a mask, `Terrain::layerHeightAt`). The decor test (0x4fa2d0) also wants a word's bit 23, set on every word in the release. Traced since: when even the shut-crossing re-plan finds no route (0x5f585d), the move simply ends, as on arriving (0x5f60a0 lets its nodes go, 0x5f6310 moves its order on): no failure flag, retry timer or limit on re-plans, so a Move order ends where the unit stands and it fires at will; only orders that move again of their own (an attack's watchdog, a chase) try again. Reluva's did the same already (its "stop after a second re-plan" had gone). The planners' limits differ in kind: the game's route (block) planner gives up after touching (blocks wide x high) / 8 blocks, 512 on a 64 x 64 map (2(|dx| + |dy|) + 8 in its mode 7), and its fine planner, the one going round others, has no budget but keeps to the two tiles' patches; Reluva's single node search keeps its own 20000-node bound on a way round others. Traced since (0x5f54c0, 0x5f5710, the coarse search's mode 6 step 0x4fe2f0): a held-up unit that can't go round the others first frees its whole route; if its node and its next route point lie in the same block patch and layer, nothing is shut and the move ends where it stands; else the one-way crossing from its node's patch to that point's is added to the move's shut list (kept for the move, never pruned; the way back and every other way in stay open) and the route planned again (mode 2's search with that step refused), none: the move ends. A fine leg that can't be found also ends the move once the unit has driven out the nodes it already holds (3 steps); no failure flag, no rewind (the rewind guessed before is wrong). Reluva now shuts as the game does: the one-way crossing from the tile and layer the unit stands in to the first tile its way enters (along its legs), its routes refusing that step for the rest of the move (`World::areaOf`, `Unit::shut` as pairs); its way entering no further tile, or no route found, the move ends where it stands. Group moves place units two nodes apart (the packing reservations give); the AI's group places are a spiral 1800√n out (at least 2546 apart), where its single ring of 2500 put some within a node. The headless check now clears a "stuck" mark once a unit gets going again. With all this the check had 28 stuck units over every mission: AI groups jammed in passes or setting off tightly packed. The one-way shut crossings, the settle and the per-gun muzzles since cleared them; the check at 600 s now leaves only K7's Taubat artillery held up for a while, free by 900 s. (What the exe does when a re-plan fails isn't traced.)
  - **Spawn spacing:** the exe puts each unit at its record's exact point (0x583320, 0x5a652b), several on one point standing together till moved; now Reluva does too (it had spread them in rings, 2500 apart and 12000 out round a building). Units keep apart once they drive by the nodes they hold, and one leaving a node it shares isn't held up there, so ones placed together drive off as the game's do. The fighting vehicles of a side with a colony still go to its parking groups (0x588495), and those an order takes at the start to its post.
  - **Buildings in paths:** the coarse route closes a tile holding another side's undamaged building (0x4fc390); the fine path, on one's own or a damaged building (health at most 80%, 0x5c4b20), keeps only a one-node ring along the block's edge open (0x4ff1d0, ring masks 0x65e378). Reluva's units now path so (`World::buildingClosed`), but a path may enter the building its goal is in (the route must reach it: a capture, a dock), a unit inside one may leave it, and a goal the terrain alone can't reach is left to the terrain's search. The breach, since (traced: the health component's +0x10): opened as the building's health falls to 80% or below (0x5c4b20, 0x5c4a40); mended above 80%, it's sealed only once no ground unit of any side holds a node in its block (0x5c5030 each tick, 0x4f9da0: a box the block's size round its middle, the block's reservation list), tried each tick till so. Reluva had sealed it the moment its health passed 80% (`Unit::breached`; state version 30).
  - **Other distances:** 4096 is the colony's parking grid (Reluva's rally spots match); 100 is the personnel transport's stop. "How near a site counts" (field work) has no exe equivalent: the scripts name targets by each object's own label.
  - **Scans:** in range while the 3-D distance is under the scan range (18000 the science vehicles', 60000 the scouts') plus the target's bounds radius, tested each tick where the scanner stands (0x5c3580, 0x5ff360), no tolerance besides; Reluva now measures in 3-D. The scanner's approach spot (0x5ffc10: 8192 out for a tile building, 16384 for a block one, else the target's radius, at least 500; on the line towards the unit, then 10° steps in rings ×1.25 up to the range, each a free node with the target in range) is followed since (`World::approachSpot`, traced: the start 8192 for a tile building, 16384 for a block one, else the target's radius, at least 500, out along the 3-D line to the unit; 37 tries a ring, each turned 1820/65536 of a turn anticlockwise, the first try the line itself; a ring 1.25 times further out while within the range; a free node: open, no other unit's reservation near, no building in its tile; in range by the 3-D distance plus the target's radius, strictly; for a scan, a path must reach it; none found, the unit stays). A scan plans it once with its order and drives there, then scans from wherever it stands, never closing in again (0x5ff160); Reluva had driven at the target, again whenever it stopped. An attack order goes to such a spot (its weapon's range) when its target is out of reach (0x5fed30), planned again once it has stood more than 5 ticks still out of reach (the order's watchdog, 0x5fe010), and the approach ends with its target (two units sent at one target can be given the same spot: K2's Taubat tanks, their target gone, had circled the one spot for good). The watchdog's moving case, traced since, belongs to the group orders (kind 9: an attacker on record turns them on it), not the player's attack: an approach is planned again only when reach, arc and line pass, its move is done, or it has stood still more than 5 ticks in all (still ticks only counted, a move not clearing them). Reluva's own re-plan for a target moving on (every 20 ticks, more than a node) is gone.
- **Unit sizes:** STNW.exe draws each object's model at its type's scale, the float each type's constructor hands its model component (0x5d62a0, stored at +0x20, applied to the world transform by 0x516380 at 0x5d7aa4): 1.5 for most combat vehicles (the Romulan armed APC, 0x589844), 2.1 for the Federation ground scout (0x58ba0b), 1.0 for buildings (the Romulan vehicle yard, 0x5949de) and bees. These are `CombatType::scale`. Reluva had drawn every unit at 4 times its model (fitted to one tutorial frame), so a side-by-side recording of R8 showed its Romulan vehicles far too large beside their buildings; units are now drawn at their types' scales, bees at 1. The component scales the model's bounds radius by the same factor, so a unit's size in the rules (`World::radiusOf`: what a shot or meteor hits, a weapon's reach to it, its scans) is now its bounds radius times its type's scale too, as buildings' already was; units had used 0.9 of the radius, and the Orion vehicles 0.5, with no reason recorded.
- **Buildings' facing and R8's old base** (recordings of R8 side by side, the same opening camera):
  - Every building stood a half turn from the original: the R8 hub showed the end the original hides (a flat, square-ended spine where the original's tapers to a point, its ridged top to the other side). Buildings are now drawn a half turn from their models' axes, the placement hologram too, and their dock points (the .mdl's VEHICLE_DOCK_*) turned with them. The level records hold no facing (their position records, 0x4f31e0 and 0x408f20 → 0x4f3100, are a block, its quarter and 1/16-block offsets; 64 there is the map's width), so the turn is the same for every building.
  - Placement: the R8 opening view (the same camera in both) puts the hub on its block's middle, though its record's point is the block's top-right quarter's corner, so a building stands on the middle of its footprint's cell holding its record's point. Reluva did so, but the player's colony took its points from the start table, whose points are moved to their quarter's middle (+2 eighths each way): the same cell for blocks and tiles, the next one for the quarter-tile footprints (turrets, artillery, shield and power generators), 3/8 of a block off. The colony now takes each building's point from the level's own record (the side placements, as the other sides do); R8's turrets stand 1/8 of a block from their records, as the footprint gives.
- **Cloaking's shimmer** (a recording of R8: the player's four cloaked tanks "shake" at about 15 s): the timing is the game's (an idle cloaking unit cloaks after 300 ticks, 0x5dcbc0, its clock reset only by a finished fade or a decloak to fire; a 63-tick fade; starting units visible), and so are the amounts (up to 97 for one's own, 98 for others'). But the game moves each corner smoothly: each axis of its world position by the amount x sin(2 pi (50 x that coordinate + phase) / 65536), the phase one for all, 3200 a tick (0x5045bc -> 0x515bb0, 0x52d3e5): a ripple about 1311 units long, a cycle a second. Reluva threw each corner at random each tick; it now ripples as the game does. The fade's opacity, checked since against a recording of R8 (the player's cloaked tanks standing on the ice, the ground seen through them): one's own cloaked units are drawn half see-through, others' not at all; Reluva had drawn its own cloaked ones solid. Now as the recording, the opacity easing between over the 63-tick fade.
- **J6 recordings (the Klingon briefing; the Romulan base at the start):**
  - The Romulan construction yard, recorded up close since (the original and Reluva): the same size against the ground's tiles round it (about 3.7 to 4 tiles across in both); the earlier impression was the original's camera nearer.
  - Building scales and footprints checked against every building type's constructor (the model component's scale, 0x5d62a0/0x5d86f0; the factory slot's size, 0x5ae4ab): all as Reluva's table, the turrets' and artillery's own (1.2, 1.5, 0.5) now drawn; type 49 (a Klingon tile building no mission places) added to the tiles.
  - The Romulan opening view lines up with the original (hub, pad, camera); its construction yard (78, rcy_a.geo, the largest of the yard's models, scale 1, a block) looks larger in the original. Traced since: no size difference exists. Type 78's constructor (0x59446b) hands its model component 1.0 (0x5944e2 -> 0x5d86f0 -> 0x5d62a0, +0x20), nothing writes +0x20 after but copies, and the draw (0x5d7a30 -> 0x516380) applies only that; its model description (0x65b51c: 0x58, mdl/rom/rcy_a.mdl) holds rcy_a.geo's own vertices, no scale and no part transforms, and its second model description is only the dock's door, drawn while it opens. No building has a size factor beyond the turrets', artillery's and the Metar hub's, which Reluva has. With the J6 close-up recording showing the yard the same size against the ground in both, the opening's difference is where it stands against the camera (Reluva centred a building's bounds on its spot; for rcy_a that is about 820 units from the model's origin), not its size. Since: the game puts the model's origin on the spot, and Reluva now does (below, 2026-11-16).
  - Briefing boxes: the original places each at its slot scaled from 640 x 480 but draws it at its own 184 x 144 pixels; Reluva had scaled the box too (1.6 times too large at 1024 x 768). Now as the game.
  - Model views: framed as the game's orbit camera at the scene distance (eye 3.75R out, R(0.625 cos t + 1) above the model's origin, R its bounds radius, a turn in 16 s; since, the traced camera at 20 ticks a second, a turn in 12.8 s: see the framing below), not fitted round the model's box at three times its half-diagonal and turned once a minute. J6's anomaly crystal now matches the recording's size. The eye is also R along the object's facing, a briefing model standing unturned (+x), and the turn starts as the step does: so the view opens 4.75 R off and closes to 2.75 R half a turn on, as the J6 Klingon recording's shield generator and Metar tower grow through their steps (Reluva had held them at 3.75 R, about 1.3 times too large at the step's start).
  - Model views' backdrop: each race's interface archive's 64 x 64 lbp/gui/<race>/wallpapr.lbp (the Federation's grid, the Klingons' red lattice, the Romulans' green crosses), tiled a texel a pixel, its colours as stored; a single object drawn solid (view 4) on black. Was a drawn grid of Reluva's.
  - Briefing text boxes: the heading on a green bar (0, 96, 0) across the inside, 10 below the top and 12 high, the heading and text near white, every race alike. Was the race's own colours, no bar.
  - Star system view (exe view 4, the system's world actor, type 247, named by the step): STNW.exe's camera mode 11 (0x5d1f38, 0x5d4b92) circles the model's origin, the eye 1.25 (R a, 0, (R c + b)(cos t + 3) / 4) turned by t about z, b 500, a = c 0.6 for 50 ticks then 0.5875, R the model's radius (4481 for pellion.geo), a turn in 256 ticks (16 s) from the step's start; its bodies drawn as the model has them, not turned to the eye. Reluva had looked at the mission's planet from 2200 off, turning once in two minutes, the bodies facing the eye. Its starfield is drawn at half the strength it was, to the J6 recordings' dimness (Reluva's choice of starfield textures is its own).
- **Units held up for good** (the headless check's last "stuck" entries, 25 down to 3):
  - A unit chasing a target re-planned every second though the target hadn't moved, so one held up by idle units flipped between a straight way and a way round and never got anywhere (F1's Klingon tanks, J9's Metar). It now keeps its path while that still ends within a node of the target, so its waiting and going round, which happen as it moves, run their course.
  - A way round is planned node to node, but a unit drove straight to its first node from wherever it stood in its own, and could cut a corner into a node beside another unit's, so it was held up again at once (K7's Taubat column behind an idle Metar unit). It now goes by its own node's middle first where the straight way isn't clear (see "Held up"). Planning round others also closes the nodes a step would bring nearer another's, as moving does.
- **Held up: what the game does** (0x5f5c20, driven a step at a time by 0x5f60a0; traced since):
  - A unit whose next node another holds (0x5f5d76, the reservation test 0x4f9d50) waits five steps' driving, rocking about half a node towards it (0x5f5f80), then plans that stretch again round the others' nodes (0x5f5610, the planner's mode 5, 0x4ff280). Its wait is over only once it's into a node it reserved: Reluva had started it afresh whenever it moved at all, so a chase planned again each second, or a new path's first steps to its node's middle, kept it waiting for ever (F1's Klingon tanks behind a parked artillery piece).
  - With no way round the others, the crossing it was held up at is shut for the rest of that move (a list kept per move, 0x5f5710) and the route planned again past it alone (mode 6); with none at all, it stops where it is (0x5f585d). Nothing else ends its move: it tries for as long as it's held up. Reluva had stopped it after a second way round.
  - Two held up by each other have no order between them: the block lists say only whether a node is held (0x4fba00), never by whom, so nothing can tell a unit to make way, and no idle unit ever does. Each waits its own five steps; the first to find a way goes. Reluva's rule that the lower id waited three times as long is gone.
  - A shortcut (the path straightened after the search) now looks at every node its line crosses, as a unit driving it in small steps enters them; at half a node apart it could miss a diagonal's corner node beside another unit's, and the unit be held up there again and again (K1's Taubat tanks). Where even the first node isn't straight on from where the unit stands, the path goes by its node's middle first.
  - Headless stuck units: 2 at 600 s (C1's armed APC, J4's Metar), both on their way again in a 900 s run. State version 27. Since: C1's was the tutorial's driver sending its APCs at one enemy after another (not a jam), now none with the approach spots; J4's Metar unit, in a one-node lane with others of its side coming the other way, goes round them each time as the game's rule has it (the way round planned round where they are then), the only one left at 600 s and on its way by 900 s. Since (state version 34): the only stuck units at 600 s are J7 Romulan's two Federation patrol tanks (414:226, 415:227), met head-on in a one-node gap between their patrol points. Traced frame by frame: each waits its five nodes, both re-plan round the other at the same tick and take the same side, so they meet again; after about 60 s one's re-plan past the shut crossing finds no way, its move ends as on arriving (0x5f585d, the game's rule), its patrol sends it on to its next point, and the other passes (both on their ways by 605 s; none stuck at 900 s). Nothing in the exe breaks such a tie sooner (the block lists don't say who holds a node), so Reluva keeps it.
- **Shells on a hillside** (J9's Metar artillery at the foot of a cliff, firing for ever on a science vehicle on the plateau 6800 above, every shell gone): as the game's. Its line-of-fire check (0x5c3770, every 8–11 ticks) casts a terrain ray to the target (0x4f7600) and, blocked, takes the solve's high arc (0x516ec0's second root, [+0x130]), else the low arc unless units are in the way (0x5ce560), never refusing to fire; the shell (0x5fda30) strikes the first object its tick's way crosses, else ends where it meets the ground (0x5cab30, the meeting point 0x4f7a90) in a ground burst (0x84) harming nothing. Reluva did all of this but the burst: a shell into the ground now bursts there (a flash in play, `WorldEvent::Burst`), and the headless check names the hillside as the reason.
- **Briefing shots** (`reluva-tool newworlds briefing-shots [-s F|K|R] [-t ms] [-e ms] <mission> <out> <game folder>`): a mission's briefing played headless on its own timing, each step's screen written as a PPM (at -t ms into the step, and every -e ms), with index.txt listing each step's time, view, place, model, clip and page, to set beside a recording's frames. J6 from the Romulan side against its recording shows, still open:
  - The ground views drew none of the other sides' buildings or vehicles (the Klingon base was bare pads); the original shows them. Fixed: a briefing makes the mission's starting world (`Mission::briefingWorld_`, the same placements play makes, never run) and its map views draw its buildings and vehicles, every side's but other sides' cloaked ones. J6's Klingon base now shows its hub, turret tower, buildings and its vehicles single round them, as the recording does.
  - The ground views' camera was higher and steeper than the original's, and its distance haze much weaker. Now as STNW.exe's orbit camera (mode 1, 0x5d28d9): it circles the object at the step's site (the starting world's nearest), the eye 7.5R out and R(1.25 cos t + 1.5) above it, R its bounds radius x scale, a turn every 16 s, looking at it, with play's distance fog. Re-checked: the 7.5 already holds the ground view's distance factor (3k, k = 2000 x 0.00125, 0x5d29b4-0x5d2a56; the height R(0.5k(cos t + 0.8) + 0.5)), and R is the model component's radius (+0x14, the model data's radius x the type's scale, 0x5d6461; x 0.9 for some vehicles, 0.5 for the Orion ones), 4160 for the Klingon hub. The radius is the .geo's (its furthest vertex, 4160 for the Klingon hub; the hub's scale 1.0, pushed by its type's factory, 0x59aeee). What had made the original's hub look larger (about 1.37 times, against the J6 Romulan recording) was its height: the game stands every object raised by as much as its model reaches below its origin (the .geo bounds block's lowest z, which Reluva had read as a "centre"; the model component keeps it at +0x18, 0x5d64e0, and the object's z is at least the ground's plus that, 0x5d66cb), its bottom on the ground, and the camera looks at that raised origin. The Klingon hub reaches 1531 down, so Reluva had sunk a quarter of it; buildings now stand so in play as well (most only a few units: the Klingon hub, academy, yard and others more), and units too, at least that high (a bee in flight higher; the movement code reads the depth back, 0x5d6060): their models reach 70 to 120 units down, so vehicles and crewmen had stood partly sunk, Klingon ones in K2 half hidden.
  - Step 9's model view had no model in Reluva's table, so it drew an empty grid. A step names a selection set (UTF-16 in the exe, which the generator had read as 8-bit and cut to "~"), and the game shows its first member, the slots searched 0 to 6 (0x582ccc, 0x5d0c30). Fixed for all fifteen model steps that lacked a type, from the sets' starting objects (exe-dump): J6R010's is ~Anomaly_Dev, the anomaly device (224), the blue crystal the recording turns. (Its size since matched: see the model views and ground views.)
- **J6's Federation briefing against its recording** (`briefing-shots -s F J6`, the recording of 2026-11-12 16:33):
  - Step times: each step lasts its clip, as the game's (galaxy 11 s, ground 12 s, relief and model 16 s in the recording, the clips 11.2, 11.2, 15.8 and 15.0 s). Without sound out (headless, or no audio device) Reluva had cut every step to its minimum; it now times a step by its clip's length all the same, so the shots line up with the recordings.
  - Galaxy, star system, ground and model views match (the model view closing to its nearest half a turn, 8 s, in).
  - The relief step (J6F008, "~Rom Colony Hub", relief orbit X2, camera mode 1): the step's camera circles the named object as a ground step's does, the Tricorder's sheet lies round that camera's eye (0x531f40), the cross at the eye, and the scene box shows the camera's view, live (its compass bar showing in the recording). Reluva had put the sheet round the object itself, with a still overhead picture in the scene box. The orbit starts at a quarter turn as the step starts (setView, 0x531820, writes 0x4000 to the camera's angle); Reluva's had run on from whenever. The sheet's scale, the large Tricorder's at X2, matches: the grid's period at the screen's middle, frame by frame through the turn, within 3% (7.6–8.2 pixels against 7.8–8.4). Only the player's colony is marked on the sheet, as in the recording (Reluva had marked every side's buildings, since the briefing's world places them all), and the cross is the recording's size.
  - The sheet's colours (traced since, 0x531c90, 0x532ad0, 0x530921): each texel the map's palette entry for its layer's terrain code, in the band of its block's class (class c in band c + 1, each band an HSV shift of the map's .gmf palette by race, the table at 0x663168: Reluva's own, matched entry for entry); a code 0 texel see-through. The recording's dark navy (and the Romulans' dark green) is the unsurveyed class's band (value × 0.533): all the sheet but the colony's surroundings. Reluva's briefing sheet had given unsurveyed ground plain ground's class, so nearly all of it came out in the light band; it now gives it the unsurveyed class, as play's Tricorder does, and matches both recordings. Behind the sheet, the side's wallpaper (the Federation's blue grid, the Romulans' green crosses, as the recordings show), not a blue grid drawn for every race.
  - The colony round the cross: the angle of the colony's marks round the screen's middle, second by second through the step, turns at the exe's rate in both (a turn in about 12.5 s, 0x100 of 65536 a drawn frame, 0x5d4b89) but stood half a turn from the recording's in both J6 briefings (the Romulans' within 15 degrees of 180, the Federation's within 30, the recordings' frames a second apart). The exe's orbit (traced since) is Reluva's formula: the eye at Rz(θ) of (1.6 r, 0, …) round the scanner object, θ from a quarter turn (setView, only when the step's view changes, 0x4d7930), nothing added to it, the camera looking at the sheet's middle with +z up. So, as the Starship view's, the recordings put the orbit's sheet half a turn from the exe's reading of the sheet's axes; Reluva turns the orbit so, and the colony now stands within about 5 degrees of the Romulan recording's and 20 of the Federation's (its step's start less certain). Relief fixed (the orbit frozen at a quarter turn in the exe) is never shown in the release: none of the 705 briefing and debriefing steps in the exe's table sets it (668 Relief, 35 Relief orbit, 2 Starship: J1F019 and J1F020), and in play only Relief and the zoom change (exe-tables.md#the-tricorder), so it can't be recorded; Reluva keeps the exe's reading.
  - Objects and the cross on the sheet (traced since): the game stamps them into the sheets' bitmaps as it fills them (0x5321e0, the stamp 0x532600), so they lie on the sheets and turn with them; there's no blip geometry or overlay. A building is a 5 x 5 texel square, a ring of its side's colour (the table 0x66311c into palette 0x663124: Federation blue, Klingon orange, Romulan green, Taubat and Metar yellow, Hubrin magenta, Orions red) round a black 3 x 3 core, stamped into all five sheets, so it reads as a see-through box (the recordings' cubes); an armed unit is a 3 x 3 core of its colour ringed black, on the top sheet only; bees and transports aren't stamped. Those shown: the player's own, others' on ground it has surveyed (0x532050). The cross is a 9 x 9 white plus outlined black on the top sheet at the eye's ground point (the notes had it as not drawn by the Tricorder). Reluva's briefing sheet now stamps them so; before, flat marks drawn over the screen. Since, the rest (traced): the small and full-screen Tricorders stamp alike (two objects since found: game +0x361 and +0x365, each with its own sheet and camera; TAB and the panel's size button show one and hide the other, 0x529d40), so play's Tricorder stamps them too, the cross at the main camera's eye (the sheet's middle; Reluva had put it at what the camera looks at), in place of its flat marks over the screen. An object a shot strikes, of any side, flashes red for 41 of its sheet's refreshes (0x5fdb45; the sheets refreshed one a paint in turn, 0x5318c0, so about 410 paints, 20.5 s at 20 a second; a building sending a report flashes the same way, 0x5c9a05: the hub's "All available personnel have now beamed down", 0x5e90c9, and a mine's exhaustion, 0x5effc9; Reluva flashes those too, from the reports' own alerts; the report's condition, the object's +0x13c, is its mail channel: set as the object is made (0x5c9034-0x5c90b1) to its race's mail database (0x5cd9d0: Fed_Mail_DB, Kli_Mail_DB, Rom_Mail_DB, else Illegal_Mail_DB) only when its side is the player's (the world's +0xa58, set from the game's player race +0x759 at 0x4e526b, 0x5adfbb), or that is 6; else 0, and a report from it neither speaks nor flashes. So only the player's own objects report, as Reluva's do: its reports come from the player's colony alone); the pattern's black turns white every other 10 paints (half a second) on a selected object (the selection mark's flag, 0x5d1b00) or a flashing one: the ring on a unit, the core on a building. Reluva had flashed only the player's alerted objects, and drawn the selected ones' outlines blinking.
  - Relief fixed is the orbit frozen at a quarter turn in the exe, so it takes the orbit's half turn too. No briefing step uses it (the steps' relief views: 36 orbit, 23 Relief, 2 Starship) and play shows only Relief, so nothing shows it.
- **Artillery's reach** (STNW.exe 0x5c35e0, the solve 0x516ec0): a shell's target must be where a shell 5% slower (0.95 × 350 a tick, gravity 3) could land, in three dimensions: about 36850 out on level ground, less uphill; the weapon's range and the target's size don't enter. With no solution the exe fires nothing, and its turret isn't trained. Reluva had tested the flat distance only, so J4's Metar artillery sat on an armed transport up a plateau it could never reach, firing nothing (the headless check's last "stuck" entries, with J3's, gone with it). The candidates, traced since (the engage task's scan 0x600150, every 8-11 ticks, the query 0x5d1720 -> 0x5c8ae0): a square of the weapon's range plus each object's radius each way across, heights aside, no cap; kept only if hostile (stance 3), built, alive and not cloaked (0x5d18c0); the first of them in the query's order a unit, a vehicle not a starship leaves the buildings out for that look; nearest first by the 3-D distance; each weapon prefers the nearest it can reach (vt+0x18), turn to (vt+0x34) and see (vt+0x38). A gun's reach is the 3-D distance between origins under its range plus the target's radius (0x5c3580). Reluva's now so (its square for a shell's candidates where it had a circle; a gun's reach in 3-D where it had been across the ground). Since (traced): a targeted attack's fire task (every weapon's, 0x5c2c40) counts the ticks it stands without firing, a shot clearing it, and past 20 gives up and the order plans again (0x5c2c91; Reluva counts it, `Unit::idleShots`, the plan being the same while in reach); and a shell's reach leaves out an unarmed APC, a bee or a starship more than 1000 above the ground under it (0x5c3602, class bits 0x20e80; in Reluva the fliers among them). By the trace an attack order approaches only a target out of reach, so a unit told to attack one in reach whose line is blocked would stand; Reluva's goes in (to an approach spot), and a recording since (2026-11-13 19:41: two vehicles told to attack a target in range behind a hill drive up the hill and fire from its top) shows the game's doing the same. Traced since: reach (the weapon's vt+0x18, 0x5c3560) is the range alone, but the attack order plans to stand and fire only when reach, the turret's arc (vt+0x34, 0x5c3240) and the line (vt+0x38, 0x5c3810) all pass, else an approach (0x5fed30); the order's watchdog (0x5fe010) asks the three again each tick, uncached, and has the order plan again (to stand) the tick they pass, so the unit stops as its line clears. The line runs from the unit's origin to the target's (each model's bottom on the ground: origin height its model's lowest z times its scale, 0x5d64e2), the ground met exactly cell by cell (0x4f7600), and things in the way are those within their radius of the line across (0x5ce560: own side, allies and neutrals; an enemy's units never, its buildings only for sides 0-2). Reluva's line test (`World::lineClear`) now takes the origins (`World::liftOf`) for the half radius it had used, samples the ground every 256 however short the line (it had sampled every 1024, none under 2048), and a unit told to attack asks it each tick, uncached. Not followed: the fire task's own test from the muzzle (0x5c36e0, cached 9-12 ticks a weapon); the approach for a target out of the turret's arc (Reluva drives at it). The fire task's own line (traced since, 0x5c36e0): from the gun's muzzle (the model's gun_muzzle point, gun_muzzle_N for weapon N, posed by the turret's yaw and the gun's pitch as they now stand, in the object's world matrix) to the target's origin, the ground and then the objects in the way as the order's test (0x5c3810, from the origins); the last test before a shot, after aim, cooldown, power and reach. It is tested again only once its count runs out, then kept 8 + id mod 4 ticks (9-12 in all), whatever the target; the count is set to 0 as the fire task ends (no target, or the give-up past 20). Blocked, the weapon doesn't fire and its still ticks count to the give-up; the order still plans where to stand by the origins' line alone. Artillery has the same cache but never blocks (it keeps the straight line's answer for its arc). Reluva now gates its shots so (`World::muzzleAt`, `Unit::muzzleCount`), the muzzle from each model's model description, posed by the turret and gun, a ground vehicle's tilted to the ground's slope as it stands (its up the ground's normal). A target outside the turret's arc (traced since, 0x5c3240): the turret waits at its stop and is never on target, so nothing fires; the order (0x5fed30) plans an approach exactly as for a target out of reach (0x5ffc10: the spot nearest the target on its line to the unit that's free and in reach, with no arc or line test on the spot), re-planned when the move is done or after more than 5 still ticks, and stood the tick reach, arc and line all pass (the watchdog 0x5fe010). Reluva now does so; it had driven straight at a point a target's radius short of it. The game measures the arc at the turret's pivot in the object's full world matrix, with each type's own bounds (some lopsided: ±90°, ±60°, ±50° from straight ahead); Reluva had measured from the unit's middle against its heading, with its type's symmetric arc. Since (0x5c3240 -> 0x5c2890): the target's origin is taken in the frame of the turret's point (turret_axis), posed in the object's whole world matrix, its turn against the yaw bounds; then in the gun's point's frame (gun_elevate, turned with the turret), its lift against the pitch bounds. Reluva now measures so (`World::gunAngles`, the points from each model by `gunPivots`, the frame tilted with the ground as the muzzle's is), each gun of a several-gun type from its own points; it turns the gun's point towards the target, as an aimed turret stands, where the game takes the turret as it stands that tick. (The Klingon armed APC's turret stands 625 ahead of its middle, the Federation phaser tank's 46.) The full check stays clean.
- **Game speed:** dead in the release. Nothing writes its six flags, and no key reaches them, so the game always runs at speed 1, as Reluva does ([exe-tables.md](../systems/game-tick.md#the-game-tick)).
- **Fog under see-through texels:** a see-through texel now fogs its own colour before it's blended, so the background is no longer fogged twice.
- **Page golden test:** it was failing since the repository's first commit. Its ambient sounds drew from an unseeded generator, so two runs never agreed; that generator is now seeded at each mission's start. The golden file is rewritten (GCC 13, Release) and passes.

Settled since:
- Movement grid ([exe-tables.md](../systems/movement.md#movement-nodes)): units now move on the map's own nodes.
  - Nodes are 1024 units, 8 × 8 a tile, on each tile's walkable layers, read from the GMF's node masks and link records. Solid decor (groups 4–7) closes its node.
  - Paths are found over (node, layer). The tile grid and its height-step rule are gone, except for terrains without map nodes (the tests).
  - The search is guided by a coarse map of each tile's layer patches, built as a mission loads (about 0.2 s). Paths take 4–9 ms.
  - Headless runs of every mission: no stuck units, though they take about four times as long as before.
  - The stuck check now measures distance left along a unit's path, since the nodes route units round cliffs the tile grid let them climb.
  - Since then:
    - Buildings placed in play knock down the block's solid decor (0x4f55c0); the blocks are saved (state version 14).
    - Tile edges are crossed by segment number, as 0x4fd4e0 does; the link records' u16 values are crossing costs, not levels.
    - Each unit keeps its layer as it moves, and its paths start on it (state version 15).
    - A search that can't reach its goal remembers its nearest state per start patch; every mission runs headless in 52 s.
  - The link records' crossing costs are path costs, in the exe's proportions (exe-tables.md#movement-nodes).
    - The coarse map is weighted the same way, and its fields are kept by the goal's patches.
- 2.5, the random raids: STNW.exe's timer script node (vtable 0x624854; messages 0x5b1b60, tick 0x5b1a40).
  - Start_running arms a stopped timer. Its first tick schedules the firing a period on, so a woken timer never fires at once.
  - A "Random Event" timer sends to one target at random and re-arms. Any other message goes to every target, and the timer stops.
  - Restart re-arms a timer in any state. Periods are kept in ticks, 16 to a script second (the game ticks 20 a second).
  - So the first raid comes at the starter's period plus the timer's. Twelve scripts that came one period early are fixed.
- Types 165, 298–301 and 166, 167: the Federation's sickbay wards and processor plants.
  - Their costs (6/2/25 t and 10/2/12 t of transalumin, polycomp, thermoconc) and portraits (fsb_s, frps_s) match Reluva's wards and plants.
  - They are class 0x80000 add-on objects: an attach ("pickup") behaviour, a sensor of 5000 and nothing that heals or produces (0x59732a, 0x5913cd, 0x591510).

## Deferred (to do later)

- (The game's two-level route, put off 2026-11-21: since done, "Ground units plan
  the game's two-level route" below.)

## Suggested order

1. 0.1 and 0.2.
2. Phase 1, which is self-contained and the most visible.
3. 2.1–2.4 and 3.1.
4. 2.5–2.7 and 3.2.
5. Phase 4, which needs 0.2 and is the largest job.
