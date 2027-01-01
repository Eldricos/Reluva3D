# Reluva: integrated mod and content system

Status: Phases 1 to 9 accepted, the last on 2026-12-23: the shared
layer (R1 to R8), the launcher's Mods window, the launch path, official
releases, engine adapters, advanced content, more games, the
launcher's windows tested, and main's library features under a
profile. Every game Reluva plays but Birth of the Federation and New
Worlds loads mods through it, passes the adapter obligation checks on
synthetic data, and has run mod profiles with the real game. A mod's
game code runs only after the player agrees to it at launch, and each
profile has its own save folder. Code: `src/common/content_*`,
`src/common/mod_*`, `src/common/sha256.*` and the managed save paths
in `src/common/config.*`.

## What it is

A shared content system for the launcher, native engines, hosted games
and data viewers. One base installation can supply several official
releases and mod configurations without overwriting game files. The
Reluva Mod System (RMS) decides what each launch may see, records
where every visible resource comes from, and keeps everything a game
writes apart from its read-only sources.

| File | What it holds |
|---|---|
| `content_names.h`, `content_limits.h` | Identifier and logical resource name rules, shared limits |
| `content_storage.h` | Storage roots, writable categories, protected source roots, save migration and receipts |
| `config.h`, `config.cpp` | Strict managed INI files with locked, recoverable saves (`saveRecoverableDetailed`) |
| `content_identity.h` | Random local identities and `LocalModRegistry`, the record of installed mod copies |
| `mod_catalog.h`, `mod_directory_archive.h` | Mod discovery, `reluva.mod.ini`, registered copy selection, version and order advice |
| `content_profile.h` | Profiles, their lifecycle, official release graphs, compatibility review and `ContentLaunchPlan` |
| `content_transfer.h` | Portable profile export, import drafts and reference inventories |
| `content_stack.h`, `content_mount.h` | `ContentStack` layered resources, `ContentContainers` archive members, mounting a plan |
| `content_read.h` | Bounded, link-refusing reads of source files |
| `content_write.h`, `content_copy.h` | Checked writes, copy-on-write overlay, derived cache and transformations |
| `content_authorization.h` | Consent for mod-supplied guest code: `ContentExecutableReview` |
| `content_manager.h` | `ContentManager`: one target's mods and profiles as the launcher edits them |
| `content_provenance.h` | Where each registered mod came from: its packages, the browser's download mark and the player's note |
| `content_signature.h` | Checking packages' minisign and SSH signatures, signing them, and each mod's pinned signer |
| `sha256.h` | SHA-256 for content identities |

## What Reluva supports

All of the following is the shared layer, tested with synthetic data
(`tests/common/content_*.cpp`, `tests/common/mod_*.cpp`). An engine
claims RMS support only once its adapter passes the acceptance checks
in [Adapter obligations](#adapter-obligations), as those of the games
in [Phase 6 status](#phase-6-status) (P6.10) and
[Phase 7 status](#phase-7-status) (P7.9) do, and as Phase 8's
acceptance holds them again (P8.7), and Phase 9's (P9.7).

- **Storage:** platform roots, separate save, settings, redirected,
  cache and session folders per target, profile and engine-defined
  save namespace; writable folders are checked to lie outside every
  protected source.
- **Persistence:** strict UTF-8 managed INI files, a previous good
  generation, writer locks, revisions, interrupted-save recovery and
  quarantine of damaged files.
- **Mods:** a registry of installed copies with stable local IDs,
  per-copy discovery diagnostics, optional `reluva.mod.ini`, package
  versions, dependencies, conflicts and suggested order; a mod's .zip
  package unpacked, checked and bounded, into Reluva's own folder;
  identical files in Reluva's own folders sharing their disk blocks;
  where each mod came from, each fact marked as certain or a claim;
  packages' minisign and SSH signatures checked, and a change of signer
  warned about.
- **Profiles:** dedicated profile files with stable IDs, explicit
  vanilla, migration from the old embedded keys, rename, duplicate,
  retire, portable export and import drafts.
- **Resolution:** a trusted official release graph, structured game
  compatibility with session-scoped warning consent, native mod
  eligibility and a frozen `ContentLaunchPlan`.
- **Resources:** last-layer-wins lookup, file and subtree whiteouts,
  merged enumeration and attributes, archive-member containers,
  provenance and overlap reports, a profile's per-resource choice of
  who supplies a file, bounded streaming reads.
- **Writes:** exclusive creation, checked replacement, a copy-on-write
  overlay with virtual create, delete, rename and edit mappings.
- **Integrity:** SHA-256 identities of layers and members, cache keys
  bound to exact inputs and configuration, verified derived-cache
  publication and receipts, bounded verified transformations.
- **Executable consent:** one-time reviews for mod-supplied guest code
  loads and guest code modifications; host-native code is always
  refused.
- **Scripts:** a mod's Lua 5.4 script, run in Reluva's own sandbox at
  the level the player allows (its files, or its files and its
  settings), within limits each engine sets
  ([Phase 6 status](#phase-6-status), P6.8).

- **Launcher Mods window (Phase 2, in progress):** add mod folders
  and packages,
  create, rename, duplicate, retire and select profiles, enable,
  reorder and pick a native mod, choose the release a profile plays
  from the game's stored official layers, and see which files several
  enabled mods supply. See [Phase 2 status](#phase-2-status) and
  [Phase 4 status](#phase-4-status).

Not done: what Phase 9's acceptance carries forward
([Phase 9 status](#phase-9-status), P9.7), but And Then There Were
None under a profile, since done
([below](#and-then-there-were-none-under-a-profile)).

## How it works

### Requirements

- Base game files and installed mod sources are read-only to this
  system. Writes go to isolated profile storage; generated files go
  to a separate disposable cache.
- Discover immediate subfolders of a per-game mod root. A custom root
  is allowed. Use the folder name by default; optional metadata may
  override it. Native descriptions can be displayed separately.
- Separate stable game identity, installation identity, official
  release identity and profile identity. Store enabled content and
  order per target/profile, never as inherited engine-wide settings.
- Community overlays load in user order, last applicable layer wins.
  Official content follows validated release dependencies, not free
  ordering. A virtual deletion hides lower-layer entries, including
  in enumeration.
- Reluva is the authority for availability. Native menus may activate
  or deactivate only enabled native mods. They cannot change RMS
  enablement, order or profiles. Filter both discovery and every
  activation/mount path, including console, config and network paths.
  Keep native primary mods distinct from stackable overlays.
- Apply configuration changes at launch or a supported native restart,
  not by arbitrary live mutation. Keep vanilla behaviour unchanged.
- Validate paths, reject traversal, absolute paths and unsafe links,
  bound archive extraction, and require explicit permission for code.
  Guest execution is not a security sandbox.

### Content types and resolution

Base, official patch, official expansion, official bonus content,
community overlay, native mod, compatibility patch and optional Reluva
enhancement share one resolution model (`ContentKind`). A translation
pack is a kind too, kept in the library as mods are but never mounted:
a profile chooses it as its language
([translation.md](translation.md#a-profiles-language)). Only the
official importer establishes trusted official identity; a manifest
cannot grant it.

Official dependencies resolve first and fix the effective release.
Community compatibility is checked against that release, then the
native primary mod is selected and compatible overlays are applied in
order. Save and settings namespaces stay apart from immutable
resources. A profile records enabled IDs, order, native selection and
official configuration. Missing IDs are reported, never silently
replaced. Several profiles may share base and mod data.

### Accepted design decisions

The project owner accepted these decisions (groups A to H) as the
system's requirements. The ID is used by commits and tests.

| ID | Decision |
|---|---|
| A1–A2 | Dedicated INI profile files; stable profile IDs separate from editable display names |
| A3 | Explicit vanilla; a missing or damaged selected profile is an error, not vanilla |
| A4 | Atomic saves, one previous good generation, explicit recovery |
| A5 | Saves isolated per target/profile with engine-defined compatibility namespaces |
| B1–B2 | Local installation IDs separate from package IDs and folders; shared per-game libraries with managed, external and native roots |
| B3 | Per-mod diagnostics; one bad mod does not block unrelated mods |
| B4–B6 | Optional versioned `reluva.mod.ini`, UTF-8, 64 KiB; extensible required capabilities; canonical ASCII IDs |
| C1–C2 | Dependency-aware user order; version constraints the user may override with a warning |
| C3–C4 | Trusted official release graph; only verified reconstructable configurations are offered |
| C5–C6 | Structured compatibility with warned override; transactional activation that keeps the last valid plan |
| D1–D3 | RMS alone decides native availability; disabled content is invisible, not merely blocked; inactive alternatives judged independently |
| D4–D7 | Transactional native restarts; native archive order kept; every activation path authorized; network sessions isolated |
| E1–E3 | Later community mods win; file and directory whiteouts; strict namespace collisions |
| E4–E5 | Both virtual archive members and generated archives, each engine using what it supports; reuse existing archive readers |
| E6–E7 | Overlap reports and optional per-resource choice; transformations only from verified read-only inputs |
| F1–F3 | Sources never written at run time; copy-on-write; separate writable categories |
| F4–F5 | Conservative link rules; resource budgets set by each engine, not one universal cap |
| F6–F7 | One guest filesystem policy for interpreter and JIT; containment checked at each operation |
| G1–G2 | Purpose-specific SHA-256 identities, native checksums untouched; dependency-bound cache invalidation |
| G3–G4 | Executable permission bound to the installed version and bytes, guest and host-native kept apart; verified guest code patches with JIT invalidation |
| G5–G8 | Restricted capability scripting later; RMS metadata isolated; mandatory fixes separate from optional enhancements; local-first package management |
| H1–H8 | Dependency-ordered work, shared scope only, compliance pass, permanent regression tests, cross-platform checks, focused docs, preserved history, formal acceptance gates |

Disabling a composite mod disables every part of it: files, archive
members, scripts, patches and anything generated or copied from it.
The design is VFS-first: enabled mods are read in place from their
read-only sources, never copied into a cache to activate them. Bytes
are materialized only where an engine needs a physical file, a
transformation produces output, or copy-on-write records a game write.

### Cross-cutting invariants

- Disabled means zero contribution from every component, including
  cached and writable derivatives. Resources independently supplied
  by the base or an enabled layer remain.
- No source file is written at run time. Containment is checked at
  each operation, against a complete protected-root inventory the
  adapter supplies.
- Every failed operation leaves its outputs and the previous state
  unchanged, or reports exactly what it left behind (a retained
  stage, an incomplete file) for explicit recovery.
- Overrides cover community version, patch and expansion requirements
  only. They never bypass executable consent, source verification or
  safety limits, and never invent official data.
- Saved profiles, pending edits and active plans are distinct. Native
  selections are session-only unless RMS explicitly remembers them.
- Callers serialize filesystem changes. Each guarantee is an
  observation under that rule, not protection against a hostile
  process changing files concurrently.

### Storage and persistence

`contentStorageRootsFromPreference` adapts the platform preference
folder; `src/base/main.cpp` uses it for `reluva.ini`, the log and game
folders, which stay where they were. `contentManagementPaths` derives
the registry, profiles, transactions, recovery and log paths under
`rms/`. `contentWritablePaths` derives the five writable categories
for one target, profile, save namespace and session. Temporary vanilla
always gets a fresh session root. `prepareContentWritablePaths` creates
them only outside every `ProtectedContentRoot`, refusing links,
reparse points and filesystem identities shared with a protected root.

Managed files use `Config`'s strict loader: UTF-8 with an optional BOM,
no duplicate sections or keys, a 4 MiB limit. `saveRecoverableDetailed`
takes a sibling lock directory, compares the file with the last loaded
snapshot, writes an intent and a same-directory stage, keeps the
previous generation and reports `kCommitted`, `kFailed`,
`kRecoveryRequired` or `kUncertain`. Interrupted transactions are
reconciled explicitly; damaged files are quarantined, never
overwritten. Durability is bounded: interruption of this process is
covered, power loss in general is not. Legacy `Config::load` and
`save` are unchanged.

A replaced file keeps its access rules. On Windows, `ReplaceFileW`
keeps the private stage's explicit rules and adds the folder's
inherited ones, so a file that only inherited its access, as
`reluva.ini` does after the launcher's ordinary `save`, is set back to
inherit only before the rules are compared. Any other difference still
requires recovery (the `managed save of a plain file` case).

Saves move into the new layout only by explicit migration: the source
is inventoried, copied with private permissions and checked again
before publication. An optional completion receipt keeps the exact
published bytes, within a bounded evidence budget, as proof.

### Identities, registry and discovery

IDs are 32 lowercase hex digits from the random source, with a bounded
retry on collision. `LocalModRegistry` records each installed copy:
local ID, game, optional package ID, canonical folder and last-known
metadata. Two copies of one package stay distinct. A missing folder
keeps its record; relocation and removal are explicit and removal
first checks every profile and draft that refers to the copy.

`inspectRegisteredMods` observes each registered copy with bounded
enumeration and gives each its own diagnostic (available, missing,
unsafe), so one bad copy does not hide the others. `reluva.mod.ini`
schema 1 has `id`, `name`, `version`, `author`, `description`, `type`
and optional compatibility, dependency, conflict and order sections;
`type=translation` adds a `[translation]` section naming its language.
Unknown ordinary keys are ignored; a nonempty `required_features`
fails closed.

RMS keeps two kinds of name for itself (`isContentManagementName`):
the root `reluva.mod.ini` and any path component starting
`.rms-stage-`. Whichever layer or container lists them, they are absent
from lookup, enumeration, histories, conflicts and identities, cannot be
whited out, written or reviewed as code, and cannot name a container. A
nested `reluva.mod.ini` is an ordinary resource. A game's own file in
those names would be hidden too; none is known.
`selectRegisteredModCopies`, `inspectRegisteredModVersions`,
`inspectRegisteredModAdvice` and `suggestRegisteredModOrder` choose
exact copies and report version mismatches, conflicts and a stable
suggested order; nothing is enabled or reordered without the user.

### Profiles and transfer

A stored profile is a schema-1 INI file under the target's profile
folder with a target ID, profile ID, display name, choices and an
opaque revision; every save gets a new revision and stale writers are
refused. The target's entry in `reluva.ini` names the selected profile:
no entry is first run, an empty one is explicit vanilla, a named but
missing or damaged profile is an error. Older embedded `content.*`
keys migrate explicitly, keeping the old keys for rollback.

`exportContentProfile` writes package references, versions, official
choices and the native slot, never local paths, target IDs, saves or
permissions. Import builds a persistent draft; every reference must be
mapped to an explicit local copy before the draft becomes a profile
with a fresh ID or updates an existing one. A finished or discarded
draft is deleted with `deleteContentImportDraft`, previous generation
first, so the mods it named are no longer in use; an open or retained
draft, or one with an unreconciled save, can't be deleted.

### Resolution and launch plans

`OfficialReleaseGraph` holds incremental, cumulative and branching
releases with their editions and languages; `proposeOfficialConfiguration`
offers only configurations the installation evidence can reconstruct.
`prepareInstalledGroupReview` checks each enabled copy against
`EffectiveGameCompatibility` (engine, game, release, edition, language,
components, capabilities) and marks findings as warnings or blocks.
Warnings need explicit consent, scoped to the target, profile,
revision and session in `ContentReviewScope`.

`resolveInstalledContent` and `resolveInstalledNativeContent` fill a
`ContentLaunchPlan`; only the resolvers can. It freezes the official
layers, the mounted mods in priority order, the selected native mod
and the reasons other native alternatives are ineligible.
`selectNativeContent` switches the native mod from the plan's own
frozen choices for a native restart. A failed resolution leaves the
previous plan unchanged.

### Resources and containers

`ContentStack` holds ordered layers (base, then official, then mods).
Each layer's name index is frozen and validated when it is added:
duplicate layer IDs, unsafe names and ambiguous file/directory
collisions are refused, and the stack is unchanged on failure.
Whiteouts remove a file, or a whole subtree when written with a
trailing `/`. Lookup, `list`, `attributes` and `listDirectory` share one
visible index; directories are implicit. `history` gives every
contribution to a name, with optional byte comparison; `conflicts`
lists overlaps. Successful changes to a stack invalidate its readers
and reviews.

`mountLooseContent` builds a stack from a plan; disabled and inactive
native mods contribute nothing. `mountContentContainers` builds one
member stack per logical container (`pak/textures.pk3`) from archive
readers the adapter supplies, accepting only origins in the plan.

### Reads, writes and copy-on-write

Every read is bounded by a `ContentReadBudget` the engine sets: a
per-read chunk and a total. `readContentFile` and `openContentReader`
open each path component without following links on POSIX and through
retained handles on Windows, and refuse hard-linked files. Unsupported
readers refuse rather than fall back to whole-file reads.

`createContentFile` creates exclusively; `replaceContentFile` replaces
only if the current bytes match, staging beside the file and keeping
the stage if publication fails; `publishNewContentFile` publishes a
verified new file without replacing anything. `ContentCopyIndex` is
the copy-on-write overlay: it records which authorized source each
redirected copy came from, merges redirected and source entries, and
supports virtual create, delete, subtree delete, rename and bounded
edit mappings with versioned recovery receipts. A configuration change
revokes the whole index, so a disabled mod cannot return through its
copies.

### Integrity and the derived cache

`ContentStack::integrityFingerprint` and `memberIntegrity` are SHA-256
identities in their own versioned, length-framed domains: purpose,
layer ID and kind, normalized name and bytes, read under the budget.
`fingerprint` (MD5) stays for existing callers; native checksums and
game detection are unchanged.

`contentCacheKey` binds target, release, adapter version,
transformation and its version, output role, options and the ordered
input identities. `publishDerivedCache` resolves the current inputs
before staging and again before publication, checks the output against
a digest from trusted evidence, and never replaces an existing entry.
`readDerivedCache` returns bytes only if the inputs still match and the
bytes have the expected digest. `RMS-cache-1` receipts record key,
digest and length; `readReceiptedCache` requires one that matches
independently kept evidence. A receipt is not self-authenticating.

### Transformations

A `ContentTransformRequest` names the ordered visible inputs and their
expected origins, the input budget, an output limit, and the exact
size and SHA-256 of the output from trusted evidence.
`executeContentTransform` captures owned input snapshots, checks their
identities against the request, runs the trusted in-process adapter
with no paths, collects output in an append-only `ContentTransformOutput`
that refuses overflow permanently, verifies size and digest, and
publishes through `publishDerivedCache`. Any failure publishes nothing
and keeps an existing entry. Receipt publication is a separate call.
This is a contract for trusted adapter code, not a sandbox.

### Executable consent

`ContentExecutableReview` is the consent step for code a mod supplies.
The engine adapter classifies the resource and asks for one operation:

- **Guest load** (`guest-code-load`): code the guest runs as it is.
- **Guest modification** (`guest-code-modify`): a mod resource that
  changes an engine-named executable target, such as the game's
  program. The review binds the target's winning origin, digest and
  identity beside the mod resource.
- **Script** (`content-script`): a mod's Lua script, which runs in
  Reluva's sandbox rather than as the game's code (P6.8).
- **Host native**: always refused.

`inspect` captures the evidence to show the user: the mod's freshly
observed installed version, the SHA-256 of the exact bytes, the
target's origin and digest for a modification, the whole reviewed
group, official configuration, native choice and scope. It works on
the loose stack or on a member of a logical container. The adapter
must list the operation among its capabilities; a capability says the
adapter supports it, not that the user allowed it.

After the user agrees, `confirm` (load) or `confirmModification`
re-captures everything and compares. It returns owned bytes only if
nothing changed, then the review is used up; the caller runs those
bytes and never reopens the path. A modification's output goes only
through `executeContentModification`: the transformation must declare
exactly the confirmed inputs, their identities are checked again
against the stack, and the output must match trusted size and digest
evidence before it reaches the derived cache. The target itself is
never replaced.

A review is refused or ends when:

- the mod is not a selected, mounted copy with an observed version;
- the name is a manifest or staging name, or the bytes are empty;
- a load names a target, or a modification lacks one, targets its own
  resource or names a target that is not visible;
- the budget cannot cover the code and the target together;
- the stack or container it came from is remounted;
- the plan's group, scope (including the session token), official
  configuration, native choice, version or bytes differ;
- it is confirmed, or `revoke` is called.

Ending a session is done by issuing a new session token: every review
from the old scope then fails. No manifest, imported profile or cache
receipt can grant consent, and consent is not stored between sessions.

### Enhancements and session policy

Mandatory engine fixes are engine code: they are never a content layer
and cannot be switched off. Optional enhancements are a content kind
(`kEnhancement`) that only Reluva supplies: a community manifest
cannot declare it, and the generic loose mount refuses it, as it does
native mods, so each needs its engine's adapter.

Everything a user agrees to during a launch lasts for that session
only: compatibility warning consent, executable consent and native
selections all carry the scope's session token. Native switches use
the plan's frozen choices and never change the saved profile. Nothing
from a network session changes a profile without an explicit RMS
action.

### Adapter obligations

These belong to each engine's adapter, not to the shared layer:

| Phase | Required enforcement |
|---|---|
| 2: Launcher | Own target/profile identity, use the managed save APIs, show diagnostics, apply changes only at launch |
| 3: Native id Tech 3 | Filter native discovery and every activation path, bind the plan to the installation, check restart mounts and pure-server rules |
| 4: Official content | Verify imported releases and patch data; never trust community metadata as official |
| 5: Rebuilt and guest engines | Route reads, enumeration, writes, deletes, renames, mappings and executable loads through RMS; supply complete protected roots and budgets |
| 6: Advanced content | Generated archives, guest code patches with JIT invalidation, scripting, per-resource choices |

An adapter is accepted only with: identical behaviour when RMS is off;
disabled content absent from every access path, derived files
included; source bytes unchanged after a run; coherent enumeration;
writes contained; executable bytes obtained only through a confirmed
review.

### Phase 1 status

Phase 1 was split into rounds R1 to R8, each closed by the owner's
acceptance.

| Round | Scope | State |
|---|---|---|
| R1 | Persistence, identities, profiles, storage, transfer | Accepted 2026-12-05 |
| R2 | Discovery, metadata, protected inventory | Accepted 2026-12-06 |
| R3 | Versions, order, official graph, compatibility, native eligibility | Accepted 2026-12-08 |
| R4 | Layered resources, whiteouts, containers, provenance | Accepted 2026-12-08 |
| R5 | Budgets, streaming, writable categories, copy-on-write | Accepted 2026-12-08 |
| R6 | Integrity and capabilities | Accepted 2026-12-10 |
| R7 | Compliance: style tools, docs, commit history | Accepted 2026-12-10 |
| R8 | Full platform verification and owner acceptance | Accepted 2026-12-10 |

| R6 batch | Scope | State |
|---|---|---|
| R6.1 | SHA-256 content identities | Accepted 2026-12-10 |
| R6.2 | Dependency-bound cache keys, publication, receipts | Accepted 2026-12-10 |
| R6.3 | Transformation contracts | Accepted 2026-12-10 |
| R6.4 | Executable consent | Accepted 2026-12-10 |
| R6.5 | Metadata isolation, mandatory/optional classification, session policy | Accepted 2026-12-10 |
| R6.6 | Consolidated verification and owner acceptance | Accepted 2026-12-10 |

R6.3's exit checks are covered by the `verified transformation
execution`, `bounded transformation contract` and `verified cache
publication` cases: inputs over budget, disabled origins, adapter
failure, output overflow, wrong size or digest, empty output, and an
existing entry kept after a failure. R6.4's are covered by
`registered executable authorization`, `authorized guest code
modification` and `container executable authorization`; R6.5's by
`reserved root metadata`, `reserved management names`, `authorized
archive containers` and `adapter-only content kinds`.

R7 is the `common/content-mod-system-integration` branch: the work
squashed into one commit per round, each holding exactly the tree that
round closed with, every commit signed off, and `tools/check-commits.py`
clean against `main`. Every style tool passes on the whole branch.
R8's full CI run passed on it (see [Sources and checks](#sources-and-checks)).

Open boundaries carried forward: macOS has not been run (no runner);
privileged Windows SACL preservation is unverified.

### Phase 2 status

The launcher shows a **Mods...** button for the selected game once
`main.cpp` gives it the storage roots (the data viewer doesn't, so it
has none). The window it opens is drawn by `src/gui/launcher.cpp` and
edits through `ContentManager`:

- Each change reloads `reluva.ini` strictly, applies one checked
  operation and saves it recoverably. The launcher's own `Config` is
  saved the old way, rewriting the whole file, so after each change it
  takes the target's `content.*` keys with `syncTo`; without that its
  next save would drop them (the `launcher configuration sync` case).
- Changes wait until the window has been drawn, because each one
  re-reads the lists being drawn.
- The profile shown is the selected one; "Vanilla (No Mods)" selects
  vanilla explicitly. New profiles start empty and inactive and are
  selected once made. Only an inactive profile can be retired.
- A newly enabled mod goes to the top of the order. The order is shown
  highest priority first. A native mod can be chosen only among the
  enabled mods of the native kind.
- Conflicts list each file that more than one available enabled mod
  supplies, with the mod whose copy is used. Only names are read. Each
  has a choice of who supplies it (P6.1): the order, one of the mods
  that have it, or the game's own; a choice for a file no longer in
  conflict stays listed until it is dropped.
- Under the load order, `ContentManager::review` gives the manifests'
  advice for the enabled mods mounted together: a missing requirement
  or hard conflict, versions that don't match, soft conflicts, and the
  order their dependencies suggest, which **Use This Order** saves.
  Native mods run one at a time, so they are left out of it and keep
  their places.
- **Export...** writes the profile as a portable INI that names
  packages, versions and display names, never folders or local IDs. The
  managed writer leaves lock and backup files beside its output, so it
  writes inside RMS storage and only the finished file is copied out.
  **Import...** reads one for the same engine and game and asks for the
  player's copy of each mod; a single match is filled in (for a mod
  without a package ID, the one mod by its name or from its package),
  but the profile is made only with the **Import** button, and a mod
  without a package ID can be matched to any of the game's mods. The
  result is a new profile, selected once made; beside one of the same
  name it is numbered, "Main (2)".
- A mod the import names but that isn't installed is greyed out, with
  **Locate...** to add its folder (filled in only if it is that mod),
  and a warning names every missing mod. **Import** stays disabled
  until each mod has a copy. **Save for Later** keeps the import as a
  draft (`content_transfer.h`), listed under the profiles as an
  unfinished import to continue or discard; a reopened draft forgets
  copies that can no longer be used. **Import Without Them...** makes
  the profile without the missing mods after a confirmation naming
  them and what may go wrong. Finishing, importing without them or
  discarding deletes the draft, so its mods can be removed from the
  list again. A finished or discarded draft left behind, by an
  interrupted discard say, is deleted the next time the window opens.
- Choosing a profile whose enabled mods can't be found asks first,
  naming them; while such a profile is selected, a warning names them.
- Clicking a mod's name shows its details: author, description,
  requirements and conflicts by name, package, folder (with **Open
  Folder**), and why it can't be read. **Remove from List** forgets the
  registered copy without touching its folder, through
  `removeUnreferencedLocalMod`: refused while any profile of any game,
  an unfinished import, or the previous version a profile keeps still
  names it.
- A mod whose folder is missing shows **Find...**. `relocateMod` points
  the same local ID at the folder chosen, so profiles keep naming it,
  and refuses a folder that holds a different package.
- Engines say what they load with `MetaEngine::contentSupport()`. For
  one that loads none, the window says choices are kept for later and
  every start plays the game as it is. Official content and enhancements
  are shown apart and empty until Phases 4 and 6.

Phase 2 was accepted as it stands on 2026-12-11. Carried forward: a
one-session vanilla start, installing a mod from an archive into the
game's mod folder, and the official release compatibility review
(which needs Phase 4's release graph).

### Phase 3 status

Phase 3 builds one launch path that every engine shares, so an engine
adds what is particular to it and nothing else. It is split into
rounds:

| Round | What | State |
|---|---|---|
| P3.1 | Launch session: the selected profile becomes a checked, frozen `ContentSession` passed to the engine | done |
| P3.2 | Generic mounting: a session's layers placed in a `SearchSet`, each engine saying how to open one folder | done |
| P3.3 | Native mod bridge: an engine's own mod switch limited to the plan's choices, switched through the session | done |
| P3.4 | First adapter: Elite Force on id Tech 3, built only from P3.1 to P3.3 | done |
| P3.5 | The adapter obligations as test helpers any engine's tests can run | done |
| P3.6 | The launch-time question for mods' game code, and a save folder per profile | done |

P3.1, `src/common/content_session.*`:

- An engine describes its installed game as a `ContentGame`: engine
  and game IDs, release graph, installation evidence, capabilities and
  `ContentSupport` (overlays, native mods). `MetaEngine::contentGame`
  gives it; the default, `baseContentGame`, is a single release `base`
  with no official layers, told apart by the game folder's path, until
  Phase 4 lets engines verify releases. Every engine uses the same
  structure, so the review, consent and resolution below are shared.
- `prepareContentSession` reviews the selected profile for one launch
  in a new session (a fresh token from `newContentIdentity`), through
  `prepareInstalledNativeCandidates`: the selected group and each native
  alternative that could run. It refuses a blocked group, and content
  the engine can't apply; native alternatives are left out when the
  engine has no native mod switch. `warnings()` puts the warnings in
  plain words.
- `startContentSession` takes the game as the engine describes it at
  that moment and refuses it unless it is the one reviewed, then
  resolves through `resolveInstalledNativeContent` against fresh
  observations. Consent to warnings is given for that start only. The
  `ContentSession` holds the frozen plan, the review scope and the
  folders of the enabled mods as observed. `selectNative` switches the
  native mod among the plan's own alternatives and never changes the
  saved profile.
- `ContentManager::prepareLaunch` gives no review when nothing (or
  vanilla) is selected, and refuses an unusable selection.
  `startLaunch` refuses if the selection or its revision changed after
  the review.
- `GameTarget::content` carries the session to the engine; null plays
  the game as it is. The launcher builds one only for an engine whose
  `contentSupport()` says it applies something, so with no engine
  supporting mods yet every start is unchanged. A start with warnings
  first asks **Start with these mods?**, listing them.
- `reluva <target>` (starting a game directly) does not build a
  session yet; it plays the game as it is.

P3.2, `src/common/content_search.*`, for engines that read through a
`SearchSet` (most here do):

- `contentSearchLayers` lists what a session adds, official content
  first, then the mounted mods in increasing priority, each with the
  folder observed when the session started. Disabled mods, inactive
  native alternatives and mods left out by review are not in it.
- `mountContentSession` adds them above what the engine has already
  mounted: layer i takes the priorities from `firstPriority + i *
  layerSpan` up to the next layer's. All layers are opened first and
  nothing is added unless every one opens, so a mod moved after the
  start fails the start instead of playing without it.
- An engine says how to open one layer with a `ContentLayerOpener`,
  returning archives ranked within the layer (id Tech 3's loose files
  above its `.pk3` files, say). The default, `openLooseContentLayer`,
  opens the loose files through `ModDirectoryArchive`, which hides the
  Reluva manifest and refuses links; it refuses native mods and
  enhancements, like `mountLooseContent`. An opener that adds nothing
  leaves a layer to the engine's own mechanism (P3.3).
- An official layer's deletions and renames are applied as a view over
  what is below it (P4.2).

P3.3, `src/common/content_native.*`, for games with a mod switch of
their own (id Tech 3's `fs_game`, a `-game` option, a mods menu):

- A `NativeContentBridge` bound to a session stands between the game's
  mod mechanism and the files. `choices()` is all the game's own mod
  list may show: the plan's native alternatives that passed review, in
  plan order, with the name the game uses and a title. `allows` and
  `select` take the game's names, compared ignoring ASCII case; a name
  outside the session, an overlay's, or Reluva's own local ID is
  refused and the session stays as it was. The base game is allowed
  only when the plan allows it.
- `select` switches through `ContentSession::selectNative`, so it picks
  only among the frozen alternatives and never changes the saved
  profile; the engine then remounts from `session()` (P3.2), for a
  switch from the game's menu or a restart alike.
- The engine says how the game names a mod with a `NativeContentNamer`;
  the default is the mod folder's name. Binding is refused if the namer
  refuses a mod (a reserved name, say) or two alternatives would get
  the same name, since the game could reach only one.
- Unbound (no session: RMS off, or nothing selected), the bridge
  governs nothing and the engine uses its own discovery unchanged.
- Where a switched mod keeps its saves is the engine's choice (id Tech
  3 already keeps each mod's under `mods/<name>` in the game's save
  folder).

P3.4, Elite Force (`src/engines/idtech3`; what the player sees is in
[its page](../engines/idtech3/games/stvef/README.md)):

- `contentSupport()` says overlays and native mods. Only the base
  description from P3.1 is used: one release, the game folder's path
  as evidence.
- `mountContentGame` mounts the base game as `mountGame` does, then the
  session through `mountContentSession` with an opener that reads each
  layer as an id Tech 3 game folder (`openGameFolder`, shared with
  `mountGameDir`: paks ranked in the engine's order, loose files above,
  through `ModDirectoryArchive` so the manifest is hidden), then the
  save folder's copy of the selected mod's folder. Downloaded paks
  (`kDownloadPriority`, raised so any number of layers fits below)
  stay on top.
- `nativeModNamer` names a mod as `fs_game` would: its folder's name,
  refused where `modFolderName` refuses it (`baseEF`, a leading `.`).
- `Session` binds a `NativeContentBridge` when `GameTarget::content` is
  set: the profile's native mod is played instead of the *Mod*
  setting, the Mods screens' `$modlist` (`listContentMods`, in all
  three places it is answered) shows only the profile's, a restart
  switches only through `select`, and the Play page refuses a server
  whose `fs_game` the bridge doesn't allow. Without a session nothing
  changes: `mountGame`, `listMods` and the setting as before.
- Saves are kept per profile from P3.6: see below.
- Checked: `idtech3.unit.content` mounts sessions over a synthetic
  install, switches the native mod, lists the Mods screens' mods and
  refuses names `fs_game` can't give. What `Session` decides from a
  profile is in functions of its own, checked there (*session
  choices*): `startingMod` (the profile's mod over the *Mod* setting),
  `switchedMod` (a restart only among the profile's, else the mod
  played), `serverModRefusal` (the Play page's message for a server
  the profile doesn't allow) and `settingsFolder`. The adapter has not
  run with the real game.

P3.5, `tests/support/content_acceptance.h`: the adapter obligations as
checks an engine's tests run on what its adapter mounted. Each returns
the problems it found; `expectNone` fails the case and prints them.

| Obligation | Check |
|---|---|
| Identical behaviour when RMS is off | `checkSameFiles`: the same names with the same bytes as the set mounted without RMS (or with an empty profile) |
| Disabled content absent from every access path | `checkMarkerAbsent`: no visible name or file holds a marker the test put only in what must not be reached (disabled mods, inactive alternatives, folders no profile uses) |
| Source bytes unchanged | `snapshotFiles` before and after, `checkUnchanged` |
| Coherent enumeration | `checkCoherentEnumeration`: each listed name once, found, and read from the archive `find` names |
| Writes contained | `checkChangesWithin`: every change under a folder the game may write to |
| Executable bytes only through review | `checkCodeOrigins`: every name the engine runs as code comes from a trusted folder (the game's own) |

`common.unit.content_acceptance` first feeds each check a set that
breaks it, so a check that can't fail is caught, then holds the shared
path (`mountContentSession` with the loose opener) to them.
`ContentFixture` (`tests/support/content_fixture.h`) gives engines'
tests a target with registered mods and a selected profile, started
as the launcher starts one. The other access paths an engine has (a
mod list, a mod switch) are checked through its own calls beside these.

Elite Force (`idtech3.unit.content`, *adapter obligations*) passes them
all, through its search set, its Mods screens' list and `fs_game`
switches. The code check found a gap: a mod's `vm/*.qvm` reached the
game with no review. `mountContentGame` now gates game code in every
mod layer, so it reaches the game only as P3.6 describes, and the
check accepts it only byte for byte as approved. The save folder's own
copies (what the game downloaded) are trusted as before. Writes are checked only for
the mount path, which writes nothing; the game's own saves and
downloads are where they were without RMS.

P3.6, code consent (`src/common/content_code.*`) and save folders:

- An engine that runs mod code lists `guest-code-load` in its
  `contentGame` capabilities and answers `MetaEngine::reviewContentCode`
  (none by default). The shared `reviewContentCode` opens each mod
  layer with the engine's own opener, so it sees what the game would,
  makes each archive a logical container (`<local ID>/<rank>`), and
  reviews every name the engine calls code with
  `ContentExecutableReview::inspect`: the mod, its version, the file,
  its size and SHA-256. Code that can't be reviewed (a mod with no
  version, say) is listed as refused, with the reason.
- The launcher asks after the profile's warnings, once its session has
  started: *Run Their Code*, *Start Without It* or *Cancel* (*Start*
  alone when all of it is refused). The steps are
  `ContentStart` (`src/engines/content_start.*`), which any frontend
  can drive: `begin`, then `acceptWarnings` and `runCode` as the
  player answers, `cancel`, and `take` for the target to launch; the
  launcher only draws what `step()` asks. Agreeing
  calls `approveContentCode`, which confirms every review and keeps the
  confirmed bytes in a copy of the session; if any file changed since
  it was shown, nothing is approved and the game doesn't start. The
  answer covers that start only.
- `gateContentCode` wraps each archive the engine mounts from a mod
  layer: code names are hidden unless approved in that container, and
  approved ones are read from the confirmed bytes, never the file
  again, so a file changed after the question doesn't reach the game.
  Code is read whole (no reader), as the confirmed bytes are all there
  is. `ZipArchive` gained `openReader` for this: deflate can't be
  entered part way, so the file is unpacked whole when opened, within
  the budget.
- Code from no mod (`reviewLocalCode`): what a game downloaded into
  its save folder. It has no mod version to confirm against, so it is
  read once when reviewed, and those bytes are what the player is shown
  (`localId` and `version` empty, `mod` saying where it came from) and,
  if they agree, what runs. `MetaEngine::reviewContentCode` takes the
  target, its save paths set (`ContentStart` sets them before asking),
  so an engine can find it.
- Elite Force: Holomatch's `vm/*.qvm` in a mod are reviewed
  (`reviewGameCode`, opening layers as `mountContentGame` does) and
  gated. So is the code in the profile's save folder: in the base
  game's folder and each native mod's the profile may switch to, each
  archive a container `home:<folder>/<file>` (`homeCodeContainer`). A
  pak downloaded while playing is gated as it is added, and the
  console says its code runs only once agreed to at the next start;
  until then the game's own code runs, which a pure server may refuse.
  Without a profile, downloads work as in the original. Single
  player's DLLs come from the install, never a mod.
- Wrappers that hide or gate names (`hideContentNames`,
  `gateContentCode`) say what they wrap (`Archive::underlying`), so
  Elite Force still sees a profile's paks as paks (`asPak`): in the pure
  check, the list of paks to download, a server's referenced paks, and
  single player's loose-file order. Before, a mod's paks dropped out of
  all of them under a profile.
- Save folders: with a profile, `GameTarget::savePath` is
  `games/<target>/profiles/<profile ID>` (`setSavePaths`), and
  `gameSavePath` the game's own folder, `games/<target>`. A profile's
  saves, settings, screenshots and downloads are its own; Elite Force
  starts a profile's settings from the game's until it has some, and
  keeps the CD key in the game's folder for every profile.
- Checked: `common.unit.content_code` (review, approval, a change
  between question and answer, refused and gated code, local code,
  `underlying`), `idtech3.unit.content` (*reviewed code*: pak-packed
  code approved and run, a mod without a version refused, downloaded
  code reviewed, approved as shown and gated when downloaded while
  playing, a profile's pak still seen as one; *adapter obligations*
  with downloaded code and only the install trusted; *save paths*),
  and the
  zip reader in `common.unit.archives`. *content start* drives
  `ContentStart` with Elite Force through both questions: code run or
  not, cancelled, changed after the question, only refused code, no
  code and no profile. *session choices* checks the settings fallback;
  the CD key's folder is `sharedSavePath`, checked in *save paths*.
  The ImGui popups themselves have no test.

Phase 3 was accepted as it stands on 2026-12-11. The owner then
decided that downloaded game code is asked about before it runs under
a profile (above), and that saves from before per-profile folders stay
in the game's folder, not moved into a profile, for now. Carried
forward: those older saves, and running the adapter with the real
game.

### Phase 4 status

Phase 4 makes a game's official releases, its patches and expansions,
layers like mods', so one install can be played as any release it can
make, and only a release Reluva can check. The resolver side (the
release graph, installation evidence, proposals) has been in place
since R3; Phase 4 supplies what it takes as given. Generic parts come
first, as in Phase 3:

| Round | What | State |
|---|---|---|
| P4.1 | Official layer store: an imported release or patch kept as an immutable, sealed layer, checked before use | done |
| P4.2 | Official layers in a launch session: deletions and renames applied in the search set, executable selection in the plan | done |
| P4.3 | The engine's release graph and installation evidence from the store; the profile's choice of release in the Mods window | done |
| P4.4 | Elite Force: CD 1.0, patch 1.2 (from its Wise installer, never run) and the Expansion Pack as layers, in place of the *Use the Expansion Pack* option | done |
| P4.5 | Verified binary-difference patches, generic, on synthetic data until an engine needs one | done |
| P4.6 | Acceptance checks for official content | done |

Where trust comes from: Reluva has no official digests to compare
with, and never invents official data. An engine recognizes what it
imports by its own signatures, recorded from owned media in its pages
(Elite Force's detection table and patch signatures, say). Reluva then
seals the bytes it actually imported with SHA-256, and checks them
against that seal from then on. A catalog that does know a file's
SHA-256 can give it, and other bytes are refused.

P4.1, `src/common/content_official.*`:

- `OfficialLayerManifest` says what a layer is (base, patch,
  expansion, bonus; community kinds refused), the release it applies
  to and the one it makes, and what it does: files added or replaced,
  each with size and SHA-256; deletions (a trailing `/` for a folder's
  contents); renames; and executables by role (`sp-game`, say). Names
  are checked as resource names, never twice whatever their case, and
  never RMS's own.
- It is stored as `layer.ini`, one canonical text: a manifest written
  any other way (edited, reordered, a key twice) is refused.
  `officialLayerToken` is `sha256:` and the digest of that text, so it
  covers every file's digest; it is what the layer gives as
  `OfficialInstallationEvidence::layerTokens`.
- `storeOfficialLayer` writes a layer from an `OfficialLayerPlan`
  whose files are sources that write their bytes (copied from a CD,
  extracted from an installer): into a staging folder, each sized and
  hashed there, against a known digest if given, then the manifest,
  then one rename into place. A source that fails or writes more than
  it was asked for leaves nothing. A layer already stored with the same
  files is kept; with other files, refused.
- `checkOfficialLayer` reads a stored layer back: its manifest, and
  exactly its files, no links, no extras, nothing beside them.
  `kSizes` checks sizes, quick enough for each launch; `kHashes` every
  byte, after import or when the player asks. `listOfficialLayers`
  lists a store's layers.
- Checked: `common.unit.content_official` (storing, the seal, a
  changed byte only hashing finds, missing, extra and linked files, a
  folder under another name, refused plans and manifests).

P4.2, `src/common/content_search.*` and `content_profile.*`:

- `OfficialContent` carries a layer's renames (from, to) and
  executables (role, name) beside its deletions;
  `officialContentFromLayer` makes one from a checked stored layer.
  `validateOfficialChanges` refuses a rename onto a name twice, a
  rename to its own name, and a rename of or onto a name the same layer
  deletes; the resolver and the release graph check every layer with
  it.
- A layer's changes apply to everything below it, all at once: deletions
  hide names (a trailing `/` a folder's contents), and each renamed file
  is seen only under its new name, which hides whatever had that name.
  Because they happen together, two names can swap. The layer's own
  files sit above its changes, so it can rename a file away and ship a
  new one under the old name.
- `SearchSet::addView` makes a layer's changes a view over every
  archive below its priority, archives the engine adds there later
  included. Views go
  lowest first; one below the highest is refused. The wrapped archives
  give `underlying()`, so an engine still knows its own `.pk3` files.
- `mountContentSession` adds each official layer's view before its
  archives, so a layer changes the install and the layers before it,
  never itself or a mod. `mountLooseContent` keeps applying deletions
  through `ContentStack` and refuses renames, which a stack can't make.
- `contentExecutable(session, role)` gives the file a role runs: the
  name the last layer naming the role gives, followed down through the
  renames below it to the layer that has the file, or to the install
  (an empty layer). It fails if a layer deletes the file or renames it
  away, and is empty when no layer names the role, so the engine's own
  choice stands.
- Checked: `common.unit.content_search` (deletions, a swap, renames
  across two layers, an archive added later, reads by range and
  reader, executables, refused graphs and views),
  `common.unit.content_profile`, `common.unit.content_mount` and
  `common.unit.content_official`.

P4.3, `src/common/content_official.*`, `content_session.*` and
`content_manager.*`, and the launcher:

- A target's official layers are stored in
  `<data>/rms/official/target-<target ID>`
  (`ContentManagementPaths::official`; `ContentManager::officialStore`),
  so each install of a game has its own. A target gets its ID with its
  first profile; until then it has no store.
- `addOfficialLayers` adds a store to the `ContentGame` an engine
  describes: each patch and expansion whose files still have their
  sizes, as a step of the release graph with the releases it names, and
  its `officialLayerToken` as evidence. The engine says only which
  release the install is. A layer that fails its check, has an id the
  engine's graph already has, is a base or bonus layer (no profile
  applies those yet) or would close a loop with the layers before it,
  read in id order, is left out and named in `OfficialLayerProblem`s.
- `ContentManager::officialGame` does this for its target, and
  `prepareLaunch` and `startLaunch` use it, reading the store again at
  start, so a layer changed between the review and the answer fails the
  start.
- The profile's choice of release is its ordered `officialContent`, set
  with `ContentManager::setOfficial`. `contentChoiceRelease` gives the
  release a launch plays: the result of the last chosen layer, or
  `ContentGame::release`, the install's own, with none. A choice naming
  a layer that isn't there is refused at launch.
- `officialReleaseChoices` lists the releases a game can be played as:
  its own, then each one its layers reach, made with the fewest layers,
  as the resolver insists. The Mods window offers them as *Release* for
  the selected profile, keeps a choice whose layers are gone as
  *Unavailable* until another is made, and lists each layer left out
  and why.
- Checked: `common.unit.content_official` (layers added and left out,
  the release choices, the release a choice plays) and
  `common.unit.content_search` (a stored layer chosen in a profile,
  mounted at launch, changed between review and start, and no store
  before a target ID). The Mods window has no automated test.

P4.4, generic in `src/common/content_official.*`, `content_search.*`,
`content_manager.*`, `src/engines/engine.h`, `content_start.*`,
`src/base/main.cpp` and the launcher; Elite Force's in
`src/engines/idtech3/games.*`, `filesystem.*` and `client/session.cpp`:

- A game played without a mod profile can play a release too: the
  target's own ordered choice of layers, kept in `reluva.ini` as
  `content.release_layers` (`ContentManager::setTargetOfficial`; not a
  key ending in `.official`, which an embedded profile's would).
  `vanillaLaunch` checks it as a profile's choice is checked (each
  layer stored and sized, and the same layers the resolver would choose
  for that release) and gives the layers, which the launcher's start
  and a direct start (`reluva <target>`) put in `GameTarget::official`.
  A choice that can't be had fails the start, with the reason; none
  plays the install as it is. The engine mounts them itself,
  `mountOfficialContent` adding each layer's changes and archives over
  the install, as a session's are; the rest of a start without a
  profile is unchanged: no code is asked about, and fs_game is free.
- `splitOfficialLayers` keeps layers a game's own folder holds (a patch
  applied into it) as layers: every one stored, then checked to the
  byte, and only then are its files removed from the folder, with a
  file's own folder if that leaves it empty and never one further up.
  A failed store removes nothing, and trying again keeps the layers
  already stored. `ContentManager::keepOfficialLayers` does it for a
  target, then has the game play what it played before: the target's
  choice and each profile that had chosen nothing get the layers.
- An engine says which layers a folder holds with
  `MetaEngine::officialLayersIn`. The launcher's Mods window offers
  *Keep Them as Releases* for a folder of Reluva's own library (an
  import) only; a folder the player added is never changed. Without a
  profile it offers the game's own release choice.
- Elite Force (`idtech3::officialLayersIn`, by the files' signatures in
  `detectionTable` and the patch tables): `patch-1.2`, 1.0 to 1.2,
  `pak1.pk3` and `pak2.pk3`, with the 1.1 DLLs beside the game folder
  when both are there; `expansion-pack`, 1.2 to `1.2-expansion`,
  `pak3.pk3` with the Expansion's DLLs (from `expansion/`, else beside
  the game folder). Each names its DLLs as `sp-game` and `sp-ui`, and
  single player runs from the folder of the last layer naming them
  (`officialSinglePlayerDir`). A layer never takes a CD key file, a
  config or a saved game. Its layers are mounted over the install and,
  without a profile, under the save folder's `baseEF`; with one, as
  Phase 3 orders a session. An official layer's code is the game's own:
  `reviewGameCode` never asks about it, and `mountContentGame` mounts
  it ungated. The engine's release ID is the patch level, with
  `-expansion` when pak3.pk3 is there (`releaseId`). The *Use the
  Expansion Pack* setting stays for a folder that still holds pak3.pk3;
  a converted one plays the Expansion Pack by its release.
- Checked against owned media (the CD's 1.0, 1.2, and 1.2 with the
  Expansion Pack installed, and an import of them):
  `reluva-tool idtech3 official-layers <folder> [store]` lists the
  layers and, given a store, keeps them; the `idtech3.gamedata.layers`
  records. Converting an import left `baseEF/pak0.pk3` alone, detected
  as 1.0, and two layers that check. Synthetic tests:
  `common.unit.content_official` (a split: stored, refused, tried
  again, folders removed), `common.unit.content_search` (the target's
  choice: kept, refused, a layer that fails its check or is gone, a
  release made another way; layers kept and the choices set) and
  `idtech3.unit.content` (layers over the install and under the home
  folder, a layer without a game folder, single player's folder, a
  profile's layers' code not asked about, the start without a
  profile). The Mods window has no automated test.

P4.5, `src/common/vcdiff.*` and `content_official.*`:

- A patch that ships differences instead of whole files is stored as
  a layer holding the whole files it makes, so it is mounted, sealed and
  checked like any other; nothing is applied at launch.
  `officialDeltaSource` gives storeOfficialLayer such a file: the
  release below's file (the install's or a layer's), the SHA-256 it
  must have from the engine's evidence, the difference, and the
  result's SHA-256 when the engine's catalog knows it. A base with
  other bytes is refused before anything is applied, and a result
  other than the known one isn't stored.
- Differences are VCDIFF (RFC 3284, [vcdiff.md](vcdiff.md)), a
  published format that xdelta3 writes, read within the engine's
  budget (`VcdiffLimits`). An engine whose patches use another format
  adds its decoder beside it.
- `reluva-tool vcdiff <source> <delta> <target>` applies one and gives
  the result's SHA-256.
- Checked: `common.unit.vcdiff` and `common.unit.content_official`
  (a layer made from a base and a difference; the wrong base, no base
  digest, the wrong result, a broken difference and one over budget
  refused, nothing stored). On synthetic data only: no engine's patch
  ships differences yet.

P4.6, `tests/support/content_acceptance.h` and the tests that use it:
the Phase 4 obligation (verify imported releases and patch data; never
trust community metadata as official) as checks, beside P3.5's.

| Obligation | Check |
|---|---|
| A release played from its layers is that release | `checkSameFiles` against the same release installed flat, mounted without RMS; single player's code compared byte for byte |
| Layers not chosen absent | `checkMarkerAbsent`, with a marker only in a layer not chosen (the Expansion Pack when 1.2 is) |
| Only verified layers used | `checkOfficialSealed`: each layer a launch used is its store's, checks to the byte against its seal (a same-size change, which a launch's size check misses, included), and has the token the launch's evidence gave |
| Store and install unchanged | `snapshotFiles` before and after, `checkUnchanged` |
| Coherent enumeration | `checkCoherentEnumeration` |
| Community metadata never official | a mod's manifest can't give it an official or base kind; a mod's ID chosen as a release is refused, with a profile and without; a layer of a mod's kind can't be stored |

- `common.unit.content_acceptance` feeds `checkOfficialSealed` a layer
  from elsewhere, one not stored, the wrong evidence and a changed
  byte, then holds the shared path to the table (*official path*, with
  a profile and without; *community not official*).
- Elite Force (`idtech3.unit.content`, *official obligations*): an
  import holding 1.2 and the Expansion Pack, split as the launcher
  splits it, plays 1.0, 1.2 and 1.2 with the Expansion Pack exactly as
  each installed flat does, the menus' and game's DLLs included. The
  check caught one difference in the reference rather than the layers:
  the *Use the Expansion Pack* setting turned off still shows
  `pak3.pk3` as a file, where a real 1.2 install has none, so 1.2 is
  compared with an install of 1.2.
- On owned media, `reluva-tool idtech3 official-layers <folder>
  <store>` compares what the folder plays before and after: every
  visible file's SHA-256 and single player's DLLs. For an import (1.2,
  the Expansion Pack, both sets of DLLs), the 1.2 patch's install and
  the Expansion Pack's install, the same files after as before (19,184,
  17,656 and 19,184). One member of the CD's `pak0.pk3` fails its CRC
  in the copy used, the same before and after
  ([UNCONFIRMED.md](../engines/idtech3/games/stvef/UNCONFIRMED.md)).

Phase 4 was accepted as it stands on 2026-12-12. Carried forward:
the Mods window's release choice and *Keep Them as Releases* have no
automated test and haven't been tried in the launcher.

### Phase 5 status

Phase 5 brings the other engines to the content system, each adapter
built only from Phases 3 and 4 and held to the adapter obligations.
Midtown Madness 2 comes first: Reluva rebuilt its engine, which reads
everything through one search set. Then Need for Speed III, whose own
program runs in Reluva's emulator, so every file it names goes through
the emulated Windows:

| Round | What | State |
|---|---|---|
| P5.1 | Midtown Madness 2: a profile's mods read as the game reads its own archives; its options and saves per profile; the obligations | done |
| P5.2 | Midtown Madness 2: add-on archives dropped into the install found and offered as mods, so a profile decides them too | done |
| P5.3 | Need for Speed III: audit of every way the guest program names a file (Windows, the C runtime, DLLs, mappings) | done |
| P5.4 | Need for Speed III: reads, enumeration, attributes and opens through the session, keeping CD and language behaviour | done |
| P5.5 | Need for Speed III: writes, renames and deletions contained, DLL lookup, mappings | done |
| P5.6 | Acceptance: both adapters held to the obligations, with the real games where owned | done; accepted |

P5.1, `src/engines/age/filesystem.*`, `age.cpp` and `game/options.*`:

- `openGameFolder` opens a folder as the game reads its own: every
  `.ar` archive in it, later names (in lower case) above earlier ones,
  and the loose files above them; a mod's hides its `reluva.mod.ini`.
  `mountGame` opens the install with it, as before.
  `mountContentGame` opens the install, then each of the session's
  layers the same way, in its order, every archive of a layer above
  every archive below it (`kPrioritiesPerFolder`). An install without
  archives fails and leaves the search set as it was; a damaged archive
  is left out and named in the warnings, as the install's are.
- The game has no mods of its own to switch between:
  `contentSupport` is overlays only, so a profile with a native mod
  doesn't start, and one in a session isn't mounted. It runs no code
  from its files, so there is nothing to review.
- Each profile has its own save folder (Phase 3's `setSavePaths`): its
  drivers, records and replays. Its options start as the game's
  (`startOptionsFrom`, copied the first time the profile is played) and
  are its own from then on.
- The add-ons a player dropped into the install are P5.2's.
- Checked: `age.unit.content` (a profile's archives and loose files in
  order, a broken archive, a native mod refused; the obligations: the
  same files as without RMS for an empty profile, coherent
  enumeration, unused mods absent, no mod code, writes only in the
  profile's folder, sources unchanged; the launcher's start straight to
  launch). `ContentFixture` now takes an engine, game and target, so
  any engine's tests can use it.

P5.2, generic in `src/common/content_addon.*`, `content_manager.*`,
`src/engines/engine.h`, `content_start.*` and the launcher; Midtown
Madness 2's in `src/engines/age/filesystem.*` and `age.cpp`:

- An add-on is content a player put in the game's own folder, which the
  game reads there but didn't ship with. An engine names them with
  `MetaEngine::addOnsIn`, in the order the game reads them; under a
  profile it leaves them out, so they are played only as mods the
  profile enables, like any other.
- `takeContentAddOn` copies one into a new folder of the target's
  add-on store, `<data>/rms/addons/target-<target ID>`
  (`ContentManager::addOnStore`), with a manifest naming it, each copy
  checked against its original (SHA-256); the game's folder is never
  changed, as with a folder the player added in P4.4. A folder there
  holding the same files, by name and bytes, is used again; one holding
  other bytes under the same name is another add-on, beside it. A name
  that isn't one line, a file that can't be read, two files whose names
  differ only in case, or a Reluva manifest among them is refused, and
  nothing is left in the store.
- `ContentManager::takeAddOns` registers each copy as a mod and enables
  it in every profile of the target, below the mods it had, in the order
  the game read them, so each plays what the game played. A profile
  that already enables one keeps it where it is. `untakenAddOns` gives
  the ones no registered mod is a copy of.
- The launcher's Mods window names the untaken add-ons and offers *Take
  them as mods*. `ContentStart` asks before a start that leaves some out
  (`addOns()`, with the profile's warnings), so a profile never loses
  them unnoticed.
- Midtown Madness 2: its own archives are the retail four, by name in
  any case (`ownArchive`); any other `.ar` in the install is an add-on
  (`addOnArchivesIn`), named by its file name. Under a profile the
  install is mounted with its own archives only, and the add-ons'
  files are hidden from its loose files too. A taken add-on is a mod
  folder holding one archive, so it sits above the game's own archives
  whatever its name; without a profile, the name order stands
  (the open question in [ar.md](../engines/age/games/mm2/formats/ar.md#open-questions)).
- Checked: `common.unit.content_addon` (a copy made, found and used
  again, another copy for other bytes, refused add-ons with nothing
  left, folder names; the manager: the store, profiles enabled in the
  game's order, a profile's own order kept, an unregistered copy used)
  and `age.unit.content` (*add-ons*: found, left out under a profile in
  every access path, the start asking, taken with the install
  unchanged, played under the profile's mods; the same files as without
  RMS for a profile with only them). The Mods window has no automated
  test.

P5.3, [nfs3/systems/files.md](../engines/nfs/games/nfs3/systems/files.md),
with `src/emulation/x86/win32*.cpp` and `src/engines/nfs/host/game_host.cpp`:

- Need for Speed III's program reaches files only through the Windows
  functions Reluva provides: its C runtime is linked in and calls
  KERNEL32, its DLLs only DirectX, and an import Reluva lacks ends the
  run instead of loading anything. They all go through one drive model,
  C: the install with what the game writes kept in the profile's save
  folder, D: the CD.
- The audit sorts every function into what it does with files (opens,
  handles, folder lists, attributes, changes, mappings, names, drives,
  code) and says what P5.4 and P5.5 must do with each. Reluva's own
  reads of the game's files (the program, Glide's textures, the
  renderer from outside the install, the Play page's search for the
  CD) are listed beside them.
- Two gaps were closed at once: `OpenFile` (through `mapPath`) could
  write the CD's folder, and `LoadLibraryA` would have loaded a DLL the
  game had written to its save folder (`Win32Process::ownPath` now gives
  the install's alone). The rest are P5.5's: a deleted or moved install
  file stays, `OpenFile` doesn't copy a file before writing it, and a
  written copy comes from the install, not the profile's view.
- The routing P5.4 adds must answer from several threads: two of the
  game's read files, and the host runs them on threads of its own.
- Checked: `nfs.unit.files` (the inventory against what the host
  provides, both ways, so a function added later must be placed; the CD
  unchanged by every function that writes; a DLL in the save folder
  never loaded). Which of the functions the game itself calls was not
  recorded; a run with the game's own log would say.

P5.4, `src/emulation/x86/win32*`, `src/engines/nfs/folders.*`,
`nfs.cpp` and `host/game_host.cpp`:

- A drive of Reluva's Windows can have folders read over its own
  (`Win32Process::Drive::layers`). A name comes from the program's
  written copy, else the highest layer that has it, else the drive's;
  a listing merges them in that order, each name once, spelled as the
  folder it comes from has it (`folderEntries`); a layer's Reluva
  manifest at its top and staging names anywhere are never seen. Every
  function of the audit that finds a file by name goes through this, so
  opens, attributes, current folders, version resources and Glide's
  textures all see the profile's files. A copy the program writes is
  made from the file the profile shows.
- Need for Speed's start under a profile gives C: the session's mods'
  folders in the profile's order (`nfs::contentLayers`,
  `GameFolders::layers`); D: stayed the CD, so its check and its music
  and movies were the CD's, until P7.3a put the layers over D: as well
  for NFS II SE, which reads its tracks there. Only a community mod's folder can be a
  layer: the games have no mods of their own and no official layers
  are kept for them, so `contentSupport` is overlays only.
- A mod's DLL is never loaded: `LoadLibraryA` reads the install alone
  (P5.3), so mods can't bring code and there is nothing to review.
- Each profile keeps its own save folder (Phase 3's `setSavePaths`).
  Need for Speed III's settings, `FeData/config/config.dat`, start as a
  copy of the game's played without a profile (`startSettingsFrom`),
  and are the profile's own from then on; records start afresh.
- The obligations already hold for what P5.5 still changes: a deletion
  or move of a file the install or a mod has fails, or copies it, and
  leaves the original where it is.
- NFS II SE plays through the same host, so its profiles work the same
  way; it hasn't been tried.
- Checked: `nfs.unit.content`, through the Windows functions the game
  calls: the layers a session gives and a native mod refused; reads by
  any case, a manifest unseen at a mod's top and seen below it, the CD
  as it is, a folder only a mod has; listings; a write copied from the
  mod's file, spelled as it is, with the sources unchanged; the
  obligations (the same files for an empty profile as without one,
  every listed name read once, disabled mods unseen, a mod's DLL not
  loaded); the launcher's start and the settings copied.

P5.5, `src/emulation/x86/win32*`:

- A deletion or move of a file or folder the install or a mod has
  takes away the profile's written copy, if any, and hides the name
  and what is under it in the profile's view; the install's and the
  mods' files stay. The names hidden are kept in the profile's save
  folder (`.reluva-deleted` at the top of the drive's writable folder,
  which the game can't see, open or change), so they last from one run
  to the next and no other profile sees them. A name made again is the
  game's own; a folder made again is empty.
- A moved folder is copied as the profile shows it. As on Windows,
  `MoveFileA` takes no name that is there, `RemoveDirectoryA` no folder
  with anything in it, and neither changes the drive's root.
- `OpenFile` and the C runtime's opens for writing (`mapPath`) make the
  written copy from what the profile shows first, as `CreateFileA`
  does.
- DLLs load from the install alone (`ownPath`), never from a mod or a
  file the game wrote, and not once the game has deleted them. The
  games have no official layers, so no code comes from anywhere else.
- Mappings are a copy of the file the open found, never written back:
  the profile's file, with nothing more to do.
- The names hidden are looked up behind a lock of their own, as the
  host runs the game's threads on threads of its own.
- Every engine whose drives have a writable folder gets the same
  (Jedi Knight's, Yahtzee's): before, deleting a game's file failed and
  a move left it in place.
- Checked: `nfs.unit.content`, through the game's functions under a
  profile: a mod's and the install's files deleted and made again,
  moves of files and folders, the errors Windows gives, the record
  unseen, `OpenFile` writing a mod's file, a mapping, a DLL written not
  loaded, the next run's view the same and another profile's the
  files, with the install, mods and CD unchanged.

P5.6, acceptance: each adapter against the obligations in
[Adapter obligations](#adapter-obligations), through what its game
actually does, beside the rounds' own checks. Both pass them all on
synthetic data, in `age.unit.content` and `nfs.unit.content`, and with
the real games' installs (below).

Midtown Madness 2 (Reluva's rebuilt engine, one search set):

| Obligation | How it holds | Check |
|---|---|---|
| The same when RMS is off | Without a profile the install is mounted as before (`mountGame`); an empty profile, or one with only the add-ons it found, gives the same files | *adapter obligations*, *add-ons*: `checkSameFiles` |
| Disabled content absent everywhere | The search set is the game's only way to its data; mods not enabled, and add-ons not taken, are never mounted. The opening movie, `logos.avi`, is read from the install alone, so no mod reaches it either | `checkMarkerAbsent` on the set, for unused mods and untaken add-ons |
| Derived files included | The engine keeps no derived files: nothing is cached or converted to disk | none to check |
| Sources unchanged | Nothing is written to the install or a mod; taking an add-on copies it | `checkUnchanged` around mounting, playing's writes and taking add-ons |
| Coherent enumeration | One search set, each name once, read from where it is found | `checkCoherentEnumeration` |
| Writes contained | Options, drivers, records and replays (saved, renamed, deleted) are written in the profile's save folder only; its options start as the game's | *game writes*: everything under the test's folder, with only the profile's save folder changed |
| Executable bytes only through review | The game runs no code from its files | `checkCodeOrigins`: no `.dll` or `.exe` from a mod |

Need for Speed III (the retail program in Reluva's emulator):

| Obligation | How it holds | Check |
|---|---|---|
| The same when RMS is off | Without a profile C: has no layers, as before; an empty profile gives the same files, through the game's own Windows functions | *adapter obligations*: every file listed and read, with and without |
| Disabled content absent everywhere | The program reaches files only through Reluva's Windows, every function of which goes through the profile's view (P5.3's audit, kept complete by `nfs.unit.files`); unused mods and a native one are never layers, over the install or the CD | *adapter obligations*: no marker in any file the game can list and read; *layers*: a native mod refused |
| Derived files included | None: Glide's textures and every other file Reluva reads for the game come through the same view | none to check |
| Sources unchanged | Writes, deletions and moves change the profile's save folder only | *writes*, *changes*: the install, mods and CD snapshotted |
| Coherent enumeration | One merged listing per folder, the same names `CreateFileA` opens | *adapter obligations*: each listed name once and readable; *reads*: listings |
| Writes contained | Written copies, deletions and moves stay in the profile's `game` folder; settings start as the game's | *changes*: everything under the test's folder, with only the profiles' save folders changed |
| Executable bytes only through review | Code comes from the install alone: the program, and DLLs through `ownPath`, never a mod's or one the game wrote or deleted. `glidedll=` is the player's own setting. With no mod code run, there is nothing to review | *adapter obligations*, *changes*: a mod's and a written DLL not loaded |

- The engine's start under a profile, `nfs::startContent` (the layers
  and the settings from the launcher's target), is now a function of
  its own, checked with the target the launcher gives (*content
  start*); before, only a run of the engine covered it.
- Each check was shown to fail when the code it guards is broken
  (writes sent outside the profile's folder, a deleted name still
  shown, the settings not copied, and the like), so none passes
  vacuously.
- With the real games, `reluva-tool age content-check` and `nfs
  content-check` (sharing `src/devtools/content_check.*`): a content
  system of their own in a scratch folder, an empty profile and one
  with a test mod (a file changed, one added; an unused mod holding a
  marker), started through `ContentStart` as the launcher starts them.
  Midtown Madness 2's English install: the 13,318 files it plays the
  same with the empty profile as with none, the test mod's two names
  and nothing else changed, the game run headless with no profile, the
  empty one and the mod drawing the same screens, nothing written
  outside the profile's folder, the install and mods unchanged. It is
  the game-files test's `content` step (`age.gamedata.content`). Need
  for Speed III's Classics install: the 863 files its own Windows
  functions list and read, the same with the empty profile, the test
  mod's two changes and nothing else, the install and mods unchanged.
  With its CD's files beside the install, the program run with the mod
  for 3 billion instructions opened 124 files, three of them the mod's
  (`fedata/text/text.eng` and two fonts), wrote nothing outside the
  profile's folder, and left the CD unchanged; it is the game-files
  test's `content` step (`nfs.gamedata.content`). Midtown Madness 2's
  CD (its `GAME` folder, 13,301 files) passed `age content-check` as
  well. Both commands were shown to fail with the mods hidden from the
  game.
- Not done: NFS II SE shares NFS III's host and start, and hasn't been
  tried under a profile.

Phase 5 was accepted as it stands on 2026-12-13. Carried forward:
NFS II SE, which shares NFS III's host and start, untried under a
profile; and NFS III's `survey`, `formats`, `host` and `host_glide`
game-files records, which differ from main's own output with the same
CD (its file listing and last frames still match), to be made again on
main.

### Phase 6 status

Phase 6 adds what the design left for last (groups E to G). Each round
is generic and tested on synthetic data first, then taken up by the
engines that need it; dependencies come first, and the two that need
the owner's decisions come last:

| Round | What | State |
|---|---|---|
| P6.1 | Per-resource choices (E7): a profile picks which of its enabled mods, or the game's own release, supplies a file several supply; every adapter keeps to it; the Mods window offers it | done |
| P6.2 | Safe mode: a launch with the profile's mods and their code left out, chosen by the player or offered after a start that failed; it saves nothing to the profile | done |
| P6.3 | Multiplayer fingerprints (D7): one identity for what a session plays (release, layers, choices, bytes), to compare with the other players' before a network game | done |
| P6.4 | Package import (G8): a mod's archive unpacked, with bounded extraction and the path rules, into the managed library and registered | done |
| P6.5 | Deduplication: files identical across managed copies and official layers kept once | done |
| P6.6 | Generated containers (E5): a physical archive built from a session's layers for an engine that can read only one, in the derived cache | done |
| P6.7 | Guest code patches (G4): a mod's reviewed patch to the guest program applied in memory, with the JIT's translations of the patched bytes thrown away | done |
| P6.8 | Restricted scripting (G5): a mod's Lua script, run at the level the player allows, within the engine's limits; Need for Speed III first | done |
| P6.9 | Mod sources (G8), offline: where a mod came from and how sure that is, author signatures, packages and installers the player already has, and installs patched outside Reluva; in parts below | done |
| P6.10 | Acceptance: each feature held to the adapter obligations, with the real games where owned | done; accepted |

P6.9's scope, as the owner decided it: Reluva stays offline, so it
downloads nothing; the player brings the files. Everything shown about
a mod's source says how sure it is. Its parts, in order:

| Part | What | State |
|---|---|---|
| P6.9a | Provenance on import: the package's SHA-256, file name and import time, the browser's download mark where the system kept one (shown as the browser's claim), and the player's own note | done |
| P6.9b | Author signatures: a signed package's key checked and kept with the mod; a later package signed by another key warned about; unsigned mods marked, never refused | done |
| P6.9c | Shared profiles name each mod's SHA-256 and where to get it, so an import can tell the right package from another | done |
| P6.9d | Layout check: each engine says where its files go; a package installs as is, needs the player's choice (root, option, slot), or can't be installed automatically, with the reason | done |
| P6.9e | 7-Zip and RAR packages; what a reader can't read falls to "can't install automatically" | done |
| P6.9f | Installers read without running them: self-extracting archives, Inno Setup and NSIS | done |
| P6.9f1 | Self-extracting .zip, 7-Zip and RAR packages: the package after the program found and read, the program never run | done |
| P6.9f2 | NSIS installers: the files they unpack and where, read from their script; what the script works out as it runs falls to "can't install automatically" | done |
| P6.9f3 | Inno Setup 5 and 6 installers, as NSIS's; older versions refused with the reason | done |
| P6.9g | Installs patched outside Reluva: files that match no known release found, kept as a captured mod over verified originals from imported releases and patches, and the originals still missing named | done |

Left for later: capture mode (the player runs a patcher on a scratch
copy and the differences become a mod), known patchers offered as
built-in equivalents, and anything that downloads (catalogs, updates,
sites' services). Reluva never runs a mod's program, and never applies
a patch that removes a CD check.

P6.1, `content_profile.*`, `content_search.*`, `content_transfer.*`,
`content_manager.*`, `content_folder_layer.h` and the adapters:

- `ContentProfile::resourceChoices` maps a normalized resource name to
  an enabled mod's local ID, or to empty for the game's own release
  (its install and official layers). Official layers keep their
  dependency order: a choice can't put one over another, only pick the
  release over the mods. A choice must name an enabled mod and a valid
  resource name in normalized form, never RMS's own names, at most
  10,000 of them. Disabling a mod, or importing without it, takes its
  choices with it, by the player's own action.
- A profile's file keeps them in a `[resources]` section, numbered from
  1, each `<local ID or release>:<name>`, with `required_features =
  resource-choices`: a Reluva that predates them refuses the profile
  rather than playing it without its choices. The old keys embedded in
  `reluva.ini` can't hold them and refuse to. A portable profile keeps
  them the same way by slot (`<index>:<name>`), so an import maps each
  to the copy chosen for its slot.
  A portable profile's translation is kept the same way, a slot in a
  `[translation]` section with `required_features = translation`
  ([translation.md](translation.md#shared-profiles)).
- The launch plan freezes them (`ContentLaunchPlan::resourceChoices`).
  `applyResourceChoices` lays them on a session's layers: a choice whose
  chosen mod or release has the file hides the name in every mod layer
  above the chosen one; a choice whose chosen one hasn't got the file
  is left out, so the order decides, and is told; a choice of a native
  mod the session doesn't run does nothing, as that mod supplies
  nothing. Whether a layer has the file is the engine's question
  (`ContentLayerSupplies`), so names inside archives count as the game
  sees them.
- `mountContentSession` applies them to the archives each layer opens,
  the release being what the search set has once the official layers
  are in, and passes what wasn't applied to the engine's warnings:
  Elite Force's and Midtown Madness 2's adapters, whose choices name
  archive members (`tune/a.txt` in an `.ar`). Need for Speed III's
  drive takes `ContentFolderLayer`s, folders with the names they hide;
  the emulated Windows neither finds nor lists a hidden name in that
  layer, and the release is the install's own files.
- Tests: `common.unit.content_search` (chosen mod, release, missing
  file, unmounted native mod, refusals, disabling), `content_profile`
  (the file, damaged and unknown choices, the old keys), `content_transfer`
  and `content_manager` (export, import, drafts, a slot left out),
  `age.unit.content` (archive members) and `nfs.unit.content` (reads
  and listings in the emulated program). Each was shown to fail with the
  code it guards broken. Not done: the Mods window's choice hasn't been
  tried in the launcher, and choices haven't been played with the real
  games.

P6.2, `content_launch.*`, `content_manager.*`,
`src/engines/content_start.*`, `src/base/main.cpp` and the launcher:

- Safe mode plays the game as it plays without a mod profile: the
  release the target plays then (`ContentManager::vanillaLaunch`, its
  official layers, which are the game's own), no mod and no mod's code,
  and the save folder used without a profile. The selected profile,
  its file and its save folder are left as they were, and it stays
  selected: safe mode shows whether the game itself starts, and the
  profile's saves can't be played by a game without the mods they were
  made with. **Start in Safe Mode** in the launcher asks for it
  (`ContentStart::beginSafe`).
- `main.cpp` notes each start with a profile in
  `<state>/rms/launches/target-<target ID>.ini` before the engine runs
  (`beginContentLaunch`), and when it returns forgets it if the game
  ended well or keeps its error on one line (`endContentLaunch`). A
  record still marked running means the game never returned: it
  crashed, hung or was stopped.
- The next start of the same profile asks first (`ContentStart`'s
  `kRecover`): safe mode, which still remembers the start, as the mods
  are yet to be tried again; the mods, which forgets it; or cancel,
  which leaves it. Another profile's record isn't asked about. The
  record only advises: a damaged one is left out, never trusted or
  refused, and it grants or refuses nothing.
- Tests: `age.unit.content` (safe mode asked for, after a start that
  never returned and after one that failed, retry, cancel, a start that
  ended well, another profile's record, damaged records, the profile
  untouched). Each check was shown to fail with the code it guards
  broken. Not done: `main.cpp`'s recording and the launcher's question
  have no automated test and haven't been tried in the launcher.

P6.3, `content_fingerprint.*` and Elite Force's network play:

- A fingerprint is a SHA-256 over what a game plays, in order: each
  official layer, each mod the session mounts, the profile's
  per-resource choices, and the game code the player approved. Each is
  a part with its own digest and a name for messages. Nothing local
  goes in, so two machines playing the same files get the same digest:
  no paths, local mod IDs, profile names or a layer's ID in its store.
  It starts with a schema line, so a later Reluva that counts more
  never matches an older one by chance.
- A stored official layer counts by its manifest: each file's name,
  size and SHA-256, sealed when it was stored. The sizes are checked
  again, as before each launch; the bytes are the store's own check's
  to find (`checkOfficialLayer` with `kHashes`), so a fingerprint
  doesn't read hundreds of megabytes. A layer from elsewhere counts by
  its files. Both also count what the layer does below it: its kind,
  releases, deletions, renames and programs.
- A mod counts by its kind and every file's name, size and SHA-256,
  read through `ModDirectoryArchive` (no links, the Reluva manifest
  left out) within a budget: 16 GiB in all by default, read 1 MiB at a
  time. A choice counts by the file's name and the chosen mod's place
  in the order, or the release. A choice of a mod the session doesn't
  mount changes nothing, so it isn't counted. Approved code counts by
  the bytes approved (`ContentSession::approvedCodeDigests`), not where
  they were found.
- The game's own install counts only through the engine and game IDs.
  Its files are the engine's to check, as Elite Force's pure servers
  do with their pak checksums. A game played without a profile
  (`fingerprintGameContent`), with the same layers and the same mod
  folders, gets the same digest as a profile enabling them.
- Elite Force: the session works it out the first time it's needed
  (hosting or joining), not at every start, as it reads every mod's
  files. A Reluva server puts it in its server info and its `getinfo`
  answer as `reluva_content`, and a Reluva client sends its own in its
  user info. A player whose files differ is let in, and the server's
  console says so; at `sv_contentMatch 1` the server refuses them. The
  joining player is told once a join, on the console. The original's
  servers and clients pass over a key they don't know, and a side that
  says nothing is never compared
  ([network.md](../engines/idtech3/games/stvef/systems/network.md)).
- Tests: `common.unit.content_fingerprint` (the same files under other
  paths and IDs, without a profile, a changed byte, name, file or
  order, the manifest left out, official layers stored under other
  IDs, layers not from a store, choices, approved code, budgets) and
  `idtech3.unit.network` (`getinfo`, the server info, a player with
  the same files, other files and none, and `sv_contentMatch`). Each
  check was shown to fail with the code it guards broken. Not done: the network warning hasn't been tried between
  two machines. Midtown Madness 2's network play has it since P7.2a,
  and Need for Speed III's since P7.2b.

P6.4, `content_package.*`, `content_manager.*`, `zip.*` and the
launcher:

- A mod's package is a .zip, the form mods for these games come in.
  `inspectContentPackage` checks it from its central directory alone,
  before anything is written:
  - every name a content name: no absolute, drive or parent parts, no
    empty or `.` parts, no device names, nothing Windows can't name;
  - no Reluva staging name;
  - no two names the same ignoring case (`ZipArchive::repeated`,
    which a game's own reading leaves to the first);
  - no file where another file's folder is;
  - limits on the number of files (65,536), the folders above a file
    (32), one file's size (1 GiB) and all of them (8 GiB), all by the
    sizes the directory declares.
- Unpacking can't run past those sizes: inflating stops at the
  declared size and fails short of it, and each file's CRC-32 is
  checked. A backslash in a name is a separator. Every file is written
  as a plain file, whatever the package says it is, and none is
  written over: a name the disk folds onto another (a case or Unicode
  fold) fails the import.
- One folder holding everything is taken as the package's wrapping and
  left out; its name names the mod, else the package's file name
  does. A package without its own `reluva.mod.ini` gets one with that
  name. Its own is kept as it was, and the folder is checked as mod
  discovery checks it (`discoverMods`), so a manifest the library
  can't read fails the import, not a later launch.
- The mod is unpacked in a staging folder of the store and moved into
  place whole, under a folder name made from its name (`-2` and on if
  taken). On any failure nothing is left. The same package imported
  again, file for file, is the folder made before. Sizes are compared
  first, so other folders are read only when they could be the same.
- `ContentManager::importPackage` unpacks into `<data>/rms/packages`,
  shared by every game, and registers the folder for the game open, as
  adding a folder does. No profile enables it. The Mods window's **Add
  Mod Package...** asks for a .zip.
- Tests: `common.unit.content_package` (wrapping, the same package
  twice, others under the same name, a package's own manifest, one the
  library can't read, a name that can't be written on one line, every
  path rule, each limit at and past its value, a damaged file, the
  manager). Each check was shown to fail with the code it guards
  broken, but two no test here can show: the sizes compared first
  only spare reading, and no file is written over only on a disk that
  ignores case, which the tests' isn't. Not done: other archive formats (7-Zip, RAR) and Zip64,
  which `ZipArchive` doesn't read; removing a mod leaves its unpacked
  folder; the button hasn't been tried in the launcher.

P6.5, `content_dedup.*`, `content_manager.*` and the launcher:

- Identical files in Reluva's own stores share their disk blocks: the
  unpacked packages, the kept add-ons and every game's official
  layers. A player's own mod folders are never touched; Reluva didn't
  make them, and the player may change them.
- Hard links would keep one file under two names, but the content
  readers refuse a file with more than one name (`plainContentFile`),
  so a mod can't name a protected file that way. That rule stands.
  Instead each duplicate becomes a copy-on-write clone of the first:
  its own file, with one name and its own permissions, sharing the
  first's blocks until either is written. Linux's `FICLONE` does it on
  Btrfs, XFS and bcachefs, and macOS's `clonefile` on APFS. Windows
  isn't asked yet (ReFS block cloning is another call). On a disk that
  can't, nothing changes and the report says how many files were left.
- `dedupContentStores` lists the stores' plain files of 64 KiB and
  more, leaving out links, files with more than one name and staging
  folders. It reads only the files whose size another has, groups them
  by SHA-256, and clones the first by name into a staging name beside
  each other one. The clone is checked against the digest, and so is
  the file it replaces, so a file written meanwhile keeps what was
  written. The clone gets the file's permissions and takes its place in
  one rename. Any failure leaves the file as it was and is told. Running
  it again is harmless.
- **Share Identical Files** in the Mods window runs it on a thread of
  its own and tells how many files and megabytes are shared.
  `reluva-tool share-files <folder>...` runs it over the folders named,
  and a content check (`tool::ContentCheck`) runs it over its own
  stores before each start when `RELUVA_CONTENT_SHARE` names a file,
  adding a line of what it shared to it. `reluva-tool run-copy -kept`
  starts again from the content system a run kept in its scratch
  folder, so the same stores can be played before and after they're
  shared ([T64](translation.md#t64-shared-identical-files-with-the-real-stores-2027-01-01)).
- Tests: `common.unit.content_dedup`. A copy stands in for a clone to
  check the choosing, checking and replacing on any disk: the first by
  name, sizes and digests, the smallest size, links, a file with two
  names, staging folders, permissions, a wrong clone, a failed one, a
  file written meanwhile, a disk that can't. Real clones are tried on
  the disk the tests run on, shared or told; and, given
  `RELUVA_TEST_CLONE_DIR` on a disk that clones, shared, with writing
  one leaving the other. That was checked on XFS made with
  `reflink=1`; CI's disks can't clone, so it isn't checked there. Each
  check was shown to fail with the code it guards broken, but reading
  only the files whose size another has, which only spares reading.
  T64 ran it on XFS and Btrfs over Elite Force's real layers and every
  content step.
  Not done:
  Windows, and a game's own install, whose files aren't Reluva's.

P6.6, `content_generated.*`, NFS's `folders.*` and `formats/viv.*`:

- An engine whose game reads whole archives itself, as NFS III does
  its `.viv` files in the emulated Windows, can't be given members one
  by one (E4). It is given the archive rebuilt instead (E5).
  `generateContentContainer` takes the sources of one container, lowest
  first: the container as the install or a layer has it whole, then
  each layer's members of it. A member is the highest source's that has
  it and doesn't leave it out for a per-resource choice, spelled as the
  lowest that has it spells it. The first source's members keep their
  order, and the others' new ones follow, sorted. The engine's writer
  lays the archive out, and refuses what its format can't hold.
- The archive is kept at `<cache>/<key>/<name>`, the key a
  `contentCacheKey` of the game, release, format and its version, the
  container's name, and every member's origin, name and bytes, so
  another configuration never reads it. The members together and the
  archive are bounded. Nothing trusted keeps a kept archive's digest
  (the derived cache's receipts need evidence from elsewhere), so the
  archive is built every time and a kept copy is used only if it is the
  same byte for byte; one that isn't, or a link or folder in its place,
  is replaced in one rename. Building is cheap here: NFS III's largest
  archive is about 1.6 MB. Archives of older keys stay; nothing removes
  them yet.
- NFS: a mod's folder named as an archive
  (`GameData/CarModel/<car>/car.viv/`) holds files that replace or join
  the archive's. `generatedLayers` finds such folders in the profile's
  layers (none inside one, no links, no staging folders) and rebuilds
  each archive from the highest whole one (a layer's, else the
  install's; with none it starts empty) and the member folders above
  it; a whole archive above them all is read as it is. Each rebuilt
  archive is a folder read over all the layers, in the profile's folder
  (`cache/`), spelled as the install spells it. A per-resource choice
  can name a member (`.../car.viv/car.fce`), the install's included.
  What can't be built fails the start with the reason: a damaged
  archive, a folder inside a member folder (a `.viv` holds none).
- `writeViv` lays archives out as NFS III's are; rewriting each of its
  115 retail archives from its own files gives 113 of them byte for
  byte, and the other two differ only in two bytes of padding
  ([viv.md](../engines/nfs/formats/viv.md#in-reluva)).
- Tests: `common.unit.content_generated` (the winners, their spelling
  and order, the key against each input, a kept copy reused, a damaged
  one, a folder or link in its place, every refusal and both limits),
  `nfs.unit.formats` (the layout by hand) and `nfs.unit.content` (the
  rebuilt archive as the game reads and lists it, choices for a member
  and for a whole archive, a whole archive above or below the members,
  a new archive, the failures, the start). Each check was shown to fail
  with the code it guards broken, but two no test can show: the
  member's domain tag in its identity, and not looking inside a member
  folder for more, which only spares a walk whose finds would fail the
  start anyway. With the real game (`nfs.gamedata.content`, Classics):
  a folder with a copy of `car.viv`'s first member for the first car
  rebuilds that archive the same as the install's, and the program run
  with the mod opened it. Not done: NFS II SE's unaligned archives are
  rebuilt aligned, which it hasn't been run with; no other engine reads
  rebuilt archives yet.

P6.7, `content_patch.*`, `content_code.*`, `content_session.*`, NFS's
`folders.*` and its host:

- A mod patches the game's program with a file named after it,
  `nfs3.exe.rpatch` for `nfs3.exe`: text, at most 64 KiB, starting
  `reluva-patch 1`, then `program <SHA-256>`, the exact program file it
  was made for, then one edit a line: an address in the loaded program
  as a disassembler shows it, and the bytes before and after, in hex
  (`43f43f 15 35`). Comments start with `#`. Edits change 1 to 4,096
  bytes each, below 4 GiB, and don't overlap
  (`parseContentCodePatch`).
- A patch is guest code like any other, so the player is asked before
  it runs. `reviewContentPatches` reviews each visible patch of a mod
  layer whose program the engine runs as a guest modification
  (`guest-code-modify`, `ContentExecutableReview`): the mod's observed
  version, the patch's bytes and digest, and the program's origin and
  digest. A patch that isn't one, or names another program than the one
  there, is refused and shown as such. The launcher's code question
  lists patches with the program they change. Agreed to, each review is
  confirmed (`confirmModification`): the patch and the program must be
  the bytes reviewed, else nothing is approved. The session keeps the
  approved patches (`approvedPatches`); their digests join the
  session's approved code, so the multiplayer fingerprint (P6.3)
  counts them. Nothing is written: the program file isn't replaced and
  no patched copy is kept, so there is no output for the derived cache.
- `applyContentCodePatch` applies a patch only to a program file with
  the digest it names, and only if every edit's bytes before are in
  memory; then all are written, else none. The engine writes through
  what its emulator notes as written code: the x86 cache checks the
  blocks on those pages again before they next run, and the JIT's
  native code for them with them, so a patch applied mid-run is run at
  once.
- NFS: the engine lists `guest-code-modify`. At a start, the patches in
  the profile's mods for any `.exe` at the install's top are reviewed
  (only the install's and mods' top files are mounted for it: a mod's
  folder of an archive's members, P6.6, would collide with the
  archive's file in a whole stack). The host applies the approved ones
  for the program it loads, right after loading it; one that doesn't
  fit fails the start with the reason. Another program's patch (NFS II
  SE's other renderer's) is left alone.
- Tests: `common.unit.content_patch` (the format, every refusal and
  limit, applying all or nothing, a patch applied from native code in a
  run of code already cached and made native, interpreted, cached and
  native; the review, approval, refusals, and a patch or program changed
  since its review) and `nfs.unit.content` (the launcher's start asking,
  the host loading a small program patched, by any case of its name,
  another program's patch, bytes not as expected, an address outside
  memory, a changed program). Each check was shown to fail with the
  code it guards broken, but the host writing through the emulator at
  load, which no test can tell from writing memory directly: nothing has
  run yet, so nothing is cached. With the real game
  (`nfs.gamedata.content`, Classics): the test mod's patch makes the
  first of the network dialog's stores that
  `GameHost::choosePositionalUpdates` changes; it is asked about,
  agreed to, applied as the program loads, and the run is as before.
  Not done: patches to code the program loads later (DLLs), or to other
  engines' guest programs; the engine's own start passing the approved
  patches to the host isn't covered by a test, only the same step in
  the content check.

P6.8, `content_script.*`, `content_code.*`, `content_session.*`,
`content_generated.*`, `third_party/lua/`, NFS's `folders.*`, the
launcher:

- The owner's decisions: Lua 5.4; two levels of what a script may do
  now, with running the game in the rebuilt engines possibly later;
  the player chooses the level, shown what the script asks for; every
  limit set by the engine, for safety and for what its game can take;
  Need for Speed III first.
- A mod's script is `reluva.mod.lua` at the top of its folder, one a
  mod. Its first two lines are Lua comments: `-- reluva-script 1`, then
  `-- level content` or `-- level settings`, the level it asks for
  (`parseContentScriptHeader`). The levels, each with all of the one
  below:
  - **content**: read the game's files as they are under its mod (the
    install, the mods below and its own, and earlier mods' scripts'
    files) and write files for the game, which sit just above its mod,
    so the mods above still win;
  - **settings**: as well, settings on the mod's page in the Mods
    window, its own kept data, and `check()` to stop a start it finds
    can't work, with why.
- What a script has (the global `reluva`):
  - at its top, `reluva.option{id, label, kind, default, ...}`: a
    setting, `kind` `toggle` (a boolean), `number` (with `min` and
    `max`; a whole number comes back as an integer) or `choice` (with
    `choices`, text). It gives the player's value at the settings
    level, its default otherwise;
  - in `check()` and `build()`, which Reluva calls after the top, in
    that order (`check()` only at the settings level):
    `reluva.read(name)` (the bytes, or nil), `reluva.exists(name)`,
    `reluva.list(folder)` (sorted; folders end in `/`),
    `reluva.write(name, bytes)`, and at the settings level
    `reluva.store(name, value)` (nil removes it) and
    `reluva.stored(name)`;
  - anywhere, `print` and `reluva.log`, to Reluva's log, and
    `reluva.level`, the level it has.
  Names are the game's, normalized (case and `\` don't matter). A
  script never sees `reluva.mod.lua` or RMS's own files, and can't
  write them. Written to a folder named as an archive
  (`car.viv/carp.txt`), a file becomes that archive's member (P6.6).
- The sandbox: Lua's base, `string`, `table`, `math`, `utf8` and
  `coroutine` libraries, without `io`, `os`, `package`/`require`,
  `debug`, `load`, `loadfile`, `dofile`, `collectgarbage` and
  `string.dump`, so a script reaches nothing but what Reluva hands it;
  `math.randomseed` needs a seed. Only text is loaded: Lua's compiled
  form can break out of the interpreter. Lua is built as C++, so an
  error raised through Reluva's functions unwinds them properly.
  Reluva's two changes to Lua (`third_party/lua/README.md`): a fixed
  hash seed, so a script walks a table the same way every run and
  makes the same files; and a call at each pattern-matching step,
  which runs no Lua instructions and so would escape the time limit
  (a pattern can backtrack for hours on 40 characters).
- The limits, each set by the engine (`ContentScriptLimits`): the
  script's size; memory (an allocator that refuses past it); steps,
  Lua instructions counted every 1,000 and pattern-matching steps
  together, after which every instruction fails, so `pcall` can't
  catch its way past; bytes and files read; bytes and files written;
  settings; kept data; and which names the game may be given. Past any
  of them the script fails, and so does the start.
- Consent: a script is reviewed as mod code (`reviewContentScripts`,
  `ContentExecutableReview`'s new `content-script` operation): the
  mod's observed version, the script's bytes and digest; a mod with no
  version, a script without its header or too large is refused and
  shown. The launcher's code question lists it with what it asks to do
  and a choice of what to allow: nothing, its files, or its files and
  its settings, never more than it asks (`ContentCodeReview::allow`).
  Agreed to, the review is confirmed and the bytes kept
  (`approvedScripts`, at the level allowed); they join the session's
  approved code, so the multiplayer fingerprint (P6.3) counts them.
  Like other code, the answer covers that start only.
- Settings: the Mods window shows a mod's script, what it asks to do
  and, at the settings level, a Settings button for the selected
  profile. It runs only the script's top, where only
  `reluva.option` works: no file is read or written. The values, and
  the script's kept data, are the profile's
  (`scripts/<local ID>.txt` in its save folder,
  `contentScriptDataPath`), written whole or not at all.
- A script's files go into the derived cache (`keepContentFiles`), at
  `<cache>/<key>`, the key the game, the script's digest and every
  file's name and bytes, made every start and kept files used only if
  the same. It and a script's data are written by Windows' long path
  form, as a file deep in a profile's folder easily passes 260
  characters there with its staging name.
- NFS: the engine lists `content-script` and its limits
  (`nfs::scriptLimits`): a 256 KiB script, 64 MiB of memory, 200
  million steps (a few seconds), 64 MiB and 4,096 files read, 64 MiB
  and 1,024 files written, 32 settings, 64 KiB kept; a name at most 200
  bytes (the guest's Windows finds a file within 260 with the install's
  folder before it), without characters or endings Windows can't keep;
  never a program, library, patch or script, which only the player's
  agreement to code may add. At a start (`startContent`), each agreed
  script runs, lowest mod first (`scriptLayers`); its files go just
  above its mod, hiding what the player chose another mod's file for,
  as its mod does; then the archives are rebuilt (P6.6), so a script's
  archive members count. A script's failure, or its `check()`, fails
  the start with the mod's name and why.
- Tests: `common.unit.content_script` (the header; a build with each
  kind of setting, at each level; showing settings; `check()`; kept
  data; the libraries a script hasn't got; Lua's compiled form; the
  same walk of a table each run; every limit, among them an endless
  loop, one inside `pcall`, a pattern that backtracks, coroutines,
  memory; the kept data's file; the review, the level allowed, a
  script changed since or not allowed) and `nfs.unit.content` (a start
  with a script at each level: its files as the game reads them, a mod
  above still winning, an archive member it wrote, the settings and
  kept data across starts, a file the player took from a mod below
  hidden from the script and its files alike, `check()` and an error
  failing the start, the names a script may never write). Each check
  was shown to fail with the code it guards broken. With the real game (`nfs.gamedata.content`, Classics): the test
  mod's script, at the settings level, writes a file made from the
  mod's readme and writes a front-end text file again, which the game
  then reads from the script's folder.
  Not done: on Windows, a script's file whose path in the cache passes
  260 characters is written, but the game's own reads of it may not
  find it; scripts in the other engines; the levels for a running
  game (events and state in the rebuilt engines), which the owner may
  add later; the Settings dialog and the start question's choice were
  built, not drawn in a test.

P6.9a, `content_provenance.*`, `content_manager.*` and the launcher:

- A mod's provenance is kept apart from it, as
  `<config>/rms/provenance/<local ID>.txt`, so a mod can't write its
  own. It is removed with the mod's record.
- `importPackage` adds the package to it: the SHA-256 and size of the
  whole package, its file name and the time (UTC). The package is
  hashed again once unpacked, and an import of a package that changed
  meanwhile fails, so the record names the bytes unpacked. The same
  package under the same name and mark adds nothing; under another,
  it is said, up to 64 packages, the oldest dropped first.
- The browser's download mark, where the system kept one: Windows'
  `Zone.Identifier` stream (`HostUrl`, `ReferrerUrl`), macOS's
  `kMDItemWhereFroms` (a binary property list, read only as far as
  its strings, every offset and length checked) or the XDG attributes
  Linux browsers write (`user.xdg.origin.url`,
  `user.xdg.referrer.url`). An address that isn't text (UTF-8, at most
  4,096 bytes, no control characters) is left out, and so is a
  browser's `about:` placeholder. These marks were taken from the
  systems' and browsers' own documentation of them; none comes from a
  game.
- The player's note on any mod, from a package or a folder: text of
  at most 4,096 bytes, line breaks and tabs its only control
  characters.
- How sure each is, as the launcher's **Where It Came From** (in a
  mod's details) says: the SHA-256 is certain, the mark is what the
  browser wrote ("not checked"), the note is the player's. A mod added
  from its folder says Reluva doesn't know.
- The file is `reluva-provenance 1`, then a `package` line for each
  (SHA-256, size, time, name in hex, the mark's system or `-`, its
  address and page in hex), a `capture` line for a mod kept from a
  patched install (P6.9g: time, files kept, the install's folder in
  hex) and a `note` line. Every field is checked on
  reading, and a file that fails is reported, not shown as empty.
  Records like it are written by `replaceContentRecord`, which scripts'
  data now uses too.
- Tests: `common.unit.content_provenance` (text rules at and past each
  limit; `Zone.Identifier` sections, line ends and placeholders;
  property lists of each string kind, with every kind of damage; the
  file both ways and each line it refuses; adding and the limit; a mark
  read from a file's attributes, where the disk keeps them; the
  manager: import, again, under another name, the note, a folder's
  mod, a damaged record, removal). Each check was shown to fail with
  the code it guards broken, but one no test can show: the second hash
  of a package changed during its import.
  Not done: the Windows and macOS marks are read here only from text
  and bytes as their systems write them, not from a real download on
  either system; the section was built, not drawn in a test.

P6.9b, `content_signature.*`, `content_provenance.*`,
`content_manager.*`, the launcher and `reluva-tool`:

- The owner chose minisign's format as the standard, with SSH Ed25519
  signatures also accepted. A signature proves who holds a key, not
  who they are: the launcher shows the key so a player can compare it
  with the one the author posts.
- **minisign** (from its own documentation, and checked against
  minisign 0.11's keys and signatures): a `.minisig` file, its second
  line the algorithm (`ED`, of the file's BLAKE2b-512, or `Ed`, of the
  file itself), the key ID and the Ed25519 signature; then a trusted
  comment and a second signature over the first and the comment. Both
  must match. `Ed` signatures are checked as the file is read, never
  holding it whole. A signature names its key only by ID, so the key
  comes from a key file beside the package (`<package>.pub`,
  `minisign.pub`) or from the signature's untrusted comment, where
  Reluva's own signatures carry it; without one, it's "not checked".
  Key IDs are shown as minisign shows them.
- **SSH** (from OpenSSH's `PROTOCOL.sshsig`, and checked against
  OpenSSH 9.6's `ssh-keygen -Y sign`): an armoured `SSHSIG` with the
  key in it, so it needs nothing else. Only Ed25519 keys are checked
  (another kind is shown, "not checked"), and only signatures made for
  Reluva mods (`-n reluva-mod`); SHA-512 or SHA-256. The key is shown
  as `ssh-keygen -l` shows it (`SHA256:...`) and as its public key line.
- On import, `<package>.minisig`, else `<package>.sig`, is checked
  before the package is unpacked (between the two hashes of P6.9a). One
  that doesn't match refuses the package, saying which file to move
  away to import it unsigned. One that can't be checked, or none, is
  recorded as such; nothing is refused for being unsigned.
- The first checked signer of a mod is pinned in
  `<config>/rms/signers.txt`, by the mod's package ID or else its name,
  since each version is a mod copy of its own. A later package not
  signed by the pinned key (another key, one not checked, or unsigned)
  is imported, its source marked, and the launcher warns at once and in
  the mod's details, where **Accept New Signer** pins its key (an
  unsigned package's acceptance leaves the pin).
- For authors, with nothing else to install: `reluva-tool sign-keygen
  <secret> <public>` (a minisign key without a password, written only
  where no file is), `reluva-tool sign <secret> <package> [comment]`
  (`<package>.minisig`, prehashed, as minisign makes), and
  `reluva-tool sign-check <package> <signature> [public key]...`.
  minisign itself verifies these signatures and signs with these keys;
  its encrypted keys are refused, with a pointer to minisign.
- The crypto is Monocypher's (`third_party/monocypher`, BSD or CC0).
- Tests: `common.unit.content_signature` (minisign's and OpenSSH's own
  signatures over the same bytes, each form; a key from a file, a line
  or nowhere; Windows line ends; the file or the trusted comment
  changed; strict base64; every damaged part; another SSH key kind and
  purpose; signing, minisign's own key, keys refused; the pins file)
  and `common.unit.content_provenance` (signatures in the record; a
  mod's versions signed by one key, then another, then none; accepting
  both; a signature that doesn't match; `.minisig` before `.sig`; key
  files beside; pins by package ID). Each check was shown to fail with
  the code it guards broken, but two no test can show: base64's length
  and where its padding may be, which a signature's or key's fixed
  size refuses first. Not done: the launcher's warning and its
  **Accept New Signer** were built, not drawn in a test.

P6.9c, `content_transfer.*`, `content_provenance.*`,
`content_manager.*` and the launcher:

- An exported profile names, for each mod imported from a package,
  its latest package: the SHA-256, the file name and its checked
  signer (format, key ID and key). A signer that wasn't checked is
  left out, so a profile never vouches for one. In the file these are
  the mod's `source.sha256`, `source.file`, `source.signer`,
  `source.signer_id`, `source.signer_key` and `source.link` keys,
  each written only where known and checked on reading like the rest.
- The page the browser said the package came from is added only when
  the player ticks **With Links** on export, since it's theirs to
  share: the referrer, else the download's address, http or https
  only, without a user and password, query or fragment (which can
  hold a session or a token), at most 2,048 bytes.
- On import, each copy the player has is compared with the package the
  profile names: from that very package (any of its packages, not only
  the latest), from other packages, or not known. A copy from that
  package is a candidate whatever its name. A copy from another
  package, or whose package wasn't signed by the signer named, is
  shown in orange and never chosen for the player, even when it's the
  only one; the same package is shown in green.
- Each slot shows the named package, signer and link (with **Open**,
  which leaves the choice to the browser), and a missing mod gets
  **Add Package...**, which imports the package and offers it for
  that slot.
- A mod the sharer had lost (last-known) carries no source: Reluva
  has no package for it to name. A draft keeps the sources as they
  came.
- Tests: `common.unit.content_transfer` (sources both ways, each key
  refused when damaged, none written where none is known, a draft
  keeping them, each kind of comparison and the signer's) and
  `common.unit.content_provenance` (links: schemes, user and
  password, query and fragment, limits; the manager's export with and
  without links, and an unchecked signer not exported). Each check was
  shown to fail with the code it guards broken. Not done: the
  import dialog's slots and **Add Package...** were built, not drawn
  in a test.

P6.9d, `content_layout.*`, `content_package.*`, `content_manager.*`,
`engines/engine.h`, the Need for Speed engine and the launcher:

- An engine says where its game keeps its files (`MetaEngine::
  contentLayout`, a `ContentLayout`): the folders at the game's top,
  and the kinds of thing its mods add one folder each (cars, tracks),
  each with the file that marks one, the game's own, names that aren't
  one, and whether a mod may add one or only replace one. An engine
  without one unpacks packages as P6.4 does.
- `checkContentLayout` looks at a package's names alone, as the
  package has them (a wrapping folder included, as it can be a car's
  name), and finds one of three things:
  - **As is**: its files are under the game's folders, from its top or
    from one folder of it, which is left out.
  - **The player chooses**: either more than one folder of it holds
    the game's folders (other ways to lay it out, of which one is
    taken), or none does and it has cars or tracks (each a folder with
    its marker, holding everything under it but a deeper one's). For
    each car or track the player says which of the game's it replaces,
    or names a new one where the game takes new ones; its own
    folder's name is offered where it can be one. Any can be left out.
  - **It can't be installed automatically**, with each reason: it has
    programs in it (Reluva never runs them, so what they'd do isn't
    done); it has other packages in it; none of its files is in the
    game's folders or a car or track; some of its files are where
    nothing tells where they go; a folder is both a car and a track.
  Text and pictures beside the game's files (by extension) are kept in
  the mod's `Readme` folder, where the game never looks. A package with
  its own `reluva.mod.ini` was laid out by its author for Reluva, and is
  unpacked as it is, as before.
- `placeContentPackage` turns the check and the player's choices into
  each file's name in the mod, refusing a name the game can't take (up
  to 32 letters, digits, `-` and `_` for a new one; one of the game's
  for what can only be replaced), two parts in one place, or nothing
  taken. `importContentPackage` takes that placement in place of
  leaving out a wrapping folder, checks every name it gives as it checks
  a package's, and fails on one naming a file the package hasn't.
- Need for Speed III's (`nfs3ContentLayout`): `GameData` and `FeData`;
  a car is a folder of `GameData/CarModel` with its `car.viv`, replacing
  one of the install's or under a name of its own (`Traffic` isn't a
  car); a track is one of the install's `GameData/Tracks/trkNNN` with
  its `.frd`, replaced only, as the game knows its tracks by number.
  NFS II SE has none yet.
- That the game takes a car added under a name of its own was seen with
  the real game (`nfs content-check`, whose test mod now adds one): it
  reads every car folder's `car.viv` at its start, the added one among
  them. Two cars with one serial number stop it ("Duplicate cars found
  in carmodel folder!", [net.md](../engines/nfs/games/nfs3/systems/net.md),
  Car download), as a copy of one of the game's cars would; nothing
  checks that before the game starts yet.
- In the launcher, **Add Mod Package...** and an import's **Add
  Package...** check the package first: as is, it's added; otherwise a
  dialog asks for the choices, or says why it can't be added, and how
  to add it by hand (unpack it, lay it out as the game's files are, and
  add the folder).
- Tests: `common.unit.content_layout` (as is from the top or a folder,
  spelt either way; readmes; other ways to lay it out and choosing one;
  cars and tracks, their names offered and refused, one left out, one
  in another; each reason it can't be installed, and each kind of
  program and package), `common.unit.content_package` (a placement
  unpacked, and each name it gives refused as a package's would be),
  `nfs.unit.detection` (Need for Speed III's layout from an install;
  none for NFS II SE) and `nfs.gamedata.content` (the added car read,
  and the run counted as failed if the game stops). Each check was
  shown to fail with the code it guards broken. Not done: the dialog
  was built, not drawn in a test; other engines' layouts; whether a
  track mod's other files (its pictures in `FeData`) are needed.

P6.9e, `content_archive.*`, `content_package.*`, the build and the
launcher:

- A package is told by its first bytes, not its name: 7-Zip
  (`7z\xBC\xAF\x27\x1C`) and RAR (`Rar!\x1A\x07`, then 0 for RAR 1.5
  to 4 or 1 0 for RAR 5) are read with libarchive 3.8.5, everything else
  as a .zip by Reluva's own reader, which refuses what isn't one.
  libarchive and xz's liblzma 5.8.5 are fetched and built by CMake with
  every other library they could use turned off, so every platform
  builds the same reader: 7-Zip's LZMA, LZMA2, PPMd and stored files,
  and RAR 4 and 5.
- `ContentArchive::open` reads every file through once when the
  package is checked, so what can't be unpacked is known before the
  player makes any choice: a way of compressing libarchive hasn't
  (in 7-Zip, BZip2 and Deflate: "BZ2 codec is unsupported"), a
  password (on the files, or on the names too), a link, damage (the
  reader checks each file's CRC), a package in more than one part (read
  as damaged, its first part ending early), a name that isn't text, or
  a file whose size isn't stored. A file's data has to be the size it
  says, so the package's limits (files, each file, all of them) hold
  whatever it claims; folders count against the limit on files. It is
  read a second time to unpack, and one that has changed in between
  is refused.
- libarchive gives 7-Zip's names (UTF-16) in the locale's charset,
  which can't hold one outside ASCII in the "C" locale a program starts
  in; the reading thread is given a UTF-8 locale while it reads.
- In the launcher, a package that can't be read, for a game with a
  layout, goes to the dialog of P6.9d that says it can't be added as it
  is, with the reason and how to add it by hand; the file pickers offer
  `.zip`, `.7z` and `.rar`.
- Tests: `common.unit.content_archive`, with packages made with 7-Zip
  (LZMA2, PPMd, BZip2, a password on the files and on the names, a link)
  and RAR packages from libarchive's own tests (RAR 4 with a link, RAR 5
  compressed and stored, RAR 5 and RAR 4 behind a password): which is
  which by first bytes; files and their bytes, a name outside ASCII
  among them; each refusal, a name that is no character among them; each
  limit at its edge; damage and a package cut short; a package changed
  between reads (renamed, resized, a file more or fewer); and a 7-Zip
  package named `.zip` inspected, unpacked and placed. Each check was
  shown to fail with the code it guards broken, but one: the bound on a
  package read again with a file more, whose absence only reads past a
  list, the count after it refusing the package all the same. Not done:
  RAR in more than one part (only 7-Zip's was tried); old RAR 4 names in
  a DOS code page, which are refused if they aren't UTF-8.

P6.9f1, `content_archive.*`, `zip.*`, `content_package.*` and the
launcher:

- A self-extracting package is a Windows program with the package after
  it: the program unpacks what follows its own sections. Reluva never runs
  it; it reads the program's headers (the PE section table, from
  Microsoft's published PE/COFF specification) to find where its sections
  end, and looks from there for a 7-Zip or RAR package's first bytes, up
  to a MiB on, past whatever the program reads first (7-Zip's installer
  keeps its settings, `;!@Install@!UTF-8!` to `;!@InstallEnd@!`, between
  the two). libarchive is given the file from where the package starts.
- A self-extracting .zip is found from its end, as any .zip is. Joining a
  .zip to a program leaves its offsets counted from its own start unless
  the tool that joined them moved them (`zip -A`); when the directory
  isn't where the end record says, but just before the end record, the
  offsets are moved by the difference.
- A program with neither is refused: it is a program with no package in
  it that Reluva can read, and Reluva never runs a mod's programs. NSIS
  installers (P6.9f2) and Inno Setup installers (P6.9f3) are read.
- The launcher's file pickers offer `.exe` with the packages.
- Seen with real ones: 7-Zip 24.09's own installer (a 7-Zip package
  after 36,864 bytes of program, 106 files); 7-Zip's `7zS2.sfx`, and
  `7zSD.sfx` with its settings, before a 7-Zip package; and a .zip after
  `7zS2.sfx` with its offsets as made and moved by `zip -A`. Not seen:
  WinRAR's own self-extracting programs (WinRAR isn't free to use here),
  which the tests stand in for with a RAR package after a program;
  Microsoft's IExpress (a cabinet in the program's resources), which is
  refused.
- Tests: `common.unit.content_archive` (a package found after a made-up
  program's sections, after settings, across two of the steps it's
  looked for in, at the end of the MiB and past it, not in the program's
  own sections, after a program's headers when it has no sections, from
  the section whose data ends last whatever its place in the table, and
  not in a file that only starts as a program; read from where it
  starts; a self-extracting 7-Zip and .zip inspected and unpacked; a
  program with neither refused). Each check was shown to fail with the
  code it guards broken, but for four whose breaking no test can see:
  the reads stopping at the file's end, which only saves reads of
  nothing; libarchive being told where it is from the package's start,
  as neither reader asks; the directory looked for before the end record
  only when it isn't where the end record says, which is where it is in
  a .zip as made; and offsets past 4 GiB, which need a file that large.

P6.9f2, `nsis.*`, `bzip2.*`, `content_archive.*` and `content_package.*`
([nsis.md](nsis.md) has the format):

- An NSIS installer is found by its firstheader at a multiple of 512
  bytes in the MiB after the program's sections, where NSIS's own stub
  finds it. It is read by Reluva's own reader, its LZMA through xz's
  liblzma and its bzip2 through a decoder of NSIS's form of it.
- Its script is followed, not run: the sections chosen when it starts,
  and the functions they call, every way through, each test's every
  outcome. The files it unpacks
  under `$INSTDIR` are the package, named from there; each is unpacked
  once on inspection, so a damaged one is found before anything is
  placed.
- An installer that does anything else Reluva can't do for it is
  refused, naming each thing and what it names: running programs,
  plugins other than NSIS's own for its pages, deleting, renaming,
  copying or writing to files, removing folders, files outside the
  game's folder or where it works out as it runs, and different files in
  one place. The import then stops with that reason, as for any package
  that can't be read.
- A choice in the script (an `If`, a section the user would tick) isn't
  weighed: whatever any way through a chosen section reaches counts, and
  an unchosen section isn't looked at. An installer whose tests choose
  between two files for one place is refused rather than guessed at.
- Unpacking again checks the file's size and CRC first, so an installer
  changed since it was inspected is refused as changed.
- Seen with real ones: makensis's own output, NSIS 3.09 and 2.46, with
  each compressor and each kind of script; NSIS's own installers (3.10,
  2.46), which, with the refusals set aside, give 7-Zip's list of files
  and its bytes; and Notepad++'s, refused for what it does to its own
  folder. Not seen: a real mod's NSIS installer (none to hand here).
- Tests: `common.unit.nsis` (eight makensis installers, NSIS 3 and 2,
  each compressor, solid or not, ANSI and Unicode, `File /r`, and bzip2
  across three blocks; one found only at a multiple of 512; each kind of
  damage; and scripts built by the test for each instruction followed,
  each jump of each instruction that jumps, each refusal, the
  `$PLUGINSDIR` start, `$_OUTDIR`, text with NSIS 2's and 3's codes and
  past U+FFFF, the limits, a 64-bit installer's sections, an installer
  changed between reads, and one imported as a package). Each check was
  shown to fail with the code it guards broken, but the few listed in
  [nsis.md](nsis.md#sources-and-checks).

P6.9f3, `inno.*`, `lzma_raw.*`, `sha1.*`, `bzip2.*`, `content_archive.*`
and `content_package.*` ([inno.md](inno.md) has the format):

- An Inno Setup installer is found by the offset table its loader keeps
  among its resources, inside the program's sections, its CRC checked;
  this is looked for before anything after the sections. It is read by
  Reluva's own reader, for every layout from 5.5.0 to 7.1.1, ANSI or
  Unicode, its files stored or compressed with zlib, bzip2, LZMA or
  LZMA2. Older installers and the 7.2 previews are refused with their
  version.
- Its entries are followed as Setup would on Windows 10, starting with
  nothing from an earlier install: the components of its first setup
  type, the tasks checked at first, entries for any of its languages,
  each entry's Windows versions. The files it installs under `{app}` are
  the package, named from there; each is unpacked once on inspection and
  checked against its SHA-1 or SHA-256.
- An installer that does anything else Reluva can't do for it is
  refused, naming each thing: its own code ([Code]), a password,
  encryption, its files in other files (disk spanning), registry, INI,
  delete and run entries it would process, files registered with
  Windows, downloaded, unpacked from archives, copied from outside it,
  put outside the game's folder or where it works out as it runs, and
  different files in one place. Icons, folders and what the uninstaller
  does are left alone. The import then stops with that reason.
- Unpacking again checks each file against its hash, and the installer's
  size first, so one changed since it was inspected is refused.
- Seen with real ones: installers from 26 builds of the compiler,
  5.5 to 7.1.1, every layout but one prerelease's, each compressor and
  each kind of script. Not seen: a real mod's Inno Setup installer (none
  to hand here).
- Tests: `common.unit.inno` (installers built by the test in every
  layout, ANSI and Unicode, each compressor, solid or not, calls past
  64 KiB, stored blocks; the table found in the program's sections and
  across two steps, not past them; the components, tasks, languages,
  expressions and Windows versions Setup chooses; where files go; each
  refusal; each kind of damage; the limits; an installer changed between
  reads; one imported as a package). Each check was shown to fail with
  the code it guards broken, but the few listed in
  [inno.md](inno.md#sources-and-checks).

T65, `ea_car_installer.*`, `content_archive.*` and `content_package.*`
([ea-car-installer.md](ea-car-installer.md) has the format):

- EA's self-extracting installers of Need for Speed III's downloadable
  cars are found by their table, where their program reads it, right
  after its sections at 0xf600, its sizes coming to the file's end.
  Their files are the car's folder's, named as the installer names them,
  so Need for Speed III's layout asks for the car's name, as for a car's
  .zip. A showcase's installer is refused: it adds to a car already
  installed, which only its serial number names.
- Each file's bytes are read once when the installer is inspected, and
  checked against their SHA-256 when they're unpacked.
- Seen with a real one: the Ferrari 456M GT's, `456g_e.exe`, played
  under a profile. Tests: `common.unit.ea_car_installer` (found and
  not, read, refused, changed, imported as a package); each check was
  shown to fail with the code it guards broken.

P6.9g, `content_capture.*`, `content_manager.*`, `content_provenance.*`,
`src/engines/engine.h`, Elite Force's `games.*` and the launcher:

- A copy of the game that a patch or the player changed outside Reluva
  is compared with the originals the player imported: the game's own
  folder, as Reluva imported it, then each official layer stored for it
  (`ContentManager::surveyInstall`, over `surveyContentCapture`). Reluva
  has no digests of any release of its own (*Where trust comes from*,
  above), so those are the only originals it can call verified. Each of
  the copy's files, by name in any case:
  - one the engine names as the player's own (`MetaEngine::
    secretFiles`; Elite Force's CD keys, `baseEF/efq3.key` and
    `baseEF/expefq3.key`): named and never kept, whatever its bytes, so
    a mod made from a player's copy can't carry their key;
  - the same bytes (SHA-256) as an original of its name: left to the
    original;
  - otherwise, the size and first 5,000 bytes of an official file its
    engine knows (`MetaEngine::officialFiles`, the signatures detection
    uses, with an MD5 and a size): an original still missing, named so
    the player can import its release or patch. It is never kept as a
    mod, as official files aren't community content;
  - otherwise, in place of an original that starts as a Windows program
    does (`MZ`): the game's own program changed, named and never kept,
    as such a change can take out the game's disc check, which Reluva
    never does;
  - otherwise kept: in place of an original, or new. A program of its
    own (a DLL a patch added) is kept, and runs only as any mod's code
    does (*Executable consent*).

  The game's own files the copy lacks are named too, as a mod can't
  take them away. The game's folder itself, a folder in it or holding
  it, and Reluva's own stores are refused; so is a copy holding a link,
  a name a mod can't hold (a Reluva manifest among them), two names that
  differ only in case, or more than the package limits (files, bytes,
  folders). The originals' links are only left out. A file with other
  names on the disk (a hard link) is compared as any other: what is
  kept is copied into a file of its own, so the mod's files have one
  name each, as the content readers require.
- `takeContentCapture` copies what is kept into a new folder of the
  target's capture store, `<data>/rms/captures/target-<target ID>`
  (`ContentManager::captureStore`), with a manifest naming it; each
  copy is checked against the survey, so a copy changed since is
  refused, and nothing is left in the store. A folder there holding the
  same files is used again. `ContentManager::captureInstall` registers
  it as a mod, as an import does, and enables it in no profile; its
  provenance says where it was kept from, when, and how many files, and
  the launcher's **Where It Came From** says Reluva doesn't know what
  changed them. The store is one of those identical files share disk
  space in (P6.5).
- Elite Force's `officialFiles` are its releases' detection signatures,
  the 1.1 and 1.2 paks, both releases' single-player DLLs and the
  Expansion Pack's pak and DLLs, beside the game folder or in
  `expansion/`. Other engines name none yet, so a file an official
  patch changed in their games is kept as the copy's own.
- The launcher's Mods window offers *Keep a Patched Copy's Changes...*
  for a game Reluva imported (whose folder holds the originals): it
  shows what is the same, what would be kept, the originals still
  missing, the programs and the player's own files left out and the
  files the copy lacks, then
  keeps the changes under the name the player gives.
- Tests: `common.unit.content_capture` (a copy patched every way there
  is, against a release and a layer: the same, changed in another
  case, new, an official file with its bytes and with others, a program
  changed and one added, a name-only signature, a file the copy lacks;
  each refusal, links where the disk has them, two names by case where
  it tells them apart, a pipe; a size or first bytes alone not enough;
  the player's own files, in any case; a hard-linked file kept as a
  copy; a copy made, found again, made beside it for
  other changes, refused for a copy changed since with nothing left;
  the manager: a stored layer as originals, each folder refused, the
  mod registered and enabled nowhere, its provenance, the same changes
  again; the `capture` line both ways and each it refuses) and
  `idtech3.unit.content` (Elite Force's official and secret files). The launcher's
  window has no automated test.
  Each check was shown to fail with the code it guards broken, but three
  that change nothing a test can see: an original whose size differs is
  never hashed; a junction left out of the originals isn't walked into,
  which only Windows' would be; and a file that can't be read is
  refused, which the tests, run as root, can't make.
  Seen with real ones in P6.10, below: Elite Force's 1.2 patch, and
  its Expansion Pack, installed over the game.

P6.10, acceptance: each Phase 6 feature held to the obligations in
[Adapter obligations](#adapter-obligations), in each engine that took
it up, beside the rounds' own checks, which are on synthetic data; and
with the real games: Elite Force's 1.0, 1.2 and 1.2 + Expansion Pack
installs, Midtown Madness 2's English install, and Need for Speed III
Classics with its CD.

| Feature | Taken up by | How the obligations hold | Checks |
|---|---|---|---|
| Per-resource choices (P6.1) | Elite Force, Midtown Madness 2 (archive members); Need for Speed III (folders) | None made, nothing changes. A choice names only an enabled mod or the release, and hides the name in every mod layer above; a hidden name is neither found nor listed, so enumeration stays coherent | `content_search`, `content_profile`, `content_transfer`, `content_manager`, `age.unit.content`, `nfs.unit.content` |
| Safe mode (P6.2) | Every engine, through the launcher's start | It plays what no profile plays, in the game's own save folder; no mod and no mod's code, and the profile left as it was | `age.unit.content` |
| Fingerprints (P6.3) | Elite Force's network play | Read-only. An empty profile's is the game's own; nothing local goes in; approved code counts by its bytes | `content_fingerprint`, `idtech3.unit.network` |
| Packages (P6.4, P6.9d to f) | Every engine; layouts in Need for Speed III | Unpacked into Reluva's store, never over a file, within limits; the package itself unchanged; then a mod like any other. Installers are read, never run | `content_package`, `content_layout`, `content_archive`, `nsis`, `inno` |
| Shared identical files (P6.5) | Reluva's own stores | A clone is checked against both files' digests before it replaces one, so no store's bytes change; the player's folders and installs aren't touched | `content_dedup` |
| Rebuilt archives (P6.6) | Need for Speed III | A derived file of the session's layers, keyed by every input, in the profile's cache; a chosen-against member left out | `content_generated`, `nfs.unit.formats`, `nfs.unit.content` |
| Code patches (P6.7) | Need for Speed III | Executable bytes: applied only once agreed to, to the program digest named, in memory; nothing written | `content_patch`, `nfs.unit.content` |
| Scripts (P6.8) | Need for Speed III | Executable bytes: run only once agreed to, at the level allowed, within the engine's limits; their files in the derived cache, above their mod | `content_script`, `nfs.unit.content` |
| Sources (P6.9a to c) | Every engine | Read-only facts about a mod: shown, never trusted as official | `content_provenance`, `content_signature`, `content_transfer` |
| Captured mods (P6.9g) | Elite Force names its official and secret files | The copy and the originals only read; what is kept is copied; official files, the game's own changed programs and the player's own files never kept | `content_capture`, `idtech3.unit.content` |

With the real games, each game's content check (`reluva-tool age
content-check`, `nfs content-check`, and `idtech3 content-check`, new
here), started through `ContentStart` as the launcher starts them, adds
to P5.6's:

- **Choices.** A rival mod, enabled after the test mod and so above it,
  changes a file the test mod changes and another; the profile takes
  the first from the test mod and the second from the release. Neither
  of the rival's is played, and the file only it has is: Midtown
  Madness 2's `tune/menu.csv` and `tune/widget.csv`, Need for Speed
  III's `readme.txt` and `fedata/text/text.swe` through its own Windows
  functions, Elite Force's `scripts/borg.shader` and
  `scripts/common.shader`.
- **Safe mode.** The modded profile selected, safe mode plays what no
  profile plays (13,318 files; 863; Elite Force's 17,127, 17,656 and
  19,187 for its three installs), in the game's own save folder, and
  the content system's files are the same after.
- **Packages.** Midtown Madness 2's and Elite Force's test mods are
  imported from a .zip, as a player's would be (Elite Force's holding a
  .pk3 and a loose file); they play as the folders did, and the
  unpacked mod is unchanged after.
- **Elite Force under a profile,** checked with the real game for the
  first time: on each install the files played with an empty profile
  are the game's own; with the test mod, its script and its two files,
  the rival's one and the two mods' paks (listed among a game folder's
  files, as the original lists them) and nothing else differ, and an
  unused mod reaches nothing. Holomatch's game code on `hm_voy1` (a
  player in, 40 frames) runs as many instructions with an empty profile
  and in safe mode as with none, which the check requires, and as many
  with the test mod: 1,507,903 on 1.2 and on 1.2 + Expansion Pack. One
  video in each install's `pak0.pk3`, `video/st_21.bik`, fails its CRC:
  it is as unreadable with a profile as without.
- **Fingerprints.** An empty profile's is the game's own on each
  install, the test mod's differs, and the same mods in another
  content system, in other folders under other IDs, give the same one.
- **Captured mods** (`idtech3 capture-check`). The 1.2 copy against
  1.0: 9 files the same; kept, the patch's readme and `anet.inf`; named
  as official and missing, `pak1.pk3`, `pak2.pk3` and single player's
  two DLLs; left out, the changed `stvoy.exe` and `stvoyHM.exe`. The
  Expansion Pack's install against 1.2: 12 the same, 47 kept (the
  Expansion's extras and the players' `hmconfig.cfg` and `games.log`
  among them), `pak3.pk3` and the Expansion's DLLs named as missing,
  `stvoy.exe` left out, and both CD keys left out. The release and the
  copy are unchanged after.
- The checks are each game's game-files test's `content` step, Elite
  Force's new (`age.gamedata.content`, `nfs.gamedata.content`,
  `idtech3.gamedata.content`). Each was shown to fail with the code it
  guards broken, in a copy of `reluva-tool` built out of the tree:
  choices left unapplied (all three games), safe mode starting the
  profile, a mod's folder in its fingerprint, and packages unpacked
  short (Midtown Madness 2 and Elite Force).

Found and fixed by this round:

- A capture kept the player's CD keys. Elite Force's install made with
  the Expansion Pack has `efq3.key` and `expefq3.key` in `baseEF`, which
  the survey kept as files no original has. Engines now name the
  player's own files (`MetaEngine::secretFiles`), which are never kept.
- A capture refused a copy holding a file with other names on the disk
  (a hard link), which the content readers refuse, though the file was
  only to be compared. It is now compared as any other, and copied if
  kept.

Not done, carried forward from the rounds:

- The launcher's own windows for these features (choices, safe mode's
  question, the code question's levels, scripts' settings, the layout
  and capture dialogs) were built, not drawn in a test or tried.
- Elite Force's network warning between two machines; shared identical
  files on a disk that clones, with the real games' stores (checked on
  XFS with synthetic files in P6.5); a real mod's installer or signed
  package (none to hand); NFS II SE under a profile.
- Code patches, scripts and rebuilt archives are in Need for Speed III
  only, and Elite Force alone sends a fingerprint.

Phase 6 was accepted as it stands on 2026-12-15, with the items above
carried forward.

### Phase 7 status

Phase 7 takes Phase 6's features to the other games already adapted,
and the content system to more engines. As the owner decided it,
Reluva stays offline: it downloads nothing, and catalogs and updates
stay out of scope. Each engine is audited before support is claimed;
each round is tested on synthetic data first, and with the real game
where it is owned.

| Round | What | State |
|---|---|---|
| P7.1 | Audit: each Phase 6 feature (choices, safe mode, fingerprints, packages, rebuilt archives, code patches, scripts, captured mods) against Midtown Madness 2, Need for Speed III and Elite Force: where it applies and what it needs, or why it doesn't | done |
| P7.2 | The features P7.1 finds missing, game by game, held to the obligations with the real games; in parts below | done |
| P7.3 | Need for Speed II SE: its layout and the obligations under the host it shares with NFS III | done |
| P7.4 | Hosted games in general: what a profile needs from the x86 host (layers over the install, contained writes, code patches) shared by every engine that runs the original program | done |
| P7.5 | Jedi Knight and Mysteries of the Sith (hosted, `.gob` archives): audit, then adapter; in parts below | done |
| P7.6 | Star Trek: Generations and Deep Space Nine: Harbinger (native, over `SearchSet`): audit, then adapter; in parts below | done |
| P7.7 | Deep Space Nine: The Fallen (Unreal Engine 1 packages): audit, then adapter; in parts below | done |
| P7.8 | The rest audited: LEGO Island, LEGO Alpha Team, Ultimate Yahtzee, Murder on the Orient Express, Clue; Birth of the Federation and New Worlds once they start a game; then adapters, in parts below | done; Birth of the Federation and New Worlds left until they start a game |
| P7.9 | Acceptance: each new adapter and feature held to the obligations, with the real games where owned | done; accepted |

P7.1, the audit, from each engine's `MetaEngine` (which of
`contentGame`, `contentLayout`, `contentScriptLimits`,
`officialFiles` and `secretFiles` it gives) and its game's pages. For
each Phase 6 feature and game: **has** it (shown with the real game in
P6.10), **needs** it (what is missing), or **no** (why it doesn't
apply):

| Feature | Midtown Madness 2 | Need for Speed III | Elite Force |
|---|---|---|---|
| Choices (P6.1), safe mode (P6.2) | has | has | has |
| Fingerprints (P6.3) | needs: its multiplayer is Reluva's own protocol, whose Join already carries a version, so the fingerprint can go with it | needs: network play is the original program's protocol, which other copies may speak, so, as the owner decided, the fingerprint is an exchange of Reluva's beside it, between copies of Reluva, and the game's protocol stays the original's | has |
| Package import, provenance, signatures, shared profiles (P6.4, P6.9a to c) | has | has | has |
| Package layout (P6.9d) | needs: its files are archives at the game's top (`.ar`), which add-ons already join (`addOnsIn`); no layout yet, so a package unpacks as P6.4 does | has | needs: `baseEF/` and mod folders beside it, a pak's place told from its folder; no layout yet |
| Rebuilt archives (P6.6) | no: Reluva is its program and reads members one by one, a mod's file above the archive's | has | no: as Midtown Madness 2, its paks read by Reluva, loose files above them |
| Code patches (P6.7) | no: no program of the game's runs; Reluva is its program | has | needs: single player's DLLs run as guest code in the x86 host and could take a patch; Holomatch's code is QVM, which a mod replaces whole and which is already asked about |
| Scripts (P6.8) | needs: limits of its own (`contentScriptLimits`) and the start running them | has | needs: as Midtown Madness 2 |
| Captured mods (P6.9g) | needs: its release's files (`officialFiles`) to tell the game's own from a mod's; it keeps no CD key | needs: as Midtown Madness 2 | has |

So P7.2's parts, a game each:

| Part | What | State |
|---|---|---|
| P7.2a | Midtown Madness 2: its layout, its release's files for captured mods, scripts, and a fingerprint in its multiplayer's Join | done |
| P7.2b | Need for Speed III: its release's files for captured mods, and a fingerprint exchanged beside the game's own protocol | done |
| P7.2c | Elite Force: its layout, scripts, and code patches to single player's DLLs | done |

With the three parts, each feature the audit marks *needs* is had by
its game; the *no* cells stand for the reasons given.

P7.2a, Midtown Madness 2, in the Angel Game Engine's `filesystem.*`, `age.cpp`
and its content check (`src/engines/age/tools/play.cpp`):

- **Layout** (`mm2ContentLayout`): a layout may now name files the game
  reads at its top, by pattern (`ContentLayout::files`), as
  `checkContentLayout` finds a game folder: the folder of the package
  they're in is left out, with what's beside it. A file of that kind in
  a game folder stays the folder's. Midtown Madness 2's are `*.ar`, and
  its folders the top folders of its four archives' members (`anim`,
  `aud`, `bound`, `city`, `geometry`, `jpg`, `race`, `scene`, `texture`,
  `tune`, listed with `age ar-list`), whose loose files it reads above
  the archives. No kind of thing goes one folder each: a car's files are
  spread over `tune`, `geometry`, `texture` and `bound`. Tests:
  `common.unit.content_layout` (top files, from a folder, in a game
  folder, in two folders, the refusal's words) and `age.unit.content`
  (a car's archive, a car's loose files under a folder of its own,
  anything else refused). With the real game (`age content-check`): the
  test mod is a player's package, its files in a folder of their own
  with a readme, laid out by the layout as the launcher does; the game
  plays the mod's files, and the readme under the mod's `Readme`.
- **Captured mods** (`age::officialFiles`): the release's files, by
  their size and first bytes as detection takes them (`reluva --hash`):
  its four archives and `Midtown2.exe`. It has no patches Reluva knows,
  and nothing of the player's like a CD key. The capture check is now
  every engine's (`captureCheck` in `src/devtools/content_check.*`),
  and `age capture-check` runs it. Tests: `age.unit.content` (the five
  files, detection's among them, none of the player's). With the real
  game: the install captured against the CD's `GAME` folder as its
  release keeps the 17 files the installer added (shortcuts, the
  booklet, its own programs, which run only as any mod's code does),
  with the 13 others the same; against a copy of that folder without
  `mm2audex.ar`, the install's is named as an original still missing,
  not kept, and neither folder changes.
- **Scripts** (`runContentScripts`, `scriptLimits`): the engine lists
  `content-script`, and the launcher asks about a mod's script as for
  Need for Speed III. At a start each script runs, lowest mod first,
  over the game's files as they are under its mod: the session mounted
  as the game reads it, up to its mod's layer, with the choices made
  and earlier scripts' files, so it reads the archives' members as well
  as loose files. What it writes is kept in the profile's `cache/`
  (`keepContentFiles`) and mounted in its mod's span, above the mod's
  archives and loose files (the span's last rank, so a folder now holds
  at most 997 archives), so the mods above still win. The limits are
  Need for Speed III's, as the files are of a size (the largest member,
  `city/sf.pvs.342`, is 4 MB); names are those the player's disk can
  keep, never a program, a library, a patch or a script. Tests:
  `age.unit.content` (the start asking, a member of a mod's archive
  read, a choice below its mod applied, nothing above seen, a folder
  listed, its file over its mod's, its settings and data the profile's,
  each level, its check() and its error stopping the start; and the
  folder's span at 997 and 998 archives). Each check was shown to fail
  with the code it guards broken, but a script whose mod isn't in the
  profile, which a start can't give. With the real game (`age
  content-check`): a mod above the others has a script, agreed to,
  that reads the test mod's table and a member of the game's archives
  and writes a file saying how long they were; the game plays the file
  with the right lengths, kept in the profile's folder. Not done: the
  engine's own start running the scripts isn't covered by a test, only
  the same steps in the content check.
- **Fingerprints** (`NetSession::setContent`, `age.cpp`): the
  multiplayer is Reluva's own, so the fingerprint goes in it: last in
  the Join, and last in the Welcome, where an older copy, which reads
  neither, passes over it. It's worked out once a session, when it's
  hosted or joined, from the profile, or without one from the game's
  own files. A player whose files differ is let in and both sides are
  told; with the launcher's *Network Play: Only Players with the Same
  Files* (`same_files`) the host refuses them (reason 6). A side that
  sends none is never compared. Tests: `age.unit.network` (the same
  files, other files, none, a host with none, an older copy's Join,
  and the refusal). Each check was shown to fail with the code it
  guards broken. Not done: it hasn't been tried between two machines.

P7.2b, Need for Speed III, in `src/engines/nfs/`:

- **Captured mods** (`nfs::officialFiles`, `release_files.cpp`): the
  release's files, by their size and first bytes as detection takes
  them (`reluva --hash`), from the English and Spanish CD: `nfs3.exe`,
  its five libraries and every file of `gamedata/` and `fedata/`, 971
  in all. An install copies only some of them, so a player who
  imported a small install and captures a fuller one has the CD's
  others named as originals still missing, not kept as a mod. The
  CD's installer, DirectX and autorun files are not the game's. It has
  no patches Reluva knows, and nothing of the player's like a CD key;
  NFS II SE has no list yet. `nfs capture-check` runs the capture
  check. Tests: `nfs.unit.content` (the 971, detection's among them,
  none of the CD's extras, none of the player's). With the real game:
  a hard-linked copy of the install with the CD's four movies, which
  the install hasn't, and its readme changed, keeps the readme and
  names the movies as originals still missing; the install captured
  against the CD keeps the 17 files the installer and play added (the
  3D set-up, its uninstaller, the player's settings and two car specs
  the game rewrites, a replay), with the 846 others the same; neither
  folder changes.
- **Fingerprints** (`ContentExchange`, `src/engines/nfs/host/`): the
  game's network play is the original program's, so, as the owner
  decided, copies of Reluva compare what they play in datagrams of
  their own beside it, and the game's messages stay the original's
  ([net.md](../engines/nfs/games/nfs3/systems/net.md)). At the game's
  first link to another player (a TCP connection, a datagram to one
  player, a serial or modem link), the fingerprint is worked out on a
  thread of its own, from the profile or without one the game's own
  files, and that player is greeted on UDP port 1030; a greeting is
  answered to where it came from, so a player behind a router hears
  back. An original copy never answers and is never compared, nor is
  one that sends none. A player with other files is told of once, over
  the game's picture and in the log; with the launcher's *Network Play:
  Only Players with the Same Files* (`same_files`), Reluva cuts the link
  to it, which the game sees as a player lost. Tests: `nfs.unit.network`
  (the datagram; the same files, other files, none, no answer, a player
  behind a router, a fingerprint late; and the host's own Winsock and
  serial link, two copies on 127.0.0.x over the machine's network: a
  TCP link, datagrams and a serial link, cut by either side). Each check
  was shown to fail with the code it guards broken. The host's checks
  need two addresses of the machine's own, which macOS doesn't give, so
  they don't run there. Two copies of NFS II SE's real program, with
  other files, are run against each other in P7.9.

P7.2c, Elite Force, in `src/engines/idtech3/`:

- **Layout** (`idtech3::contentLayout`, `games.cpp`): a package's paks
  (`*.pk3`) and the top folders of the retail paks' members (`botfiles`,
  `maps`, `scripts`, `vm` and the rest, eighteen in all) go in the game
  folder, which a mod's folder stands for. A package unpacked as players
  do, its `baseEF/` in a folder of the mod's name, lays out from that
  `baseEF/`, with what's beside it kept as a readme, as is a loose text
  file beside the paks; one with two folders of paks has the player
  choose. A mod that replaces the game's own code (an fs_game mod,
  played as a game folder of its own) is not told from its files: its
  `reluva.mod.ini` says `type=native`. Tests: `idtech3.unit.content` (a
  pak, under a folder's `baseEF/`, loose game folders, two folders,
  anything else refused). With the real game (`idtech3 content-check`,
  1.0, 1.2 and the Expansion Pack): the test mod is a package of that
  kind, its pak, a loose `.cfg` and the readme all played. A package's
  own manifest in the folder it lays out from is the mod's, not replaced
  by one made for it (`common.unit.content_package`).
- **Code patches** (`reviewSinglePlayerPatches`, `playedSinglePlayerDir`
  in `filesystem.cpp`; `emulation/x86/content_patch.*` since P7.4): a mod patches single
  player's DLLs as NFS III's mods patch its program (P6.7):
  `efgamex86.dll.rpatch` or `efuix86.dll.rpatch` at the top of its
  folder, reviewed with its QVMs, against the DLL single player would
  run: the official layers' when they name one, else the install's for
  the *Use the Expansion Pack* setting. A mod's own copy of a DLL is
  never the one patched. The player agrees as to the rest of its code;
  each host then writes the edits into memory as the DLL loads, before
  its start-up runs, and fails the start with a patch not made for the
  DLL there. Its addresses are the DLL's as a disassembler shows it, at
  the base it asks for: Reluva loads `efgamex86.dll` elsewhere (at
  0x420000), so the edits move with it. Tests: `idtech3.unit.content`
  (the review, a patch for 1.x's DLL refused with the Expansion Pack's,
  another DLL's patch and a mod's own DLL left out, the edits on a DLL
  loaded where it asks and elsewhere, the image's bounds, and both hosts
  failing a patch not made for their DLL; the DLLs' folder with and
  without layers). With the real game, for each release: the test mod's
  patch, made from the DLL there, changes a line single player prints as
  `borg1` starts (*ICARUS Instance successfully created*), which runs
  changed with the profile and as shipped without it. A DLL with more
  than one hard link is refused, as the content reader refuses any file
  that is, so the check's copies of the releases had theirs copied out.
  Each check was shown to fail with the code it guards broken. The
  Single player page hands the hosts the session's patches; that step is
  not tested apart from the hosts.
- **Scripts** (`scriptLimits`, `runContentScripts` in `filesystem.cpp`;
  `client/session.cpp`): as Midtown Madness 2's (P7.2a), a mod's
  `reluva.mod.lua` runs as the game starts, once the player has agreed,
  reading the game's files as they are under its mod: the paks' members,
  the player's choices, earlier scripts' files, but not the save
  folder's copy of the fs_game mod played, which is above every mod.
  What it writes is read just above its mod's own files, so the mods
  above still win: a game folder's loose files take the rank below the
  top of its span, the top being the script's, and a folder holds at
  most 997 paks. It may not write code (`.qvm`, `.dll`, `.exe`, `.lua`,
  patches) or paks, which the game would list but never open from there.
  Reading a search set and the names a script may write are shared with
  the other games' scripts (`contentScriptFiles`,
  `portableContentScriptName`). Tests: `idtech3.unit.content` (what a
  script reads and writes and where it's played, its settings and data,
  each level, its check() and its error, the paks' span) and
  `common.unit.content_script` (reading through a reader or whole,
  within the limit; the names). With the real game, for each release: a
  script in a mod above the test mods reads the two shader scripts they
  change as the profile plays them, and the file it writes from their
  sizes is played; agreed to again in a second content system, the
  fingerprint is the same. Each check was shown to fail with the code it
  guards broken. The session's running of the scripts as the game starts
  is not tested apart from the content check, which mounts as it does.

P7.3, Need for Speed II SE, first audited as P7.1 audited the others.
It plays through NFS III's host (`nfs::GameHost`), so its features are
NFS III's code, given the game's id; what differs is where its files
are. Its install has the software program, its DLLs and some data; its
tracks (`GameData/Tracks/se`, `.../pc`), music, movies and speech,
and its 3dfx program `nfs2sea.exe`, are on the CD alone, which the game
reads as D:
([first survey](../engines/nfs/games/nfs2se/research/first-survey.md)).

| Feature | Need for Speed II SE |
|---|---|
| Choices, safe mode, packages, provenance, signatures, shared profiles | has, NFS III's; but a choice of the release's file only the CD has was never met, as the release was the install alone |
| Fingerprints | has: the Play page and its exchange beside the game's protocol (P7.2b) are NFS III's, given NFS II SE's program |
| Package layout | needs: none yet |
| Mods over the game's files | needs: the layers were over C: alone, and D: was the CD as it is, so no mod could change a track, its music, movies or speech |
| Rebuilt archives | needs: the base archive was the install's, so a member of an archive only the CD has (its speech) made one of the mod's members alone |
| Code patches | needs: the review saw the install's programs alone, not the 3dfx program on the CD |
| Scripts | needs: a script read the install and the layers, not the CD |
| Captured mods | needs: its release's files (`officialFiles`), made from the CD and install |

So P7.3's parts:

| Part | What | State |
|---|---|---|
| P7.3a | Mods over the CD, the CD in choices, rebuilt archives, patches and scripts; its layout | done |
| P7.3b | Its release's files for captured mods, and `nfs content-check` held with the real game | done |

P7.3a, in `src/engines/nfs/`:

- **The CD as the release's** (`nfs::cdFolder`, `folders.cpp`): the
  CD's folder a start gives the host (`findFolders`, by the game's
  program and `cdpath`), none when it is the install itself. The host
  puts the session's layers over D: as over C:, so a mod's file
  replaces one of the CD's as the game reads it from there, and a
  choice of the release's file is met by the CD's
  (`contentLayers`). An archive the layers change members of is rebuilt
  from the install's, else the CD's, spelled as that one has it
  (`generatedLayers`). The patch review sees the programs at the
  install's top and, for those it hasn't, the CD's (`reviewPatches`); a
  script reads the layers, then the install, then the CD
  (`scriptFiles`). NFS III's music and movies, also on its CD, take
  mods the same way.
- **Layout** (`nfs2se::contentLayout`): a package's `GameData` and
  `FeData`. Its cars are members of `cardata.viv` and its tracks files
  of one folder, so neither is a folder to place, as NFS III's are.
- Tests: `nfs.unit.content` (*reads*: the mods over D:; *the CD*: the
  CD's folder as a start finds it and not the install's own, a choice
  met by the CD's file, the CD's speech archive rebuilt and without the
  CD the members alone, a patch to the CD's 3dfx program reviewed and
  agreed to and one to a program the install has refused as made for
  another, a script reading the CD's music, and a start's choices and
  archives knowing the CD) and `nfs.unit.detection` (the layout). Each
  check was shown to fail with the code it guards broken. The real game
  is P7.3b's.

P7.3b, with the real game (the US CD, English and Spanish set-up, and
an install from it):

- **Release files** (`nfs::officialFiles`, `release_files.cpp`): 1,016,
  made from the CD as NFS III's were: every file of its `GameData` and
  `FeData`, its two programs, `eacsnd.dll`, `dsetup.dll`, `shell.dll`,
  and `patchw32.dll`, which the install takes from the CD's `UTILITY`.
  The install's copies are the CD's but its settings (`CONFIG.DAT`), a
  file the game writes. The install's `patch.exe` (from the CD's
  `UTILITY/PATCH.BIN`) wasn't in the copy checked, which a virus
  scanner had taken out of both, so it isn't listed: a captured install
  with it has it left out with the programs. Tests:
  `nfs.unit.content` (*official files*: each list's size, names once,
  detection's signatures in it, none of the CD's extras; NFS II SE's
  programs and CD-only files). With the real game (`nfs capture-check`):
  a copy of the install with a note, its readme changed, a CD's track
  copied in and another under its own name, against the install: the
  note, the readme and the track under another name kept as a mod, the
  CD's track the game's own, both folders unchanged.
- **The content check** (`nfs content-check`, the game-files test's
  `content` step for both games): the files the game's own Windows
  functions find on C: and now D: too, 2,413 for NFS II SE (2,686 for
  NFS III); the test mod's copy of the CD's `TR00.TRK` found on D:, and
  a member of the CD's `ENGLISH.VIV` making it rebuilt, with the CD's
  members (not its bytes: the CD's leaves gaps between them); the mod's
  patches to both programs agreed to, each applied as it loads, the 3dfx
  one from the CD; its script run; a rival's `TR02.TRK`, only the CD's,
  taken back from the release; the game run into a race at Proving
  Grounds with the keys of its game test, reading the mod's text, fonts
  and `TR00.TRK` and the cache's `ENGLISH.VIV`; safe mode; the install,
  CD and mods unchanged: 0 problems, the same record twice. With the
  host's D: left without the layers it found 3 problems, and with the
  patch review left without the CD 2.

P7.4, the hosted games in general: what each engine that runs a
game's own program on the x86 host (`x86::Win32Process`) gives a
profile, and what of it NFS and Elite Force had made their own.

| Engine | Its files on the host | Writes | Mods today |
|---|---|---|---|
| Need for Speed II SE, III | drives: C: the install, D: the CD, both with the layers | C:'s copied to the save folder | layers, rebuilt archives, patches, scripts |
| Elite Force (single player's DLLs) | its own file system (`SearchSet`); the DLLs alone on the host | the game's own | paks and folders, patches to the DLLs |
| Jedi Knight, Mysteries of the Sith | drives: C: the install, D: the CD in the drive | C:'s copied to the save folder | none: P7.5 |
| Ultimate Yahtzee | drives: C: the game, D: the disc, `mapPath` over them | C:'s copied to the save folder | none: P7.8 |
| LEGO Island, LEGO Alpha Team | a `mapPath` of their own: the install folder's path is the game folder, and for LEGO Island the CD's drive too | the save folder, read back first | none: P7.8 |

So the host has what a profile's files need: a drive's layers
(`Drive::layers`), read over its files as a mod's folders, with the
names a choice hides left out; and its contained writes (`Drive::writable`),
a file copied to the save folder before it is changed and deletions
recorded there, so the game's own folders stay as they are. An engine
on drives gives its layers to them; LEGO Island's and Alpha Team's own
`mapPath` sees neither, and wants drives first. What each game's files
need beyond that (Jedi Knight's `.gob` archives rebuilt, say) is its
own round's.

What was NFS's or Elite Force's own, and is now shared:

- **Code patches** (`x86::applyContentPatches`,
  `emulation/x86/content_patch.*`): Elite Force's DLL patcher, now NFS's
  host's too. A patch's addresses, the program's at the base it asks
  for, move with a module loaded elsewhere, and none may fall outside
  its image: NFS's host had let a patch write any memory the guest
  could, another module's included.
- **Mods as folders over a release** (`common/content_folders.*`): a
  release of one or more folders, the first's files over the next's (an
  install over its CD), and what NFS had over them: the layers, only of
  mods that add or replace files, with the choices of the release's
  file met by any of its folders, or by what the engine says a folder
  supplies, an archive's member say (`contentFolderLayers`); the review
  of the patches to the programs at the folders' tops
  (`reviewFolderPatches`); what a script reads (`contentFolderScriptFiles`);
  and the scripts run, each one's files kept and placed just above its
  mod (`runContentFolderScripts`). NFS's `folders.cpp` is these, given
  its game's name, its archives and its programs.
- Tests: `common.unit.content_folders` (a choice met by the CD alone and
  by a member, unmet without them, a native mod refused naming the game;
  a patch to the CD's program reviewed, the install's copy of a program
  on both the one patched, a file not a program and one below the top
  left out; a script's view, the install's file over the CD's, its
  hidden names unseen, its files above its mod and under the next,
  a script whose mod isn't a layer refused), and NFS's and Elite Force's
  own as before. Each check was shown to fail with the code it guards
  broken. With the real games, the content checks of NFS III, NFS II SE
  and Elite Force (the `content` steps) found 0 problems, their records
  unchanged.

P7.5, Jedi Knight and Mysteries of the Sith, audited as P7.1 audited
the others. Both play their own program on the x86 host
(`sith::GameProcess`), the install as C:, a CD as D:, what the game
writes copied into the save folder (P7.4); until P7.5 the engine gave no
content support, so none of the features applied. The game finds each
file loose before its archives have it: at the install's top, in its
`Resource` folder, then the CD's; and it opens every archive in
`Resource` and the current episode's in `Episode`
([gob.md](../engines/sith/games/jk/formats/gob.md)).

| Feature | Jedi Knight, Mysteries of the Sith |
|---|---|
| Choices, safe mode, packages, provenance, signatures, shared profiles | needs: content support, which these come with |
| Mods over the game's files | needs: the layers over C:, a choice of the release's file met by a member of its archives |
| Rebuilt archives | no: the game finds a loose file before an archive's member, so a mod replaces one by the loose file |
| Package layout | needs: `Episode` and `Resource` |
| Code patches | needs: the program, and Smacker's DLL beside it, as each loads |
| Scripts | needs: limits of their own and the start running them |
| Fingerprints | needs: the game's DirectPlay is Reluva's (`x86::DirectPlay`), whose sessions are played over a protocol of Reluva's own, so, as Midtown Madness 2's, the fingerprint goes in its join |
| Captured mods | needs: the releases' files (`officialFiles`), made from the games |

So P7.5's parts:

| Part | What | State |
|---|---|---|
| P7.5a | Mods over C:, choices met by the archives, patches, scripts, the layout | done |
| P7.5b | The releases' files for captured mods, and a content check held with the real games | done |
| P7.5c | A fingerprint in DirectPlay's join | done |

P7.5a, in `src/engines/sith/`:

- **Mods over C:** (`sith::contentLayers`, `content.cpp`): the session's
  layers over the install (`contentFolderLayers`, P7.4), given to C:
  (`GameFolders::layers`), so the game finds a mod's loose file where
  it looks for one, its archives in `Resource` and `Episode` listed
  with the install's. A choice of the release's file is met by the
  install's loose file or a member of its archives, by its name with
  `resource/` before it or not (`archivesHave`). The profile's first
  start copies the game's settings, the registry the host keeps in
  `registry.txt`, from the save folder played without a profile
  (`startContent`).
- **Code patches** (`reviewPatches`, `isProgram`): `JK.EXE` or `JKM.EXE`
  and `SMACKW32.DLL`, at the install's top, reviewed as NFS's are, each
  applied as the host loads it (`x86::applyContentPatches`), before
  Reluva's own changes to the program, which look for the release's
  bytes and leave alone what a mod changed.
- **Scripts** (`scriptLimits`): run at the start, their files placed
  above their mods (`runContentFolderScripts`); never a program, a DLL,
  a patch or a script.
- **Layout** (`contentLayout`): a package's `Episode` and `Resource`.
  A lone archive at a package's top, or loose folders of the archives'
  members (`mat`, `3do`), is left to the player to place: from its
  names alone it could be an episode or a resource either way.
- Tests: `sith.unit.content` (*archives*: members found with or without
  `resource/`, `.goo` too, other files not; *reads*: a mod's material
  at the top and in `Resource`, its episode listed with the install's,
  choices met by the archive and one unmet; *writes*: copied into the
  save folder, as the mod's file is spelled, nothing else changed;
  *adapter obligations*: an empty profile as none, every file listed
  once and read, disabled mods unseen; *patches*: reviewed through the
  launcher's start, applied to the program as it loads, one made for
  another program failing the load; *scripts*: what they may write, and
  a script's file read through C:; *content start*; *layout*). Each
  check was shown to fail with the code it guards broken. A patch to
  `SMACKW32.DLL` is reviewed and applied as the program's are, but not
  run apart in a test.

P7.5b, with the real games (the US releases: Jedi Knight's install and
its two CDs, Mysteries of the Sith's install and CD):

- **Release files** (`sith::officialFiles`, `release_files.cpp`): 53
  for Jedi Knight, 55 for Mysteries of the Sith. Each is an install's
  files, but the uninstaller's record (`DeIsL1.isu`) and the shortcuts,
  which each machine's set-up makes, and the CDs' `GAMEDATA` as an
  install places it: `RESOURCE` and `MININSTALL` in `resource/`,
  `EPISODE` in `episode/`, `CONTROLS` in `controls/`, `EXE` at the top.
  The CDs' markers (`JK_.CD`) are left out, as an install never has
  one there. Jedi Knight's program is detection's signature: the copy's
  `JK.EXE` came apart from its install (a file host held it back), and
  is the same. Tests:
  `sith.unit.content` (*official files*: each list's size, names once
  in lower case, detection's signatures in them, Jedi Knight's program,
  a cut scene and a controller's settings). With the real game
  (`sith capture-check`): a copy of each game's install with its readme
  changed, a material added, an episode and the uninstaller's record
  taken away, and a cut scene copied from the CD: the readme and the
  material kept as a mod, the cut scene the game's own, both folders
  unchanged.
- **The content check** (`sith content-check`, the game-files test's
  `content` step for both games): the files the game's own Windows
  functions find on C:, 30 for Jedi Knight and 33 for Mysteries of the
  Sith; the files it reads from its archives as it starts having looked
  for each loose first, 384 and 386: the test mod's copy of the first,
  `ui/jkstrings.uni` in both, and a
  rival's of the second, `ui/sft/small0.sft`, taken back from the
  release; the mod's patch to `JK.EXE` or `JKM.EXE` applied as it
  loads; its script
  run; the game run as it starts, until it waits at New Player, reading
  the mod's `jkstrings.uni`; safe mode; the install and mods unchanged:
  0 problems for each, the same record twice. Its first run found 1: C:'s
  writable folder is the profile's save folder, so the game saw the
  scripts' cache in it as `C:\cache`. So the cache is
  `.reluva-cache`, and a drive keeps every name at the top of its
  writable folder that starts with `.reluva-` from the program, as it
  kept its record of deleted names
  ([windows.md](x86/windows.md)).

P7.5c, the fingerprint. The audit had the game's multiplayer as the
original program's DirectPlay, to be met by an exchange beside it as
Need for Speed III's is. It isn't: the game calls DirectPlay, and the
DirectPlay it gets is Reluva's (`x86::DirectPlay`), which plays sessions
over a protocol of Reluva's own on UDP, between copies of Reluva
([dplay.md](x86/dplay.md)). An original copy can't join them anyway, so
the fingerprint goes in the protocol, as Midtown Madness 2's goes in its
Join (P7.2a):

- **In the join** (`DirectPlay::Network`: `fingerprint`,
  `sameFilesOnly`, `otherFiles`): last in the join, the welcome and a
  refusal, where a copy of the protocol's first form passes over it, and
  a join of that form has none. It's worked out once, as the first
  session is made or joined (`sith.cpp`): from the profile, or without
  one the game's own files. A player whose files differ is let in, and
  both are told: in the log and over the game's picture for ten
  seconds. With the launcher's *Network Play: Only Players with the
  Same Files* (`same_files`), the host turns them away and `Open` there
  returns `DPERR_ACCESSDENIED`, which the game shows as a failed join,
  and a joiner with it on leaves a host with other files the same way.
  A side that sends none is never compared; a join turned away for
  another reason, its password, isn't said to be about files.
- Tests: `common.unit.windows` (*directplay content*: the same files,
  other files told of on both sides, a host or a joiner with none,
  each side turning the other away, a lost refusal told of once, a
  password's refusal, a join of the first form let in) and
  `sith.unit.content` (*same files option*); the wrapping of the notice
  (`font::wrapWords`, shared with Need for Speed III's) in
  `common.unit.text`. Each check was shown to fail with the code it
  guards broken. Not done: the engine's passing of the profile's
  fingerprint and the setting to DirectPlay is not tested apart from a
  run, and two copies of the real game haven't been run against each
  other with other files (carried forward in P7.9).

P7.6, Star Trek: Generations and Deep Space Nine: Harbinger, audited
as P7.1 audited the others. Both are native ports: Reluva is their
program, no program of the game's runs, and neither plays over a
network. Until P7.6 neither engine gave content support.
Generations (`src/engines/stgenerations/`) reads its files from a
`SearchSet` of the install's `DATA` folder and the CDs' `GENS`, and
the members of its `.DAT` archives (zips) by the archive's name and
theirs; `COMMON.DAT`'s and `OPTIONS.DAT`'s by their own names too,
below the loose files. Harbinger (`src/engines/stharbinger/`) reads
everything from a `SearchSet` of its folders, its script archives
(`CC.ALL`) by name from the same set, so a loose file or an archive of
a mod's replaces the game's.

| Feature | Star Trek: Generations | Deep Space Nine: Harbinger |
|---|---|---|
| Choices, safe mode, packages, provenance, signatures, shared profiles | needs: content support, which these come with | needs: as Generations |
| Mods over the game's files | needs: layers above its files; a `.DAT`'s member reached by a folder of the archive's name, which a mod's files can be in | needs: layers above its `SearchSet` |
| Rebuilt archives | no: Reluva reads members one by one, a mod's file above the archive's | no: as Generations |
| Package layout | needs: the archives' folders and `MOVIE` | needs: its data folders |
| Code patches | no: no program of the game's runs | no: as Generations |
| Scripts | needs: limits of their own and the start running them, as Midtown Madness 2's | needs: as Generations |
| Fingerprints | no: no network play | no: as Generations |
| Captured mods | needs: the release's files (`officialFiles`), made from the game | needs: as Generations |

A whole `.DAT` in a mod isn't read as an archive: the game's are
opened once from the install and the CDs, so a mod gives the members
it changes, in the archive's folder.

So P7.6's parts:

| Part | What | State |
|---|---|---|
| P7.6a | Generations: mods over its files and its archives' members, choices met by the release, the layout, the settings a profile starts with | done |
| P7.6b | Harbinger: mods over its files, choices, the layout, the settings a profile starts with | done |
| P7.6c | Scripts for both, the running shared with Midtown Madness 2 | done |
| P7.6d | The releases' files for captured mods, and a content check held with the real games | done |

P7.6a, in `src/engines/stgenerations/`:

- **Mods over its files** (`ResourceManager::mountContent`,
  `formats/resources.cpp`): the session's layers above everything
  else, each a folder of loose files (`openLooseContentLayer`) at its
  own priorities (`mountContentSession`). Every archive is now in the
  `SearchSet` too, its members in a folder of the archive's name
  (`STELLAR.DAT/DESIGN/STATES.INI`, `memberName`), below the loose
  files and the two archives found by bare name; a resource of an
  archive's is found by that name, so a mod's file in the folder
  replaces the member, whatever its cases and slashes. A stored member
  whose CRC is wrong is still read, as before. A choice of the
  release's member is met by its archive; one the release hasn't got
  is told in the log (*Mod profile: ...*).
- **The layout** (`contentLayoutFor`): the game's archives (its data
  files at the top of `DATA`, `COMMON.DAT` to `MUSIC.2`) and `MOVIE`.
- **Settings**: the menu's settings are kept in the save folder
  (`settings.ini`); a profile's first start takes the game's
  (`takeGameSettings`), then keeps its own.
- No native mods: the engine says it has none (`ContentSupport`
  overlays only), so a profile with one doesn't start.
- Tests: `stgenerations.unit.content` (member names; reads with and
  without a profile, the later mod winning, a member by another case,
  a backslash, a folder of another name; choices met and told; native
  mods; an empty profile the same as none; the layout; the settings).
  Each check was shown to fail with the code it guards broken. Not
  done here: a run of the real game with a profile (P7.6d).

P7.6b, in `src/engines/stharbinger/`:

- **Mods over its files** (`Resources::mountContent`,
  `formats/resources.cpp`): the session's layers above the game's
  folders, each a folder of loose files named as in the CDs' `DS9`
  (`SOUND/BEEP.RAW`), mounted before anything is read. The script
  archives are opened from the same set (`CC.ALL` and `CC.LST`), so a
  mod's replaces the one inside `SSE.ALL` whole. A choice of the
  release's file is met by it; one the release hasn't got is told in
  the log.
- **The layout** (`contentLayoutFor`, `content.cpp`): DS9's folders
  (`ANIMS`, `ART`, `DIALOGUE`, `SOUND` and the rest), and at the top
  the script archives (`*.ALL`, `*.LST`, `*.CAT`) and the linker's
  tables (`DS9.LCC`, `DS9.LVM`, `DS9.LDM`).
- **Settings**: a profile's first start takes the game's `dlas.ds9`
  (`startSettingsFrom`), then keeps its own; no native mods, as
  Generations.
- Tests: `stharbinger.unit.content` (reads with and without a
  profile, the later mod winning, a mod's `CC.ALL`; choices met and
  told; native mods; an empty profile the same as none; the layout;
  the settings). Each check was shown to fail with the code it guards
  broken. Not done: the engine's passing of the profile to its
  resources is not tested apart from a run, nor the real game with a
  profile (P7.6d).

P7.6c, the scripts, for both games:

- **Shared** (`common/content_set_scripts.*`): for a game whose files
  are one search set with the profile's layers over it, as Midtown
  Madness 2's and both of these are. `runContentSetScripts` runs each
  script the player allowed, lowest mod first, over the set the engine
  makes afresh with the layers up to the script's mod
  (`withContentScriptFolders` with that layer as the top), earlier
  scripts' files included; the files it writes are kept as Midtown
  Madness 2's were, and `withContentScriptFolders` mounts them at the
  last rank of their mod's layer, so the mods above still win. Midtown
  Madness 2's `runContentScripts` and `mountContentGame` now use it,
  their tests unchanged.
- **The games** (`ResourceManager::runContentScripts`,
  `Resources::runContentScripts`, `scriptLimits` in each): the scripts
  run at the start, before the game's sound, a failing one stopping
  it; their cache is the profile's `.reluva-cache`. A script reads and
  writes by the names the game finds its files by: Generations'
  archives' members in the archive's folder
  (`STELLAR.DAT/DESIGN/STATES.INI`), Harbinger's script archives by
  their bare names (`CC.ALL`). No program of either game runs, so a
  script may write anything but another script.
- Tests: `stgenerations.unit.content` and `stharbinger.unit.content`
  (*scripts*: a member or a file read under the script's mod and
  written over it, a mod above still winning, its data kept, its
  error stopping the start; a top layer not in the profile), with
  `age.unit.content` for the shared code. Each check was shown to
  fail with the code it guards broken, but for a script's rank in its
  layer, which the search set's order of adding makes the same at
  rank 0.

P7.6d, with the real games (Generations' English 2 CD release,
installed, and Harbinger's English DOS release's two CDs), each as
Reluva's import holds it:

- **Release files** (`officialFiles`, each engine's
  `release_files.cpp`): every file of the import, named as it holds
  them, 2,366 for Generations (the install at the top, each CD's
  `GENS` in `disc1/` and `disc2/`) and 3,635 for Harbinger (`disc1/`,
  `disc2/`). Generations' leaves out the install's uninstaller record
  (`DeIsL1.isu`), its web shortcut (`SHI.URL`) and `sgens.ini`, the
  player's settings. Harbinger's has no install's files: none has been
  seen, and its program and scripts come from disc 1's `SSE/SSE.ALL`,
  which is in it. Each import was checked byte for byte against the
  install and the CDs first. Tests: `stgenerations.unit.content` and
  `stharbinger.unit.content` (*official files*: the count, names once
  in lower case and signed, detection's files among them, the
  machine's own files not). With the real games (`capture-check`): a
  copy of each with a picture or a palette changed, a file added and
  a program changed, against a release with a file taken away: the
  changed and the added kept as a mod, the program left out, the file
  taken away named as official and still missing, both folders
  unchanged; 0 problems for each.
- **The content check** (`content-check` in each engine's tools,
  over `devtools/set_content_check.*`, shared by the two; the
  game-files test's `content` step): the files the game's search set
  holds as it starts, 8,600 for Generations (its archives' members
  among them) and 3,587 for Harbinger; the test mod's copy of the
  first a script finds (`stellar.dat/design/states.ini`, `ds9.lcc`)
  and its other files in the set, a rival's taken back by the
  profile's choices, the unused mod's not there, the script's file
  written and found; the game run for 15 seconds, Esc pressed to skip
  its videos, the same screens with no profile, an empty one and the
  test mod; nothing written but the script's cache in the profile;
  safe mode; the content system, mods, package and install unchanged:
  0 problems for each, the same record twice. Its first run of
  Generations found 4: a member of `GALORN1.DAT` that the release
  holds damaged (`troi0083.wav`, [its TESTING](../engines/stgenerations/TESTING.md))
  can't be read, with a profile or without; such a file is now
  compared by name, said, and never picked as the one a mod replaces.
- Not done: the game played on with a mod's file changing what is
  shown; the runs stop at the first screens, which none of the
  replaced files change.

P7.7, Deep Space Nine: The Fallen, audited as P7.1 audited the others.
Reluva is its program: `DS9.exe` and its DLLs never load, and the
compiled UnrealScript in its packages runs in Reluva's VM, whose
natives are Reluva's. It is played alone: the game has no network
play. Until P7.7 the engine (`src/engines/unreal/`) gave no content
support, and it read its files straight from its folder: its packages
by the search path its `.ini` gives (`System/DS9.ini`, its
`[Core.System]` `Paths=` lines), the `.ini` files beside it, its text
and dialogue tables in `int/`, the music in `mp3/` and the movies in
`Movies/`.

| Feature | Deep Space Nine: The Fallen |
|---|---|
| Choices, safe mode, packages, provenance, signatures, shared profiles | needs: content support, which these come with |
| Mods over the game's files | needs: layers over its folder, through every read: packages, `.ini` and `.int` files, dialogue tables, music, movies |
| Rebuilt archives | no: a package is one file, which a mod replaces whole |
| Package layout | needs: the folders its search paths name, and `int`, `mp3`, `Movies` |
| Code patches | no: no program of the game's runs |
| Scripts | needs: limits of their own, run at the start over the layers, as Jedi Knight's |
| Fingerprints | no: no network play |
| Captured mods | needs: the release's files (`officialFiles`), made from the game |

A mod's packages bring UnrealScript, which the VM runs as it runs the
game's. Its natives write only the saved games and the settings, in
the profile's `Saves` and `Config`, but two of those names come from a
package: a class's config file (`Config=`) and a saved game's level
title. Either could lead out of its folder, so both are held to it.
Unreal's own mod installers (`.umod`) were not looked at for The
Fallen.

So P7.7's parts:

| Part | What | State |
|---|---|---|
| P7.7a | Mods over its files, choices, the layout, the settings a profile starts with, scripts; what a mod's package names can't make the engine write | done |
| P7.7b | The release's files for captured mods, and a content check held with the real game | done |

P7.7a, in `src/engines/unreal/`:

- **The game's files** (`GameFiles`, `formats/game_files.*`): the game's
  folder with the profile's folders over it, a name from the game's top
  (`Textures/Walls.utx`, any case, either slash) read from the highest
  that has it and doesn't leave it out for a choice, a layer's manifest
  and staging names never. `PackageSet::open` takes it: the `.ini` is
  found through it (a mod's own `System/DS9.ini` is read, its search
  paths too), and each search path's folder is listed through it, the
  highest's package of a name winning; a path out of the game's folder
  is read as before, no mod reaching it. Everything else the engine
  reads goes through the set's files: the `.ini` settings
  (`configSetting`, `iniSetting`), localized text (`localized`), the
  `int` folder's sections and dialogue tables (`intSection`,
  `readDialogTables`), the MP3s (`streamedFile`), the movies and the
  start map.
- **The start** (`startContent`, `content.cpp`): the session's folders
  (`contentFolderLayers`), its scripts run over them
  (`runContentFolderScripts`, their files kept in the profile's
  `.reluva-cache`); the profile's `Config` started as the game's, each
  file copied where the profile has none. A choice of the release's
  file is met by it; one the release hasn't got is told in the log.
- **The layout** (`contentLayout`): `System`, the top folders of the
  `.ini`'s search paths (`Maps`, `Textures`...), and `int`, `mp3`,
  `Movies`, as the game's folder spells them.
- **Names a mod's package gives**: a config file that isn't one file's
  name is never written (`Vm::configFile`); a saved game's title loses
  what a file's name can't hold (`savedGameBase`).
- No native mods: the engine says it has none, so a profile with one
  doesn't start.
- Tests: `unreal.unit.content` (`GameFiles`: cases, slashes, the order
  of layers, choices, RMS's own names, a folder's files; a mod's own
  `.ini`; packages, text, settings and dialogue tables with and without
  a profile; choices met and told; native mods; an empty profile the
  same as none; the layout; the start and the settings; scripts; config
  and save names) and `unreal.unit.sounds` (a mod's MP3). Each check
  was shown to fail with the code it guards broken. Not tested apart
  from a run: the `int` folder a running level reads, the dialogue
  tables' header rows, the movies and the start map from `Default.ini`.

P7.7b, with the real game (the English Windows release, installed from
its CD, never run, so with no `DS9.ini` of a player's):

- **Release files** (`officialFiles`, `release_files.cpp`): every file
  of the install, 390, named from its top in lower case. It has no
  file of the machine's or the player's to leave out; the CD's `Maps`,
  `Sounds` and `Textures` were checked byte for byte against the
  install's first. Test: `unreal.unit.content` (*official files*: the
  count, names once in lower case and signed, the program's and
  `Engine.u`'s signatures, the files the engine starts from among
  them, none for an unidentified game). With the real game
  (`capture-check`): a copy with `system/Default.ini` changed, a map
  added and `system/DS9.exe` changed, against a release with
  `help/ds9h.url` taken away: the changed and the added kept as a mod,
  the program left out, the file taken away named as official and
  still missing, both folders unchanged; 0 problems.
- **The content check** (`content-check`,
  `src/engines/unreal/tools/content.cpp`, over
  `devtools/set_content_check.*`; the game-files test's `content`
  step): the files the game finds as it starts (`GameFiles` as the
  check's search set), 390; the test mod's `system/default.ini`, read
  at the start, and its other files found, a rival's taken back by the
  profile's choices, the unused mod's not there, the script's file
  written and found; the game run for 15 seconds, Esc pressed once to
  skip the opening movie (a second quits from the level), the same
  screens with no profile, an empty one and the test mod; nothing
  written but the script's cache in the profile; safe mode; the
  content system, mods, package and install unchanged: 0 problems,
  the same record twice. The engine's level loop never waits, so the
  check's clock moves 33 ms with each screen it shows (`frameMillis`;
  0 for the others, whose waits move it).
- The `levels` record changed with P7.7a: four maps' `.int` files are
  spelled `L1A`, `L1B` where the maps are `L1a`, `L1b`, which the
  engine looked for only in the maps' spelling before; read as
  Windows reads them, any case, their actors get 44 strings more.
- Not done: the game played on with a mod's file changing what is
  shown; `Default.ini`'s line more changes nothing the first screens
  show.

P7.8, the rest, audited as P7.1 audited the others, from each engine's
code: none gave content support, so none of the features applied.

- **LEGO Island** (`legoisland`) and **LEGO Alpha Team** (`netimmerse`)
  play their own programs on the x86 host, each through a `mapPath` of
  its own: the install's Windows path (and for LEGO Island the CD's
  drive) is the game folder, read after the save folder, which every
  write goes to. The programs and the DLLs they import are loaded from
  the game folder directly, not through it. LEGO Island reads its
  `.si` files, whose objects' data is interleaved by play time
  ([si.md](../engines/legoisland/formats/si.md)), and `WORLD.WDB`;
  Alpha Team its eight `.pac` archives, through its own
  `DDPackedDirFileLib.dll`, which also loads `Bhvr.pac`'s 74 DLLs
  itself ([pac.md](../engines/netimmerse/games/legoalphateam/formats/pac.md)).
- **Ultimate Yahtzee** (`yahtzee`) plays its program on the host's
  drives, C: the game with the save folder for its writes, D: the disc,
  each given no layers. Its DLLs, its help files and its CD music are
  read from the folders directly. Its files are loose; `SCRIPTS/*.RWX`
  are RenderWare's scripts, which its own DLL runs.
- **Murder on the Orient Express** (`awe`, with And Then There Were
  None, the engine's other game) is a native port: Reluva is the
  program, the game's files one archive (a folder, or And Then There
  Were None's own names over it), its saves and options in the save
  folder. Its scenes' scripts are the game's data, run by Reluva's
  interpreter (`game/script.cpp`), so a mod's run as the game's do. The
  game's DLLs on the host are only the tools'.
- **Clue** (`clue`) is a native port: its files found by name in the
  game's folders (`GameData`), the DDRV archives among them read by
  Reluva, its preferences and saves in the save folder. Its network
  play is Reluva's own protocol over UDP, each datagram with its
  version (`game/netplay.cpp`), a mismatch dropped.
- **Birth of the Federation** and **New Worlds** don't start a game yet,
  so, as the round says, they aren't audited: Birth of the Federation
  plays its menus and a new game's setup, which returns to the menu;
  New Worlds is played only in the viewer, its engine turned off. When
  Birth of the Federation is, one thing it does now stands against the
  obligations: it writes the options and setup to the install's
  `Stbof.ini`, as the game did (`writeStbofIni`), which a profile must
  keep in its own folder.

| Feature | LEGO Island | LEGO Alpha Team | Ultimate Yahtzee | Orient Express | Clue |
|---|---|---|---|---|---|
| Choices, safe mode, packages, provenance, signatures, shared profiles | needs: content support, which these come with | needs: as LEGO Island | needs: as LEGO Island | needs: as LEGO Island | needs: as LEGO Island |
| Mods over the game's files | needs: the layers in its `mapPath`, under the save folder, the CD's drive too, and the programs loaded through them | needs: as LEGO Island, with no CD | needs: the layers on C: and D:, and the DLLs, help and CD music read through them | needs: the layers over its archive, as Generations' (P7.6) | needs: the layers in `GameData`'s folders |
| Rebuilt archives | no: a `.si`'s members are interleaved by time, so a mod gives a whole `.si` | needs: the game's own DLL reads the `.pac`s, as NFS's programs read their `.viv`s; it opens a member's name loose first, so a loose member would win over the profile's order | no: its files are loose | no: its files are loose | no: Reluva reads the archives, so a mod gives a whole one |
| Package layout | needs: `lego/data`, `lego/Scripts` | needs: the game's top, where its `.pac`s are | needs: its folders (`SCRIPTS`, `TEXTURES`, `WAVES`, `DLLS`...) and the disc's | needs: its folders (`Text`...) | needs: `Data` and its folders |
| Code patches | needs: `ISLE.EXE` and `LEGO1.DLL`, as each loads | needs: the program and the DLLs it imports; `Bhvr.pac`'s DLLs, loaded by the game's own loader, are out of the patcher's reach | needs: the program and its DLLs | no: no program of the game's runs | no: no program of the game's runs |
| Scripts | needs: limits of their own and the start running them | needs: as LEGO Island | needs: as LEGO Island | needs: as LEGO Island | needs: as LEGO Island |
| Fingerprints | no: no network play | no: no network play | no: no network play | no: no network play | needs: its protocol is Reluva's own, so, as Midtown Madness 2's, the fingerprint goes in its connect |
| Captured mods | needs: the release's files (`officialFiles`), made from the game | needs: as LEGO Island | needs: as LEGO Island | needs: as LEGO Island | needs: as LEGO Island |

None keeps a CD key in its install. The LEGO games keep files of the
player's there that a capture must leave out (`secretFiles`, P7.8e):
LEGO Island's `INSTALL.LOG` (the installer's, with the machine's paths)
and its saved games, Alpha Team's `Config.txt` and `Game.txt`. The
others' settings and progress are in the save folder, or in a registry
the host keeps in memory. Clue's
`Prefs.ini` is read once, into its preferences, and stays in the
release. A mod that replaces a hosted game's program brings code of its
own, held as code is in the other hosted games.

So P7.8's parts, an engine each, then the real games:

| Part | What | State |
|---|---|---|
| P7.8a | Ultimate Yahtzee: the layers on its drives, choices, the layout, patches, scripts | done |
| P7.8b | LEGO Island and LEGO Alpha Team: the layers in their `mapPath`s, choices, the layouts, patches, scripts; Alpha Team's `.pac`s rebuilt if the game reads no loose file first | done |
| P7.8c | Murder on the Orient Express and And Then There Were None: the layers over their archive, choices, the layout, scripts | done |
| P7.8d | Clue: the layers in its folders, choices, the layout, scripts, a fingerprint in its connect | done |
| P7.8e | The releases' files for captured mods, and a content check held with each real game | done |

P7.8a, in `src/engines/yahtzee/`:

- **Mods over its drives** (`content.*`, `host.cpp`): the session's
  folders over the target's (`contentFolderLayers`), laid out as an
  import is, the disc's files at the top and the game's in `YAHTZEE`.
  Each drive reads them from where its root is (`driveLayers`): D:, the
  top, as they are; C:, the game's folder, each one's `YAHTZEE`, with
  the names it hides there. A choice of the release's file is met by
  the target's. The help files and the CD music are read through the
  drives too (`retailFile`), a mod's track played as the game's.
- **Code from the release alone**: a program or DLL the game asks for is
  read from the drives' own files, never a layer's or a copy the game
  wrote (`Win32Process::ownPath`); before, a DLL the game had written in
  its save folder would have been loaded. The host loads the programs
  from the game's folder, as before.
- **Patches** (P6.7): to the edition's program, `MSS32.DLL` and
  `SMACKW32.DLL`, at the game folder's top, reviewed against them
  (`reviewFolderPatches`) and applied as each loads (`loadRetailImage`).
  RenderWare's DLLs and the C runtime's, in `DLLS`, aren't at the top,
  where patches are reviewed, so aren't patched.
- **Scripts** (P6.8): limits of their own (never a program, a patch or a
  script), run at the start over the layers, their files kept in the
  profile's `.reluva-cache`, which C:'s writable copy keeps from the
  game.
- **The start** (`startContent`): the profile's settings started as the
  game's, each file of the `WINDOWS` folder (an edition's `.INI`)
  copied where the profile has none.
- **The layout** (`contentLayout`): an import's `YAHTZEE` folder and
  its movies (`*.smk`); a game folder alone, its folders, help and music.
- Tests: `yahtzee.unit.content` (layers on each drive, cases and hidden
  names; reads with a profile, a mod's DLL refused; writes to C:'s copy
  only, a DLL the game wrote never read as code; an empty profile the
  same as none, a disabled mod's files unread; a patch agreed to and
  applied, refused when made for other bytes; scripts; the start and the
  settings; the layout). Each check was shown to fail with the code it
  guards broken. Not tested apart from a run: the help and the CD music
  read through the drives, and the engine's start giving the host the
  layers and patches.

P7.8e, with Ultimate Yahtzee (the multilingual disc, extracted, and
the English edition installed from it):

- **Release files** (`officialFiles`,
  `src/engines/yahtzee/release_files.cpp`): every file of the disc's
  `YAHTZEE` folder, all three editions' games, 368, and the movies and
  marker an import keeps at the top, 371 in all, made from the disc and
  checked against each edition's import (no name holds other bytes in
  another edition). A capture is named from the folder captured, and
  an install is the game's folder alone, so each of the game's files is
  listed again without `yahtzee/`. The install's files are the disc's
  `YAHTZEE` folder's, but for `LISEZMOI.TXT`, which it lacks. The CD's
  music, which an import of the disc's image rips, isn't listed: its
  WAV files are Reluva's, not the release's. Test:
  `yahtzee.unit.content` (*official files*: the count, names once in
  lower case and signed, the three programs' signatures, each of the
  game's files under an install's name too). With the real game
  (`capture-check`), on the disc's root: a copy with
  `YAHTZEE/SCRIPTS/BATCUP.RWX` changed, a file added and
  `YAHTZEE/YAHTZEE.EXE` changed, against a release with
  `YAHTZEE/README.DEU` taken away: the changed and added kept as a mod,
  the program left out, the file taken away named as official and
  still missing, both folders unchanged, 0 problems. On the install
  the same, with `README.TXT` and `DLLS/WINNT/MFC40.DLL` taken away,
  both named as official.
- **The content check** (`content-check`,
  `src/engines/yahtzee/tools/retail_check.cpp`; the game-files test's
  `content` step): the files the game's Windows finds on C: and D:
  with no profile, 883 on the disc (486 on the install, D: its own
  folder, as it holds `YAHTZEE.ID`); 33 data files read as Classic
  opens and rolls; the test mod's copy of `ENGLISH/ECONES1.RLE`, a
  patch to `YAHTZEE.EXE`, a script, and a rival's
  `ENGLISH/EPNTCON1.RLE` chosen against; the same files with an
  empty profile, the test mod's added with it; the program patched as
  it loads; Classic reaching the table and rolling, reading the test
  mod's copy; nothing written outside the profile; safe mode; the
  content system, mods and game unchanged: 0 problems, the same record
  twice, and on the install too.
- Not done: a mod's file seen changing what the table shows; the copy
  is the same picture.

P7.8e, with Murder on the Orient Express (the English 1.0 CDs, an
install from them, and Patch 1) and Clue (the 2.0 CD, an install from
it, and the 2.2 patch):

- **Release files** (`officialFiles`):
  - Orient Express (`src/engines/awe/motoe/release_files.cpp`): the
    7,875 files the CDs' cabinet installs, as Reluva's import puts
    them, and Patch 1's own four in place of theirs (`motoe.exe`,
    `Text/acts.txt` and two scenes; its `ac.ico` and `readme.txt` are
    the CD's): 7,879. The install is the import, byte for byte, but for
    three `Thumbs.db` that Windows' Explorer wrote, which a capture
    leaves out since P8.6. The patch is an InstallShield setup program that holds its
    cabinet as it is, each file after its name, a copy of it as
    `Disk1\<name>`, a version and its size: cut out and read by
    `unshield`, as Reluva can't import it. Its scene
    `Athens.16_02.Radio.ac2` starts as the CD's does, so the two are
    told apart by their size. The list is a table of plain constants:
    so many `std::string`s in one initializer ran the compiler out of
    memory.
  - Clue (`src/engines/clue/release_files.cpp`): the CD's 470 files, an
    install's under the names its setup gives them, each of them one of
    the CD's (`Data/US/UI/ui.res` as `Data/Classic/UI/ui.res`), and the
    2.2 patch's 10, copied to the top: 806.
- **The player's own** (`secretFiles`): Clue's `Uninst.isu`, the
  installer's log of what it put where, which the uninstaller reads
  (encoded); none for Orient Express, whose settings and saves are in
  the save folder.
- **The content checks:**
  - Orient Express (`src/engines/awe/tools/content.cpp`, the shared
    search-set check of P7.6): 7,879 files played; the test mod's
    `text/acts.txt` with a line more, from a package, the rival's
    `elements/binks/athensglow.bik` left to the release; three runs of
    20 s, the same screens with an empty profile as with none: 0
    problems.
  - Clue (`src/engines/clue/tools/content.cpp`, the folder check of the
    LEGO games, with no program to patch): the files GameData takes by
    each name, 335 on the install (468 on the CD); the test mod's copy
    of `Data/Classic/UI/14ptfont.res`, the rival's
    `Data/Classic/UI/16ptfont.res` left to the release; the game run to
    its menus: 0 problems, on the CD too. The check compared the copy's
    name as the release spells it with the lower-case names it opened;
    it lower-cases both now.
- **The capture checks:**
  - Orient Express: the install, Patch 1's files copied in, a scene
    changed past its first bytes, `Text/interface.txt` changed and a
    file added, against the import: the patch's four named official
    and still missing, the changed and added kept, the `Thumbs.db`
    kept, both folders unchanged, 0 problems.
  - Clue: the install with the 2.2 patch copied in, `ui.res` changed
    past its first bytes and a file added, against the install: the
    patch's 10 named official, the two kept, `Uninst.isu` left out,
    both folders unchanged, 0 problems.
- Tests: `awe.unit.content` and `clue.unit.content` (*official files*:
  the counts, each once and signed, the patches' beside the releases',
  the player's own apart). Each check was shown to fail with the code
  it guards broken.
- Not done in P7.8e, and done in P8.6: Windows' `Thumbs.db`, wherever
  Explorer writes one, was kept in a capture as a mod's file; Clue's
  saved games, in its `SaveGames` folders, weren't named.

P7.8e, with LEGO Island (the English 1.0 CD, imported, and its
install) and LEGO Alpha Team (the English CD, installed):

- **Release files** (`officialFiles`,
  `src/engines/{legoisland,netimmerse/alphateam}/release_files.cpp`):
  - LEGO Island: an import's 52 files, the CD's `DATA/DISK` programs
    and its `LEGO` folder; and the 6 the installer adds to the install
    from the CD's setup (`Msreg.ini`, `Msreg32.dll`, `Msrun.exe`,
    `README.HLP`, `Uninst.exe`, `UNINST.INI`), 58 in all, each made
    from the CD and checked against the import and the install.
  - LEGO Alpha Team: the 21 files the installer's cabinet puts in the
    game's folder, the CD's intro movie, and the low resolution's
    `LMap.pac`, which the setup installs if chosen in place of the
    other: 22 entries, made from the cabinet (unpacked with `unshield`, as
    Reluva's reader doesn't read its version) and checked against the
    install.
- **The player's own** (`secretFiles`): LEGO Island's `INSTALL.LOG`
  (the date and the machine's paths), `Players.gsi` and `History.gsi`;
  Alpha Team's `Config.txt` (the CD's drive and the display) and
  `Game.txt` (the settings and progress), which the cabinet has empty
  and the install names the machine in.
- **Each archive's own name** is never one of its members:
  `Ambient.pac` and `LMap.pac` each list an empty entry named as
  themselves (`formats/pac.md`). Before, the player took `Ambient.pac`
  for a loose member, so read the release's even when a profile had
  rebuilt it, and a whole archive at a layer's top was rebuilt as its
  own member. The real game's content check found it.
- **Captures** (`surveyContentCapture`): a file signed as an official
  file was called "still missing", left to the release, even when an
  original of its name has the same signature, so a change past its
  first 5,000 bytes (a member of a `.pac`) was lost. It is now that
  original changed, kept; another release's file, beside an original
  that isn't it (the other `LMap.pac`), is still missing.
- **The content check** (`content-check`, shared by the hosted games
  whose own program finds their files,
  `src/devtools/folder_content_check.*`, with
  `src/engines/legoisland/tools/content.cpp` and
  `src/engines/netimmerse/tools/content.cpp`): the files the program finds by each name with
  no profile, an empty one and the test mod; a run with no profile, a
  test mod's copy of a file it reads, a patch to the program and a
  script, a rival's file chosen against; the patch applied as the
  program loads; a run with the mods reading the copy and not the
  rival's; writes only in the profile's folder; safe mode; the content
  system, mods and game unchanged.
  - LEGO Island, on the import: 52 files, 57 with the mod; the copy
    `lego/data/act1inf.dta`, the rival's `lego/data/imaininf.dta`;
    run 600 frames into the island: 0 problems.
  - LEGO Alpha Team, on the install: 23 files, 29 with the mod; the
    copy `Ambient.pac/E0000.DDS` in a folder of members, the rival's
    `Ambient.pac/E0010.DDS`; run 300 frames, reading `Ambient.pac`
    rebuilt in the profile's folder, with the copy and without the
    rival's marker: 0 problems.
- **The capture check** (`capture-check`):
  - LEGO Island: its install, against the import, with a world's
    `ACT1INF.DTA` changed past its first bytes, a file added, a saved
    game, and `ISLE.EXE` changed: the two kept, the program and
    `INSTALL.LOG` and the save left out, the installer's 6 files named
    official and missing, both folders unchanged, 0 problems.
  - LEGO Alpha Team: a copy of the install with a member of `Etc.pac`
    changed, a file added, `LEGOATeam.exe` changed and `Fin.pac` taken
    away: `Etc.pac` and the file kept, the program, `Config.txt` and
    `Game.txt` left out, both folders unchanged, 0 problems.
- Tests: `legoisland.unit.content` and `netimmerse.unit.content`
  (*official files*: the counts, names once in lower case and signed,
  the programs' signatures, the player's own named apart);
  `netimmerse.unit.content` (an archive's own name in its listing, in
  the loose members, a whole archive and the layout);
  `common.unit.content_capture` (a file changed past its first bytes,
  another release's beside an original). Each check was shown to fail
  with the code it guards broken.

P7.8b, in `src/engines/legoisland/` and `src/engines/netimmerse/`:

- **Their own `mapPath`s, not drives:** each program is told it was
  installed under `C:\Program Files\`, so C:'s root isn't the game
  folder as it is Jedi Knight's, and the drives' writable copy would
  change where its saves go. Each `mapPath` reads instead the save
  folder, then the layers, then the game folder: a shared lookup
  (`findLayeredPath`, `common/content_folders.*`) gives the highest
  layer's file or folder of a name, never a layer's manifest, staging
  names or the names a choice hides there. A folder is the first that
  has one, its listing not merged. Programs and DLLs are read from the
  game folder alone, whatever asks (`LoadLibraryA` finds DLLs by
  `mapPath`), and names at the save folder's top starting `.reluva-`
  (a script's cache) are never the program's, read or written.
- **LEGO Island** (`content.*`, `host/game_process.cpp`): the layers
  over the game folder, laid out as an import is (`lego/data`,
  `lego/Scripts`), seen by each name the program has for it: the
  install folder by its long and short names, and the CD's drive. A
  mod gives a whole `.si`. Patches (P6.7) to `ISLE.EXE` and
  `LEGO1.DLL`, applied as each loads, before Reluva's turning by time
  looks for the code it replaces (a patch to that code leaves the
  original's turning). Scripts (P6.8) with limits of their own: a `.si` whole
  (the CD's 27 hold 570 MB), never a program, a patch or a script. The
  layout (`contentLayout`): its `lego` folder. The settings are the
  engine's options, which every profile shares; the saved games are the
  profile's own, a new one starting with none.
- **LEGO Alpha Team** (`alphateam/content.*`, `alphateam/game_process.cpp`):
  the layers over the install folder. The game opens each archive
  member's name loose in its install folder before the archives, and
  reads the loose file when there is one (seen with the game, in
  [pac.md](../engines/netimmerse/games/legoalphateam/formats/pac.md)).
  Read straight from the layers, a lower mod's loose member would then
  beat a higher mod's archive, so the archives are rebuilt (E5) and a
  member's name read loose comes from the install alone: a layer's
  folder at the top named as one of the release's archives (`Etc.pac/`)
  holds members that replace or join its own, a file at a layer's top
  named as a member replaces it, and the archive is built from the
  highest whole one and the member folders and loose members above it,
  in order (`generatedLayers`, over `generateContentContainer`, as NFS's
  `.viv`s are), each member keeping the release's date, by a writer of
  the game's layout (`writePac`), which the game reads as its own.
  Only the release's archives are: the game is given its own eight. A
  choice may name a member (`etc.pac/<member>`). `Bhvr.pac` is code,
  its 74 DLLs run by the game's own loader, so it is the game folder's
  alone, never rebuilt, and no script writes it. Patches (P6.7) to
  `LEGOATeam.exe` and the DLLs at the game's top, applied as each loads
  (the `Bhvr.pac` DLLs are out of the patcher's reach). Scripts (P6.8)
  with limits of their own (an archive whole: `Ambient.pac` is 127 MB).
  The layout: the archives, whole or as folders of members, and their
  members loose. The
  settings and progress (`Game.txt`) are the profile's own.
- Tests: `common.unit.content_folders` (*layered paths*: the highest
  layer's in any case, by `\` or `/`, a choice hiding a layer's file by
  name and by a folder whole, the manifest and staging names unseen, a
  folder the highest's, the top the release's, never out of a folder by
  `..`); `legoisland.unit.content` (reads by each name, a mod's DLL
  never loaded; writes to the save folder only, read back first, a DLL
  the game wrote never read as code, the cache unseen and unwritable;
  an empty profile the same as none, a disabled mod's files unread; a
  patch agreed to and applied to `ISLE.EXE` alone, refused when made
  for other bytes; scripts; the start; the layout);
  `netimmerse.unit.content` (the writer read back by the reader; an
  archive rebuilt from a mod's members with the release's dates, a whole
  one read as it is; a mod's DLL and `Bhvr.pac` never read; a choice of
  the release's member kept; a whole archive above member folders, and
  one a choice leaves out; a loose member in the rebuilt archive in the
  layers' order, never read loose from a layer; writes to the save
  folder only; an empty profile the same as none; patches; scripts, a
  member among their files; the start; the layout). Each check was shown to fail with the
  code it guards broken, but the writer's refusal of an archive of 4 GB
  or more, which would need one. Not tested apart from a run: the
  engines' starts giving the players the layers and patches. With the
  game, Alpha Team played a mod's member, given loose and in an
  `Etc.pac/` folder, from the rebuilt `Etc.pac` (`at-run -layer`); LEGO
  Island hasn't been run with a mod.

P7.8c, in `src/engines/awe/`:

- **Mods over the archive** (`content.*`, `ui/page.cpp`): Reluva is the
  program and reads every file of the game through one archive, so the
  layers go over that archive, as Generations' do (P7.6): the release
  as the game opens it, then each mod's folder above it, the later
  higher, in a search set the game reads as its archive. And Then There
  Were None reads a mod's folder as it reads its install
  (`GameInfo::layerFiles`): a mod's `.act`, `.aca`, `.acg` or `.acv` is
  read by the plain name, unscrambled, and a mod's plain `.txt` is above
  the release's `.act` of that name. The games have no mods of their
  own, so every layer is a folder of files. A choice may keep the
  release's file; one the release can't meet is told in the log.
- **Scripts** (P6.8) with limits of their own (a movie whole: Orient
  Express's 46 hold 570 MB), never a script: no program of the game's
  runs, so a mod has no other code. Their files go just above their
  mod's, cached in the profile's `.reluva-cache`.
- **The layout** (`contentLayout`): the release's folders at its top,
  as it spells them (`Text`, `FMV`...).
- **Settings and saves:** a profile's first start takes the game's
  `options.ini`, which the profile keeps after; its saved games
  (`Saved.Games`) are its own, a new one starting with none.
- Tests: `awe.unit.content` (reads with a profile and without, the
  later mod above; a choice of the release's file kept, and one it
  can't meet told; a mod's `.act` read by its plain name, a mod's
  `.txt` above the release's `.act`, each name listed once; an empty
  profile the same as none; the options taken once and never
  overwritten; the layout, and none for a game the engine doesn't
  have; scripts, their file above their mod and below the next). Each
  check was shown to fail with the code it guards broken. Not tested
  apart from a run: the game's pages reading through the profile.
  Neither game has been run with a mod.

P7.8d, in `src/engines/clue/`:

- **Mods in its folders** (`content.*`, `game_data.cpp`): Reluva is the
  program and finds each file by its name alone in the game's folders,
  the first of a name winning: the game folder's top, then an
  install's `Data/Classic` or the CD's `Data/US` (or `UK`),
  `Data/ClueSpecific` and `Data/LangIndepend`, each with its folders
  (`UI`, `Resource`, `Text`...). A mod's folder is searched the same
  way, before the release's, the later mod first, whichever layout it
  has, so a mod made for an install plays on the CD too. A file
  elsewhere in a mod isn't the game's, nor its manifest. As the game
  finds a file by its name, a mod's file in another of the game's
  folders than the release's is the same file to the game, but not a
  conflict to the manager, whose choices name a file by its place. A
  choice may keep the release's file; one the release can't meet is
  told in the log.
- **Scripts** (P6.8) with limits of their own, never writing a script:
  no program of the game's runs. Their files go just above their mod's,
  cached in the profile's `.reluva-cache`.
- **The layout** (`contentLayout`): the release's folders at its top
  (`Data`...).
- **Settings and saves:** a profile's first start takes the game's
  `preferences.ini`, which the profile keeps after; its saved games are
  its own, a new one starting with none. `Prefs.ini`, the original's,
  is read only while there are no preferences, and is the release's or
  a mod's file.
- **The fingerprint in its connect:** the protocol is Reluva's own, so
  each side's fingerprint (P6.3) goes in the join, as Midtown Madness
  2's does: "connect" carries the player's, "accept" the host's
  (protocol version 3). Files that differ let the player in, told in
  everyone's chat, unless the host plays only with the same files (the
  option `same_files`), which refuses it. An empty fingerprint is never
  compared.
- Tests: `clue.unit.content` (a mod's folders found first, the later
  above, as an install's and as the CD's, its top as the game folder's,
  elsewhere in it and its manifest never; a choice of the release's
  file kept, and one the release can't meet told; an empty profile the
  same as none; the preferences taken once and never overwritten; the
  layout and the option; the fingerprint; scripts, their file above
  their mod); `clue.unit.network` (*other files*, *same files only*:
  let in and told, or refused; none compared without a fingerprint on
  both sides). Each check was shown to fail with the code it guards
  broken. Not tested apart from a run: the engine giving the front end
  the layers and the option. Clue is run with a mod in P7.8e.

P7.9, acceptance: each Phase 7 feature held to the obligations in
[Adapter obligations](#adapter-obligations), in each engine that took
it up, beside the rounds' own checks, which are on synthetic data; and
with the real games, all of them owned: those of P6.10, Need for Speed
II SE, Jedi Knight, Mysteries of the Sith, Star Trek: Generations, Deep
Space Nine: Harbinger and The Fallen, Ultimate Yahtzee, LEGO Island,
LEGO Alpha Team, Murder on the Orient Express and Clue. And Then There
Were None, which shares Orient Express's engine, isn't owned.

| Feature | Taken up in Phase 7 by | How the obligations hold | Checks |
|---|---|---|---|
| Content support: choices, safe mode, packages, provenance, signatures, shared profiles | NFS II SE (NFS III's), Jedi Knight, Mysteries of the Sith, Generations, Harbinger, The Fallen, Ultimate Yahtzee, LEGO Island, LEGO Alpha Team, Orient Express and And Then There Were None, Clue | The release only read; an empty profile plays as none, a disabled mod's files are never seen, safe mode plays what no profile plays; every write in the profile's save folder | each engine's `unit.content`; `common.unit.content_*` |
| Mods over the game's files | The hosted games on the host's drives (`Drive::layers`) or their own `mapPath` (the LEGO games); the native ones over their search set (Generations, Harbinger, Orient Express), their packages' paths (The Fallen) or their folders (Clue) | Each read the game makes goes through the layers, the later mod above; a choice is met by the release, whose files only a choice hides; what the game writes is copied into the save folder first (`Drive::writable`), so its folders stay as they are | `common.unit.content_folders`, `common.unit.windows`, each engine's `unit.content` |
| Package layouts (P6.9d) | Midtown Madness 2, Elite Force, NFS II SE, and every engine above | A layout only places a package's files in the mod it makes; a package it can't place is left to the player | `common.unit.content_layout`, each engine's `unit.content` |
| Rebuilt archives (P6.6) | NFS II SE (the CD's archives), LEGO Alpha Team (its `.pac`s, as its own DLL reads them) | A derived file of the session's layers in the profile's cache, the release's own unchanged; code (`Bhvr.pac`) never rebuilt | `nfs.unit.content`, `netimmerse.unit.content` |
| Code patches (P6.7) | Elite Force's single player DLLs, NFS II SE's CD program, Jedi Knight, Mysteries of the Sith, Ultimate Yahtzee, the LEGO games; shared as `x86::applyContentPatches` | Applied only once agreed to, to the bytes named, in memory, inside the module's image; a program or DLL is loaded from the release alone, never a mod's or one the game wrote | `common.unit.content_patch`, each hosted engine's `unit.content` |
| Scripts (P6.8) | Midtown Madness 2, Elite Force, NFS II SE and every engine above; shared as `runContentFolderScripts` and `runContentSetScripts` | Run only once agreed to, within each engine's limits, never writing code; their files in the profile's cache, just above their mod | `common.unit.content_script`, `common.unit.content_folders`, each engine's `unit.content` |
| Fingerprints (P6.3) | Midtown Madness 2 and Clue (in their joins), NFS III and II SE (an exchange beside the game's protocol), Jedi Knight and Mysteries of the Sith (in DirectPlay's join) | Read-only; other files let a player in and are told of, unless the player plays only with the same files; a side without one is never compared | `age.unit.network`, `nfs.unit.network`, `common.unit.windows`, `clue.unit.network` |
| Captured mods (P6.9g) | Every engine above, Midtown Madness 2 and NFS III: the releases' files (`officialFiles`), and the player's own (`secretFiles`) for Clue and the LEGO games | The copy and the release only read; official files, changed programs and the player's own never kept; a file signed as official is kept when an original of its name is signed the same, as that original changed | `common.unit.content_capture`, each engine's `unit.content` |

With the real games:

- **The content checks**, each game's game-files test's `content` step
  (LEGO Island's, Alpha Team's, Orient Express's and Clue's new,
  above), run again with the build that ends Phase 7, each against the
  record its round made: 0 problems for all eighteen, every record the
  same. Midtown Madness 2, NFS III, NFS II SE, Elite Force's 1.0, 1.2
  and 1.2 + Expansion Pack, Jedi Knight, Mysteries of the Sith,
  Generations as Reluva's import, Harbinger's two CDs, The Fallen,
  Ultimate Yahtzee's disc, LEGO Island's import, Alpha Team's install, Orient
  Express's install (three runs of 20 s, the same screens each time),
  and Clue's install, CD and install with the 2.2 patch.
- **The capture checks** of release against release, which need no copy
  made by hand, again: Elite Force's 1.2 against 1.0 (2 files kept),
  its Expansion Pack against 1.2 (47), Midtown Madness 2's install
  against its CD (17) and NFS III's (17), each as its round found, both
  folders unchanged. P7.8e's change to how a capture tells an official
  file changed from another release's file left them as they were.
- **Two copies of the real game with other files.** Two runs of NFS II
  SE's own program on the host, on one machine (127.0.0.2 and
  127.0.0.3), linked by the game's serial link (a TCP link,
  `-serial`), each with a fingerprint of its own (`-content`), driven
  through its menus to *connect*. Both sides told of the other's files
  once the link was made, in the log the player's notice comes from,
  and the game went on to its lobby. With the second copy playing only
  with the same files (`-samefiles`), it told of them and cut the link,
  and none of the game's messages went over. With the same fingerprint
  on both and `-samefiles`, neither told of anything, and the lobby was
  reached. The exchange is NFS III's host's, which NFS II SE plays
  through; NFS III's own program wasn't run this way.

Found by this round: nothing in the code. The first reruns of Jedi
Knight's and Mysteries of the Sith's checks were refused (*Unsafe
linked mod file*): copies made by an earlier round's capture check were
hard links of the install's files, which the content system refuses, as
it refuses any file with other names; with the copies gone, both
passed. The rounds' own checks with the real games had found and fixed
what they found, each in its round: the scripts' cache seen by a hosted
game as its own folder (P7.5b), a damaged member of Generations' `GALORN1.DAT` taken
as the file a mod replaces (P7.6d),
an archive's placeholder member named after it (P7.8e), and a capture
missing a change past a file's first bytes (P7.8e).

Not done, carried forward:

- What Phase 6's acceptance carried forward: the launcher's windows for
  these features not drawn in a test; shared identical files on a disk
  that clones, with the real stores; a real mod's installer or signed
  package.
- Between two machines, or two copies with other files: Midtown
  Madness 2's join, Elite Force's warning, Jedi Knight's and Mysteries
  of the Sith's DirectPlay join, and Clue's connect. Each was tested
  with two sides in one process; NFS II SE's alone with two real
  copies.
- The games played on with a mod's file changing what is shown
  (Generations, Harbinger, The Fallen, Ultimate Yahtzee); their checks
  stop at the first screens, which the files replaced don't change.
- An engine's own start giving the session its layers, patches,
  scripts and fingerprint is tested through the content checks, which
  take the same steps, not apart.
- Code a patch can't reach: Alpha Team's `Bhvr.pac` DLLs, which its own
  loader loads, and Ultimate Yahtzee's RenderWare DLLs, below the top
  (both done in T43).
- Windows' `Thumbs.db` is kept in a capture; Clue's saved games aren't
  named as the player's (both done in P8.6); Orient Express's Patch 1 isn't imported by
  Reluva (its files were read from its installer by hand); And Then
  There Were None not run under a profile.
- Birth of the Federation and New Worlds not audited, as they don't
  start a game yet; Birth of the Federation writes `Stbof.ini` into the
  install, which a profile will need kept in its own folder.

Phase 7 was accepted as it stands on 2026-12-19, with the items above
carried forward.

### Phase 8 status

Phase 8 makes what Phases 6 and 7 built usable and proven: the
launcher's windows for the content system used and tested, the network
checks between two real copies of each game that has them, a capture's
rules for files no game owns, and each engine's start held to its
session apart from the content checks. Reluva stays offline, as in
Phase 7. As the owner chose it, the games' own play (Birth of the
Federation, And Then There Were None, New Worlds) waits for a later
phase.

| Round | What | State |
|---|---|---|
| P8.1 | Audit: every window and question the launcher shows for the content system (the Mods window, profiles, choices, packages and their layouts, sources and signers, the code and script questions, captures, safe mode), what each does through `ContentManager`, and how a test can draw and drive the launcher without a display; and what each engine's start hands the session (layers, patches, scripts, fingerprint) that only the content checks cover | done |
| P8.2 | The launcher's content windows under test, headless: each window drawn, driven by its controls, and its result checked in the content system's files | done: 36 cases in `tests/gui/`, P8.2a to P8.2d below; two faults found and fixed |
| P8.3 | The launcher used with real games, a hosted one (Need for Speed III), a native one (Midtown Madness 2) and one of folders (Clue): mods added from a folder and a package, profiles made, shared and chosen, a conflict chosen, code agreed to, a capture kept, safe mode; what is awkward or wrong fixed | done: `tests/gui/gamedata.cpp` (`gui.gamedata.launcher`), one walkthrough for each, run by the game's variable (`RELUVA_NFS3`, `RELUVA_MM2`, `RELUVA_CLUE`) and skipped without it: the game added with Add Game..., a profile made, a mod from a folder with a changed copy of one of the game's files and a script with a setting, a mod from a package not laid out for Reluva (Need for Speed III's car in place of the game's first, Midtown Madness 2's tuning file, Clue's font), a patched copy's changes kept, all three enabled and the file two of them have taken from the folder mod, the script's setting saved, the profile exported and imported, the start with its code agreed to and what it hands over checked, and safe mode. And Elite Force's (`RELUVA_STVEF`), left from P8.2b: its patch and expansion kept apart as releases in a copy of its folder, and the release chosen without a profile and for one, which the start mounts. Run with NFS III, MM2, Clue's install, CD and 2.2, and Elite Force's three releases. Two awkward things found, now fixed: taking back a profile of the player's own asked for every mod without a package ID by hand, though each had one match by name; and the profile came back with the name of the one it was shared from, so the profile box showed two alike |
| P8.4 | Each engine's start held to its session apart from the content checks: the layers, patches, scripts, fingerprint and same-files setting it gives the game | done: P8.4a and P8.4b, below |
| P8.5 | Two real copies of the game with other files, on one machine (127.0.0.x), as NFS II SE's were in P7.9: Need for Speed III's own program, Midtown Madness 2's join, Jedi Knight's and Mysteries of the Sith's DirectPlay join, Clue's connect and Elite Force's warning | done: each game's three cases, below |
| P8.6 | Captures: files no game owns (Windows' `Thumbs.db` and `desktop.ini`) left out by name in any folder; Clue's saved games named as the player's own | done, below |
| P8.7 | Acceptance: each round held to the obligations, with the real games | done; accepted |

Two machines, and macOS, need the owner's hardware: P8.5's copies
share one machine, and whether a second is tried is the owner's call.

P8.1, the audit: the launcher's windows for the content system, from
`src/gui/launcher.cpp`, and each engine's start, from its `Engine::run`.

**The launcher's windows.** What each does is done by `ContentManager`
(the Mods window's `_mods`) or `ContentStart` (a start's `_start`), each
of which is tested (`common.unit.content_manager`, each engine's
`unit.content`). No test draws any of the windows, presses a control or
checks that the control calls what it should with what it shows:

| Window | Opened by | What it does |
|---|---|---|
| *Mods: <game>* | **Mods...** | Profiles (select, *Vanilla (No Mods)*), the release played (`setOfficial`, `setTargetOfficial`), layers kept as releases (`keepOfficialLayers`), add-ons taken as mods (`takeAddOns`), the mods' list (`setEnabled`, `relocateMod`, `removeMod`, `refresh`), their order (`move`, `applyOrder`), the native mod (`setNative`), conflicts and choices (`chooseResource`, `unchooseResource`), advice, drafts (`openImportDraft`, `discardImportDraft`), sharing identical files |
| *New profile*, rename, duplicate | **New...**, **Rename...**, **Duplicate...** | `createProfile`, `renameProfile`, `duplicateProfile`, then `select` |
| Retire | **Retire...** | `retireProfile` |
| *Use a profile with missing mods?* | selecting such a profile | `select` |
| *Import profile*, *Leave Mods Out?* | **Import...** | `readProfileImport`, each slot's copy chosen or located (`rematchImport`), `importProfile`, `saveImportDraft` |
| Export | **Export...** | `exportProfile`, with or without links |
| *Where this package's files go*, *This package can't be added as it is* | **Add Mod Package...** | the layout's check, the player's placement, `importPackage` |
| *Check this mod's signer* | a package whose signer changed | `acceptSigner` |
| A mod's details | a mod in the list | where it came from (`provenance`, `setProvenanceNote`), its script's level |
| *Mod settings* | **Settings...** in a mod's details | the script's options and data, in the profile's folder |
| *Keep a patched copy's changes* | **Keep a Patched Copy's Changes...** | `surveyInstall`, then `captureInstall` under a name |
| *Start with these mods?* | **Start**, a profile with warnings or add-ons | `acceptWarnings` or `cancel` |
| *Run these mods' game code?* | **Start**, a profile with code | each script's level (`allowScript`), `runCode(true/false)` |
| *Start in safe mode?* | **Start** after a start that didn't end | `safe`, `retry`, `cancel` |
| Safe mode | **Start in Safe Mode** | `beginSafe` |

**How a test can drive them.** The launcher runs without a display on
SDL's offscreen video driver and software renderer: `reluva` started so
draws its list until stopped. What a test needs besides:

- A frame at a time: `Launcher::run` owns the loop, polling SDL's events
  and returning only on a start or quit. A step of one frame, which
  `run` calls, lets a test give input and look between frames.
- The controls by their labels: Dear ImGui's own hooks for a test
  engine (`IMGUI_ENABLE_TEST_ENGINE`, in its MIT-licensed core) report
  each item's ID, label and rectangle as it's drawn; Reluva's own
  implementation of them can find a button by its label and click it
  through ImGui's input queue. Dear ImGui's separate Test Engine, under
  a license of its own, isn't needed.
- The file dialogs: thirteen places call SDL's (`SDL_ShowOpenFolderDialog`
  and the rest), which answer on another thread
  (`pickFolderCallback`). One function the launcher asks through, which
  a test replaces with a path, keeps them out of tests.
- A game with content support and no real files: an engine's test game,
  as each engine's `unit.content` makes, in a scratch folder with
  `reluva.ini` and the content system's roots there.
- `reluva_gui` linked into `reluva-tests`, which it isn't yet.

**Each engine's start.** `ContentStart` gives the engine a target with
its session, its save folders and the approved patches, and the
engine's `run` hands them to the game: the layers, the patches, the
scripts, the fingerprint and *Network Play: Only Players with the Same
Files*, and the settings a profile starts with. Since P8.4a each engine
has one step for what its start gives its game, which its `run` and
its content check both call, and its unit tests call with a session:

| Engine | The shared step, and what it gives | Tested nowhere |
|---|---|---|
| Midtown Madness 2 | `age::startContent`: the scripts, the files mounted, the settings copied for the profile | |
| Need for Speed III, II SE | `nfs::startContent` into a `ContentFolderStart`: the layers and the patches | |
| Jedi Knight, Mysteries of the Sith | `sith::startContent`, the same | |
| Elite Force | `idtech3::startContent` into a `ContentGameStart`, and `mountStarted`: the profile bound, the scripts, the mod, the Expansion Pack's pak left out, single player's code and the patches to its DLLs | the settings, which `Session::run` reads from `settingsFolder`, tested on its own |
| Ultimate Yahtzee, LEGO Island, LEGO Alpha Team | each engine's `startContent`, the same as NFS's | |
| Generations, Harbinger, The Fallen, Orient Express | `run` giving the files its layers, and the settings and save folders, through a content check that calls `run` | |
| Clue | `run` giving `GameData` its layers, the same | |

What network play compares (P8.4b) comes from one step too,
`contentNetwork` (`src/engines/content_network.h`): the fingerprint of
what the target plays, on a copy of the target so the network's thread
may ask for it, and *Network Play: Only Players with the Same Files*,
read with the engine's own option as the launcher shows it: Midtown
Madness 2's and Clue's are checkboxes, on unless `"0"`; NFS's and Jedi
Knight's are lists, on at `"on"`. Each engine makes that option in one
function, which its options and its `run` both call. Elite Force has
no *same files*, only the notice of other files; its fingerprint, of
the mod played as well, is `startedFingerprint`, beside its start
step. `engines.unit.network` holds each engine's option against the
values it is set to, and the fingerprint with a profile and without;
`idtech3.unit.content` holds Elite Force's. What is left untested is
one line in each `run`, the step's two values to its network code,
whose own tests take them from there.

So P8.2's and P8.4's parts:

| Part | What | State |
|---|---|---|
| P8.2a | The launcher a frame at a time, its controls found by label (Dear ImGui's test hooks), the file dialogs asked through one function, `reluva_gui` in the tests | done: `tests/gui/launcher.cpp`, three cases (an empty list and Quit, a dialog cancelled, the Mods window and Add Mod Folder...) |
| P8.2b | The Mods window and the profiles' windows, with a test game: each control, and the content system's files after | done: `tests/gui/mods.cpp`, ten cases: the profile box, New, Rename, Duplicate and Retire, the boxes that enable mods, the load order's arrows, a native mod run as the game, the order mods ask for, a conflict's choices, Remove from List, Refresh and Find..., a profile with mods missing, and a game's add-ons taken. The release box and *Keep Them as Releases* need a game's own patch files, so they wait for P8.3; Share Identical Files, Open Folder and the unfinished imports go with P8.2c |
| P8.2c | Packages and their layouts, the signer, sharing profiles (import, export), captures, a mod's details and its script's settings | done: `tests/gui/packages.cpp` and `tests/gui/sharing.cpp`, fifteen cases: a package laid out for Reluva; Need for Speed III's car slots, a new car, one named by the player and one in place of the game's; a choice of layouts; a package refused for its programs; a new signer told and accepted; the player's note; a script's settings kept for the profile; a patched copy's changes kept; Share Identical Files; Export... and Import... of a profile; a missing mod located, or its package added, from the import window; imported without it; imports saved, continued and discarded; a file that isn't a profile. They found two faults, now fixed: Accept New Signer freed the record it was drawing, and crashed the launcher; and Refresh and Share Identical Files were past the Mods window's edge at its first size. Open Folder and a shared profile's Open link start the system's own programs, so they're left untested |
| P8.2d | A start's questions: the warnings, the code and the scripts' levels, safe mode's | done: `tests/gui/start.cpp`, eight cases: a start with no question; Start in Safe Mode; after a start that didn't end, Cancel, Safe Mode and Start with the Mods; the warnings, cancelled and agreed to; the mods' code cancelled, left out and run, and code refused for want of a version; a script let do all, files only or nothing; warnings then code in turn; mods that can't be used together, refused with the reason. What starts is checked, not the game run: whether it has its session, what code it may run, and each script's level |
| P8.4a | What an engine's start gives its game, made one step each engine's `run` and content check share, tested with a session: the layers, patches, scripts, settings and save folders | done: the hosted engines' `startContent` give their patches with their layers, in one `ContentFolderStart`, so the host takes its patches from the step too; Midtown Madness 2's `age::startContent` runs the scripts, mounts the files and copies the settings, in `run`'s order; Elite Force's `startContent` and `mountStarted` start what `Session::run` started in its own code. Each engine's unit tests take what the host gets from the step, and the content checks of NFS III and II SE, Jedi Knight and MotS, Elite Force's three releases, Midtown Madness 2, Ultimate Yahtzee, the LEGO games and Clue's three copies pass through it. Elite Force's settings are still read in `Session::run` |
| P8.4b | The fingerprint and *same files* from each engine's settings to its network code, with each option's own values | done: `contentNetwork` for Midtown Madness 2, NFS III and II SE, Jedi Knight and MotS and Clue, in place of four copies of the fingerprint and four readings of the option; Elite Force's fingerprint as `startedFingerprint`. Tested in `engines.unit.network` and `idtech3.unit.content`. Found: Midtown Madness 2 and Clue took their checkbox as on only at `"1"`, where the launcher shows any value but `"0"` as on, so a `reluva.ini` written by hand could show the option on and play it off; they now read it as the launcher does |

P8.5, two copies of each game on one machine. `reluva-tool run-copy`
(`src/devtools/run_copy.cpp`) runs one copy as the launcher starts it,
a profile through `ContentStart` and then the engine's own `run`,
without a window: keys come from a file as its lines are added, and
the screen is saved as PNG files as it goes. Its network is
`net::BoundSockets` (`src/common/net_bound.h`, tested in
`common.unit.net_bound`), which binds each socket to one of the
loopback's addresses, `127.0.0.2` to `127.0.0.7`, and sends what a
game broadcasts to the other copy's, so the two find and join each
other as on two machines. Three cases each, A hosting and B joining:

1. A with a mod and B with another: each is told the other plays other
   files, and plays on;
2. the host's *same files* on: B is refused, and told why;
3. neither with mods: B joins, and neither is told anything.

| Game | How the copies met | What was seen |
|---|---|---|
| Clue | A hosts, B connects to A's address | the three cases pass |
| Midtown Madness 2 | A hosts a Cruise, B joins from the session list | 1: both lobbies show *... plays other files than yours*; 2: B gets *The host plays only with players who have its files: the same mods, in the same order*, and A sees no one join; 3: *Player has joined*, with no notice |
| Need for Speed III | TCP: A hosts Client/Server, B joins A's address | 1: both show *The player at 127.0.0.x plays other files ...*; 2: A shows that it cut them off, as it plays only with players who have its files, and B is back at Connect Players; 3: joined, with no notice |
| Jedi Knight | DirectPlay's TCP join | 1: both warned, in the log and in the level together; 2: B turned away, and both told why; 3: joined, with no notice |
| Mysteries of the Sith | the same | the same as Jedi Knight's |
| Elite Force | Holomatch: B connects to A's server | 1: the server's console says the player plays other files than its own, and the player's that the server does; 2 (no mods): joined, with no warning. It has no *same files*, so no refusal to try |

The *same files* option is set as each engine's own kind (P8.4b):
`same_files=1` for Midtown Madness 2's and Clue's checkboxes,
`same_files=on` for NFS's and the Sith games' lists, where `1` is off.

Found, and fixed:

- In Midtown Madness 2's session list, Enter opened the host's options
  in place of joining: it took the eighth control of the screen as
  Join, which the meeting server's field had moved. Join is now found
  by name.
- Midtown Madness 2's refusal was cut at the dialog's edge; it now
  wraps, four lines at most.
- `run-copy`'s own faults, met on the way: it saved the black 2D
  surface Midtown Madness 2 hands under its 3D, and Need for Speed
  III's frames were empty until every one of the renderer's calls was
  passed on. Need for Speed III reads the mouse's motion, not its
  place, so a click first moves its cursor to the corner.

Found, and left as it is: a game folder reached through a symbolic
link (Mysteries of the Sith's, here) is refused by the content storage
on purpose, but the message, *Unsafe or inaccessible storage boundary
ancestor*, doesn't name the folder. Its real path was used. Two
machines, and macOS, remain the owner's to try.

P8.6, what a capture leaves out by name:

- **Files no game owns** (`writtenBySystem`, `src/common/content_capture.h`):
  `Thumbs.db` and `desktop.ini`, which Windows' Explorer writes in a
  folder it shows, and macOS's `.DS_Store`, by the last part of the
  name in any case, in any folder. A capture lists them apart and
  never keeps them; one the release has and the copy doesn't isn't
  counted as missing from it.
- **A folder of the player's own:** a name in `secretFiles` ending in
  `/` is a folder, all of whose files are the player's but those the
  same as an original. Clue names its two `SaveGames` folders, an
  install's `Data/Classic/SaveGames/` and the CD's
  `Data/LangIndepend/SaveGames/`: the program writes its saves there
  (its `SaveGames\`, 0x45e1e8) under names it gives them, which no
  install seen shows, so the folder is named and not the files. The
  folder's `placeholder.txt`, the same as the CD's, stays the game's.
- **Tested:** `common.unit.content_capture` (*survey*: a folder of the
  player's own, its file the same as an original, a name like the
  folder's that isn't in it; the system's files in three folders and
  any case, a name with `thumbs.db` in it that isn't one, and one the
  release has that the copy hasn't) and `clue.unit.content` (*saved
  games*: one in each folder, the placeholder, and a mod's file kept).
- **With the real games:** Orient Express's install against its import
  (P7.8e's copy): its three `Thumbs.db` left out as the system's, the
  three changed files kept, 0 problems. Clue's install with the 2.2
  patch, `ui.res` changed, a file added and a saved game in
  `Data/Classic/SaveGames`: the save left out with `Uninst.isu`, the
  two kept, 0 problems. Both folders were unchanged after.

P8.7, acceptance: each round held to the
[Adapter obligations](#adapter-obligations), with the build that ends
Phase 8.

| Round | What the obligations ask of it | How they hold | Checks |
|---|---|---|---|
| P8.1 | The audit names what was untested: the launcher's windows, and each engine's start outside the content checks | Each gap it found is a round below; none is left to the audit | the rounds' own |
| P8.2 | The launcher's windows do what `ContentManager` does, and nothing more: the release only read, every write in the content system's files, a question's answer the only way past it | Each window driven by its controls, headless, and the content system's files checked after; two faults found and fixed (Accept New Signer, the Mods window's width) | `gui.unit.*`, 36 cases |
| P8.3 | The same with real games, as a player uses them | Each walkthrough checks the content system's files after each step, and what the start hands the game; two awkward things fixed (a profile taken back, and its name) | `gui.gamedata.launcher` |
| P8.4 | Each engine's start gives the game what its content check was shown: the layers, patches, scripts, settings, fingerprint and *same files* | One step each engine's `run` and content check share (`startContent`, `contentNetwork`); a checkbox read as the launcher shows it | each engine's `unit.content`, `engines.unit.network`, `idtech3.unit.content` |
| P8.5 | Other files told of and let in, unless the player plays only with the same files | Two real copies of each game on one machine, three cases each; Midtown Madness 2's join and its refusal fixed | `common.unit.net_bound`; the runs, recorded above |
| P8.6 | A capture never keeps the player's own files, nor files no game owns | The system's files left out by name in any folder; Clue's saves by their folders | `common.unit.content_capture`, `clue.unit.content` |

With the real games, run again with that build:

- **The content checks:** each game's game-files `content` step
  against its record, as P7.9 ran them: 0 problems for all eighteen,
  every record the same. Midtown Madness 2, NFS III, NFS II SE, Elite
  Force's 1.0, 1.2 and 1.2 + Expansion Pack, Jedi Knight, Mysteries of
  the Sith, Generations, Harbinger, The Fallen, Ultimate Yahtzee's
  disc, LEGO Island's import, Alpha Team's install, Clue's install, CD
  and install with the 2.2 patch, and Orient Express's install. P8.4's
  one step for each start and P8.6's rules changed none of them.
- **The capture checks** of release against release: Elite Force's 1.2
  against 1.0, its Expansion Pack against 1.2, Midtown Madness 2's and
  NFS III's installs against their CDs, each as P7.9 found it (the
  same files kept, none of the system's), both folders unchanged; and
  P8.6's of Orient Express and Clue, above.
- **The launcher** (`gui.gamedata.launcher`): the walkthroughs of
  NFS III, Midtown Madness 2 and Clue's install, CD and install with
  the 2.2 patch, and Elite Force's releases chosen with each of 1.0,
  1.2 and the Expansion Pack: all passed.
- **Two copies** (P8.5) weren't run again: the rounds after them
  changed only captures, which network play doesn't use.

Found by this round: nothing. What the rounds found they fixed in
their own rounds: two of the launcher's faults (P8.2), two awkward
things in taking back a profile (P8.3), Midtown Madness 2 and Clue
reading their *same files* checkbox other than as the launcher shows it
(P8.4b), Midtown Madness 2's join from its session list and its
refusal cut short (P8.5), and the system's files and Clue's saves kept
in a capture (P8.6).

Not done, carried forward:

- Two machines, and macOS: P8.5's copies shared one machine.
- What Phase 6's acceptance carried forward, but the launcher's windows
  (P8.2): shared identical files on a disk that clones, with the real
  stores; a real mod's installer or signed package.
- What Phase 7's carried forward and Phase 8 didn't take up: the games
  played on with a mod's file changing what is shown (Generations,
  Harbinger, The Fallen, Ultimate Yahtzee); code a patch can't reach
  (Alpha Team's `Bhvr.pac` DLLs, Ultimate Yahtzee's RenderWare DLLs);
  Orient Express's Patch 1 not imported by Reluva; And Then There Were
  None not run under a profile; Birth of the Federation and New Worlds
  not audited.
- Elite Force's settings still read in `Session::run`, beside its
  start step (P8.4a). Taken up in P9.4, as are the games played on
  until a mod's file is shown.
- Open Folder and a shared profile's Open link, which start the
  system's own programs, untested (P8.2c).
- A game folder reached through a symbolic link is refused with a
  message that doesn't name it (P8.5).

Phase 8 was accepted as it stands on 2026-12-21, with the items above
carried forward.

### Merged with main

On 2026-12-22 main's library launcher, Continue Game, imports and
gameplay settings were merged into this branch, as one merge commit.
Where the two met:

- **The launcher.** Main split `launcher.cpp` into a file for each part;
  the Mods window, and a start's questions (safe mode, warnings, code),
  are `src/gui/launcher_mods.cpp`. Every way main starts a game (Start,
  a double click, Enter, Continue Game) goes through `requestStart`,
  so a mod profile is used whichever is taken. The test hooks
  (`frame`, `setChooser`) are kept: main's dialogs go through `choose`.
- **Continue Game** looks for saves where the start will put them: the
  selected profile's own folder (`setStartSavePaths`), and the save it
  starts goes through the profile's start, which checks it again.
  Elite Force finds its saves by the entry's *Use the Expansion Pack*
  and *Mod* settings and in the install's folder, so a game whose
  Expansion Pack is kept as an official layer, or that runs a
  profile's native mod, offers none (it fails safe: nothing to
  continue).
- **reluva.ini.** Main's `Config::save` refuses a file changed since it
  was read; a `ContentManager` change writes it, so `syncTo` now also
  takes the file as the launcher's to save over (`Config::adoptFile`),
  and a start that wrote it is synced before the launcher saves.
  `Config::load` clears the strict loader's state as before.
- **Storage.** The content folders are under main's data folder
  (`desktop::dataDir`), which is the portable one when Reluva runs
  portable; a game started from the command line checks its target's
  name (`maintenance::safeTarget`) before its release is resolved.
- **Labels** are in Title Case, as main's `tools/check-labels.py`
  wants (*Keep Them as Releases*, *Take Them as Mods*, *Vanilla (No
  Mods)*, ...).
- **Engines** keep both sides: each engine's content overrides beside
  main's titles, imports, verification, gameplay capabilities and input
  actions. NFS III's key synchronization writes the profile's
  `config.dat` (its save folder), never the install's; Clue's and Elite
  Force's resume checks run after the profile's start.
- **Library upkeep.** A game's saves are in `games/<target>` under the
  data folder, with each profile's in `profiles/<id>` inside it, so
  main's *Back Up Game...* and *Restore Game...* take a profile's saves
  with the rest, and its selected profile with the entry's settings.
  *Remove Game* keeps them. *Move Game...* rewrites the entry's `path`,
  which a start reads afresh; mods and official layers are in the
  content folders, not the install, so nothing of theirs moves.
- **Checked with the real games:** every content step (Harbinger's
  record made again: see its TESTING.md), the four capture checks
  (unchanged), and `gui.gamedata.launcher` with each Clue source and
  Elite Force release. Main's game chooser is now *Choose Game*.
- **Not reconciled:** main's *Apply Patch...* and *Add Expansion...*
  copy the add-on into the game's folder, while the content system
  keeps official releases as layers; for a folder whose layers are
  kept apart, which one wins is left to decide.

### Merged with main again

On 2026-12-28 main's 23 pull requests since (5 new engines, the
launcher checklist's passes, records the same on every system,
Windows 95 to XP programs, and bounds on what strangers and damaged
files can do) were merged into this branch, as one merge commit.
Where the two met:

- **DirectPlay's join.** Main rewrote it to refuse forged and repeated
  joins; the branch's fingerprint stays at the end of a join, a refusal
  and a welcome, written only by a copy that has one, so the
  datagrams of a copy without are byte for byte main's. A joiner told
  of other files leaves before the join counts as done.
- **Elite Force's server.** Main's flood protection and reconnect
  limit beside `sv_contentMatch`; `connect` refuses other files as
  main's refusals do. A download's game code is found while the
  download is still open, as main closes it before it's moved.
- **Records the same on every system.** Main's `tools/check-maths.py`
  found 19 sorts in the branch's code; each is `std::stable_sort` now.
  Harbinger's conversation tool picks with `common/random.h`. Five
  records made again for it and for main's maths and emulator (each
  game's TESTING.md); what each step checks holds.
- **Library upkeep.** Main's Windows Write documents open as a page
  made of them, through the branch's file URL and opener hook. Main's
  availability check, one game at a time, also lists the add-ons kept
  as layers. Main's *Discs Needed* asks before a Jedi Knight without
  its CDs is added.
- **Engines.** Each keeps both sides: the content overrides beside
  main's titles, missing-content notes and options; Need for Speed's
  host gets main's second joystick and the branch's typed text. NFS
  III's file inventory names main's 9 new file functions, each through
  the profile's view ([files.md](../engines/nfs/games/nfs3/systems/files.md)).
  Cluedo's own dialogs (main) win over a 2.2 patch's, not over a
  layer's. The new engines (Phoenix VR, Scooby-Doo, The Crystal Key,
  SimAnt, New Worlds) take the content system's defaults.
- **Checked with the real games:** every translation step and every
  content step (LEGO Island's on its imported folder).

### Phase 9 status

Phase 9 makes main's library features, merged on 2026-12-22, work with
the content system, takes up what Phase 8's acceptance carried forward
that needs no new hardware or game files, and readies the branch for
main. As the owner chose on 2026-12-22, *Apply Patch...* and *Add
Expansion...* stay, but add the add-on as an official layer, which a
profile turns on or off, rather than copying it into the game's folder:
the install is never changed, so the release it was stays playable, and
releases are chosen in one place. Reluva stays offline. And Then There
Were None under a profile, and Birth of the Federation's and New
Worlds' audits, wait for their files; two machines and macOS for the
owner's hardware.

| Round | What | State |
|---|---|---|
| P9.1 | Audit: what main's *Apply Patch...* and *Add Expansion...* read and write for each game that has them (Clue's 2.2 patch, Elite Force's 1.2 patch and Expansion Pack, Need for Speed III's Voodoo3 DLL), against the official layers each engine already splits (`officialLayersIn`, `officialFiles`); where each engine's Continue Game (`savedGames`), key bindings and gameplay settings read and write under a profile; what *Back Up Game...*, *Restore Game...*, *Move Game...* and *Remove Game* do with a profile's files | done, below |
| P9.2 | Add-ons as official layers: the engine reads the add-on as it does now (`addToImport`), and its files become a new official layer in the content system's store, checked against the release's files, not copied into the game's folder; the release graph offers it, a profile chooses it; the buttons' *installed* state means the layer is there; a folder patched before (by main, or by the game's own installer) taken apart with *Keep Them as Releases*; with the content system off, the buttons disabled. Tested with synthetic add-ons, then the real ones | done, below |
| P9.3 | Main's features under a profile: Continue Game lists and starts the selected profile's saves for each engine that has it, Elite Force's too when its Expansion Pack is a layer or a native mod runs; key bindings and gameplay settings kept in the profile's folder, never the install; Back Up, Restore, Move and Remove with profiles, driven headless as P8.2's windows | done, below |
| P9.4 | Mods seen in play: Generations, Harbinger, The Fallen and Ultimate Yahtzee played on until a mod's replaced file changes what's shown, in each game's content check; Elite Force's settings read in its start step, not `Session::run` | done, below |
| P9.5 | Carried forward: a game folder reached through a symbolic link named in its message; Open Folder and a shared profile's Open link tested through a hook in place of the system's program; Orient Express's Patch 1 imported by Reluva (as an official layer, as P9.2's); what it would take for a patch to reach Alpha Team's `Bhvr.pac` DLLs and Ultimate Yahtzee's RenderWare DLLs, researched and written up | done, below |
| P9.6 | Ready for main: the branch's commits before the merge, which predate `tools/check-commits.py`, handled as the owner decides (history rewritten, an exception, or the check changed); the full CI a pull request runs (Windows' build and tests) run on the branch by hand; a player's guide to the Mods window. No pull request unless the owner asks | done, below |
| P9.7 | Acceptance: each round held to the obligations, with the real games; every content, capture and launcher check run again | done; accepted |

P9.1, the audit, from `src/gui/launcher.cpp`,
`src/gui/launcher_maintenance.cpp`, `src/gui/library_maintenance.cpp`,
`src/common/detection.cpp` and each engine's `MetaEngine`.

**The add-ons.** *Apply Patch...* and *Add Expansion...* are offered by
the engine's `addons(gameId, dir)`, which looks only at the game's
folder. The file or folder picked goes to the engine's `addToImport`,
which turns an empty import plan into the add-on's files; *Apply*
writes them over the folder with `runImport`, keeping each file it
replaces until the whole run has worked, so a failure puts the folder
back. Nothing else records that the game was patched.

| Game | Add-on | What `addToImport` takes | Official layers today |
|---|---|---|---|
| Clue (US only) | 2.2 patch | Its unzipped folder, picked by any file in it: eight files (`Clue.exe`, `!EagleM.dll`, `dialogInfo.res`, `clue.lvl`, `small.a`, `small.res`, `ticker.a`, `ticker.res`), all at the folder's top, where the game finds them before its own. Cluedo isn't offered it, as its dialogs are the US game's | None: `contentGame` is one release, the folder. `officialFiles` already lists the 2.2 patch's files |
| Elite Force | 1.2 patch | Its Wise installer (`readWiseInstaller`): the streams whose size and MD5 match a file of `patchFiles`, in place of the plan's | `officialLayersIn` already splits a patched folder into layers, with `contentGame` naming the folder's release; `officialFiles` lists 1.2's files |
| Elite Force | Expansion Pack | Its CD or installed folder (`addExpansion`) | As the patch: split from a folder that has it |
| Need for Speed III | Voodoo3 renderer | Its folder (the CD's `Patch/Voodoo3`, or a file in it): `voodoo2a.dll` over the install's, and `3ddata.dat` into `3dSetup` | None: one release. `officialFiles` has the CD's own `voodoo2a.dll` (93,382 bytes) but not the patch's (110,592) |

Found:

- An official layer (`OfficialLayerPlan`) is a step from one release to
  another in the game's release graph. Only Elite Force describes its
  releases; Clue and NFS III play their folder as one release. So P9.2
  first gives each a graph (Clue: 2.0 and 2.2; NFS III: the Classics
  release and the same with the Voodoo3 renderer) and an
  `officialLayersIn`, so that a folder patched before can be taken
  apart too.
- An `ImportPlan` and an `OfficialLayerPlan` are close: each of the
  plan's files can be an `OfficialLayerSource` whose `write` is
  `runImport`'s copy of one file, from a folder, a Wise stream or a
  cabinet. The layer is checked against `officialFiles` (head MD5 and
  size) before it is stored.
- `addons(gameId, dir)` can't see a stored layer: with the folder left
  alone, a patch kept as a layer would still be offered. P9.2 asks the
  target's store as well.
- NFS III's patch is a renderer, which Reluva picks itself
  (`3ddata.dat` isn't read); the layer is still kept, as network play
  and the release's files count it.
- Orient Express's Patch 1 (P9.5) is an InstallShield setup program
  holding its cabinet, which `awe`'s cabinet reader handles for the
  CDs; `awe` has no `addons` or patch `addToImport` yet.
- *Add Patch...* during an import, before the game is in the library,
  still writes the patched files into the new folder; P9.2 imports the
  base, then the patch as a layer.

**Saves under a profile.** Continue Game's scan and the *Saved Games*
window build the target with `setStartSavePaths` before they ask the
engine's `savedGames`, so they read the selected profile's folder, and
a start that resumes goes through the profile's start, which checks the
save again (`launchResume`, `requestStart`). Each engine reads
`target.savePath`: Orient Express (`Saved.Games`), Clue, Elite Force
(`saves`, `expansion/saves`), Generations, Harbinger, and The Fallen
(`Saves`). Found:

- Elite Force decides between its two save folders by the single-player
  DLL in the install's folder (`singlePlayerDir(target.path, ...)`),
  and offers nothing with a `mod` setting. With the Expansion Pack as a
  layer the install has no expansion DLL, and a profile's native mod
  isn't the `mod` setting: P9.3 asks the start's resolved layers
  (`playedSinglePlayerDir`), as `reviewContentCode` already does.
- The scan gives `savedGames` the entry's settings, not those a profile
  starts with (a content layout's settings): Generations and Harbinger
  offer no saves with a story or start scene set, so a profile that
  sets one shows saves the start won't use. P9.3 scans with the
  profile's settings applied. *Corrected in P9.3:* this was wrong. Both
  games build their start from the entry's settings too
  (`targetFromConfig`), as the scan does: no profile has settings of its
  own for them, so the two agree.

**Key bindings and gameplay settings.** The player's bindings, the
controller profiles and *Game Settings...* are Reluva's own, in the
entry's section of `reluva.ini`, one set for the game whichever mod
profile plays. Where the game keeps its own copy (native binding sync),
the engine reads and writes it under `savePath`, so in the profile's
folder: Midtown Madness 2's options, NFS III's `config.dat` in
`game/`, Jedi Knight's and Mysteries of the Sith's player file (read
from the install if the save folder has none, written to the save
folder), Generations' key map and Elite Force's `reluva.cfg`. None
writes the install. Found: a key changed in the game under one profile
comes back to `reluva.ini` and goes to every other profile's copy at
its next start; as the bindings are the player's, not a mod's, that is
kept, and P9.3 tests it. *Corrected in P9.3:* the test found it didn't.
The other profile's copy, which last saw the old key, was taken for a
change made in the game, and its old key won.

**Library upkeep.** A game's saves, its profiles' with them, are
`games/<target>` under the data folder; its profiles, official layers,
add-ons kept as mods and captures are in the content folders under
`target-<content.target_id>`; its selection is `content.target_id`
and `content.active_profile` in its section. Found:

- *Back Up Game...* copies `games/<target>` whole and every key of the
  section but identity and play history, the content keys among them;
  *Restore Game...* puts both back. The profiles' files, layers and
  mods are not in the backup: restored on the same machine the
  selection finds them, elsewhere it finds none, and the Mods window
  shows the saved choice as one that can't be used. P9.3 says so in the backup, or carries them.
- *Remove Game* keeps the saves and a `removed-targets` record, so
  adding the folder again takes back the same target name and play
  history. It drops the section, `content.target_id` with it, so the
  game comes back with a new ID: its profiles, layers and captures
  stay on disk under the old one, unreachable. P9.3 keeps the ID in the
  record and gives it back.
- *Move Game...* rewrites `path` only; the content folders aren't in
  the install, and the next start reads the new path.

#### P9.2: add-ons kept as official layers

With the content system on, *Apply Patch...* and *Add Expansion...* make
the add-on's plan as before (the engine's `addToImport`, on an empty
plan), then hand it to the engine's `addOnLayers`, which names its files
as official layers: the IDs, releases and executables its
`officialLayersIn` would give the same files in a folder. The launcher's
import thread stores them (`ContentManager::storeAddOnLayers`, through
`gui/addon_layers.cpp`), writing each file straight from the add-on (an
installer's stream included, `writeImportFile`) into the store; nothing
is written into the game's folder. The game then plays the release the
last layer makes, as do the profiles that played what it played before;
a profile that chose another release keeps it. A layer the add-on needs
under it that is stored already is kept as it is. A layer no release of
the game's leads to is kept but not played, and the launcher says so.
The button shows the add-on installed once its layer is in the store
(`storedOfficialLayers`, `addonsWithLayers`); without the content
system's folders, both buttons are disabled, as the folder would be the
only place to put it.

| Game | Add-on | Layers |
|---|---|---|
| Elite Force | patch 1.2's installer | `patch-1.2` (1.0 → 1.2): pak1, pak2 and the 1.1 single-player DLLs |
| Elite Force | the Expansion Pack, from its CD or install | `expansion-pack` (1.2 → 1.2-expansion): pak3 and its DLLs; on a 1.0 folder under a `patch-1.2` of its CD's pak1 and pak2. Its CD key files stay out |
| Clue (US) | the 2.2 patch, unzipped | `patch-2.2` (base → 2.2): its eight game files |
| NFS III | the Classic CD's Voodoo3 patch | `patch-voodoo3` (base → voodoo3): `voodoo2a.dll` and `3dSetup/3ddata.dat`; the DLL's signature is now among the release files |

Clue and NFS III play official layers as they do mods' folders: the
shared `contentFolderLayers` takes an official layer that only adds and
replaces files, and without a profile `officialFolderLayers` makes the
folders of the layers the game plays (`GameTarget::official`), which
each engine's `startContent` now reads. A folder patched in place
before stays as it is for these two: their patches replaced files the
game needs (Clue's `Clue.exe`, NFS III's retail `voodoo2a.dll`), so the
folder without the patch's files isn't the release it was. Elite
Force's *Keep Them as Releases* takes its folder apart as before.

Checked: unit tests of the store, the shared folder layers, each
engine's start without a profile and under one (Clue), and the launcher
with a test engine (`gui.unit.addon_layers`); then the real add-ons
through the launcher (`gui.gamedata.launcher`: Clue's 2.2 zip on its
2.0 install, the NFS III CD's `Patch/Voodoo3` on its install, Elite
Force's Expansion Pack install on a 1.0 one), each stored, the folder's
files, sizes and times unchanged, the button then disabled, and a start
without a profile carrying the layers. `reluva-tool run-copy` takes
`-patch` and `-expansion` to start a game so: Clue, NFS III and Elite
Force (`patch-1.2` and `expansion-pack`) ran headless from them, and no
key file was stored.

#### P9.3: main's features under a profile

**Continue Game.** Without a session, the launcher now reads what a start
would play from the saved choices (`ContentManager::playedContent`): the
selected profile's official layers, checked as a launch checks them
(`officialLayers`, shared with `vanillaLaunch`), and its native mod, or
without a profile the game's own layers. The scan and a resume give them
to `savedGames` in a copy of the target (`GameTarget::official`,
`GameTarget::nativeMod`), set by `Launcher::setPlayedContent`; the
per-frame target that decides whether to scan again doesn't carry them.
If the choices can't be read, the scan says so and lists nothing.
Elite Force's `localSaves` then lists the saves of the single-player
code those layers play (`playedSinglePlayerDir`), so the Expansion
Pack as a layer offers its `expansion/saves`. It looks in the folder of
the mod they play (`modSavePath`): the profile's native mod, by the
namer a start uses, or else the `mod` setting, so a mod's saves are
offered, where before nothing was. With a session it binds the profile
as a start does (`bindContent`, `startContent` without the scripts).
The resume check in `Session::run` reads the start's own single-player
folder and mod. Generations and Harbinger needed nothing (above).

**Bindings.** Each profile's save folder has its own copy of the game's
key file, and the one baseline in `reluva.ini` made an older copy look
changed. `synchronizeNativeBindings` now takes the copy's folder and
keeps beside it what the copy held when last in step
(`reluva-bindings.ini`): that is the base the copy is compared with, so
a key changed under one profile comes back to the launcher and goes to
every other profile's copy at its next start. A copy never in step (a
new profile's, the game's defaults or the install's) takes the
launcher's keys. Jedi Knight, Mysteries of the Sith, NFS III,
Generations, The Fallen and Elite Force pass their copy's folder
([gameplay-integration.md](../gameplay-integration.md#stage-4-native-controls-groups-rules-and-decisions)).
Gameplay settings were already one set, in the entry's section.

**Library upkeep.**

- *Remove Game* keeps `content.target_id` in its `removed-targets`
  record, and adding the folder again gives it back, unless another
  game has that ID since (`freeContentId`): the game's profiles, layers
  and captures are its own again.
- *Back Up Game...* copies the game's mod profiles
  (`target-<content.target_id>` of the profiles folder) into the
  backup's `profiles`, recorded as `has_profiles`. *Restore Backup...*
  puts them back under the ID the settings restore, unless the game has
  profiles there already, which are kept. An ID another game has taken
  since isn't restored, and neither are its profiles. The mods and
  official layers the profiles choose aren't in the backup: mods are
  shared by every game, and layers are made from the game's own files.
  The window says so.
- *Move Game...* needed nothing: the content folders aren't in the
  install, and the ID goes with the section.

Checked:

- `common.unit.content_search` (*playedContent*: the profile's layers
  and native mod, none for its base game, the game's own without a
  profile).
- `idtech3.unit.game-code` (*saves as played*: no single-player code,
  a layer's code, the `mod` setting's folder, a profile's native mod
  over the setting). Run once with the real Expansion Pack's
  `efgamex86.dll` as a layer, it listed the expansion save.
- `gui.unit.library_maintenance` (*profiles in backups*).
- `gui.unit.launcher` (*upkeep keeps profiles*): through the windows,
  on SDL's offscreen driver, a made-up Jedi Knight is added, given a
  profile, backed up, removed, added again with its ID, its profiles
  deleted, then restored.
- `gui.gamedata.launcher` (*clue moved*): the real Clue moved to
  another library through *Move Game...*. Its copy is checked against
  its release, so a made-up game can't be moved. The original was kept,
  as Reluva didn't install it, and the game kept its ID, with its
  profile still chosen.
- `sith.unit.controls` (*across profiles*): a key changed under each
  of two profiles reaches the other, and the install is never written.

#### P9.4: mods seen in play

Until now, the content checks of Generations, Harbinger and The Fallen
ran the game with the test mod but compared its screens with nothing,
and the test mod's file (a text file with a line more) doesn't change
what's shown. Ultimate Yahtzee's check found its test mod's file among
those the program read, but its copy was byte for byte the release's.

**Audit.** What each run shows, traced with the files read during it:

| Game | What its 15 s run shows | A file of it that a mod changes visibly |
|---|---|---|
| Generations | its movies, then the captains' menu from 2 s | `OPTIONS.DAT/CAPTAINS.BMP` |
| Harbinger | the setup screen, from its first frame | `PALETTES/SETUP.PAL` |
| The Fallen | its intro until Esc at 2 s, then the title level (`LocalMap=title.dsm` of `System/Default.ini`), which headless runs showed only as a page saying 3D wasn't available | `System/Default.ini`, made to start in `Entry.dsm` |
| Ultimate Yahtzee | its program, played in real time to the Classic table's first roll | `yahtzee/english/clstop8.bmp`, the table's top |

**The shared check** (`setContentCheck`) now records a digest and a
time for each screen of a run (`ScreenLog`, from `runHeadless`). The run
with the test, rival and script mods must show the same screens as the
run without a profile, as none of their files is shown. Then the game's
`shown` file, changed by its `showChanged`, is put in a mod of its own,
added unused at the start (so the mods are unchanged after), enabled and
chosen. The run with it must show the same screens until the file is
shown, then different ones. The check prints where they first differ. A
run with no difference is a problem.

Two holes in what a run could see had to be filled first:

- An 8-bit screen's digest now includes its palette, as set through
  `setPalette`. Before, Harbinger's palette changed nothing the check
  saw.
- A game that draws in 3D can be lent a renderer for its runs
  (`SetContentGame::renderer3D`), and each frame it finished is that
  screen, read through `captureNextFrame`/`takeCapture`. The Fallen's is
  the software renderer from `reluva-tool unreal play`, so its level is
  drawn as the window would show it, more slowly.

**Ultimate Yahtzee** plays on wall-clock time, so its screens can't be
compared one by one. Its check keeps the table's frame just before the
first roll (`Run::table`) for the run without a profile, the run with
the test mod and a run with a mod of the table's top inverted
(`invertedBitmap`). The inverted top must change more pixels of the
table than the test mod's copy does.

**Elite Force's settings.** `startedSettings` gives, for the mod played,
the folder its settings are written to, the folder they're read from now
(`settingsFolder`) and the launcher's settings. It sits beside
`mountStarted` and `startedFingerprint`. `Session::startSettings` takes
them from it at the start and on each mod switch, in place of building
them from its page context. Its content check holds each profile's
folders to the profile's save folder, or for reading to the game's
outside any profile until the profile has settings of its own; in safe
mode they must be the game's. Reading `default.cfg` and the config
stays in the session, as it needs the files mounted.

Checked:

| Check | Shown | Result |
|---|---|---|
| `stgenerations content-check` | `options.dat/captains.bmp` inverted | the same 201 screens, then changed from screen 202 of 208, at 2.0 s |
| `stharbinger content-check` | `palettes/setup.pal` with its colours changed (each byte XOR 0x3f, within VGA's six bits) | changed from the first screen of 750 |
| `unreal content-check` (The Fallen) | `system/default.ini` starting `Entry.dsm` | the same 54 screens (the intro), then changed from screen 55 of 447, at 2.1 s |
| `yahtzee content-check` | `yahtzee/english/clstop8.bmp` inverted | the table 9,780 pixels changed, 0 with the test mod's copy |
| `idtech3 content-check`, the three releases | settings with each profile, and in safe mode | 0 problems; with `own` put outside the profile, 2 |

- Before the palette was in the digest, Harbinger's check failed:
  "never shown changed".
- Before The Fallen had a renderer, its check failed the same way.
- `idtech3.unit.content` checks `startedSettings`' folders, with and
  without a mod, under a profile and outside one.

#### P9.5: carried forward

**A game folder through a symbolic link.** The store refuses a folder
it can't be sure of. The refusal said "Unsafe or inaccessible storage
boundary ancestor", naming nothing. It now names the folder and why
(`unplainFolderReason`): a symbolic link, with where it leads, "which mod
profiles never go through, so another folder can't take its place
unseen. Use the folder it leads to instead"; on Windows a junction the
same way; a file where a folder should be; or the system's error.
`common.unit.content_manager` ("game through a link") adds a game by a
link: creating a profile is refused with the link and its target
named, then the same game by its real folder works.

**Open Folder and Open link through a hook.** The launcher opens a
folder, a document or a link only through `Launcher::openUrl`, which
calls the system (`SDL_OpenURL`) unless a test gave it an opener
(`setOpener`). `library_maintenance` makes the URLs (`folderUrl`,
`fileUrl`), percent-encoding each byte outside the unreserved set, so a
space or a `#` in a folder's name no longer breaks it; each fails for a
path that's missing or of the wrong kind. Tested headless:

- `gui.unit.mods` ("open folder"): a mod's Open Folder opens its
  folder's URL; once the folder is gone, the button is disabled.
- `gui.unit.sharing` ("open link"): a shared profile's Open opens its
  mod's `https:` link. One with a `file:` link is refused at import, and
  nothing is opened.
- `gui.unit.library_maintenance`: the URLs of a folder and a file with a
  space, `é`, `#` and `%` in their names.

**Orient Express's Patch 1.** Its download holds one program,
`motoe_patch1.exe`: InstallShield's setup, with the files of its disk
appended. `readInstallShieldSetup` reads the cabinet in it in place
([installshield.md](installshield.md#in-a-setup-program)), and the
engine (`addGamePatch`) takes the files of the CD's two groups from it:
`motoe.exe`, `Text/acts.txt`, two scenes, `ac.ico` and `readme.txt`. A
program whose `motoe.exe` doesn't have the patch's signature is refused.

- In an import from the CDs, *Add Patch...* puts them in place of the
  CD's, once both CDs are in.
- *Apply Patch...* keeps them as the official layer `patch-1`, from the
  base release to `patch-1` (`addOnLayers`). `addons` offers it to a
  1.0 folder and calls a Patch 1 folder's installed, by `motoe.exe`.
- Without a profile, the game now plays its entry's official layers over
  the folder (`openTargetFiles`, through `officialFolderLayers`), as Clue
  does. Under a profile they are its session's.
- Detection knows a patched folder as "(Patch 1)". Its game-files
  records would be `english-patch-1`'s.

Tests: `common.unit.archives` ("installshield setup", a made-up setup
program with two volumes, one without its second, one carrying no
cabinet, one cut short, and a file that isn't a program) and
`awe.unit.content` ("patch layer": the patch over a plan of the CD's
files and alone, refused while the other CD is wanted and when added
twice; its layer stored, played without a profile and under one, the
profile's mods over it). With the real patch, the new step
`awe.gamedata.patch` (`RELUVA_MOTOE_PATCH`) keeps it as a layer with
`run-copy -release -patch` and starts the game from it. The six files
are the patch's: the four the release list has for it match by their
first 5,000 bytes and sizes. An import from the two CDs with the patch
gave the same four in place of the CD's. It was found as "(Patch 1)" and
started.

**Code a patch can't reach yet.** What it would take for a mod's patch
(P6.7: `<program>.rpatch`, reviewed against the program's bytes,
applied as it loads) to reach the code the hosts don't load themselves.
This is researched only; nothing is changed.

*Ultimate Yahtzee's RenderWare DLLs.* The host loads `RWX20.DLL` itself
(`loadRetailImage`, with `MFC40.DLL` and `MSVCRT40.DLL` from
`DLLS/WIN95`), and applies approved patches to it by its bare name
already. What stops it is the review. Yahtzee's `isProgram` names only
the editions' programs, `MSS32.DLL` and `SMACKW32.DLL`, so a mod's
`rwx20.dll.rpatch` is passed over as a plain file: never offered, never
applied. Named a program, it would still find nothing to be checked
against, as `reviewFolderPatches` sees only the game folder's top
(`ContentExecutableReview::inspect`, "Not found"). `RWDX8D20.DLL` or
`RWDX6D20.DLL`, RenderWare's driver, is loaded by `RWX20.DLL`'s own
`LoadLibraryA`. The host's `mapPath` sends `C:\rwdx8d20.dll` to
`DLLS/RWWIN`, and `Win32Process::loadFromDisk` loads and starts it,
with no patch step. It would take:

1. `isProgram` to name the five DLLs Reluva plays, and the review's
   view of the release to hold them by their bare names (`DLLS/WIN31` and `DLLS/WINNT` are other
   systems' copies, never loaded, so never targets). Patches stay at a
   mod's top, `rwx20.dll.rpatch`.
2. A step in `loadFromDisk` (beside `moduleLoaded`, with the file's
   bytes) that a host sets to `applyContentPatches`, before the DLL
   starts, so the driver is patched as the rest are.
3. A test with a made-up patch to a DLL in `DLLS` (refused now, applied
   after), and the content check with one to `RWX20.DLL`.

That's a small round's work, with no new format.

*Alpha Team's `Bhvr.pac` DLLs.* `DDPackedDirFileLib.dll` loads the 74
puzzle-part DLLs itself, with no file written
([pac.md](../engines/netimmerse/games/legoalphateam/formats/pac.md)). Its
exports name a `DDDLL` class, made from a DLL's name, with a
`GetProcAddress` of its own. It imports `VirtualAlloc`, `LoadLibraryA`
and `GetProcAddress`, so it maps the DLL and binds its imports itself
(read from its imports and exports, not traced). The
emulator never loads them as modules, so there's no moment at which
`applyContentPatches` could run, and no module to say where each went.
Two ways in:

- **Patch the archive's bytes** (the likelier). Before the game starts,
  write a copy of `Bhvr.pac` in the profile's cache with each patched
  member's bytes changed, and let `mapPath` give the game that copy in
  place of the folder's (it's code, so today always the folder's). A
  patch's addresses are the DLL's at the base it asks for. Each would be
  turned into a file offset through the member's section table, and
  refused if it falls outside a section's raw bytes (`.bss`, a section's
  virtual tail). The directory is unchanged, as no size changes. The
  rule the in-memory patcher needs no longer holds: there the old bytes
  are compared as loaded. Here they'd be compared in the file, and the
  game's loader then relocates. An edit over a relocated word would come
  out moved, so edits that overlap a base relocation would be refused.
  The patches would be named for the member, `bhvr.pac/T0001.DLL` (its
  file at a mod's top, `T0001.DLL.rpatch`: the 74 members' names differ,
  from each other and from the folder's files, in the English release), and reviewed against the member's
  bytes (`pac-extract` reads them). Needed besides: the review's view
  holding the members, a writer for the patched copy (the archive's
  layout is [pac.md](../engines/netimmerse/games/legoalphateam/formats/pac.md)),
  and tests with a made-up archive and the real game's content check.
- **Hook the game's loader** after it maps a DLL and before it starts
  it. Only the class is exported, not the steps inside its load, so this
  needs an address inside `DDPackedDirFileLib.dll` found by tracing it.
  It would hold only for this release's library.

The first is one round and keeps patches to the release's bytes, as
everywhere else; the second is tied to one build of the library.

#### P9.6: ready for main

**The commits before the check.** `tools/check-commits.py` came to this
branch with its merge of main on 2026-12-22. Run over the branch
(`origin/main..HEAD`, 655 commits then), it found 656 problems in 386
commits, all of 2 to 10 December:

| Problem | Count |
|---|---|
| no `Signed-off-by:` trailer | 385 |
| a body line over 72 characters | 226 |
| a scope the standard doesn't know | 45 |

On 2026-12-23 the owner chose an exception over rewriting history,
squashing or changing the rules. The check's `MESSAGES_UNCHECKED` names
the newest of them, `3b17acbf5`, and it and every commit before it have
their files checked (no game files, none too large), not their messages.
Each of the 182 commits after it passed as it was. The standard says
when a branch may be listed
([COMMIT_STANDARD.md](../COMMIT_STANDARD.md#checks)). The branch now
checks with 0 problems, the older 473 commits' messages let off (the
branch's and main's before them).

**The full CI by hand.** A push runs CI's standard set, which leaves
out Windows' build and tests. The workflow run by hand
(`workflow_dispatch`, mode `comprehensive`) runs what a pull request
does. On `bc4b80c37` (run 51260432122): 23 jobs passed, among them
*Windows (build and tests)* (334 tests, 35 minutes) and *Windows
generator test parity*. Two were skipped: macOS (Metal), which is
opt-in, and Commits, which runs only on a pull request. The commit
check was run here in its place, as above.

**Again after the second merge.** By 2026-12-28 main had moved on by
585 commits and the branch no longer merged with it, so P9.6 was done
again on the owner's word: main merged in ([Merged with main
again](#merged-with-main-again)), the commit check run over the 738
commits with 0 problems, and the full CI by hand on `fb181da57` (run
52350011797): 31 jobs passed, among them *Windows (build and tests)*
(518 tests, an hour), the same two skipped. Its first run, on the merge
itself (52340809842), found one test comparing a path in Windows'
spelling with main's, now the same on every system; fixed in
`fb181da57`.

The owner accepted P9.6, done again, on 2026-12-28.

**The player's guide.** [mods-guide.md](../mods-guide.md) walks through
the Mods window in its own words: profiles, releases, adding and
ordering mods, the start, and what its warnings mean. The README's Mods
section and the docs' map point to it.

No pull request was made: the owner hasn't asked for one.

#### P9.7: acceptance

Each round held to the [Adapter obligations](#adapter-obligations),
with the build that ends Phase 9 (`37eed3ba4`).

| Round | What the obligations ask of it | How they hold | Checks |
|---|---|---|---|
| P9.1 | The audit names what main's features do with the content system's files, and what doesn't work under a profile | Each gap it found is a round below; none is left to the audit | the rounds' own |
| P9.2 | An add-on changes the game's release only through the content system: the install never written, its files checked against the release's, the release chosen by a profile | *Apply Patch...* and *Add Expansion...* store the add-on as official layers; the folder's listing is the same after; a folder patched before kept apart with *Keep Them as Releases* | `gui.unit.addon_layers`; `gui.gamedata.launcher` (*kept apart*, three add-ons) |
| P9.3 | What a game writes under a profile goes to that profile's folder; library upkeep keeps a game's profiles | Continue Game, bindings and settings read and written in the profile's folder; Remove, Move, Back Up and Restore keep the content ID and carry the profiles | `gui.unit.launcher`, `gui.unit.library_maintenance`, `sith.unit.controls`, `idtech3.unit.content`; `gui.gamedata.launcher` (*clue moved*) |
| P9.4 | A content check shows the mod's file in play, and the start gives the game what its check was shown | Generations, Harbinger, The Fallen and Ultimate Yahtzee played on until the mod's file changes the screen; Elite Force's settings read in its start step | each game's `content` step; `idtech3.unit.content` |
| P9.5 | A refusal names its cause; the system's programs reached only through one hook; a patch kept to the release's bytes | The link and where it leads named; Open Folder and Open tested through the hook; Orient Express's Patch 1 read from its installer, never run, checked against its files before and after | `common.unit.content_manager`, `gui.unit.mods`, `gui.unit.sharing`, `common.unit.archives`, `awe.unit.content`; `awe.gamedata.patch` |
| P9.6 | The branch passes what a pull request would check | The commit check with 0 problems (the owner's exception for the commits before it); the full CI by hand, Windows' build and tests included | `tools/check-commits.py`; CI runs 51260432122 and, after the second merge, 52350011797 |

With the real games, run again with that build on 2026-12-23:

- **The content checks:** each game's game-files `content` step
  against its record, as P8.7 ran them: all eighteen passed, every
  record the same. Midtown Madness 2, NFS III, NFS II SE, Elite Force's
  1.0, 1.2 and 1.2 + Expansion Pack, Jedi Knight, Mysteries of the
  Sith, Generations, Harbinger, The Fallen, Ultimate Yahtzee's disc,
  LEGO Island's import, Alpha Team's install, Clue's install, CD and
  install with the 2.2 patch, and Orient Express's install. Orient
  Express's `patch` and `import` steps passed too.
- **The capture checks** of release against release: Elite Force's 1.2
  against 1.0, its Expansion Pack against 1.2, Midtown Madness 2's and
  NFS III's installs against their CDs. Each found what P8.7 did (the
  same files kept, none of the system's), and left both folders
  unchanged. P8.6's of Orient Express (3 files kept) and Clue (2) gave
  0 problems as well.
- **The launcher** (`gui.gamedata.launcher`), in P8.7's three runs:
  NFS III, Midtown Madness 2, Clue's install, CD and install with the
  2.2 patch, and Elite Force with each of 1.0, 1.2 and the Expansion
  Pack. The first run also had the add-ons, so P9.2's three *kept
  apart* cases and P9.3's *clue moved* ran with nothing skipped. All
  passed.
- **All tests:** 338 of 338.
- **Two copies** (P8.5) weren't run again. Of the rounds since, only
  P9.4's Elite Force settings touch a start that network play uses, and
  Elite Force's three content checks run that start.

Found by this round: nothing. What the rounds found they fixed in
their own rounds: Open Folder's test comparing paths by spelling on
Windows (P9.5), and the test mods that changed nothing shown (P9.4).

Not done, carried forward:

- And Then There Were None under a profile, and Birth of the
  Federation's and New Worlds' audits: they wait for their files.
- Two machines, and macOS: they wait for the owner's hardware.
- A patch to Alpha Team's `Bhvr.pac` DLLs, and to Ultimate Yahtzee's
  RenderWare DLLs: researched in P9.5, not built.
- What Phase 6's acceptance carried forward, but the launcher's windows:
  shared identical files on a disk that clones, with the real stores;
  a real mod's installer or signed package.

Phase 9 was accepted as it stands on 2026-12-23, with the items above
carried forward.

### And Then There Were None under a profile

Taken up after Phase 9, on 2026-12-23, once the owner had uploaded the
English release (two CDs and an install). P7.8c gave the game its
layers over the archive, choices, layout and scripts, tested with
synthetic data; what it lacked was the real game.

- **The release.** The `release`, `scripts` and `import` steps gave
  their committed records. The install is the CDs' import byte for
  byte, all 5,865 files.
- **Release files** (`officialFiles`): `src/engines/awe/attwn/release_files.cpp`,
  the 5,865 files the CDs' cabinets install, signed as Orient
  Express's are, by the first 5,000 bytes' MD5 and the size, from the
  import. Among them are 544 `vssver.scc`, SourceSafe's records, which
  the publisher left in its folders and the setup installs. Each
  game's list is now behind its own `releaseFiles()`, chosen by
  `awe::officialFiles`.
- **The content check** (`awe content-check`) needed one change: its
  test mod gave `text/acts.txt` a line more, which only Orient Express
  has. This game's acts are in a table for each chapter
  (`Text/Chapter01.act`, read as `text/chapter01.txt`, whose rows that
  aren't an act's are skipped), so its test mod changes the first.
  With the real install, 0 problems: 5,865 files played with no
  profile and with an empty one, the test mod's and a rival's files as
  the profile chose, the same 4,005 screens in 20 s under each, safe
  mode, and the install, mods and content system unchanged after. The
  new step `awe.attwn.gamedata.content` records it, the same on a
  second run.
- **The capture check** (`awe capture-check`), against a copy of the
  release with two tables changed, a new file, the program changed and
  two `Thumbs.db`: the three kept as a mod, the program and the
  system's files left out, both folders unchanged, 0 problems. Against
  a release missing a chapter's table, the copy's is named as the
  release's, still missing, not kept: the list does that. With the
  list taken out (a mutant), that table was kept as the player's own,
  and `awe.unit.content` failed.

Tests: `awe.unit.content` (each game's list: Orient Express's as
before, this game's 5,865 names each once, its program in it and not
Orient Express's); `awe.attwn.gamedata.content`.

### Later phases

- **Phase 5, beyond its rounds:** each further engine is audited
  before support is claimed.
- **Code patches below the top** (carried from Phase 9): Alpha Team's
  `Bhvr.pac` DLLs and Yahtzee's RenderWare DLLs, done in
  [T43](translation.md#t43-code-patches-below-the-top-2026-12-29).
- **Shared identical files with the real stores, and a real mod's
  installer or signed package** (carried since Phase 6): planned in
  [the tenth phase of translations](translation.md#the-tenth-phase-closing-the-gaps-again),
  T64 and T65.
- **The engines main added** (The Mystery of the Mummy, The Crystal
  Key, Scooby-Doo, SimAnt), which take no mods yet: mods and
  translations both, planned in
  [the eighth phase](translation.md#the-eighth-phase-the-new-engines).

Each phase is tested on its own; committed tests use synthetic data
and real game files stay local. A feature is not marked supported
until its runtime adapter is tested.

## Sources and checks

- **Where the facts come from:** this is a Reluva design from the
  project owner's requirements and decisions, not a reconstruction of
  an original game format; no original-game behaviour is asserted.
  Existing interfaces reviewed: the common archive, config and
  filesystem code, engine interfaces, the id Tech 3 filesystem and the
  Win32 drive stand-ins. SHA-256 follows FIPS 180-4; its padding and
  block-boundary vectors were checked against Python's `hashlib`.
- **How it was checked:** the suites `common.unit.content_stack`,
  `content_profile`, `content_identity`, `content_transfer`,
  `content_mount`, `mod_catalog` and `mod_directory_archive` (122
  cases), `content_manager` (6 cases), `content_search` (3 cases),
  `content_native` (4 cases) and `content_acceptance` (4 cases) pass locally with GCC 13 on
  Linux. The Mods window was drawn headlessly (SDL's offscreen driver)
  with conflicting mods, a version mismatch, a suggested order and a
  missing folder, and the import dialog with one mod not installed,
  checking layout and that it raises no ImGui
  assertion. CI runs them on Linux and
  Windows; the last full pass was
  [run 48483708760](https://github.com/Eldricos/Reluva3D/actions/runs/48483708760)
  on the integration branch.
  Run `ctest -L common` or
  `reluva-tests common.unit.content_mount`.
- **Confidence:** from the code, for the behaviour described. Tests run
  on Linux and Windows; macOS has not been run.

## Used by

Elite Force (`src/engines/idtech3/filesystem.*`,
`src/engines/idtech3/client/session.cpp`). `src/base/main.cpp` uses `contentStorageRootsFromPreference`
for its storage folders and passes them to the launcher, whose Mods
window (`src/gui/launcher_mods.cpp`) edits profiles through `ContentManager`
and whose Start builds a `ContentSession` for engines that support mods;
`content_search.h` mounts one in a `SearchSet` and `content_native.h`
limits a game's own mod switch to it.
`MetaEngine` (`src/engines/engine.h`) declares `contentSupport` and
`contentGame`.
