# Reluva: integrated mod and content system

**Status:** Phase 1 owner design review complete; revised implementation and verification pending.

## What it is

A shared content system for the launcher, native engines, hosted games
and data viewers. One base installation can supply several official
releases and mod configurations without overwriting game files.

## What Reluva supports

The existing archive search set, per-target configuration, engine
factory, native id Tech 3 mod support and guest drive mapping provide
the starting points. The features below are planned unless marked done.

## How it works

### Requirements and decisions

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
  not by arbitrary live mutation. Keep vanilla behavior unchanged.
- Validate paths, reject traversal, absolute paths and unsafe links,
  bound archive extraction, and require explicit permission for code.
  Guest execution is not a security sandbox.

### Content types and resolution

Base, official patch, official expansion, official bonus content,
community overlay, native mod, compatibility patch and optional Reluva
enhancement share a resolution model. The official importer alone
establishes trusted official identity. A manifest cannot grant it.

Resolve official dependencies first and determine the effective release
before checking community compatibility. Then select the native primary
mod and apply compatible ordered overlays. Keep save/config namespaces
separate from immutable resources; avoid stale generated files masking
new content. Expose resource provenance and conflicts.

A profile records enabled IDs, order, native selection, official
configuration and isolated writable paths. Missing IDs are reported,
not silently replaced. Multiple profiles may share base and mod data.

### Metadata and storage

Proposed optional file: reluva.mod.ini. Schema 1 contains a mod section
with id, name, version, author, description and type; compatibility,
dependencies, conflicts and load sections are extensions. Unknown
schema versions must be reported. Folder-only mods require no metadata.
Keep the format versioned and validate identifiers and duplicate IDs.

Managed roots can live beside the library in mods, official, profiles,
saves and cache directories. External installs need not be moved.
Never expose metadata as game resources. Native discovery can include
existing game folders without importing or rewriting them.

### Phase 1: shared content foundation

- [x] Define content types, ordered immutable layer descriptions and
  a validated launch plan.
- [x] Implement read-only resource lookup, provenance, merged listing
  and virtual deletions with deterministic case handling.
- [x] Add folder discovery and optional manifest parsing (initial catalog).
- [x] Add dependency validation, profile persistence and target-level
  configuration; separate official release and native selection.
- [x] Add synthetic tests for precedence, disabled content, deletions,
  unsafe paths, duplicate IDs, dependency cycles and no source writes.
- [ ] Run full build, tests, style and documentation checks.

Initial implementation: ContentStack provides ordered archive layers,
resource provenance, merged listing and exact-name virtual deletions.
It rejects duplicate layer IDs and unsafe logical names. It does not
secure physical archive paths or validate official dependencies yet.
Synthetic tests are registered; build and execution remain unverified.

ModCatalog discovery is implemented by discoverMods. Missing roots are
empty catalogs; invalid folders fail the scan without replacing the
previous catalog. Folder IDs use a reserved folder. prefix and encoded
lowercase bytes. Manifest IDs are lowercase ASCII letters, digits, dots,
underscores and hyphens; the folder. prefix is reserved. A manifest
requires schema=1; supported types are assets, native and patch.
Required IDs must precede their dependants in the enabled list; missing
IDs, cycles, conflicts and engine/game mismatches are rejected. Official
identity cannot be declared in a community manifest. Unknown fields
are not interpreted yet, including load hints.
Discovery rejects symlinks and case collisions at scan time, but is not
a secure mount: containment at read time and metadata exclusion remain
required before connecting the catalog to an engine.

ContentProfile stores ordered IDs and native selection in each target's
own Config keys (content.PROFILE.schema, mods, official and native).
Profiles are named by lowercase IDs; a missing profile is vanilla.
ContentLaunchPlan resolves trusted official layers in dependency order,
checks source/result release transitions and selects only an enabled
native mod. Other enabled native mods remain available but unmounted;
dependencies and conflicts are checked against mounted content. Every
native switch must resolve again, and a failed resolution leaves the
previous plan intact. This is not yet connected to engine launch or
native menus. Official catalog construction, release-specific mod
constraints, secure mounts and writable path isolation remain open.
Profile persistence uses Config's existing save mechanism, not atomic
replacement. Synthetic persistence and resolution tests are registered.

ModDirectoryArchive indexes loose resources without writing them, excludes
root metadata and rejects links, special entries and case collisions.
Reads recheck each path component; this is not race-proof confinement.
The optional compatibility.game_versions list matches exact lowercase
effective release IDs. Incompatible enabled native alternatives also
fail resolution for now. Synthetic tests cover metadata exclusion,
read-only reads, link replacement (where supported) and release checks.
Archive adapters, physical path APIs and concurrent hostile mutation
protection remain outstanding.

ContentStack reports overlapping names with ordered layer contributions,
including deletion markers. The last contribution is authoritative;
overlap does not imply a semantic incompatibility. mountLooseContent
constructs a temporary stack from a resolved plan: base, official
folders, then community overlays. Official catalogs supply exact-name
deletions. Failed mounts preserve the previous stack; native mods and
engine enhancements are rejected by this generic adapter. Layer IDs
are qualified as official:ID or mod:ID, with base reserved.

contentPaths derives separate save, settings and cache locations from
a caller-owned absolute data root and encoded target/profile identities.
Cache identity is supplied by the caller, not calculated here. The
function creates no directories and does not validate write containment.
An integration test covers disabled content, official deletion, overlap
order, failed mount preservation and restoration of the base release.

ContentStack::fingerprint computes a versioned MD5 cache identity over
ordered layers, normalized and original resource names, all resource
bytes, sorted deletions and caller-supplied context (release and adapter
version). Disabled layers are absent; hidden lower bytes are included
conservatively. It is not an authenticity check or multiplayer security
fingerprint. Archive reads allocate whole files; hashing can be costly
and cannot guarantee a consistent snapshot during concurrent changes.

prepareContentPaths checks an existing dedicated data root against
caller-supplied protected roots, preflights directory components and
creates profile storage without writing files. It rejects observed
links, but is not race-proof and cannot protect against omitted roots,
hard links or platform-specific reparse behavior. A failed operation
may leave empty directories; output paths remain unchanged. Engines
still must enforce containment at each write. Tests cover fingerprints,
disabled content, changed bytes, missing resources and storage overlap.

ContentLaunchPlan has private content fields and const accessors. Only
resolveContent fills them; an unresolved default plan cannot be mounted.
Copies preserve a resolved snapshot and failure leaves the old snapshot
untouched. This protects against accidental caller mutation, not against
an untrusted caller supplying a forged catalog or editing files on disk.
Engine adapters must own the trusted catalogs and resolve again when
native selection changes.

Shared content name and ID validation is in content_names.h. Discovery,
profile resolution, stack lookup and loose archive access use the same
logical name rules. Loose physical names cannot contain literal
backslashes. ContentStack rejects archives whose listed names cannot
be found through normalized lookup rather than silently listing
unreadable resources. Existing DirectoryArchive ISO version aliases
may require an engine-specific adapter; its behavior is unchanged.
Tests cover malformed direct archive names and inconsistent listings.

The stack freezes each archive's validated name index at mount time.
Lookup, enumeration, conflicts and fingerprinting share that index.
New names require remounting; a missing winning resource fails instead
of exposing a lower layer. Failed reads preserve the caller's buffer.
Bytes themselves are not frozen, so concurrent changes still require
an adapter-level policy. Regression tests exercise a changing archive.

Manifest reading enforces its 64 KiB limit on bytes actually read,
rather than relying on a prior file size check, and accepts an optional
UTF-8 BOM. Profile loading distinguishes absent keys (vanilla) from
present keys with missing, empty or unsupported schema (error).
Tests cover oversized manifests and damaged profile schema fields.

Loose content discovery and reads reject observed hard-linked files,
symlinks and Windows reparse points. Writable directory preparation
also checks reparse attributes on Windows. This is deliberately
conservative: legitimate hard-linked deduplicated content is excluded.
Logical names reject trailing dots/spaces, ASCII controls, Windows
wildcards and common DOS device names. Loose resource reads default to
a configurable 256 MiB per-file allocation limit and report allocation
failure. Large archive adapters will need streaming or explicit limits.
These checks do not remove check/open races, guarantee Unicode alias
handling or enforce engine writes. Platform-specific execution remains
unverified. Tests cover the new limit, hard links and unsafe names.

The effective stack rejects file/directory collisions, including within
one archive. Exact-name whiteouts may explicitly remove a conflicting
file or every conflicting descendant before replacement. Ambiguous
mounts fail without changing the previous stack. Directory whiteouts
are still not supported; engine-specific virtual namespaces may need
a different policy. Tests cover both collision directions and explicit
file-to-directory and directory-to-file replacement.

Bounded source reads now share readContentFile. POSIX opens every
absolute path component with descriptor-relative openat and no-follow
flags, checks the opened file type and link count with fstat, and
reads that descriptor. Windows retains checked path traversal and
bounded stream reads; it does not yet offer the same race resistance.
This prevents POSIX symlink substitution during opens but does not
pin the selected root identity across mounts, prevent ordinary file
replacement, ensure immutable bytes, or secure directory enumeration
and writes. Tests exercise replacement of an intermediate directory
with a link. Manifest reads use the same bounded file reader.

Native restart authorization now has a shared resolveNativeSelection
entry point. It checks the current plan's native allowlist, resolves
dependencies again and rejects changes to official IDs, effective
release, available native IDs or non-native overlay IDs/order.
The input profile is never changed. The caller must supply the same
trusted catalog and target/profile; the helper does not compare file
bytes, catalog paths or cross-category ordering. A full launch is
required when those change. Engine-specific restart paths remain
unconnected and must enforce this entry point in Phase 3.

POSIX writable directory preparation now uses openat and mkdirat with
no-follow directory descriptors and private permissions for new
directories. Windows retains checked path creation. Root identity
comparison supplements lexical overlap checks; traversal components
are rejected before canonicalization. This is preparation only:
returned paths do not pin directory handles and engines must enforce
containment when opening writable files. Concurrent directory moves,
mount aliases and omitted protected roots remain limitations.

Schema 1 profiles now require all three choice keys even if empty.
A truncated profile with a valid schema but missing fields is rejected.
Config still writes its entire INI non-atomically; missing files and
unreadable files are currently treated alike by Config::load.
Atomic persistence and recovery require a separate Config audit
before launcher integration. Regression tests cover partial profiles
and protected-root preparation failures.

Config now has opt-in loadChecked and saveAtomic methods. Checked
loading distinguishes missing files from read failures and commits the
parsed state only after a complete read. Atomic saving writes a
same-directory temporary file, flushes it and replaces the destination
only after a successful close. saveContentProfile stages a copy of
Config and commits it in memory only after atomic saving succeeds.
Existing load/save callers remain unchanged. Tests cover round trips,
unrelated settings, failed loads and failed profile updates.

The atomic API assumes a trusted configuration directory and a single
writer. It does not lock concurrent writers, preserve prior generations,
guarantee directory-entry durability on power loss, or provide
hostile-parent-directory containment. Windows temporary paths have
traditional path-length limits; file permissions/ACL replacement needs
review. Checked loading retains the existing permissive INI grammar.
Phase 2 must adopt the checked APIs consistently; mixing legacy saves
can still truncate the settings file.

Windows source reads now retain checked ancestor directory handles
without delete sharing, then open the resource with no reparse-point
following and validate the actual file handle, type, link count and
size. Reads use ReadFile, with bounded allocation and output rollback.
This blocks ordinary ancestor rename substitution on filesystems
honoring Windows sharing semantics, but does not use NT-relative opens
or prevent all reparse metadata changes, volume aliases or concurrent
filesystem mutation. Windows directory preparation remains path-based.
The existing directory-link test and a new hard-link replacement test
exercise source read failures; Windows execution is not yet verified.

Native restart validation now retains all enabled community catalog
entries in original profile order, including inactive native mods,
and compares their complete metadata records and the selected official
records. Base release, engine and game identity are also compared.
Changing the relative position of a native and overlay layer, changing
a catalog folder or deletion marker, or changing game identity
requires a full launch. Only the native selection may change during
restart. Metadata equality is conservative (even display text changes
require launch); file bytes and installation identity are not verified
by this comparison. Adapters must bind the running plan to its target
and enforce content integrity. Tests cover order, paths and deletion
changes.

Final consistency audit: provenance returns an owned string rather
than a view invalidated by stack growth. Duplicate normalized whiteouts
are rejected. Discovery records canonical-root absolute folder paths
and rejects case-colliding folder names even when manifests use
different IDs. This stabilizes relative-root discovery against later
working-directory changes; root identities are not pinned on disk.
All five synthetic suites are registered in the root CMake test
sources and topics, and their Suite/CHECK usage matches the harness.
This is static inspection, not build or test execution.

The final containment pass checks filesystem identity along both
protected-root ancestor chains, not only the two root identities.
Mod folder names themselves now use portable name validation, as
their contents already did. Windows handle ownership is allocated
before acquiring the OS handle. These changes do not guarantee
containment under concurrent directory moves or arbitrary mount
aliases. Per-write enforcement belongs to adapters; no adapter is
enabled by Phase 1.

The catalog validation audit checks canonical IDs, community kinds,
and duplicate or malformed dependency, conflict and release references
even for inactive catalog entries. Official deletion names and their
normalized duplicates are rejected during resolution rather than at
mount time. Unknown dependency targets remain permitted in catalogs
until the corresponding content is selected. Regression tests exercise
malformed public catalog records and transactional resolution.

Start with an opt-in shared component; do not change engine behavior
until an adapter is implemented. Reuse Archive and SearchSet where
appropriate; physical path lookup needs a separate interface.

### Foundation integration boundary

Native runtime adapters should prefer selectNativeContent for in-game
selection. It reconstructs choices from the current resolved plan,
without accepting a mutable external profile or replacement catalog.
Dependencies and conflicts are revalidated; a failed selection leaves
the current plan unchanged. The older resolveNativeSelection helper
can additionally detect changes in external configuration records.
Neither method proves that the files on disk are unchanged.

The following are integration requirements, not extra generic
foundation features:

| Phase | Required enforcement |
|---|---|
| 2: Launcher | Own the target/profile identity, use checked load and atomic save, show catalog and resolution failures, apply changes only at launch |
| 3: Native id Tech 3 | Filter native discovery and all activation paths, bind the plan to the installation, validate restart mounts and pure-server behavior |
| 4: Official content | Verify imported releases and patch data; select compatible executables and behavior; never trust community metadata as official |
| 5: Rebuilt/guest engines | Route reads, enumeration, writes, deletes, renames, mappings and executable loads consistently; enforce protected roots at actual write time |
| 6: Advanced content | Bound extraction and generated archives, stream large resources, establish strong integrity identities and code authorization |

No engine may claim RMS support merely because it can construct a
ContentStack. Adapter acceptance requires disabled-content equivalence,
source preservation, coherent enumeration and write isolation. Guest
execution is not a security sandbox. The loose mount consumes its base
archive even on failure; it does not replace the previous stack until
success. The writable preparation API may leave empty directories
after a failure but does not replace its output paths.

### Phase 1 implementation checkpoint

The planned shared foundation feature set is implemented. The final
defect pass separates manifest section/key identity (dotted extension
names must not alias one another) and rejects settings that cannot
round-trip through the atomic INI serializer. Existing legacy Config
methods remain unchanged. Additional regression assertions cover
these cases and preservation of base and official source resources.

Implementation completion is not phase acceptance. Review every
provisional decision below with the owner, implement agreed changes,
then correct the accumulated code and documentation checks and
confirm the full build and test matrix. Do not start Phase 2 until
those gates are satisfied. Further general-purpose filesystem or
engine features should not be added merely to extend this checkpoint;
their requirements are assigned in the integration boundary above.

### Phase 1 acceptance status

This is an implementation inventory, not a passing test report. Do not
close Phase 1 until verification and the owner's review are complete.

| Acceptance item | Evidence or remaining work |
|---|---|
| Shared content types and resolved plans | Implemented; private plan fields, resolver and restart helper |
| Resource precedence, enumeration and provenance | Implemented; frozen name indexes, exact deletions, namespace checks |
| Discovery and optional metadata | Implemented; bounded reads and folder fallback |
| Dependencies and release selection | Implemented; official transitions and native allowlist |
| Profile persistence | Opt-in atomic save and checked load implemented; backup recovery and migration open |
| Read-only source handling | Implemented for loose resources; POSIX descriptor reads and Windows retained handles; containment limits remain |
| Writable storage | Path derivation and preparation implemented; per-write containment open |
| Synthetic regression tests | Written; execution and portability unverified |
| Build and repository checks | Owner reports CI failures in code/documentation checks, not build; cleanup deferred until foundation implementation is finished; test results not independently confirmed |
| Design review | Owner decisions pending; use review register below |

Persistence audit: Config::load clears the previous state before opening
and treats all open failures as first run. It does not check stream
errors after parsing. Config::save truncates the destination directly
and checks the stream before close. This can lose unrelated settings,
not only profiles. The opt-in checked load and atomic save APIs now address these legacy
failure modes for migrated callers. Existing callers remain unchanged. Test unreadable files, interrupted saves, replacement errors,
empty values, preservation of previous configuration and platform
behavior. A schema check alone does not recover a damaged INI.

### Phase 1 review register

Review every item here before declaring Phase 1 complete. These are
provisional implementation choices, not permanent requirements. Record
the decision and any follow-up work when reviewing each item.

| Item | Current choice or limitation | Review |
|---|---|---|
| Profile storage | Namespaced keys in target Config section; missing profile is vanilla | Keep or move to separate files; distinguish missing named profile from intentional vanilla; partial schema rejected |
| Persistence | Opt-in atomic save and checked load; legacy save unchanged | Review caller migration, locking, backups, permissions and power-loss durability |
| IDs | Lowercase ASCII; encoded folder IDs change on rename; reserved folder prefix | Review cross-root collisions, Unicode and migration |
| Discovery | Hidden folders ignored; one invalid folder aborts scan | Prefer per-entry diagnostics and usable valid entries |
| Manifest | Optional schema 1, 64 KiB limit, assets/native/patch types | Review size, UTF-8 validation (BOM accepted), unknown fields, types and authoring docs |
| Dependency order | Required items must precede dependants; no automatic sorting | Review hints, optional dependencies and diagnostics |
| Native alternatives | Enabled native mods are available, only selected one mounted | Review unavailable alternatives, activation failures and overlay dependencies |
| Native enforcement | Shared restart resolver checks allowlist, full order and selected catalog records; no engine bridge yet | Audit every activation path, target identity and resource integrity in Phase 3 |
| Official layers | Trusted catalog only; explicit source/result release and order | Review cumulative branches, language, hashes and official importer in Phase 4 |
| Release compatibility | Exact lowercase release IDs; no version ranges | Review release-specific matching and unknown constraints |
| Resource order | Last layer wins; exact-name whiteouts | Review directory deletion and ISO aliases; file/directory collisions rejected unless explicitly removed |
| Physical paths | POSIX descriptor-relative reads; Windows retained ancestor/file handles; enumeration and writes still race-prone | Review legitimate deduplication, Unicode aliases and handle-based containment |
| Resource limits | Loose reads default to 256 MiB; configurable per archive | Review large assets, total memory use and streaming |
| Writable data | Encoded paths; POSIX descriptor-relative creation; caller supplies protected roots | Review save compatibility, ancestor identity checks, partial creation and per-write containment |
| Cache identity | Versioned MD5 of all mounted resources and caller context | Review streaming, cost, concurrent changes and stronger digest for multiplayer |
| Metadata exclusion | Root manifest excluded by loose mod reader | Verify every archive and guest adapter |
| Generic mount | Loose folders only; native mods and enhancements require adapters | Review archive factories, trusted catalog ownership and mount-time changes |
| Conflicts | Exact-name overlaps, including intentional overrides | Review resource identity, byte comparisons and UI grouping |
| Code permissions | No executable/script authorization implementation yet | Keep adapters opt-in until policy is enforced |
| Verification | Owner reports code/documentation CI failures, not build failures | Finish Phase 1 implementation, then correct standards checks and confirm test results before Phase 2 |
| Commit history | First documentation commit lacks personal sign-off | Decide how to satisfy commit checks without rewriting shared history |

### Phase 1 owner review decisions

Decisions in this section are accepted design requirements. The
implementation checkpoint predates them; code changes are queued
until the complete review is finished.

#### Group A: profiles and persistence (accepted)

| ID | Accepted decision | Implementation follow-up |
|---|---|---|
| A1 | Dedicated INI profile files, with active profile reference and target RMS settings in reluva.ini | Replace embedded profile storage; define target-scoped paths and import/export |
| A2 | Stable internal profile identifiers separate from editable display names | Keep identity and save paths stable on rename; support compatible import into another target |
| A3 | Explicit vanilla operation; missing or damaged selected profiles are errors | Distinguish first run, intentional empty profiles, missing references and explicit temporary safe launch |
| A4 | Atomic saving and transactional loading, one previous known-good generation, explicit recovery | Coordinate or detect concurrent writers; migrate legacy configuration callers after compatibility tests; defer multiple backup generations |
| A5 | Target/profile save isolation with engine-defined compatibility namespaces | Preserve saves across rename and ordinary resource changes; use content fingerprints for generated cache, not save identity |

All five recommendations were accepted by the owner with no additional
conditions. Group A is decided, not implemented. Subsequent groups are recorded below as accepted. No runtime behavior changes are included in this decision
record.

#### Group B: discovery and metadata (accepted)

| ID | Accepted decision | Implementation follow-up |
|---|---|---|
| B1 | Separate stable local installation ID, optional author package ID, display name and physical folder | Maintain an external local registry; reconcile external renames explicitly; use package IDs for portable dependencies and local IDs for installed-copy selection |
| B2 | Shared per-game mod libraries with managed, external and engine-discovered native roots | Support registered multiple roots, distinguish copies and versions, require explicit resolution of ambiguous packages, never modify source folders |
| B3 | Per-mod discovery diagnostics with strict transactional activation | Keep valid entries usable; report malformed, unsafe, missing or ambiguous entries and root failures; block invalid selected content without invalidating unrelated mods |
| B4 | Optional reluva.mod.ini, versioned INI, valid UTF-8 and optional BOM, initial 64 KiB limit | Reject duplicate keys and unsupported schemas; ignore unknown ordinary metadata, reject unsupported required capabilities; preserve folder fallback |
| B5 | Primary content classifications plus extensible required capabilities and engine-assisted manifestless classification | Recognize native layouts through adapters; support composite requirements without granting executable permissions, enablement or official identity through metadata |
| B6 | Unicode metadata and safe host names, canonical ASCII identifiers and engine-specific resource matching | Use UTF-8 metadata and portable path handling; detect ambiguous case/Unicode aliases; report incompatible names without changing original engine matching |

All six Group B recommendations were accepted with no additional
conditions. Groups A and B are decided, not implemented. Subsequent groups are recorded below.

#### Group C: content resolution and official releases (accepted with modifications)

| ID | Accepted decision | Implementation follow-up |
|---|---|---|
| C1 | Dependency-aware user-controlled ordering | Required/optional dependencies, before/after constraints, hard/soft conflicts, stable suggested ordering and explicit confirmation; no silent enablement or reordering |
| C2 | Package version constraints with explicit user override | Exact and comparable version constraints, legacy labels, explicit installed-copy selection; permit overriding version requirements with a clear warning that the configuration may not work |
| C3 | Trusted official release graph | Model incremental, cumulative and branching releases, editions, languages and expansions; populate verified game-specific graphs in Phase 4 |
| C4 | Release-oriented official selection | Resolve official dependency order automatically; advertise only verified reconstructable official configurations; no fabricated downgrade data |
| C5 | Structured effective game compatibility with explicit user override | Evaluate release, edition, language, official components and capabilities; allow overriding mod version, patch and expansion requirements after a clear warning that the configuration may not work |
| C6 | Transactional configuration activation | Separate pending, saved and active states; preserve previous valid configuration on failure; restrict live changes to supported controlled operations |

The owner explicitly modified C2 and C5 to allow overriding version,
patch and expansion requirements with a clear warning that the
configuration may not work. The other four recommendations were
accepted unchanged. Overrides concern community compatibility
requirements; they do not create missing resources, establish an
official release without verified data, or grant code permissions.
The exact override persistence, warning scope and behavior of truly
missing required resources must be specified during implementation;
do not silently enable or substitute content. Groups A through C
are decided, not implemented; subsequent groups are recorded below.

#### Group D: native mod integration (accepted with visibility clarification)

| ID | Accepted decision | Implementation follow-up |
|---|---|---|
| D1 | RMS sole authority over native availability; disabled content is invisible | Filter native discovery, menus, filesystem enumeration, archive discovery and resource access before exposure; native activation checks are defense in depth |
| D2 | Distinct installed, enabled, eligible, active and mounted states | Engine-specific limits on simultaneous native selections; ordinary overlays remain distinct from selectable native campaigns |
| D3 | Independent compatibility of inactive native alternatives | Ineligible alternatives do not block valid launches; honor explicit RMS compatibility overrides from Group C, never native bypasses |
| D4 | Transactional native restarts | Prepare before switching; preserve previous plan, restore runtime where possible or return safely to launcher; session selection by default with explicit RMS remember option |
| D5 | Preserve native resource semantics | Respect original archive ordering within authorized content and RMS inter-layer order; report unsupported ordering |
| D6 | Unified authorization of all native activation paths | Menus, console, config, command line, restarts, saved native settings and network requests must not bypass the frozen authorized plan |
| D7 | Multiplayer and network content isolation | Preserve pure-server checks, use controlled session storage, require authorization for session changes, never enable disabled local mods or persist network changes without RMS action |

The owner accepted all seven recommendations and explicitly clarified
that disabled mods must be invisible, not merely visible but blocked
from activation. For example, when RMS enables TexturePack and NewLevel
but disables OtherLevel, native discovery and resource access must
expose only the enabled content. OtherLevel must appear nonexistent
through native mod and filesystem interfaces. Explicit guessed requests
must also be rejected. Enabled overlays need not appear in a native
campaign menu if the original engine would not list them there.
Enabled but ineligible alternatives are distinct from disabled mods.
The shared resolver already excludes disabled entries; actual native
filesystem and menu enforcement is not implemented until the relevant
engine adapter. Groups A through D are decided, not implemented.

#### Group E: resource architecture (accepted with modifications)

| ID | Accepted decision | Implementation follow-up |
|---|---|---|
| E1 | Deterministic last-applicable-layer wins | Later community mods in the configured list override earlier mods; keep official ordering, mandatory fixes and generated caches distinct |
| E2 | Extended virtual deletions and replacements | Explicit file and directory whiteouts, virtual renames, restoration and boundary-safe matching; never delete source files |
| E3 | Strict default namespace collision handling | Explicit file/directory replacements; verified engine-specific namespace exceptions |
| E4 | Implement both virtual archive-member resolution and generated replacement archives | Common member-addressing model; each engine uses the supported approach, preferring virtual resolution; format-specific writers and runtime adapters in later phases |
| E5 | Reuse shared archive architecture | Separate RMS policy from general resource access; reuse existing readers and consolidate interfaces without changing disabled-RMS behavior |
| E6 | Familiar later-mod-wins ordering by default; optional advanced per-resource control | Report overlap, identical bytes, deletions and winning sources; optional explicit resource selection in Phase 6 must respect authorization, official integrity and network restrictions |
| E7 | Verified resource transformations | Read-only inputs, verified binary patch source identity, validated outputs and isolated disposable cache; compatibility overrides do not bypass source verification |

All seven recommendations were accepted, with the owner's explicit
modifications to E4 and E6 above. Implement both archive-member
approaches, not merely one chosen globally. Later entries in the
community list win by default; advanced overrides are optional.

The owner further clarified Group D: disabling a composite mod
disables every component, not merely its native selection entry.
For example, disabling Fixes and Textures means neither the fixes
nor the textures are exposed. No resources, archive members, scripts,
patches, derived/generated outputs, or other contributions from any
disabled mod may appear in the effective game namespace. This applies
to discovery, enumeration, direct reads, archives, executable loads,
transformations and cached artifacts across native, rebuilt and guest
engines. A resource independently supplied by the base or an enabled
layer can remain visible. Stale generated artifacts must never expose
disabled contributions. Treat this as a mandatory adapter acceptance
test, not just a native-menu filter. Groups A through E are decided,
not implemented.

#### Group F: filesystem protection (accepted with modification)

| ID | Accepted decision | Implementation follow-up |
|---|---|---|
| F1 | Mandatory read-only source protection | Runtime must never modify original game or installed mod sources; use virtual replacements/deletions; explicit library management is separate |
| F2 | Copy-on-write filesystem virtualization | Redirect modifications, creates, deletions, renames and writable mappings; merge enumeration and attributes; track provenance so disabled content cannot reappear through writable copies |
| F3 | Separate writable storage categories | Distinguish saves, settings, redirected writes, generated caches, sessions and logs; use engine classification and compatibility namespaces |
| F4 | Controlled filesystem link support | Retain conservative link restrictions initially, permit explicitly registered external roots and defer safe read-only deduplication until containment supports it |
| F5 | Engine-defined resource limits and budgets | Each engine sets resource limits according to its own requirements and capabilities; shared bounded read, streaming and random-access interfaces enforce supplied limits rather than imposing one universal game-resource cap |
| F6 | Unified guest filesystem policy | Interpreter and JIT must share authorization and virtualization for guest file, CRT, mapping, executable, DLL, enumeration, deletion, rename and applicable registry operations |
| F7 | Operation-level filesystem containment | Check actual opens/writes and other relevant operations, reject escapes, use pinned handles or revalidation where appropriate, and fail safely; do not claim a comprehensive security sandbox |

All seven Group F recommendations were accepted. The owner modified F5:
resource budgets must be set by each engine based on its own limits.
The existing 256 MiB whole-file default is provisional, not a universal
engine limit. Shared APIs should accept engine-supplied limits and
support streaming without arbitrary whole-resource caps. RMS metadata
parser limits remain separate from engine resource limits. Engine
policies must account for memory, format and platform constraints.
No compatibility override may bypass source protection, containment
or resource safety limits. Groups A through F are decided, not
implemented; subsequent groups are recorded below.

#### Group G: integrity and extensibility (accepted with VFS clarification)

| ID | Accepted decision | Implementation follow-up |
|---|---|---|
| G1 | Purpose-specific content identities and SHA-256 for new RMS integrity mechanisms | Separate installation, package, configuration, generated resource, multiplayer and save identities; preserve native checksums and existing detection algorithms |
| G2 | Dependency-based cache invalidation | Track contributing inputs and generator versions, validate outputs and publish atomically; exclude stale and disabled contributions; avoid unnecessary regeneration |
| G3 | Explicit executable modification authorization | Bind permissions to the selected installed version and executable bytes; distinguish guest and host-native execution; manifests cannot grant permission |
| G4 | Verified guest code transformations and JIT invalidation | Preserve source executable, verify inputs, validate guest memory and invalidate affected translations; interpreter/JIT equivalence; implementation in Phase 6 |
| G5 | Restricted capability-based scripting | Prefer declarative transformations first; defer scripting to Phase 6; restrict resources, writes, network, host processes and memory capabilities |
| G6 | RMS metadata isolation | Reserve an explicit management namespace; exclude recognized RMS metadata from all game resource views while preserving ordinary and native metadata |
| G7 | Separate mandatory fixes and optional enhancements | Mandatory engine correctness is not a toggleable mod; optional enhancements are user-configurable and distinct from official and community content |
| G8 | Local-first package management | Local and offline management remains primary; prepare for package import/export, optional distribution, updates and deduplication without a central repository dependency |

The owner accepted all eight recommendations and asked to confirm
virtual filesystem access rather than copying active mods into cache.
The agreed architecture is VFS-first: resolve authorized loose files,
archives and virtual archive members directly from their read-only
source layers. Do not stage or duplicate enabled mods or installations
as a routine activation step. Materialize only where an engine needs
a physical representation, a transformation requires generated output,
or copy-on-write is needed for a game write. Prefer virtual archive
members to generated archives where the engine supports them, but
implement both approaches as accepted in E4. Persistent saves,
settings and redirected writes are distinct from disposable cache.
Every generated or redirected resource must remain subject to
whole-mod exclusion, input provenance and authorization. No stale
artifact may restore disabled content.

The current ContentStack supplies the initial virtual read resolver;
complete VFS enumeration, guest operations, streaming, archive-member
integration and write isolation remain implementation work. Groups A
through G are decided, not implemented; the final group is recorded next.

#### Group H: project compliance and final acceptance (accepted)

| ID | Accepted decision | Implementation follow-up |
|---|---|---|
| H1 | Dependency-ordered implementation | Use logical commits and regression coverage; follow the revised implementation sequence |
| H2 | Shared foundation scope | Implement common contracts and infrastructure; retain engine-specific adapters, writers, importers and scripting in their assigned later phases |
| H3 | Dedicated compliance pass | Correct format, static analysis, class organization, comments, headers, docs and commit checks after revised implementation; never weaken checks |
| H4 | Permanent architectural regression tests | Synthetic data for shared tests; locally owned game data for adapter checks; whole-mod exclusion and source preservation mandatory |
| H5 | Cross-platform verification | Build and test supported Windows, Linux and macOS configurations; explicitly report unsupported filesystem test cases |
| H6 | Focused component documentation | Separate current architecture and component references from planning and decision records; preserve accepted decisions, follow templates and update index |
| H7 | Compliant branch and commit management | Preserve published history; no rebase or force push; resolve initial missing sign-off with owner-approved compliant integration approach, preferably a separate integration branch if needed |
| H8 | Formal Phase 1 acceptance gates | Complete revisions, tests, compliance, platform verification and owner acceptance before Phase 2 |

All eight recommendations were accepted without further conditions.
The owner review is concluded: 54 decisions across eight groups
are accepted, including the recorded modifications and clarifications.
They supersede conflicting provisional choices in the earlier
implementation inventory. Acceptance of the design is not acceptance
of the implementation.

### Revised Phase 1 implementation plan

The following work packages implement the accepted design in dependency
order. Each package must include synthetic regression coverage and
record unresolved limitations. The earlier implementation checkpoint
is retained as historical evidence, not as the current acceptance state.

| Package | Dependencies | Foundation deliverable | Completion evidence |
|---|---|---|---|
| R1: Persistence and identities (A1-A5, B1) | Existing Config | Dedicated versioned INI profiles; stable target/profile/local mod IDs, external registry, explicit vanilla/missing states, atomic saves, previous generation and recovery, writer coordination | Rename stability, import/export data model, missing/corrupt profile errors, failed saves preserve data, backup recovery, legacy migration tests |
| R2: Discovery and metadata (B2-B6, G6) | R1 | Registered per-game roots, per-entry diagnostics, explicit duplicate-copy selection, UTF-8 manifests, required capabilities, native classification hooks and reserved management metadata | Invalid unrelated mods do not prevent valid launches; duplicate IDs require selection; Unicode, unsafe paths and unsupported capabilities tested |
| R3: Resolution (C1-C6, D1-D4, D6) | R1, R2 | Package version constraints, dependency and conflict diagnostics, stable suggested ordering, trusted release graph, structured compatibility, scoped explicit overrides, immutable running authorization and independent native eligibility | Branching/cumulative release cases, ambiguous copies, dependency cycles, explicit warning overrides, failed resolution preservation, invisible disabled alternatives |
| R4: Virtual resources (D5, E1-E6, G6) | R2, R3 | Shared VFS view over existing archives; deterministic later-mod-wins precedence, directory whiteouts, explicit replacement, archive-member addressing, provenance and overlap reporting | Lookup/list/attributes agree, composite disabled mod absent, source hashes unchanged, directory boundaries and collision cases, no routine copying |
| R5: Writable access and budgets (A5, F1-F7) | R1, R4 | Engine-defined read budgets and streaming/random-access contracts, isolated writable categories, copy-on-write provenance and virtual mutations, operation-level containment primitives | Read/write/delete/rename/mapping contracts, disabled origin cannot resurface, source preservation, path/link checks, engine-specific limits |
| R6: Integrity and capabilities (E4, E7, G1-G8, D7) | R3-R5 | SHA-256 identities, dependency-bound cache keys and atomic publication, transformation and authorization contracts, metadata isolation, mandatory/optional classifications, session policy | Changed input invalidates output, no disabled derived artifacts, verified transformation failures, permissions bound to executable identity, native checksums preserved |
| R7: Compliance and documentation (H3, H6, H7) | R1-R6 | Focused component docs and indexed plan; format, tidy, split-members, comments, headers, docs and commit audit; approved integration strategy | Repository checks pass without weakening rules; mechanical changes separate; historical decision record preserved |
| R8: Verification and acceptance (H4, H5, H8) | R1-R7 | Full supported platform build/test matrix, acceptance evidence and owner review | All required checks pass, limitations recorded, owner approves before Phase 2 |

R1 through R6 are revised implementation work, not completed items.
R7 is the previously deferred standards cleanup. R8 requires actual
verification; neither a successful commit nor a source audit is
a substitute for running the tests.

#### Cross-cutting invariants

- Disabled means zero contribution from every component: discovery,
  files, archive members, code, transformations and cached or writable
  derivatives. Independently supplied base/enabled resources remain.
- Virtual access is preferred; no routine activation-time copying.
  Materialize only for required physical representations, verified
  transformations and copy-on-write. Build both archive-member
  approaches through their later format integrations.
- Never write original game, official or installed mod sources during
  runtime. Enforce containment at each supported operation.
- Later entries in the community list win by default. Suggested order
  changes require confirmation; advanced per-resource control is
  optional and deferred to Phase 6.
- Version, patch and expansion requirements declared by community mods
  may be explicitly overridden with a clear warning. Do not bypass
  executable authorization, source verification, safety limits or
  fabricate absent official data. Specify override persistence and
  exact scope in R3 before enabling the interface.
- Resource budgets are engine-defined; management metadata limits
  remain separate. Use engine-supplied bounds rather than a universal
  game resource cap.
- Saved profiles, pending edits and active plans are distinct.
  Native selections remain session-local unless RMS explicitly
  remembers them. Network sessions cannot silently alter profiles.

#### Scope and verification gates

Phase 2 owns the launcher manager and profile import/export UI.
Phase 3 owns Elite Force native discovery, archive ordering, restart
and pure-server integration. Phase 4 owns verified game release
catalogs and official importers. Phase 5 owns rebuilt and guest
runtime adapters, including actual interpreter/JIT filesystem
interception and writable mappings. Phase 6 owns format-specific
advanced archive generation, binary and guest code patches, JIT
invalidation, restricted scripting, per-resource overrides and
optional distribution. Common interfaces are designed in Phase 1;
no engine support is claimed until its adapter passes acceptance.

For final acceptance run the supported CMake build and CTest matrix
and the repository format, tidy, split-members, comments,
check-headers, check-docs and check-commits tools. Report actual
results and any skipped platform features. The owner previously
reported code/documentation CI failures, not build failures; those
results have not been independently inspected. The initial missing
sign-off remains unresolved; preserve published history and obtain
owner approval for the concrete integration approach. No check may
be disabled to obtain a passing result.

R1 implementation is in progress. Dedicated schema-1 INI profile
files now separate stable target/profile IDs from the display name.
The selected-profile reader uses only target-owned references, rejects
missing named profiles and flags embedded profiles requiring migration.
An explicit empty reference selects vanilla. File writes use atomic
replacement and reject damaged existing profile files. The caller
currently supplies stable IDs and prepares trusted directories.
The legacy embedded API remains available for migration; no launcher
caller has been switched. Random 128-bit local identities and target identity assignment are
implemented using the existing random source. The external INI registry
records local IDs, game, optional package ID and canonical folder;
multiple copies of a package are distinct. Missing records persist and
explicit relocation preserves identity only when the old folder is
missing. Registry writes use atomic replacement; the caller still
coordinates writers. Discovery integration belongs to R2. Dedicated
profiles and the registry use bounded strict UTF-8 INI loading and
strict atomic serialization, rejecting duplicate sections/keys,
malformed lines, invalid UTF-8, unsafe file entries and oversized
management files (4 MiB limit, independent of game resources).
Legacy configuration parsing is unchanged. Recoverable managed saves
retain a previous validated INI generation, use an exclusive sibling
lock directory and compare the last strict-load snapshot before
replacement. Registry saves retain their original snapshot and reject
stale writers. Dedicated profile writes coordinate the read-to-save
window and now require a matching persisted opaque revision for
long-lived profile edits. Every successful save assigns a new
revision; unversioned provisional dedicated profiles require explicit
migration rather than being silently overwritten.
Profile backup inspection and explicit profile/registry restoration
validate domain data before replacing the primary and preserve the
backup. Recovery now assigns fresh profile and registry revisions rather than
replaying prior revision IDs. Unversioned provisional profiles are rejected; explicit conversion
of those files remains a review item.
A crashed writer can leave a lock directory requiring explicit
operator reconciliation. Locks coordinate participating writers only,
not legacy callers or arbitrary external edits. Full power-loss
durability and trusted directory containment are not claimed.
Explicit embedded profile migration now requires a stable target ID,
a prepared management directory and explicit legacy-to-local mod ID
mappings. It writes the dedicated profile before saving the main
configuration through the recoverable snapshot API. Legacy keys remain
for rollback; a failed main save can leave an unreferenced profile.
Engine-defined save namespaces now have separate path calculation and
preparation helpers; existing saves are not moved automatically.
Portable schema-1 INI transfer now preserves ordered package/version
references, manifestless display hints, official choices and native
selection by slot. Import requires explicit distinct local-copy
selections and matching engine/game identity; it creates an unsaved
profile with a fresh ID, not an active configuration. Exact package
versions are required when present; compatibility overrides and full
resolution belong to R3. No local paths, target IDs, permissions or
saves are exported. Candidate discovery and validation are caller
responsibilities until R2. The launcher remains unmigrated.
Do not begin Phase 2
until R8 and owner acceptance are complete.

### R1 review register

The owner requested an explicit record of provisional R1 choices and
limits for review at the end of this package. Review every row before
closing R1, record the disposition and carry later-package obligations
forward. This register does not supersede the accepted A-H decisions.

| Item | Current choice or limitation | Review before R1 closure |
|---|---|---|
| Identity allocation | Random 128-bit lowercase hexadecimal IDs from existing random source; target IDs unique within Config | Check collision handling, imported identities and target rename workflow |
| Identity storage | Target-owned references; prefixed INI filenames; canonical 32-hex local IDs across stored profiles, registry and transfer | Review conversion of provisional human-readable IDs, path length and allocation |
| Registry | External schema-1 INI; canonical folder and observable physical alias rejection on load | Review game scope, pairwise comparison cost, missing/inaccessible copies and R2 discovery contract |
| Relocation | Explicit reconciliation only if old path missing; no byte identity verification | Review replacement identity evidence and user confirmation |
| Managed INI | Strict UTF-8, optional BOM, duplicate rejection, 4 MiB metadata cap | Review cap, unknown fields, whitespace rules, encoding and round-trip tests; engine resources unaffected |
| Legacy configuration | Explicit migration requires strict main snapshot, preassigned target ID, explicit local mappings; retains embedded keys | Review orphan profile cleanup, legacy rollback, target directory preparation and nonparticipating writers |
| Profile selection | No reference is first-run vanilla; empty reference explicit vanilla; named missing/damaged profile error | Review partial target metadata and temporary vanilla state |
| Storage containment | Shared checked profile-directory preparation; trusted root and complete protected-root list required | Review integration, alias policy and subsequent operation containment in R5 |
| Backup policy | One previous parsed generation, reserialized; new serialization validated before backup rotation | Review I/O failure after backup rotation, comment preservation and recovery evidence |
| Writer coordination | Exclusive sibling lock directory, parsed snapshot comparison and opaque profile revisions | Review crash-stale locks, alias paths, nonparticipating writers, unversioned profiles and revision replay after recovery |
| Durability | Atomic replacement and file flush; no complete power-loss guarantee | Review directory sync, Windows temporary handle safety, permissions and platform constraints |
| Recovery | Fresh revisions; compare observed primary bytes and parsed backup under lock; preserve backup | Review UI confirmation snapshot, oversized/unreadable primary recovery, external edits and unversioned files |
| Save compatibility | Engine-supplied namespace encoded beneath profile saves; legacy path API unchanged | Review namespace assignment, existing save migration and per-engine compatibility semantics |
| Import/export | Schema-1 portable INI; ordered slots, exact version references, explicit mapping even for unique matches; manifestless manual mapping | Review export of missing mods, version overrides in R3, candidate provenance, 10000-slot limit, fresh ID allocation and UI in Phase 2 |
| Verification | Synthetic tests committed but not independently executed | Audit compile/test results and record platform limitations; standards cleanup R7 |

#### R1 consistency audit: first pass

Fresh revisions on profile and registry recovery prevent replay of
old cooperating editor snapshots. Validate new serialized data before
rotating the backup; a later I/O failure can still replace the backup
with the current valid primary. Reject duplicate target references
when selecting a named profile. Apply portable official reference
limits consistently. Remaining audit items include canonical identity
constraints (provisional human-readable IDs still accepted by profile
paths), unversioned profile overwrite, directory preparation, explicit
recovery confirmation and physical folder aliases. No tests have been
executed in this pass.

#### R1 consistency audit: second pass

Use a single canonical local identity validator across persistent
profiles, registry, migration and portable transfer. Stored profile
mod selections must use installed-copy IDs, not author package IDs.
Reject unversioned provisional dedicated files and new-profile
attempts to overwrite existing profiles. The earlier embedded API
remains unchanged. Explicit conversion of provisional dedicated
files is not implemented; review whether it is needed before R1
closure. This deliberately tightens the unreleased branch format,
not existing released engine settings. Regression assertions cover
invalid path identities and new-profile collisions.

#### R1 consistency audit: third pass

Shared management-directory preparation now uses the same protected
root and link-component checks as save/cache preparation. The caller
must still supply every protected root, use a dedicated existing
management root, and protect subsequent operations. Registry decoding
rejects currently observable duplicate physical directories; missing
or inaccessible entries remain for discovery diagnostics. The alias
check is pairwise and can be expensive for very large registries.

Recovery now captures bounded raw primary bytes (or absence) during
backup loading and rechecks them under the writer lock before restore.
A changed primary or backup requires fresh inspection. A loaded
backup cannot be saved through the ordinary recoverable-save API.
Domain convenience functions inspect and restore in one call; the
manager still needs to bind user confirmation to that inspection.
Oversized or unreadable primaries cannot use this automatic restore
path; manual preservation/reconciliation is required.

Migration preflights the strict main snapshot before creating a
dedicated profile. A later race or I/O failure can still leave an
unreferenced file; the error includes its identity. Original keys
remain intact. Multi-file transaction cleanup and confirmation
policy remain review items.

#### R1 audit checkpoint

The planned source consistency audit has covered identity validation,
overwrite protection, backup/revision replay, management directory
preparation, registry aliases, recovery concurrency and migration
preflight. Remaining design choices are in the review register and
audit notes. No R1 test execution or supported-platform verification
has been confirmed. Owner review and disposition of the remaining
items are required before R1 closure; R2 has not started.

#### R1 owner review: Group A (accepted)

| ID | Disposition | Implementation direction |
|---|---|---|
| A1 | Accepted | Retain opaque 128-bit hexadecimal local identities independent of names, package IDs and paths. |
| A2 | Accepted | Consistent collision detection and bounded allocation retries; imported profiles receive fresh local IDs. |
| A3 | Accepted with clarification | Retain mods/<gamename>/ as the standard installation layout. Registry-mediated explicit cross-game references associate one physical installed copy and local ID with compatible games, subject to metadata and engine validation. Each target/profile independently controls enablement and order; disabled mods contribute nothing. VFS reads the authorized source directly, without routine copying, filesystem links or cross-game directory scans. No mandatory shared folder. |
| A4 | Accepted | Index reliable physical filesystem identities where supported; conservative fallback and per-entry diagnostics for missing/inaccessible records. |
| A5 | Accepted | Retain missing records until explicit removal; distinguish availability states, warn about profile references and never silently substitute another copy. |
| A6 | Accepted | Evidence-assisted explicit relocation; use available metadata and later R6 fingerprints, warn on differences, allow confirmed moved-and-updated copies without requiring identical bytes. |
| A7 | Accepted | Controlled metadata reconciliation preserves local identity; ordinary name/version updates do not allocate new identities; package identity changes require explicit reconciliation. |
| A8 | Accepted | Do not permanently support every provisional branch format; retain embedded migration and document conversion/recreation, with targeted conversion if real user data exists. |

All eight Group A decisions are accepted. Cross-game references are
explicit registry associations, not automatic enablement or a change
to the primary per-game folder layout. Implementation follows the
review; discovery and adapter integration remain in their assigned
packages.

#### R1 owner review: Group B (accepted)

| ID | Disposition | Implementation direction |
|---|---|---|
| B1 | Accepted | Retain versioned, human-readable INI as the management format; separate supporting files where future complexity warrants. |
| B2 | Accepted | Named, documented per-file limits: manifest 64 KiB, dedicated and portable profiles 4 MiB each, shared registry 32 MiB. Retain bounded reference counts; report excess without truncation. Engine resource limits remain engine-defined. |
| B3 | Accepted | Accept ordinary unknown metadata and preserve it where applicable; reject unsupported required features, unsupported schemas, duplicate sections/keys, malformed syntax, invalid UTF-8 and missing required fields; document optional defaults. |
| B4 | Accepted | Unicode metadata, canonical ASCII identifiers and lossless filesystem paths; field-specific validation and documented escaping/encoding where needed to avoid whitespace loss. |
| B5 | Accepted | Distinguish first-run vanilla, explicit vanilla, named profile, temporary vanilla and unavailable/damaged profile. Temporary vanilla leaves saved choices intact. Vanilla excludes community mods and optional enhancements while retaining applicable legitimate official release configuration and mandatory engine requirements. |
| B6 | Accepted | Main INI holds target identity, installation settings, active reference and target RMS settings; dedicated files hold authoritative profile choices and revision. Publish references only after profile persistence succeeds. |
| B7 | Accepted | Explicit non-destructive, retry-safe embedded migration with completion tracking; explicit copy mapping, original records retained through verification, optional explicit archive/cleanup thereafter. |
| B8 | Accepted | Distinguish valid inactive profiles from incomplete migration/import operations. Track incomplete operations and offer resume, retain or discard; never delete solely because a profile is not selected. |

All eight Group B recommendations are accepted without modifications.
Implementation corrections follow the review.

#### R1 owner review: Group C (accepted)

| ID | Disposition | Implementation direction |
|---|---|---|
| C1 | Accepted | Retain one previous known-good generation per managed configuration; defer additional history and user snapshots. |
| C2 | Accepted | Prepare, validate and flush both staged generations before recoverable publication. Failed saves preserve the last committed configuration and a valid recovery generation; do not report incomplete transactions as committed. |
| C3 | Accepted | Use OS-managed writer locks (Windows file-region locks, Linux/macOS descriptor-based advisory locks); lock ownership ends on process exit. Persistent lock-file existence alone is not ownership. Fail safely or use a documented conservative fallback on unsupported filesystems. |
| C4 | Accepted | Retain revisions and locking; every successful managed update or restoration establishes a fresh generation identity. Reject stale edits and require explicit reconciliation rather than automatically merging choices or ordering. |
| C5 | Accepted | Two-stage recovery inspection and confirmation bound to the exact observed primary and backup; reinspection required after changes. Offer separate preservation of damaged primary before replacement. Manager UI belongs to Phase 2. |
| C6 | Accepted | Standard recovery for missing or malformed readable primaries; explicit preservation/quarantine for oversized files; report permissions and unsafe links without bypassing checks. Reject damaged backups; if neither generation is usable, offer explicit fresh configuration creation. |
| C7 | Accepted | Flush staged files, synchronize directory metadata where supported, check replacement results and preserve applicable permissions. Distinguish committed, incomplete and uncertain results; do not promise universal power-loss durability. |
| C8 | Accepted | Lightweight durable transaction intent/tracking for multi-file operations, retry-safe recovery and no deletion of unrelated files. No general-purpose database or transactional filesystem required. |

All eight Group C recommendations are accepted without modifications.
Implementation corrections follow the review.

#### R1 owner review: Group D (accepted)

| ID | Disposition | Implementation direction |
|---|---|---|
| D1 | Accepted | Consistent logical layout under platform-appropriate Reluva data storage: reluva.ini, per-game mods, rms management registry/profiles/transactions/recovery, target/profile runtime saves/settings/writes/cache, sessions and logs. Preserve existing unrelated storage conventions; physical roots may differ. |
| D2 | Accepted | Shared protected-source inventory for preparation: original installations and imported source media, managed/external mods, official source data and other immutable content. Do not rely on independently assembled incomplete engine lists. Operation-level containment belongs to R5. |
| D3 | Accepted | Allow explicitly registered external roots and validated legitimate platform aliases across drives; reject unsafe traversal, ambiguous or unauthorized redirection. |
| D4 | Accepted | Engines determine stable save compatibility namespaces from relevant format/release/campaign/gameplay factors; do not use the full content fingerprint or generated-cache identity as the save namespace. |
| D5 | Accepted | Preserve saves on profile rename, compatible edits and target relocation preserving identity. Separate storage for duplicate/imported profiles; optional explicit compatible save copy. Offer explicit save retention or deletion on profile removal; never silently share writable save directories. |
| D6 | Accepted | Shared non-destructive save migration contract; engine-assisted identification and verification, explicit import/copy preserving originals, no silent overwrites or incompatible imports. Game-specific recognition and migration follow engine integration. |
| D7 | Accepted | Separate persistent saves/settings/configuration/recovery, engine-defined redirected writes, reconstructable unused cache, session-scoped temporary content, unresolved transaction records and retention-managed logs. Cache cleanup must never remove persistent data; redirected writes are not disposable by default. |
| D8 | Accepted | Temporary vanilla uses engine-defined compatibility and isolated writable state where necessary; compatible save namespace reuse permitted. Never overwrite saved mod choices, native selection or incompatible settings; stale redirected content must not expose disabled mods. |

All eight Group D recommendations are accepted without modifications.
Implementation corrections follow the review.

#### R1 owner review: Group E (accepted)

| ID | Disposition | Implementation direction |
|---|---|---|
| E1 | Accepted | Retain versioned portable INI for engine/game, display name, desired release, official content, ordered community references, native selection, optional enhancements and compatibility requirements as corresponding features arrive. Exclude local paths/identities, saves and executable authorization. |
| E2 | Accepted | Export missing or inaccessible mods using retained last-known package metadata; preserve order and explicitly represent unknown identity/version information. Never invent metadata or silently omit references. |
| E3 | Accepted | Prefer exact package/version matches; evaluate differing or unknown versions with warnings and explicit compatibility overrides under R3. Never bypass verified binary source requirements, official integrity, code authorization or filesystem safety. Different packages are not automatic matches. |
| E4 | Accepted | Propose unique exact installed-copy matches automatically; require explicit resolution of ambiguous/incompatible references and confirmation of the complete resolved configuration before saving. No automatic activation. |
| E5 | Accepted | Manifestless matching uses display/folder hints, native metadata, known versions and later R6 fingerprints; names are not unique identities. Require explicit confirmation rather than silently inferring identity. |
| E6 | Accepted | Persist explicitly unresolved imported configurations, preserving intended order and missing references. Block launch until required references resolve and validate; keep drafts separate from active launch plans, with no silent disabling, removal or substitution. |
| E7 | Accepted | Separate import, reference resolution, compatibility validation, local authorization, persistence and activation. Imported profiles never inherit executable/network permissions or trusted-content status; apply the same validation as local profiles. |
| E8 | Accepted | Explicit configuration transfer, not automatic synchronization. Rename/edit preserve identity; duplication/import allocate new IDs; export leaves identity unchanged. Updating an existing profile from import requires explicit confirmation and revision checks. Never overwrite by display name. |

All eight Group E recommendations are accepted without modifications.
Implementation corrections follow the review; R3 and R6 retain their
compatibility and integrity responsibilities.

#### R1 owner review: Group F (accepted)

| ID | Disposition | Implementation direction |
|---|---|---|
| F1 | Accepted | Implement six dependency-ordered R1 correction batches with focused commits and regression tests rather than a single rewrite. |
| F2 | Accepted | Maintain decision-level traceability to implementation, verification and explicit later-package responsibilities. |
| F3 | Accepted | Deterministic synthetic failure injection at temporary creation, serialization, write, synchronization, backup preparation, primary publication, backup publication and finalization; report committed, failed or recovery-required states accurately. |
| F4 | Accepted | Permanent regression coverage for identities, registry, configuration, persistence, recovery, storage, migration and portable transfer, including unresolved import launch rejection. |
| F5 | Accepted | Verify compilation and shared functional tests on Windows, Linux and macOS, including locking, replacement, aliases, Unicode and recovery. Explicitly report capability skips, not as passes. |
| F6 | Accepted | Correct build, functional, data-loss and contract defects before R1 closure. Retain dedicated R7 mechanical code/documentation/commit compliance cleanup without weakening checks. |
| F7 | Accepted | Implement R1 shared contracts now; keep discovery in R2, resolution in R3, virtual resources in R4, operation-level writes in R5, integrity/capabilities in R6, compliance in R7 and final Phase 1 acceptance in R8. |
| F8 | Accepted | Close R1 only after all decisions are recorded, agreed corrections are implemented, later obligations are documented, audit and required functional/platform verification are complete, residual limitations are accepted and the owner explicitly approves closure. |

All eight Group F recommendations are accepted without modifications.
The R1 owner design review is concluded: 48 of 48 decisions accepted
across Groups A-F (A3 with the recorded cross-game clarification).
The design review is not implementation acceptance. No correction
batch is claimed complete and no functional test result is confirmed.

### R1 correction implementation plan

This plan implements the accepted R1 review decisions. R1.1-R1.6 are
correction batches within R1, not replacements for R2-R8. Each batch
uses focused commits, synthetic regressions and traceability updates.
Do not proceed to R2 before the R1 acceptance gate. Do not begin
Phase 2 before R8 and the existing Phase 1 acceptance gate.

The [development ledger](content-identity-progress.md) tracks actionable
implementation and outstanding verification separately. Independent
work within approved R1 may proceed while external checks are pending;
all dependency contracts and acceptance gates remain mandatory.

#### R1.1: persistence infrastructure

Dependencies: none. Decisions B1-B4, C1-C8, F3-F4.

1. Parameterize strict INI load, save and recovery limits by file type:
   64 KiB manifests, 4 MiB dedicated/portable profiles, 32 MiB registry.
   Keep existing legacy APIs compatible; define and document the main
   configuration policy separately. Preserve bounded reference counts.
2. Establish lossless field encoding for paths and metadata, with
   canonical ASCII IDs, strict UTF-8 and ordinary unknown metadata
   preservation. Unsupported required features fail closed.
3. Replace exclusive directory locks with stable sibling lock files:
   Windows LockFileEx; POSIX descriptor advisory locks on Linux/macOS.
   Keep lock files in place to avoid split ownership. Validate entries,
   release handles via RAII, and fail safely on unsupported storage.
4. Stage and validate new primary and previous-generation data before
   publication. Define a durable intent record and a commit point,
   recovery-required/uncertain results and retry-safe reconciliation.
   Validate transaction ownership and destinations, never act on
   arbitrary paths from an intent record. Preserve committed primary
   and a valid recovery generation on every supported failure path.
5. Flush files and supported directory metadata, preserve applicable
   permissions and harden temporary file handling. Document filesystem
   limits; no universal crash or power-loss guarantee.
6. Fresh generation identities for managed updates and recovery;
   keep stale-editor and snapshot checks. Provide two-stage recovery
   objects binding confirmation to inspected primary and backup.
   Preserve damaged bytes optionally; define explicit oversized
   quarantine, missing-file and permission/link error handling.
7. Introduce deterministic failure-injection seams and regressions
   alongside each persistence change; test process exit releases locks,
   conflicts, interruption/retry, corrupted inputs and backup integrity.

Exit: bounded lossless round trips, lock/revision and recovery
contracts, transaction failure matrix, and recorded platform results.
Do not claim a transaction safe solely because its normal path passes.

#### R1.2: identity and registry

Dependencies: R1.1. Decisions A1-A8, B3-B4, E2, E5.

1. Consolidate bounded collision retries for target, profile, installed
   copy and revision allocation; reject existing identities safely.
2. Evolve registry schema for one physical installed copy with explicit
   per-game associations, preserving standard per-game folders. Keep
   associations separate from compatibility evidence and enablement.
   No copying, filesystem links or automatic cross-game scanning.
3. Index physical directory identity using reliable platform evidence,
   with conservative fallback and individual diagnostics when unknown.
4. Persist missing/inaccessible entries and last-known package, version,
   display/folder and native metadata where available. Support explicit
   reference-aware removal, metadata changes and relocation with
   evidence/confirmation; never silently substitute another copy.
5. Define migration of existing registry records; preserve unknown
   ordinary fields and document provisional branch format conversion.
   R2 supplies discovery/classification and R6 stronger fingerprints.

Exit: stable IDs, independent cross-game associations, alias rejection,
missing-copy retention and metadata/relocation tests. Compatibility
assessment is not authorization.

#### R1.3: profile lifecycle

Dependencies: R1.1, R1.2. Decisions B5-B8, A2, D5, D8, E8.

1. Expose distinct first-run, explicit vanilla, selected, temporary
   vanilla and unavailable/damaged launch states. Temporary vanilla
   is session-only and retains applicable official configuration and
   mandatory requirements. Never silently choose another profile.
2. Establish checked target-owned active references, profile listing,
   creation, rename, duplication and explicit lifecycle operations,
   with stable IDs and revision checks. Separate persistent save
   retention decisions from configuration deletion.
3. Make embedded migration retry-safe with persistent operation
   identity, explicit copy mapping and completion tracking. Persist
   profile before main reference; verify before legacy archive/cleanup.
4. Distinguish intentionally inactive profiles from incomplete
   operations. Provide inspect/resume/retain/discard contracts without
   automatic deletion of unrelated or intentionally inactive profiles.
5. Test target rename, selection, failed publication, interruption,
   retries, existing references and temporary vanilla nonmutation.

Exit: lifecycle and migration contracts are recoverable and do not
silently change saved choices. Manager controls follow in Phase 2.

#### R1.4: storage architecture

Dependencies: R1.1-R1.3. Decisions D1-D8.

1. Define centralized platform-rooted logical layout and typed paths
   for management, profiles, transactions, recovery, saves, settings,
   redirected writes, cache, sessions and logs. Keep existing unrelated
   conventions; do not move data implicitly.
2. Define shared protected-source inventory covering all registered
   immutable sources, including inactive mod copies and external
   libraries. Validate root disjointness, physical aliases and safe
   preparation; distinguish allowed registered roots from traversal.
3. Retain engine-defined save compatibility namespaces and stable
   target/profile association; define explicit copy/retention/deletion
   contracts with no silent sharing of writable save directories.
4. Define non-destructive engine-assisted save import/migration
   contract and storage lifetime/cleanup rules. Separate temporary
   vanilla writable state where necessary and prohibit disabled
   content resurrection. Game-format migration follows engine
   adapters; runtime containment and COW provenance remain R5.
5. Test protected overlaps, aliases, namespace stability, profile
   isolation, cleanup boundaries and preservation of existing saves.

Exit: shared storage contracts and safe preparation, not a claim of
engine runtime containment or completed game-specific save migration.

#### R1.5: portable transfer

Dependencies: R1.1-R1.4. Decisions E1-E8, B8.

1. Extend portable INI data model and ordinary metadata preservation;
   retain ordered references, official choices and native selection.
   Add later-feature fields when their semantics are implemented.
   Never serialize local paths, local IDs, saves or permissions.
2. Export missing/inaccessible copies using last-known metadata;
   preserve explicit uncertainty and every ordered reference.
3. Propose unique exact matches; report ambiguous/missing candidates.
   Provide manifestless evidence hints and explicit confirmation.
   Version override semantics and effective release evaluation stay
   in R3; stronger content matching stays in R6.
4. Persist unresolved drafts separately from active plans, retaining
   all reference slots and intended order. Require resolution and
   validation before launch. Do not silently drop references.
5. Allocate fresh IDs for imports/duplicates; explicit revision-checked
   update of an existing profile is a distinct operation. Keep
   import, resolution, authorization, persistence and activation
   separate; no automatic synchronization.
6. Test round trips, missing references, candidate ambiguity,
   confirmation, revisions, unsupported features and launch rejection.

Exit: portable choices and unresolved drafts persist safely without
automatic activation or inherited authorization.

#### R1.6: integration and verification

Dependencies: R1.1-R1.5. Decisions F1-F8 and all batch exit criteria.

1. Audit the complete R1 interfaces and call sites, including compatibility
   between registry IDs, stored profiles, draft references and resolver
   input. Correct functional defects and update synthetic fixtures.
2. Execute permanent unit and failure-injection tests and supported
   Windows/Linux/macOS build/test matrix. Record exact commit, platform,
   commands, outcomes, skips and blockers; a skip is not a pass.
3. Update every traceability row with implementation commit(s), test
   evidence or explicit later-package scope. Record remaining limits
   and review dispositions. Do not weaken checks to obtain a pass.
4. Present owner acceptance report. Mechanical formatting, documentation
   restructuring and commit-history compliance remain R7; functional
   failures must be corrected before R1 closure.

Exit: all accepted R1 obligations implemented and verified at their
assigned scope, later obligations explicitly assigned, residual
limitations reviewed, and explicit owner approval before starting R2.

#### R1 decision traceability baseline

Status: initial = an earlier implementation exists but correction or
verification is still required; pending = accepted work not yet
implemented; process = governs execution/acceptance. None of these
statuses denotes verified completion. All rows currently lack
confirmed test execution. Update with commit and test evidence as
work proceeds. IDs below refer to the R1 review, not the earlier
Phase 1 owner review.

| Decision | Correction batch | Baseline | Later responsibility |
|---|---|---|---|
| A1 | R1.2 | Initial | None |
| A2 | R1.2, R1.3, R1.5 | Initial | None |
| A3 | R1.2 | Pending | R2 discovery, R3 eligibility, R4 authorized resource access |
| A4 | R1.2 | Initial | R2 discovery diagnostics |
| A5 | R1.2 | Initial | Phase 2 management UI |
| A6 | R1.2 | Initial | R2 metadata evidence, R6 fingerprints |
| A7 | R1.2 | Pending | R2 metadata integration |
| A8 | R1.2, R1.3 | Initial | Targeted conversion only if needed |
| B1 | R1.1 | Initial | None |
| B2 | R1.1 | Limit correction implemented; tests unverified | R2 manifest integration, R5 engine resource limits |
| B3 | R1.1-R1.5 | Retained registry/profile keys; remaining policy open | R2/R3 required capability semantics |
| B4 | R1.1-R1.2 | Managed encoding correction; tests unverified | R2 engine name matching |
| B5 | R1.3 | Initial | R3 effective release, Phase 2 UI |
| B6 | R1.3 | Initial | Phase 2 launcher integration |
| B7 | R1.3 | Initial | Phase 2 migration workflow |
| B8 | R1.3, R1.5 | Pending | Phase 2 operation UI |
| C1 | R1.1 | Previous generation retained; restore keeps backup; tests unverified | None |
| C2 | R1.1 | Initial intent publication; durability and tests open | None |
| C3 | R1.1 | OS lock correction implemented; tests unverified | None |
| C4 | R1.1 | Unified domain revision, exact snapshots and intent identity checks; unverified | Phase 2 reconciliation UI |
| C5 | R1.1 | Domain inspect/confirm, exact observations and optional preservation implemented; unverified | Phase 2 confirmation UI |
| C6 | R1.1 | Shared/domain quarantine and fresh preparation added; verification open | Phase 2 exceptional recovery UI |
| C7 | R1.1 | POSIX sync/mode and Windows exclusive temporary creation partial; unverified | Filesystem-specific limits documented |
| C8 | R1.1, R1.3 | Single-save intent initial; multi-file lifecycle open | Phase 2 recovery UI |
| D1 | R1.4 | Initial | R5 writable categories, Phase 2 integration |
| D2 | R1.4 | Initial | R2 source discovery, R5 operation containment |
| D3 | R1.4 | Initial | R2 registered roots, R5 containment |
| D4 | R1.4 | Initial | Engine adapters assign namespaces |
| D5 | R1.3-R1.4 | Initial | Phase 2 lifecycle UI |
| D6 | R1.4 | Pending | Engine-specific save migration |
| D7 | R1.4 | Initial | R5 runtime writes, R6 cache lifecycle |
| D8 | R1.3-R1.4 | Pending | R3 launch plan, R4 exclusion, R5 write provenance |
| E1 | R1.5 | Initial | R3 release/compatibility, R6 capabilities |
| E2 | R1.2, R1.5 | Pending | R2 metadata refresh |
| E3 | R1.5 | Initial | R3 version overrides |
| E4 | R1.5 | Initial | Phase 2 confirmation UI |
| E5 | R1.2, R1.5 | Initial | R2 native hints, R6 fingerprints |
| E6 | R1.5 | Pending | R3 resolution, Phase 2 draft UI |
| E7 | R1.5 | Initial | R3 validation, R6 authorization, Phase 2 activation |
| E8 | R1.3, R1.5 | Initial | Phase 2 profile operations |
| F1 | R1.1-R1.6 | Process | None |
| F2 | R1.1-R1.6 | Process | Carry traceability into later packages |
| F3 | R1.1, R1.6 | Per-generation checkpoint matrix and process-exit cases added; execution open | None |
| F4 | R1.1-R1.6 | Initial | Permanent regressions maintained |
| F5 | R1.6 | Pending | R8 full Phase 1 matrix |
| F6 | R1.6 | Process | R7 mechanical compliance |
| F7 | R1.1-R1.6 | Process | R2-R8 and engine phases |
| F8 | R1.6 | Process | Explicit owner acceptance before R2 |

#### R1.1 implementation checkpoint: bounded metadata

Named limits are shared by manifest loading and strict INI persistence:
64 KiB manifest, 4 MiB dedicated profile, 4 MiB portable profile,
32 MiB registry. The main strict INI retains its existing 4 MiB
default pending review of integration with legacy writers.
The strict-load snapshot carries its selected limit through save,
stale-snapshot checks, backup inspection and restoration. Serialization
checks its byte budget incrementally. Existing unbounded legacy
configuration interfaces remain unchanged.

B2 has initial correction code and a synthetic bounded-save/recovery
regression; execution remains unverified. Lossless field encoding,
unknown metadata preservation, OS locks, transaction publication,
durability, recovery confirmation and failure injection remain open.
This checkpoint is not R1.1 completion.

#### R1.1 implementation checkpoint: writer locks

The cooperating writer lock is a stable sibling regular file rather
than a directory. Windows uses an exclusive LockFileEx byte range;
Linux/macOS use nonblocking flock on an open descriptor. Handle
validation rejects nonregular files, hard links and reparse points.
Closing the handle releases ownership; the file remains in place.
A legacy lock directory is rejected, not silently removed. Never
unlink a lock file while another process may use it.

The management directory must remain trusted. Advisory locks do not
coordinate legacy/nonparticipating writers, and remote filesystem
semantics require verification. No fallback bypasses a failed lock.
The regression now holds a real OS lock and checks save rejection,
then releases it. Process-crash and supported-platform verification
remain pending. C3 has correction code, not verified completion.

#### R1.1 implementation checkpoint: lossless managed values

Dedicated profile, registry and portable INI writers opt into a
first-line encoding marker (; reluva-managed-values=1). Ordinary
values remain readable; values with significant edge whitespace,
line breaks or literal @hex: prefixes use lowercase hexadecimal
UTF-8 bytes following @hex:. Strict readers reject invalid escapes
and unsupported marker versions. Unmarked provisional files retain
plain syntax, including literal prefixes. Encoded bytes count toward
the file budget. Main INI remains plain for existing legacy readers;
unrepresentable main values fail rather than silently truncate.

Registry updates preserve ordinary unknown keys on retained records;
profile updates already preserve the loaded configuration. Portable
data-model extension and unknown-section policy remain open for
R1.5/R1.2; do not treat unknown metadata as capability authorization.
Invalid UTF-8 and NUL remain rejected. Non-UTF-8 host filenames
require explicit diagnostics rather than lossy conversion. The
encoding convention is an implementation choice for owner review.
Tests are added but not executed.

#### R1.1 implementation checkpoint: publication intent

A bounded sibling .transaction record stores exact old primary,
old backup and proposed generation bytes, with a versioned binary
header and length framing. No paths are read from the intent.
Normal managed loads and backup inspection refuse pending intents.
The primary replacement is the publication point; backup replacement
follows using original primary bytes. The existing backup is untouched
until primary publication. Explicit reconcileSaveTransaction obtains
the writer lock and compares actual generations: abandon an unpublished
intent, finish a published backup, or refuse unexpected changes.
Identical proposed bytes do not rotate the backup.

This is an initial transaction implementation, not yet a verified
durability protocol. The record is not authenticated; it assumes a
trusted management directory. Domain validation of intent contents,
file identity/ownership binding, separate staged-file validation,
directory synchronization, permissions, structured publication results
and failure-injection seams remain open. The existing atomic byte writer
is reused, including its Windows temporary-file limitations. Intent
reconciliation handles cooperating writers; external changes can still
race operations. Journal size is bounded by three file budgets plus
framing, so memory use can exceed a single metadata budget. Tests
construct interrupted states and check refusal on unexpected changes;
no tests have been executed. C2 and C8 remain partial.

#### R1.1 implementation checkpoint: validation and synchronization

Strict parsing is reusable for in-memory generation validation.
Proposed serialization must round-trip to the same settings before
publication. Existing backup and all intent generations must parse
under the caller's selected encoding and budget; malformed backup
blocks ordinary saves. Snapshot checks and recovery confirmation
now compare raw bytes as well as settings, including external comment
edits. A misplaced encoding marker is rejected.

Strict POSIX writes retain ordinary permission bits of existing
destinations and synchronize parent directory metadata after rename
and intent removal. Windows temporary creation uses bounded random
names and CREATE_NEW, avoiding the previous create/reopen gap and
fixed MAX_PATH buffer. Windows retains MoveFileEx WRITE_THROUGH;
ACL/owner preservation and platform durability remain unverified.
POSIX ownership, ACLs and extended attributes are not preserved
by this checkpoint. Synchronization failure after replacement is
uncertain publication, not a guaranteed rollback. Reconciliation
synchronizes before removing the intent.

Transaction validation is syntactic, not domain validation or
authentication. Intent ownership binding, explicit outcome types,
staged-file readback, failure injection, exceptional recovery and
domain confirmation remain outstanding. Reconciliation callers must
select the correct encoding and budget. Tests cover invalid intent
generation, exact snapshots and POSIX permission bits; not executed.

#### R1.1 implementation checkpoint: save outcomes and fault checkpoints

ConfigSaveResult exposes committed, failed, recovery-required and
uncertain states through saveRecoverableDetailed. Existing callers
retain the Error-returning wrapper; domain-level propagation remains
open. Errors before intent publication are failed; primary publication
I/O errors and finalization errors conservatively report uncertainty.
A pending intent blocks a repeat save and reports recovery required.
Strict temporary writes are read back byte-for-byte before replacement;
the published intent is also read back before primary publication.

Optional per-call fault callbacks exercise serialization, intent
preparation, primary publication, backup publication and finalization.
Tests invoke the actual save path, then reconcile twice and verify
primary and backup contents. Fine-grained create/write/fsync faults,
real process termination, structured reconciliation results and
cross-platform execution are still open. Readback uses the existing
bounded reader and assumes trusted directory ownership. It is not
a defense against a hostile concurrent directory writer. Transaction
destination binding and domain validation remain open.

#### R1.1 implementation checkpoint: destination binding and I/O faults

Version 2 transaction intents bind to the canonical parent and exact
filename plus the configured byte limit and encoding. A misplaced
record or mismatched parsing policy is rejected even when generation
bytes happen to match. Binding is bounded to 64 KiB and is compared,
never used as a destination. It is not authentication or a physical
directory identity guarantee; trusted directory ownership remains a
precondition. Provisional v1 pending records are refused and retained
for manual inspection rather than automatically replayed.

Per-call fault injection now covers temporary creation, writing,
file synchronization, readback, replacement and directory
synchronization. The latter simulates failure after replacement.
Current tests interrupt the first low-level operation (intent write);
per-generation targeting, short writes and process termination remain
open. Conservative uncertain results are retained for atomic-writer
failures until publication-aware low-level outcomes are introduced.
Fixed three incompatible Error returns in the detailed save method
identified by source inspection. Compilation remains unverified.

#### R1.1 implementation checkpoint: publication-aware results

The internal atomic writer reports not replaced, replaced, or unknown
publication state. Deterministic failures before replacement of the
intent now report failed rather than uncertain; failures before
primary or backup replacement after intent publication require
recovery. Actual replacement errors remain conservatively uncertain.
The detailed reconciliation API distinguishes no transaction,
abandoned unpublished intent, completed publication, blocked recovery
and uncertain finalization. Existing Error wrappers remain available.

Failure callbacks can capture operation-local state. The regression
matrix targets each of six file-operation checkpoints independently
for intent, primary and backup (18 cases), and checks the resulting
reconciliation classification and retained generations. Source review
also corrected a misplaced POSIX fault callback in the directory
sync helper, applying it to the temporary file flush instead.
No compilation or regression execution is claimed. Real short writes,
process termination, domain propagation, physical ownership binding,
generation IDs and exceptional recovery remain outstanding.

#### R1.1 implementation checkpoint: generation and recovery observations

Every recoverable save and successful backup restoration now writes
a fresh 128-bit hexadecimal generation in a reserved INI comment.
The identifier differs from the observed primary and backup where
available; allocation retries are bounded. Identical logical saves
create new generations, so the former byte-identical no-op behavior
is superseded. Legacy readers ignore the comment; their writes can
discard it and still do not participate in the managed protocol.
Unmarked strict files remain readable. File budgets include the
generation comment. Domain revisions remain separate.

Profile and registry recovery expose inspect/confirm objects holding
the validated domain preview and exact Config observation. Confirmation
rejects changed primary or backup bytes; successful confirmation
consumes the object. Existing immediate recovery wrappers remain
for explicitly requested noninteractive recovery. UI integration
is assigned to Phase 2. Optional damaged-file preservation and
oversized/unsafe recovery handling remain open.

Added synthetic repeated-save, restoration generation and stale
domain confirmation tests. Fixed three incompatible Error returns
in detailed reconciliation found during source inspection.
Compilation and tests remain unverified. Stronger generation identity
across nonparticipating legacy writes is not guaranteed.

#### R1.1 implementation checkpoint: preservation before recovery

Explicit profile and registry recovery confirmation can optionally
preserve the exact observed primary bytes before replacing it.
The shared Config overload creates a new sibling .recovery-<id>
file exclusively, flushes and reads it back, and synchronizes its
directory where supported. Existing preservation files are never
overwritten. Missing primaries need no copy. Failure after creation
returns the preservation path (possibly incomplete) for inspection;
the primary is not replaced until preservation succeeds. A subsequent
restore failure may leave a valid preservation copy. The backup
remains untouched. Restored serialization is round-trip validated.

Oversized recovery files now produce an explicit quarantine-required
diagnostic; inaccessible and unsafe files fail without bypass.
Actual oversized quarantine and explicit fresh creation after both
generations are unavailable remain outstanding. Preservation files
are persistent user recovery data, not cache; final management
location/retention UI follows R1.4/Phase 2. Windows ACL inheritance
and POSIX mode 0600 are used for new copies; stronger permission
handling remains open. Tests cover exact damaged bytes, absent
primary and oversized refusal; execution is unverified.

#### R1.1 implementation checkpoint: exceptional quarantine

Explicit Config quarantine inspection/confirmation handles readable
regular oversized or syntactically invalid primary/previous files.
It refuses valid strict INIs, pending intents, inaccessible entries
and unsafe links. Bounded malformed files bind exact bytes; oversized
files bind physical file identity, size and change timestamps without
reading their contents. This metadata is not a cryptographic snapshot.
Confirmation rechecks under the primary writer lock, reserves a
new private sibling quarantine directory, moves without a copy/unlink
fallback and synchronizes affected directories where supported.
The management directory must be trusted. POSIX rename depends on
exclusive directory reservation; no hostile-writer containment is
claimed. Windows uses non-replacing MoveFileEx WRITE_THROUGH.
A failed move may leave an empty reserved directory; synchronization
failure after a move reports the preserved path and consumes inspection.
Quarantine is persistent recovery data.

Fresh preparation explicitly requires both primary and previous
generation absent; ordinary recoverable save checks again before
publication. It does not fabricate domain settings or automatically
discard a valid backup. Domain-invalid but syntactically valid INIs
require a separate domain-aware exceptional workflow, still open.
Domain integration, structured quarantine outcomes, stronger physical
directory containment and platform verification remain outstanding.
Synthetic tests cover refusal, changed oversized candidates, moving
oversized and malformed files, backup recovery and fresh creation;
execution remains unverified.

#### R1.1 implementation checkpoint: domain quarantine and save outcomes

Profile and registry quarantine inspection use the existing domain
decoders in addition to strict syntax validation. A trusted validator
is retained in the inspection and rerun under the writer lock.
Valid domain generations remain ineligible. Domain-invalid but
syntactically valid files can be explicitly preserved, including
unsupported schemas; this is not a migration or deletion operation.
Registry path decoding now reports filesystem conversion failures.

Detailed profile and registry save methods propagate shared publication
outcomes and only update caller revision/snapshot on committed saves.
Existing Error wrappers remain. Preflight failures in domain methods
still have generic failure classification; recovery/quarantine detailed
outcomes and domain-aware intent reconciliation remain outstanding.
Synthetic tests cover domain-invalid quarantine, valid refusal, pending
backup publication and post-reconciliation reload. Execution remains
unverified.

#### R1.1 implementation checkpoint: physical and domain transaction checks

Version 3 intents add the physical management directory identity
(POSIX device/inode, Windows volume serial/file index) to the
canonical path and parsing-policy binding. Replacing a directory at
the same path blocks replay of its old intent. Provisional v1/v2
records remain preserved and unsupported. The directory identity
is observed, not held throughout publication; trusted management
parents and cooperating writers remain required. Filesystem identity
reuse and hostile changes are not excluded by this mechanism.

Profile and registry saves validate present primary, previous and
proposed generations through their domain decoders. Domain-specific
reconciliation wrappers validate every recorded generation before
finalizing or publishing a backup. Generic Config callers can still
request syntax-only reconciliation; integration must use domain
wrappers for RMS files. Domain validators may conservatively block
recovery after filesystem changes; they do not authorize bypassing
a required feature or unsupported schema. Regression fixtures now
use actual interrupted saves instead of constructing a versioned
intent by hand. Added physical-directory replacement and domain
rejection cases; execution remains unverified.

#### R1.1 implementation checkpoint: detailed exceptional recovery results

Shared restoration and quarantine now return ConfigRecoveryResult:
publication state, diagnostic, preservation path and independent
preservation status (none, incomplete, verified, uncertain).
Profile and registry confirmation wrappers propagate detailed restore
results; caller snapshots update only on committed restoration.
Existing Error wrappers retain the reported path. Failed preservation
blocks restoration; a verified copy can remain after a failed or
uncertain restore. A failed actual quarantine move conservatively
reports a candidate destination, not a verified copy. Quarantine
consumes its observation after a successful move even if later
synchronization fails. Restore retains its observation on error;
reinspection is required after changed primary bytes.

Synthetic tests target replacement and post-replacement sync faults
in restore and quarantine, and verify independent preservation
status. Preservation write failures are not yet individually injected.
Quarantine verified means successful move and supported synchronization,
not full-content verification of oversized files. Platform and
functional verification remain outstanding.

#### R1.1 implementation checkpoint: permissions and partial writes

Existing strict Windows destinations use ReplaceFileW without
ignore-merge or ignore-ACL flags, followed by a reopened file flush.
New strict Windows destinations use non-replacing MoveFileExW.
ReplaceFileW merges supported security information and attributes;
its write-through flag is unsupported. Full owner/SACL preservation,
filesystem-specific behavior and Windows execution remain unverified.
POSIX strict replacement retains existing uid/gid and ordinary mode
bits, failing before publication if required ownership or mode changes
cannot be applied. New files retain their inherited group. Extended
ACLs, xattrs and special mode bits are not preserved; platform
capability policy still needs review. Legacy writes remain separate.

Added per-operation fault points for partial temporary writes, mode/
security preparation, and recovery-copy creation, partial writing,
flush, readback and directory synchronization. A partial-write fault
occurs after a real prefix write and before completion. Failed
preservation prevents restoration and retains a reported incomplete
copy where one was created. New synthetic tests exercise these
paths and check original bytes remain logically unchanged.
Actual process termination, platform permissions verification,
and consolidated functional audit remain outstanding.

#### R1.1 implementation checkpoint: process interruption regression

The configuration suite now launches a synthetic child process
that exits via std::_Exit at three actual publication checkpoints,
without unwinding the writer lock: after intent, after primary and
after backup publication. The parent checks the distinct exit code,
pending intent and retained lock file, then reconciles and saves
again using the same lock. Linux/macOS use fork/waitpid and Windows
uses CreateProcessW with a named test-only worker dispatched before
suite cleanup. A bounded wait prevents indefinite test hangs.
Failure to launch or reach the checkpoint counts as a failure.

This exercises process exit, not power loss or forced termination
during a kernel write. The Windows worker runs in the synthetic case
directory; the test runner's worker dispatch does not perform suite
cleanup. POSIX fork assumes the test case is single-threaded at fork.
Tests have not been compiled or executed; platform results and
consolidated audit remain open.

#### R1.1 implementation checkpoint: metadata compatibility

Managed profile, registry and portable domain decoders now reject
nonempty required_features declarations in any section. No optional
feature is silently treated as implemented. This reserves a common
fail-closed declaration; actual capability vocabulary is R2/R3 work.
Portable profiles retain inert meta.* keys in existing schema
sections across read/write, including managed value encoding.
Arbitrary unknown portable keys are not yet retained: their potential
local identifiers and permissions need the R1.5 portability policy.
Local profile and registry ordinary keys remain retained in their
existing snapshots. Portable metadata is not interpreted or imported
as authorization. Unknown sections, metadata indexing efficiency,
and manifest integration remain open. Added portable round-trip and
required-feature refusal assertions; tests are unverified.

#### R1.1 source audit checkpoint: snapshot and metadata consistency

Source review corrected stale managed encoding/limit state when a Config
object is reused by the legacy loader, added the pending-intent check
to the missing-primary strict-load branch, and made strict atomic
serialization validate the same round-trip contract as recoverable
publication. Empty preservation readback uses a nonzero read budget.
Registry retained-record lookup and portable metadata section validation
now use indexed sets instead of repeated scans. Physical registry alias
indexing remains R1.2 work. Added regression assertions for legacy reuse
and preservation of an empty existing primary. No build or test result
is claimed. Further audit of transaction publication, permission handling,
platform paths, domain revision semantics and test execution remains open.

#### R1.1 source audit checkpoint: transaction publication boundaries

Save publication now rechecks the physical directory binding, exact
intent bytes and expected primary/previous generations before intent,
primary and backup publication and again before intent removal.
Reconciliation rechecks the recorded state before backup publication
and finalization. Unexpected changes block further publication or
finalization rather than intentionally overwriting changed generations
or removing an unrelated intent. Finalization errors remain uncertain.
These are bounded observations under the cooperating writer lock,
not atomic OS compare-and-swap or protection from hostile directory
mutation between a check and replacement. POSIX absent-destination
publication and retained directory handles require further review.

New regression cases edit primary before intent or primary publication,
previous before backup publication, and intent before finalization.
They assert the external bytes remain intact and conflicting intents
remain blocked. Compilation and execution remain unverified.

#### R1.1 source audit checkpoint: final replacement safety

New strict POSIX destinations use Linux renameat2 RENAME_NOREPLACE
or macOS renamex_np RENAME_EXCL. Unsupported primitives/filesystems
fail closed; no link/unlink emulation or overwriting fallback is
used. Windows already uses non-replacing creation. Strict atomic
writes now observe destination presence and exact bytes at entry
and immediately before replacement, after fault checkpoints.
The observation ceiling covers the largest managed intent. This
adds bounded memory and I/O overhead and does not constitute a
compare-and-swap guarantee for existing files. Unexpected actual
replacement failures retain staged files for inspection rather than
unconditionally deleting them. Such files are not automatically
replayed or removed; retention/cleanup policy remains open.
Tests inject late external edits to an existing primary and an
initially absent intent; execution remains unverified. Retained
directory handles, unsupported filesystem handling and full
platform validation remain outstanding.

#### R1.1 source audit checkpoint: directory continuity

Strict snapshots and quarantine inspections retain the physical
management directory identity and reject copied generations at a
replacement directory. Writer locks retain a canonical directory
handle during their lifetime, with POSIX openat for the lock file
and Windows no-delete-sharing on the directory. Atomic publication
rechecks directory identity immediately before replacement. Backup
restoration rechecks inspected generations after optional preservation.
These changes do not make all name operations descriptor-relative;
POSIX directory rename remains possible, and nonparticipating
concurrent changes are not fully excluded. Strict snapshots now
require an existing resolvable parent directory, consistent with
caller-prepared management roots. Added copied-directory snapshot
and recovery regression assertions. No compilation or execution
is claimed. Domain revision audit and platform verification remain
open.

#### R1.1 source audit checkpoint: domain revision continuity

New profile and registry publications use the shared configuration
generation as their domain revision. Older independent revision
fields remain readable; successful new saves and restores converge
to the unified identity. Allocation rejects both currently observed
generation identities and readable primary/previous domain revisions,
with bounded retries. The staged revision is not written back to
the caller until publication commits. Explicit legacy recovery
revision arguments must be canonical and differ from the observed
domain revisions. A malformed primary may not expose a usable
revision; historical/unreadable identities cannot be exhaustively
checked. This is not a global identity registry (R1.2).

Added regression assertions for unified revision, failure retention,
rejection of reused recovery revisions and fresh restoration.
Further resource-limit and platform audit, including test execution,
remains outstanding. No build result is claimed.

#### R1.1 source audit checkpoint: recovery resource bounds

Atomic publication now uses the caller's specific generation limit,
or the derived intent limit for journal publication, rather than
reading every destination under the maximum registry-intent ceiling.
The intent limit calculation is shared by readback and publication.
Quarantine rechecks candidate identity and bounded contents immediately
before moving, after the synthetic replacement checkpoint; POSIX
moves use the exclusive rename primitive. Oversized candidates remain
metadata-bound rather than fully read. Ambiguous atomic replacement
diagnostics include the staging basename for manual inspection;
automatic staging-file cleanup or replay is not introduced.

Added assertions for over-limit restoration refusal, late oversized
quarantine changes and explicit preservation followed by recovery.
Bounds are per file, not a process-wide memory budget; simultaneous
generation copies remain a bounded but potentially substantial cost.
Platform support, full regression review and execution remain open.

#### R1.1 source audit checkpoint: regression callback and inspection consistency

Fault callbacks are referenced rather than copied across individual
publication phases, preserving mutable callback state for a complete
save. The per-generation failure fixture now uses a mutable value
capture to exercise that contract. Backup inspection rechecks the
primary intent and directory identity after observation; strict
loading rechecks directory identity after reading or observing an
absent file. An unreadable or oversized previous generation reports
recovery required rather than ordinary save failure. Added a specific
oversized-previous regression and closed test input streams before
reconciliation. Direct local Git access failed with DNS resolution
of github.com; no checkout, compilation or test execution is claimed.
The connector remains available for source corrections. No CI
inspection was performed. Further functional and platform verification
remains open.

#### R1.1 source audit checkpoint: managed write interface isolation

Legacy save and legacy atomic save reject strict-loaded snapshots.
Strict atomic save refuses recovery observations, existing strict
snapshots, pending intents and destinations with previous generations.
Recoverable save remains the intended managed update path. The
legacy loaders/writers remain available for existing non-managed
callers; this is an API misuse guard, not protection against an
unrelated application or a caller intentionally using legacy loading.
Profile save preflight now reports recovery required when blocked by
a pending/unsafe intent instead of a generic failed save. Added
regressions for direct-write refusal and pending profile retry.
Direct Git access was retried and failed DNS resolution; repository
connector access works, but no direct source checkout/materialization
interface into the local compiler was available. Build/test and
platform verification remain outstanding; no CI inspection.

#### R1.1 source audit checkpoint: strict creation contract

Strict atomic save is now a create-only compatibility entry point
using a fresh snapshot and the same locked recoverable publication
as ordinary managed saves. It refuses an existing primary even
when the caller used legacy loading, and checks the original
directory identity for strict-loaded absent snapshots. It does
not refresh the const caller snapshot; reload is required.
Existing legacy save APIs remain available for non-managed data.
The older strict parser regression expected direct replacement of
malformed input; it now asserts refusal and exercises successful
strict creation on a separate destination. Added a legacy-loaded
strict-write bypass regression. Local Git ls-remote again failed
DNS resolution; no compilation or execution is claimed. No CI
inspection was performed.

#### R1.1 source audit checkpoint: domain recovery validation

Restore now accepts a trusted domain validator and checks the unchanged
backup under the writer lock, the serialized candidate with its fresh
revision, and both again after optional preservation. Dedicated profile
and registry recovery supply their own decoders. Registry recovery
publishes the last validated record set rather than the inspection's
potentially outdated filesystem-dependent observation. Domain refusal
before publication leaves the primary unchanged and retains any verified
preservation copy. Domain state may still change after the last check;
this is not a filesystem isolation guarantee. Added synthetic candidate
and late domain refusal regressions. Compilation and execution remain
unverified; no CI inspection or R1.2 work was performed.

#### R1.1 source audit checkpoint: malformed transaction generations

Reconciliation rejects a proposed generation without a fresh
configuration generation marker, or one reusing either recorded
generation marker. Earlier unmarked primary/backup generations
remain readable. Added malformed intent regressions derived from
an actual interrupted save: repeated proposed identity, invalid
identity syntax, trailing bytes and truncation. Each case asserts
exact retention of all observed files and successful reconciliation
only after the original intent is reinstated. This checks structural
consistency, not authentication against malicious journal editing.

Updated C1, C4, C5 and F3 traceability to reflect implemented
corrections without claiming execution. Platform permission
guarantees, compilation and test evidence remain unresolved.
No CI inspection was performed.

#### R1.1 source audit checkpoint: permission preservation

POSIX staging retains mkstemp's private mode during content writes.
Ownership and ordinary permission bits are applied and checked on the
complete staged file before synchronization. Existing destinations
with special mode bits are refused rather than silently losing them.
Immediately before replacement the destination's physical file identity,
owner, group, link count and mode must still match the original
observation. This narrows, but does not eliminate, nonparticipating
filesystem races. Windows creation error handling captures GetLastError
once. Windows new-file ACL inheritance, POSIX extended ACLs/xattrs,
and privacy of the management directory remain unresolved policy/
platform verification items; no full security descriptor preservation
is claimed. Added POSIX private creation, mode/ownership preservation
and late chmod refusal regression assertions. Windows does not execute
these POSIX-specific assertions. No compilation, execution or CI
inspection was performed.

#### R1.1 consolidated acceptance review

Source baseline: 079ec7d7fc2298ee534cb27e3c99397605d48b60.
This review records evidence and remaining deficiencies; it is not
an acceptance of R1.1 or a substitute for build and test results.

| Work package | Source evidence (commit prefixes) | Outstanding acceptance evidence |
|---|---|---|
| 1. Bounded INI limits | 48f402cc, 699138c | Boundary execution; manifest integration R2 |
| 2. Lossless metadata | e4e152ff, cb2d5c11, 7f9d55f | Round trips; unknown portable keys R1.5; path conversion R1.2 |
| 3. Writer lock | dee4b696, bfd958d7, 65737c9 | Platform lock behavior; alias and replacement cases |
| 4. Recoverable publication | 2bbd6568, 6674dc8b, 7a1d270d, a47e1ba, ad00695, 4979f83 | Separate backup staging before commit; conflict and interruption execution |
| 5. Permissions and synchronization | 6674dc8b, bb898809, 079ec7d | Windows ACL policy; POSIX ACL/xattr policy; platform sync results |
| 6. Revisions and recovery | 5162f2b6, 5725530a, 14157543, c3a8fcc, 911b927 | Execute stale, preservation, quarantine and domain validation cases |
| 7. Failure injection | 194d5884, 7a1d270d, bfd958d7, a113393, 4979f83 | Execute checkpoint and subprocess matrices on supported platforms |

**Open functional requirements within R1.1**

- C2: the durable journal contains validated proposed and former
  generations, but the separate backup destination is not staged
  and flushed until after primary publication. This is not yet the
  literal two-generation preparation contract. Review and implement
  preparation of both publication candidates before the commit point,
  with explicit ownership and retry behavior; do not claim C2 closed.
- C7: ordinary POSIX mode/owner/group preservation is implemented.
  Extended ACL/xattr behavior and Windows inherited security on new
  journal/recovery/staging files remain unresolved. Establish a
  conservative supported policy or explicit refusal, then verify.
- C3/C7: retained directory handles and boundary identity checks
  narrow races, but not all operations are descriptor-relative.
  The cooperating-writer contract is not a hostile filesystem
  containment guarantee. Review residual lock-entry replacement and
  path races; R1.4/R5 own protected-root/runtime containment.
- C5/C6: oversized quarantine uses physical/change metadata rather
  than an exact content digest. Unsupported filesystems fail closed.
  Ambiguous staging files are retained, not automatically replayed
  or deleted; ownership-aware inspection/retention remains open.
- B3/B4: portable annotation preservation is limited to supported
  meta.* keys. Registry record/schema evolution and lossless path
  semantics require R1.2; complete portable metadata policy R1.5.
- C8: single-file intent exists; multi-file migration operation
  tracking belongs to R1.3, not this batch.

**Verification gate**

Run from a source checkout pinned to the corrected commit. Record
the commit, platform, compiler, filesystem, commands, exit status,
and test output. At minimum use the repository's prescribed CMake
build and CTest workflow; exercise common.unit.content_profile,
common.unit.content_identity and common.unit.content_transfer,
then all shared regression tests. Verify Windows, Linux and macOS.
Capability skips must be recorded as unverified, not as passes.
Test full generation failure matrix, process exits, recovery and
quarantine, malformed/framing conflicts, permissions and exact
retention. Process exit tests do not simulate power loss.
Mechanical code/doc compliance remains R7 per owner direction.

No build/test result is available at this checkpoint. Previous local
Git retrieval attempts failed DNS; the repository connector supports
source inspection and commits but has not furnished a complete local
checkout. No CI inspection is authorized in this pass. The next
implementation priority is C2 two-generation preparation, not R1.2.
R1.1 exit remains blocked by open functional requirements and
verification; R1 acceptance remains a separate explicit owner gate.

#### R1.1 C2 correction: separate preparation and publication

The atomic writer now separates checked staging from publication.
Recoverable saves prepare the intent, primary and previous-generation
candidates, flush and read back each, synchronize the management
directory, then publish the intent before either generation changes.
Primary publication remains the commit point. The backup candidate
is checked again before that point. Preparation failures leave both
committed generations and the intent untouched. The failure matrix
now distinguishes preparation checkpoints from publication checkpoints.

In-process cleanup is restricted to staging files whose observed
identity still matches. Ambiguous publication preserves surviving
staging files; process termination before or after intent publication
can also leave orphan stages. The journal remains the recovery source;
reconciliation does not trust or replay orphan staging names. Durable
ownership-aware orphan inspection and cleanup remain open, as do
Windows security merge at publication, extended ACL policy and
platform verification. No compilation or test execution is claimed.

#### R1.1 C2 staging ownership audit

Prepared files now record physical identity from the exclusive creation
handle before any write or fault callback. Cleanup on preparation
failure uses that identity and the observed directory, rather than
unconditionally unlinking the temporary pathname. Sealed stages also
require matching change metadata; substituted or changed stages are
retained. All staged candidates are checked before publishing the
intent. Cleanup is best-effort and does not throw during destruction.
Added regressions for failure during the third preparation and
replacement of a staging pathname during readback: committed bytes
and unrelated substituted files must survive. Path-based identity
checks are not atomic unlink/rename guards. Persistent orphan ownership
and post-exit inspection remain open. No compilation or test execution
is claimed.

#### R1.1 staging evidence checkpoint

Sealed strict preparation now writes an exclusive bounded sibling
receipt containing directory identity, physical stage identity,
observed change metadata and size. The receipt is flushed and read
back before the stage is eligible for publication. In-process
cleanup removes matching receipts after confirmed stage removal or
publication; incomplete or changed evidence is retained. A bounded
read-only inspection API reports matching, changed, unverified
and receipt-only entries. It does not replay, adopt or delete
abandoned files. Inspection covers the directory, not exclusive
ownership by a particular profile, and a receipt is not authenticated.
The cooperating writer lock does not exclude a different destination's
writer in the same directory. Stages interrupted before receipt
completion remain unverified. Persistent cleanup confirmation,
target binding and process-exit regression coverage remain open.
No compilation or test execution is claimed.

#### R1.1 staging receipt destination binding

Version 2 receipts bind the stage to its exact destination filename,
encoded losslessly as hexadecimal, as well as directory and stage
identity. Inspection considers only receipts matching the requested
primary, previous generation or intent to be matching evidence.
Older version 1 receipts and other destinations remain conservative
unverified/changed evidence; no automatic conversion or deletion.
Receipt physical identity is now captured from its exclusive creation
handle and rechecked around readback, rather than adopted from a
later pathname lookup. Added changed-stage inspection assertions.
This is still a read-only directory-wide inspection, not proof that
all entries are inactive; two-stage cleanup and process-exit coverage
remain open. No compilation or test execution is claimed.

#### R1.1 explicit orphan preservation checkpoint

A two-stage inspection and confirmation API captures bounded exact
stage bytes, receipt contents, change identities and directory identity.
Confirmation takes the primary writer lock, refuses pending intents,
rechecks the inspection before and after reserving a recovery directory,
and moves only the matching stage without replacement. The original
receipt is retained as evidence; neither committed generation changes.
No automatic deletion, adoption or replay is introduced. The process
worker can now exit after the first sealed preparation; the new
regression checks cross-destination refusal, pending intent refusal,
explicit preservation and consumed confirmation. Windows and POSIX
execution remain unverified. Path checks are not an atomic compare-
and-move primitive and the caller must control the management root.
Receipt-only cleanup and changed-evidence preservation policy remain
open. This pass chooses non-destructive relocation over deletion.

#### R1.1 orphan preservation verification checkpoint

Confirmation now observes the reserved recovery directory's physical
identity and rechecks it before moving a stage. After relocation and
synchronization, the destination must still be in that directory,
match the source physical file identity and contain the exact
inspected bytes before verified preservation is reported. Failure
after relocation reports uncertainty, not successful preservation.
Added stale receipt substitution and POSIX late recovery-directory
substitution assertions. Windows directory substitution is not
exercised by this POSIX-specific fixture. Changed-stage and
post-move failure coverage still need completion. Identity checks
remain path-based, not atomic compare-and-move guarantees.
No compilation or execution is claimed.

#### R1.1 orphan preservation failure regression checkpoint

Added independent late changed-stage, failed-sync and changed-destination
fixtures. They check retained bytes, receipt retention, refusal to reuse
confirmation and unchanged primary and backup generations. A failed sync
or changed destination after relocation must be reported as uncertain,
not verified. No automatic replay or deletion is introduced.
Compilation and execution remain unverified.

#### R1.1 orphan preservation process interruption checkpoint

The existing subprocess worker now exits without unwinding immediately
before relocation or after relocation before directory synchronization.
The regression checks abandoned reservation retry, stale confirmation
refusal, exact retained bytes, receipt retention, unchanged generations,
writer lock release and unrelated file retention. A process exit is not
a power-loss durability test. Receipt-only evidence remains non-destructive
and no automatic replay or deletion is introduced. Compilation and
execution remain unverified.

#### R1.1 receipt-only evidence regression checkpoint

Receipt-only classification describes absence of a sibling stage, not
ownership, validity or permission to act. Added repeated inspection of a
retained sealed receipt and an unrelated receipt-shaped file, refusal of
receipt-only and relocated-stage confirmation, exact receipt byte
retention and unchanged committed generations. Existing preservation
policy remains unchanged. Recovery-directory inventory and any separate
receipt disposition policy remain open. Compilation and execution
remain unverified.

#### R1.1 consolidated recovery and lock correction checkpoint

The uploaded source archive is pinned to 55d28cb. A bounded inventory
lists direct entries of exact primary-name quarantine directories with
32-digit hexadecimal suffixes. Unsafe candidates are reported without
traversal. The inventory is non-recursive, reads no file contents and
returns no partial result on an enumeration error. It is evidence only,
not authorization to replay, adopt or delete any file. Repeated
inspection, entry-limit refusal, unrelated names and POSIX symlinks
are covered by synthetic tests.

C3: recheck the writer-lock pathname against the held handle or
retained-directory descriptor before and after publication and before
intent finalization. Recheck the complete transaction state and staged
generations after late publication callbacks; a backup restoration
also rechecks its original observed backup and primary at publication.
Tests cover lock-file replacement at each of the three publication
boundaries and late edits to another transaction generation. A
cooperating-writer contract remains required; these are not atomic
compare-and-replace primitives against hostile filesystem activity.

C5/C6: both quarantine paths observe the reserved directory directly,
without canonicalizing a potentially substituted final component.
Exceptional quarantine checks the relocated object and size, and
exact contents for bounded observations, before reporting verified
preservation. Oversized observations remain based on physical and
change metadata, not an exact digest. No automatic evidence removal
or replay is introduced.

C7: on Linux, managed replacement refuses observable extended
attributes (including extended POSIX ACLs) or an unsuccessful attribute
query. New managed staging, receipts and recovery copies also refuse
observable inherited extended metadata. The supported replacement
policy remains ordinary mode/owner/group; do not silently strip unknown
metadata or assume an unsupported filesystem is safe. Linux user
attribute retention and late mutation are exercised. The policy is
conservative: labelled files or filesystems that cannot report metadata
may refuse writes. Windows ACL inheritance and macOS ACL/xattr policy
are still open, and platform-specific tests are required. The trusted
management-directory precondition remains in effect.

Local verification used the existing common-library CMake target and
registered test runner in a separate harness, GCC 14.2, C++20, Linux
on overlayfs. It exposed a missing closing parenthesis in mod discovery
and a managed-INI fixture that did not allow for its encoding and
revision headers. Corrected both without changing production byte
limits. All seven content/mod suites (55 cases, including 42 in
content_profile) passed; the Linux user-xattr fixture did not skip.
The full CMake configure with RELUVA_USE_SYSTEM_SDL=ON is blocked by
missing SDL3, and GitHub DNS is unavailable in the local container.
Full shared/engine suites, Windows/macOS, style-tool and power-loss
verification are not established by this harness.

#### R1.1 platform security and recovery boundary checkpoint

New Windows staging, receipts, lock creation, recovery copies and
quarantine directories use explicit protected DACLs. Existing destination
DACLs are observed before replacement and checked afterward. Intent
cleanup refuses a DACL that no longer matches the private creation
policy. Windows owner, SACL and other security attributes are not yet
verified. On macOS, extended ACLs, xattrs and nonzero filesystem flags
are conservatively refused for managed replacement and cleanup. Native
Windows/macOS compilation and execution remain outstanding.

Quarantine and orphan relocation now recheck reserved-directory security
before moving and after synchronization; a post-move failure reports
uncertainty and retains evidence. Preservation copies are read back again
after directory synchronization and checked for unsupported metadata.
A regression mutates reserved directory permissions before and after
quarantine and mutates a preservation copy during its directory-sync
callback. The source remains intact on a pre-move failure, and the
relocated evidence remains intact on a post-move failure.

The standard Linux build, using the supplied SDL3 3.4.14 (headless)
and ImGui 1.92.9b sources, rebuilt successfully with GCC 14.2.
`ctest --test-dir /mnt/data/r11-full-build -R unit --output-on-failure -j 4`
passed all 121 registered unit suites, including the new regression.
This is not native desktop, Windows/macOS or power-loss verification.
No automatic evidence removal or replay is introduced. Path-based
checks still require a trusted management directory.

#### R1.1 access security observation checkpoint

Windows replacement observations now include owner and primary group
SIDs in addition to ordered DACL entries and protection. Any difference
after replacement reports uncertainty; this does not establish that
ReplaceFileW preserves owner or group on every filesystem. SACL and
privileged security information remain outside the verified policy.
The extended attribute regression now also uses the native macOS
xattr signatures. Native execution is still required. Earlier CI
2216 passed Linux and all individual engine builds but failed Windows
tests and style; job log access was unavailable through the connector.

#### R1.1 native access security regression checkpoint

Added a Windows regression that observes owner, group and discretionary
access security through native APIs after first creation and replacement.
It checks protected DACLs on both generations and confirms their logical
contents. Corrected grouped private member declarations and updated
access-security diagnostics to reflect the owner/group checks. This
fixture has not yet been compiled or executed on Windows. It does not
establish custom DACL, SACL or privileged metadata preservation.

#### R1.1 custom Windows access security regression checkpoint

Extended the Windows fixture to add an explicit Administrators read ACE
while retaining existing access. Verify replacement retains the custom
access descriptor and that a late DACL mutation prevents publication
without discarding the changed security. Native Windows execution is
pending; these expectations are not yet demonstrated. Privileged SACL
inspection remains an explicit limitation, not a claim of preservation.

#### R1 acceptance gate

R1 is closed by explicit owner decision F8 on 2026-12-05.
Earlier implementation checkpoints are historical; the development
ledger (content-identity-progress.md) records the reconciliation,
corrections, owner dispositions and verification evidence.

- All 48 design decisions recorded and accepted.
- Agreed corrections implemented and targeted reviews recorded.
- All 48 decisions reconciled against selected evidence, not exhaustive
  assertion coverage.
- Full-branch mechanical and functional verification passed on
  1980c8f6211998223403097773b88e94ca4d12b4 in
  [CI 47606523728](https://github.com/Eldricos/Reluva3D/actions/runs/47606523728).
  All 21 required jobs passed; Linux and Windows each reported zero
  failures out of 262 CTest entries.
- macOS explicitly deferred by owner; privileged Windows SACL
  preservation remains unverified.
- Commit-history compliance retained for R7.
- All seven residual owner dispositions accepted; F8 closure approved.

Accepted boundaries remain: bounded interruption durability, not
universal power-loss durability; verified security metadata scope;
trusted directories and cooperating writers with caller coordination;
complete supplied protected inventory, with discovery and operation
containment assigned to R2/R5; shared lifecycle eligibility and evidence,
with engine authority and runtime enforcement assigned to later work;
selected decision traceability rather than exhaustive coverage.
Post-case cleanup remains best effort with warnings; the earlier
Windows process exception cause is not established.

#### R2 preparation and execution plan

R2 and R3 are complete and accepted. R4 is active following owner authorization.
The accepted R1 source baseline remains 1980c8f. Use the existing
mod_catalog, LocalModRegistry, bounded content reader and protected
inventory contracts rather than creating parallel identity systems.

| Batch | Scope | Exit evidence |
| --- | --- | --- |
| R2.1 | Inventory and bounded discovery/manifest review | Existing behavior and gaps recorded; synthetic boundary tests |
| R2.2 | Registry-backed discovery and per-record diagnostics | Stable IDs, missing/unsafe rows, duplicate package copies |
| R2.3 | Metadata and classification evidence | Explicit refresh, native hints, required feature refusal |
| R2.4 | Protected source inventory integration | Complete registered roots, including unavailable records |
| R2.5 | Consolidated review and verification | Decision traceability, full-branch CI, owner acceptance |

R2.4 implementation evidence is consolidated in the [development ledger](content-identity-progress.md).
Registry-aware preparation includes all registered copies, including
missing and unrelated-game copies, alongside caller-supplied protected
roots. Windows and Linux regression evidence and formatted head
verification are available; R2.5 owner acceptance has been granted. Runtime
containment and engine consumer adoption are not established here.

At the R2 starting baseline, the provisional discoverMods API scanned immediate folders,
used manifest or folder-derived IDs, rejected duplicate IDs and failed
the entire scan on malformed folders. Its recursive enumeration lacked
explicit entry/depth budgets. The manifest reader was bounded to 64 KiB
and rejected duplicate keys and unsupported schema, but did not yet
interpret required features. LocalModRegistry already supports stable
copy IDs, explicit game associations and expected-record metadata
reconciliation. R2 must distinguish package IDs from local IDs and
observations from persisted metadata. Do not silently reinterpret
legacy catalog IDs or enable content during discovery.

Preserve fail-closed behavior and unchanged outputs on operation
failure. Review compatibility-sensitive decisions before changing
public contracts. Keep effective release, dependency resolution and
eligibility in R3, authorized resource access in R4, operation
containment in R5, fingerprints and capability authorization in R6,
compliance in R7 and final Phase 1 acceptance in R8. Phase 2 remains
gated. Work in coherent large batches, record actual checks and avoid
repeated status-only rounds.

#### R2.5 owner acceptance review

Verified source baseline: 8671d12, CI 47711410318. All 21 executed
jobs passed, including Windows and Linux build/tests, code style,
documentation, engine list, template and all 15 standalone engines.
macOS and Commits were skipped under the existing R1 dispositions.
The owner accepted all eight recommendations on 2026-12-06.
Closure CI 47714681573 passed on 40ff1e8; R3 execution is authorized.

| Decision | Accepted disposition |
| --- | --- |
| R2-A | Accept registered inventory as descriptive, with stable local copy IDs, explicit game associations, duplicate package retention and per-entry diagnostics. R3 must resolve ambiguous packages explicitly. |
| R2-B | Accept schema 1 defaults and bounded UTF-8 parser. Unknown ordinary fields are ignored without rewriting sources; nonempty required_features fails closed until supported vocabulary is defined. |
| R2-C | Accept native classifier hints as descriptive only; no executable permission, official identity or activation follows. Engine adapters and composite requirements remain later work. |
| R2-D | Accept portable names and UTF-8 spelling with current normalized case collision checks. Full Unicode normalization and filesystem alias equivalence are not established; require engine-specific matching and refusal of ambiguous names before runtime adoption. |
| R2-E | Accept root reluva.mod.ini reservation and loose archive exclusion. Nested ordinary metadata is retained; complete management namespace and all-engine exclusion remain R4/R6 gates. |
| R2-F | Accept all-record protected inventory and registry-aware preparation. Caller supplies base, official and external roots and coordinates mutation; operation-time containment remains R5. |
| R2-G | Accept bounded observation and explicit refresh, not immutable fingerprints or atomic cross-file authorization. Legacy strict catalog API remains distinct; no automatic migration or selection. |
| R2-H | Carry forward macOS and commit-history deferrals; accept the verified shared implementation baseline and close R2 only after explicit owner approval. |

No engine launch or launcher adoption is claimed. R3 must consume
fresh usable observations, retain explicit local-copy choices, reject
unresolved or changed selections and preserve the prior valid plan
on failure. R4/R6 must enforce resource metadata exclusion; R5 must
enforce operation-level containment. These are dependencies, not
completed R2 runtime guarantees.

#### R2 closure and R3 handoff

Owner decision on 2026-12-06: accept recommendations R2-A through
R2-H without additional conditions. All eight dispositions above are
accepted, including their residual limitations. The verified runtime
baseline is 8671d12 (CI 47711410318); the acceptance preparation
checkpoint fc96329 had CI 47714270543 queued at closure recording.
R2 owner acceptance and formal closure are complete. CI 47714681573
passed on 40ff1e8, and preparation CI 47714270543 also passed.
Phase 2 remains gated.

R3 preparation must inventory existing launch-plan and dependency
contracts, distinguish package and local-copy identities, and review
trusted release, compatibility, ordering and authorization decisions
before changing public behavior. Carry forward all R2-A through R2-H
conditions; do not expand native execution authority or resource access.

#### R3 preparation and execution plan

R3 was implemented on the accepted R2 baseline 40ff1e8. Original requirements
C1-C6 and D1-D4/D6 govern this stage, not the similarly numbered R1
review decisions.

| Batch | Scope | Exit evidence |
| --- | --- | --- |
| R3.1 | Inventory and explicit local-copy selection | Selected usable registered rows, ambiguity and stale evidence refusal |
| R3.2 | Package constraints and ordering | Dependency diagnostics, version policy, stable suggested order, no automatic enablement |
| R3.3 | Trusted official release graph | Branching/cumulative paths, verified reconstructable configurations |
| R3.4 | Compatibility and scoped overrides | Structured diagnostics and exact warning confirmation |
| R3.5 | Frozen authorization and native eligibility | Independent alternatives, transactional selection, disabled exclusion |
| R3.6 | Consolidated verification and owner review | Requirement traceability, CI and accepted residual boundaries |

Existing ContentProfile stores ordered local IDs; ModInfo dependency
references are package IDs. The legacy resolveContent/validateMods
contracts use one ID namespace. Do not feed registered observations
directly into those contracts. The first bridge selects exact local
copies from fresh observations without translating dependencies or
granting authorization. Multiple selected copies of one declared
package are conservatively refused pending package policy review.
Manifestless copies retain distinct local identities.

Existing OfficialContent represents source/result releases and explicit
layer dependencies, not a complete verified release graph.
Portable profile proposals already require explicit mapping, including
unique matches. ContentLaunchPlan freezes selected metadata but lacks
independent eligibility diagnostics and installation integrity binding.
Preserve these existing interfaces until replacement contracts are
tested. No engine or launcher integration is authorized by R3.1.

#### R3 consolidated verification and owner review preparation

The common-layer implementation checkpoint is a7229e9. A clean Linux
GCC C++20 rebuild of all common sources and seven RMS suites passed.
The added registered mount authorization case verifies the consumer
boundary: only authorized mounted overlays are exposed, inactive and
disabled native data are excluded, and a loose mount refuses native
execution without replacing the previous stack. The resulting focused
suite passes 86 cases.

| Requirement | Common-layer evidence | Remaining runtime boundary |
| --- | --- | --- |
| C1 | Registered package order and resolution failures: dependency cycles, hard/soft conflicts, optional ordering and explicit proposed order | Phase 2 confirmation UI |
| C2 | Version matching, registered package order: comparable versions, unknown labels, exact copy selection and explicit warning consent | Phase 2 warning presentation |
| C3 | Official release graph: incremental, cumulative and branching paths, trusted metadata | Phase 4 verified engine graphs |
| C4 | Official release graph: reconstructable choices, ordered layers, stale installation refusal | Engine/importer supplies verified evidence |
| C5 | Structured compatibility and registered package order: typed dimensions, hard refusal, session-scoped exact consent | Phase 2 review and adapter scope issuance |
| C6 | Checked profile activation, registered package order and registered mount authorization: failed resolution preserves prior snapshot | Phase 2 pending/saved/active UI; engine lifecycle rollback |
| D1 | Registered mount authorization: inactive and disabled resources excluded from loose stack | R4/R6 all-engine discovery and resource enforcement |
| D2 | Registered package order and official/native selection: enabled inventory distinct from eligible and mounted groups | Engine-specific simultaneous native limits |
| D3 | Registered package order: independent candidate failure, hard conflict, explicit consent and budget refusal | Engine-specific verification |
| D4 | Official/native selection and registered mount authorization: frozen selection, transactional mount refusal | Engine restart and safe launcher fallback; remember UI |
| D6 | Registered package order: missing acceptance, swapped review, stale scope and legacy catalog refusal | Phase 2/4 route every engine activation through authorized adapter |

No existing engine or launcher calls the new registered resolvers.
The loose mount consumes only the mounted group and refuses native
execution; it is not a native execution adapter. R2-A through R2-H
remain applicable. R4 resource handling, R5 operation containment
and R6 byte-level integrity are not claimed by R3.

Owner accepted R3-A through R3-F on 2026-12-08:

- [x] R3-A: Accept exact registered copy selection and stable order proposals;
  no automatic enabling or reordering.
- [x] R3-B: Accept trusted graph reconstruction and adapter evidence contract.
- [x] R3-C: Accept provisional warning/hard-failure policy and session-scoped
  consent; no persisted or cross-profile override.
- [x] R3-D: Accept independently authorized frozen candidates and transactional
  common-layer rollback, subject to engine adapter integration.
- [x] R3-E: Retain the R2 residual boundaries and existing macOS/commit-history
  dispositions; require current normal CI evidence before R3 closure.
- [x] R3-F: Keep Phase 2 gated until all Phase 1 prerequisites are accepted.

R3.6.1 verification is complete on 7ce96c881ff613a7de3a095456c0886b44c85dec:
[CI 47994004763](https://github.com/Eldricos/Reluva3D/actions/runs/47994004763)
passed all 21 executed jobs, including Windows, Linux, all 15 standalone
engines, documentation, engine list, template and code style. macOS
and commit checks were skipped under the existing owner dispositions.
The focused common-layer suite passed 86 cases. R3.6.2 owner acceptance
is recorded above; R3 is closed. No Phase 2 authorization is recorded.

#### R4 preparation and execution plan

R4 is authorized on the verified R3 baseline 7ce96c8. The original
D5, E1-E6 and G6 requirements govern this package.

| Batch | Scope | Exit evidence |
| --- | --- | --- |
| R4.1 | Resource contract audit and metadata isolation | Shared stack rejects exposure of reserved root metadata across archive implementations |
| R4.2 | Directory whiteouts and explicit replacement | Boundary-safe subtree removal, restoration, collision rejection and consistent provenance |
| R4.3 | Unified visible namespace | Lookup, enumeration and attributes agree; stable ordered source evidence |
| R4.4 | Archive-member addressing | Container-scoped normalized identities and authorized member resolution, preserving adapter ordering |
| R4.5 | Overlap and conflict reporting | Winning source, deletions, byte equality and disabled composite exclusion |
| R4.6 | Consolidated verification | Synthetic regression matrix, normal CI and explicit owner acceptance |

Starting audit: Archive exposes list, has, read and describe; SearchSet orders
archives by priority without RMS deletion policy. ContentStack snapshots
normalized names, handles exact-file whiteouts and last-layer wins,
rejects file/directory collisions and does not fall back on failed
reads. It lacks directory whiteouts, directory attributes, container
member addressing and byte-equivalence reporting. The loose mount
consumes only selected R3 layers and refuses native execution; no engine
adopts the new stack. Keep SearchSet and ordinary archive behavior
unchanged for disabled RMS. Extend the shared stack rather than duplicating
archive readers; preserve transactional publication.

R4.1 first checkpoint: exclude the recognized root reluva.mod.ini from
generic stack indexing and whiteout evidence, not only loose-directory
archives. Nested ordinary files with the same name remain visible.
Full management namespace, native adapters, source mutation containment,
verified transformations and cache publication remain later work.
The focused GCC C++20 harness passed 87 cases, including the new generic
archive metadata fixture. Full normal CI is pending.

R4.2 checkpoint: a deletion name ending in a slash (or backslash)
is an explicit subtree whiteout, matched at a normalized component
boundary. It hides lower descendants but not a file at the exact
directory spelling; that requires an exact-file whiteout. Same-layer
resources can replace a removed subtree or restore selected descendants.
An exact-file whiteout and same-layer file remain ambiguous and are
refused. Higher layers may restore hidden files. Lookup, enumeration
and conflict evidence use the same whiteout rule; a same-layer
restoration records the deletion before its replacement. Invalid and
duplicate normalized whiteouts fail without publishing a partial stack.
Official catalog validation accepts the same syntax and the existing
cache identity includes the whiteout spelling. No source mutation,
manifest syntax for community whiteouts, or virtual rename API is
introduced here. The focused suite passes 88 cases, including an
official loose-mount subtree deletion and restoration by vanilla.

R4.3 checkpoint: ContentStack maintains one normalized visible-file
index, selecting the winning layer by stable index. Publication follows
collision validation, so a failed addition preserves the previous view.
Read, source, flat list, attributes and immediate directory enumeration
consume that same index. Directories are implicit from visible
descendants, have no single supplying layer, and disappear when their
last visible descendant is hidden. Empty path denotes the virtual
root; invalid paths and file-as-directory requests fail without
changing output. New attributes expose normalized path, entry kind
and winning file-layer ID, without opening resources. They are
namespace attributes, not physical sizes, timestamps, access
permissions or integrity evidence. Those require archive-specific
metadata or R5/R6 policy. The flat list retains original winning
spelling for existing callers. Explicit empty directory records are
not supported by Archive. No engine is switched to the new API.

Focused GCC C++20 regressions pass 89 cases, including root and
nested enumeration, case matching, subtree deletion and restoration,
file/directory replacement, failed publication, and disabled registered
content exclusion through both attributes and enumeration. Full CI
remains pending.

R4.4 checkpoint: ContentContainers exposes independent member stacks
keyed by normalized logical container path, not host file path.
Mount contributions name base, official:<id> or mod:<id>; membership
and precedence derive from the resolved plan's mounted group, not
the enabled inventory or input row ordering. Duplicate contributions
to one container from one origin, invalid container names, unauthorized
origins and invalid member stacks refuse the entire publication.
Member lookup, whiteouts, replacement, attributes and enumeration use
ContentStack, preserving independent container identities.
The adapter must supply readers from the correct authorized physical
sources, map logical container identities and preserve native archive
ordering within each origin. A row label is not source verification;
omitted rows are not proof of a complete inventory. The common view
does not open containers, flatten native search paths or grant code
execution. Format-specific readers, archive writers, generated output
integrity and runtime adoption remain later work. Existing Archive
implementations and disabled-RMS behavior are unchanged.

Focused GCC C++20 tests pass 90 cases. Synthetic reader fixtures prove
container independence, plan ordering, whiteouts, invalid-name and
duplicate refusal, disabled and inactive native origin exclusion,
active native membership and transactional replacement. Full normal
CI and real-format adapter verification remain pending.

R4.5 checkpoint: query a normalized file's complete ordered history
through ContentStack, including exact and subtree whiteouts, layer
kind, and winning file identity. Container-scoped diagnostics reuse
the same API on the selected member stack. Histories include applicable
whiteouts even when no file has yet been supplied; the existing
conflicts summary remains a list of known overlaps. Byte comparison
is explicit opt-in and compares each file with its preceding file
contribution, including across intervening whiteouts. Identical,
different, first, not compared and unavailable are distinct results.
Read failures retain their diagnostic and never alter the winner
or fall back. The comparison uses existing whole-resource reader
contracts and is observational rather than verified integrity;
engine budgets and streaming remain R5, fingerprints R6.
Metadata-only queries perform no reads.

Focused GCC C++20 regression testing passes 91 cases, including
restoration, unreadable winning files, comparison after failed
reads, hidden resources, disabled registered origins and independent
container histories.

#### R4.6 consolidated verification and acceptance

The clean GCC C++20 focused build passes 92 cases across seven suites.
The added composite fixture uses actual synthetic ZIP/PK3 bytes through
the existing ZIP reader alongside loose content. It verifies enabled
overrides, disabled archive and loose-resource exclusion, independent
base fallback, hidden metadata, rejected unauthorized archive origins,
and unchanged source bytes. No game assets or engine-specific changes
are required for this test.

| Requirement | Shared-layer verification | Remaining scope |
| --- | --- | --- |
| D5 | Disabled composite loose and container contributions absent | Runtime adapters, transformations, writes and caches |
| E1 | Ordered layers, deterministic winners and restoration | Engine-native adapter ordering |
| E2 | Exact and subtree whiteouts, boundary matching and restoration | Virtual rename and mutation in R5; community manifest syntax |
| E3 | Transactional file/directory collision rejection and implicit directories | Engine-specific exceptions and physical attributes |
| E4 | Independent normalized container member stacks, authorized origins and ZIP fixture | Generated archive writers and engine adapters |
| E5 | Existing archive readers reused; ordinary SearchSet unchanged | Runtime interface adoption |
| E6 | Ordered provenance, whiteouts, winners and opt-in byte comparisons | Verified integrity, streaming and advanced conflict choices |
| G6 | Recognized root metadata excluded; nested ordinary names preserved | Full management namespace and adapter enforcement |

Owner accepted all six bounded decisions on 2026-12-08:

| ID | Accepted decision |
| --- | --- |
| R4-A | Deterministic layer priority and strict transactional namespace rules |
| R4-B | Explicit exact/subtree whiteouts and consistent normalized enumeration; implicit directories only |
| R4-C | Independent member addressing using authorized origins; adapters supply complete inventory and preserve native ordering |
| R4-D | Ordered resource histories and observational byte comparison; failures never change winners |
| R4-E | Root manifest isolation and synthetic composite exclusion at the shared layer; no claim of runtime-wide enforcement |
| R4-F | Shared-layer implementation scope and deferred work above, subject to normal CI on the final checkpoint |

The shared reader does not guarantee detection of duplicates collapsed
by an underlying format reader. Empty directories, generated archives,
virtual renames, write containment, engine-defined budgets and verified
cache identities remain outside this checkpoint. Full engine adapter
acceptance must enforce disabled-content exclusion across all access
paths, including derived artifacts.

Normal CI 3129 and 3134 passed Windows and Linux builds/tests, all
standalone engine jobs, documentation, engine list and template checks.
Both failed only the formatting check on their pre-format revisions.
RMS formatting run 14 passed the repository-wide clang-format 18
check and layout-only verification, publishing d122f94.
[CI 48129730152](https://github.com/Eldricos/Reluva3D/actions/runs/48129730152)
passed all 21 executed jobs on bf5f8d5, including code style.
macOS and commit checks remain skipped under the existing dispositions.
R4-A through R4-F are accepted and R4 is closed. Phase 2 remains
gated on completion of Phase 1.

#### R5 preparation and execution plan

R5 is authorized on the verified R4 baseline bf5f8d5. A5 and F1-F7
govern the shared writable access and resource budgets work.

| Batch | Scope | Exit evidence |
| --- | --- | --- |
| R5.1 | Read budget audit and explicit reader policy | Exact limit, zero limit, failed read preserves output and winner |
| R5.2 | Bounded streaming and random access | Checked offsets, bounded allocations and unsupported-reader refusal |
| R5.3 | Writable category and protected boundary audit | Isolated destinations and operation-time checks for links and aliases |
| R5.4 | Copy-on-write namespace and provenance | Redirected bytes tied to authorized source/configuration; stale copies excluded |
| R5.5 | Virtual create, delete, rename and mapping contracts | Transactional mutations, consistent namespace and immutable sources |
| R5.6 | Consolidated verification and acceptance | Synthetic regressions, normal CI and owner acceptance |

Starting audit: ModDirectoryArchive already enforces a per-reader
whole-resource limit through readContentFile, with no-follow handle
checks. The loose mount previously selected the provisional default
for every official/mod reader. General Archive and SearchSet expose
whole-resource reads only; caller-owned base and container readers
need their own bounded contracts. ContentWritablePaths already
separates saves, settings, redirects, caches and sessions, with
protected-root validation; management logs are separate. Preparation
alone does not authorize subsequent operations. Existing engine and
guest filesystem interfaces are not yet RMS adapters.

R5.1 checkpoint: the shared loose mount accepts an explicit engine
whole-file budget for official and mod readers. The legacy overload
retains the provisional default for compatibility. Zero permits
empty files only; the base remains governed by its supplied reader.
Refusal leaves read output unchanged and never falls back to a lower
layer. Streaming, base/container budgets and runtime write containment
remain subsequent work. No engine or launcher is changed.

R5.2 first checkpoint: Archive now offers an opt-in exact-range
read contract. Unsupported readers refuse without allocating the
whole resource. ContentStack routes ranges to the same winning layer
as whole reads and publishes only an exact successful result.
ModDirectoryArchive implements checked range reads using the existing
no-follow file-opening path, with the smaller of the mounted policy
and the caller's request budget. Offset and length are checked against
the opened file size without addition overflow; zero-length ranges
are permitted at EOF. Each request reopens and validates the file;
repeated chunks are bounded but do not promise a stable multi-read
snapshot. ZIP and other format readers still refuse ranges, and
persistent streaming handles remain subsequent work. Clean GCC C++20
focused regression testing passes 94 cases, including oversized
resources, offset overflow, EOF and linked-path refusal.

R5.2 second checkpoint: persistent single-threaded ContentReader
handles support size queries, absolute seeking and exact sequential
reads with per-operation and cumulative byte budgets. Failed reads
preserve the cursor and output; attempted data I/O consumes budget
even on failure. Loose readers pin the checked file handle and
recheck size and link count before and after reads. The same
opening path serves existing whole-file and range reads. A changed
ContentStack generation revokes previously opened readers; failed
mounts do not revoke current readers. Engine adapters must still
close retained handles on restart and coordinate concurrent access.
A pinned handle prevents path substitution but does not establish
immutable content bytes, especially on a mutable POSIX filesystem.
Archive formats without native streaming support explicitly refuse;
no universal decompression or engine integration is claimed.
Focused GCC C++20 regression testing passes 95 cases, including
budget exhaustion, failed publication preserving readers, and
successful stack changes revoking retained readers.

R5.2 third checkpoint: DirectoryArchive now opts into bounded
range and persistent reader access for absolute indexed file paths,
using the same checked handle implementation as mod readers.
Legacy whole-file directory and SearchSet behavior is unchanged.
The mount tests exercise the enabled overlay reader, its revocation
on vanilla replacement, the base reader, linked-path refusal and
independent container member views. Failed container replacement
preserves existing readers; successful replacement revokes them.
Actual synthetic ZIP/PK3 readers still refuse bounded access; their
existing whole-file CRC contract must not be weakened by partial
unverified reads. Format-specific bounded decoding is an adapter
follow-up. The common bounded-access contract is now implemented
for suitable loose readers; no engine runtime has opted in yet.
Clean GCC C++20 focused regression testing passes 96 cases.
R5.2 shared implementation is ready for normal CI; R5.3 follows.

R5.3 first checkpoint: content storage already distinguishes
persistent saves, settings and redirected writes, rebuildable cache
and per-session storage; management logs are separate. Reuse the
existing protected-root inventory and path derivation instead of
introducing another layout. The new createContentFile operation
selects an explicit prepared storage category and checks the complete
inventory, directory aliases, normalized names, reserved metadata,
existing parents and byte budget before opening a new file.
POSIX uses no-follow directory descriptors and exclusive creation;
Windows pins plain ancestor handles without delete sharing and uses
exclusive creation with private access security. Existing files,
including linked entries, are never opened for writing. Temporary
session paths cannot bypass their separate child categories.
The result distinguishes refusal, incomplete creation and successful
creation. No overwrite, rename, deletion or automatic cleanup is
introduced. Callers must exclude concurrent hierarchy mutation and
supply all protected roots; this is not a hostile-host sandbox or
crash-atomic publication protocol. Focused GCC C++20 tests pass 97
cases, including exclusive creation, protected-root overlap, linked
entries, category isolation and unchanged original sources.

R5.3 second checkpoint: the writable destination and pinned
parent checks are shared between exclusive file creation and nested
directory preparation. The directory operation requires an existing
category root, validates the full destination before mutation,
creates missing components one at a time and accepts existing plain
directories. Parent identities and the category root are rechecked
before each creation, with pinned ancestors on Windows and
descriptor-relative mkdir on POSIX. A file or link at any directory
component is refused. Failure may leave empty intermediate directories;
no recursive cleanup or file replacement occurs. Focused GCC C++20
tests pass 98 cases, including nested creation, repeated preparation,
category isolation, protected missing roots and unchanged sources.

R5.3 third checkpoint: checked replacement requires an existing
plain single-link writable file and caller-supplied expected bytes,
bounded alongside replacement bytes. It stages a private new file
beside the destination using exclusive creation, verifies stage
identity and bytes, then rechecks the destination identity and
expected bytes and the parent before rename publication. Reserved
.rms-stage- names cannot be created using public writable operations;
retained stages must be excluded from future virtual resource views.
Refusal before stage creation is distinct from a retained stage after
an interruption. No automatic cleanup, durable crash recovery or
concurrent-writer compare-and-swap guarantee is claimed. Focused GCC
C++20 testing passes 99 cases, including interruption, changed
destination bytes, linked destinations and unchanged base resources.
Normal CI 3161 on R5.3.2 passed all build/test jobs and failed only
formatting; formatting run 17 published 964adf5.

R5.3 fourth checkpoint: shared staging-name recognition rejects
reserved components case-insensitively at any depth. Checked writable
reads now use the same category, protected-root, parent and name
authorization as file creation and replacement. Windows checks the
actual spelling of existing relative components to refuse short-name
aliases. Ordinary archive readers are unchanged; R5.4 must use
explicit published entries and the checked writable read interface,
not unrestricted directory scans. Recovery remains a separate
management operation. The focused suite passes 100 cases, including
stage reads, reserved directory components, category bypass and
protected-root refusal. R5.3 shared implementation is ready for
normal CI; R5.4 follows. Runtime integration, concurrent hostile
mutation and durable crash recovery remain outside this checkpoint.

#### R5.4 copy-on-write execution plan

| Batch | Scope | Exit evidence |
| --- | --- | --- |
| R5.4.1 | Provenance records and exact session view | Normalized source and storage identities, scope and generation refusal |
| R5.4.2 | Authorized initial copy | Bounded source bytes and checked exclusive publication |
| R5.4.3 | Writable overlay resolution and enumeration | Explicit published records only, consistent read and namespace |
| R5.4.4 | Configuration changes and disabled origins | Stale copies and handles cannot resurface |
| R5.4.5 | Persistent overlay validation and verification | Session recovery boundary, regression matrix and CI |

R5.4.1 checkpoint: ContentCopyIndex captures the current winning
origin for a normalized resource name, with a separate opaque storage
identity. The index is bound to the caller's target/profile/session
scope and the exact in-memory ContentStack generation. Any successful
stack replacement or addition invalidates every record, including
base-derived records; a failed mount preserves the previous view.
Duplicate logical names and storage identities, missing sources,
invalid paths and reserved stage components are refused. No bytes
are copied and no disk reads are authorized merely by these records.
Cross-session reuse requires persistent validated configuration and
source evidence, not merely a matching origin label. Focused GCC
C++20 tests pass 101 cases, including mod-to-vanilla replacement,
scope mismatch and failed-mount preservation.

R5.4.2 checkpoint: authorized initial copy reads the current winner through
a bounded reader, derives the target/profile/session writable paths and
validates the supplied protected-root inventory. It exclusively creates an
opaque redirected file and verifies its bytes before publishing the in-memory
provenance record. A failure after creation retains the unpublished file for
management recovery; metadata-only records do not confer publication.
A changed generation or scope cannot authorize a stale copy. The caller
must serialize filesystem mutations; unsupported source readers refuse
without fallback. Merged resource resolution, engine integration and durable
cross-session binding remain later work.

R5.4.3 checkpoint: the explicit merged view resolves logical attributes
and directory children against the authorized stack, marking only published
copies as redirected while retaining the original layer identity. Metadata-only
records leave the original winner unchanged. Unregistered physical objects
and reserved stages never enter enumeration. Bounded reads rederive and check
the published storage binding; missing or inaccessible copies fail without
falling back to immutable source bytes. A stale view refuses rather than
silently switching configurations. This is a shared bounded whole-resource
interface, not an engine adapter or persistent overlay reader.

R5.4.4 checkpoint: merged persistent readers own checked file handles
and enforce the caller's per-read and total byte budgets. Both the mounted
stack generation and the index publication generation authorize every
operation. Successful publication conservatively revokes all old overlay
readers; a successful remount, session reset, explicit revocation or index
destruction also revokes them. A failed mount preserves the current view.
Configuration transitions require a fresh index; retained bytes never
automatically reappear, even if the previous origin wins again. Profile
switches and temporary vanilla use distinct session scopes. The caller
must serialize transitions and supply the resolved configuration; durable
recovery and engine lifecycle integration are not yet implemented.

R5.4.5 checkpoint: explicit checkpoint creation exclusively publishes a
bounded, versioned local receipt with exact ordered layer identities, kinds,
deletions, normalized names and source bytes, plus each published copy's
original and redirected bytes. Capture refuses changed original bytes,
unsupported readers and insufficient evidence budgets. Recovery requires
a trusted checkpoint ID, matching target/profile/compatibility and freshly
resolved stack, complete receipt and identical source and redirected bytes.
Only a completely verified receipt replaces the index and revokes old
handles; failed recovery changes no live authorization. No physical
directory scan or automatic old-copy reuse occurs. The receipt contains
local resource bytes and can be large; the explicit budget bounds its
size. This is exact local evidence, not authenticity protection against
a hostile writer or a general crash transaction. Vanilla (including
temporary vanilla) is conservatively excluded from persistent recovery.
Caller serialization and trusted checkpoint selection remain required;
engine-specific configuration inputs and lifecycle integration remain
adapter work. R5.5 and consolidated R5.6 verification remain open.

#### R5.5 virtual mutation execution plan

| Batch | Scope | Exit evidence |
| --- | --- | --- |
| R5.5.1 | Exclusive virtual creation and merged namespace | Opaque verified storage, logical hierarchy and collision refusal |
| R5.5.2 | Logical deletion and restoration | File/subtree whiteouts, source preservation and handle revocation |
| R5.5.3 | Virtual rename | Atomic logical remapping, bounds and origin preservation |
| R5.5.4 | Writable mapping and transactional mutation contracts | Bounded edits, compare-and-publish and failure isolation |
| R5.5.5 | Persistent mutation evidence and verification | Exact configuration recovery, refusal matrix and CI |

R5.5.1 checkpoint: exclusive virtual file creation uses the same opaque
checked publication path as initial copies. The logical name must be absent
and cannot replace a file, traverse a file parent or replace a directory.
New implicit parents and children merge into sorted logical enumeration;
a new file is redirected with no original layer ID. Successful creation
revokes old overlay readers. Failed creation does not publish a record.
New files are session-scoped and retained physically after revocation.
Existing R5.4 checkpoint creation refuses a view containing new files
until persistent mutation evidence is defined; it cannot silently omit
those files. No immutable source is changed.

R5.5.2 checkpoint: explicit file and subtree whiteouts hide both
immutable winners and redirected files without deleting any physical
object. All reads, attributes, enumeration and provenance lookup observe
the same whiteout rules. Subtree matching is component-boundary aware;
restoration removes exactly one marker, leaving independent nested
whiteouts intact. Creating or copying through hidden paths is refused,
as are collisions with retained entries, so restoration cannot introduce
file/directory ambiguity. Successful deletion or restoration revokes open
overlay handles; refused operations preserve them. Whiteouts are
session-scoped and checkpoint creation refuses them until persistent
mutation evidence is implemented in R5.5.5.

CI 3189 built on Windows but reported two overlay test failures:
the retained-file existence check and checkpoint truncation used raw
filesystem paths exceeding the Windows path limit. The corrected
fixtures use native long-path spelling and verify retained and modified
bytes. The recovery parser also uses separate declarations for the
clang-tidy check. The focused suite passes 107 cases locally; Windows
and full code-style verification require the follow-up CI run.

R5.5.3 checkpoint: the corrected R5.5.2 CI passed (operator
confirmation). Virtual file rename now publishes a bounded copy of an
immutable winner or reuses an existing verified redirected object.
The logical destination retains the original layer and resource name
across chained renames; generated files retain their empty origin.
The old name is retired for this session and cannot be restored using
the deletion API. Destination collisions, hidden paths, reserved names,
directory renames, case-only renames and metadata-only copy records
are refused. Successful renames revoke existing overlay readers;
refused operations preserve the view and output record. No physical
source is renamed or removed. The caller serializes mutations, and
rename evidence remains session-only until R5.5.5.

R5.5.4 checkpoint: CI 3195 and RMS formatting run 28 passed for
R5.5.3. Writable mappings are private fixed-size byte snapshots, not
host memory mappings or writable source handles. Opening validates the
scope, protected inventory, storage binding and byte budget without
publishing any copy. Commit compares the current bytes with the
snapshot, then exclusively creates and verifies a fresh opaque object.
Only successful publication changes the logical view and revokes other
snapshots and readers. Previous physical objects remain retained for
management recovery; this also avoids replacing files held open on
Windows. Original source evidence and renamed provenance survive
successive edits. Dropping a mapping discards its edits; stale mappings,
wrong bindings, metadata-only records and over-budget reads are refused.
The caller serializes mutations and supplies complete protected roots.
The budget is per resource, with expected and edited buffers held in
memory. This is not a crash-durable transaction or arbitrary concurrent
writer protection. Persistent namespace mutation evidence remains R5.5.5.

R5.5.5 checkpoint: persistent mutation receipts use the explicit
RMS-mutations-2 format. They carry generated and redirected records,
original logical names, current object bytes, and sorted file/subtree
whiteouts with distinct retired-rename markers. Recovery verifies exact
stack evidence and physical bytes, refuses malformed or duplicate
records, unknown whiteouts, namespace collisions and unauthorized
origins, then installs the complete state only after validation.
Recovery preserves nested deletions and retired-name restrictions.
Earlier development receipts are explicitly refused rather than
interpreted with the new grammar. Checkpoint selection remains explicit,
profile-bound, bounded and caller-serialized. This is not an
authenticated journal or automatic crash recovery. R5.6 consolidated
validation remains open.

#### R5.6 consolidated acceptance evidence

CI 3198 and RMS formatting 30 passed for mutation receipt implementation
721b0b7. The unified lifecycle regression exercises mod winner mapping,
bounded refusal, rename, generated creation, nested whiteouts, explicit
checkpoint recovery in a new session, independent restoration, and
disabled-mod remount with reader revocation and base fallback.

| Batch | Shared implementation evidence | Acceptance status |
| --- | --- | --- |
| R5.1 | Explicit whole-resource budgets, zero and exact bounds | Accepted |
| R5.2 | Bounded persistent readers, random access and refusal paths | Accepted |
| R5.3 | Isolated categories, checked create/replace and protected roots | Accepted |
| R5.4 | Exact source provenance, merged reads and generation revocation | Accepted |
| R5.5 | Virtual mutations, mappings and versioned recovery receipts | Accepted |
| R5.6 | Integrated lifecycle regression and focused suite | Accepted |

The shared contract deliberately does not implement guest interception,
engine adapters, directory rename, arbitrary concurrent writers, automatic
crash recovery, or garbage collection of retained objects. Adapter-specific
budgets and complete protected inventories remain integration obligations.
Final consolidated CI 3200 (run 48211700040) and RMS formatting 31
(run 48211699930) passed on f4324ce949b95789b02d29011415bcf742e8ffd5.
The focused regression suite passed 110/110 cases. Owner acceptance
was given on 2026-12-08. R5.1 through R5.6 are accepted and R5 is closed.
Phase 2 remains gated by R6, R7 and R8.

#### R6 integrity and capabilities — execution plan

R6 begins from the accepted R5 baseline f4324ce. The following batches
track implementation and verification; R6.3 awaits final CI and R6.4
is in progress.

| Batch | Scope | Exit evidence |
| --- | --- | --- |
| R6.1 | Bounded SHA-256 content identities | Known vectors, deterministic identities, changed input invalidation |
| R6.2 | Dependency-bound cache keys and publication | Exact input/configuration binding, verified atomic publication, disabled origin refusal |
| R6.3 | Transformation contracts | Bounded verified inputs and outputs, failure preserves existing state |
| R6.4 | Capability and executable authorization | Explicit permissions bound to executable identity, default refusal |
| R6.5 | Metadata isolation and session policy | Mandatory/optional classification, disabled content exclusion, native checksum preservation |
| R6.6 | Consolidated verification | Regression matrix, CI and owner acceptance |

R6.1 starting audit: ContentStack::fingerprint uses MD5 and whole-file
reads; existing cache paths take a caller-supplied identity. Native
checksums and game detection remain unchanged. The new incremental
SHA-256 helper and integrityFingerprint use a separate versioned
domain and length-framed ordered layer metadata, whiteouts and bytes.
Persistent readers enforce the supplied total resource budget across
layers; individual chunks are bounded by the smaller of the caller
limit and 64 KiB. Unsupported readers refuse without whole-file
fallback. Hidden lower inputs are included conservatively; disabled
layers are absent. Context identifies purpose and adapter version.
This is an observation of bytes under caller serialization, not
authentication or an immutable multi-file snapshot.

The focused GCC C++20 regression suite passes 111 cases, including
empty, abc and million-byte SHA-256 vectors, chunk-size independence,
budget refusal, context and changed-input invalidation. Full CI and
further R6.1 identity tests remain open. No engine adapter is enabled.

R6.1 extended coverage: ordered layers, whiteouts, disabled content,
cumulative budgets, hidden lower inputs and independent member identities
are covered by additional regression cases. Member identities bind purpose,
layer ID and kind, normalized name and bounded bytes in a separate domain.
Explicit layer selection is observational, not an authorization grant.
Ten SHA-256 padding and block boundary reference digests were independently
checked against Python hashlib. C++ execution and cross-platform acceptance
remain pending (CI run 48218752798, commit 617dd978).

R6.2 implementation sequence (R6.1 acceptance pending):

1. Define a versioned, length-framed dependency descriptor and cache key
   binding target, release, adapter and transformation versions, options,
   output role and exact ordered input identities. Reject incomplete
   descriptors; preserve existing native checksums.
2. Resolve dependencies against the active content stack. Refuse missing
   or disabled origins, and distinguish visible winners from explicitly
   authorized lower-layer inputs. Use bounded reads and fail closed.
3. Integrate keys with existing writable cache paths and publication
   primitives. Verify output bytes and dependency evidence before
   publication; failed generation must preserve any existing valid entry.
4. Validate cache hits against current dependencies and output integrity.
   Do not expose stale or disabled-origin artifacts. Document serialization
   requirements and distinguish atomic visibility from crash durability.
5. Add synthetic regression coverage for deterministic keys, dependency
   changes, unrelated inputs, order, options, version changes, tampered
   output, publication failures and disabled origins. Record CI evidence
   before accepting R6.2.

R6.2 publication checkpoint: `publishDerivedCache` verifies the supplied
output digest, derives the destination from the observed descriptor, and
resolves current visible dependencies both before staging and before atomic
publication. Existing entries are not replaced. The caller supplies trusted
output evidence, active-session writable paths and complete protected roots,
and serializes mutations. Cache-hit verification and persistent evidence
remain separate work. Regression cases are added; CI acceptance is pending.

R6.2 cache retrieval checkpoint: `readDerivedCache` checks the current
ordered dependency identities before and after a bounded cache read,
then returns bytes only if the trusted expected SHA-256 digest matches.
Missing, stale, tampered and disabled-origin entries are refused without
changing the caller's output. The digest must be retained independently
of the cache file; persistent trusted receipt management is not yet
implemented. Each dependency verification pass has its own input budget.
Regression coverage is added; execution and CI acceptance remain pending.

R6.2 persistent receipt checkpoint: canonical RMS-cache-1 receipts bind
the cache key, output SHA-256 and little-endian 64-bit output length.
Receipts are published separately and exclusively after artifact verification.
An artifact without a receipt is refused by the receipted read API; recovery
requires independent trusted evidence and repeats verification. Receipts
are not self-authenticating, and the caller remains responsible for retaining
trusted evidence across sessions. No automatic recovery or multi-file
crash-durable transaction is claimed. Regression execution is pending.

R6.2 consolidated verification checkpoint: the regression matrix now
includes fresh-stack reuse of persistent receipts, unrelated input changes,
cumulative dependency budget refusal, transformation option and version
changes, visible-origin override, incorrect receipt length, malformed
receipts, tampered artifacts and interrupted publication. These are added
test cases, not executed acceptance evidence. R6.1 and R6.2 remain open
pending compilation, platform CI and review. Independent trusted evidence
retention and explicit lower-layer authorization remain caller/adapter
responsibilities; no implicit authorization is granted by cache receipts.

R6.3 execution sequence: (1) bounded owned input snapshots with identities
computed from captured bytes; (2) explicit transformation descriptor and
bounded output contract; (3) verified execution and cache publication;
(4) failure isolation and consolidated regression verification.
The first checkpoint adds visible-input snapshots under one cumulative
read budget, using the same identity framing as the cache resolver.
No executable authorization or sandbox is implied. Callers serialize
source mutations. Regression execution and CI acceptance are pending.

CI run 48223357786 failed the shared cache lifecycle fixture because
its target and session IDs were not canonical local IDs. The fixture
now uses valid IDs without weakening path validation. All 115 local
RMS cases pass, including the cache and snapshot regressions; formatting
and documentation checks are corrected. Platform CI and formal R6
acceptance remain pending.

Repair commit 912b023 passed platform CI run 48341333890. R6.3.2
introduces a trusted transformation request binding the existing cache
descriptor to ordered visible input declarations, input read limits,
output size limit, exact expected size and independent SHA-256 evidence.
The append-only output sink refuses overflow permanently, preserves
accepted bytes on refusal, and checks exact size and digest before
verification. Empty output is permitted with matching evidence.
This is an in-process adapter contract, not a sandbox or authorization
to run arbitrary code. Execution and cache publication follow in R6.3.3.
The local GCC C++20 RMS suite passes 116 cases; platform CI is pending.

R6.3.3 execution checkpoint: the trusted adapter receives owned, read-only
input snapshots only after their ordered identities match the request.
Adapter errors and invalid output prevent publication. Verified output
uses the existing exclusive derived-cache publication path, including
dependency revalidation. The caller serializes mutations and supplies
trusted adapter code and protected roots; this is not a sandbox.
Receipt publication remains a separate operation. Regression execution
and platform CI are pending.

CI run 48392230891 verified R6.3.3 on Windows and Linux, including
individual engine builds, documentation and clang-tidy. Formatting alone
failed. R6.3.4 extends execution coverage to disabled origins, exhausted
input budgets, ignored output overflow, empty output and preservation of
an existing artifact after adapter failure. New cases require CI evidence.
The existing RMS formatting workflow is refreshed to repair layout.
Formatting run 48443927899 passed and published layout-only commit
0e3bee0. Full CI run 48443927791 was still in progress at the next
checkpoint; R6.3 is not accepted.

R6.4 implementation sequence:

1. Define typed guest load, guest modification and host-native operation
   classes. Bind an executable review to the active registered copy,
   observed installed version, exact visible resource bytes, reviewed
   configuration and session. Require trusted adapter support.
2. Recheck explicit consent against the current plan, operation and
   bounded byte snapshot. Refuse absent, stale or changed evidence.
   Keep host-native execution disabled; no manifest or imported profile
   can grant consent.
3. Extend the policy to engine-defined executable targets and logical
   containers, including independently authorized modification inputs
   and outputs. Define session revocation and mandatory refusal rules.
4. Consolidate capability and permission regression coverage, document
   integration obligations and record platform CI before acceptance.

R6.4.1–2 initial checkpoint: ContentExecutableReview inspects a visible
loose resource from a selected registered mod with a nonempty observed
version. The adapter's effective capabilities must explicitly support
the requested guest operation (guest-code-load or guest-code-modify).
Capabilities describe support, not permission. The noncopyable review
binds the entire registered group, official installation proposal,
native choice, normalized name, source member identity, raw SHA-256
digest and active stack generation. Four canonical local identities
bind the target, profile, revision and session. Explicit confirmation
rechecks all evidence and the operation, then consumes the review and
returns the exact owned bytes; failures preserve both the review and
caller output. Stack replacement invalidates outstanding reviews.

This is an adapter-facing, one-shot consent contract for mod-supplied
loose executable resources only. The trusted caller obtains informed
consent, supplies a freshly resolved plan and corresponding stack,
serializes filesystem changes and uses the returned bytes for the
reviewed operation rather than reopening a path. It is not execution,
a sandbox, a grant to change base executables, a persistent permission
store or a substitute for guest execution enforcement. Host-native
operations and unsupported capability requests are refused. Container
and transformation-output authorization, lifecycle integration and
broader regression coverage remain open. The focused GCC C++20 suite
passes all 118 cases, including disabled copies, unsupported operations,
bounded read refusal, exact byte and version changes, session changes,
operation mismatch, one-shot confirmation and remount revocation.
Formatting, comments, documentation and license header checks pass.
Full platform CI and clang-tidy remain pending.

### Phase 2: integrated manager

Add a Mods button to the launcher, using the selected target. Provide
folder import/open/refresh, enable/disable, reorder, metadata details,
conflict provenance, profiles and a vanilla launch option. Separate
official content, community mods and enhancements in the UI. Advertise
engine capabilities rather than promising unsupported content.

### Phase 3: native mod integration

Start with Elite Force. Bridge the native mod catalog, fs_game and
native restart paths to the authorized catalog. Preserve PK3 ordering,
expansion filtering, isolated native saves and pure-server checks.
Replace fixed priority ranges if necessary; session downloads must not
grant access to disabled installed mods. Test in-game activation and
deactivation without changing the profile's allowlist.

### Phase 4: official releases

Reuse import and patch extraction to store changes as immutable layers.
Handle replacement files, verified binary differences, additions,
deletions, renames, registry changes where relevant and executable
selection. Validate cumulative and incremental patch graphs, language,
hashes and effective release. Do not offer a downgrade if original
bytes are missing. Existing patched imports remain supported. Never
execute an untrusted installer on the host. Start with Elite Force;
verify exact release and expansion dependencies from owned media.

### Phase 5: engine adapters

Start with Midtown Madness 2 (native archive search), then Need for
Speed III (guest filesystem). Merge guest directory enumeration,
attributes, file opens, CRT access, DLL lookup, memory maps, writes,
renames and deletion consistently. Preserve CD and language semantics.
Audit each engine's runtime and viewer paths separately before claiming
support: Sith, BOTF, Unreal, NetImmerse, LEGO Island, Harbinger,
Generations, AWE, Clue, New Worlds and Yahtzee.

### Phase 6: advanced features

Add archive-member replacement or generated cached containers where
writers exist, verified binary patches, guest code patching with JIT
invalidation, restricted scripting, package import, dependency sorting,
per-resource conflict choices, viewer comparisons, safe mode, mod
fingerprints for multiplayer, deduplication and optional distribution.
Keep mandatory engine fixes separate from optional enhancements.

### Acceptance and continuation

Each phase is independently testable. A disabled system must preserve
unmodified gameplay. Check base and mod hashes before and after runs,
case-insensitive enumeration, profile/save isolation, native allowlist
enforcement, official version switching and multiplayer restrictions.
Use synthetic data in committed tests; real game assets stay local.
Record completed tasks and remaining blockers here as work progresses.
Do not mark a feature supported until its runtime adapter is tested.

## Sources and checks

- **Confidence:** from the code for implemented behaviour; confirmed
  only on the local test platform and scope recorded above.

Design requirements come from the project owner's mod-system discussion.
Existing interfaces were reviewed in the repository: common archive,
config and filesystem code, engine interfaces, id Tech 3 filesystem and
Win32 drive stand-ins. This is a Reluva design, not a reconstruction of
an original game format. No original-game behavior is asserted here.
Full game compatibility and patch dependencies remain to be checked.

## Used by

Planned for all game engines. No engine adapter is enabled by Phase 1.
