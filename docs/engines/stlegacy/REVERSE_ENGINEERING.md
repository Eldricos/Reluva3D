# Star Trek: Legacy: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files,** the English PC retail release 1.0: the DVD's
  image, and an install made from it. The program, `Legacy.exe`, its
  network library, `NetworkManager.dll`, and the 38 mission DLLs (19
  `*S.dsl` scripts and 19 `*R.drl` rule sets) were read as files;
  addresses are virtual addresses in the file named, at the base it
  states.
- **The official patches 1.1 and 1.2,** as their publisher released them
  ([disc-and-install.md](research/disc-and-install.md#releases)): their
  cabinets were unpacked for their file lists and the signatures of the
  files they replace, first with 7-Zip, now by Reluva's own readers. Their
  launchers' layout and obscuring were worked out from the bytes alone,
  the launcher's program never taken apart
  ([installshield-launcher.md](../../common/installshield-launcher.md#sources-and-checks)).
- **Published write-ups,** for what the game's own files can't say:
  release dates, the patches' notes, the game's lineage, the controls and
  rules as the manual and reviews give them. They are listed, each with
  its URL, in [public-sources.md](research/public-sources.md).
- **Bethesda's Legacy Mission Editor** (2007): its file listing and its
  licence; before it was decided to leave it unread, also one project
  file and a count of the keywords in two of its sources. Nothing from
  inside it is used
  ([public-sources.md](research/public-sources.md#the-mission-editor),
  [PLAN.md](PLAN.md#decisions)).
- **The game's program in Reluva's x86 interpreter,** as far as its start
  gets (`stlegacy start`, in [The tools](#the-tools)): never natively, and
  with no network.
- **The missions' DLLs in Reluva's x86 interpreter,** each pair against
  the game's objects made up (`stlegacy mission`, in
  [The tools](#the-tools)): never natively, with no network and no folder
  to open files in.
- **Not yet:** the original running on Windows; its setup and the
  patches, run on any machine. What to record of it is
  [listed](research/to-record.md); recordings, once they come, are listed
  here with who made them, the release, the machine and card, their
  length and date.

## Methods

- **Program files:** headers, sections, imports, exports, resources and
  the C++ classes' run-time type information, with `reluva-tool pe-info`
  and Python's `pefile`; a linear disassembly with Capstone, and
  `reluva-tool pe-disasm` for single routines. The calls the missions
  make into the game were counted by the offset of the virtual function
  each one calls.
- **Data files:** a reader written for each format (M3D, DDS, `db.pak`,
  `.sol`, WAV, Ogg, Bink, the MSI database and the cabinets) and run over
  every file of the kind, the results counted. A format is called
  *confirmed* only once its reader reads every file to its end, or the
  exceptions are listed ([research/README.md](research/README.md)).
- **The install against the DVD:** the cabinets unpacked from the DVD's
  image and compared with the install, file by file and byte for byte;
  `db.pak`'s entries rebuilt from the loose files they come from.
- **A second look:** each fact the plan leans on was worked out again,
  independently, from the files. Where the second count differed, the
  notes give the second, and say so.
- **Signatures** for the table of releases, with `reluva --hash`: on the
  install, and on folders made of it with each patch's files laid over it
  (each file put where the patch's setup database's File, Component and
  Directory tables put it; the files first checked against the database's
  sizes and hashes).
- **LZX, where the published accounts disagree:** the patches' cabinets
  decoded by Reluva's decoder each way the cabinet format's page and
  MS-PATCH differ, the files compared with the patched folders' by MD5;
  every point settled one way ([lzx.md](../../common/lzx.md#what-the-data-settled)).
- **The patches' setups:** their databases' tables read by Reluva's
  readers (`File`, `Component`, `Directory`, `Media`, `MsiFileHash`,
  `Property`, `CustomAction`, and the tables a setup writes elsewhere
  with, all empty), and their files taken out and checked against
  `MsiFileHash`; the patched imports compared with the patched folders by
  every path, size and MD5.
- **Detection and import,** with `reluva --detect` (what *Add Game...*
  finds) and `reluva-tool import` (what *Import Game...* copies, and with a
  destination, the copy) on the install, those folders, the DVD's files
  and its image; a copy compared with the install by its files' sizes and
  a sample of their MD5s
  ([systems/game-files.md](systems/game-files.md#sources-and-checks)).
- `reluva-tool media-needs` on the install, for what of DirectX and
  Windows the program asks for that the x86 emulator has; with
  `-all -unbound`, on each release's `Legacy.exe` and `NetworkManager.dll`
  and on the install, what the loader leaves unbound with every stand-in
  of Reluva's shared code, checked against
  `reluva-tool stlegacy start -imports`
  ([systems/running.md](systems/running.md#what-the-program-calls)).
- **The program's start,** with `reluva-tool stlegacy start` on the
  install and the folders of 1.1 and 1.2: `Legacy.exe` and
  `NetworkManager.dll` loaded in the x86 interpreter, the process set up
  as a host would, and run until the first call nothing stands in for;
  `-own` loads the game's own `msvcr71.dll` and `msvcp71.dll` instead, to
  see how far the program gets past that. What the program wrote went to
  a folder of the tool's, never the game's (checked: nothing in the game's
  folders changed). One run went further for the look alone: a copy of
  `src/emulation/x86/win32_files.cpp` whose folder search also lists the
  drive's own folder, built and linked into a `reluva-tool` of its own
  outside the tree, on the game's own runtimes
  ([systems/running.md](systems/running.md#past-msvcp71-on-the-games-own-runtimes)).
  That change isn't in the tree.
- **The menus and where to click,** from the interface's own files
  (`ui\mainmenu.xml`, `ui\xBoxMultiplayer.xml`, `ui\multiplayer.xml`):
  each region's placement worked out from its parent's, by a script of
  our own that prints a file's tree of regions and events, and checked
  by `reluva-tool stlegacy run -files`, by the files a click made the
  program open (the click's sound, the campaign's, the map's); the
  mouse's reads in 1.0's code with `reluva-tool pe-disasm`
  ([systems/running.md](systems/running.md#running-it-by-a-script)).
- **D3DX9's and Bink's calls,** found in 1.0's code with
  `reluva-tool pe-disasm` from the import thunks: each call of the 23
  D3DX9 functions and the 10 of Bink's, and what the code does with
  their results
  ([systems/running.md](systems/running.md#d3dx9s-23)). The game's own
  `d3dx9_27.dll` and `binkw32.dll` were not disassembled: only their
  exports' names were read.
- **Direct3D 9's caps and calls,** the program's reads of `D3DCAPS9`
  found with `reluva-tool pe-disasm` around its `GetDeviceCaps` calls
  and the fields' offsets
  ([systems/running.md](systems/running.md#direct3d-9)); the COM calls it
  makes of Direct3D 9 and D3DX9, with their callers, logged by a print
  added to Reluva's COM dispatch in a build of its own, not kept in the
  tree; and the frames the recording device was given, from the start
  probe's report. The effects were read by Reluva's effect reader in a
  small program of the session's, outside the tree, built on Reluva's
  library ([research/graphics.md](research/graphics.md#read-by-reluvas-effect-reader)).
- **The effects, for the renderer,** surveyed by a Python script of the
  session's (run with `python3 -I`, the files as data) that preprocesses
  them as the PC program compiles them and counts each pass's states,
  profiles, textures and vertex inputs; the render targets by
  `reluva-tool pe-disasm` at the routine that makes them; the models'
  texture slots by `reluva-tool stlegacy models` and each texture's DDS
  header ([research/effects.md](research/effects.md)). The HLSL was read to
  learn what each effect computes; none of it is kept.
- **The textures and movies,** each `.dds` file's header counted by a
  short Python script of the session's (run with `python3 -I`, reading
  only), then all 3,307 read and decoded by `reluva-tool dds`, and the 37
  `.bik` files decoded by `reluva-tool idtech3 bink-decode`
  ([research/graphics.md](research/graphics.md#textures)). No picture or
  frame was kept.
- **The missions,** with `reluva-tool stlegacy mission`, on all 19 pairs
  of the install and of the folders of 1.1 and 1.2 (whose 38 mission files
  are 1.0's, byte for byte): each pair loaded as `Legacy.exe` loads it, the
  game's side made up (`src/engines/stlegacy/missions/`), and every call
  into it logged. How many bytes each of the interface's 420 methods pops,
  and which return on the x87 stack, came from `Legacy.exe`'s own code,
  three ways:
  - the `ret` that ends each method in the interface's table, found from
    its RTTI in each release (0x6ab314 in 1.0, 0x6a9304 in 1.1, 0x6a930c
    in 1.2), by a walk that follows jumps and steps over calls, written
    twice, apart. The two walks and the three releases agree, slot for
    slot. Two slots, +0x2f0 and +0x2fc, jump on through another object's
    table, so what they pop isn't known: the tool stops if one is called,
    and no mission calls either;
  - the result's use at the 17,840 sites in the 38 DLLs where the slot
    called can be read from the code (218 slots): after a call to one of
    the 11 x87 slots among them, the result is taken off the x87 stack, by
    the caller's next floating-point instruction or the C runtime's
    conversion to an integer that it calls next; after any other, no
    floating-point instruction uses it. The 14 x87 slots no mission calls
    rest on their code alone;
  - at run time: each call into the missions' code is made through a stub
    that notes ESP before and after, and the x87 stack has to be empty at
    the end. Over the 19 pairs, from loading to unloading, every call came
    back balanced.

  The classes the interface hands out (`hot_int` and its kin, `character`,
  `IIIE`, `script`) were walked the same way, in each release. The probe's
  counts were then set against the first look's, mission by mission, and
  the slots it reached against those the code was counted to call
  ([research/missions.md](research/missions.md#the-mission-dlls)).
- **What each Graphics Detail picks:** each effect read as the PC
  preprocesses it, and the cap on its techniques' quality (0x567104)
  applied, by a script written for the look, taking every technique to
  validate *(inferred)*
  ([research/graphics.md](research/graphics.md#what-each-graphics-detail-picks)).
- **The effects' manager and the post-process chain** (slice 4 of phase
  7): the effect object's methods named by D3DX's published
  `ID3DXEffect` method order (each call's offset into its table:
  `GetParameterBySemantic` 0x28, `SetValue` 0x50, `SetVectorArray` 0x90,
  `SetTexture` 0xd0, `SetTechnique` 0xe8, `BeginPass` 0x100 and the
  rest) and the device's by `IDirect3DDevice9`'s (`StretchRect` 0x88,
  `SetRenderTarget` 0x94, `Clear` 0xac, `DrawPrimitiveUP` 0x14c); the
  semantic table followed from its filler (0x566970) to its 120 setters
  (0x568580's callers); the passes and lights from 0x567b30, 0x567bc0,
  0x567d40 and 0x567490; the targets from 0x565470; and the chain from
  the frame's end (0x564380 to 0x564939) through its helpers (0x563a70,
  0x563c00, 0x563f00, 0x563f80, 0x564020, 0x5658a0, 0x5659a0) and the
  settings' registrations (0x69ffc0 to 0x6a02bb). What each of Low's
  techniques computes was read from the effect files as data, and
  written again in GLSL from that understanding; the effect text isn't
  in Reluva. `reluva-tool stlegacy effects` then holds every file's
  techniques against the table
  ([systems/effects.md](systems/effects.md)).
- **The other Graphics Details and the shadow maps** (slice 5 of phase
  7): the technique list and its validation (0x568b80 to 0x568f62,
  `ValidateTechnique` 0xf0) and the choice's caps (0x567104's jump
  table); `Begin`'s flags from the push at 0x568637; the semantic table's
  order read again from 0x566970's stores and its setters' callers
  listed by the index each pushes; the shadow maps from their size
  (0x580080, its bounds' constants), target (0x580320), light's view
  (0x5803d0, through the `D3DXMatrixLookAtLH`, `OrthoLH`, `Multiply` and
  `Inverse` import thunks at 0x67ebb4, 0x67eb9c, 0x67eba8 and 0x67ebe4),
  drawing (0x5809b0) and parameters (0x583440), and the settings'
  registrations (0x6a0b30 to 0x6a0bae). What Medium to Very High's
  techniques compute was read from the effect files as data and written
  again in GLSL; `reluva-tool stlegacy effects` holds every level's
  choice, on each kind of card, against the table.
- **A map's scene and the states from draw to draw** (slice 6 of phase
  7): the map's objects from their reader and writer (0x486a90,
  0x486e20) to the class factory (0x4c78c0) and the object made
  (0x4c7d00), and the world's extent from its loader (0x482a60); the
  lights from the definition loader's string compares and key reads
  (`dlight`, `ambientlight`, `pointLightColor` and its start and range,
  near 0x4c8cc0) to their classes' constructors (0x575940 to 0x575ac0),
  the scene's (0x56f860, 0x56ede0), and each draw's (0x56a4f0, its
  insert 0x56a430, 0x56a110), the constants read from the program's
  data; the shadows' casters from the frame's loop (0x581100) through
  the receiver's and caster's tests, the planes and the add (0x580230,
  0x5801c0, 0x5803d0, 0x580eb0); the states from the draw's begin
  (0x567d40) to the manager's table and its setter (0x566eb0, 0x566de0,
  0x566ca0 and its jump table) and that setter's callers, each call to
  `SetRenderState` found by its offset (0xe4) in the device's table.
  The setter's calls with the specular lookup's index were found again
  by tracing every call of the texture setter (0x569ec0), not by the
  pushed indices alone (the earlier search missed 0x56a2e5, whose index
  is in a register). The maps were surveyed as data, by a script, for
  each object's axes and position and the light objects' records
  ([systems/scene.md](systems/scene.md),
  [systems/effects.md](systems/effects.md#the-states-from-draw-to-draw)).
- **The native game's cycle and the missions' pass** (phase 8): the
  cycle from its settings' names (`cfg_SP_GAME_SPEED`,
  `cfg_MainMenuFakeDtPC`, found as strings and followed to where they
  are registered and read) to the cycle (0x474a20) and the single
  player's transport's clock (0x5be420); the pass (0x419380) and every
  method it calls, by the vtables the probe had already named
  (hot_int's 0x6ad120, timer_int's 0x6ad304, the rules' engine's
  0x6ad168), each read whole with `pe-disasm`; the world's character
  from its static constructor (0x699d40) to the world's start
  (0x419550); `+0x344`'s answer through the object list (0x48bb10) and
  the map loader's id (0x4c7d00, 0x485e70), and an object's class from
  `classLabel` (0x62bcd0). STL12's calls were listed by the probe
  (`stlegacy mission STL12 -calls all`, `-trial`) and their methods
  found in the interface's table, and the native host's counts held
  against the probe's ([systems/native-game.md](systems/native-game.md)).
- **The objects' state and the interface's trace** (phase 8's slice 2):
  each query's method read whole from the interface's table, and
  followed to the object's fields and the constructors and removals
  that set them (GameObject's 0x486130 and start 0x48be10, Craft's
  0x4ae610 and removal 0x4a6420, the count 0x40d990, the team's setter
  0x4866c0); which classes derive from Craft by their constructors'
  calls. The hosted program was then traced: the interpreter told of
  each block's transfer, the JIT off, and the missions' calls into the
  table told from the program's own by where they came from. The
  patches' addresses (the pass, the id table) were found by masked
  byte signatures of 1.0's code, relocations and calls left out, each
  found once. The native game's answers were held against the trace
  call by call (`stlegacy play -compare`), and where they differed the
  cause was looked for in the program: the game's variables set before
  the first pass (0x4031c0) and the cineractive director's after each
  (0x620720) were found so
  ([systems/native-game.md](systems/native-game.md#the-interfaces-trace)).
- **Movement** (phase 8's slice 3): the first pass's places followed
  from the query (+0xe8) back to the model's sphere (0x4c83b0, 0x5704c0)
  and box (0x57bb5e) and its scale (0x4c7b80, `realLength`'s string to
  its read at 0x4c8cbf), and the scale checked by a scratch program over
  STL12's models against the hosted trace's places; the paths from the
  map loader's call after the mission (0x406d30) and checked by a script
  over every map; each order and placing slot read whole down to the
  order's maker (0x48d570) or the node's setter (0x487510); the flight
  followed from the AI's path step (0x43b030) to the controls (0x4bfd80)
  with x87 code lifted to expressions by a scratch script, and the
  shuttle's speed, place and point ahead read from the hosted run at
  each pass through temporary hooks in the trace (not kept); the
  director's end found by when the program's `isCineractiveDone` is
  set on each release against the sum of the shot's cycles' seconds
  ([systems/native-game.md](systems/native-game.md#movement)).
- **Flight** (phase 8's slice 3b): STL12's shuttle followed under the
  interpreter, through temporary hooks in the trace (not kept) that
  dumped the craft, its node, smooth control, engine, AI process, path
  follower and the planets each pass, and stepped the control's update
  (0x4bfd80) and the AI's path step (0x441400) at chosen passes,
  logging each instruction with its registers and the x87 stack; the
  functions those reach read whole (0x4be7f0, 0x4bf920, 0x4bf710,
  0x4bf570, 0x484710 to 0x484e50, 0x438130, 0x438040, 0x43f050, the
  loader 0x4c4000), their figures found by the strings each key is
  read by, and the engine settings by their registrations' strings;
  the native flight then flown from the same start with the hosted
  run's pass times and compared with the dumped node pass by pass,
  which found a comparison read the wrong way round (0x4bfc61) until
  it kept within 0.008 units through pass 366, given the program's
  radius by hand. The radius was looked for in the sphere
  code (0x61ef00, 0x57b9e0, 0x583b80, 0x5704c0) without finding where
  the node's comes from
  ([systems/native-game.md](systems/native-game.md#flight)).
- **The warp, the radius and the keys** (phase 8's slice 3c): the
  node's sphere found by the classes' RTTI (Craft, Planet, Starbase,
  their vtables' radius method at +0x6c) and read whole from the
  model's loader (0x4c83b0, 0x4c7ee0) down to its ellipsoid; the warp
  followed through the AI (0x448940, 0x4a3930), the control (0x4b7810,
  0x4b7c30, 0x4b7cc0, 0x4b76e0, 0x4bfce0), the inhibit (0x4ac4b7,
  0x4abfb0) and the Warp system's step (0x634210, by its RTTI) with
  temporary probes in the hosted trace (not kept) that dumped registers,
  the stack and memory at chosen addresses and passes, while a scratch
  copy of the native game printed the same craft's stage, timers and
  speeds each pass, until both had each stage at the same pass. The
  key map's reader (0x4cba30) read whole with its line reader and its
  lookups, the channels' and the keyboard's names from their tables
  (0x73be00, 0x73ec44), and the flight's channels followed to the game
  window's widgets (0x544ba0, 0x548290, 0x5419f0) as far as the
  interface's events they send
  ([systems/native-game.md](systems/native-game.md#the-players-keys),
  [formats/key-map.md](formats/key-map.md)).
- **The player's commands and the HUD's calls** (phase 8's slice 4c):
  the hosted STL12 run's input recorded in its trace by pass; temporary
  probes of the interpreter (not kept) at the starts of chosen blocks
  dumped registers, the stack and memory at the passes after each
  input: the crosshair's pick each frame (0x547070) with the camera's
  view matrix, from which the turn per pixel and the field of view
  were measured; the default command (0x4cf120) and the group's order
  (0x51bd00), which gave the branch and the order's type; the orders
  given (0x48d570), the dispatch (0x4cf490), `doUse` (0x4cee50) and the
  use's record (0x48a270), which gave their passes; the warp's start
  (0x4b7810). The functions those reach read in the linear disassembly
  (0x4013d0's start, the order's goal at 0x4468f2, the trackers'
  lookup 0x4ecf00, the HUD's methods behind `+0x218` to `+0x5f8`). The
  menu's and the objectives' boxes worked out from the program's draws
  against their files' Regions; the XML's names and numbers read at run
  time by the native game, never copied
  ([systems/native-game.md](systems/native-game.md#the-players-commands)).
- **Spawning, teams and the gone** (phase 8's slice 4): the id table
  read whole in the linear disassembly from its lookup (0x485eb0) to its
  start, takes, claim and give (0x4855a0 to 0x485e70); then a hosted run
  of STL12 whose temporary probe (not kept) dumped the table's entries
  each pass, against a scratch Python simulation of the map loader's
  390 takes and claims (not kept), until the free list at pass 1 and
  pass 2 was the program's entry for entry. The object list's order
  from the order the five removed preloads' ids came back in; the
  deletion from the world's part's calls (0x4749a0 to 0x48c600) and the
  counts and team lists the hosted trace answered in the passes of
  STL12's removals; `+0x358` and the team slots read from their methods
  through the maker (0x4c7d00) and Craft's vtable (0x6bd15c), the spawn
  transform's identity from its static initialiser (0x6a1250); and the
  ambush's rule and action found in STL12's DLLs by their calls of
  `+0x358`, followed back to the variables they wait on. Longer hosted
  runs by script to the mission's start, and on with keys and clicks,
  found where the program's passes stop
  ([systems/native-game.md](systems/native-game.md#spawning)).
- **The held passes, the scan and the keys' commands** (phase 8's slice
  4b): the screens over the game found from the cycle's skip
  ([0x765c9c], 0x474af5) back to the displays that set it (their
  vtables' +0x10c, 0x524ac0, 0x5253b0), and from the mission's `+0x458`
  to the objectives' mode in `ui/controls.xml`; the interface's classes
  from their factory (0x4d9000 to 0x4d99a0) and the modes' commands from
  the symbols they compare (`MODE_PAUSE` to 0x5490b0); the commands'
  dispatcher (0x4cf490) read name by name, `doUse` followed through its
  order's maker and its carrying out (0x4ce3f0, 0x5b5010, 0x5b6e70) to
  the record `+0x604` reads (0x48a270). Then hosted runs of STL12 by
  script, the trace's `-draws` at marks showing where the screens'
  buttons were drawn, a temporary probe (not kept) dumping the cycle's
  flags and the camera's matrix at chosen passes, and the objects every
  50th pass showing where each try sent the ship, until a script turned
  the tutorial off, closed the objectives, scanned the planet and flew
  to the ambush on all three releases. The input scripts gained `hold`
  and `release` for the context menu, opened by a key held while the
  pointer clicks
  ([systems/native-game.md](systems/native-game.md#the-players-commands)).
- **The orbit, the warp's hold, Q and where input is read** (phase 8's
  slice 4d): hosted runs of STL12 on 1.0 with a temporary probe (not
  kept) at chosen block starts, giving the registers, the stack's
  return addresses and an object's fields each pass, and dumps of the
  Enterprise's object every pass from 2,400 to 3,900: the order pending
  at its +0xa4 named the orbit's type (0x16) and, at pass 2,467, the
  stop (type 2), followed back by the probe's callers to the flight
  interface (0x53fb60) and the selection (0x4dc4e0); the orbit's way
  read from the AI's mode (0x440e20, 0x4431d0) into the control's
  setters (0x4bf450 by its vtable, 0x6c0b14); the warp's hold by
  probing the check (0x4ac4b7) and the collision step (0x4a8560) each
  pass; the planets' list by a scratch script over the check's code
  (not kept), and their turning from the planet's start (0x4ba5b5 to
  0x4b8c90); the map's extent from its reader (0x4829d0) and a dump of
  0x766f08; Q's handler from the key's mode (0x540380) to its point.
  Where the program reads its input came from a temporary log (not
  kept) of each input given, each window message removed, each
  DirectInput read and each present, against the passes; it is kept
  as `Win32Process::inputTaken`, which the trace now uses. Native
  comparisons after each change, with the objects every 50th pass,
  showed what each fix moved
  ([systems/native-game.md](systems/native-game.md#flight)).
- **The orbit's turn, an idle craft and config's numbers** (phase 8's
  slice 4e): the program and the native game stepped side by side
  through STL12's orbit and warp on each release, a temporary probe
  (not kept) in the hosted runs dumping the Enterprise's object, its
  control and engines every pass (+4, +0x2e0, +0x1c8), and a temporary
  dump (not kept) of the native ship each pass, compared field by field
  by scratch scripts (not kept) for the first pass and field that
  differed. A field off at the first pass was then read back in the
  linear disassembly: the orbit's angle at 0x736c0c to its value at run
  time, not the data's, and so to `RTS_CFG.h`; the control's step for
  nothing (0x4c0445) and the axes' angles (0x4b7430, 0x59e5b0); the
  arrival (0x43f4e0) and a new order's first pass (0x448d81); the
  collision near planets (0x4a80c0, 0x4a811d). The engines' 0.3333 came
  from a watch on the instruction at 0x671815 as config.cfg was read,
  then the reader (0x671700) read; the axes' squaring as floats from
  0x59eae0 and 0x4083c0 when a craft's velocity, worked from the
  program's dumped axes in doubles and in floats, matched it in
  doubles at 398 passes of 400
  ([systems/native-game.md](systems/native-game.md#flight),
  [formats/config-cfg.md](formats/config-cfg.md)).
- **Weapons and damage:** read from Craft's hit (0x4aaf40, the
  struct copied at 0x4aaf5c) through the craft's damage (0x4a4ee0), the
  shields' (0x48fa20), the hull's (0x4a5740) and the systems'
  (0x490380), the config's names beside each read; then the hosted run
  of STL12's ambush on 1.0 probed at the hit's entry for its seven
  words and the generator's state ([0x7d2704]+4), and at its return
  for the death, every hit worked again by hand from that state to the
  hull the program left, until all 1,704 matched within 0.001. The
  team's damage flag (`+0x5fc`, [0x766b50]) was found as the
  ambushers' first hits were passed over where Reluva's took them; the camera's legs and
  script suspension (0x61f130, 0x61f1b0) as the ambush's script went
  on a shot too early ([systems/combat.md](systems/combat.md#sources-and-checks)).
- **The sync log, replays and screenshots:** read in the linear
  disassembly from their strings (the log's file names, the screenshot's
  name and message, the replay's save type) to the code that uses them,
  and from there to what sets it going (the command line's switches, the
  setting read before `config.cfg`, the key bindings in `Input.map` and
  `ui/controls.xml`) *(from the code)*
  ([research/program.md](research/program.md#the-sync-log)).

## The tools

`reluva-tool help stlegacy` lists the engine's commands
(`src/engines/stlegacy/tools/`).

| Command | What it does |
|---|---|
| `files` | Lists a game folder's files, with their sizes |
| `hashes` | Every file of a game folder, by path in order: its MD5 and size, then their count and bytes; two folders' lines compare an import with an install ([TESTING.md](TESTING.md#the-game-files-test)) |
| `pages` | The data viewer's pages (all, or those named) stepped through every file, as the viewer draws each: a line each of what it shows or why not, then each page's counts; `-gpu` draws the Models and Chunks pages on the GPU, through the effects, at the Graphics Detail `-detail` names (`low`, `medium`, `high`, `veryhigh`; Low without) ([systems/viewer.md](systems/viewer.md#in-reluva)) |
| `page` | One of the viewer's pages drawn to a PNG after the keys given (`left`, `right`, `up`, `down`, `pgup`, `pgdn`, `home`, `end`, `space`, a character, or `#<n>` for the *n*th file), and its status line; `-gpu` as `pages`' |
| `bench` | A page's items (Models without one) drawn on the GPU at each Graphics Detail, a frame to set up and then `-frames` timed (`-items`: only the first so many): each level's draws, passes, shadow maps and targets, the same each run, then its frame times, which aren't ([systems/effects.md](systems/effects.md#sources-and-checks)) |
| `effects` | Every effect read as D3DX takes it, the technique each Graphics Detail picks of each on cards with `ps_2_b`, `ps_2_0` and less held against Reluva's table of them (`render/effects.h`): the technique, its quality and vertex format, each pass's name, role, profiles, states and textures read; a line a file (`-q`: those that differ), then the counts ([systems/effects.md](systems/effects.md#in-reluva)) |
| `mission` | A mission's two DLLs (`STL13` unless another is named; `all`, each) in the x86 interpreter, against the game's objects made up, as `Legacy.exe` loads them: `ScriptExtendInterface` given the interface and version 0x54, the rules' `DllMain`, then `ScriptInit` up to its first call into the game; every call logged with its arguments, texts and result, and a summary of what was made, taken and registered. `-calls` answers more of `ScriptInit`'s calls (`all`, to its end); `-trial` then calls each condition, action and step once, and the save and load callbacks; `-unload` calls each `DllMain` to detach; `-limit` caps each call into the mission's code, above 0; `-log` prints every call, `-first` the first few of each stage, `-quiet` the summary alone |
| `start` | `Legacy.exe` and `NetworkManager.dll` in the x86 interpreter, the process set up as a host would, run until the first call nothing stands in for (or a limit: `-limit`, instructions in all, 0 for none; `-seconds`): where it stopped, called from where, after how many instructions, and the modules, threads, files, registry values and windows asked for; `-imports` lists each module's imports, `-own` loads the game's own copy of a DLL, each after those it imports from, `-save` keeps what it writes, never in the game's folder; `-calls` names that many of the last stand-ins called |
| `run` | The same program played by the host's clock, with no window, its input from a script (`-input` steps, `-script` a file; [windows.md](../../common/x86/windows.md#input-by-a-script)), for `-seconds` (60), to the script's `stop`, or for `-limit` instructions: how far it got, the steps taken at the program's time and frame, the frames, draws and instructions a second over each `-window` of seconds (2), and the share of the time in the program's own code, the stand-ins and waiting, with the stand-ins most sampled (`-no-profile`, not). `-fixed-clock` runs it on `start`'s clock of instructions instead, the same each time, without the speed; `-full` lists the files, registry and windows too, `-files` each file as it's opened, at its time and frame; `-log`, `-calls` and `-save` as `start`'s; `-interface` writes the missions' every call into the interface and every pass, the JIT off, for `-passes` passes ([systems/running.md](systems/running.md#tracing-the-missions-interface)) |
| `play` | The native game without a window: a mission's map (the campaign's first unless one is named) made into the world, its DLLs loaded and started against the native interface, then `-cycles` game cycles of 20 ms (1,500); the objects made by class, the start-up's counts, the interface's slots called and those not answered, then a summary with a hash of every call, the same each run. `-log` shows each call, `-png` draws the scene on the GPU, `-quiet` the summary alone, `-objects` lists the world's objects; `-interface` writes the interface's trace, `-compare` runs the game against the hosted program's and compares the two, `-hosted-speech` with it gives the speech's slots the hosted program's answers ([systems/native-game.md](systems/native-game.md#the-interfaces-trace)) |
| `verify` | Verify Game Files, as the launcher runs it: every file of the release against the table built in ([systems/game-files.md](systems/game-files.md#checking-it)) |
| `release-files` | That table, made from a folder of each release (`1.0=<folder>`...), each checked against the `MsiFileHash` tables of the setups given with `-check` (the DVD, the patches) |
| `patch` | A patch's files as Reluva takes them out of it: each one's MD5, size, whether `MsiFileHash` has it, and path, then their count and bytes |

`reluva-tool detect <folder>` and
`reluva-tool import <folder> [destination]` are every engine's: what the
launcher finds in a folder, and what it would import from one.

## Working files not included

- **The readers written for the first look**, in Python. Each becomes a
  `reluva-tool stlegacy` command as its format's reader is written
  ([PLAN.md](PLAN.md#phases), phase 5), so none is kept apart.
- **The disassembly**, made again from your own copy with Capstone or
  `reluva-tool pe-disasm`.
- **The unpacked cabinets and patches**: Reluva's import makes them from
  your own DVD and patches (`reluva-tool import`, with `-patch`).
- **The probes' output**, made again with the commands on your own copy;
  the gamedata records keep its checksums
  ([TESTING.md](TESTING.md#the-game-files-test)).
- **The script that applied the effects' quality cap,** and the
  effects' survey: made again from the description in [Methods](#methods)
  and in [research/effects.md](research/effects.md).
- **Recordings, saves and screenshots of the original,** when they come:
  they stay with whoever received them, as the game's pictures, sound and
  data ([CONTRIBUTING.md](../../../CONTRIBUTING.md)); what they show is
  written into these pages.
