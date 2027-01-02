# Star Trek: Legacy: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **No disc is needed to play.** `Legacy.exe` 1.0 marks its CD-ROM
  drives at start-up and nothing reads the marks; no file of the game
  checks a disc. So an installed folder is added alone, without *Discs
  Needed*. Settled by the game running from a folder with no disc in the
  drive ([systems/game-files.md](systems/game-files.md#where-the-game-looks);
  [to record](research/to-record.md#3-starting-the-menu-and-the-movies)).
- **The missions load as the probe loads them.** The mission probe,
  `reluva-tool stlegacy mission`, loads a mission's script, calls its
  `ScriptExtendInterface` with the interface and version 0x54, loads its
  rules, then calls `ScriptInit`, in the order `Legacy.exe` 1.0's code
  does, and makes each of the interface's methods pop what the program's
  code pops. All 19 pairs run that way without a fault, but the program
  itself hasn't been seen loading one. Settled by the hosted program
  loading a mission (phase 4;
  [systems/running.md](systems/running.md#the-missions-interface)).
- **The movies play as Bink's stand-in plays them.** The program's movie
  thread waits on `BinkWait`, decodes with `BinkDoFrame`, ends a movie
  when the `BINK` structure's `FrameNum` (+0xc) equals `Frames` (+8), and
  copies each frame in its texture's format, by its code (0x45b410,
  0x45b850); the stand-in counts `FrameNum` from 1 to match. In the
  hosted start the five logo movies run one after another and the main
  menu follows, so the program takes each movie's end as it should; the
  frames haven't been seen, as nothing is drawn. Settled by the hosted
  program drawing its intros, against the original's recorded
  ([systems/running.md](systems/running.md#binks-10)).
- **D3DX9's matrices are D3DX's.** Reluva's 7 matrix functions and
  `D3DXVec3Project` give the forms Microsoft's documentation gives, in
  single precision; whether D3DX's last bits are the same isn't known,
  and nothing has been drawn with them. Settled by recording the original's
  cameras ([to record](research/to-record.md))
  ([d3dx9.md](../../common/x86/d3dx9.md)).

- **Every technique validates.** The program keeps the techniques
  `ID3DXEffect::ValidateTechnique` passes (0x568b9d) and reads no shader
  version itself; Reluva's effects aren't compiled, and pass every
  technique whose profiles are of shader model 3 or below, as the
  recording device's caps say, and say every parameter is used. D3DX on a
  real card compiles each pass, and would drop one that fails to
  compile or to fit the card. The viewer's drawing takes a card with
  `ps_2_b`; Reluva's table also holds what a `ps_2_0` card and one below
  it pick, by the profiles alone
  ([systems/effects.md](systems/effects.md#choosing-a-technique)). Settled by recording which technique the
  original picks for each effect at each Graphics Detail
  ([research/graphics.md](research/graphics.md#what-each-graphics-detail-picks);
  [to record](research/to-record.md#2-the-effects)).

- **Where the program finds the game's files.** The pak over the loose
  object definitions, and only for a name ending in `odf`; the loose
  files when `g_bUsePackFile` is 0 or `db.pak` is missing; the item
  cache's first folder winning for a name in two; the file system's scan,
  a folder's files before its folders'. All from `Legacy.exe` 1.0's code;
  in the game's own files the pak and the loose files give every object
  the same keys, so nothing there tells them apart. Settled by the
  original run with a loose ODF changed, with and without
  `g_bUsePackFile = 0` in `myconfig.cfg`
  ([systems/game-files.md](systems/game-files.md#where-the-program-finds-a-file);
  [formats/pak.md](formats/pak.md#behaviour)).
- **A setting's name not declared reads as −1.** IParser logs "Variable
  not declared" and gives −1 (0x625908), which `RTS_CFG.h` does twice.
  Settled by the original's value for that setting
  ([formats/c-headers.md](formats/c-headers.md#layout)).

- **The post-process chain** (0x564380 to 0x564939): the order of the
  screen's copy, the glows and the bloom, the targets each pass reads and
  writes, its viewports and shares, and the settings' defaults; and the
  passes and lights each draw is given (0x567b30, 0x567bc0, 0x567d40).
  Read from the code, not seen on a frame. Settled by the original's
  frames, recorded ([systems/effects.md](systems/effects.md#the-post-process-chain)).
- **`3DSceneTexture` is filled only by the save-the-scene command**
  (0x5658a0, its flag set at 0x562cfa), though the bright pass reads it
  each frame; Reluva copies the scene each frame instead. Settled by the
  original's bloom, recorded, or by finding another writer of it
  ([systems/effects.md](systems/effects.md#the-post-process-chain)).

- **A timer's value going 1, 2, 0** once it runs out (0x41b3b0), so that
  a condition that reads it sees 2 in the pass it ran out in
  ([systems/native-game.md](systems/native-game.md#the-pass)). The
  trace compares the interface's calls, not the missions' own
  variables; settled by tracing a timer's value too.
- **Slice 2's answers read but not traced**: `+0x0c8` (an owner's team,
  when there is one, 0x487740), `+0x14c`, `+0x150`, `+0x350` and
  `+0x3f4` aren't called in the first 120 seconds of STL12's hosted
  run, so are as their methods read
  ([systems/native-game.md](systems/native-game.md#answered-so-far)).
  Settled by a trace that reaches them.
- **The flight's stand-ins** (slices 3b and 3c): a planet's sphere is
  1.5 times its `radius`, as all of STL12's are; the
  AI goes round no craft, starbase or moving planet; a stopped warp
  gives no order (0x4a7d32 not followed); the warp system is always
  ready (0x6344e0), no player's craft jumps at once (+0x24c), and the
  inhibit's third list (0x7872ac) is left out, being empty in STL12.
  What the trace holds them to is the shuttle's place within 0.5 at the
  passes compared, which they keep through pass 400
  ([systems/native-game.md](systems/native-game.md#flight)). Settled by
  a trace that reaches each.
- **The player's keys** (slice 3c) are Reluva's own: the flight's
  channels held as input.map binds them, the ship steered a quarter turn
  off its forward and its throttle a quarter a press. The program's keys
  become its interface's events (0x544ef0, 0x547d70), whose effect on
  the craft isn't traced
  ([systems/native-game.md](systems/native-game.md#the-players-keys)).
  Settled with the HUD (phase 8's slice 9), by a hosted trace with keys
  pressed.
- **Slice 4's answers read but not traced**: `+0x358`, `+0x0cc`,
  `+0x38c`, `+0x388`, `+0x3cc` and `+0x658` aren't called in STL12's
  opening, so are as their methods read (the trace's run now reaches
  the ambush's `+0x358` and `+0x658`, but the native mission doesn't); a spawned object's label when
  its definition has none (its name's first 8 letters, lower case with
  ".odf", and a count from 0) is a guess at 0x4c7d71's name and
  [0x78e6cc]'s start; `+0x344` finding the newer of two objects with a
  label follows the object list's order, which was seen in the
  deletions, not in a label given twice
  ([systems/native-game.md](systems/native-game.md#spawning)). Settled
  by a native run that reaches STL12's ambush, or a mission that
  spawns in its opening.
- **The key map's errors**: a block with a bad line or more than 8 is
  left out and the reading goes on after its `}`, where the program
  reads on from the line after the bad one, or stops for an axis
  ([formats/key-map.md](formats/key-map.md#layout)); the game's files
  have none.
- **What a cinematic does besides the camera** (`+0x4dc`, `+0x52c`):
  the teams' +0x12a, the crafts' 0x4ae040, [0x7a413c]+5 that the crafts'
  code and the interface's read, the interface's chosen objects kept and
  given back; read, not followed natively. Settled by tracing what reads
  them ([systems/camera.md](systems/camera.md#a-cinematic)).
- **The director's following track** (mode 4, 0x61ff4c) and its other
  slots (`+0x4e0`, `+0x4e8` to `+0x4f0`, `+0x4f8` to `+0x500`, `+0x508`
  and on): read in part, none called by STL12 ([systems/camera.md](systems/camera.md#the-director)).
- **Placing puts the node at the point** (`+0x3a0`, `+0x3a4`), not the
  model's centre: the only placing seen in the hosted run is of a model
  whose centre is 0, so it doesn't tell the two apart.
- **`+0x44c` sets a team's value**: what reads the values
  ([0x766ca4+team*4]+0x3c) isn't traced.
- **The game's clock** (`+0x094`, [0x7d2830]) is the cycles' seconds
  since the mission started: 0x62fc90 resets it, from where isn't
  traced, and STL12 doesn't ask for it in two minutes.

- **What a craft's +0x43c spares.** A craft with it set takes no hull
  damage (0x4a4ee0) and isn't counted in its team's strength (0x4036c0);
  the native game counts every craft and spares none, as nothing set it
  in STL12's ambush. Settled by tracing what sets it
  ([systems/combat.md](systems/combat.md#open-questions)).
- **What the crafts read of `+0x3dc`'s flag.** [0x72fea8], set by
  `+0x3dc` and 1 in the program's data, is read by the crafts' code at
  0x4a3930 and 0x4a7820; the native game keeps it and nothing reads it.
  Settled by tracing those two
  ([systems/native-game.md](systems/native-game.md#answered-so-far)).
- **What `+0x618`'s byte is.** A live craft's +0x396, 0 throughout
  STL12's ambush, answered 0. Settled by tracing what writes it
  ([systems/combat.md](systems/combat.md#the-slots)).

## Seen running, not traced in the code

- **A logo movie's Esc is missed in its first frames.** An Esc sent
  two frames into a movie was sometimes missed, one sent ten frames in
  never; where the movie begins to read the keyboard isn't traced.
  Settled by tracing the movie thread's input
  ([systems/running.md](systems/running.md#running-it-by-a-script)).
- **The skirmish's map list is in another order by the host's clock.**
  The same clicks of its arrow gave different maps from run to run, and
  the same map each time on the instruction clock; what orders it isn't
  traced. Settled by the code that fills the list traced from where it
  reads the maps.
- **No skirmish of more than four fleets.** The skirmish's game types
  list maps of 4 players only, from the maps' own counts and the code
  that offers 2 up to them; whether some other setting allows more
  wasn't looked for. Settled by the original's skirmish screen seen.

- **The pointer turns the camera 0.2532° a display pixel** (December
  2026): measured from the view matrix (0x547070) in STL12's hosted run
  after moves of 35 to 339 of the 1024×768 display's pixels, the same
  across and up, starting level along +z; the program's own scale
  ([0x742850], [0x742854], set at run time, at 0x4de919) isn't read.
  The game camera's own turn is 0.008 times the options' sensitivity
  (0.49) and 0.0005 radians a pixel (0x52ad10), the same 0.2532°, so
  that is likely where it comes from. Settled by a probe of those two
  at 0x4de919.
- **A tutorial dialog's pause has no way out by Enter or a click**
  (December 2026): with the tutorial on, STL12's first dialog
  (`+0x600` then `+0x674`) pauses the game (`MODE_PAUSE`, 0x5490b0,
  which stops the whole cycle), and neither Enter nor clicks at nine
  heights in its box, nor at the box's continue button's place by its
  XML, let the passes go on. The hosted runs turn the tutorial off.
  Settled by the dialog's buttons found in the program's draws, or the
  pause's own release traced.

- **The game camera's shaking** (January 2027): between the
  cinematics the game camera's eye and aim are the program's rule, run
  on the hosted program's own inputs (its mode, frames, angles, object
  and the ship's matrix), but in bursts of a few passes through the
  ambush, some after hits on the player's ship and some not, where the
  program's eye is up to 6.5 from the rule's and its aim 0.06
  (STL12_MISSES). The shaking (0x52a4c0, the HUD's MODE_CAMERA_SHAKE,
  0x52a7f0, its amplitudes drawn by 0x529fc0 from the generator at
  0x7d270c, not the AI's) is read, not followed: which events start it,
  their settings, and the generator's state aren't traced. Settled by
  tracing 0x52a7f0's calls and that generator.
- **The game camera's other figures** (January 2027): the options'
  mouse sensitivity is 0.49 in the hosted runs ([0x7a3c00]+0x48), where
  it is set isn't traced; the context menu's camera turns to its object
  two passes after the native menu opens (3,369 against 3,367 on 1.0),
  why isn't traced; a frame the program runs twice in one (0x52cf50 and
  0x52cfa0) takes the pointer's move once or twice, unseen; the
  pivot's own smoothing is taken to be out of reach in the free mode
  and at an object (**inferred**, from the setter and the frame's
  flags); `rotationSmoothing` is read and unused by these modes
  (**inferred**). Settled by probing the options' reader and
  ContextMode's activation
  ([systems/camera.md](systems/camera.md#the-chase-camera)).
- **No letterbox** (January 2027): the draws of two frames of STL12's
  opening on 1.0 have no bars across the screen's top or bottom; other
  missions' cinematics aren't looked at
  ([systems/camera.md](systems/camera.md#no-letterbox)).
- **The fade by frames** (January 2027): the fade's change each frame
  is the frame's seconds over its own, as the host draws them, so where
  it is at a pass depends on the host; STL12 waits on none
  ([systems/camera.md](systems/camera.md#the-fade)).
- **The crafts' flight in STL12's ambush** (January 2027): on 1.0 each
  craft flies within 0.5 of the program's from the ambush's start to
  the Enterprise's attack; at 4,151 the Enterprise's speed falls where
  the program's doesn't, by its curve's pitch bend near nothing, whose
  sign the program's floats decide (0x4beef0, 0x4bee30: the curve made
  in the world's floats, which followed alone gives the Enterprise's
  first turn to the bit at 1,755 to 1,756 but leaves the crafts further
  from the program's later, the rest of the step's floats not
  followed). On 1.1 and 1.2 the Enterprise's velocity is 5e-5 of a
  radian off its heading at warp, so it is apart before the ambush (at
  3,223 and 3,457). Settled by the control's step worked in the
  program's floats throughout (0x4bf920, 0x4c0159, 0x4c0275) and
  compared pass for pass (`compare flight`)
  ([systems/native-game.md](systems/native-game.md#flight)).
- **The flyby's pause** (January 2027): on 1.0 the program's flyby
  ambusher hardly fires from 4,600 to 5,400 (5 hits), the native's does
  (93); 0x445240 was traced only to 4,420. Settled by tracing 0x445240
  and 0x443850 there ([systems/ai.md](systems/ai.md#stl12s-ambush)).
- **The AI's torpedoes** (January 2027): the program's choice between
  its phasers and its torpedoes (0x4a6a40 past 0x4a6ad4) weighs their
  stock, a chance of a hit (0x492a10) and the target's shields; the
  native AI fires its torpedoes whenever they can. Settled by reading
  0x492a10 and 0x48f940 ([systems/combat.md](systems/combat.md#firing)).
- **When the AI may fire** (January 2027): 0x445240's byte, which lets
  the attack fire, is cleared by the target's +0x13c mask for the
  attacker's team and three paths not followed; the native AI fires
  every pass it attacks. Traced 1 every pass of 4,140 to 4,420 on 1.0
  for the three ambushers and the Enterprise. Settled by following
  0x445240's paths ([systems/ai.md](systems/ai.md#the-order-to-attack)).
- **The torpedoes' energy** (January 2027): each torpedo fired spends
  the weapons system's `energyPerPhoton` (+0x64, by +0x9d and +0x9e in
  0x4939a0); natively the torpedoes, Reluva's, spend none. Two of the
  program's beams on 1.0 (6,134 and 7,046) are held 9 passes where the
  others are 14 to 21, which it may explain. Settled by tracing the
  launchers' shots there ([systems/combat.md](systems/combat.md#firing)).
- **A bank holding a beam** (January 2027): natively a bank fires no
  second beam while it holds one; the program's presses came after its
  beams were let go, so what it does isn't traced. Nor is the fire key's
  CeasePrimary, as it comes up, nor a shot blocked (vfunc +0x54), which
  the native game never is ([systems/combat.md](systems/combat.md#firing)).

## Inferred

- **A pulse's whole damage** (January 2027): a pulse hits natively for
  its weapon's `weaponDamage`, weighed by the level, as all 997 of the
  ambushers' on 1.0 do in the hosted trace; 0x5e2c70, which weighs it by
  the distance over its reach, isn't found on their way. Tracing who
  calls the `PulsePhaser`'s vfunc +0xa4 would settle it.
- **A pulse meeting its target** (January 2027): natively a pulse hits
  if its way in a pass comes within its target's sphere, flying straight
  at where the target was. The program leads its target (0x635a00) and
  meets it by 0x5d76f0, neither read; with its shots at the program's
  passes, a native pulse meets the Enterprise at the program's pass or
  one later (a pair shot at 4,028 on 1.0 hits at 4,038 and 4,039 in the
  program, both at 4,039 natively), and shot from its hardpoints it is
  no nearer.
- **A craft without a model's hardpoints** (January 2027): natively its
  weapons reach within half their `fireArc` of its forward, from its
  centre; every craft of STL12 has its model, and its weapons reach
  from their hardpoints as the program's do.
- **The circle's manoeuvre number** (December 2026): the attack's draw
  under the circle's chance gives a manoeuvre by a path in 0x4429c0 not
  followed; the native game flies it, and the chase (8), as a flyby.
  No craft in STL12 draws either with the program's states.
- **`+0x288`'s answer** (December 2026): a pointer to the AI's process,
  which STL12 keeps but doesn't read; natively a room of the
  interface's own. Its flag (the process's +0x28) at 2 has 0x444290
  end by giving way to the order to wait (0x4443ed); what else reads
  it, and when 0x444290 runs, isn't followed.

- **The commands' details Reluva fills in** (December 2026): the
  crosshair's eye 1.3 of the ship's sphere behind it before the game
  camera has one (after, the game camera's), the background's objects
  left out of the pick, the context menu's rules each `Include` matched
  and no `Exclude`, a `Range` middle to middle. Settled by tracing the
  filter (0x546240) and the rules' reader.
- **What gives the player the flight interface back** (December 2026):
  the flight interface first runs, and chooses the player's ship, in
  the pass of the opening's last calls (2,465 on 1.0), and the native
  game takes `+0x52c` for it, the call that sends the interface a
  command (`ToggleStratMapOff`). Settled by a probe of the modes' list
  (0x4f9320) across that pass's calls.
- **How the type 2 order flies** (December 2026): the order the
  flight interface gives the player's ship as it chooses it (0x4dc4e0)
  is taken as a stop, and natively clears its order; the ship, put
  still by `+0x3a4`, stays still until F's order in the program too.
  Settled by tracing the AI's handling of type 2.
- **Which of two holds stops the passes under the objectives**
  (December 2026): the objectives' mode pauses the game as it opens
  (`MODE_PAUSE`) and the objectives' display sets [0x765c9c] while
  shown (0x5253b0); its Close brings the passes back, but which of the
  two held them wasn't told apart. Settled by a probe of both across
  the Close.

- **The chunk database's normal maps take tangents worked out.** No mesh
  of the chunk files stores a tangent frame (their flags are 0x10 or
  0x11), yet 11,090 of their 29,370 face groups name a material with a
  normal map, which the effects need tangents for; Reluva works them out
  by the usual derivation (`gfx::computeTangents`,
  [renderer3d-plan.md](../../renderer3d-plan.md#phases)). How the program
  gives them theirs isn't traced: it computes them for models before 1.97
  (0x593c50), and may do the same for chunks, or draw them without. Settled
  by tracing the chunk loader (0x558ea0) to where it makes its vertex
  buffers, or by the game's terrain recorded
  ([to record](research/to-record.md)).
- **A patched install is 1.0's with the patch's files over it.** The
  1.1 and 1.2 releases are recognised, and the game-files test's 1.1 and
  1.2 records were made, on folders built that way, from the patches'
  setup databases (their File, Component and Directory tables), not on an
  install a patch made. 1.2 adds `STLegacy_1.2_Notes.txt` beside the
  program, so it's offered under *Manual and Documents* there. The
  patches' tables remove, move and copy nothing, and Reluva's patched
  imports, and the table *Verify Game Files* checks by, are made to match
  these folders. Settled by an install patched on Windows: its files'
  signatures, its file count (14,529 for 1.1, 14,530 for 1.2)
  ([systems/game-files.md](systems/game-files.md#telling-releases-apart);
  [to record](research/to-record.md#1-the-machine-and-the-release)).
- **Verify Game Files holds for an install that's been played.** The
  table has each file as the setups install it; the game may write over
  one of its own files as it runs, `config.cfg` or `Input.map` (its keys)
  say, which would then be called damaged. Nothing in the program was
  traced writing to the game's folder, but it never ran. Settled by an
  install that has been played, verified
  ([systems/game-files.md](systems/game-files.md#checking-it)).
- **The game never reads `DirectX/`.** Neither `Legacy.exe` nor
  `NetworkManager.dll` names the folder or its setup, so an import leaves
  it out; a path the program builds as it runs can't be ruled out that
  way. Settled by the game running from an import
  ([systems/game-files.md](systems/game-files.md#importing-it)).
- **The DVD's import is the install, wherever it's imported from.** It
  was compared with the install from the DVD's image; a drive and a
  folder of its files are read by the same code, but weren't tried with
  the real DVD. The setup writes nothing into the install's folder but
  the files: the install seen is the database's File table exactly, but
  it was never run, so what the game itself writes there is unknown
  ([systems/game-files.md](systems/game-files.md#importing-it)).

- **Reluva's MSVCP71 is laid out as the game needs.** Each size and field
  the game's code touches was measured from it, and its start runs on the
  DLL as far as on the game's own `msvcp71.dll`, opening the same files;
  but `istringstream`'s and `ostringstream`'s sizes, and the parts of
  each class the game doesn't touch, are Reluva's
  ([msvcp71.md](../../common/x86/msvcp71.md#the-layouts)). Settled by the
  hosted program playing on it, or by the game's code that builds those
  streams.

- **The Windows calls answer as the program needs.**
  Where Windows would run something, show a box or change the desktop
  (`ShellExecuteA`, `system`, the file boxes, `SetSystemCursor`), the
  stand-ins do none of it and answer as Microsoft documents a failure, a
  cancel or a success; the program's code ignores each answer or carries
  on without it, by its code at each call
  ([systems/running.md](systems/running.md#what-the-program-calls)). Of
  them only `SetSystemCursor` has been called so far. Settled by the
  hosted program reaching the others: its web page, the map editor's
  boxes, a crash's report.

- **`MadDocSoftware.bik` is checked for its length.** The program calls
  `exit(0)` if it has fewer than 1,200 frames (0x45bdde), which reads as
  a check that the file wasn't replaced; the release's has 1,235, so it
  doesn't matter for play. Settled by the game's movies played
  ([systems/running.md](systems/running.md#binks-10)).

- **A region placed at `max` is measured from the far edge to its own
  top or left.** The skirmish's Launch button, `y="25"` from the bottom,
  took a click 45 units above the bottom of its row, and not one where
  its bottom edge would be 25 above it. Only that one placement was
  tried. Settled by the interface's layout code traced, or the screen
  seen ([systems/running.md](systems/running.md#running-it-by-a-script)).
- **A skirmish launched as its setup screen opens has the player's fleet
  alone.** Only six Federation ships' models were loaded, and the
  player list's slots start empty; with three hard AI set, 13 ships'
  models, Federation and Klingon, were loaded. Settled by a frame drawn,
  or the slots read from the program's memory.
- **A slot's label is drawn two primitives a letter.** Its count fell
  from 20 to 16 when hard AI was picked, which is how the picks were
  seen to take. Settled by the text's vertices read, or a frame drawn
  ([systems/running.md](systems/running.md#running-it-by-a-script)).
- **What a skirmish's frames go on.** The draws rise as ships break up,
  by the debris models loaded at those times, and the frame rate is
  least there. Settled by the draws traced to the objects they're of.
- **Direct3D moves a full-screen device's window over the display.**
  Microsoft documents `D3DCREATE_NOWINDOWCHANGES` as keeping it from
  changing the focus window, so without the flag it does; the program
  doesn't give it, and its mouse needs the window that size
  ([direct3d9.md](../../common/x86/direct3d9.md#idirect3d9-the-adapter)).
  Settled by the original seen running full screen.

- **Which files are which classes', and which are read.** The sound
  database's tables are paired with the classes by their names and
  columns; `misc/aipdef.h` taken as read by nothing; the IParser files'
  includes found in the including file's folder (from its `%s%s`)
  ([formats/database.md](formats/database.md#overview);
  [formats/c-headers.md](formats/c-headers.md#layout)).
- **The order Windows lists a folder in** is taken as NTFS's, by name
  without case, for the file system's scan, which decides which of two
  files of a name `db.pak`, `config.cfg` and the like are
  ([systems/game-files.md](systems/game-files.md#where-the-program-finds-a-file)).
- **The game's XML is Windows-1252 where it doesn't say.** Only one file
  has bytes above 127, and it says so; settled by the program's XML
  reader, not traced ([formats/xml.md](formats/xml.md#layout)).
- **Values read as the C library reads them.** ODF reals and integers
  are read as Visual C++ 7.1's `atof`, `atoi` and `sscanf` are taken to:
  their rounding and overflow not compared with the original's
  ([formats/odf.md](formats/odf.md#values)).
- **The order the sprite tables load in.** `sprites.spr` and
  `gui_global.spr` are taken to load first, then the interface's and
  the fonts' tables, so a name used before it's defined, and which of a
  name defined twice wins, may differ in the game. Settled by tracing
  when each load runs ([formats/spr.md](formats/spr.md#sources-and-checks)).
- **Where a map's objects and mission start.** The objects' class parts
  aren't read: each next object is found by the shape of its first
  eight records, and the mission by its four; the load bar's pairs are
  read by their records' types alone (the six numbers and the flag
  before the background are the world's extent and its rescaling flag,
  [systems/scene.md](systems/scene.md#placing-the-objects)). Every map fits, with as many objects as
  it says; settled by the classes' readers
  ([formats/sol.md](formats/sol.md#objects)).
- **Chunk sets are named for a model's node.** 253 of the 297 chunk
  material files are named `<model>_<node>` for a model's node; where
  the program builds the name isn't traced
  ([formats/m3d.md](formats/m3d.md#overview)).
- **A model's nodes are placed as the viewer places them.** A node's
  transform taken as its axis rows then its position, a mesh's vertices
  in its node's space, and Direct3D's y-up left-handed axes: the ships
  come out whole and their names read the right way round. Settled by
  the program's drawing of a node
  ([systems/viewer.md](systems/viewer.md#models)).
- **Which material file a chunk geometry file takes.** The name less
  the fewest digits at its end that names a file: every one of the 598
  finds one, but how the program numbers them isn't traced past 0x558f44
  ([systems/viewer.md](systems/viewer.md#models)).
- **What a model's untraced numbers mean.** The lighting materials'
  model and flags, the mesh's last byte, the chunk geometry's header and
  per-chunk number, the chunk material files' last number, and the
  index past its own material file's in 75 chunk groups, are read as
  their bytes and not used ([formats/m3d.md](formats/m3d.md#layout)).
- **The textures are sampled as Direct3D 9 samples them.** DXT1, DXT3
  and DXT5 go to the GPU as they're stored, and a GPU mixes their
  colours in its own way: within 1 of Microsoft's rules on Mesa's
  software Vulkan, perhaps a little further on a card. A cube's faces
  are laid out as Vulkan's face selection lays them (Metal's taken as
  the same), which is taken to be Direct3D's from its documentation's
  pictures of the faces. Neither is checked against a card running the
  game. Settled by the original's frames, recorded, against Reluva's
  (phase 7; [renderer3d-plan.md](../../renderer3d-plan.md#phases)).

- **Each technique's states over the game's.** A pass that sets no
  blending, depth or culling is taken to keep blending off, depth tested
  and written and back faces culled (`GameStates`). The manager's table
  (0x566de0) starts otherwise, blending on with `ONE, ZERO`, depth by
  `ALWAYS` and no culling, and the game sets each draw's through
  0x566ca0 (0x5696b0, 0x569710, 0x569cc0); what those callers set for
  each kind of draw isn't all read. Settled by reading them through, or
  by frames recorded
  ([systems/effects.md](systems/effects.md#the-states-from-draw-to-draw)).
- **A mesh's cull byte** picks no culling (0), Direct3D's CCW (1) or CW
  (2), turned round where its node's place mirrors it (0x569cc0 to
  0x569d10); the viewer draws by it and the model's faces show as the
  software view's do.
- **The fixed function's global ambient is none:** nothing sets
  Direct3D's render state 0x8b. `FixedDiffuse`'s six effects depend on
  it ([systems/effects.md](systems/effects.md#lights-and-passes)).
- **The effects read as `_WIN32` defined:** their PC branches; the
  program's own macros given to D3DX, if any, aren't traced.
- **The shadow map's screen size** is the object's radius times half
  the screen's height over its distance times the tangent of half the
  field of view, read in part from 0x581193 to 0x5811eb
  ([systems/effects.md](systems/effects.md#the-shadow-map)).
- **The shadow pass's flag** (+0x24 of the first light) is set on the
  scene's shadow light (0x56a4f0); the Models page sets it on its key
  light where it drew a map.
- **The object's slot 0x78 sets its matrix** from the map's transform
  (0x4c7d59): what the slot does isn't read; every map's `pos` is the
  transform's translation ([systems/scene.md](systems/scene.md#placing-the-objects)).
- **The world's extent remaps x and z** from an old extent into a new
  one when its flag is set (0x4823f0, 0x482a60); no map in the install
  sets it ([systems/scene.md](systems/scene.md#placing-the-objects)).
- **A map's light colours are its lights' colours:** GameObject's save
  writes them (0x489682); what reads them into the light isn't traced
  ([systems/scene.md](systems/scene.md#the-scenes-lights)).
- **The shadows' four side planes** bound the box the light's map sees
  (0x5803d0, read in part)
  ([systems/scene.md](systems/scene.md#the-shadows-casters-and-receivers)).
- **A plain pass's light** (one before a technique's base pass, as
  cloaking's z and distortion passes) is taken to be the first light's.
- **`BinkConversion`'s base pass** is drawn only with a light, as
  0x567d40 counts a base pass; where the movies go through it isn't
  traced.
- **Chunks' effects** are picked by their materials' textures and named
  effects as a model's groups' are (0x592e60), not traced for chunks.

- **A planet's turning from its definition** (December 2026): the
  program draws it from `rotationSpeed` within 0.3 either way (0x4b8c90),
  but STL12's `planet_nothing` turns at 0.04925 for 0.015, so a scale is
  missing; the native game uses the definition's as read. Settled by
  tracing where def+0x4f0 is set (from 0x4c462b).
- **The collision mode near planets** (December 2026): the check that holds
  a craft's warp near a planet (0x4a80c0) is taken in three
  dimensions, as 0x4a811d has it when the mode at
  [[[0x7a413c]+0x50]+0x10]+0x110 is 2; the mode isn't read, but the
  program's checks in STL12 stop where the distance with the height
  says and not where the level one would. Settled by reading the mode
  in a hosted run.
- **`RTS_CFG.h`'s figures** (December 2026): the program's orbit angle,
  force, map edge and a planet's chance of turning backwards are taken
  as the header's `ANCHOR_PURSUIT_POINT_ANGLE`, `ANCHOR_PURSUIT_FORCE`,
  `MAP_EDGE_BUFFER` and `cfgPLANET_REVERSE_ROT_CHANCE`, as the hosted
  run's values at 0x736c0c and 0x73a950 are the file's and not the
  data's; which call stores them isn't traced. Settled by a watch on
  the four addresses through the program's start.

## Guessed

- **IParser's arithmetic.** An integer divided by an integer is taken
  as C's, an integer; how IParser does it isn't traced, and only
  `RTS_CFG.h`'s values depend on it. Settled by its table's values on the
  original, or by tracing 0x6268c0 and what it calls
  ([formats/c-headers.md](formats/c-headers.md#behaviour)).
- **`config.cfg`'s strings and mixed numbers.** A string is taken between
  double quotes; a number of the other kind than its variable isn't
  read differently. The game's file sets no string. Settled by tracing
  0x6698d0 ([formats/config-cfg.md](formats/config-cfg.md#layout)).

- **The card Direct3D 9 answers as.** The recording device's caps,
  formats, modes and identifier are a card of 2006 with shader model 3,
  chosen, not measured; the program's own code reads only dynamic
  textures and anisotropy of them, but its device acceptance callback
  (called at 0x66d1ec) hasn't been traced, and a lesser card might be
  refused or given other techniques. Settled by tracing the callback,
  and by the original run on cards of the time
  ([direct3d9.md](../../common/x86/direct3d9.md);
  [systems/running.md](systems/running.md#direct3d-9)).

- **D3DX9's own textures.** Reluva's box filter, nearest resize, DXT
  encoder and the cube fill's texel size are its own, not D3DX's; the
  program makes and saves its four procedural textures only when
  `Textures\DDS\Procedural\` lacks them (0x6da038), and the release
  has them, so the start fills none. Settled by a start without those
  files compared with the original's output
  ([d3dx9.md](../../common/x86/d3dx9.md#textures)).

- **`g_TexelSize`'s starting value.** Seven effects start
  `g_TexelSize : Mad3D_ShadowMapTexelSize` as `1/512`, an expression the
  effect reader leaves 0; the program is taken to set it by its semantic
  before a shadow pass. Settled by tracing where the semantic is set
  ([research/graphics.md](research/graphics.md#read-by-reluvas-effect-reader)).

- **How the shared readers read what the DVD doesn't have.** A
  Windows Installer stream name's packable character before one that
  isn't, a cabinet set cut between two blocks with no file over the cut,
  and the offsets of a continued folder's other files, are read as
  [msi.md](../../common/msi.md#the-format) and
  [cabinet.md](../../common/cabinet.md#limits) say; the DVD has none of
  them. Settled by a setup that does.

- **Bink's surface types beyond 3, 5 and 13.** The stand-in numbers
  BINKSURFACE24 to 565, YUY2 and UYVY as RAD's API is described; only
  3, 5 and 13 have been seen working on a binkw32.dll (Murder on the
  Orient Express's), and the program only ever asks for its texture's,
  A8R8G8B8 (5) first. A format the stand-in doesn't know copies nothing.
  Settled by the hosted program on a card without A8R8G8B8 textures, or
  by the original's frames recorded
  ([bink.md](../../common/x86/bink.md)).

- **`EnumFontsA` lists only `System`.** The map editor asks for
  `bkant` and scales that font's height (0x5f8cae, its callback
  0x5f8a80); Reluva draws every face in one font, which it lists as
  `System`, so the editor keeps its window's font. Whether Windows has a
  face of that name isn't known. Settled by the map editor running on
  Windows ([systems/running.md](systems/running.md#what-the-program-calls)).

- **A font's character advances by its width.** The viewer's sample
  line is drawn so; the program's text drawer isn't traced. Settled by
  it ([systems/viewer.md](systems/viewer.md#fonts)).

- **Other editions keep the same file names,** so the German edition and
  Direct2Drive's download are found as an unknown release. Settled by
  either's files ([systems/game-files.md](systems/game-files.md#editions-not-seen)).

- **The glow pass's colour.** `Glow`'s technique multiplies the glow
  texture by the material's ambient; what the program sets that to in
  the glow pass isn't traced, and the viewer draws the glow texture
  whole. Settled by tracing the glow list's draws (0x564380 on), or by
  frames recorded ([systems/effects.md](systems/effects.md#open-questions)).
- **A face group's `alpha` and `additive` effects** are drawn by the
  group's effect with the game's blending set to `SrcAlpha, InvSrcAlpha`
  (and the texture's alpha) or `One, One`, in the viewer; how the
  program draws them isn't traced.
- **A map's scene on the Maps page.** Stand-ins for what isn't traced
  ([systems/scene.md](systems/scene.md#not-as-the-game-does-it)): the
  shadow light the brightest directed light, else point light (the
  program's is `[[[0x79fe08]+0xec]+0x14]+0x88`); `pointLightColor`'s
  integers over 255; every object with a model casting and receiving,
  none flagged (the program's tests, 0x580230 and 0x5801c0, read the
  objects' classes); each model at its first level of detail; the
  ambient's scale 1. Settled by tracing those, or by frames of the
  maps recorded ([to record](research/to-record.md)).

- **The camera's ship is the first craft of team 1**, in the native
  game: how the program picks the player's ship isn't traced.
- **A removed object that isn't a craft stays counted** (`+0x0f0`,
  `+0x108`): its removal (0x486450) sets only +0x2b, which the count
  (0x40d990) doesn't read; when it leaves the object list the count
  walks isn't traced. STL12 removes none in the trace's two minutes.
- **The options' Tutorial is on** (`+0x660`), as it was in the hosted
  run of a fresh install: its default (0x60aac2) isn't traced.
- **The tried warps and the band selected are 0** by the first pass, as
  the hosted trace has them; the moons and strengths are set by
  0x4031c0, but what sets those isn't traced.
- **Six models' boxes**: f_ent_starbase, f_daedalus, f_civilian,
  f_yorktown, f_ent_shipyard_small and f_minuteman give centres up to a
  unit from the program's, as if its box (0x57bb5e) were of another set
  of points than every node's; the other 14 craft and starbase models
  of STL12 give its scale exactly.
- **1.1 and 1.2 leave the planets out of the teams' lists**: their
  0x481140 (1.1) skips a craft whose class's +0x18 says so, and the
  hosted runs' `+0x1d8` has no planet; which classes answer so is read
  from the runs, not the vtables.
- **An object found by label is the first in the map's order**: the
  program's walk of its object list ([[0x787084]+4], 0x48bb10) takes the
  first, in an order not traced. No label is given twice in STL12.
- **An id the map gives twice** is kept by the first object; the second
  is made without one. None does in STL12; what the id table does
  (0x4859c0) isn't traced.

## Settled

- **The camera shot's flag, and `yayapath`** (January 2027): `+0x524(1)`
  has the director go along the eye's path at its first leg's pace
  (0x621ba0, 0x620460), so `yayapath`'s four unequal legs are done at a
  sum of 2.62, not 3, on 1.0: the probe's eye reached the path's end at
  progress 3.0012 as `isCineractiveDone` was set at pass 2373. The eye
  goes along a Hermite curve (0x61f480), within 0.014 of the probe's
  through the opening ([systems/camera.md](systems/camera.md#along-a-path)).

- **The world's order** (January 2027): every AI process steps, the
  oldest first, before any craft flies (0x404de0), then each craft, the
  newest first (0x48d4b0, 0x4ac1e0), its repair and every weapon's step
  after; probed on 1.0 at STL12's 3,781, 3,782, 4,209 and 4,210. With
  it, and the flyby steered straight for its goal (0x4401be), the flyby
  ambusher keeps within 0.5 of the program's to 4,152, where it was apart
  from 3,807 ([systems/native-game.md](systems/native-game.md#the-game-cycle)).
- **When an attack chooses its weapons** (January 2027): in its step
  before its manoeuvre's flight (0x443850 before 0x445890), so its
  weapons' draw comes before a flyby's side's, as at STL12's 3,781 on
  1.0 (probed, 0x4a6a96).
- **A pulse cannon's wait** (January 2027): run down by the weapon's
  seconds, the pass's quickened by the craft's power to its weapons
  times `weaponRateBoost` (0x634f30); with the draws given the
  ambushers' shots on 1.0 are at the program's passes, every one from
  4,024 to 4,103 ([systems/combat.md](systems/combat.md#firing)).

- **Where the weapons' level weighs the hits** (January 2027): as each
  shot is made (0x5d78f0, Ordnance), its damage by its craft's weapons
  system's level over 2000 as `cfg_weaponDamageWeight` weighs it, beams
  and pulses and torpedoes alike; read on 1.0, which the ambushers'
  traced 1.1 and 16.5 agree with.
- **How often a beam hits** (January 2027): a beam is held while the
  weapons system's energy lasts, hitting each pass from the one it is
  made for 0.4 of its damage on a craft, the player's key firing it once
  a press, and a weapon reaching only from its hardpoints within their
  arcs; read on 1.0, traced through passes 4,140 to 4,420 of STL12's
  ambush: the Enterprise's first beam natively is the program's, pass
  for pass and hit for hit, on all three releases
  ([systems/combat.md](systems/combat.md#firing)).
- **How the AI fires** (January 2027): its attack asks its craft
  (0x443850, vfunc +0x13c) to choose its weapons on a drawn time
  (0x4a6a40), the phasers' beams and pulses fired by 0x493e60 and the
  pulses fired on by the weapons system's step, a pulse cannon reaching
  its target within its reach and both radii, not its range, and shooting
  when its drawn wait is done; read on 1.0, traced through passes 4,300
  to 4,700 of STL12's ambush, the draws on all three releases
  ([systems/combat.md](systems/combat.md#firing)).

- **Where in a frame a hosted run's input lands** (December 2026): the
  trace now records where the program takes each input (a message
  removed, a DirectInput device's state or data read), at a frame's
  start before the missions' pass; given there, the native game sees
  the scan at the program's pass on 1.1 and 1.2 too.
- **The program's ship goes round a planet after F's order**
  (December 2026): the default command orders a planet's orbit (type
  0x16, not 0x1c), flown by the AI's mode 0x34 (0x440e20, 0x4431d0), its
  way round by the planet's turning; read and traced on 1.0.
- **The missions' pass is the program's** (December 2026): the timers
  ticked, the changed variables telling their rules, the rules evaluated
  and every true rule's action run, then each script's next step. In
  the trace of STL12 every call of the hosted program's first 353
  passes is the native game's, in the same order with the same
  arguments ([systems/native-game.md](systems/native-game.md#the-interfaces-trace)).
- **An object found by label is the map's EntityID** (December 2026):
  `+0x344`'s 63 answers in the trace are the hosted program's.
- **A team's crafts are in the map's order** (December 2026): `+0x1d8`'s
  358 answers in the trace, team 0's 12 planets among them on 1.0, are
  the hosted program's.
- **What moved the objects by the first pass** (December 2026): the
  position is the model's centre, by its box and scale; 389 of STL12's
  390 are within 0.5 of the program's place at the first pass.
- **When a shot is done** (December 2026): `isCineractiveDone` is set
  at the program's pass on all three releases, the cycle its seconds
  times its speed reach 1.

- **The menu is the program's own loop, unpaced** (December 2026). It
  was seen drawn on and on, 54 frames a second by the probe's clock,
  with `intro.bik` opened again and again behind it, and neither was
  traced. By the host's clock it's drawn about 600 times a second,
  waiting under 1% of the time; the movies wait 16 ms a frame (0x5f2fd8)
  and the menu doesn't. `ui\mainmenu.xml` has `intro.bik` twice,
  looping ([systems/running.md](systems/running.md#running-it-by-a-script)).
