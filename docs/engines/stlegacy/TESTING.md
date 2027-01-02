# Star Trek: Legacy: testing

## Automated checks

### Unit tests

`tests/engines/stlegacy/unit/`, a file per topic, each a suite
`stlegacy.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `stlegacy.unit.assets` | The sprite tables, maps and models, on files built by the test: a table's every directive (an include, the references and material in force, a sprite's options and a line short of its fields, an animation's channel, interpolation, options and keys, a blank key line read as 0, `@auto`, those dropped for too few keys or no channel, a sprite node, an emitter with a setting not known, a decal material with a second texture), an empty file and one that isn't a table; maps of versions 3000, 3002, 3005 and 3021 (strings typed by version, the time stamp, the description and its nine slots, the game type and identity by version, the world's settings, two objects found by their records' shape, the mission), and those refused (too old, text mode, a record of the wrong type, too few objects); models of versions 1.4 and 2.06 (old textures, materials, parents by name and by id, a mesh with normals or tangents, a face group's textures, vertices and BSP box, a sprite node, a channel with times, an animation reference, the bytes passed over, an index past its coordinates counted), and those refused (too new, too old, not a model, cut short, bytes left over); a chunk material file and a geometry file, each refused as the other kind; and a texture found by each extension in turn and a model by its bare name |
| `stlegacy.unit.data` | The text-like data, on files written by the test: ODF lines (keys' blanks and case, a value's CR kept, continued lines, a second `=`, `#include` in any case and its name a line on, one without quotes refused, a NUL ending the text, the text and offsets the pak holds), the first key winning, and the getters (an integer's wrap, a real's overflow and underflow, `true` with what follows, quoted text, three reals with commas and without); a `db.pak` built as the game's is, read and looked up in any case, and each kind of damage refused (magic, count, a text, records or includes past the end, a text not ending in a NUL, an include or owner of no entry, an offset past its text); the C-like settings (each directive, an include found and one missing, integer and real arithmetic, a cast, a string, a struct array with characters, a name not declared read as −1, the cases refused, an include of itself stopped); a database header and table (the `USER` member left out of the columns, an enumeration's value with and without its prefix, each type's fields); `config.cfg` (each kind of line, a name in any case, a sign apart from its digits, a `;` after, a handler's lines, a line not read); a key map (a comment, a word after a channel's name, a `{` touching it, a sign touching its device, an input by number, and blocks left out for a short line, a ninth line and a `}` after white space) and the keyboard's names in any case; and an install's files: the scan's order, the item cache's first folder winning, the pak for a name ending in `odf` and not for another, `g_bUsePackFile = 0` from `myconfig.cfg` giving the loose files, their includes, one missing and one being read already, a damaged pak refused |
| `stlegacy.unit.detection` | Recognising the game's releases: each by its own signatures alone, a folder half patched or without the English marker as an unknown release, its files in any case, a folder lacking one of the three as not the game; the table; what the launcher says of it (each known release's title and an unknown one's, icon, documents, the reasons for what isn't offered); Verify Game Files naming a missing file, and no patch offered for an unknown release; the release table made of two made-up releases (the later as what differs, `DirectX/` and names left out) and read back, and Verify Game Files by it: each release passing, files no release has and `DirectX/` passed over, a damaged file named, a missing one detection knows named and others counted by folder, the release told by its files with a detection file damaged, folders in another case, and too few files as any release has them checked by detection's files; damaged tables refused, and the one built in read: 14,489, 14,489 and 14,490 files |
| `stlegacy.unit.effects` | Legacy's effects (`render/effects.h`, `render/post.h`, `render/shadow.h`, `render/lights.h`): the table's 36 effects and 59 techniques, 34 drawing at Low, 5 post-process, 6 by the fixed function at Low, every program used and each one's description against its shaders; each level's choice (the caps, Very High's `PlanetCapture`, a `ps_2_0` card's `DiffuseBumpSpecular` and `Cloaking`, and below `ps_2_0` none, or 1.2's empty technique); the shadow map's sizes, cutoff, screen size and the light's view; the passes chosen (a technique of shadow, base and per-light passes with no lights, three, and the first light's flag; one without a shadow pass; one of plain passes) and their states over the game's, and cloaking's diffuse pass drawing with its distortion pass's states; the states from draw to draw (a `Diffuse` draw after cloaking's with the game's again, the stencil's function, reference and operation kept for a later draw that turns it on alone, and turned off by the next draw; both stencil effects setting all five); the lights a draw is given (a directed light behind the object, point lights ranked by how far into their reach it is, a range of 1 or less as three times the start, one out of reach left out, the shadow light first and flagged, the cap, a tie in order; the ambient summed and added to a material's, clamped); the shadows' casters (the light's box by a sphere's radius on each side, between the light and the receiver, past the far side and behind the eye; the receiver, a non-caster and on a small receiver the unflagged left out); the viewer's card by name and key, an object's place in the viewer's axes against its points placed in the game's, and a sphere in a view's frustum; a call through a program and one left to the built-in drawing. Then, where there's a GPU (Mesa's software Vulkan will do; without one it says so and passes), each of the 18 programs drawn with SDL's offscreen driver over a scene made up here, a light straight in front so every corner is lit alike: the fixed function's attenuation and highlight, the vertex-lit techniques' one and two lights and a base pass with a light's added, a flat normal map's two passes, the stars, self-illumination, a glow, the depth, a nebula, damage, a decal, a beam and a bullet on a shield at three places, warp's flash, the bright pass and a glow's blur, and at Medium eight lights' sum, a normal map's `BumpSpecularFull`, `SpecularFull`'s packed lighting, a prelit nebula, the transwarp portal, the zoom's motion blur and a movie's colours, each against what the effect computes worked out here; the shadow map over a scene made up (a square between the light and a lit frame drawn into an `R32F` target by `ZWrite`, the frame's shadow the ambient alone), and again with two squares chosen as casters of three objects, drawn with the states kept from draw to draw, each square's shadow the ambient alone and the rest lit; on a `ps_2_0` card, High's `DiffuseBumpSpecular` drawn by `DiffuseBump`'s technique, no highlight; the post-process chain over a scene of a bright square and a glowing one, the glows blurred and added and one bloom pass each way, every pixel against the passes run here as the GPU samples (within 3 of 255); and the chain below `ps_2_0` with 1.2's empty techniques, its blurs and bright pass not drawn |
| `stlegacy.unit.ai` | The AI's attacks (`game/ai.h`), worked by hand from made-up figures: the weapons' and sensors' reaches by level and weight, the special weapons left out; the manoeuvre drawn from four states against a class's chances, and the player's and the setting's flyby; the flyby's radius, aim, goal on each side, beyond by the reach or the target's sphere, and its letting go; the cloverleaf's loops (by the reach, the sensors, at least 50) and its steering round each quadrant, its height drawn, and the edge's orbit; the settings and a class's chances read, the trace's draw lines with the weapons' kinds, and the next choice of weapons' time by its draw; an attack in a made-up world with a draw given, given up when its target is gone; a craft's firing as the AI chooses, one beam held of two banks, the last, the tractor not fired, its first hit in the pass it is fired for 0.4 of its damage by its distance over its reach and the level's weighing, its energy drained, and the next choice's time between 0.5 and 2; chosen again with its energy at the AI's threshold, its beam let go without a hit and the energy restored; a pulse cannon's: fired as the AI chooses and on each pass after, its shot at once spending its energy and then its wait, the shot meeting its target in the pass for its whole damage, stopped out of its reach and the two radii, not fired again until the next choice, nor with its energy no more than a pulse's; the hardpoints of a made-up model at its scale (one facing back, one missing and left out, one with its own arc of none), which reach a target behind and none aside; and a hardpoint's angle by hand, a way of nothing and a way straight back |
| `stlegacy.unit.combat` | Weapons and damage (`game/combat.h`), worked by hand from made-up inputs: the program's generator's steps (a range of 0 drawing nothing, the state's wrap before its modulus) and its reals; a system's damage to its threshold and past its health, its performance, repair and enabling; hits through the shields with their draws (a bleed and a hit wholly absorbed, a random system's share), a torpedo on a hull with its reduction, none for no amount or a spared hull, the player's team's retries and difficulty, plating, and a hit to the hull's end; the shields' recharge by its rate, under attack, down to their disable time and back up at the threshold, and the repair shared by what each system lacks; a beam's damage by its time held and its distance over its reach, at each bound the quarter's; the weapons system's energy drained by the beams held, emptied and stopping them and the pulses, restored by its performance and the craft's power to 1, nothing disabled, and the beams' and pulses' thresholds to fire; a shot's way passing within a sphere, a pulse cannon's reach with the two radii, its wait run down and the delay a shot adds by its draw; a made-up craft's definition with a beam, a pulse by its shot's class, a torpedo and two that aren't weapons, its energy's rates, and config.cfg's settings with the energy's; a duel of two made-up crafts in the world, the player's beam fired by its key shooting the cycle after, the loser killed in its third cycle, dying the next, removed once its three seconds are gone and gone the cycle after, a hit on it dead passed over, and none dealt when the world's weapons don't hit, the beam let go as its energy runs out and the energy restored; and the trace's hit, death and hull lines read back and compared |
| `stlegacy.unit.commands` | The player's commands (`game/commands.h`) against values worked by hand: Regions placed by `min`, `center` and `max`, a length or an inset, over a template's, through the elements an element is in, and one not known; the free camera's turn by pixels, its direction and one along a direction; the crosshair's pick within the reticle or the seen sphere, the nearest the middle, up being up, nothing behind the eye, turned right; the target key's tap, hold to the menu and release; the warp key's point 80,000 along the craft's forward and the point beside a craft; a made-up context menu's box once open, Scan's place and its rules; and a made-up game given a trace's inputs: the planet picked, F's order to orbit it two cycles after its tap, Q's warp to the point ahead the cycle after, the pointer turning the camera, the menu held open turning it onto the planet, and Scan's use two cycles after the click; a trace's `input` lines read with their passes, and its `spin` lines by id |
| `stlegacy.unit.game` | The native game's skeleton (`game/`), on a map and mission made up (`fixtures.h`, `mission_dlls.h`): the world's objects by their definitions' `classLabel` in any case, their id (the map's with its sign set), team, label and transform, a positive id never found, a label compared exactly, and those skipped for no definition or no quoted class; the campaign's first mission, its list's first element with a `file`; the mission played: its start-up's variables, rules and subscriptions, `ScriptInit`'s lookup answered by the object's id and its other call counted unanswered, `ALWAYS_EVALUATE` changed from the start, a rule true at its first evaluation, its action run every pass while it stays true and making a script each time, a script's step run in the pass it's made and the script dropped the next, a variable set making both its rules be evaluated and the first fall false, the game time; the same run twice giving the same hash and a different one not; a timer started, ticked, run out, its value 2 then 0 then off the changed list, stopped, and started at under a thousandth; what isn't answered counted, 0 and a zero vector; the objects' state on a made-up world of two ships 5 apart, a starbase and a rock (`+0x144` with a positive id and one not there, `+0x0c8`, `+0x14c`, `+0x150`, `+0x0f0` by team and definition in any case, `+0x108` at its radius's edge, `+0x138` and its 1e30, `+0x350` and its zeros, `+0x1d8` in the map's order, the flags `+0x21c`, `+0x3f4`, `+0x0b8` and `+0x490` set, for a craft only where they're a craft's, a craft dead, `+0x370` removing a ship and a rock, a scan made by the player's craft and asked of by `+0x604` and `+0x608`, not of a dead object, then forgotten by `+0x60c`, `+0x660` with and without the tutorial, `+0x094` over two cycles, the cineractive director's and the teams' variables); the trace: the native game's objects, variables, calls and passes written, read back and compared with themselves, then with a copy with another answer, place and team, and float answers and places within and past the trace's tolerance; movement: the map's paths of both layouts and a map's cut short, a ship's facing and position by its centre, its speed and distance cycle by cycle against values worked by hand to its path's end, slowing and held, a point along a path by its length, a model's scale by `realLength` and its centre, the planets in their team's list by release, the order, placing and facing slots, the teams' values, music and speech, and the camera's shot done the cycle its seconds reach its path's legs, after `+0x524(0)` too; flight and the warp worked by hand (following no point by 0x4bea00's pieces, the warp's speed, limit and stop distance, starting, stopping and each stage), a model's sphere by its ellipsoid and `shieldPad`, a warp drive, the inhibit's check near a planet and a starbase on its timer, and made again each pass near a planet, seen level; the orbit's point far off and its way round, forwards and backwards, held within the map's extent (read by axis) and from climbing over it, the control's speed held to what is asked, an orbit flown round a planet by the turning a comparison gives and ended with the planet, a planet's turning drawn within 0.3 of its definition's, `+0x52c` choosing the player's ship once and stopping it; flown by keys, and the player's keys by a made-up `input.map`; the id table worked by hand (its lists taken, a slot claimed out of one, ids given back with their counts, a count past 0x7fff, the low list's end), objects spawned at a path's point and offset with their ids, labels, team lists and trace lines and none where the path, point or definition isn't found, the second team, another team, `+0x658`'s bits, the throttle by each of 0x4847e0's branches, and the removed counted and found by label through their cycle, then gone, their ids given back the newest first; the fight's slots (`+0x174`, `+0x178`, `+0x180`, `+0x1b0` by damage and repair and to a death, `+0x5e4`, `+0x5e8`, `+0x618`) on two made-up ships with hulls and shields, a hit's attacker marked, and the teams' strengths before the first pass and 200 passes on, the dead counted until removed; the cinematics' camera (`game/camera.h`): a shot along a path not made before `+0x4dc`, at the leg's middle half way looking back at its object, done at the path's end, the director gone at `+0x52c`; the Hermite curve, its tangent and ends, a closed path and a later start; `+0x524`'s paces and a step across legs by them, past an open path's end and round a closed one; the frame looking straight down and along z; a shot from one object at another with the eye's offset turned, taken by another script and let go; the fade cleared after a delay and past clear, darkened and held; and the trace's `camera` line read back and compared over six made-up passes, events, held and chasing passes and the field of view, worked by hand; the game camera (`ChaseCamera`): its settings from a made-up GameCamera and a Setup event over it, the frame of a pitch and a yaw, the free camera behind a made-up ship facing +x by its sphere and scales, turned past the pointer's dead zone and held at its pitch's bound, at its target with the look gone 0.4 of the way there, held at 70° up and free again at the look's angles, and the camera line's part for it read back with the first chasing pass apart |
| `stlegacy.unit.import` | Importing a made-up install: everything but the top `DirectX/`, in any case, a deeper `directx` folder and a `DirectX.txt` kept; the copy found again, and passing Verify Game Files; an unknown release's warning. A made-up DVD (`fixtures.h`: a setup database and two cabinets, a file and a block cut between them, folders named `short\|long` and `.`, a `DirectX/`), as files, as an image with its long names in the primary volume (as the one seen has them), as one with them in Joliet's beside 8.3 ones, and as the image's own path: English 1.0's plan, its files in the cabinets' order, `DirectX/` left out, imported and found again; another product's DVD as an unknown release; a DVD of the setup's names whose files aren't a setup, and one missing its second cabinet, waiting for the installed folder with the reason, and what *Add Installed Game...* takes and refuses; a cabinet damaged after the plan stopping the import, nothing left. Made-up patches (`fixtures.h`: an InstallShield launcher carrying a setup database with the patch's real ProductCode, its `MsiFileHash` and an LZX cabinet in a stream, a program with x86 calls, a folder spelt in another case than the DVD's): 1.1, 1.2 and both over the DVD's plan, each file replacing the DVD's once in its spelling, the release and notes after each, *Add Patch...* offered until 1.2, the import's files; 1.1 after 1.2, a patch twice, a patch on an unknown release and before the installed folder of a DVD not read, refused; *Apply Patch...*'s plan of the patch's files alone; another product's patch, a wrong hash, a cabinet missing, a launcher cut short or bare, refused, the plan left as it was, and damaged copies survived |
| `stlegacy.unit.render` | Legacy's programs (`render/programs.h`): the bump program's description against its shaders (`gfx::checkProgram`), its draw call's fields and its fallback's; then, where there's a GPU (Mesa's software Vulkan will do; without one it says so and passes), a mesh and textures made up here drawn through it with SDL's offscreen driver: a normal map leaning along the tangent lit from the side, the same with its texture coordinates mirrored (the tangents worked out turned round, facing away), a flat one's diffuse and highlight by the specular map, and the fallback, each against the lighting worked out here |
| `stlegacy.unit.start` | The program's start, on a made-up `Legacy.exe` and `NetworkManager.dll` written by the test: the stop at the first call nothing stands in for, in a DLL's start-up, in the program and on a thread it starts, and what it names (the function, who called it, the instructions run); the files, registry values, folders, libraries and windows asked for, a variable set and a line for a debugger; the limits on instructions (in a start-up and in the program, counting those run, not the one stopped at) and seconds; no network (`WSAStartup` refused); Reluva's MSVCP71 loaded first, and counted in the instructions; the game's own `msvcr71.dll` and `msvcp71.dll` loaded in Reluva's place, each after those it imports from whichever order they're given in, Reluva's MSVCP71 after the game's `msvcr71.dll` given alone, and the imports listed with and without them; what can't be set up, and the reason given (no program, no save folder or one in the game's, by its real path, a DLL given that Reluva stands in for or always loads, one missing); and that nothing is written in the game's folder; the program's clock moved to the host's at a moment, carrying on from the instructions' milliseconds and then going by the host's; and a frame's draws told, the interface's placed in its viewport and scaled to 1600 by 1200, with their colours and passes |
| `stlegacy.unit.missions` | The missions' interface, its table as the game has it (how many bytes each of the 420 slots pops, the two not known, the 25 x87 ones, the two variadic ones, the 29 getters, the classes' tables); the game's objects made up, called by code assembled in the test: ESP back where it was after each kind of method, x87 results taken off the stack (a `hot_float`'s, a timer's, the interface's), the variadic methods' texts formatted and their arguments left to the caller, a `Vector3` returned in the caller's buffer, variables set and got, the world's rules' engine, rules and where they're kept, subscriptions, scripts and steps, the callbacks; a call refused, one whose pops aren't known and one to a method not made up (`IIIE`'s +0x000) stopping the run; a made-up mission pair (the script keeping the interface and its variables, the rules importing them and registering two rules): the handshake, the rules registering, `ScriptInit` stopped at its first call into the game, after one, and run to its end, the log and the summary; the trial, every condition, action and step called and the save callback, what `ScriptInit` made not counted as the actions', and the DLLs unloaded; an action leaving ESP and the x87 stack wrong, caught; a wrong handshake, no `ScriptExtendInterface`, a mission missing or not a DLL; the missions listed in Windows' order, a script without its rules left out |

The known releases are checked by their signatures, given to detection
as a lookup: the game's own files are never in the tests.

### The basic engine test

`stlegacy.engine` (`tests/engines/stlegacy/engine.cpp`), without the
game's files. It makes a small install of its own (the three files
detection knows, an English marker, a few data files, and a `DirectX/`)
and takes it through what the launcher does: *Add Game...* (an unknown
release, as its files aren't the game's), the window title, *Import
Game...* (what is copied, `DirectX/` left out, the notes), the import run
and the copy found again and verified; *Import Game...* from a made-up
DVD's image (`fixtures.h`), its plan, notes and files unpacked; both
made-up patches added to that plan, the release, files and note they
leave and the import run; and
starting it, which ends at once with the reason, and again with
*Developer: Native Game* on, which stops at the made-up `db.pak`. What happens is checked against its record
(`data/engine-record.txt`). It also runs *Verify Game Files* on that
install, whole, then without `db.pak`.

Then the data viewer, on a second install made up of one file or two of
each kind (`tests/engines/stlegacy/fixtures.h` builds the models, chunk
files, maps and movie, shared with the unit tests): a model and one too
old, a chunk geometry file with its materials, DDS and TGA textures and
a broken one, two sprite tables, one a font, a sound, a broken sound and
a piece of music with their tables' rows, a movie and a broken one, two
object definitions, one including the other and a file not there, and a
map and a broken one. Each page draws each file, shown or not and its
status line recorded, then a key of its own pressed; the flat pages'
pixels are hashed, the 3D ones' only their status, as they're drawn in
floating point. Last, the viewer as `reluva-viewer` runs it, through
`findViewer("stlegacy")`: Tab through every page, then Esc.

### The launcher's tests

`tests/gui/library_maintenance.cpp` lists the game with the rest: its
details and known-issues page, its controls (*Not reviewed*), the
reasons for Continue Game, pause and the frame cap, its documents, its
icon, its name without files, and Verify Game Files on an empty folder.

### The game-files test

Point `RELUVA_STLEGACY` at an install, or Reluva's import of one (the
folder holding `Legacy.exe`), or add the game in the launcher. Then run
the steps labelled `gamedata` (`tests/engines/stlegacy/gamedata.cmake`):

```bash
RELUVA_STLEGACY="/path/to/Star Trek Legacy" ctest --test-dir build -L gamedata -R stlegacy
```

Without the variable or a launcher entry the steps show as skipped.

The DVD's import is a test of its own, `stlegacy-disc`
(`tests/engines/stlegacy/disc.cmake`), from `RELUVA_STLEGACY_DISC`: the
folder holding the DVD's image, or the drive or a copy of its files.

```bash
RELUVA_STLEGACY_DISC=/path/to/iso-folder RELUVA_STLEGACY="/path/to/Star Trek Legacy" \
    ctest --test-dir build -R stlegacy-disc
```

The patches are another, `stlegacy-patches`
(`tests/engines/stlegacy/patches.cmake`), from `RELUVA_STLEGACY_PATCHES`:
the folder holding `STL_patch_v1.1.exe` and `STLegacyv1.2.exe`, with
English 1.0's install in `RELUVA_STLEGACY` and the DVD in
`RELUVA_STLEGACY_DISC` for its import steps.

```bash
RELUVA_STLEGACY_PATCHES=/path/to/patches RELUVA_STLEGACY_DISC=/path/to/iso-folder \
    RELUVA_STLEGACY="/path/to/Star Trek Legacy" ctest --test-dir build -R stlegacy-patches
```

| Step | What it runs |
|---|---|
| `stlegacy.gamedata.release` | What the game is (`detect`), and Verify Game Files (`stlegacy verify`), every file of the release by the table built in |
| `stlegacy.gamedata.import` | What *Import Game...* would copy (`import`, with no destination): every file but `DirectX/`'s, counted against the folder's own; and every file's MD5 but `DirectX/`'s (`stlegacy hashes`), the `hashes` line, which the patches' steps check their imports against |
| `stlegacy.gamedata.start` | How far the program's start gets in the x86 interpreter (`stlegacy start`), with what it writes going to a folder in the build's (`build/gamedata/stlegacy/start/save`), never the game's |
| `stlegacy.gamedata.run` | The program played by `tests/engines/stlegacy/data/runs/stl12.txt` on the start's clock of instructions (`stlegacy run -fixed-clock`): the logo movies skipped, the campaign begun from the main menu, STL12 loaded and played for 20 of the program's seconds, with what it writes going to `build/gamedata/stlegacy/run/save`. No timings are in the record |
| `stlegacy.gamedata.skirmish` | The program played by `tests/engines/stlegacy/data/runs/skirmish.txt` on the start's clock to 9,000,000,000 instructions: the logo movies skipped, the skirmish's match settings, `pccestus.sol` chosen, three hard AI set in the player list, the skirmish launched and played for its first moments, with what it writes going to `build/gamedata/stlegacy/skirmish/save`. No timings are in the record |
| `stlegacy.gamedata.data` | The text-like data read by Reluva's readers: `db.pak`'s entries, each against the loose file it was made from (`stlegacy pak`); every object definition by name, from the pak and from the loose files alone, and every loose `.odf` and `misc/gui_*.cfg` (`stlegacy odf`); every XML file (`stlegacy xml`); the C-like settings and the database's class headers (`stlegacy headers`); `config.cfg` (`stlegacy config`); the database's tables (`stlegacy tables`). Each record is of hashes and counts, none of the files' text |
| `stlegacy.gamedata.assets` | The sprite tables, maps, models and textures read by Reluva's readers: every `.spr`, then the program's loads of them, each texture and name they use checked (`stlegacy spr`); every map, each object's definition found and each mission's DLLs (`stlegacy maps`); every model and chunk file, each texture, sprite node, emitter and animation they name, and each object definition's model (`stlegacy models`); every `.dds` file as the renderer's texture, counted by header, type, format and levels, with DXT1's one-bit alpha (`stlegacy textures`). Each record is of hashes and counts, none of the files' contents |
| `stlegacy.gamedata.viewer` | The data viewer's pages (`stlegacy pages`), a record each: every file of its kind drawn as the viewer draws it on stepping to it, a line each of what the page shows of it or why it isn't shown, and the counts of each. Each record is of hashes and counts, none of the files' contents |
| `stlegacy.gamedata.effects` | Every effect file read as D3DX takes it (`stlegacy effects -q`), the technique each Graphics Detail picks of each on cards with `ps_2_b`, `ps_2_0` and less held against Reluva's table of them: the technique, its quality and vertex format, each pass's name, role, profiles, states and the textures its pixel shader reads. The record is of counts |
| `stlegacy.gamedata.gpu` | The Models page drawn on the GPU (`stlegacy pages models -gpu`, by SDL's offscreen driver; Mesa's software Vulkan will do): every model through its effects, the glows and the bloom, at Low and then at Very High with its shadow map; the Chunks page at Very High, on a `ps_2_b` card and on a `ps_2_0` one (`-shaders ps20`); and the Maps page at Very High, every map's objects placed, lit by its lights and shadowed by each other, the whole map seen, and one map (`mpramatis`) from among its asteroids, near enough for shadow maps: a line each of what the page shows, with the effects its groups drew with and the shadow map's size, or a map's objects, models, lights, shadow maps, casters, draws and passes. No pixels are recorded |
| `stlegacy.gamedata.missions` | The missions' DLLs in the x86 interpreter against the game's objects made up (`stlegacy mission`): every pair to `ScriptInit`'s first call into the game (`missions`); every pair run on, with each condition, action and step called once, then unloaded (`trial`); STL13's every call (`stl13`) |
| `stlegacy.gamedata.native` | The native game without a window (`stlegacy play`): the campaign's first mission, STL12, its map made into the world, its DLLs started against the native interface and 3,000 game cycles run, a minute of the game (`stl12`): the objects made by class, the calls by kind, those not answered, the rules, scripts and timers, and a hash of every call; and 300 cycles with every call logged, only the log's checksum kept (`stl12-calls`); and 300 with the interface's trace written (`stl12-trace`), only the trace's checksum kept; and Reluva's duel of STL12's Enterprise and an ambusher (`stlegacy duel`, `duel`): how each is left, the cycle one died and a hash of the hits |
| `stlegacy.gamedata.trace` | The hosted program's interface traced (`stlegacy run -interface`, the JIT off), by `tests/engines/stlegacy/data/runs/stl12-trace.txt` on the start's clock: STL12 begun as the run step begins it, the options' tutorial turned off on the way, and played through its opening, its objectives' screen closed, a planet scanned by the context menu and a flight and a warp to the asteroids' ambush, its objects at every 50th pass, those spawned, the game's variables, every pass and every call the missions make into the interface (`hosted`: counts and a hash); then the native game, its tutorial off, run pass for pass against it (`stlegacy play -compare -quiet -tutorial off`, `compare`): the objects and variables compared, how many calls compared, matched and differed by kind, and the first divergence's pass, call and slot, with the answers and places within 0.5 counted apart (`compare-objects`); the objects spawned, by count, pass and id, definition (a hash) and place (`compare-spawns`: the program's three ambushers, natively spawned later), the hosted run's input replayed at the passes the program took it in and its planets' turning given, and the order it left the player's craft (`compare-inputs`); the camera each pass, the cinematics' and their shots' starts and ends at the program's passes and the director's eye and aim against the program's, and between the cinematics the game camera's, natively (its frames given the hosted run's seconds) and by its rule on the hosted program's own inputs (`camera`); and the same with the speech's slots given the hosted program's answers (`-hosted-speech`: `speech`, `speech-objects`, `speech-spawns`). Past the spawn the run fights the ambush, the left button held on the nearest ambusher until it is dead and the others have left; with the program's hits given the native crafts too (`-hosted-hits`), the hits, deaths and the crafts' hulls and shields compared (`damage`), the calls (`damage-calls`) and the camera, to the cinematic after the ambusher's death (`damage-camera`), and with the native AI and weapons instead, the AI's and the weapons' draws given the program's states (`-hosted-draws`: `ai-damage`, and each craft's flight from pass 3,000 against the program's, `ai-flight`, the hosted run tracing it with `-flight 3000`) and not (`own-damage`). No call or text of the mission is in the record. About ten minutes a release |
| `stlegacy-patches.gamedata.read` | Each patch's files as Reluva takes them out of it (`stlegacy patch`): path, size and MD5, each checked against its setup's size and `MsiFileHash` |
| `stlegacy-patches.gamedata.install` | With `RELUVA_STLEGACY` at English 1.0's install: the install imported with both patches, with 1.1 and with 1.2 alone (`import -patch`), each found as its release and its files' MD5s checked against the `english-1.1` or `english-1.2` import record's `hashes` line; then the release table made of the install and the two patched imports (`stlegacy release-files`, checked against the patches' `MsiFileHash` and, with `RELUVA_STLEGACY_DISC`, the DVD's), which must be the one built in. The imports are deleted after |
| `stlegacy-patches.gamedata.dvd` | With `RELUVA_STLEGACY_DISC` as well: the same three imports from the DVD, checked against the same records |
| `stlegacy-disc.gamedata.import` | *Import Game...* from the DVD, to `build/gamedata/stlegacy-disc/import/game` (`import`), then what is found there (`detect`), and every file's size and MD5 (`stlegacy hashes`); the import is deleted after. With `RELUVA_STLEGACY` at English 1.0's install as well, the import's sizes and MD5s are checked against the install's but `DirectX/`'s, not recorded |

Each record (`tests/engines/stlegacy/data/gamedata/<release>/`) holds the
output's checksum and a summary line: 1.0's says 14,489 files to copy,
the install's 14,529 less the 40 in `DirectX/`. The import step checks
that count against the folder's own without recording the folder's, so
an import of the install, which has no `DirectX/`, passes with the
install's records. The start step records where the start stops: on
Reluva's runtimes, with Direct3D 9's recording device, the program plays
its logo movies and draws its main menu until the tool's limit of
4,000,000,000 instructions, 7,439 frames in 1.0 (1.1 7,396, 1.2 7,393;
[running.md](systems/running.md#loading-and-starting-the-program)), in
about 29 seconds a release. The limit is on instructions, so where it
stops, and the report, are the same in every run; its graphics lines
(frames, draws, the first and last frames' passes, what was made, D3DX9's
counts) are in the record's checksum. The C runtime's `exit` is recorded
as the program ending the process, with its code; a fault is recorded as
a missing call is; only a set-up that fails fails the step. A stand-in
added that the program calls before the limit changes the record: that
is the step's use. The run step's record says where the script stopped
it, after 2,396,914,397 instructions in 1.0, in 8 or 9 seconds a
release; its steps' times are the program's, so the same in each run,
and the speed and profile lines are left out. A stand-in that changes
what the program sees on the way changes it. The skirmish step's is the
same for `data/runs/skirmish.txt` to its limit, 9,000,000,000
instructions, the skirmish playing, in 43 to 46 seconds a release; its
`file pccestus.sol` step checks the map the clicks reached. The
missions' summaries are the same in the three releases, whose mission
files are the same: the 19 pairs agree on the version (0x54), make 983
variables (503 `hot_int`, 480 `timer_int`), register 773 rules with
1,422 subscriptions, and run without a fault; STL13's `ScriptInit` makes
46 calls. Only STL13's log differs, by the release it names. The native
step's counts are the same in the three releases: STL12's 390 objects
all made, 711 calls before the first cycle, and in a minute 191,580
calls, 38 of them to the 7 slots not answered yet; the calls' hash is
1.1's and 1.2's on both, and 1.0's its own, as its teams' lists take in
the planets. The flight by keys (`stl12-keys`) takes all 6 presses and
ends where the record says, its world's hash 1.1's and 1.2's on both and
1.0's its own, as the native run's; the data step's key maps are 1.0's
and the patches', which differ. The trace step's
differ by release, as each release's frames take another number of
instructions: 1,014 passes and 14,628 calls on 1.0, 834 and 12,243 on
1.1, 893 and 13,024 on 1.2, of which 14,255, 11,901 and 12,667 match
and 322, 296 and 309 are within 0.5; the first divergence is each
release's first speech, `+0x4a8` at pass 496 on 1.0, 451 on 1.1 and
474 on 1.2. Of the objects at the passes compared, 1,182, 1,172 and
1,185 of 3,470 are within 0.5, the furthest 9.3 (an asteroid's drift);
of the craft the program moves, 35 of 57, 36 of 58 and 36 of 58:
STL12's shuttle is within 0.009 units at every pass compared to 350 and
0.008, 0.164 and 0.165 at 400, past its warp; the rest are craft the
program nudges by up to 1.2 and Reluva leaves
([native-game.md](systems/native-game.md#flight)). The data
step's records are the same in the three releases but the XML's, whose
patched interface files differ; each command fails its step if a file of
its kind doesn't read, and takes under a second. The assets step's are
the same in the three releases, whose sprite tables, maps and models are
the same, and take about a second a release with the files cached: each
command fails its step if a file doesn't read, but for the models the
program refuses or would read past the end of, which are counted
([formats/m3d.md](formats/m3d.md#unsupported)). The viewer step's
records are the same in the three releases, as the assets' are; every
page opens every file of its kind, all shown but the 11 models, 2
sprites and 1 font whose files are refused or missing
([systems/viewer.md](systems/viewer.md#what-each-page-shows-of-the-game)),
in about 43 seconds a release, most of it the 7,794 sounds and the
movies decoded. The effects step's are the same in 1.0 and 1.1, and
1.2's differs by the post-process effects' second technique; every
effect matches the table, in under a second. The gpu step's are the
same in the three releases, every model the software page shows drawn
on the GPU too, at Low and at Very High, every chunk file at Very High
on both cards, and every map, in about four minutes a release on Mesa's
software Vulkan. They change
with what the game's objects made up answer, as they come to do more of
the game.

- **The DVD's import** (`english-1.0-dvd/`) writes 3.4 GB, and takes
  about a minute and a half from an image on a local disk: 14,489 files,
  3,326,444,911 bytes, found as English 1.0, byte for byte the install's
  but `DirectX/`.
- **The patches** (`patches/`): 1.1's 7 files, 4,171,247 bytes, and
  1.2's 15, 4,471,481. Each patched import, from the install or the DVD,
  is byte for byte its release's folder but `DirectX/` (14,489 files for
  1.1, 14,490 for 1.2). The install step writes up to 10 GB and takes
  about a minute and a half; the dvd step about three minutes. Verify
  Game Files takes about ten seconds a release.
- **What they were made on.** 1.0's, a fresh install of the DVD that was
  never run: the game may write into its folder as it runs (where
  `myconfig.cfg` goes isn't traced), which would change the import
  step's. 1.1's and 1.2's, the 1.0 install with each patch's files laid
  over it by hand, as no install a patch made was at hand
  ([UNCONFIRMED.md](UNCONFIRMED.md#inferred)).
- **Another release** (an edition not seen, or a changed file) gets the
  records' folder `unknown-release`, and none is committed: keep a
  baseline of your own, from the command line (`RELUVA_GAMEDATA_RECORDS`
  and `RELUVA_GAMEDATA_UPDATE=1`) or with the Tests window's *Make my
  baseline*, each found only the way it was made
  ([DEVELOPMENT.md](../../DEVELOPMENT.md#the-tests-window)). The same
  goes for a played install.
- **Seen to fail**, each with the code broken on purpose: `common.unit.compound_file`,
  with a version 3 size's high half read, the DIFAT's sectors not
  followed, a last sector cut short refused, the tree's loop not caught,
  a chain shorter than its stream let through, the mini stream not used;
  `common.unit.msi`, with 3-byte string indexes not read, numbers not
  offset, a `.` folder taken as a name, long names not taken, packed
  names' characters swapped, a hash's parts in the wrong order, long
  strings read, a folder loop not caught, and files not in `Sequence`
  order; `common.unit.cabinet`, with a cut block not joined, a split
  file listed twice, a continued folder not joined, a checksum's tail
  taken wrong, MSZIP's history not kept, a file before the last not
  starting its folder again, the folders' and blocks' reserve not passed
  over, a cabinet's place and set number not checked, the next name not
  checked, names not read as UTF-8, and LZX taken as MSZIP;
  `common.unit.lzx`, with a tree length's change added, not taken off,
  aligned bits from 4 footer bits, and the x86 calls' tail of 10 bytes
  made 6 (which the patches' read step catches too);
  `common.unit.cabinet`, with the LZX decoder not started again for a
  folder; `common.unit.installshield_launcher`, with the key not started
  again every 1,024 bytes; `stlegacy.unit.import`, with a patch's file
  added beside the plan's rather than over it, and a patch's MD5s not
  checked; `stlegacy.unit.detection`, with missing files counted in the
  wrong folder, and the table's paths' keys looked up wrong;
  `common.unit.archives`, with an import's cabinet file's size not
  checked, its progress not reported a piece at a time, and its cabinet
  files read as copies; `stlegacy.unit.import`, with the DVD's `DirectX/`
  imported, the image's own path not taken, and another product's DVD
  taken as English 1.0; `common.unit.xml`,
  with an attribute given twice let through; `stlegacy.unit.data`, with
  ODF keys not lowercased, `atoi`'s wrap made a clamp, a pak's text not
  checked for its NUL, a name not declared read as 0, an enumeration's
  value without its prefix refused, `config.cfg`'s names matched in
  their case, and the item cache's folders taken last first, which
  fails the data step too; `stlegacy.unit.assets`, with `@tmaterial`
  not known by its first six characters, the maps' game type read from
  3006, the 1.4 lighting model not less 1, the chunk groups' material
  index one more, and `.tga` looked for before `.dds`; the assets step,
  with a sprite node's name not cut at its `_`; the import
  step and `stlegacy.unit.import`, with `DirectX/` taken out of the
  import's skip list; `stlegacy.engine`'s viewer, with the font's
  characters counted from 33, the ODFs' second key winning, and the
  chunk's material file not looked for; the viewer step and
  `stlegacy.engine`, with the sounds' table rows matched in their case;
  the
  start step, with the line it prints of the
  threads at its stop changed, and with the graphics lines left out; the missions step and
  `stlegacy.unit.missions`, with the bytes `ScriptInterface` +0x1d8 pops
  changed in the interface's table; `stlegacy.unit.start`, with the
  game's own DLLs loaded in the order given, the instruction a limit
  stopped at counted, or the game's own folder taken as a save folder;
  `stlegacy.unit.missions`, with `IIIE`'s +0x000 answered, or the
  trial's scripts counted from the loading; `stlegacy.unit.start`, with
  the report's graphics line left out, with the clock's move to the
  host's not made, and with the draws' viewport not followed; the run step, with the Direct3D 9
  device's window left its own size, when the clicks don't land and the
  run goes on to its limit in the menu; `stlegacy.unit.effects`, with
  the glow's blur of 7 taps, the fixed function's third attenuation
  factor not divided by the range, and the bloom added over the whole of
  its target; and with each of slice 5's broken in turn: the shadow
  map's size bounds, its vertex flag, `RenderDiffuse`'s eight lights,
  `BumpSpecularFull`'s kind, the portal's, the motion blur's matrix, the
  movie's rows, the prelit nebula's colour, the choice's cap, the states
  a pass keeps, `SpecularFull`'s packing and the chain's empty
  technique; and with each of slice 6's: the manager's states not set
  again at a draw, the stencil's not kept, the lights' ranks the other
  way, the casters' box without their radius, the receiver among its
  own casters, the second caster not drawn, the `ps_2_0` card's case
  drawn on `ps_2_b`, an object's axes not swapped and a sphere's radius
  left out of the view's test; the effects step, with `Nebula`'s culling
  changed in the table and `Decal`'s textures one fewer; and the gpu
  step, with the effect chosen for a group without `specular`, and with
  the shadows' box without the casters' radius (the near map's casters
  change); and phase 8's first slice: `stlegacy.unit.game`, with an
  expired timer's 1 cleared straight to 0, and with `+0x344` not
  answered, which the native step's record catches too; and
  `stlegacy.engine`, with the native game's setting's key misspelt;
  and phase 8's second slice: `stlegacy.unit.game` with each new slot's
  answer broken in turn (`+0x094` given 0, `+0x0b8` and `+0x490` not
  setting their flag, `+0x0c8` given 0, `+0x0f0` without its
  definition, `+0x108` without its radius, `+0x138` not rooted,
  `+0x144` taking a dead object, `+0x14c` 0 for no craft, `+0x150`
  any team, `+0x1d8` its second craft lost, `+0x21c` and `+0x3f4` for
  any object, `+0x350` all zeros, `+0x370` removing nothing, `+0x604`
  1, `+0x660` always 1), with a removed craft not dead, the counts
  taking the dead, a team's list the other way round, the cineractive
  and the teams' variables not set, and the comparison's places,
  answers and variables not compared; and slice 3c's: `stlegacy.unit.game`
  with following no point timed by the deceleration, the stage after
  jumping at 1.7 s, the stop distance's ratio held to 5, the speed a
  warp starts at taken as 0, `shieldPad` not read, the warp drive's
  class not found, the planets' multiplier taken as 1, a craft that
  keeps none from warping checked, a binding's `-` inputs not checked,
  the throttle's step a half, and the kept speed left out; and
  `stlegacy.unit.data`'s key map with 9 lines let in a block and a `}`
  anywhere in a line ending it.

### What the automated checks don't cover

- **The launcher's own windows:** the Import window with the DVD's plan,
  its progress and *Add Installed Game...*, the details panel, the icon
  as drawn.
- **A DVD drive**, as against a folder of its files or its image, and
  the DVD's import of a release other than 1.0's.
- **Installs a patch made**, on Windows, and the editions not seen.
- **Everything of playing**: focus, pause, display, mouse, sound and
  screenshots wait for the game to run.
- **The original's look, sound and timings:** what to record of it is in
  [research/to-record.md](research/to-record.md).

## A playthrough by hand

To come with the game's playing. Until then, with the game's own files:

1. `reluva --hash` on `Legacy.exe`, `NetworkManager.dll`, `db.pak` and
   `I AM AN ENGLISH FILE.txt`: the signatures in
   [systems/game-files.md](systems/game-files.md#telling-releases-apart).
2. `reluva --detect` (or `reluva-tool detect`) on the install: its release.
3. `reluva-tool import` on it, without a destination: 14,489 files for
   1.0, no `DirectX/`; then with one, and the copy compared with the
   install and detected again.
4. `reluva-tool import` on the DVD's files, on the folder holding its
   image and on the image: 14,489 files for 1.0, no `DirectX/`; then
   with a destination, and `reluva-tool stlegacy hashes` on the copy and
   on the install, the same but for `DirectX/`.
5. `reluva-tool media-needs` on the install with `-all -unbound`, and on
   `Legacy.exe` and `NetworkManager.dll` alone: what each module imports
   that nothing stands in for, with every stand-in of Reluva's shared
   code. For 1.0, 20 of `Legacy.exe`'s 504 (`NetworkManager.dll`'s, which
   a file alone doesn't load) and
   none of `NetworkManager.dll`'s 167; each mission's script none, its
   rules only its script's.
6. `reluva-tool stlegacy start` on the install: on Reluva's runtimes it
   plays the logo movies and draws the main menu until the limit, 4
   billion instructions, 7,439 frames presented, the first after
   422,271,461 instructions, and 146 textures and 36 effects read; with
   `-imports`, what each module imports that nothing stands in for; with
   `-own msvcr71.dll -own msvcp71.dll`, given in either order, the same
   on the game's own runtimes, slower: 6,293 frames, the first after
   1,009,888,884. `-limit 16000000000` shows the menu longer. Then
   `reluva-tool stlegacy run` on it with
   `-script tests/engines/stlegacy/data/runs/stl12.txt -seconds 120`: by
   the host's clock, the movies skipped, the main menu at hundreds of
   frames a second, then STL12 loaded and its opening played, its frames
   a second over each 2 seconds, the speed of the machine's own
   ([running.md](systems/running.md#running-it-by-a-script)). With
   `-script tests/engines/stlegacy/data/runs/skirmish.txt -host-clock-at
   playing -window 10`, the busiest skirmish: on the instruction clock to
   the launch, `pccestus.sol` with three hard AI, then by the host's, its
   battle at about 30 frames a second; make its last wait longer to time
   more of it. Nothing in the game's folder should change.
7. `reluva-tool stlegacy mission` on the install: STL13's handshake
   (0x54), the rules registering and `ScriptInit` stopped at its first
   call, `ScriptInterface +0x1d8(1, 0)`; `all -quiet`, a line for each of
   the 19 pairs and their totals (773 rules, 1,422 subscriptions);
   `all -quiet -trial -unload`, none unbalanced or failed. Nothing in the
   game's folder should change.
8. `reluva-viewer` on the install, each page in turn
   ([systems/viewer.md](systems/viewer.md#in-reluva)): ships whole, their
   names reading the right way round, L through their levels of detail
   and H their hardpoints; a movie played with its sound; a sound and a
   piece of music played; a font's sample line; a map's objects and
   slots. `reluva-tool stlegacy pages` on it: the counts in
   [viewer.md](systems/viewer.md#what-each-page-shows-of-the-game).
9. In the launcher: *Add Game...*, *Scan for Games* and *Locate Game* on
   the install; *Import Game...* on it and on the DVD; the icon, the
   details panel and *Verify Game Files*; *Start*, which shows the reason
   it can't be played.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2 January 2027 | English 1.0, 1.1, 1.2 | Linux | The game camera (phase 8's slice 7b, in part): on 1.0 the game camera's frame, placing, turning, modes and smoothing followed from the code and the options' sensitivity probed; hosted runs of STL12 on each release with its mode, each frame's seconds, angles, object and ship traced at 0x52c8d0 (0x52ca60, 0x52cfe0); between the cinematics 6,857, 6,882 and 6,543 chasing passes, of which on the program's own inputs 6,848, 6,861 and 6,537 within 0.5 and 0.001 (the rest at hits on the player's ship), natively 1,322, 1,176 and 1,221 (none after the native flight parts at the ambush); every other line of the plays as before; the game-files tests' `trace` step updated on each release, the other 12 steps passing, all 13 passing without updating |
| 2 January 2027 | English 1.0, 1.1, 1.2 | Linux | The cinematics' camera (phase 8's slice 7, in part): on 1.0 the cineractive director, its tracks, the eye's path, the render camera, the chase camera's statics and the fade probed each pass through STL12's opening and the ambush's start (4,300 passes), the director's update and the chase camera's setter broken on, and two frames' draws of the opening looked at for a letterbox; hosted runs of STL12 on each release with the camera traced each pass, and `stlegacy play -compare -tutorial off` against them, alone and with `-hosted-speech -hosted-hits`: every cinematic and shot started and ended at the program's pass (with the hits given, three cinematics and nine shots on each), the first divergences without the speech the same (495, 451, 474) and with the hits every hit and the death at the program's pass. Each new record and the unit tests' new rules broken once and seen to fail. The native and trace steps' records made again, then the whole game-files test passed on each release |
| 1 January 2027 | English 1.0, 1.1, 1.2 | Linux | The flight under the attack (phase 8's slice 6d, in part): hosted runs of STL12 on each release with each craft's flight traced from pass 3,000; on 1.0 each craft's object, smooth control, AI process and node probed each pass through 3,781 to 4,300, the world step's blocks at 3,781, 3,782, 4,209 and 4,210, the Enterprise's engines system to 4,152 and the weapons' choice through 3,781 to 3,830; `stlegacy play -compare -tutorial off -hosted-speech` against them with `-hosted-draws`, without, and with `-hosted-hits` (every hit and the death still at the program's pass); the first divergences without the speech the same (495, 451, 474). Each new rule of the unit tests broken once and seen to fail. The trace step's records made again, one release at a time, then the whole game-files test, whose thirteen steps pass on each release. Nothing in the game's folders changed |
| 1 January 2027 | English 1.0, 1.1, 1.2 | Linux | The beams and the weapons system's energy (phase 8's slice 6c, in part): on 1.0 the weapons system's energy and flags, the player's and the AI's phasers fired, the beams made, stepped and their damage, and 0x445240's answer probed through passes 3,775 to 4,420 of STL12's ambush, and each hardpoint's entry and place at the reach's checks at 4,150 to 4,212 and 4,276 to 4,279; `stlegacy play -compare -tutorial off -hosted-speech` against the hosted runs of 6b's with `-hosted-draws` and without. Each new rule of the unit tests broken once and seen to fail. The trace step's records made again, one release at a time, then the whole game-files test, whose thirteen steps pass on each release. Nothing in the game's folders changed |
| 1 January 2027 | English 1.0, 1.1, 1.2 | Linux | How the AI fires (phase 8's slice 6b, in part): on 1.0 the weapons' and the weapons system's calls probed through passes 4,300 to 4,800 of STL12's ambush (the choice's draws, the pulse cannons' fire, shots and waits, the hits); hosted runs of STL12 through the ambush on each release with the weapons' draws traced too, and `stlegacy play -compare -tutorial off -hosted-speech` against them with `-hosted-draws` and without. Each new rule of the unit tests broken once and seen to fail. The native and trace steps' records made again, then the whole game-files test, whose thirteen steps pass on each release. Nothing in the game's folders changed |
| 31 December 2026 | English 1.0, 1.1, 1.2 | Linux | The AI's attacks (phase 8's slice 6, in part): hosted runs of STL12 through the ambush on each release with the AI's draws traced, and on 1.0 its process's fields probed each pass; `stlegacy play -compare -tutorial off -hosted-speech` against them with `-hosted-draws`, without, and with `-hosted-hits` (every hit and the death still at the program's pass); the first divergences without the speech the same (495, 451, 474). Each new record and the unit tests' new facts broken once and seen to fail. The trace step's records made again, then the whole game-files test, whose thirteen steps pass on each release. `stlegacy.unit.ai`, `stlegacy.unit.combat`, `stlegacy.unit.game` and the comparison with `-hosted-speech -hosted-draws` on 1.0 under ASan and UBSan (leaks not checked). Nothing in the game's folders changed |
| 31 December 2026 | English 1.0, 1.1, 1.2 | Linux | Weapons and damage (phase 8's slice 5): hosted runs of STL12 by the trace's script through the ambush's fight to the ambusher's death on each release, every hit traced with the program's random state, and `stlegacy play -compare -tutorial off -hosted-speech -hosted-hits` against them: every hit at the same pass (1,704, 1,984 and 2,395), the death at the same pass, the hulls within 0.001; each new record and three of the unit tests' facts broken once and seen to fail. The native and trace steps' records made again, then the whole game-files test, whose thirteen steps pass on each release. `stlegacy.unit.combat`, `stlegacy.unit.game`, `stlegacy.unit.commands`, `stlegacy.unit.data`, `stlegacy.unit.missions`, the duel and the comparison with `-hosted-speech -hosted-hits` on 1.0 under ASan and UBSan (leaks not checked). Nothing in the game's folders changed |
| 31 December 2026 | English 1.0, 1.1, 1.2 | Linux | The orbit's turn and the warp (phase 8's slice 4e): hosted runs of STL12 on each release with the Enterprise dumped every pass, against the native ship pass by pass, and `stlegacy play -compare -tutorial off` against slice 4d's traces, with and without `-hosted-speech`: the three ambushers spawned natively at the program's passes on each release, the ship within 0.5 at every pass to the ambush on 1.0, to 3,218 on 1.1 and 3,444 on 1.2. The native and trace steps' records made again, then the whole game-files test, whose thirteen steps pass on each release. `stlegacy.unit.game`, `stlegacy.unit.data`, `stlegacy.unit.commands` and the comparison with `-hosted-speech` on 1.0 under ASan and UBSan (leaks not checked). Nothing in the game's folders changed |
| 31 December 2026 | English 1.0, 1.1, 1.2 | Linux | The orbit, the warp's hold, Q and where input is read (phase 8's slice 4d): `stlegacy run -interface` on each release, each input recorded where the program took it and the planets' turning traced, and `stlegacy play -compare -tutorial off` against it, with and without `-hosted-speech`: the three ambushers spawned natively on each release, 16, 7 and 16 passes late. The native and trace steps' records made again, then the whole game-files test, whose thirteen steps pass on each release (about thirteen minutes a release, the gpu step six and a half, the trace step three and a half). `stlegacy.unit.game`, `stlegacy.unit.commands`, `common.unit.windows` and the comparison with `-hosted-speech` on 1.0 under ASan and UBSan (leaks not checked). Nothing in the game's folders changed |
| 30 December 2026 | English 1.0, 1.1, 1.2 | Linux | Past the mission's start (phase 8's slice 4b): `stlegacy run -interface` on each release by the new `stl12-trace.txt`, STL12 traced from the menu, its tutorial turned off, through the objectives' screen, the scan and the warp to the ambush (4,141, 3,595 and 3,818 passes, the three ambushers at pass 3,781, 3,279 and 3,483), the run's steps found by hosted runs with `-draws` and probes, and `stlegacy play -compare -tutorial off` against it, with and without `-hosted-speech`. The trace step's records made again, then the whole game-files test, whose thirteen steps pass on each release. `stlegacy.unit.game`, `common.unit.input_script`, the hosted run by the script on 1.0 and its comparison with `-hosted-speech` under ASan and UBSan (leaks not checked). Nothing in the game's folders changed |
| 30 December 2026 | English 1.0, 1.1, 1.2 | Linux | Spawning, teams and the gone (phase 8's slice 4): `stlegacy run -interface` on each release, STL12 traced through its opening to the mission's start (2,467, 2,085 and 2,281 passes), and `stlegacy play -compare` against it, with and without `-hosted-speech`; on 1.0 hosted runs on past the start with Enter, Esc, Space and clicks, which brought no more passes. The native and trace steps' records made again, then the whole game-files test, whose thirteen steps pass on each release. `stlegacy.unit.game`, `stlegacy play` on STL12 and the trace's comparison with `-hosted-speech` under ASan and UBSan (leaks not checked). Nothing in the game's folders changed |
| 29 December 2026 | English 1.0, 1.1, 1.2 | Linux | Flight (phase 8's slice 3b): `stlegacy play -compare` against each release's trace, the shuttle's place against the program's at each compared pass; the native and trace steps' records made again, then the whole game-files test, whose thirteen steps pass on each release. `stlegacy.unit.game`, `stlegacy play` on STL12 and the trace with its comparison under ASan and UBSan (leaks not checked). Nothing in the game's folders changed |
| 28 December 2026 | English 1.0, 1.1, 1.2 | Linux | Movement (phase 8's slice 3): `stlegacy run -interface` on each release, STL12's 120 seconds traced with the objects at nine passes, and `stlegacy play -compare` against it; the native and trace steps' records made again, the assets step's unchanged, then the whole game-files test, whose thirteen steps pass on each release. `stlegacy.unit.game`, `stlegacy play` on STL12 and the trace with its comparison under ASan and UBSan (leaks not checked). Nothing in the game's folders changed |
| 28 December 2026 | English 1.0, 1.1, 1.2 | Linux | The objects' state and the interface's trace (phase 8's slice 2): `stlegacy run -interface` on each release, STL12's 120 seconds traced, and `stlegacy play -compare` against it; the native and trace steps' records made, then the whole game-files test, whose thirteen steps pass on each release. `stlegacy.unit.game`, `stlegacy play` on STL12 and the trace with its comparison under ASan and UBSan (leaks not checked). Nothing in the game's folders changed |
| 28 December 2026 | English 1.0, 1.1, 1.2 | Linux | A map's scene (phase 7's slice 6): `stlegacy pages maps -gpu -detail veryhigh` on each, every map's objects placed, lit and shadowed on Mesa's software Vulkan, and `pages chunks -gpu -detail veryhigh -shaders ps20`; on 1.0 maps looked at from afar and among their objects. The gpu step's records made again (the models' and chunks' unchanged), then the whole game-files test, whose eleven steps pass on each release. `stlegacy.unit.effects` on Mesa's software Vulkan, and under ASan and UBSan, with the Maps page drawn so too. Nothing in the game's folders changed |
| 28 December 2026 | English 1.0, 1.1, 1.2 | Linux | The native game's skeleton (phase 8's slice 1): `stlegacy play` on each release, STL12 for 1,500, 3,000 and 15,000 cycles, the same on each and each time, and on 1.0 with `-log` and `-png`, the frame looked at; the native step's records made, then the whole game-files test, whose twelve steps pass on each release. `stlegacy.unit.game`, `stlegacy.unit.missions`, `stlegacy.engine` and `stlegacy play` under ASan and UBSan (leaks not checked). Nothing in the game's folders changed |
| 27 December 2026 | English 1.0, 1.1, 1.2 | Linux | Every Graphics Detail's effects and the shadow maps (phase 7's slice 5): `stlegacy effects` on each release, every level's technique on cards with `ps_2_b`, `ps_2_0` and less matching Reluva's table for all 36 effects; `stlegacy pages models -gpu` at Low and Very High and `pages chunks -gpu -detail veryhigh` on each, every model and chunk file the software pages show drawn on Mesa's software Vulkan, and on 1.0 `stlegacy page models -gpu` at each level looked at; `stlegacy bench` on 1.0's first 20 models. The effects and gpu steps' records made again, then the whole game-files test, whose eleven steps pass on each release. `stlegacy.unit.effects` on Mesa's software Vulkan, and under ASan and UBSan. Nothing in the game's folders changed |
| 27 December 2026 | English 1.0, 1.1, 1.2 | Linux | The lowest Graphics Detail's effects (phase 7's slice 4): `stlegacy effects` on each release, all 36 effects' techniques for Low matching Reluva's table; `stlegacy pages models -gpu` on each, every model the software page shows drawn on Mesa's software Vulkan through its effects, and on 1.0 `stlegacy page models -gpu` drawing ships and stations, looked at beside the software view's. The effects and gpu steps' records made, then the whole game-files test, whose eleven steps pass on each release. `stlegacy.unit.effects` on Mesa's software Vulkan. Nothing in the game's folders changed |
| 27 December 2026 | English 1.0, 1.1, 1.2 | Linux | The renderer's textures in more forms (phase 7's slice 2): `stlegacy textures` on each release, its 3,307 `.dds` files all read as textures, the counts on [PLAN.md](PLAN.md#phases) the same as a survey of the headers alone; the assets step's records made again, then the whole game-files test, whose nine steps pass on each release. `common.unit.renderer3d` and the render check on Mesa's software Vulkan. Nothing in the game's folders changed |
| 27 December 2026 | English 1.0, 1.1, 1.2 | Linux | The patches: `stlegacy patch` on each, 7 and 15 files with the MD5s of the patched folders; `reluva-tool import -patch` from the 1.0 install with 1.1, 1.2 and both (about 8 seconds each) and from the DVD's image with the same (about a minute each), each byte for byte its release's folder but `DirectX/`, and 1.1 after 1.2 refused; Verify Game Files on each release, about ten seconds, and on a copy of 1.2 with files damaged and removed. The release table made, its 14,502 hashes checked against the setups'. The patches' and the release and import steps' records made, then the whole game-files test, whose nine steps pass on each release, the DVD's step and the patches' three. Nothing in the game's folders, the image or the patches changed |
| 26 December 2026 | English 1.0, 1.1, 1.2 | Linux | *Import Game...* from the DVD's image: `reluva-tool import` on the folder holding it, 14,489 files for 1.0 in 0.1 seconds, then with a destination, in 59 seconds; the copy's every path, size and MD5 the 1.0 install's but `DirectX/`'s, and found as English 1.0. The DVD step's records made, then it and the whole game-files test, whose nine steps pass on each release. The setup's database and cabinets read by the shared readers alone: 14,504 files' MD5s the database's own. Nothing in the game's folders or the image changed |
| 26 December 2026 | English 1.0, 1.1, 1.2 | Linux | The data viewer's pages: `stlegacy pages` on each release, every page opening every file of its kind, all shown but the 11 models, 2 sprites and 1 font; on 1.0, `stlegacy page` drawing models, chunks, textures, sprites, fonts, movies, maps and object definitions, looked at. The viewer step's records made, then the whole game-files test, whose nine steps pass on each release. The window and its sound (step 8) weren't tried. Nothing in the game's folders changed |
| 26 December 2026 | English 1.0, 1.1, 1.2 | Linux | The sprite tables', maps' and models' readers: `stlegacy spr`, `maps` and `models` on each release, every file of each kind read, none failing but the 11 models refused or cut short; the assets step's records made, then the whole game-files test, whose eight steps pass on each release. Nothing in the game's folders changed |
| 26 December 2026 | English 1.0, 1.1, 1.2 | Linux | The text-like data's readers: `stlegacy pak`, `odf`, `xml`, `headers`, `config` and `tables` on each release, every file of each kind read, none failing; the data step's records made, then the whole game-files test, whose seven steps pass on each release. Nothing in the game's folders changed |
| 26 December 2026 | English 1.0, 1.1, 1.2 | Linux | With `-host-clock-at` and `-draws`: the busiest skirmish, `pccestus.sol` with three hard AI, by the host's clock from its launch, twice on 1.0 and once on 1.1 and 1.2, to the Admiral's Log; its script on the instruction clock on each release, twice on 1.0, the same both times; the skirmish step's records made, then the whole game-files test, whose six steps pass on each release. Nothing in the game's folders changed |
| 26 December 2026 | English 1.0, 1.1, 1.2 | Linux | With `stlegacy run`, the full-screen device's window over the display and MSVCR71's `FILE` numbers: on 1.0 by the host's clock, the movies skipped three times alike, the campaign begun and STL12 played 100 seconds, and a skirmish launched and played 60; the run step's script on each release on the instruction clock, twice on 1.0, the same both times; step 6 on 1.0 against the build before, the same but for those two changes; the start and run steps' records made again, then the whole game-files test, whose five steps pass on each release. Nothing in the game's folders changed |
| 26 December 2026 | English 1.0, 1.1, 1.2 | Linux | With Direct3D 9's recording device and D3DX9's 12 that need a device: step 6 on each release, twice on 1.0, the same both times, and on 1.0 with `-own msvcr71.dll -own msvcp71.dll` and with `-limit 16000000000`; step 5's media-needs on 1.0's `Legacy.exe`; every effect of each release read by the effect reader; the start step's records made again, at the limit in the main menu, then the whole game-files test, whose four steps pass on each release. Nothing in the game's folders changed |
| 26 December 2026 | English 1.0, 1.1, 1.2 | Linux | With D3DX9's 11 that need no device and Bink stood in for: step 6, with and without `-own msvcr71.dll -own msvcp71.dll`, and with `-imports`, three times on 1.0; step 5's media-needs on 1.0's `Legacy.exe`; the start step's records made again, at the `exit(0)` after the message box, then the whole game-files test, whose four steps pass on each release. Every one of 1.0's 3,307 `.dds` files read and decoded (`reluva-tool dds`) and its 37 movies decoded (`reluva-tool idtech3 bink-decode`). Nothing in the game's folders changed |
| 26 December 2026 | English 1.0, 1.1, 1.2 | Linux | With the folder listing fixed and the 17 Windows and C runtime calls stood in for: steps 5 and 6, with and without `-own msvcr71.dll -own msvcp71.dll` and `-own msvcp71.dll`, with `-imports`, and with `-log` on 1.0; the start step's records made again, at `D3DXCheckVersion`, then the whole game-files test, whose four steps pass on each release. Nothing in the game's folders changed |
| 25 December 2026 | English 1.0, 1.1, 1.2 | Linux | With Reluva's MSVCP71: step 6, with and without `-own msvcr71.dll`, `-own msvcp71.dll` and both, and with `-imports`; step 5's media-needs on each release's `Legacy.exe` and `NetworkManager.dll`; the game-files test, whose four steps pass, the start step's records made at the listing's fault. The start with the folder listing fixed, in a build of its own. Nothing in the game's folders changed |
| 25 December 2026 | English 1.0, 1.1, 1.2 | Linux | Steps 5 to 7 again, for [running.md](systems/running.md): media-needs on each release's `Legacy.exe` and `NetworkManager.dll`, and on 1.0's whole install; the start, with `-imports`, `-own msvcp71.dll` and `-own msvcr71.dll -own msvcp71.dll` (with `-log` on 1.0); every mission pair, with `-trial` and with `ScriptInit` run to its end, and STL13 with `-calls all` and `-log`; on 1.0, every pair with `-log -trial -unload`. The counts on that page are from these runs. Nothing in the game's folders changed |
| 25 December 2026 | English 1.0, 1.1, 1.2 | Linux | Step 7 and the game-files test's missions step, on the 1.0 install and the folders of 1.1 and 1.2 (every pair, with and without the trial; STL13 call by call): nothing in them changed |
| 25 December 2026 | English 1.0, 1.1, 1.2 | Linux | Step 6 and the game-files test's start step, on the 1.0 install and the folders of 1.1 and 1.2: nothing in them changed |
| 25 December 2026 | English 1.0, 1.1, 1.2 | Linux | Steps 1 to 4 of [A playthrough by hand](#a-playthrough-by-hand), on a fresh install of the DVD, the DVD's files and image, and folders made of the install with each patch's files laid over it (1.1, 1.2, one with 1.2's `Legacy.exe` alone, one without the English marker: both an unknown release); the 1.0 install imported, 14,489 files and 3,326,444,911 bytes, the same sizes and a sample of 205 files' MD5s as the install; the game-files test on 1.0, 1.1 and 1.2, on a copy of the 1.0 install without `DirectX/`, as an import leaves it, and on the folder with 1.2's `Legacy.exe` alone, with records of its own. The launcher's windows (step 9) weren't tried |
