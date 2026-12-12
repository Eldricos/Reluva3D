# Stage 4: native control-menu synchronization (temporary workplan)

Scope: the nine-stage launcher roadmap, not the broader historical Stage 4
milestone in gameplay-integration.md. Work on launcher/library-details only.
Remove this guide after acceptance and transfer lasting facts to engine docs.
Do not merge main or start Stage 5 as part of this work.

The per-batch log (A1 to C51.2l) was retired at commit f1a14a7; read it with
`git show f1a14a7:docs/stage4-native-controls-workplan.md`. Lasting facts
belong in the engine documentation, not here.

## Goal

Every game's controls can be fully customized in Reluva (Stage 3). Where a
game has its own key configuration, Stage 4 keeps it and the launcher in
step, so the player can change controls either way. Each title is in one
of three groups, reported by its engine and shown by the launcher:

| Group | The game has | With Reluva bindings on |
|---|---|---|
| Launcher only | no key configuration of its own | Reluva's bindings are the whole answer; a short note says controls are set in Reluva |
| Synced | a key configuration that translates losslessly | opt-in two-way synchronization |
| Limited | a key configuration that can't be synced | a notice when enabled; the native menu disabled or limited where Reluva owns the code (per action where possible); hosted guests get the notice only, since their programs are not modified |

## Contract

For each synced title, launcher edits must reach the native menu at launch,
and native edits must return to the launcher on a successful session exit.
Persist across restart. Use the shared BindingSyncCoordinator,
ConfigBindingAdapter and stable action keys. Enroll only complete losslessly
representable mappings; missing is not unbound. Preserve opaque commands,
inherited settings, reserved keys, native ordering, unrelated settings and
existing intentional overlaps. Never silently choose authority on divergent
edits. Opt in per target; mods and different editions must not share
baselines. Prevent duplicate runtime overrides. Advance baseline only after
checked writes and readback. Report failure and recovery-required distinctly;
do not claim cross-file crash atomicity.

## Decisions

- The maintainer owns every supported game and runs retail acceptance
  locally. Blocked cases are recorded as blocked, never as passes.
- A game's original default keys are its defaults in Reluva's binding
  system. An action the player hasn't overridden keeps its default, so
  changing a few keys leaves the rest as the game had them.
- Default lists must match the game's own defaults; check them against
  the retail files with a gamedata step before relying on them.
- Every command a game lets the player rebind belongs in Reluva's binding
  system in the end, not only movement: weapons, tools, inventory and the
  like. Only Reluva's own viewer keys (the Maps page's, V's free camera
  with developer keys) and the key that opens the game's menu stay out.
- The Fallen's look speed is its aliases' 100 (was 300).

## Working practice

- One batch is one finished step, built and tested locally before it is
  pushed. Don't hold work back waiting for the previous CI run.
- Headless containers: configure with `-DSDL_X11=OFF -DSDL_WAYLAND=OFF`;
  `split_members.py` needs `python3-clang-18`.
- Weekly, without merging: `git merge-tree --write-tree --name-only
  origin/main HEAD`. At f1a14a7 three files conflicted: sdl_system.cpp,
  sdl_system.h and gui/launcher.cpp.
- Record each batch in the status below in one or two lines, not a log.

## Status

| Package | State | Next |
|---|---|---|
| A: id Tech 3 (Elite Force) | Opt-in sync over every shared key, per-action review, one-shot authority, file guards, failure reporting; retail acceptance passed | Done |
| B: AGE (MM2) | Persistent keyboard adapter, session wiring, reviewed conflicts, failure injection; capability advertised; retail acceptance passed | Done |
| C: Unreal (The Fallen) | Play follows the game's bindings; 56 actions; controls page locked for launcher-moved actions; opt-in sync of every keyboard key (FallenBindingAdapter), capability advertised; retail acceptance passed | Done |
| D: hosted (JK, MotS, NFS II SE, NFS III) | NFS III, JK and MotS Synced (NFS III's 13 keys in config.dat; the Sith games' keys in the player's file); NFS II SE Limited, with a notice; keypad keys reach NFS | Done: NFS III, JK and MotS passed retail acceptance |
| E: applicability review | Desk review done; groups reported (NativeControls) and shown in the launcher; Generations synced; its retail acceptance passed | Done |
| F: shared safety | One contract (tests/support/native_binding_contract.h) run against all four adapters | Done |
| G: acceptance | Record in gameplay-integration.md: all four synced games pass on Windows with the supported releases | Done for A, B, C, E; D's titles when synced |

## Phases

### Phase 1: close A and B (with the maintainer's retail runs)

- One acceptance checklist per title: first enrollment, launcher to native,
  native to launcher, unbind, reset, restart, divergent edits and choice,
  failed write, stale snapshot. Elite Force: single player and Holomatch.
- MM2: the opt-in capability is advertised; run the same checklist,
  including Keyboard Only and controller modes.

### Phase 2: Unreal (The Fallen)

1. Done: gamedata step `bindings` compares the defaults with DefUser.ini;
   all keyboard defaults match, 11 of 11 recorded (en).
2. Done: one default list, the game's, drives play's fallback keys.
2a. Done for the keyboard (see Batches). Command actions: every other alias the game binds (AltFire,
   LookAround, Strafe, Walking, Sneaking, CenterView, the inventory and
   phaser-frequency keys, NextWeapon, ShowObjectives) and the weapon and
   tool commands on the digits and F-keys become launcher actions. Their
   defaults come from DefUser.ini and pressing a bound key runs the game's
   own alias, with the existing press/release and button ownership; ids
   are stable and named after the alias. Mouse, joystick and keypad
   bindings need key tokens first.
3. Done for play (see Batches): gameplay keys follow the game's bindings
   through one check (LevelView::playGameBinding), with no per-key
   allowlists. Escape stays native-only. Both Ctrls are the game's one
   Ctrl in play. Sync covers every key both sides can name (2.5); a
   launcher list with one Ctrl but not the other is rejected, with the
   message to check unsupported controls.
4. Done (see Batches): with sync off, the game's Controls page can't
   change an action the launcher has moved; a line lists them while the
   options are open, and the launcher's editor says so. The script-drawn
   page itself can't grey entries out.
5. Done: capability advertised (`NativeControls::kSynced`,
   which also gates Elite Force's launcher section), and the maintainer's
   retail acceptance checklist passed.

### Phase 3: titles without a decision (E, then D)

- E: Clue/Cluedo, Orient Express, And Then There Were None, BOTF, LEGO
  Alpha Team, Generations, Harbinger. Inspect each native controls menu and
  assign a group with evidence. New Worlds is viewer-only; Testbed is
  diagnostic.
- D: Jedi Knight, Mysteries of the Sith, NFS II SE, NFS III. Document what
  each setup menu stores, ownership and safe write boundaries. Distinguish
  Reluva's virtual device mapping from guest action bindings; where
  lossless sync is impossible the title is Limited with a notice.
- Shared: done. `GameplayCapabilities::nativeControls` reports the group
  (it replaces the nativeBindingSync flag) and the launcher's controls
  editor shows the note or notice; a test pins each title's group.
- E, from the code and the engines' docs:
  - Launcher only: Clue/Cluedo (Prefs.ini holds switches and volumes; the
    arrows and Shift are fixed), Orient Express and And Then There Were
    None (registry settings hold no keys; shortcuts fixed), LEGO Alpha Team
    (Options sets mouse speed only), Harbinger (mouse-driven; M is its one
    key). BOTF too, though less surely: its code is encrypted, and the
    manual's Options and Stbof.ini hold no keys, but strategy play's
    hotkeys are unreviewed.
  - Synced: Generations. Its Controls screen (two VK-indexed key maps,
    kept in Reluva's settings.ini rather than SGENS.CFG) translates
    cleanly. Its 14 away and 17 starship actions are launcher actions
    with the game's defaults; overrides move them in play's copy of the
    maps, controller inputs arrive as the same actions, and
    KeyMapBindingAdapter syncs the maps (keypad keys kept; Mouse Look
    buttons only; the screen still shows two keys an action). Retail
    acceptance passed.
- D, from the code and the engines' docs: each game is its original
  program, run in the x86 emulator, and owns its controls; the launcher's
  actions are only the emulated controllers' axes and buttons (two
  joysticks for Sith, one DirectInput device for NFS), which the game's
  own menu then gives to its actions. The layers don't overlap, so nothing
  in the game's menu needs locking. All four are Limited, with a notice
  that keys and action assignments are set in the game's menu.
  - Jedi Knight and Mysteries of the Sith: keys and controller
    assignments are saved per player (`player\<name>\` in the save
    folder), in a form nothing records; the active player is chosen in
    the game. Sync would need that format for each game and a way to know
    the player.
  - NFS II SE: `config.dat`, layout unrecorded.
  - NFS III: `FeData/config/config.dat` (0x20F0 bytes, read whole at start,
    written at race start and Exit Game) holds the 13 keys as scan codes
    at 0x16CC (net.md), found from the code and confirmed through
    network captures, but not byte-checked in the file. The joystick
    records' place in the file isn't known. A keyboard-only adapter is
    possible: 13 keyboard actions with the game's defaults, written before
    launch, read at exit. It needs the layout checked first: change one
    key in the Controls menu and compare the file before and after.
  - Found on the way: the play page never passed the keypad digits to the
    game, NFS III's default steering, gas and brake keys. It does now.
  - NFS III, after the maintainer's capture (config.dat before and after
    a key change; net.md): the 13 records are confirmed, so NFS III is
    Synced. The launcher names the keypad's digits now (key:Keypad0-9),
    which its defaults need. Its 13 keys are launcher actions ("keyboard"
    context, one key each, no empty binding); with sync off, a launcher
    key sends the game's key for its action and the game's key of a moved
    action does nothing, as config.dat holds them (reread each second).
    KeyBindingAdapter writes only the overlay's copy. The shared contract
    gained `unbinds` for a game with no empty binding.
  - Jedi Knight, after the maintainer's player files (before and after
    a change on the Controls page) and the Controls page's names
    (jkstrings.uni): the `.plr` format is recorded
    (docs/engines/sith/games/jk/formats/plr.md) and Jedi Knight is Synced.
    Its 59 key functions are launcher actions ("keyboard" context; the
    axis functions split by direction). PlayerBindingAdapter keeps the
    lines of keys an action keeps, takes out those it loses and adds the
    rest after the function's last line, so a change reads as the game's
    own menu writes it; joystick, mouse and axis lines and keys the
    launcher can't name stay. With sync off the launcher's keys move onto
    the game's, as for NFS III, through `input::NativeKeyTranslation`,
    now shared by both. The player is registry.txt's `playerShortName`;
    a function takes eight bindings and Page Down pitches up (the
    maintainer's checks). Mysteries of the Sith followed from the maintainer's player
    file and its Controls page's names: the same format with its own
    table of functions (sliding the other way round, functions to 61).

### Phase 4: consolidation and acceptance (F, G)

- Done (see Batches): one fixture matrix run against every adapter:
  target isolation, inherited settings, explicit empty bindings, aliases,
  rollback, stale readback, baseline publication, reserved controls and no
  silent retries. No duplicate execution stays with each engine's play
  tests (idtech3 input, unreal script), since it is play's, not the
  adapter's.
- Done: the retail acceptance record per title is in
  gameplay-integration.md (Stage 4 native controls acceptance record).
- Then merge main.

## Batches

- C51.2l (f1a14a7): special-key routing, staging and inventory use the
  effective aliases; LevelView's press routing extracted into
  NativeMovementOwners::routePress and driven by fixtures.
- P2.1/P2.2: LevelView's play fallback keys and press-time Jump/Fire come
  from `LevelView::inputActions()` defaults (E now also calls Jump, as
  Space does). `reluva-tool unreal bindings` and gamedata step `bindings`
  compare them with DefUser.ini.
- P2.1 first retail run: 0 of 11 defaults matched. Every DefUser key is
  bound to an alias (W=MoveForward), but the exact-expression classifier
  treats alias references as opaque, so no retail binding was enrollable;
  the empty alias slots (31-39) also rejected the whole alias table.
  Accept the empty slot form; record the alias commands next.
- P2.1 second retail run recorded the 30 aliases (playing.md). The
  classifier now reads a lone alias through one level (a self-named exec
  inside it allowed), ignores spacing and Speed spelling, and knows the
  retail Jump order and look speed 100. Defaults are now the game's: W/Up,
  S/Down, A/Comma, D/Period, Left, Right, PageDown, Space, C, Ctrl; play no
  longer falls through to the free camera's E/Q. Shared key names gain
  Comma and Period (ImGui's spelling). Next: rerun `bindings` to confirm
  11 of 11 (look_up has no key), record it; then 2.3 retires the letter
  allowlist and its reserved E/F/Q.
- Retail runs 2 and 3: classifier reads through aliases; defaults are the
  game's (8 keyboard actions same; jump, duck and fire differ only by
  native-only joystick, mouse and keypad bindings, now listed apart).
  Look speed lowered to 100 at the maintainer's request.
- 2a first batch: the 19 other aliases are launcher actions with the
  game's keys as defaults; a default or overridden key runs the alias
  through LevelPlay::pressCommand (pressKey's snapshot and button
  ownership). `bindings` covers them: 30 of 30 recorded (en).
- 2a second batch: the 23 exec commands on the digits, F-keys, H, T,
  Backspace and Tab (and three unbound weapon commands) are launcher
  actions too. `bindings`: 56 of 56 recorded (en).
  Still open: mouse/joystick/keypad tokens, an in-play test of each
  action.
- 2.3: play reads each key's binding from the game at the press, named
  by the game's Console (punctuation keys added to the names it gets);
  movement, jump, duck and fire hold through NativeMovementOwners, the
  rest run as the game's own. The letter and special-key test switches
  (enableNative*ForTesting) are gone; defaults only for keys the game
  can't name.
- 2.4: console `SET Input` refuses bindings to or from launcher-moved
  actions; notice line in play's options and in the launcher editor.
- 2.5: FallenBindingAdapter over every key the launcher and the game can
  both name (Shift/Ctrl/Alt pairs), native-only and opaque keys kept;
  Vm::beginInputTransaction writes local entries over inherited ones. The
  session policy moved from idtech3's session into
  common/native_binding_sync (synchronizeNativeBindings), used by both.
  The maintainer's retail acceptance passed.
- A1 (maintainer's first Elite Force run): import and sync did nothing
  useful, and a launcher key held its action after a tap. Causes: the
  adapter spelled letters key:w (the launcher writes key:W) and left out
  every action with an arrow, modifier or punctuation key, which the
  defaults all have; single player never retired a tap's one-frame pulse.
  The adapter now uses the launcher's names over every shared key (as
  The Fallen's), and single player clears pulses and, like Holomatch,
  doesn't also run the game's binding of a key the launcher has taken.
  The maintainer's rerun passed: import, sync and launcher keys in play.
- 2.6: the experimental candidate adapter, letter allowlist, observed
  specials and per-key input templates are retired; the VM's one writer is
  beginInputTransaction, which refuses aliases and keys the game lacks.
- P4 matrix: checkNativeAdapter and checkNativeSynchronization run against
  Elite Force's, MM2's, The Fallen's and Generations' adapters, each over
  its own store. They found one gap: a rejected import, export or reviewed
  choice through the common session policy was tried again against the
  ordinary baseline in the same session (MM2's own path didn't). It now
  sets `blocked`, as MM2 does.
