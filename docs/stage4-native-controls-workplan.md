# Stage 4: native control-menu synchronization (temporary workplan)

Scope: the nine-stage launcher roadmap, not the broader historical Stage 4
milestone in gameplay-integration.md. Work on launcher/library-details only.
Remove this guide after acceptance and transfer lasting facts to engine docs.
Do not merge main or start Stage 5 as part of this work.

## Contract

For each applicable title, launcher edits must reach the native menu at launch,
and native edits must return to the launcher on a successful session exit.
Persist across restart. Use the shared BindingSyncCoordinator, ConfigBindingAdapter
and stable action keys. Enroll only complete losslessly representable mappings;
missing is not unbound. Preserve opaque commands, inherited settings, reserved
keys, native ordering, unrelated settings and existing intentional overlaps.
Never silently choose authority on divergent edits. Opt in per target; mods
and different editions must not share baselines. Prevent duplicate runtime
overrides. Advance baseline only after checked writes and readback. Report
failure and recovery-required distinctly; do not claim cross-file crash atomicity.

## Work packages (in order)

- [ ] A: id Tech 3 reference implementation. Inspect session.cpp, bindings.cpp,
  launcher.cpp and shared coordinator. Add actionable status reporting first;
  then per-action conflict selection with explicit confirmation, safe one-shot
  requests, external-file change detection and recovery behavior. Preserve
  unsupported native commands and mod isolation. Test base-game single player
  and Holomatch, first enrollment, both directions, unbind, reset, restart,
  divergent edits, failed writes and stale snapshots.
- [ ] B: AGE/MM2. Trace options.txt read/write and native menu confirmation.
  Document authoritative fields and representable driving actions, including
  keyboard-only and transmission constraints. Implement adapter and lifecycle
  integration, test round trips and preserve replay format and unrelated options.
- [ ] C: Unreal/The Fallen. Trace UWindow options and scripted key configuration.
  Translate only complete standalone supported actions; preserve compound exec
  commands, unknown keys and native mouse behavior. Add adapter, lifecycle,
  tests and title-specific documentation.
- [ ] D: hosted games. Separately inspect Jedi Knight, Mysteries of the Sith,
  NFS II SE and NFS III native Setup/control persistence using allowed sources.
  Distinguish virtual device mappings from guest action bindings. Document
  evidence, ownership, formats and safe write boundaries before implementation.
  If a lossless adapter is impossible, record the exact limitation and retain
  Stage 3 behavior; do not modify unknown guest data.
- [ ] E: applicability review. Clue/Cluedo, Orient Express, And Then There Were
  None, BOTF, LEGO Alpha Team, Generations and Harbinger: inspect actual native
  configurable controls, implement supported adapters or document evidence-based
  exclusions. New Worlds is viewer-only; Testbed is diagnostic, not a retail
  target. Do not advertise unsupported gameplay.
- [ ] F: consolidate shared safety. Verify target isolation, inherited settings,
  explicit empty bindings, conflict aliases, rollback, stale readback, baseline
  publication, reserved controls, no duplicate execution and no silent retries.
  Test each new adapter with deterministic fixtures and failure injection.
- [ ] G: acceptance. Build and run affected tests and repository style tools;
  require green combined-branch CI. Record retail title/edition, OS, revision,
  device, settings, expected/observed result and evidence for round trips.
  Mark unavailable retail assets/hardware or macOS runner as blocked, not pass.
  Full release certification belongs to later roadmap stages; retain open cases.

## Execution log

Initial inspection: shared planner, coordinator, configuration adapter and
id Tech 3 opt-in enrollment already exist. Documentation identifies per-action
resolution, visible results and external file detection as open. Other engine
adapters require source-level applicability review. Start with A; do not infer
completion from the historical broad Stage 4 milestone.

For each batch record commit, tests, CI result, remaining risks and next task.
Follow AGENTS.md and the coding, documentation and commit standards.

### Batch A1: transaction diagnostics

Commit `34ffa1f31b0bcd00c64831c590610c39aab8f0dd` distinguishes coordinator
failure statuses and logs conflicting/unavailable action keys in id Tech 3.
This is log reporting only, not launcher UI or per-action resolution.
Build/style and CI verification pending. Next: inspect the launcher editor
and session result handoff; expose target-specific outcomes without changing
binding authority or silently retrying failed requests.

### Batch A2: conflict detail propagation

Commits `55dfe9b6` and `ca7bc5da` retain action keys for newly introduced
cross-action overlaps in both stores and add a regression case for independent
edits that collide on merge. The test checks rejection, unchanged stores and
no baseline publication. CI/build/style remain unverified. A1 CI was queued
at inspection. Next: design a target-specific session-to-launcher outcome
handoff that does not export transient diagnostics as binding settings; then
implement explicit per-action authority selection. No package is closed.

### Batch A3: launcher outcome handoff

Commits `8b18ae71`, `26fe1743`, `ae8f80a5`, `d9078f08` and `f92a2054`
add process-local target outcome storage, session reporting, launcher display,
reload/removal isolation and regression coverage. Outcomes are not serialized.
No-op successful reconciliation does not replace an explicit result. Verify
actual frontend return/reload behavior and native save failure paths in a
compiled build. A2 checkpoint CI was queued at inspection; A3 tests and style
remain unverified. Next: structured per-action conflict snapshots and explicit
selection with stale-snapshot rejection; then external-file safety. Package A
remains open.

### Batch A4: reviewed per-action resolution foundation

Commits `0cbdd9e7`, `1764c7c1` and `ae34cf5b` introduce exact reviewed
baseline/launcher/native snapshots and explicit mixed authority choices.
Validation rejects stale snapshots, missing or unrelated choices, and invalid
values without changing the comparison baseline. Regression coverage includes
mixed authority and explicit unbinding through the existing coordinator.
Cross-action overlaps still require editing bindings; the coordinator rejects
unsafe proposed merges. No launcher UI or session wiring for these choices yet.
Next: carry structured conflict snapshots to the launcher, collect choices,
consume them once at the next eligible base-game launch, revalidate, and force
baseline publication through the coordinator. Build/style/CI unverified.

### Batch A5: per-action session and launcher integration

Commits `c8973c3b`, `67e4f74a`, `b3a70d12`, `ca390a49`, `fac32237`,
`a3775058` and `b59c625b` wire process-local reviews, individual choices,
explicit confirmation, one-shot consumption and profile/target cleanup.
Choices do not survive process restart. Whole-store authority supersedes
review choices. Build/style and actual frontend lifecycle are unverified.
Next: add integration regression coverage for confirmation and consumption,
check actual session return/reload ownership, guard external native file
changes and save failures, then run reference acceptance. Package A remains open.

### Batch A6: entry and confirmation lifecycle hardening

Commits `884c8e82`, `9629b1c5`, `896f894c`, `2d6ffc23`, `9bd823a7`
and `317ee5af` restrict explicit requests to entry, suppress in-session
retries after request consumption failure, report native save failures,
match launcher review scope to enrolled actions and exercise confirmed
one-shot consumption and process-local storage. A5 CI run 47915321156
was queued at inspection. No compiled verification yet. A persisted whole-store
request whose consumption cannot be saved may still remain on disk for a
later process; review this with external-file and recovery safety. Next:
inspect native config load/save paths and prevent external edits being
silently overwritten, including destructor saves. Package A remains open.

### Batch A7: native file change protection

Commits `e9c91bba`, `04fe528c` and `0b915711` retain exact native config
bytes and existence at load, reject changed/unreadable/nonregular files
before staging and immediately before replacement, refresh the snapshot on
successful save, and isolate first mod-local writes from inherited settings.
All callers of saveConfig, including destructor saves, use the guard.
This is optimistic detection, not an interprocess lock or atomic compare
and replace; a race remains between final comparison and rename. Launcher
INI external edits and persistent request recovery remain open. Next add
file-level regression fixtures and check CI/build/style before acceptance.

### Batch A8: native file regression fixtures

Commits `7274a4ae`, `76a6f75c` and `fa0d8112` extract the production
file replacement operation for direct tests, reserve a staging directory,
and cover unexpected creation, first/repeated saves, external edits, deletion
and nonregular destinations. Mod inheritance and full PageContext lifecycle
still need integration coverage. A7 CI run 47922558205 was queued at inspection.
Build/style/test execution unverified. Next: inspect launcher Config staged
copy and rollback semantics before introducing external INI protection; avoid
invalidating legitimate staged transactions. Persistent request recovery and
reference acceptance remain open. No package closed.

### Batch A9: launcher INI optimistic protection

Commits `2d69cd66`, `131b9414`, `adfd0612` and `a8799ff1` retain exact
launcher file bytes across staged Config copies, reject stale saves before
staging and replacement, refresh provenance after success, and check
launcher write preflight. Tests cover stale copies, rollback and baseline
rejection, deletion and unexpected creation. This affects all Config saves;
verify callers that intentionally replace or restore files, and Windows
newline compatibility (writer now uses binary LF). No interprocess lock;
comparison-to-rename race remains. A8 CI 47925755337 queued at inspection.
Build/style/test execution unverified. Next: persistent authority request
recovery and full transaction preflight/readback review. Package A open.

### Batch A10: persistent authority replay prevention

Commits `6f0001a7`, `a5d6c7ae`, `37d80b09`, `76a69030` and `2f430e1d`
move whole-store import/export authority to process-local target storage.
Opt-in remains persisted; legacy persisted request keys are ignored and
removed on fresh confirmation. Requests are consumed once on eligible entry,
not on exit, and invalidated on profile/target changes. Tests cover reload,
restart-equivalent isolation, removal and consumption. Verify actual frontend
Config ownership and update durable gameplay documentation before acceptance.
Build/style/CI unverified. Next: full transaction preflight/readback review,
including native-only changes and baseline-only writes. Package A open.

### Batch A11: transaction backing-store preflight

Check both backing stores even for native-only, baseline-only and no-op
transactions; recheck before baseline publication and during rollback
verification. Add stale-store regression cases. A10 CI 47926668288 queued
at inspection. Build/style/test execution remain unverified. Next: actual
frontend lifecycle and durable documentation, then reference acceptance.
Use one combined commit per batch. Package A remains open.

### Batch A12: authority provenance and durable documentation

Bind transient whole-store confirmation to effective launcher settings,
including inherited values, and add regression cases for changed settings.
Update durable gameplay documentation with current UI, request lifecycle,
optimistic file checks and remaining recovery limitations. A11 CI run
47927494803 queued at inspection. Actual frontend Config ownership and
compiled/practical acceptance remain unverified. Package A stays open.

### Batch A13: session failure-path review

Consume explicit authority and confirmed reviews before baseline validation.
Block further automatic synchronization in the session after malformed
baseline, stale reviewed choices or recovery-required. Preserve ordinary
native settings saves, which still use external-file guards. A12 CI run
47927776829 queued at inspection. Source review only; compiled failure-path
and frontend lifecycle acceptance remain outstanding. Package A open.

### Batch A14: frontend ownership and launch bookkeeping

Inspected src/base/main.cpp: one Config is shared with Launcher and passed
by pointer to the engine; no frontend reload occurs on ordinary return.
The launch counter is incremented and saved before engine run, which would
invalidate A12 authority snapshots. Exclude only launch_count and cover the
actual increment/save/consume sequence in the regression fixture. A13 CI
47928011110 queued at inspection. Source ownership verified; compiled and
practical acceptance still outstanding. Package A remains open.

### Batch B1: AGE persistence and ownership investigation

A14 CI 47928524189 in progress at inspection; package A remains open for
acceptance. Begin independent AGE source investigation. GameOptions owns
two ordered numeric keyboard slots per Control; GameMenus::done publishes
before saving and ignores errors, cancel restores the entered edit snapshot.
RaceScreen derives shared IDs from kDriveActions and currently suppresses
native controls for explicit shared overrides. The Reluva options.txt file,
not the original registry, is the integration boundary. Record the mapping,
controller/transmission exclusions and persistence prerequisites in the
engine options documentation. Next: implement checked options persistence
and menu failure handling, then a staged keyboard adapter and fixtures.
No live AGE synchronization enabled in this batch.

### Batch B2: checked AGE options persistence

Stage options writes in a reserved sibling directory, compare observed bytes
and existence before staging and replacement, reject nonregular/unreadable
files, and publish menu edits only after save succeeds. Failed DONE stays
on the edit screen and logs the error; restore committed audio preview.
Regression fixture covers stale copies, deletion and nonregular files.
Unknown-line preservation and strict adapter parsing remain open; ordinary
options serialization still normalizes known fields. B1 CI 47932194111
in progress at inspection. Build and practical menu acceptance unverified.

### Batch B3: conservative keyboard translation primitives

Add complete ordered two-slot read and staged single-control replacement.
Canonical letters, digits, arrows, Space, Enter, Tab and Backspace only;
reject unsupported keys, holes, duplicates, chords, excess alternatives and
collisions against all native controls. Empty list explicitly clears both
slots. Add fixture coverage and correct B2 fixture audio expectation after
its successful newer save. Multi-action atomic swaps, strict file content
validation and coordinator integration remain open. No runtime sync enabled.

### Batch B4: atomic in-memory keyboard batches

Validate every participating original control before clearing staged slots,
then validate replacements against unchanged owners and other proposed
bindings. Publish only the completed key table, allowing swaps and rejecting
partial changes, opaque controls and collisions outside the batch. Fixtures
cover swaps, duplicate proposals, full-map ownership and opaque controls.
B3 CI 47936086722 queued at inspection. This is an in-memory primitive,
not yet a persisted NativeBindingAdapter; strict content validation,
coordinator and lifecycle integration remain outstanding.

### Batch B5: persisted AGE adapter

Implement OptionsBindingAdapter against NativeBindingAdapter with caller-owned
stable mapping, exact expected snapshot, staged batch validation and checked
save before publishing. Only absent or byte-for-byte canonical options files
are eligible; reject unknown content even after reload. Fixtures cover swap,
readback, stale expected state and unknown-line rejection. B4 CI 47936568339
queued at inspection. Mapping/lifecycle, rollback of initial file absence,
controller fallback and compiled acceptance remain open. No live enrollment.

### Batch B6: native rollback lifecycle

Extend the shared native adapter with rollback and finish hooks (default
reverse apply/no-op for existing engines). AGE retains pre-write and written
options snapshots, rejects stale rollback and restores canonical content or
original file absence. Fixtures cover rollback after first creation and
existing-file replacement. B5 CI 47936737274 queued at inspection. No live
AGE enrollment; coordinator failure injection, runtime mapping and compiled
acceptance remain open. Optimistic file checks are not interprocess locks.

### Batch B7: driving catalogue mapping

Expose RaceScreen::nativeBindingControls from the existing kDriveActions
catalogue and shared bindingKey helper. Fixture checks coverage, unique
native ownership, representative mappings and exclusion of native-only
controls. Mapping is not enrollment: opaque keyboard slots remain filtered
by the adapter, and runtime controller fallback and coordinator lifecycle
must be resolved before enabling sync. Build and CI unverified.

### Batch B8: runtime ownership guard

Source inspection of RaceScreen::updateDriveInput and ui/pad_input.cpp shows
native axes and synthesized pad keys depend on override ownership. Add a
pure runtime settings filter that removes only exact acknowledged native
keyboard values in Keyboard Only mode, including explicit empty values.
Preserve all overrides in controller modes and on mismatched readback.
Fixtures cover controller fallback, stale acknowledgement and empty values.
This helper is not wired into live gameplay: modifier semantics, mode changes
and menu commit lifecycle still require review before enabling suppression.
Build and CI unverified.

### Batch B9: session reconciliation entry point

Add synchronizeOptionsBindings using the shared ConfigBindingAdapter and
BindingSyncCoordinator. Ordinary reconciliation is restricted to enrolled
baseline actions; explicit authority selects representable actions, export
requires target-local overrides, and import excludes existing non-keyboard
alternatives. Malformed baseline or stale storage rejects before writes.
No live call site yet: reviewed conflict choices, reporting, mode changes,
modifier semantics and failure-injection fixtures remain open. B8 CI
47939224586 queued at inspection; compilation unverified.

### Batch B10: successful menu commit hook

GameMenus notifies its owning session only after checked save and publication;
refresh the menu's edit/entered snapshots after the callback in case the
session republishes reconciled options. RaceScreen forwards the hook and
releases held driving inputs before reconciliation. CANCEL and failed saves
do not notify. No engine callback installed yet; live enrollment remains
disabled. B9 CI 47939544885 queued at inspection. Menu callback fixtures,
entry/exit wiring and compiled verification remain open.

### Batch B11: opt-in engine session wiring

Connect MM2 reconciliation at entry, successful menu commits and normal exit.
Consume whole-store authority only on entry, reject malformed baseline and
block after recovery-required. Refresh runtime settings on acknowledgement,
retain existing shared override ownership pending semantic verification.
Report outcomes and action keys. No launcher capability advertised yet;
manual opt-in is possible and unverified. Reviewed per-action choices,
callback lifetime tests, failure injection and compilation remain open.
B10 CI 47939865692 queued at inspection.

### Batch B12: reviewed AGE conflicts

Capture enrolled divergent snapshots, preserve unconfirmed choices only for
identical snapshots, consume confirmed reviews on entry and validate again
inside the reconciliation entry point. Whole-store authority supersedes
reviewed choices. Failed reviewed transactions block further session retries.
Launcher capability remains disabled pending runtime semantics and acceptance.
B11 CI 47940130670 queued; no compiled or dedicated AGE review fixture yet.

### Batch B13: adapter scope audit

Require the current options serialization to equal the observed canonical
bytes (or defaults for absent storage), rejecting unsaved unrelated edits
without reparsing potentially malformed bytes. Reject duplicate or invalid
native control mappings. Add fixtures for unsaved options and alias rejection;
mark inherited launcher transaction hooks override. B12 CI 47940609015 queued.
Source audit only; compilation and full coordinator fixtures still pending.

### Batch B14: real-store reconciliation fixture

Extend AGE unit.game with a one-action real Config/Options reconciliation
fixture: native enrollment, launcher export, native edit import, divergent
explicit unbind, unchanged baseline on conflict, stale review rejection,
confirmed native resolution and persisted readback. Existing adapter rollback
fixtures remain; coordinator failure injection and execution still pending.

### Batch B15: baseline failure injection

Exercise coordinator rollback using the real AGE persistent native adapter
and a ConfigBindingAdapter subclass rejecting baseline persistence. Cover
original absence and existing canonical bytes, unchanged launcher values and
baseline, restored native provenance, and a successful subsequent retry.
B14 CI 47942358095 queued at inspection; fixtures not executed. Recovery
failure injection and runtime ownership acceptance remain open.

### Batch B16: recovery-required regression

Inject an external append during baseline rejection after a native write.
Assert recovery-required, exact preservation of externally changed bytes,
unchanged launcher metadata and rejection of another stale transaction.
Block automatic session reconciliation after unsuccessful explicit whole-store
authority as well as unsuccessful reviewed resolution. B15 CI 47943302374
in progress at inspection; new fixtures not executed.

### Batch B17: CI documentation correction

B16 CI 47944145994 reported two documentation structure failures and ten
files requiring formatting. Rename this temporary guide to the standard
lowercase filename and place AGE synchronization notes under Open questions.
Changed-file tidy, member, header and Doxygen checks reported zero findings.
B15 individual engine jobs passed; full Linux and Windows jobs still running
at inspection. Formatting remains outstanding; no checks weakened.

### Batch B19: session storage provenance

B17 CI 47944690634 completed: Linux, Windows, all thirteen standalone
engines, documentation and engine list passed; style failed, macOS and
commit checks skipped. At menu commit and exit use currentOptions provenance
rather than reloading external bytes as authoritative. Reject noncanonical
or externally changed options and block session reconciliation. Keep runtime
override ownership unchanged pending semantic acceptance. New change awaits CI.

### Batch B20: conservative runtime ownership

Wire acknowledged runtime filtering after successful reconciliation, including
entry (configure defaults before reconciliation rather than overwriting the
filtered result). Suppress only acknowledged explicit empty native slots in
Keyboard Only mode. Retain nonempty overrides for shared modifier semantics
and all overrides in controller modes to preserve axes and pad fallback.
Update fixture expectation. Full native ownership remains an acceptance item;
B19 CI 47953636240 in progress. No launcher capability enabled.

### Batch B21: runtime transition fixtures

Cover Keyboard Only to Game Pad and back using complete persistent settings,
not the filtered runtime copy. Verify native edits, stale acknowledgement and
changed launcher values prevent empty-slot suppression. Confirm original
settings remain intact. B20 CI 47953943199 queued; fixtures not yet executed.
Practical controller and modifier acceptance remains open.

### Batch B22: symmetric keyboard ownership

RaceScreen already suppresses native key-down for shared-owned controls,
but key-up unconditionally released native view state. Suppress native
key-up for the same shared-owned controls; the resolver receives the event
first and owns the aggregate release. Native-only controls retain their
existing path. B21 CI 47954452990 queued. End-to-end input tests and style
remain outstanding; no capability enabled.

### Batch C1: Unreal control persistence boundary

Corrected baseline 76b8c6f passed CI 47960430775 (19 passed, two skipped).
AGE practical acceptance and capability enablement remain open; investigate
Unreal in parallel rather than treating AGE as accepted.

Source trace: vm/vm_console.cpp implements KEYNAME from the loaded Console
KeyEvent enum, KEYBINDING via configSetting, and SET Input via setConfig then
saveSetting. vm/vm.cpp configFile routes User to the target config folder's
User.ini, not the installation. saveSetting/writeSettings currently return
void; a live override is published before persistence is acknowledged.
game/level_play.cpp inputSetting uses the effective Engine.Input value;
pressKey expands aliases and pipe-separated commands, handles Button and
exec, and skips Axis (page controls steer). render/level_view.cpp exposes
11 shared gameplay actions and applies shared amounts/digital controls.

Before adapter integration, trace effective INI precedence and reload across
travel, establish acknowledged compare-and-replace storage, and distinguish
missing key from explicit empty. Preserve unknown sections, aliases, compound
commands, axes and native mouse controls. Do not infer equivalence from a
command name or collapse left/right modifiers. Establish exact action/key
mapping from allowed shipped data and runtime dispatch; reject ambiguous
ownership. Add fixtures for persistence failure, duplicate keys, stale bytes,
explicit unbind, inherited defaults and rollback before capability exposure.

### Batch C2: acknowledge native input persistence

Return success from VM saveSetting/writeSettings and publish live settings
only after checked writes and close. SET Input no longer publishes before
saving and returns an error string on failure. Cover successful save, absent
config folder and a regular file used as config directory. Effective lookup
order is live, target User, target System, installed User, DefUser, game INI.
Direct truncating writes still need staged replacement, provenance checks and
readback; this is not yet a transaction-safe adapter. No capability enabled.

### Batch C3: staged INI replacement

Read exact original bytes, reject nonregular destinations and read errors,
reserve a staging directory on the destination filesystem, check writes and
close, compare destination existence and bytes again before rename, and
publish only after replacement. Add a nonregular destination regression.
This is per-write comparison, not yet VM-session provenance or a cross-file
transaction; a race remains between comparison and rename. Existing CRLF
serialization is retained. C2 CI 47992914203 in progress; new tests pending.

### Batch C4: observed INI provenance

Capture exact bytes/existence/validity when an INI is first read and after
successful writes. Reject saves against a changed or invalid observation;
retain the original observation across cache invalidation. Use the same
reader for parsing and comparison. Test external append against both a
reader VM and a writer VM, preserving bytes and live values. First write
without a prior read still observes at write time; travel and inherited
storage provenance require further review. Compilation and formatting pending.

### Batch C5: gameplay dispatch boundary

Audit render/level_view.cpp event dispatch and game/level_play.cpp pressKey.
The eleven shared actions are not yet equivalent to native INI commands:
LevelView's hold lambda hardcodes WASD, arrows, Space/E, C/Q and Ctrl/F;
Space and Ctrl/F also invoke Jump/Fire directly. Digits and F1-F12 dispatch
native commands on press (only F1-F12 on release); Escape dispatches the
native menu command. Console KeyEvent runs first; menu mouse dispatch and
left-button gameplay camera drag are separate paths. pressKey expands aliases,
executes Button/exec commands and deliberately ignores Axis commands.

Do not enroll movement, turning, looking, jump, crouch or fire merely from
matching INI command names. First establish a native gameplay dispatcher with
explicit press/release ownership, axis semantics, menu/focus transitions and
shared override precedence. Preserve reserved Escape, function keys, weapon
selection, unknown/compound commands and mouse drag. Require shipped-data
fixtures for exact command semantics and modifier handling before enabling
translation. No retail data inspected in this batch; no capability exposed.
C4 CI 47994387261 queued at inspection.

### Batch C6: testable native command expansion

Extract the existing bounded pipe/alias expansion from LevelPlay::pressKey
into expandInputCommands, preserving execution behavior and unknown commands.
Exercise nested case-insensitive aliases, compound axes/buttons, empty segments,
unknown commands and cyclic aliases. This is parser groundwork only; action
translation, runtime ownership and safe adapter integration remain open.
Compilation and formatting pending.

### Batch C7: conservative standalone classification

Add an allowlist-driven classifier separate from runtime alias expansion.
Reject aliases, compound syntax (including empty segments), axis commands,
control whitespace and unlisted commands. Test case normalization and opaque
bindings with synthetic command mappings; no production action mapping is
asserted without runtime and shipped-data evidence. No capability enabled.
Compilation and formatting remain pending.

### Batch C8: fallback physical key ownership

Track physical owners separately for each hardcoded LevelView held action.
Releasing one alternative no longer releases another held alternative (fire,
jump, crouch, fast camera). Clear ownership alongside existing held-state
resets and camera speed reset. Preserve native dispatch and shared resolver
precedence. No new native action mappings or capability enabled. C7 CI
47998756461 queued at inspection. Runtime regression and compilation pending.

### Batch C9: physical ownership regression

Extract the per-action physical owner set into HeldKeyOwners, used directly
by LevelView. Test repeated presses, overlapping alternatives, unrelated
releases, last release and reset/rearm. No change to dispatch semantics.
Compilation and formatting pending; no retail runtime validation.

### Batch C10: native command press/release pairing

Snapshot expanded native commands on press and use that snapshot on release.
Ignore duplicate presses and unmatched releases; release outstanding commands
at gameplay input reset, and pair digit/Escape releases with existing presses.
Button ownership across different native keys and menu mouse transitions
still require review. No new native action mapping or sync capability.
C9 CI 47999516796 queued at inspection; tests and formatting pending.

### Batch C11: native script button ownership

Track normalized native button names and physical key owners separately.
Use the remaining owner state for script Button writes on press and release.
Test overlapping owners, repeated commands, unrelated releases and independent
buttons. Existing press snapshots supply release ownership. Menu transitions,
player replacement and gameplay action translation still need review; no
synchronization capability enabled. Compilation and formatting pending.

### Batch C12: release before context routing

Route native mouse, digit, function and Escape releases before shared key
reservation or current menu/window routing. A native press can change its
own context; unmatched releases are harmless because pressKey uses snapshots.
Keep console mouse release delivery and native menu press precedence intact.
No new gameplay action mappings. C11 CI 48000012718 queued at inspection;
compilation, formatting and retail transition regression remain pending.

### Batch C13: level and player transition reset

Release native and fallback input on stopPlay and free-camera transitions
regardless of shared resolver configuration. Clear native press snapshots
and alias cache before LevelPlay::start can replace the player. Source audit
finds player assignment in start (login/resume), not in advance. This does
not establish retail transition acceptance or native action equivalence.
C12 CI 48000106724 queued at inspection; compilation and formatting pending.

### Batch C14: CI verification and declaration cleanup

CI 48090504221 passed Linux, Windows, all standalone engines, docs,
formatting and clang-tidy. The sole failure was the grouped input flags
in level_view.h; split them without changing initialization or behavior.
macOS and commit checks skipped. Await CI on the correction before
claiming green status. Retail mapping validation remains outstanding.

### Batch C15: exact native expression classification

Add a conservative complete-expression matcher with caller-approved tables.
Preserve command order, axis speed and argument spelling; normalize case and
outer segment spaces only. Reject aliases, empty segments and control
characters. Synthetic tests cover axis and compound matches and rejection.
The documented gameplay semantics in systems/playing.md guide future tables;
no retail expression table or runtime dispatch is enabled by this batch.
C14 CI passed per user confirmation; C15 CI and retail validation pending.

### Batch C16: context-independent fallback releases

Remove physical key ownership from every fallback action on key-up before
shared reservations or console routing. Do not infer the released action
from the current menu or free-camera state. Existing HeldKeyOwners tests
cover unmatched releases and overlapping physical owners; event-level
retail regression remains pending. C15 CI 48129599596 in progress at
inspection. No retail mapping or native synchronization enabled.

### Batch C17: candidate movement expression table

Use the axis magnitudes documented in engines/unreal/games/ds9fallen/systems/playing.md
(300 for aBaseY/aStrafe, 150 for aBaseX) to classify candidate signed
movement expressions. These are synthetic canonical expressions, not a
verified inventory of shipped INI bindings. Exclude look, aliases, compound
commands and other speeds. Tests cover six directions and rejection.
No runtime behavior or synchronization capability changes. C16 CI
48129962892 queued at inspection; C17 formatting/build pending.

### Batch C18: live native movement lookup

Extract alias loading into a shared helper for native command execution and
candidate movement classification. Refresh on new presses/classification so
menu edits cannot leave a stale alias cache; releases use the captured press
commands without rereading aliases. Expose a non-executing movement lookup.
No runtime routing changes or native synchronization enablement. Retail
bindings, compilation, formatting and live alias-edit tests remain pending.

### Batch C19: native movement press ownership

Add a dispatcher ownership helper capturing action (including unmapped)
per physical key until release. Repeats cannot retarget a held key;
multiple keys can hold one action independently. Clear at context boundaries.
Synthetic tests cover changed mappings, unmapped captures, overlapping keys
and reset. Helper is not yet wired into LevelView; no runtime behavior or
capability changes. Build/style and retail validation pending.

### Batch C20: gated runtime movement routing

Wire candidate movement ownership into LevelView event release, context
reset and shared action amounts. An explicit testing-only method enables
letter-key routing after shared reservations; default is disabled and no
launcher setting calls it. Preserve viewer and existing jump/duck/fire
letter paths, arrows and reserved script keys. Unsupported candidate
letters are consumed in this experimental mode, not silently mapped to
legacy movement. Retail equivalence, event-level tests and build/style
validation remain outstanding; no synchronization capability enabled.

### Batch C21: candidate dispatcher eligibility and override tests

Extract the letter eligibility predicate used by LevelView and test every
letter plus non-letter inputs. Verify the shared resolver accepts native
movement without an override, suppresses it on explicit unbind, and leaves
other actions unaffected. These are helper-level tests, not event-level
retail acceptance. C20 CI 48133143481 queued at inspection. No capability
or default routing change.

### Batch C22: candidate button/exec classification

The documented Fire effects are bFire held and Fire exec on press. Add
candidate complete-expression classification for those two commands,
including both candidate orders (runtime equivalence of order unverified).
Reject incomplete or extra effects and alias shadowing. Jump and duck need
aUp magnitude evidence; look needs speed evidence. No retail binding
inventory or runtime dispatch changes. Eight synthetic assertions added;
CI and retail validation pending.

### Batch C23: remaining candidate axis and button effects

Trace vm/vm_level.cpp: look uses 300 * kHeld; jump and duck use signed
300 * kHeld on aUp and bExtra1/bDuck. Extend candidate tables with signed
look and complete jump/duck expressions. These are runtime-derived
synthetic expressions, not verified retail command spelling or order.
Six assertions cover accepted effects and incorrect signs/speeds.
No new routing or capability enabled; build/style and retail tests pending.

### Batch C24: gated button and exec dispatch

Extend live candidate lookup to button expressions. Eligible experimental
letter presses capture jump/duck/fire ownership and feed shared digital
states; jump/fire exec runs once per new physical press unless explicitly
overridden. Existing reserved letters and non-letter controls retain legacy
routing. Three ownership assertions added. Short press held-state timing,
command order, retail equivalence and event-level tests remain open.
Default routing and native synchronization capability remain disabled.

### Batch C25: retain candidate button pulses until simulation advances

Return actual tick count from LevelPlay::advance (including fast-forward).
Latch experimental native digital presses until at least one tick executes;
clear on context reset or inactive gameplay. Existing callers may ignore
the return value. Pulses can span multiple ticks in one advance call;
exact one-tick consumption and event-level regression remain outstanding.
No default routing change. Build/style and retail validation pending.

### Batch C26: consume candidate pulses after the first tick

Add an optional synchronous first-tick callback to LevelPlay::advance,
including the fast-forward loop. LevelView clears native pulses and restores
physical held states after that tick without altering shared overrides.
Zero-tick frames retain pulses. Existing callers retain default behavior.
C25 CI 48137240744 queued at inspection. No new timing test harness yet;
compile/style and practical validation remain pending.

### Batch C27: shared pulse ownership regression coverage

Move candidate digital pulse state into NativeMovementOwners. Exercise
zero-tick repeated reads, consumption, overlapping physical owners,
non-digital rejection and context reset in synthetic unit assertions.
Runtime uses the same helper; callback integration itself remains untested.
C26 CI 48137961005 queued at inspection. No default routing change.

### Batch C28: effective native setting presence

Expose an optional-valued nativeInputSetting helper over the VM lookup.
Preserve missing versus explicitly empty values and keep legacy runtime
lookup behavior unchanged. Seven assertions cover existing, missing,
case-insensitive, saved-empty and reopened settings. Effective lookup
includes inheritance; it is not proof of target-local ownership or a
complete action snapshot. No adapter writes or capability enabled.
C27 CI 48140689405 queued at inspection; build/style tests pending.

### Batch C29: strict target-local input inventory

Read target User.ini Engine.Input entries separately from effective lookup.
Reject stale observations, unreadable storage, embedded NUL, duplicate
case-insensitive keys or repeated input sections, and malformed input
entries. Preserve caller output on failure; capture successful observation
for subsequent stale checks. Eight synthetic assertions added. This is
not a complete inherited inventory or action snapshot; no writes enabled.
Build/style and retail validation pending.

### Batch C30: effective inventory with source provenance

Reuse strict input inventory parsing across target User/System and installed
User/DefUser/system INIs, in legacy precedence order. Live VM entries win
and are marked without a file source, conservatively not target-local.
Missing installed package path is skipped rather than reading the working
directory. Nine assertions cover local and live precedence/provenance;
installed inheritance fixtures remain outstanding. No writes or capability
change. C29 CI 48141150151 queued at inspection; tests/style unverified.

### Batch C31: classify candidate inventory without claiming completeness

Group recognized eligible letter alternatives, record opaque/reserved keys
and explicit empty physical entries separately, skip alias metadata.
Do not synthesize empty action bindings from absent candidates. Seven
synthetic assertions cover alternatives, reserved and unknown keys,
empty physical entries and missing actions. This intermediate inventory
is not a coordinator BindingSnapshot: retail key coverage, alias proof,
ordering and completeness remain unresolved. No adapter writes enabled.

### Batch C32: gated candidate snapshot conversion

Convert eligible letter alternatives to shared key tokens only with an
explicit caller completeness assertion and no opaque entries. Reject
unknown actions, duplicate physical ownership and invalid binding lists.
Eight synthetic assertions; no production caller asserts completeness.
C31 CI 48150839048: all build/test jobs passed, style failed (four files
formatting, two static constant naming warnings). Rename constants here;
formatter unavailable locally, remaining style verification outstanding.

### Batch C33: reject non-roundtrippable INI writes

Reject embedded NUL, line breaks, malformed section/key delimiters and
trailing value spaces before staging. Reject existing files containing NUL
rather than silently truncating unrelated lines via fputs. Eleven synthetic
assertions cover rejection, retained live and reopened values and binary
file size preservation. This affects the general VM writer; trailing spaces
are rejected because the reader strips them. C32 CI 48158165817 in progress
at inspection; formatting and new tests remain unverified. Adapter staging
and rollback are still outstanding.

### Batch C34: stage candidate physical key replacements

Prepare a changed-key map without touching storage. Reuse an existing exact
expression rather than generating retail syntax. Reject reserved, missing,
occupied or opaque destinations, mixed expression templates and alternative
order that cannot round-trip through inventory enumeration. Eleven synthetic
assertions cover move, unbind, collisions and unchanged output on failure.
This helper does not establish completeness or authorize persistence;
provenance checks and batch rollback remain outstanding. C33 CI queued.

### Batch C35: transactional candidate staging

Release all requested action alternatives in the staged map before assigning
new keys. Preserve exact per-action expression templates, reject duplicate
destinations and unchanged-action collisions, verify each requested action
by reclassification, and publish only the final changed-key map. Single
replacement delegates to the batch helper. Eleven synthetic assertions
cover swaps, collisions, unchanged output and empty requests. No persistent
writes or completeness authorization. C34 CI 48158499742 queued at inspection.

### Batch C36: local-only persistent compare-and-apply boundary

Compare complete effective inventories including source provenance, reject
missing/inherited/live-only destinations and non-letter keys, and send all
changed local entries through one staged VM write. Nine synthetic assertions
cover stale expectations, rejected partial batches, persisted replacements
and preservation of unrelated entries. This intentionally excludes inherited
writes until exact rollback of local absence is available. No production
caller or adapter activation; post-write acknowledgement and rollback remain
outstanding. Existing live values after save are conservatively nonlocal.

### Batch C37: acknowledge saved input provenance

Track the source of successfully persisted live input values. Promote a live
entry to local only when strict file inventory readback matches its value and
recorded target source. Explicit runtime setConfig invalidates acknowledgement,
as does changing config folder. Nine synthetic assertions cover repeated
transactions and same-value unsaved overrides. C36 CI 48162321448 queued at
inspection. Exact rollback and adapter-level recovery remain outstanding;
no production activation.

### Batch C38: extract exact-byte replacement primitive

Factor the existing staged INI replacement into a reusable byte-oriented
operation, retaining expected existence/byte comparison before rename and
cache invalidation only after success. Forward writes still serialize CRLF
as before; the primitive can restore original bytes without normalization.
Existing writer regression fixtures cover the forward path. No rollback
caller yet, and the compare-to-rename race remains. C37 CI 48162919151
queued at inspection; build and formatting not locally verified.

### Batch C39: guarded local rollback checkpoint

Capture existing target bytes, input runtime overrides and saved sources,
then retain the acknowledged post-write inventory and byte observation.
Rollback requires matching target and effective state, restores exact bytes
and prior runtime state, and retains the checkpoint on failure. Eleven
synthetic assertions cover exact LF/comment restoration, nested rejection,
external edit rejection and checkpoint disposal. Local existing files only;
no crash recovery, no production adapter caller, and no post-write success
verification yet. C38 CI 48163680099 queued at inspection.

### Batch C40: verify transaction acknowledgement and retain recovery state

Verify exact persisted bytes and effective inventory after applying and
again before discarding a checkpoint. Failed verification returns false
with a pending checkpoint; callers must distinguish rejection from a write
requiring recovery using inputTransactionPending(). Commit refuses stale
state instead of silently discarding recovery information. Extend synthetic
fixtures with successful acknowledgement/commit and external edit rejection.
No production caller yet; crash recovery and coordinator integration remain
open. C39 CI 48164385726 queued at inspection.

### Batch C41: experimental adapter preflight boundary

Combine strict VM inventory, candidate snapshot coverage and coordinated
replacement staging into a reusable preflight object. Compare the complete
expected snapshot and reject nonlocal changed keys before publishing staged
outputs. No persistent write or production activation. Alias coverage is
caller-supplied and must be validated before actual adapter use. The shared
adapter interface still needs apply/rollback/recovery wiring and dedicated
preflight fixtures. Build and formatting not verified.

### Batch C42: experimental shared native adapter

Implement NativeBindingAdapter using strict preflight and VM transactions,
including readback, rollback and pending recovery rejection. Failed apply
attempts rollback before returning; failed restoration makes storage checks
fail so the coordinator can report recovery. Ten synthetic assertions cover
preflight, apply, rollback and incomplete coverage. The shared void finish
hook cannot propagate late commit failure to the current coordinator result;
this remains a blocker before activation. C41 CI 48166143911 queued at
inspection. No retail coverage or production activation.

### Batch C43: report late coordinator finalization failure

Add a backwards-compatible checked finalization hook that calls the existing
virtual finishTransaction and checks storage provenance afterwards. Both
adapters are finalized even if one fails. Since baseline persistence has
already succeeded and checkpoints may have been released, report recovery
required rather than attempting partial rollback. Six synthetic assertions
cover late failure on either side, both hooks running and retained baseline.
Existing Elite Force/AGE overrides need no signature changes. No crash
atomicity or production Unreal activation; CI/build/style not verified.

### Batch C44: qualify shared adapter action keys

The coordinator uses binding.<context>.<id>, while candidate classification
uses bare IDs. Accept shared Action declarations, translate snapshots at the
adapter boundary and reject unknown keys or ambiguous duplicate IDs. Update
synthetic adapter fixtures to use bindingKey and reject bare requests.
No production activation. Explicit unbind re-enrollment and alias provenance
remain open; build/style/CI not verified.

### Batch C45: retain observed local command templates for reassignment

Capture uniform target-local expressions at experimental preflight creation.
When an action is subsequently unbound, permit reassignment only with a
retained expression that still classifies as that action. No invented
commands or persistent template metadata. Eight synthetic assertions cover
unbind, commit, reassignment and rejection by a newly created adapter
without an observed template. Restart persistence and alias provenance
remain open; no production activation or verified build/style.

### Batch C46: conservative alias provenance gate

Recognize only canonical alias indices 0–63. Reject malformed alias keys
as opaque. Experimental preflight captures exact effective alias entries
including source provenance and rejects changed entries, supplied alias
maps and nonempty definitions until lossless alias parsing is established.
Six synthetic assertions cover empty metadata, supplied maps, live changes
and nonempty definitions. This deliberately narrows applicability; retail
alias parsing, restart-safe templates and production activation remain open.
C45 CI 48169277336 queued at inspection; build/style not verified.

### Batch C47: compilation and formatting recovery

CI 48170342493 failed Windows, Linux, standalone Unreal and style checks.
The Unreal fixture redeclared expected with an incompatible type. Rename
its input inventory variable without changing assertions. Apply clang-format
18 to all seven reported files; the full formatting check and layout-only
verification passed locally. Linux console configuration succeeded; full
build and test verification remains pending. No production activation or
functional change. Resume candidate alias work only after a green checkpoint.

C47 CI 48199245890 passed 19 jobs, zero failures, with macOS and commit
policy skipped. The recovery checkpoint is verified.

### Batch C48: strict observed alias inventory

Derive an expansion table from effective canonical alias entries rather
than accepting an unverified caller table. Accept only the command-first
form already recognized by LevelPlay::refreshInputAliases; preserve raw
entry values and provenance. Reject duplicate names ignoring case,
ambiguous fields, unsupported escapes and malformed definitions. Alias
references in physical bindings remain opaque, even when the expansion
looks representable. No runtime parser or production capability changes.
Synthetic fixtures cover accepted definitions, mismatched supplied maps,
stale definitions, duplicates, malformed fields, and persisted alias
preservation through a physical key reassignment and restart.
Linux reluva-tests rebuilt; all 117 non-gamedata tests passed. The 89
gamedata tests were not run because their tool and retail data were not
available in this build. Formatting, comments, headers and docs checks
passed; full CI pending. Retail alias coverage remains unverified.

### Batch C49: guard against irreversible loss of command templates

Reject clearing the final observed physical binding at the experimental
adapter boundary. The current transient template cache cannot restore an
action after reopening the VM, so allowing this write would misrepresent
restart-safe editing. No-op requests and nonempty replacements remain
supported. Keep the lower-level staging primitive unchanged for future
transactional durable provenance. Fixtures verify rejection before a
transaction starts, unchanged state on reopening and successful reassignment
with the exact expression retained across another restart. Full unbinding
requires durable, verified command provenance and remains open.
Linux reluva-tests rebuilt; 117 of 117 non-gamedata tests passed.
Full formatting, changed comments, license and documentation checks passed.
C48 CI 48204029784 remains in progress; this batch is held locally until
the previous checkpoint is verified.
Additional fixtures confirm a pre-existing unbound action permits no-op
requests without starting a transaction and rejects reassignment without
an observed expression. Rebuild, all 117 non-gamedata tests and formatting
passed again.

### Batch C50: local durable template inventory foundation

Reserve a Reluva-owned INI section, Reluva.InputTemplates, in the local
User.ini so future template updates can share the native write transaction
and its byte-exact rollback. Read stored expressions separately from
Engine.Input, normalize keys, reject duplicate keys and sections, and
reuse stale-file detection. An absent section yields an empty inventory.
This reader does not establish expression provenance or authorize writes;
C49's final-unbind guard remains active. Atomic metadata writes, validation
against observed expressions, and restart re-enrollment remain open.
Linux reluva-tests rebuilt, all 117 non-gamedata tests passed, and
formatting, comments, headers, docs and diff checks passed. Retail data
and Windows verification are outstanding.

C48 CI 48204029784 passed all 19 applicable jobs (two skipped).
C49 through C50 were published together at c52c472.

### Batch C50.1: atomic local template persistence

Extend the VM input transaction to accept observed command expressions
alongside physical key changes. Require a matching expression in a changed
local key, canonical action identifiers, and no conflicting stored
expression. Stage both sections in one file replacement, keeping metadata
out of the live script configuration overrides. Verify the persisted
template inventory along with the native inventory before acknowledgement;
the existing byte-exact rollback restores both sections. The VM boundary
does not establish action classification or authorize adapter unbinding.
Fixtures cover rejection, rollback to exact original bytes, commit and
reopen. Adapter enrollment and full restart-safe unbinding remain open.
Linux reluva-tests rebuilt and 117 non-gamedata tests passed. Formatting,
comments, headers, documentation and diff checks passed. C50 CI
48209459537 is in progress; C50.1 is held locally until it is verified.

### Batch C50.2: validate stored expressions at adapter enrollment

Capture local template inventory with the observed alias entries. Require
every stored action to belong to the candidate action set and its expression
to classify exactly against observed aliases. Reject disagreement with any
currently bound local expression, even when both classify to the same action.
Recheck inventory and classification during read and preflight. Reassignment
from an already unbound action may use the validated persisted expression;
the final-unbind guard remains active until adapter writes and rollback
are integrated. Stored metadata is not independent proof of retail origin.
Fixtures cover restart reassignment, stale metadata, wrong actions,
conflicting expressions and alias-dependent expressions.
Linux reluva-tests rebuilt; 117 non-gamedata tests passed. Formatting,
comments, headers, docs and diff checks passed. C50 CI remains in progress;
C50.1 and C50.2 are retained locally.

### Batch C50.3: preserve templates during final-key removal

Stage the exact observed expression when the last physical binding is
removed, alongside the key changes in a single VM transaction. Keep
pending template additions separate from the enrolled inventory until
commit. Discard additions on rollback, preserving existing metadata.
Synthetic fixtures cover initial unbind, rollback, commit, restart,
reassignment and rollback with an existing template. No production
activation or retail coverage claim. Linux reluva-tests rebuilt; all
117 non-gamedata tests passed. Formatting, comments, headers, docs and
diff checks passed. C50 CI 48209459537 remains in progress (18 successful,
one running, two skipped); C50.1 through C50.3 are retained locally.

### Batch C50.3.1: portable byte-exact fixture

C50.1 through C50.3 were published at 25f3243. CI 48215925978 reported
116 passed, one failed and 89 skipped Windows tests; the rollback fixture
compared binary bytes against a text-mode write. Commit 98b080a writes
the fixture in binary mode. Validation run 48220065035 passed.

### Batch C50.4: coordinator integration regressions

Reconstructed the unpublished coordinator coverage in 4caa1ba, 6992619
and d49d97e. Exercise the real target Config adapter, experimental Unreal
adapter and shared coordinator with synthetic files: launcher unbinding,
restart and rebinding, native-originated changes, divergent changes and
explicit native authority. Inject baseline-save rejection and check exact
CRLF rollback, template removal, baseline preservation and successful
retry. Local compilation was unavailable; CI validation remains pending.
No retail acceptance or production activation is claimed.

### Batch C51.1: consistent candidate action and letter validation

Commits 011da4c and 5264ee9 centralize the candidate letter restriction
and eleven supported action IDs across inventory, snapshot, adapter
and staging boundaries. Reject unsupported empty action requests and
reserved letters even in manually constructed snapshots. Synthetic
regressions exercise all 26 letters and unchanged output on rejection.
V, F, E, C and Q remain reserved. Special keys and runtime routing
verification remain outstanding. Local compilation was unavailable;
CI acceptance is pending. Production synchronization remains disabled.

### Batch C51.2a: shared key codec and special-key boundary

Use a single candidate key policy for physical event routing, normalized
INI names, shared binding tokens, inventory classification and staged
replacements. The allowlist remains the 21 unreserved letter keys;
the VM's lower-level local write boundary still accepts only letters.

The existing view sends arrows to the game's console before gameplay,
and suppresses gameplay while the menu is visible. Space has both a
held fallback and a press-time Jump path. Both physical Ctrl keys map
to the same console code and hold Fire, with separate release ownership.
Shift modifies viewer speed; Enter, Escape, digits and function keys
have distinct viewer or script paths. Shared binding names and modifier
chords do not establish the native INI spelling or equivalence of
these keys. Keep nonempty special entries opaque and empty destinations
ineligible. Do not extend routing until the relevant native key names,
ownership and press/release behavior have been verified.

Synthetic regressions cover the letter round trip, special physical
keys, candidate snapshot and stage rejection, valid shared chords,
real adapter rejection without a pending write, and VM transaction
rejection. A nonempty unsupported native entry blocks enrollment even
when its expression is otherwise recognized.

Full Linux build succeeded; all 117 non-gamedata tests passed, including
the published C50.4/C51.1 regressions. Formatting, comments, split-member,
license, documentation and diff checks passed. Direct clang-tidy 18 on
the changed translation units found no warnings in changed files (one
existing warning in common/system.h); the run-clang-tidy wrapper was
unavailable. The intermediate CI runs after 98b080a were cancelled and
48223307317 was queued at the start of this batch. Windows and retail
validation remain outstanding. Production synchronization stays disabled.

C51.2a CI 48224264264 passed all 19 applicable jobs, including Windows,
Linux and standalone Unreal; macOS and commit checks were skipped.

### Batch C51.2b: observed console key names

The existing KEYNAME console command resolves the first KeyEvent parameter's
enum from Engine.Console, stripping the optional IK_ prefix. Extract that
lookup so candidate coverage can use the same observed names rather than
guessing INI spelling. Synthetic metadata exercises indices 17, 32 and
37–40, prefix handling, absent metadata and invalid indices. The fixture
names are deliberately invented and are not retail evidence. No codec,
storage allowlist or runtime routing expansion is enabled. The next step
is to compare observed names and effective INI entries, and separately
verify menu precedence and shared Ctrl ownership.
Linux reluva-tests rebuilt and all 117 non-gamedata tests passed.
Formatting, comments, license, documentation and diff checks passed;
full static analysis and Windows CI remain pending.

### Batch C51.2c: corroborate observed names against effective settings

Require the six console indices for Ctrl, Space and arrows to resolve
to distinct, normalized input names present in the effective inventory.
Reject absent entries, invalid names and collisions with other byte
enum indices; preserve output on rejection. Explicit empty entries are
observations, not inferred missing bindings. Live and inherited values
can provide naming evidence but do not authorize local writes.
Synthetic fixtures exercise missing and empty entries, duplicate names,
local INI observations and stale-file rejection. Ctrl remains a single
console index, not proof of two independent native bindings.
No allowlist or production activation change. C51.2b CI 48348713994
was queued at inspection.

Linux reluva-tests rebuilt; all 117 non-gamedata tests passed.
Formatting, comments, headers, documentation and diff checks passed.
Full static analysis and Windows validation remain pending.

### Batch C51.2d: physical console key ownership

Keep one logical console key pressed until its last physical owner releases.
This covers paired modifiers and Enter variants that map to the same
console index. Preserve ownership across menus and free camera transitions;
release on physical key-up even in the free camera, and flush all owners
on focus loss or stopping play. Keep the first press's consumption result
for subsequent owners. Synthetic regressions cover overlapping Ctrl keys,
consumed arrows, duplicate presses, focus cleanup and stale releases.
C51.2c CI 48349969676 completed successfully. The special-key candidate
allowlist and production synchronization remain unchanged; retail menu
and gameplay acceptance remains outstanding.
Linux reluva-tests rebuilt; all 117 non-gamedata tests passed. Formatting,
comments, license, documentation and diff checks passed. Local clang-tidy
and split-member checks were unavailable; CI validation remains pending.

### Batch C51.2e: fallback press and context boundary

Separate gameplay context eligibility from shared binding configuration so
standalone fallback input also respects pause, windows, menus and letterbox.
Ignore repeat key-down events on fallback routes: a repeat must not restore
an owner cleared at a context boundary. Space and Ctrl/F issue their
press-time commands only in gameplay, with no explicit shared override
and no existing physical owner. Arrow repeats cannot fall through from
console handling to establish a new fallback movement owner. Clear held
fallback state when gameplay is suspended, including standalone play.
Existing script-specific digit, function and Escape paths are unchanged.
Extend the ownership fixture to check presence and cleanup; this is not
an end-to-end retail event test. C51.2d CI 48359743649 passed.
The candidate allowlist still excludes special
keys and production sync remains disabled. Actual retail menu and
press/release behavior still needs acceptance.
Linux reluva-tests rebuilt and all 117 non-gamedata tests passed.
Formatting, comments, license, documentation and diff checks passed.
Local clang-tidy and split-member checks were unavailable; CI pending.

### Batch C51.2f: console precedence and shared event sequences

Route console key presses before offering them to the shared gameplay
resolver, and exclude consumed presses and auto-repeat from its key
state. Keep release observation independent of console consumption.
Retain menu arrow and Enter consumption even when the HUD returns false.
Synthetic event sequences exercise Space taps and pulses, overlapping
Ctrl alternatives, consumed arrow presses, explicit shared overrides,
suspension, repeat rejection and rearming after physical release.
These fixtures test the shared resolver and console ownership, not the
retail HUD. No key allowlist expansion or production sync activation.
C51.2e CI 48369150757 was still running during inspection.
Linux reluva-tests rebuilt; all 117 non-gamedata tests passed.
Formatting, comments, license, documentation and diff checks passed.
Local static analysis and split-member checks remain unavailable.

### Batch C51.2g: observation-gated special-key codec

Add a read-only translation between corroborated native INI names,
physical Space and arrow keys and exact shared tokens. Require all six
observations, reject malformed or duplicate names, and retain the last
accepted mapping on rejection. The console's single Ctrl index cannot
represent two independent shared Ctrl bindings, so it remains evidence
only. Chords and guessed native spellings are excluded. Synthetic tests
exercise the five round trips and unchanged production letter policy.
The codec is not connected to runtime routing or configuration writes.
C51.2f CI 48370586302 passed; retail acceptance remains outstanding.
Linux reluva-tests rebuilt; all 117 non-gamedata tests passed.
Formatting, comments, license, documentation and diff checks passed.
Local static analysis and split-member checks remain unavailable.

### Batch C51.2h: read-only special-key inventory

Re-observe console names and effective INI settings before classifying
special keys. Report recognized exact action expressions by shared token,
explicit empty entries by token and opaque entries by normalized native
name (including Ctrl). Reject incomplete or stale evidence without
replacing the diagnostic output. Keep this result separate from the
writable candidate inventory and snapshot APIs. Fixtures cover recognized
Space and arrow expressions, opaque expressions, explicit empties,
ambiguous Ctrl, stale files and unchanged staging output on rejection.
No transaction is opened by diagnostics. C51.2g CI 48403951937 passed.
The production allowlist and synchronization remain unchanged.
Linux reluva-tests rebuilt; all 117 non-gamedata tests passed.
Formatting, comments, license, documentation and diff checks passed.
Local static analysis and split-member checks remain unavailable.

### Batch C51.2i: reversible special-key dry-run move

Stage a single recognized exact expression from one observed special key
to another explicitly empty special key. Require fresh matching console
names and complete effective inventory, two local entries sharing a
source, and no pending transaction. Reject occupied destinations, opaque
expressions, unsupported tokens and ambiguous Ctrl. Preserve output on
rejection. Return forward and inverse value maps without writing files.
Synthetic local fixtures verify the plan and unchanged file bytes when
the existing VM letter-only transaction boundary refuses the plan.
This is value-level reversal only; actual special-key transaction rollback
and runtime routing remain outstanding. C51.2h CI 48413109240 passed.
Production synchronization remains disabled.
Linux reluva-tests rebuilt; all 117 non-gamedata tests passed.
Formatting, comments, license, documentation and diff checks passed.
Local static analysis and split-member checks remain unavailable.

### Batch C51.2j: experimental special-key transaction

Exercise an actual single observed special-key move through the VM's
existing transaction checkpoint, using a test-only entry point that
revalidates console evidence and the effective inventory before writing.
The normal public transaction and compare-and-write methods retain the
letter-only boundary. The experimental path accepts only the internally
staged move, not arbitrary changes or template writes. Synthetic tests
verify pending readback, exact byte restoration on rollback, commit and
reopen persistence, and rejection of occupied targets, pending moves
and stale inventory or file evidence. C51.2i CI 48417728483 passed.
Production routing and synchronization remain unchanged; retail
acceptance and ambiguous Ctrl remain outstanding.
Linux reluva-tests rebuilt; all 117 non-gamedata tests passed.
Formatting, comments, license, documentation and diff checks passed.
Local static analysis and split-member checks remain unavailable.

### Batch C51.2k: experimental special-key runtime routing

Add an independent, default-off view routing switch. On a fresh gameplay
press after console and explicit shared-binding reservation checks,
revalidate console observations and the effective settings and classify
the exact expression without aliases. An explicit empty key is captured
without an action, so a moved-from key cannot trigger its hardcoded
fallback. Opaque or uncorroborated keys retain fallback handling.
Use the existing physical owner, release, context reset and digital
pulse machinery; explicit shared action overrides retain precedence.
Synthetic transaction fixtures exercise routing the moved action to
the destination, suppressing the vacated key, releasing both owners
and restoring the original routing on rollback. Ctrl and opaque
expressions remain outside experimental routing. No production
activation or retail event-loop acceptance is claimed.
C51.2j CI 48444192014 was still running during inspection.
Linux reluva-tests rebuilt; all 117 non-gamedata tests passed.
Formatting, comments, license, documentation and diff checks passed.
Local static analysis and split-member checks remain unavailable.

### Batch C51.2l: alias-aware special-key classification

Review of C51.2k: press-time routing and move staging classified special
keys with an empty alias table, while letter routing, the candidate
inventory and pressKey use the effective definitions. A defined Jump or
Fire alias replaces that exec segment when pressKey expands the binding,
so routing could report jump for a binding the game dispatches otherwise.
Routing, staging and the diagnostic inventory now read the alias entries
back with the effective settings, reject unparseable definitions and
reject a supplied table that disagrees. Extract LevelView's gameplay
press routing into NativeMovementOwners::routePress and drive it in the
fixtures: execution and pulses, repeats, explicit empty capture, opaque
fallthrough, shared override precedence, aliased Jump and the move and
rollback sequence. The new alias checks fail against C51.2k. C51.2k CI
48445026513 passed. Linux build and all non-gamedata tests passed;
formatting, comments and changed-file clang-tidy report nothing new.
Production synchronization remains disabled; retail acceptance and the
hardcoded E, C/Q and Ctrl/F fallbacks after a move remain open.
