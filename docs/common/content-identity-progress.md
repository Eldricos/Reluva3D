# Reluva: content system development ledger

## What it is

Continuation checkpoint for the [content system plan](content-system.md).
The plan and accepted owner decisions govern scope and acceptance.
A continuation command authorizes the next actionable approved work,
not merely a status report.

## What Reluva supports

Phase 1, R2 owner acceptance is complete; closure publication CI is pending. The R1 table
below is historical implementation evidence; its residual limitations
remain governed by the accepted R1 dispositions. Phase 2 remains gated.

| Batch | Implementation | Verification and dependencies |
|---|---|---|
| R1.1 | Recoverable persistence, revisions, locking and recovery implemented | Final platform matrix, metadata limits and audit open |
| R1.2 | Registry schema 2, associations, identities, metadata and relocation contracts implemented | Reference authority integration and verification open |
| R1.3 | Selection, lifecycle, migration, inventories and cooperative target locking implemented | Remaining generic writer coordination and verification open |
| R1.4 | Typed storage, protected boundaries, preparation, save migration and receipts implemented; platform root adapter and retention observation added | Final retention/deletion policy integration and verification open |
| R1.5 | Portable choices, matching, recoverable drafts, completion and checked updates implemented | Integration and verification open |
| R1.6 | Implementation ledger and partial CI evidence available | Current matrix, decision traceability and owner acceptance pending |

## How it works

### Execution protocol

- Read this ledger and the branch head before making changes.
- Implement the largest practical coherent batch, not just one small
  correction. Fix routine errors and proceed to other actionable work.
- Build, test, run style checks, document decisions and commit where
  possible. Never describe unexecuted checks as passing.
- Separate implementation tasks from external verification tasks.
  Do not repeatedly poll queued jobs instead of implementing.
- Proceed with independent approved tasks in R1 when a dependency's
  verification is blocked; never assume an unverified contract holds.
- Preserve recoverable patches if publication fails. Use non-forced
  branch updates and never modify main as part of this work.
- Stop for owner input only for unresolved design or authorization,
  destructive operations or required acceptance gates.
- Update this ledger with new evidence, blockers and next actions.
  Report actual changes, checks and commits, not generic status.

### Action queue

| ID | Work | State |
|---|---|---|
| R11-01 | Bounded managed INI and recovery contracts | Implemented; regression evidence exists |
| R11-02 | Lock/revision, intent and recovery failure matrix | Implemented; cross-platform checks pending |
| R11-03 | Windows owner/group/DACL and custom ACL tests | Implemented; native execution pending |
| R11-04 | Privileged Windows SACL and security metadata policy | Open; avoid unjustified preservation claims |
| R11-05 | macOS ACL, xattr and flags | Implemented; native execution pending |
| R11-06 | Style and Windows CI failure diagnosis | Open |
| R11-07 | Complete R1.1 exit audit | Pending verification |
| R12-01 | Consolidate bounded collision retries | Implemented; build/tests pending |
| R12-02 | Registry associations, physical identity and migration | Physical index, diagnostics and explicit associations implemented; verification pending |
| R12-03 | Missing metadata, reference-aware removal and relocation | Contracts implemented; caller integration and verification pending |

R12-01 shares a 16-attempt allocator across target, installed copy,
revision and migration allocation. Migration checks primary, backup,
intent and lock names before selecting an identity. Existing save
checks remain authoritative against concurrent publication. Deterministic
collision, invalid ID and error propagation fixtures are registered;
no build or execution evidence yet. Next: actionable R11 corrections,
verify this batch and review R12-02 independently of queued CI. Keep the R1.1 acceptance gate open. Do not introduce registry
schema changes until their persistence and migration dependencies are
understood.

### Publication boundary correction

R11-04 also tracks revalidation after directory synchronization.
Strict publication now rechecks destination identity, exact staged bytes,
and supported access metadata before removing the receipt. A POSIX
fixture changes primary permissions at the synchronization boundary
and expects recovery-required with retained intent. Native execution
and build checks are pending. Privileged SACL policy remains open.

### Physical folder observations

Registry decoding indexes observed directory identities using device and
inode on POSIX and volume serial and file index on Windows. Unresolved
or unsafe entries retain their records, with conservative equivalent
checks for observable aliases. Registration still refuses unresolved
comparisons. Fresh per-record diagnostics distinguish available,
missing, unsafe and unknown folders. These observations are not durable
identity proofs or authorization. A regression covers missing and
non-directory replacement records across save and reload. Build and
native tests are pending; registry schema is unchanged.

### Explicit game associations

Registry schema 2 retains the installation game and adds a bounded,
comma-separated list of additional canonical game IDs. Schema 1 loads
with no additional associations; saving migrates it through the existing
recoverable writer and preserves ordinary fields. A conflicting legacy
extension with the newly reserved name blocks migration. Association
is explicit, idempotent and does not infer compatibility or enablement.
The existing registration API reuses an ID only for an associated game
and matching package. Discovery and authorization integration remain
separate work. Regression coverage checks migration, stable identity,
ordinary metadata and missing-folder retention. Build and tests pending.

### Last-known metadata

Registry records retain optional descriptive name, version, folder name
and native name fields, including when a folder disappears. Metadata
reconciliation checks the inspected record and requires explicit
confirmation for package changes. It preserves installed-copy identity
and associations; the recoverable save still checks the disk snapshot.
Regression coverage is registered; build and execution remain pending.
Reference-aware removal and relocation evidence remain open.

### Removal and relocation contracts

Registry-only removal requires a caller reference inventory check and
refuses referenced, stale or unverifiable records. No mod files are
deleted. The callback is a contract, not an implemented complete profile
inventory; integration and cross-file coordination remain open.
Relocation inspection records the original record, destination physical
identity and supplied metadata. Confirmation rechecks directory identity,
original absence, duplicate registration and record state; differences
require explicit consent. Metadata evidence is supplied by the caller,
not independently rediscovered; the legacy relocation API remains for
existing callers pending integration. R6 fingerprints remain deferred.
Regression fixtures cover refusal, confirmation, stable IDs and
non-destructive removal. Build and execution pending.

### Receipt security

Strict staging receipt readback now checks private access metadata
after directory synchronization. Automatic receipt cleanup refuses
POSIX receipts with changed mode, owner, link count or extended
metadata and retains Windows DACL checks. The new POSIX fixture
mutates a receipt at publication and checks evidence retention.
Build and test execution remain pending.

### Windows recovery investigation

CI 2222 on 11682d0 reproduces all 21 recovery assertions from CI 2216.
Linux and all standalone engine jobs passed. Windows recovery adds
extended-length native paths for reservation, identity and movement,
and reports Win32 error codes for failed moves and reservations.
Failure fixtures report the actual recovery error. Long path handling
is a suspected contributor, not a verified root cause; native readback
and recovery tests are still required.

### Profile lifecycle foundation

R1.3 adds explicit selection states, session-only community suppression
retaining selected official choices, strict primary profile listing,
fresh inactive creation and revision-checked duplication. Damaged
selection remains unavailable, including temporary vanilla requests.
Mandatory engine requirements still need launch integration. Listing
does not classify incomplete operations or drafts. Registry schema-1
migration now refuses collisions with all newly reserved metadata keys.
New regression fixtures are unexecuted.

### Checked profile activation

Active selection publication checks the main configuration snapshot,
target identity and requested profile revision before recoverable
publication. Explicit vanilla uses an empty reference and no revision.
The caller's configuration changes only after successful save.
Profile-file and main-file publication are not a cross-file transaction;
concurrent profile removal and launch authorization still require
coordination. Regression fixtures are added but not yet executed.

### Retry-safe embedded migration

Migration reserves a stable profile/operation ID in the recoverable
main configuration before creating the dedicated profile. A framed
description binds the requested display name, mapped ordered choices
and explicit mapping. Retries reuse the reservation, compare saved
profile choices, and publish the active reference with a completion
marker. Existing explicit selections block incomplete migrations;
completed retries do not reactivate a profile. Legacy keys remain
intact. An activation failure fixture exercises restart and retry.
This is not a cross-file transaction: uncertain saves require existing
reconciliation, and complete inspect/retain/discard operations remain
open. Build and test execution pending.

### Migration observation and retention

Inspecting a migration distinguishes absent, reserved, profile-ready,
completed, retained and blocked operations. Retention is revision- and
snapshot-checked, leaves files and selection unchanged, and blocks
automatic migration retry. Both normal activation and selected-profile
resolution reject a profile linked to an incomplete or retained
operation. The migration failure fixture now uses the existing
serialization fault point instead of the nonexistent preparation
enumerator. Inspection establishes file availability, not full evidence
equivalence; resume still checks exact migration evidence. Explicit
discard and retained-operation release remain open. Tests pending.

### Explicit migration recovery transitions

Retained and abandoned operations can be explicitly reopened after
rechecking the exact observation and main configuration snapshot.
Reopening does not activate or create anything. Empty reservations
can be abandoned without releasing the identity or deleting any data;
primary, previous, transaction and lock evidence blocks abandonment.
Existing profiles must instead be retained. Regression coverage
exercises retain, rejected automatic resume, explicit reopen and
refusal to abandon a populated reservation. Empty-abandonment fixture
and execution remain pending. Destructive profile deletion is not
implemented by these operations.

### Saved profile reference inventory

A read-only inventory scans target directories independently of current
main-config target names, including inactive profiles and previous
generations. Invalid managed filenames, damaged generations and pending
transactions block the check. Fixtures cover two inactive copies and
a previous generation. This is a component for the registry removal
callback, not a complete reference authority: draft, legacy migration
evidence, quarantine and cross-file coordination remain outstanding.
The caller supplies a trusted management root. Tests are pending.

### Storage layout foundation

R1.4 introduces typed logical management and writable paths using
application-supplied absolute platform roots. Stable target/profile
identities and engine compatibility namespaces separate persistent
saves, settings, redirected writes and caches. Temporary vanilla uses
session-only paths. Derivation does not create, relocate or authorize
writes. Platform root acquisition, protected-source overlap checks
and safe preparation remain outstanding. The reference inventory
also rejects native reparse points and quarantine evidence.
Regression fixtures added; execution pending.

### Protected source boundary foundation

All registry records can be appended to a typed immutable-source
inventory without filtering missing or inactive installations.
Writable directory validation rejects lexical containment in either
direction, compares existing ancestor identities and remaining
suffixes, and rejects symlinks, native reparse points and unsafe
ancestors. Missing suffixes are observed without directory creation.
The caller must supply all base, official and external library roots.
This is a preflight observation, not a race-proof authorization;
safe preparation and runtime enforcement remain separate. Fixtures
cover overlap, missing sources, disjoint paths and unsafe ancestors;
symlink creation may be unavailable on Windows. Execution pending.

### Writable preparation and lifetime

The storage contract now preflights all writable destinations before
creation, rejects mutual overlap, and permits the intentional session
containment of temporary vanilla children. Preparation creates missing
components individually, checks protected boundaries before creation
and revalidates after each destination. Existing data is preserved;
partial empty directories may remain on failure. Lifetime classification
distinguishes persistent saves/settings/redirected writes, rebuildable
cache and session storage. No cleanup or deletion is authorized by the
classification. Fixtures cover preflight refusal, repeat preparation,
save preservation and temporary session isolation. Execution pending;
hostile concurrent mutation is not excluded by path observations.

### Portable export evidence and proposals

R1.5 now supports registry-backed last-known export evidence for
unavailable catalog entries, preserving ordered slots and native
selection without exporting local paths or local IDs. Registry game
association is required and does not establish compatibility. An
optional evidence field round-trips the last-known flag; old files
without it remain readable. Candidate proposals classify missing,
unique, ambiguous and manifestless slots without granting activation.
Regression assertions exercise classification and uncertainty
round-trip; dedicated registry fallback testing remains outstanding.
Persistent drafts and revision-checked resolution are still open.
Execution pending.

### Persistent unresolved import drafts

A local draft stores immutable portable choices and ordered optional
local selections in a separate draft file under the target directory.
The recoverable writer validates identity, revision, slot count and
distinct selected IDs. Resolution re-reads the saved revision, checks
all slots against current candidates and creates a fresh inactive
profile; neither activation nor deletion of the draft occurs.
Repeated explicit materialization creates another inactive copy;
operation deduplication and draft reference inventory remain open.
Fixtures cover unresolved round trip, stale updates and finalization.
Execution pending.

### Draft reference inventory

Primary and previous draft generations now participate in a combined
saved-profile and draft reference check. Target directories are scanned
independently of active selection. Unsafe files, malformed identities,
pending transactions and quarantine evidence block clearance. Output
changes only after a successful scan. Regression assertions cover
partial drafts and prior draft generations. This is not a complete
registry removal authority: migration evidence, external references
and cross-file writer coordination still require integration. Tests
pending.

### Explicit existing-profile import update

A separate operation updates an inspected existing target-owned profile
from a fully resolved saved draft. It checks both revisions and current
catalog matches, preserves destination identity and display name, and
uses recoverable profile publication. It does not change the active
reference; updating an already selected profile changes its saved choices.
Fixtures cover stale draft and destination rejection and identity
preservation. Cross-file coordination and verification remain pending.

### Retry-safe import reservation

Explicit materialization reserves a profile identity in the saved draft
before publishing the profile. Reloading and retrying uses the same
identity and verifies existing choices instead of allocating another
copy. Reserved drafts freeze selections; normal draft writes cannot
claim or replace a reservation. No activation is performed. A retry
after reservation requires reloading the new draft revision. Missing
or uncertain profile publication still uses the existing reconciliation
contract. This does not establish cross-file atomicity or ownership
against hostile concurrent writers. Tests cover retry identity and
frozen selections; execution and interruption-specific fixtures remain
pending.

### Storage retention and save-copy preflight

Cleanup eligibility now refuses persistent storage and active sessions,
and identifies only whole temporary session roots or rebuildable cache
roots after boundary validation. Save-copy preflight requires an existing
safe source, absent disjoint destination and protected-source checks.
Neither operation deletes or copies data. Engine format validation,
exclusive publication and actual cleanup authorization remain separate.
Regression fixtures cover retention refusal, overlap, existing destination
refusal and source preservation. Execution pending.

### Reference inventory error-state correction

Clear the expected missing-generation error before continuing a profile
or draft inventory scan. Otherwise an absent previous generation can
poison the shared iterator error state and incorrectly block an ordinary
first-generation inventory. Added a first-generation unreferenced draft
assertion. Identified through source inspection; execution pending.

### Finalization observation consistency

Both explicit existing-profile update and new-profile materialization
now compare the observed reservation identity as well as revision,
portable choices and selected slots. A caller with a changed reservation
observation must reload rather than finalize. Added a regression for
a tampered reservation observation. Execution pending.

### Draft transaction reconciliation

Expose the managed INI transaction reconciliation operation for local
import drafts, using the same domain decoder and revision section as
draft publication. Invalid identities block reconciliation. This
operation never materializes a profile or changes active selection.
Interruption fixtures and native execution remain pending.

### Detailed draft save outcomes and failure injection

Draft writers now expose the existing managed publication state and
accept deterministic save faults. The compatibility wrapper retains
its Error result; reservation publication checks the detailed state.
Regression assertions cover a serialization failure without a revision
change, interruption at finalization, rejection while recovery is
pending, reconciliation and reload of the committed draft. Execution
pending; reservation-specific interruption remains to be tested.

### Interrupted import finalization fixtures

Materialization now accepts separate optional deterministic save faults
for reservation and profile publication, using the shared persistence
checkpoints. Regression assertions interrupt reservation finalization,
reconcile the draft, interrupt reserved profile finalization, reconcile
the profile, and retry using the same identity. Ordinary callers retain
the existing default behavior. Tests are pending execution; this does
not establish cross-file atomicity.

### Pending draft transaction gate

Draft reads now explicitly reject pending transactions and verify the
recoverable snapshot before decoding. Draft writes check pending
transactions before comparing revisions, so an interrupted publication
is not misreported as an ordinary stale edit. Regression assertions
exercise blocked reads and materialization before reconciliation.
Execution pending; the snapshot check is observational and does not
replace cross-file writer coordination.

### Windows persistence diagnostics

The historical Windows run 2252 compiled successfully but failed three
assertions in access-security comparison and profile quarantine.
Preserve the full security assertion while printing both descriptors
on mismatch, and expose the detailed quarantine error in the fixture.
Use extended native paths for access-security observation as well.
Native verification pending; no security requirement is relaxed.

### Storage path spelling and temporary role validation

Reject empty trailing path components rather than treating alternate
spellings as separate storage boundaries. Temporary session validation
now requires the exact purpose-derived child paths, not merely four
distinct immediate children. This prevents a swapped save/cache
assignment from passing preparation. Added regression assertions for
both cases. Execution pending.

### Bounded engine-assisted save migration observation

Added an explicit engine-selected file list, bounded no-follow reads,
duplicate and overlapping relative-path rejection, and exact byte
revalidation before a separate publication operation. The source and
destination remain unmodified, including on failure. The engine is
responsible for format validation or transformation; this common
contract does not yet implement exclusive destination publication.
Draft reference inventory also rejects unsafe root ancestors.
Regression assertions cover byte budgets, traversal, duplicate entries,
changed source bytes and untouched destinations. Execution pending.

### Engine migration result validation and profile inventory ancestors

Engine-assisted save migration now has a bounded in-memory adapter
contract. It rechecks the observed source before and after the adapter,
validates transformed relative paths, rejects overlaps and excessive
output size, and publishes the result to the caller only on success.
It does not authorize filesystem publication. Profile reference scanning
now rejects unsafe root ancestors consistently with draft scanning.
Fixtures exercise valid transformation, traversal, budget rejection
and unchanged output on failure. Execution pending.

### Exclusive save migration publication

Added a coordinated-writer publication operation for reviewed migration
bytes. It requires an existing parent and reserves an absent destination
directory, exclusively creates output files and checks their bytes.
Refused, incomplete and published results distinguish partial new data
from preflight refusal. Existing destinations are never overwritten;
partial outputs remain for inspection. This is not a crash-durable
transaction or a hostile-writer containment mechanism. Regression
assertions cover successful publication and repeat refusal. Execution
pending.

### Save publication synchronization and interruption coverage

Save migration publication now flushes and synchronizes each exclusively
created file before closing it, then rechecks all output bytes after
the last file. Deterministic checkpoints exercise interruption after
destination reservation and after a verified file. Partial output is
retained and a repeat refuses the occupied destination. Directory
durability and a persistent completion receipt remain outstanding;
file synchronization alone is not a crash-durable transaction.
Regression execution pending.

### Save directory synchronization and completion boundary

On POSIX, save publication now synchronizes each output directory
bottom-up and the destination parent before reporting publication.
Synchronization failures retain the new data and report incomplete.
An additional synthetic checkpoint before completion exercises the
case where every output file exists but publication is not confirmed.
Windows directory durability and persistent completion evidence remain
open; this does not claim a crash-atomic transaction. Execution pending.

### Exact save output inventory

Added read-only verification of the entire reviewed migration output
tree, including rejection of unexpected files and directories, unsafe
entries, missing files and changed bytes. Publication uses this check
before its completion boundary. Matching bytes do not establish that
a previous operation reached that boundary; persistent receipts remain
outstanding. Added positive, extra-entry, mutation and missing-output
regressions. Execution pending.

### Late save publication mutation

Recheck the exact destination inventory after the pre-completion
checkpoint and again after directory synchronization. A regression
injects an additional file at that checkpoint and expects incomplete
publication, preserving both source and destination evidence. These
checks narrow an observation gap but do not replace writer exclusion.
Execution pending.

### Shared portable save-path validation

Source observation, transformed output preparation and destination
inspection now share component validation. Literal POSIX backslashes
are rejected rather than acquiring separator meaning on another OS.
Destination inspection also rejects overlapping expected paths.
A zero-length file following an exact-budget file is no longer
preemptively refused. Added path and exact-budget regressions;
execution pending.

### Conservative macOS storage alias checks

Missing path suffixes on macOS now compare ASCII case conservatively,
including on case-sensitive volumes. Existing physical aliases retain
the existing equivalent-ancestor check. This reduces a protected
source boundary gap without claiming full Unicode normalization or
hostile-writer exclusion. Exact output inventory lookup now uses
an indexed map rather than scanning the expected vector for each file.
Added component and platform-specific missing-source boundary
regressions; execution pending.

### Final source revalidation and empty output publication

Publication now checks the reviewed source bytes again before returning
published, using bounded reads independent of the now-reserved
destination. Late source changes report incomplete and preserve output.
Empty output files skip the buffer write while retaining flush,
synchronization and verification. Added regression scenarios for
exact-budget empty-file publication and late source mutation.
Direct Git synchronization in the local environment failed DNS
resolution; current-branch execution remains pending.

### Private POSIX save output

New POSIX save destinations and nested output directories are restricted
to owner access before file publication. Files use exclusive native
creation with no-follow, close-on-exec and owner-only initial mode.
Failures preserve incomplete data. Added permission assertions for
new destinations and files. Windows continues to inherit destination
ACLs; equivalent explicit private creation is not yet implemented.
Local Git synchronization was attempted and failed DNS resolution;
current-branch compilation remains outstanding.

### Private directory creation boundary

POSIX save destination and nested directories now use native mkdir
with an owner-only requested mode at creation, rather than briefly
inheriting a potentially permissive process mask. Newly opened files
restore owner read/write permissions through the descriptor before
writing. Added nested directory privacy and exact inventory checks.
This remains a coordinated-writer operation; inherited ACL policy
and Windows explicit access security need native verification.
Direct local Git synchronization failed DNS resolution.
Regression execution pending.

### Reservation continuity

Check that the reserved destination still exists before each output
file, and revalidate nested output parents against protected roots.
A deterministic test renames the empty reservation before nested
publication and expects incomplete without recreating the destination.
This is not a physical identity lock; coordinated writers remain
required. Current-branch execution remains pending.

### CI compilation correction

CI 2346 on 31d3870 failed Linux and Windows compilation at
content_transfer.cpp:542: the draft reconciliation caller supplied
a fifth argument not accepted by Config::reconcileSaveTransactionDetailed.
The same call was present at 451c894. Remove the extra revision-section
argument, matching the profile and registry reconciliation callers.
The domain decoder remains in place; the shared reconciliation function
still checks the recorded generations. No persistence policy is relaxed.
Local Git access failed DNS resolution; current build and regression
results require CI or a working local checkout.

### Physical save reservation continuity

Capture the reserved directory's native physical identity and recheck
it before nested preparation, file creation and completion observations.
Detect replacement at the same pathname even when the replacement has
the expected output bytes. Preserve both directories on refusal after
reservation. Regression fixtures cover early and late substitution.
This is an observational coordinated-writer check, not an atomic
directory lock or a guarantee against hostile mutation or identity reuse.
Build and execution remain pending; CI 2369 covers the preceding commit.

### Nested save publication ownership

Reserve each new output parent exclusively and retain its observed native
identity. Reuse only directories created by this operation; refuse
unexpected preexisting nested directories and detected substitution.
Recheck tracked parents through publication and completion. Fixtures
cover shared-parent success, foreign parent refusal and replacement
between files, preserving the original output. This remains an
observational coordinated-writer contract, not race-proof containment.
Build and regression execution pending.

### Bounded portable save path inventory

Use a shared indexed path inventory for source selection, engine output
validation and completion inspection. Reject ASCII case collisions,
inconsistent parent spelling and file/directory conflicts on every host.
Bound paths to 32 components, 255 UTF-8 bytes per component, 4096
bytes including separators and 65536 distinct inventory nodes.
These conservative common limits are provisional implementation policy;
Unicode filesystem equivalence is not established. Completion inspection
prechecks the aggregate expected byte budget and consumes matched file
entries to reject repeated observations. Added regression fixtures for
collisions, path limits and non-destructive preflight refusal.
Build and execution pending.

### Read-only save migration recovery inventory

Expose absent, partial, matching and divergent output observations,
with deterministic lists of matching, missing, changed and unexpected
entries. Unsafe or inaccessible evidence blocks inspection without
changing the caller's result. Bound enumeration to 65536 entries,
avoid descending into unexpected directories and read only expected
files of the reviewed size. Check destination identity across inspection.
Exact publication validation now uses the same inventory. Fixtures cover
absent, partial, matching, divergent and rejected-budget observations.
Matching bytes still do not constitute a persistent completion receipt
or permission to resume, adopt or delete output. Build and execution
pending.

### Optional local save completion receipts

Add an opt-in completion receipt in a separate trusted management
directory. Bind a fresh operation ID, source and destination spellings,
ordered reviewed output paths and exact bytes, plus the observed
destination physical identity. The receipt is written only after output
and source verification, through the existing recoverable INI writer.
Inspection requires no pending receipt transaction, a valid snapshot,
matching evidence and current exact output. Existing receipts refuse
reuse. Fixtures cover recorded completion, mismatched evidence, reuse
and interrupted publication without a receipt. The optional framed
evidence limit is 1 MiB before hex encoding; larger migrations can use
the existing unrecorded operation but do not gain persistent evidence.
This is provisional policy, not authentication, a cross-file transaction
or universal crash durability. Receipt reconciliation and large-save
evidence design remain open. Build and execution pending.

### Windows CI 2378 recovery corrections

CI 2378 on c1ff155 passed Linux, all 15 standalone engines, template,
docs and engine-list jobs. Windows compiled and passed 261 of 262
test suites. Three assertions in common.unit.content_profile failed.
The security snapshot differed only by the DACL auto-inherited flag
(P versus PAI). Normalize automatic inheritance bookkeeping in the
fixture, retaining owner, group, protection and ordered ACE comparison
as in the existing production policy. Quarantine failed its pathname
precheck after relocation; use the existing native no-follow handle
checks for file type and link count directly, and native extended-path
attributes in the long-path fixture. The exact cause of the pathname
failure is not independently proven. No access-rule or link rejection
is removed. Native execution of these corrections remains pending.
Style formatting and member checks still failed; macOS was skipped.

### CI 2382 functional baseline and style diagnosis

CI 2382 on f6148af passed all 262 tests on both Linux and Windows,
all 15 standalone engines, the template, docs and engine-list checks.
The Windows security and quarantine corrections passed native tests.
Formatting reported 22 of 1392 files needing clang-format 18.
The formatting failure skipped clang-tidy, so the always-running
member check could not find its compile database. Run clang-tidy
even after a formatting failure, unless the job is cancelled; retain
all existing check failure conditions. Formatting and actual member
and tidy results remain open. Local Git DNS and the absence of
clang-format 18 prevent local formatting and verification here.
macOS and commit checks were skipped; SACL and R1 acceptance remain
open. This evidence applies to f6148af, not subsequent commits.

### Native formatter workflow

Add a branch-scoped Ubuntu 24.04 formatter workflow using clang-format
18 and the repository formatting script. The initial workflow-file
push bootstraps execution on the RMS branch; manual dispatch requires
GitHub to expose the workflow. Verify the full formatting check and
layout-only comparison before committing tracked source changes.
Retain a patch artifact and reject stale branch heads; never force
push. The built-in token's push does not trigger regular CI, so the
resulting commit needs explicit CI verification. No personal token or
new secret is required. Execution and repository write permissions
remain to be verified.

### Verified automated formatting baseline

RMS formatting run 1 on b7008f0 succeeded using clang-format 18.1.3.
It formatted 22 of 31 changed source files, checked all 1392 files,
and reported zero remaining formatting violations and zero non-layout
differences under tools/format.py --verify. The patch was retained and
dd6fe22 was pushed successfully. CI 2391 on b7008f0 passed functional
jobs and the independent analysis steps; only pre-format formatting
failed. Its changed-file analysis does not cover the formatting commit.
Normal CI has not yet run against dd6fe22. Record this baseline and
trigger normal push CI through the ledger update. No source changes
are included in this update.

### Receipt transaction reconciliation

Add explicit operation-bound reconciliation for interrupted completion
receipt transactions. Require exact current output and destination
identity, and validate every journal generation against reviewed
evidence before the shared Config reconciler can finalize it. No
transaction is a no-op, not permission to construct missing evidence.
Refuse pending receipt reuse before destination reservation. Expose a
receipt-specific persistence fault hook for deterministic regression
fixtures covering interrupted receipt publication, mismatched evidence,
reuse refusal and repeat reconciliation. Native build, tests and
formatting are pending. No automatic activation or recovery is added.

### Windows private save publication

Extract the existing Windows protected-DACL constructor and verifier
into a shared header without changing managed configuration policy.
Create save destination and nested directories with explicit security,
and create files exclusively with native handles, bounded writes and
FlushFileBuffers. Verify the protected DACL on each new object and
recheck directory and output file access rules before completion.
The intended policy grants full access to the process user and SYSTEM,
not arbitrary inherited principals. Unsupported ACL volumes fail
closed. Add Windows root, nested and file security assertions. This
does not verify SACLs, guarantee hostile-writer containment or provide
universal power-loss durability. Native build, tests and formatting
remain pending.

### Target profile lifecycle inventory

R1.3 adds a target-aware read-only inventory of primary profiles with
inactive, selected, incomplete migration, retained migration and
blocked classifications. Match persisted migration operations by
profile identity and observed revision; reject ambiguous operation
identities without replacing the previous inventory. Completed
migration profiles are ordinary saved profiles. Fixtures distinguish
an unrelated inactive profile from incomplete, retained and completed
migration states and reject duplicate operation identity. This does
not enumerate absent reservations, drafts or damaged primary files
as standalone rows; those require additional operation inventory.
No files or selections are changed. Build, tests and style pending.
The R1 acceptance gate remains open.

### Profile inventory recovery rows

Extend target lifecycle inventory to include absent reservations,
abandoned identities, missing selected profiles, damaged primary files
and backup/transaction/quarantine-only evidence. Expose a primaryUsable
flag so identity-only rows cannot be mistaken for validated choices.
Bound enumeration to 65536 entries and 10000 profile identities,
reject unsafe ancestor paths and unexpected profile filenames, and
retain the strict primary listing API separately. Fixtures cover
empty reservation and abandonment, missing selection and damaged
primary classification. No recovery or deletion is performed.
Bounds are provisional common policy. Draft inventory and cross-file
coordination remain separate work. Native checks pending.

### Target-aware profile rename and duplication

Add checked lifecycle entry points for ordinary inactive and selected
profiles. Require a current main configuration snapshot, matching
target identity, usable lifecycle inventory and exact profile revision.
Refuse incomplete or retained migration profiles, preserve selection
and choices on rename, and allocate a fresh identity on duplication.
Detailed rename results retain persistence failure semantics and
leave caller output unchanged unless committed. Fixtures cover stale
main and profile snapshots, migration refusal, injected rename failure,
stable selected identity and successful duplication. Low-level
persistence helpers remain available to explicit recovery callers.
The caller must coordinate main and profile writers; snapshot checks
do not establish an atomic cross-file lock. Native checks pending.

### Combined target profile and draft inventory

R1.3/R1.5 add a read-only combined target inventory, with bounded
draft enumeration and explicit unresolved, ready, reserved, matching
profile, divergent and blocked states. Preserve damaged and
recovery-only draft identities as unusable rows. Reject duplicate
draft reservations and report collisions with embedded migration
profiles as blocked. Compare exact ordered saved choices without
consulting a mutable discovery catalog. Matching output is not a
completion receipt or launch authorization; later legitimate edits
can appear divergent. Fixtures cover the reservation and publication
sequence, later rename and damaged draft. Caller coordination is
still required; no automatic repair, activation or deletion occurs.
Native build, regression and style verification pending.

### Persistent draft completion revision

R1.5 draft schema 2 records the original verified profile revision
after publication and readback. Schema 1 remains readable without
completion evidence; a conflicting reserved completion key fails
closed. Only explicit finalization can establish the immutable
completion field. Record it through the recoverable draft writer and
expose a completion fault hook. Matching unrecorded output remains
separate from completed output. Completed retries load the current
profile, without restoring old choices or requiring the original
catalog; later legitimate edits do not erase completion history.
A missing or damaged completed profile remains blocked. Fixtures
cover failed and interrupted completion publication, reconciliation,
revision forgery refusal and post-completion rename. Caller writer
coordination remains required; completion is not a cross-file
transaction or launch authorization. Native checks pending.

### Explicit import draft disposition transitions

Draft schema 3 adds open, retained and abandoned disposition, with
schema 1 and 2 reading retained and conflicting new keys rejected.
Only revision-checked explicit transitions change disposition. Retain
unfinished drafts without deleting output; reopen before editing,
materializing or updating another profile. Abandon only when reserved
profile artifacts and unbound staging evidence are absent; retain the
identity and all references. Completed drafts cannot transition.
Inventory exposes retained and abandoned states, and blocks abandoned
reservations with later artifacts. Fixtures exercise stale observations,
retry refusal, empty abandonment, reopening, populated abandonment
refusal and completed-state refusal. Caller coordinates writers;
no deletion, identity release or automatic activation is introduced.
Native compilation, tests and style pending.

### Guard ordinary use of import draft output

Add a shared draft reservation check before selected-profile reads,
activation, checked rename and duplication, import updates and
embedded migration profile publication. An incomplete reservation
blocks ordinary use even when its output matches exactly; completed
drafts permit ordinary use. Unreadable draft evidence conservatively
blocks all ordinary profile use for that target. Explicit vanilla
selection and low-level profile recovery remain separate. Fixtures
cover selected incomplete output refusal, update refusal, completed
selection and damaged draft refusal. The check uses a bounded
inventory and requires coordinated writers; it is not an atomic
cross-file lock or a complete reservation allocator. Native checks
remain pending.

### Shared profile identity occupancy

Use a common bounded identity inventory for ordinary profile creation,
target-aware duplication, embedded migration and import reservation.
Include profile artifacts (including quarantine and lock names), all
readable draft reservations regardless of disposition, and when a main
snapshot is supplied its active and embedded migration identities.
Reject unreadable draft evidence. Embedded migration rejects any draft
reservation overlap, including completed drafts, and duplicate embedded
reservation identities. Import retries check other draft reservations.
Fixtures cover a reserved identity without profile output and main
configuration reservation inclusion. Root-only creation and import APIs
still lack main snapshot authority; callers must coordinate with the main
configuration and other writers. This is not cross-file locking.
Native checks pending.

### Target-authorized creation and import finalization

Add target-aware profile creation and draft finalization APIs requiring
a current recoverable main snapshot. New reservations include main
selection and embedded migration identities; resumed finalization
rejects embedded reservation collisions and incomplete selected output.
Recheck main authority before reservation use and completion recording.
Keep root-only helpers for compatibility and explicit low-level use.
Fixtures cover stale main authority, selected incomplete output,
embedded reservation conflict and successful target-aware completion
and inactive creation. Caller must exclude competing writers; the
snapshot checks do not supply an atomic multi-file lock. Native
compilation, tests and style remain pending.

### Target-authorized existing profile import update and receipt fixture correction

Add a detailed target-aware import update API. Validate current main
authority and ordinary destination lifecycle, preserve profile ID,
name and selection, and publish through the existing detailed profile
writer. Keep root-only compatibility entry point. Fixtures cover stale
main snapshots, injected serialization failure and committed update.
Cross-file writer exclusion remains a caller requirement.

CI 2415 on 683b5e8 compiled on Linux and Windows; both passed 261
of 262 suites. The common profile suite failed three receipt assertions
on both platforms. The fixture injected kBackup on a first publication
with no old primary, so the checkpoint cannot execute. Switch to
kFinalize, which follows primary publication even for a new receipt.
This corrects the test setup without weakening its reconciliation
expectations. Code style also failed formatting and clang-tidy; native
verification of this new commit remains pending.

### Cooperative target lifecycle locking

Expose a non-copyable RAII operation lock using the existing native
configuration writer lock implementation and a distinct anchor.
Target lifecycle operations share content-lifecycle.lock in the
prepared target directory. Profile creation, checked rename and
duplication, non-vanilla activation, embedded migration and its
disposition transitions, draft edits, finalization, import updates
and draft disposition transitions acquire it before mutation.
Nested per-file persistence remains independently locked. Explicit
vanilla selection, main configuration edits, low-level profile
writers and recovery helpers are not all covered by this lock;
external coordination is still required for those paths. Lock files
are retained, not removed. Contention fixture checks independent
acquisition and blocked draft/profile creation, then successful
operation after release. Native checks pending; no cross-file
atomicity or hostile writer protection claimed.

### Lifecycle recovery coordination and continuity

Extend target locking to profile and draft transaction reconciliation,
profile backup restoration, root-only duplication and explicit vanilla
selection when the target directory exists. First-run vanilla without
a prepared directory does not create a directory or lock. Refuse
deselection of a missing selected-profile directory rather than assume
the missing directory is safe. Root-only duplication now holds the
outer lock across source read and allocation without nested acquisition.
Recheck lock identity at migration reservation, profile publication
and activation boundaries, and at draft reservation, publication,
completion, update and disposition boundaries. Add contention fixtures
for vanilla selection, duplication and both reconciliation paths.
These are observational continuity checks, not guarantees against
non-cooperating mutation between checks and publication. Generic main
and profile persistence and quarantine still need external coordination.
Native checks pending.

### Larger bounded exact save completion evidence

Raise the separate receipt evidence budget from 1 MiB to 12 MiB and
managed receipt INI budget to 32 MiB, within the existing Config upper
limit. Preserve the v1 length-framed exact bytes and hexadecimal
encoding, rather than substitute a weak digest or introduce an
unreviewed cryptographic implementation. Apply the same limits to
publication, inspection and reconciliation; compute reconciliation
hex evidence once. Repeat output directory identity and receipt
snapshot checks after inspection. Fixture publishes and verifies
output above the old 1 MiB cap and rejects altered reviewed bytes.
These are provisional resource limits, not streaming or unbounded
large-save evidence. Exact bytes remain stored in private management
files. Native tests and style pending.

### Platform preference roots and persistent retention observation

The base application now obtains its platform preference directory once,
adapts it to centralized RMS roots and uses the same root for existing
configuration, library, log and legacy game save paths. A preference
lookup failure is explicit rather than silently writing to the working
directory. RMS root derivation is read-only; no existing data moves and
engine launch/save routing is unchanged. Sharing a platform root is
permitted by D1; distinct logical subpaths remain in the common layout.

Add explicit persistent storage retention inspection and confirmation
for saves, settings and redirected writes. Bind reviewed target/profile
and compatibility identity to derived paths and observed directory
identities. Recheck protected boundaries; refuse changed observations.
No deletion, recursive cleanup or claim of unchanged file bytes is
introduced. Fixtures cover platform root validation, unchanged output
on failure, no implicit creation, retained saves and protected or
altered observations. Update the stale top-level implementation table.
Native build, regression and style verification remain pending.

### Managed registry removal reference authority

Combine current and previous main configuration embedded profiles and
length-framed migration mappings with stored profile and draft reference
inventories. Reject malformed migration evidence, duplicate reservation
identities, pending transactions, unknown managed artifacts and unresolved
staging/quarantine evidence. Bound directory enumeration. Add a checked
registry-only removal entry point that loads the current registry, checks
the exact inspected record and managed references, then commits through
recoverable registry persistence. No mod folder is removed. Tests cover
embedded references, malformed mappings, previous main recovery evidence,
failed publication and successful removal of an unreferenced copy.
The caller must exclude competing reference writers and account for
external reference authorities; this is not yet a global cross-file
reference lock. Native verification pending.

### Explicit profile retirement and save deletion eligibility

Introduce a recoverably persisted main-config retirement marker bound
to target-owned profile identity and revision. Only an ordinary inactive
profile can be retired; selected, incomplete or changed profiles are
refused. Retired profiles remain readable for recovery/reference evidence
but cannot be selected or edited through checked lifecycle interfaces.
Reopening is explicit, preserves identity and does not activate. Keep
configuration and save data untouched; reserve retired identities.
Add a separate non-destructive save deletion eligibility observation
requiring explicit confirmation, ended session and unchanged reviewed
persistent namespace. This does not perform recursive deletion or
establish independent session authority. Fixtures exercise retirement
failure, selection refusal, retained configuration, reopening and
save deletion eligibility without file removal. Native verification
pending. Actual destructive deletion remains a separately authorized
operation, not part of continuation work.

### R1.6 integration corrections: historical completion and retirement

Correct embedded migration prefix parsing to derive the namespace
length from its literal, including one-character legacy IDs. Validate
framed migration evidence and duplicate reservations before named
selection. Validate all explicit mapping entries before creating
migration evidence. Completed migration retries read current profile
choices instead of requiring the original display name and choices;
retired identities refuse migration retry. Completed import evidence
remains completed when the ordinary profile is explicitly retired.
Unfinished imports cannot claim a retired identity. Completed retries
check other draft evidence before reading the saved profile. Draft
disposition reads report recovery-required for pending transactions.
Fixtures exercise completed migration retry after rename, duplicate
completed ownership, retired import inventory and checked update
refusal. Native verification pending.

### R1.6 registry reference coordination

Registry-only removal now enumerates existing target directories with
bounded work and acquires their lifecycle locks in sorted identity order.
Hold all locks across managed reference inspection and registry publication;
repeat target enumeration and lock identity checks before publication.
Contended removal refuses without changing the registry. This serializes
cooperating existing-target operations, not generic configuration writers
or creation of a new target directory. Those remain caller requirements.
Native verification pending.

### R1 decision evidence index (provisional)

All 48 accepted decisions are indexed below. Source names are evidence
locators, not commit attribution; named commits are implementation
checkpoints. Fixtures are not reported as passing on current HEAD.
The governing plan retains later-package assignments. No row is
accepted solely on this inventory.

| Decision | R1 implementation evidence | Locator | Verification / remaining work |
|---|---|---|---|
| A1 | Stable target/copy/profile IDs | content_identity.cpp; content_profile.cpp | Identity and profile fixtures |
| A2 | Bounded allocation and reservation inventory | 004fa0a; 5c631da | Collision and occupancy fixtures |
| A3 | Explicit registry associations | content_identity.cpp | Schema 1/2 and association fixtures |
| A4 | Physical folder index and diagnostics | content_identity.cpp | Alias/missing folder fixtures |
| A5 | Missing record retention and reference-aware removal | ea82c0b; c3c4b26 | Registry/transfer suites passed at ea82c0b; aggregated locks pending |
| A6 | Explicit relocation evidence | content_identity.cpp | Relocation fixtures |
| A7 | Controlled metadata reconciliation | content_identity.cpp | Metadata fixtures |
| A8 | Schema migration and embedded conversion | content_identity.cpp; content_profile.cpp | Migration fixtures; real-user conversion review open |
| B1 | Managed INI | config.cpp | Strict INI fixtures |
| B2 | Named metadata limits | content_limits.h; a499c33 | Bounded persistence fixtures |
| B3 | Unknown metadata and required feature validation | config.cpp; content_transfer.cpp | Schema/feature fixtures; full audit open |
| B4 | Managed encoding and canonical identity | config.cpp; content_names.h | Round-trip fixtures |
| B5 | Distinct launch selection states | content_profile.cpp | Selection fixtures |
| B6 | Dedicated profiles and checked selection | db976d2; 5c631da | Lifecycle fixtures |
| B7 | Retry-safe embedded migration | 67028ec | Migration fixtures |
| B8 | Operation inventory and explicit dispositions | 5fdfb1d; a6382d6 | Draft and retirement fixtures |
| C1 | Previous generation retention | config.cpp | Backup fixtures |
| C2 | Staged intent and recoverable publication | config.cpp | Failure matrix |
| C3 | Native writer and lifecycle locks | f3bdc2a; 12a9885 | Contention fixtures |
| C4 | Revisions and stale snapshots | config.cpp | Revision fixtures |
| C5 | Inspection/confirmation recovery | config.cpp | Recovery fixtures |
| C6 | Quarantine and fresh preparation | config.cpp | Damage/oversize fixtures |
| C7 | Sync and access metadata | bb4415b; config.cpp | Platform security review open |
| C8 | Durable intent and lifecycle reservation | 683b5e8; 12a9885 | Interruption fixtures; external coordination limits |
| D1 | Platform preference roots and typed layout | f939e55 | Build and storage root fixtures passed at ea82c0b on Linux/Windows |
| D2 | Protected root checks | content_storage.h | Overlap fixtures; complete caller inventory open |
| D3 | Physical alias and traversal checks | content_storage.h | Boundary fixtures |
| D4 | Compatibility namespaces | content_storage.h | Namespace fixtures |
| D5 | Retention and retirement contracts | a6382d6 | Retention fixtures; physical deletion not implemented |
| D6 | Reviewed save migration and receipts | a499c33; 7dac0e5 | Receipt fixtures passed in content_profile at ea82c0b on Linux/Windows |
| D7 | Storage lifetime and cleanup eligibility | content_storage.h | Cleanup fixtures |
| D8 | Temporary vanilla isolation | content_profile.cpp; content_storage.h | Temporary vanilla fixtures |
| E1 | Portable INI and metadata | content_transfer.cpp | Round-trip fixtures |
| E2 | Last-known export | content_identity.cpp; content_transfer.cpp | Missing-copy fixtures |
| E3 | Exact match proposals | content_transfer.cpp | Version candidate fixtures |
| E4 | Explicit candidate resolution | content_transfer.cpp | Ambiguity fixtures |
| E5 | Manifestless candidate hints | content_transfer.cpp | Manifestless fixtures |
| E6 | Recoverable unresolved drafts | 5fdfb1d; 683b5e8 | Draft fixtures |
| E7 | Separation from activation | db976d2; 5c631da | Activation refusal fixtures |
| E8 | Fresh import and checked update | 7dac0e5 | Update fixtures |
| F1 | Correction scope and execution protocol | content-identity-progress.md | Process |
| F2 | Traceability inventory | this checkpoint | Commit/test mapping incomplete |
| F3 | Failure injection and process exit | config.cpp; tests/common/content_profile.cpp | Native matrix pending |
| F4 | Permanent regression suites | tests/common/content_profile.cpp; tests/common/content_transfer.cpp | Both suites passed on Linux/Windows at ea82c0b; later fixtures pending |
| F5 | Platform matrix | CI 2430 on ea82c0b | Linux/Windows 262/262, 15 standalone engines and template passed; macOS skipped; later changes pending |
| F6 | Separate functional from mechanical correction | content-identity-progress.md | Formatting/tidy outstanding |
| F7 | Dependency gates | content-system.md | R2/R8 gates retained |
| F8 | Owner acceptance | content-system.md | Pending explicit approval |

### R1.6 bounded reference and target-local selection audit

Bound profile reference lists at 10000 entries both during parsing and
validation; bound embedded profile and migration inventories. Reject
embedded profile fields lacking an identity. Scope named selection
migration validation to its own target rather than allowing unrelated
target damage to prevent otherwise usable selection. Registry reference
removal continues to inspect all targets. Add regression assertions for
one-character migration identity, malformed embedded key and selection
with unrelated damaged evidence. Correct several isolated declaration
style findings opportunistically.

CI 2430 (ea82c0b) was running when reviewed: Docs, Engine list,
new engine template and eleven standalone engines passed; Linux and
Windows remained running, macOS and commits skipped. Code style failed
formatting and clang-tidy, including declaration and naming warnings.
CI 2435 (c3c4b26) queued. Earlier runs 2420-2427 were cancelled, not
verified. No new native test pass is claimed.

### R1.6 target-bound storage and portable authority audit

Add a target-aware persistent save deletion eligibility interface. It
requires a current main snapshot, matching target identity, a usable
retired profile in the derived management root, held target lifecycle
lock and unchanged retention evidence. Reopening invalidates eligibility.
No recursive deletion is performed. Existing lower-level observation
remains available but is not authority to delete. Target-aware imports
also reject mismatching configured engine/game identity where present.
Managed reference inspection refuses unsupported required metadata.
Add regressions for inactive/retired/reopened save eligibility and
configured game mismatch. Native verification pending; CI 2430 still
running, CI 2436 queued and intervening runs cancelled.

### Verified functional baseline: CI 2430

[CI 2430](https://github.com/Eldricos/Reluva3D/actions/runs/47462885983)
on ea82c0b24b2a75dc177131f5707fad0e956efc49 completed the following
functional jobs successfully:

| Job | Result |
|---|---|
| Linux (Vulkan, lavapipe), 145492460192 | 262/262 tests, 37.18 s |
| Windows (build and tests), 145492460055 | 262/262 tests, 69.07 s |
| All 15 standalone engines | Passed |
| New engine template | Passed |
| Engine list and Docs | Passed |
| Code style, 145492460028 | Failed formatting and clang-tidy |
| macOS (Metal), Commits | Skipped |

Both native logs explicitly report zero failures, including
common.unit.content_profile and common.unit.content_transfer.
This verifies the corrected receipt failure fixture, platform root
adapter, larger receipt fixture and managed reference integration
present at that commit. It does not verify later retirement,
reference lock aggregation, migration parsing corrections,
target-local selection or target-bound deletion review.

CI 2437 on b3cc001 and 2436 on 070499e were queued when checked.
CI 2431, 2433 and 2435 were cancelled. No macOS pass is claimed.

For the next acceptance review, use ea82c0b as the known functional
baseline, compare later source changes, and require a complete
native run at the proposed acceptance head. Do not treat the
overall failed workflow as green or weaken the style checks.
The outstanding functional scope is now primarily verification
of subsequent changes and review of explicit caller-coordination,
platform metadata and deletion eligibility limitations.

### Acceptance candidate stabilization

Resolve nine remaining multi-declarator directory iterator style findings
in profile and transfer code without changing enumeration semantics.
Refresh the existing branch-scoped formatting workflow to apply the
repository formatter and verify layout-only changes. The workflow
retains its non-forced publication and branch-head checks. Do not advance
the branch while the formatting job is publishing. Native verification
of the resulting candidate and full clang-tidy review remain required.
The last confirmed functional baseline remains ea82c0b.

### Acceptance candidate verification: CI 2442

[CI 2442](https://github.com/Eldricos/Reluva3D/actions/runs/47466017583)
on 82e4b26 passed Linux (job 145502892346) and Windows
(job 145502892378), both 262/262 tests. All 15 standalone engines,
the template and engine list passed. macOS and commit checks skipped.
The workflow failed formatting, two constexpr naming findings and
one Markdown multiple-blank-line finding.

[RMS formatting 2](https://github.com/Eldricos/Reluva3D/actions/runs/47466017799)
passed, reporting zero of 1393 files requiring formatting after
formatting and verification, and published 791adff. The subsequent
candidate correction renames the two reported constexpr variables
and removes consecutive blank lines in this ledger. No functional
change is intended. A fresh CI run is required for final evidence.

### R1 candidate acceptance report

[CI 2449](https://github.com/Eldricos/Reluva3D/actions/runs/47469747643)
on a9e82597629e1b63f62cb00066f5594d020929eb succeeded.
Linux job 145515178701 and Windows job 145515178590 each reported
262/262 tests passed. Code style job 145515178286 passed and reported
zero of 1393 files requiring formatting. All 15 standalone engines,
template, documentation and engine list passed. macOS and commit
checks were skipped. These results apply to the source candidate,
not future source changes.

#### Decision review by group

The original R1 owner register and traceability baseline govern the
following review. All 48 decisions remain accepted as design decisions.
Suite-level execution evidence is not proof of every individual
contract. The earlier provisional index remains a locator, not a
verified per-assertion attribution.

| Group | Candidate evidence | Residual review |
|---|---|---|
| A1-A8 | Registry, identity, allocation, migration and reference fixtures | A3 cross-game eligibility and access later; A8 real-data conversion conditional |
| B1-B8 | Managed INI, bounds, encoding, profile and draft fixtures | B3 capability semantics later; B5 effective official release later |
| C1-C8 | Config recovery, locking, failure injection, lifecycle fixtures | C7 platform metadata limits; C8 caller coordination |
| D1-D8 | Storage layout, protected paths, retention, copy and receipt fixtures | D2 complete source inventory integration; D3 alias policy; D5 deletion eligibility only; D8 runtime enforcement later |
| E1-E8 | Portable transfer, draft reservation, resolution and update fixtures | E3 compatibility and E5 fingerprints later; E7 authorization later |
| F1-F8 | Six correction batches, ledger, permanent tests and CI | F2 exact attribution incomplete; F5 macOS skip; F8 owner approval pending |

#### Residual limitations requiring review

- C7: no universal power-loss guarantee; Windows SACL and all
  filesystem-specific access metadata are not verified.
- C8: cooperating target locks do not exclude generic main or registry
  writers, external reference authorities or creation of new target
  directories. Callers must coordinate those operations.
- D2-D3: protected inventory completeness depends on supplied source
  inventory; operation-level containment is R5. Full Unicode filesystem
  equivalence and all legitimate platform aliases are not established.
- D5-D6: persistent save deletion is eligibility inspection only,
  not recursive deletion. Engine session authority and storage writer
  exclusion are caller responsibilities. Engine-specific save recognition
  and migration remain integration work.
- D8: temporary vanilla storage isolation is a shared contract;
  actual runtime enforcement remains engine integration.
- F2: provisional source and commit locators require exact per-decision
  fixture and commit attribution before claiming complete traceability.
- F5: macOS verification is unavailable in the executed CI matrix.
  A skip is not a pass. Owner must decide whether to defer it explicitly.

#### Later-package handoff

R2 owns discovery, metadata and registered source inventory integration.
R3 owns compatibility, effective release, dependency and eligibility
resolution. R4 owns authorized virtual resource access. R5 owns
operation-level write containment and engine resource limits. R6 owns
fingerprints, integrity and capability authorization. R7 owns remaining
mechanical and commit-history compliance. R8 owns final Phase 1
acceptance. Phase 2 owns the manager UI and explicit lifecycle workflows.
These assignments do not excuse unimplemented R1 shared contracts.

Disposition: passing candidate, not unconditional R1 acceptance.
Preserve the source checkpoint; review residual limitations and
complete exact traceability before requesting explicit closure.

### R1 decision-level fixture cross-reference

The following cross-reference uses the accepted R1 decision IDs and
the source candidate a9e8259. I denotes tests/common/content_identity.cpp;
P denotes tests/common/content_profile.cpp; T denotes testTransfer in
tests/common/content_transfer.cpp. Named fixture functions exist in
the candidate source. CI 2449 passed the native suites on Linux and
Windows. Fixture association is a review locator, not proof that
every assertion required by a decision was executed on both platforms.
Source file locators identify implementation at the pinned candidate;
short commit IDs identify known correction checkpoints, not necessarily
the first introduction of every contract.

| Decision | Implementation locator | Regression or process locator | Remaining scope / focus |
|---|---|---|---|
| A1 | content_identity.cpp; content_profile.cpp | I: testIdentity; P: testStoredProfiles | Stable identities |
| A2 | 004fa0a; 5c631da | I: testBoundedIdentityAllocation; P: testProfileLifecycle; T | Allocation/reservations |
| A3 | content_identity.cpp | I: testRegistryAssociations | R2/R3/R4 integration |
| A4 | content_identity.cpp | I: testRegistryFolderDiagnostics | R2 diagnostics |
| A5 | ea82c0b; c3c4b26 | I: testRegistryRemovalAndRelocation; T | Caller coordination |
| A6 | content_identity.cpp | I: testRegistryRemovalAndRelocation | R6 fingerprints |
| A7 | content_identity.cpp | I: testRegistryMetadata | R2 metadata integration |
| A8 | content_identity.cpp; 67028ec | I: testRegistryAssociations; P: testMigration | Conditional real-data conversion |
| B1 | config.cpp | P: testStrictConfig; testManagedEncoding | Managed INI |
| B2 | content_limits.h; 070499e | P: testManagedLimits; T | R2 manifest integration |
| B3 | config.cpp; b3cc001 | P: testStrictConfig; testRecoveryDomainValidation; T | R2/R3 capability semantics |
| B4 | content_names.h; config.cpp | P: testManagedEncoding; I: testIdentity | R2 name matching |
| B5 | content_profile.cpp; 070499e | P: testCheckedProfileActivation; testProfileLifecycle | R3 effective release |
| B6 | 5c631da; db976d2 | P: testStoredProfiles; testCheckedProfileActivation | Phase 2 launcher |
| B7 | 67028ec | P: testMigration | Phase 2 migration UI |
| B8 | 5fdfb1d; a6382d6 | P: testProfileLifecycle; T | Phase 2 lifecycle UI |
| C1 | config.cpp | P: testRecovery; testSaveTransaction | Previous generation |
| C2 | config.cpp | P: testSaveFaults; testGenerationFaults; testPreparationOwnership | Publication |
| C3 | f3bdc2a; 12a9885 | P: testProcessInterruption; testLockEntryReplacement; T | macOS pending |
| C4 | config.cpp | P: testExactSnapshot; testGenerationIdentity; testUnifiedDomainRevision | Revision checks |
| C5 | config.cpp | P: testRecoveryPreservation; testProfileDomainRecovery; I: testRegistryDomainRecovery | Phase 2 UI |
| C6 | config.cpp | P: testExceptionalRecovery; testRecoveryLimitsAndLateQuarantine; testOversizedPreviousGeneration | Phase 2 UI |
| C7 | bb4415b; config.cpp | P: testManagedPermissions; testWindowsManagedAccessSecurity; testExtendedMetadataRefusal | Platform limits |
| C8 | 683b5e8; 12a9885 | P: testStageRecoveryInterruption; testMigration; T | Caller coordination |
| D1 | f939e55 | P: testStorageLayout; testStorageRetention | Phase 2/R5 integration |
| D2 | content_storage.h | P: testStorageBoundary; testStoragePreparation | R2/R5 inventory |
| D3 | content_storage.h | P: testStorageBoundary; I: testRegistryFolderDiagnostics | Alias limits |
| D4 | content_storage.h | P: testStorageLayout | Engine namespaces |
| D5 | a6382d6; b3cc001 | P: testStorageRetention; testProfileLifecycle | Deletion eligibility only |
| D6 | a499c33; 7dac0e5 | P: testStorageRetention | Engine recognition |
| D7 | content_storage.h | P: testStorageLayout; testStorageRetention | Runtime cleanup |
| D8 | content_profile.cpp; content_storage.h | P: testCheckedProfileActivation; testStorageLayout | Runtime enforcement |
| E1 | content_transfer.cpp | T | Later feature fields |
| E2 | content_identity.cpp; content_transfer.cpp | T; I: testRegistryMetadata | Last-known metadata |
| E3 | content_transfer.cpp | T | R3 compatibility |
| E4 | content_transfer.cpp | T | Explicit resolution |
| E5 | content_transfer.cpp | T | R6 fingerprints |
| E6 | 5fdfb1d; 683b5e8 | T | Draft lifecycle |
| E7 | db976d2; 5c631da | T; P: testCheckedProfileActivation | R3/R6 authorization |
| E8 | 7dac0e5; b3cc001 | T; P: testProfileLifecycle | Explicit update |
| F1 | content-identity-progress.md | Correction checkpoints | Process |
| F2 | content-system.md; this index | 48 rows | Exact historical commit attribution incomplete |
| F3 | config.cpp | P: testSaveFaults; testPartialWritesAndPreservation; testStageRecoveryFailures | Failure injection |
| F4 | tests/common/content_identity.cpp; content_profile.cpp; content_transfer.cpp | I/P/T suites | Permanent regression |
| F5 | a9e8259; CI 2449 | 262/262 Linux and Windows | macOS skipped |
| F6 | a9e8259 | CI 2449 style and functional jobs | R7 remaining compliance |
| F7 | content-system.md | Later-package handoff | R2/R8 gates |
| F8 | 5fe7489 | Acceptance report | Owner approval pending |

All 48 rows now have named regression or process locators. Exact
historical introduction commits and assertion-level coverage remain
to be audited where source-only locators or the combined transfer
fixture are used. No additional platform pass is claimed.

### R1 Group E assertion-level review

Evidence is pinned to a9e8259, tests/common/content_transfer.cpp,
testTransfer. CI 2449 ran common.unit.content_transfer (test 95),
content_identity (96) and content_profile (99) successfully on both
Linux and Windows. Line ranges below refer to the pinned source,
not this documentation revision.

| Decision | Assertions in transfer fixture | Direct evidence and remaining gap |
|---|---|---|
| E1 | 29-31, 44-52, 59-62, 348-355 | Ordered references, native index, metadata round trip, official choices, malformed input refusal. No direct serialized exclusion assertion for all forbidden fields. |
| E2 | 29-31, 44-52 | Manifestless identity and manually marked last-known flag round trip. Does not establish export from a missing registry copy; inspect identity fixture and export implementation. |
| E3 | 33-43, 54-64 | Exact-version candidates exclude newer copy; wrong game, differing version and missing catalog refused. R3 override policy remains later. |
| E4 | 33-43, 54-62, 303-306 | Ambiguous candidates and explicit complete resolution; empty or duplicate selection refused; checked update does not activate. Unique proposal and explicit UI confirmation not directly established here. |
| E5 | 35-41, 58-60 | Manifestless reference has no exact package candidate; explicit local selection succeeds. Hint ranking and fingerprints not demonstrated. |
| E6 | 79-103, 109-145, 224-275, 339-346 | Unresolved persistence, failed and interrupted writes, recovery, reservation, dispositions, unfinished selection refusal, completion and damaged draft refusal. |
| E7 | 54-64, 146-161, 250-273, 303-324, 326-336 | Game and target authority, unfinished selection refusal, explicit persistence without activation, retired update refusal. Executable/network authorization and trusted status remain later integration. |
| E8 | 62, 215-222, 266-288, 290-324 | Fresh identity, reservation, retry, stale update refusal, unchanged revision on failure, same identity/name and new revision on success, rename preserved on retry. |

Known correction checkpoints: 5fdfb1d (draft disposition), 683b5e8
(completion revision), 004fa0a (reservation occupancy), db976d2
(selection guard), 5c631da (target-bound import), 7dac0e5 (checked
update), 67028ec (completion and retirement interaction), b3cc001
(target game authority). These are correction locators, not a claim
of exhaustive historical attribution.

E2, E4 and E5 require additional source/fixture review before complete
R1 coverage can be claimed. E1 forbidden-field exclusion also needs
review. No new functional defect is established by a missing direct
assertion alone. Do not weaken the acceptance gate or add unrelated
features to close these evidence gaps.

### R1 Groups A and B assertion-level review

Pinned source a9e8259; I denotes tests/common/content_identity.cpp,
P denotes tests/common/content_profile.cpp, T denotes
tests/common/content_transfer.cpp. CI 2449 passed these suites on
Linux and Windows. Ranges identify observed assertions, not
exhaustive contract proof.

| Decision | Fixture ranges | Direct evidence and remaining scope |
|---|---|---|
| A1 | I 54-69, 248-266; P 2674-2688 | Target rename, distinct copies, profile rename and stable IDs |
| A2 | I 15-51; P 2629-2633, 2674-2677; T 218-222 | Collision retries, exhaustion, unchanged output, duplicate and reservation occupancy |
| A3 | I 159-197 | Schema migration, explicit association, one copy ID across games; R2-R4 integration |
| A4 | I 200-234, 248-261 | Available/missing/unsafe diagnostics and folder identity; inaccessible and alias platform coverage not exhaustive |
| A5 | I 104-132, 220-234; T 164-214 | Retained missing records, reference refusal, explicit removal without source deletion; caller coordination |
| A6 | I 114-132, 258-267 | Metadata difference confirmation, stale observation refusal and identity retention; R6 fingerprints |
| A7 | I 135-156 | Package change confirmation, stale metadata refusal and retained ID |
| A8 | I 159-197; P 2740-2754, 2851-2862 | Registry schema conversion, embedded migration and preserved legacy record; real-data conversion conditional |
| B1 | P 116-183 | Strict managed INI, round trip and recovery |
| B2 | P 186-207 | Configurable byte limits, failed oversized save and bounded recovery; per-format ceilings and reference bounds need separate evidence |
| B3 | P 116-150, 153-183; I 191-194; T 348-355 | Malformed refusal, ordinary extension preservation and unchanged output; required feature semantics later |
| B4 | P 124-131, 153-183, 2692-2693 | UTF-8 and lossless managed values, unsafe identity rejection; host path equivalence limits |
| B5 | P 2650-2662, 2697-2713 | All five selection states, temporary vanilla retains official choices and saved selection; R3 effective release |
| B6 | P 2133-2157, 2674-2708, 2755-2765 | Checked dedicated profile reference, stale revision refusal and no activation before migration completion |
| B7 | P 2740-2826, 2851-2890 | Explicit mapping, reservation, retain/reopen, retry, preserved legacy and unrelated settings, stale main refusal |
| B8 | P 2162-2171, 2767-2849; T 224-275 | Inactive/retired/incomplete/blocked distinctions, explicit disposition and incomplete selection refusal |

Known correction checkpoints include 004fa0a (occupancy), 5c631da
(target authority), 643a9d5 (checked rename/duplicate), c2f69fe
(inventory), 67028ec (migration interactions), ea82c0b and c3c4b26
(reference removal), a6382d6 (retirement), and 070499e (reference
bounds). Historical attribution of earlier registry and config
implementation remains incomplete.

#### Group E source follow-up

At a9e8259, exportContentProfileWithRegistry explicitly supplements
missing catalog entries from associated registry records, preserves
package/version/name evidence and marks lastKnown. E2 therefore has
direct implementation evidence, but the transfer fixture does not
exercise this fallback. proposePortableMatches explicitly distinguishes
zero, one and multiple exact candidates; E4 unique proposal exists
in source but lacks direct fixture assertion. E5 manifestless proposal
currently only reports kManifestless with no candidates; explicit
import accepts a compatible selected copy. Hint-based proposal
generation is not implemented in this function. Determine whether
the accepted R1.5 scope requires it now rather than treating all
hint matching as R6 fingerprint work. E1 exclusion review remains open.

### R1 Groups C and D assertion-level review

Pinned source a9e8259, tests/common/content_profile.cpp (P).
CI 2449 passed the containing suite on Linux and Windows. Conditional
native security assertions are platform-specific; macOS remains
unverified. The following ranges are evidence locators, not proof
of arbitrary filesystem or power-loss behaviour.

| Decision | Fixture ranges | Direct evidence and remaining scope |
|---|---|---|
| C1 | P 357-443, 2070-2126 | Previous committed generation and recovery contents checked after faults |
| C2 | P 210-304, 357-443, 1980-2067 | Preparation ownership, malformed intent refusal, publication states and retry-safe reconciliation |
| C3 | P 794-825, 1238-1272, 2148-2153 | Process interruption releases OS lock; replacement and contention refusal; macOS pending |
| C4 | P 329-346, 448-471, 1794-1819 | Exact snapshots, fresh generation and domain revision on restoration |
| C5 | P 474-503, 1905-1940, 2722-2733 | Inspection-bound recovery, preservation and domain validation |
| C6 | P 506-597, 1822-1869 | Fresh creation, oversized quarantine, unsafe entry refusal and backup limits |
| C7 | P 639-692, 1082-1107, 1309-1657, 1943-1973 | Partial writes, access metadata checks, POSIX and Windows security; no universal durability |
| C8 | P 794-825, 828-1078, 1115-1183, 2740-2826; T 139-275 | Interrupted intent and staging preservation, unrelated bytes retained, migration/import reservations; caller coordination |
| D1 | P 2239-2241, 2600-2618 | Preference roots and typed paths; platform adapter at f939e55 |
| D2 | P 2177-2219, 2279 | Protected source overlap and preparation refusal; complete source inventory integration later |
| D3 | P 2177-2195, 2584-2587, 2616 | Traversal, alias and unsafe entry rejection; legitimate alias coverage not exhaustive |
| D4 | P 2608-2616 | Distinct compatibility namespaces; engine chooses semantic namespace |
| D5 | P 2254-2279, 2629-2633, 2683-2686 | Retention observation, explicit retirement eligibility, duplicate and rename identity; physical deletion not implemented |
| D6 | P 2333-2597 | Non-overwriting publication, private output, exact evidence, interrupted receipts, changed source and substitution refusal; engine recognition later |
| D7 | P 2198-2232, 2600-2618 | Separate storage purposes and lifetime classification; actual cleanup enforcement later |
| D8 | P 2220-2232, 2608-2615, 2650-2662 | Temporary save isolation and saved choice preservation; runtime enforcement later |

The save fault fixture at P 364-400 enumerates eleven fault points,
including serialization, intent, primary, backup, finalization,
temporary creation/write/sync/readback, replacement and directory
sync. P 404-443 exercises six fault points across three generations
(18 cases), checking reconciliation and exact primary/backup values.
These are synthetic fault tests, not actual power-loss tests.
Process interruption at P 794-825 separately covers intent, primary
and backup boundaries. The Windows access-security fixture and
POSIX permission branches must not be represented as having run
identically on both platforms.

Storage correction checkpoints: f939e55 (roots and retention),
a6382d6 and b3cc001 (retirement and deletion eligibility),
bb4415b (Windows private save output), 717120b (incomplete output
inspection), 0443b29 (path index), 9464251 (nested publication),
c975db6 (directory identity), c1ff155 (receipt binding),
806939c (receipt reconciliation), a499c33 (receipt bounds).
Lifecycle coordination checkpoints: f3bdc2a and 12a9885.
Earlier config implementation commit attribution remains open.

No new functional defect is established by this fixture review.
C7 filesystem limits, C8 external coordination, D2-D3 inventory
and alias limits, D5 deletion scope and D8 runtime enforcement
remain explicit acceptance review items. Group F and the Group E
evidence gaps remain open.

### R1 Group F review and consolidated closure checklist

The governing R1 owner review (not the earlier Phase 1 Group F)
defines eight process and acceptance decisions. Review disposition:

| Decision | Evidence | Remaining obligation |
|---|---|---|
| F1 | R1.1-R1.6 ledger checkpoints and focused correction commits | Finish identified corrections |
| F2 | 48-row fixture index and Groups A-E assertion ranges | Earlier historical commit attribution and exact coverage gaps |
| F3 | P 357-443, 639-692, 794-825, 909-1078 | Synthetic failure matrix executed; no universal power-loss claim |
| F4 | CI 2449 identity, profile and transfer suites; T 250-275 | Add focused portable regressions below |
| F5 | CI 2449 Linux and Windows 262/262 each | macOS not verified; explicit owner disposition required |
| F6 | a9e8259 passing candidate and correction history | Correct E5 before closure; R7 mechanical work remains later |
| F7 | Governing R1 baseline and later-package handoff | Preserve boundaries; no R2 before acceptance |
| F8 | Candidate acceptance report at 5fe7489 | Corrections, traceability, residual review and explicit approval pending |

P and T refer to the pinned a9e8259 profile and transfer test sources.
All 48 decisions have now undergone a first evidence review. This is
not a declaration of complete verification or acceptance.

#### Consolidated correction and acceptance checklist

- E5: confirmed shared-contract gap. R1.5 step 3 expressly requires
  manifestless evidence hints and explicit confirmation. The current
  proposal returns kManifestless without candidates. Add conservative
  descriptive hints from compatible catalog entries without treating
  them as exact matches, selecting a slot or granting authorization.
  Native discovery hints and fingerprints remain R2/R6 respectively.
- E1: inspect portable metadata encoding and prohibited field handling;
  add exclusion regression and correct any confirmed defect. Do not
  claim arbitrary inert metadata is an authorization mechanism.
- E2: add missing-copy export regression using associated retained
  registry metadata and explicit lastKnown uncertainty.
- E4: add unique exact proposal regression and verify that explicit
  selection is still required.
- B2: finish per-format limit and reference-bound evidence review.
- F2: complete historical implementation attribution where earlier
  rows have only source locators; distinguish correction checkpoints
  from original implementation.
- F5: record platform-specific checks and obtain explicit macOS
  disposition; no skip is a pass.
- Reverify corrected source and documentation; retain existing
  regressions and report exact CI candidate.
- Present remaining filesystem, coordination, inventory, deletion
  and runtime limits for owner disposition, then request explicit
  R1 closure. No R2 or Phase 2 advancement.

The E5 correction is required by the existing accepted plan, not
a new design request. The exact descriptive matching rule remains
an implementation choice to document and test. No source changes
are made in this review commit.

### R1 portable transfer correction batch

E5 supplies exact display-name hints among engine/game-compatible
catalog entries in catalog order while retaining kManifestless.
Exact package matching and explicit selection remain unchanged.
E4 adds unique proposal and unconfirmed import regressions; E2 adds
registry fallback for a copy absent from the supplied catalog; E1
adds typed field exclusion and invalid metadata key checks.
Arbitrary inert metadata values are not a privacy scrubber.
Native hints and fingerprints remain R2/R6. New assertions await CI.

### R1 B2 format budget follow-up

Source inspection confirms registry load, backup inspection, transaction
reconciliation and quarantine use kRegistryIniLimit; dedicated profile
load, save, backup, reconciliation and quarantine use kProfileIniLimit;
portable and draft load/save/reconciliation use kPortableIniLimit.
The manifest constant is reserved for R2 manifest integration.
Profile list validation and parsing cap references at 10000; portable
validation and decoding cap mod and official counts at 10000.
Added actual-budget oversized strict-read regressions and portable
over-count write/proposal refusal with unchanged output. These do not
prove exact-limit acceptance or domain-specific oversized recovery
for every format. New tests await CI. Historical attribution remains
open; no change to metadata ceilings or engine resource budgets.

### R1 historical implementation checkpoints

The branch path histories for config.cpp, content_identity.cpp,
content_profile.cpp, content_storage.h and content_transfer.cpp
were inspected at df67a7c. The following commit IDs are actual
path-history entries with relevant commit subjects. They supplement
the pinned fixture index and recent correction checkpoints; they
are not an exhaustive diff-level proof of first introduction.

| Decision | Earlier implementation and correction checkpoints |
|---|---|
| A1 | 9b82d7041be2, 6c124079a19f, cc6597441da2 |
| A2 | a646ea0d50fa, 004fa0ab30cb |
| A3 | 0936b735e485 |
| A4 | e48b4195a140, 4ddd6a792206 |
| A5 | 0979f0c82350, aec811e6dd34, ea82c0b24b2a, c3c4b266f744 |
| A6 | aec811e6dd34 |
| A7 | 0979f0c82350, aec811e6dd34 |
| A8 | 0936b735e485, 1aad8c5f1c1f |
| B1 | 6bb4cc773433, 6c124079a19f |
| B2 | 48f402cc86bb, 699138c767cd, 070499e37355, df67a7c |
| B3 | 6bb4cc773433, cb2d5c11b4b7 |
| B4 | e4e152ff63e5, cc6597441da2 |
| B5 | 335f3a19c492, 56026ee68db2 |
| B6 | 6c124079a19f, 56026ee68db2 |
| B7 | 1aad8c5f1c1f, c4dc3eb1f5dc, 67028ecbf381 |
| B8 | 0f84574e22de, 618919ce4ecf, 5fdfb1d5a2a3 |
| C1 | b2b97ee551b4, 6674dc8b27dd |
| C2 | 2bbd65686c04, 91fb2694a534, 4979f83b5284 |
| C3 | dee4b6967909, 2a81c505ba80, f3bdc2ae31b1 |
| C4 | 5162f2b64beb, c3a8fccc4def, a47e1ba855be |
| C5 | 5725530a3abb, 911b927f25c7, a113393aae3e |
| C6 | 1415754311a2, 182b208c85ed, d154d56b91d4 |
| C7 | 6674dc8b27dd, 079ec7d7fc22, 11682d0aa259, f6148afea497 |
| C8 | 8f35aeb72524, 0016230a6caa, 9d2e3453a638, 62bf6104e37e |
| D1 | 1caa4400e620, f939e5518b1c |
| D2 | f367cd4bfdea, 8f2c6a4975ab |
| D3 | ea8999f66969, ecc15a35bff0, 98140bd6f4c1 |
| D4 | 1aad8c5f1c1f, 1caa4400e620 |
| D5 | 4fee0fe68f04, a6382d63f3a4, b3cc001bd40d |
| D6 | ef3742b4cce8, a4bb31696f8d, 2241454a29dc, bb4415b744ec |
| D7 | 1caa4400e620, 4fee0fe68f04 |
| D8 | 335f3a19c492, ea8999f66969 |
| E1 | c64f06b2f928, cb2d5c11b4b7, 0d8dc73805c1 |
| E2 | 0979f0c82350, 4554585c50c2, 0d8dc73805c1 |
| E3 | c64f06b2f928 |
| E4 | c64f06b2f928, 0d8dc73805c1 |
| E5 | c64f06b2f928, 0d8dc73805c1 |
| E6 | 37bd43a4d5ab, 9711b88294a5, db976d2d5582 |
| E7 | c64f06b2f928, 5c631dab6dcb, b3cc001bd40d |
| E8 | 84c303ac768c, e8077d3503ce, 683b5e85e253, 7dac0e59a72a |

Group F process evidence remains in the preceding Group F review.
This completes a historical locator pass for all 40 implementation
decisions. Exact historical diff verification remains outstanding.
The latest portable and budget regressions are not yet verified
by the earlier CI 2449 result. No acceptance status is upgraded.

### R1 historical diff verification: principal foundations

Inspected actual added source and test lines in ten historical
commits, supplementing the subject-based locator table.

| Commit | Decisions | Observed implementation and regression additions |
|---|---|---|
| 9b82d7041be2 | A1 | randomKey identity generation, target identity assignment, registry registration; 32-character ID and rename checks |
| a646ea0d50fa | A2 | shared allocateContentIdentity with occupancy callback; three-attempt success, sixteen-attempt exhaustion and unchanged output |
| 6bb4cc773433 | B1, B3 | strict bounded INI read and strict atomic serialization; malformed input refusal and retained loaded value |
| dee4b6967909 | C3 | LockFileEx and nonblocking flock; real native contention and release checks |
| 91fb2694a534 | C2 | PreparedAtomicFile and checked preparation before publication; generation fault outcomes and preparation failure without pending transaction |
| 1aad8c5f1c1f | B7, D4 | embedded migration writes dedicated profile before main save, preserves old record; explicit mapping and compatibility namespace checks |
| c4dc3eb1f5dc | B7, B8 | persistent reserved operation ID and evidence validation; interrupted migration retry preserves ID and rejects changed evidence |
| c64f06b2f928 | E1, E3, E4 | portable validation, compatibility and package matching; ordered export, round trip, exact candidate and wrong-game refusal |
| 37bd43a4d5ab | E6, E8 | revision-checked draft persistence and materialization; unresolved and stale refusal, fresh profile identity |
| 2241454a29dc | D6 | exclusive save destination reservation and explicit publication outcomes; successful converted output and repeat publication refusal |

These observations verify concrete historical changes, not the
entire contract at each old revision. Later corrections and the
pinned current-source fixture review remain necessary. The other
historical locator entries have not all received diff-level review.
No new execution evidence is claimed; CI for the recent portable
and metadata regression changes remains outstanding.

### R1 historical diff verification: remaining shared contracts

A second pass inspected actual added source and test lines in twenty
commits. The following supplements the ten foundation observations.

| Commit | Decisions | Observed additions |
|---|---|---|
| 0936b735e485 | A3, A8 | Schema 2 associations, associatedWith, associateGame and schema 1 fixture |
| 4ddd6a792206 | A4 | Native folder observation and available/missing/unsafe fixture |
| aec811e6dd34 | A5, A6 | Expected-record removal with reference callback and relocation inspection |
| 0979f0c82350 | A7 | Metadata reconciliation with explicit package change confirmation |
| 48f402cc86bb | B2 | Format-specific constants and bounded registry, profile, portable and mod_catalog manifest reads |
| e4e152ff63e5 | B4 | Managed encoding header, hex value decoding and padded/multiline fixtures |
| 335f3a19c492 | B5 | Selection state inspection, creation and duplicate identity checks |
| 56026ee68db2 | B6 | Checked active profile publication and stale revision refusal |
| b2b97ee551b4 | C1 | Recoverable save and backup APIs, stale registry and generation fixtures |
| 5162f2b64beb | C4, C5 | Fresh generation and domain recovery inspection/confirmation |
| 5725530a3abb | C5 | Explicit preservation of observed primary bytes and sync |
| 1415754311a2 | C6 | Native quarantine identity, oversized observation and fresh preparation |
| 11682d0aa259 | C7 | Windows security descriptor checks and quarantine mutation outcomes |
| 8f35aeb72524 | C8 | Versioned transaction intent and temporary write/sync faults; unrelated journal preservation |
| 1caa4400e620 | D1, D4, D8 | Typed management and writable paths, vanilla and compatibility fixtures |
| f367cd4bfdea | D2 | Directory observation and protected overlap checks |
| ecc15a35bff0 | D3 | Platform-specific prefix and missing alias fixture; source change requires further inspection |
| 4fee0fe68f04 | D5, D7 | Cleanup and save-copy preflight, persistent saves and live cache refusal |
| ea8999f66969 | D8 | Temporary purpose names and swapped path refusal |
| 4554585c50c2 | E2, E4 | Registry fallback, lastKnown flag and proposal classification |

Correction to the B2 follow-up: 48f402cc86bb already applied the
manifest limit to mod_catalog.cpp. R2 discovery integration is
still later, but the existing manifest reader is not merely a
reserved constant. Current reader enforcement should be checked
before claiming final coverage.

The tool call budget ended this batch after twenty successful
historical fetches. E5 and E7 historical diff follow-up remains,
as does the specific D3 source change inspection. These are
selected diff observations rather than exhaustive historical proof.
No functional changes or new CI execution evidence in this batch.

### R1 historical traceability closure pass

The remaining selected historical source diffs were inspected:

| Decision | Commit | Concrete evidence |
|---|---|---|
| D3 | ecc15a35bff0, 98140bd6f4c1 | Windows ordinal comparison, macOS ASCII folding for missing suffixes, portable relative component validation and traversal/backslash refusal |
| E5 | 0d8dc73805c1 | Compatible exact display-name hints retain manifestless state; single/multiple hints and incompatible exclusion fixtures |
| E7 | 5c631dab6dcb, b3cc001bd40d | Main snapshot and target identity checks, migration and selected reservation conflicts, engine/game authority, stale and wrong-game refusal |

All forty A-E decisions now have selected historical diff evidence
in addition to the current-source and fixture index. This is not
an exhaustive audit of every historical change. Group F remains
process evidence and acceptance gating rather than functional code.

Current mod_catalog.cpp readManifest resolves the absolute path
and calls readContentFile(absolute, kManifestIniLimit, bytes).
This confirms existing reader enforcement at the reviewed head.
Corrected the portable field exclusion test to use its own named
budget instead of the numerically identical dedicated profile limit.

Remaining closure gates: execute the recent transfer and budget
regressions, resolve any CI failures, record final candidate
platform/style evidence, obtain explicit macOS and residual-risk
disposition and owner acceptance. No R2 work or acceptance claim.

### R1 final candidate regression preflight

CI run 47478087519 was queued when inspected; no new execution
evidence. Static preflight strengthens B2 tests with valid INI
at the exact byte ceiling followed by a one-byte append and
unchanged loaded value on refusal. Binary streams avoid Windows
newline translation. The official count fixture now uses unique
valid IDs and checks 10000 accepted versus 10001 refused, avoiding
a duplicate-ID confound. These are generic strict-reader and
portable proposal boundary tests, not per-domain recovery proof.
No production changes. Await CI before claiming execution.

### R1 candidate CI 47478268896

At 9a960212ae312739a3334e268a827a93a1b7561d, Windows and Linux
build/test jobs succeeded, as did docs, engine list, template and
all fourteen executed standalone engine jobs. macOS and commits
were skipped. Code style failed: one of 1393 files needs formatting
(tests/common/content_transfer.cpp, 169 lines), and five clang-tidy
findings in content_profile.cpp (three isolate-declaration, two
constexpr naming). Member splitting, comments and license checks
reported zero findings. Corrected the five reported tidy findings
and requested the existing guarded formatter workflow by updating
its trigger comment. Formatter publication and subsequent CI remain
unverified. No production behavior changes.

### R1 formatting publication and current CI gate

RMS formatting run 47481568907 passed on c17f97d6409b. Its guarded
publication produced commit 9d8ba2bd669e on the development branch,
changing only tests/common/content_transfer.cpp (three changed lines).
The corresponding CI run 47481568872 was still in progress at review.
Its code-style job failed solely because content_transfer.cpp required
formatting; docs, Linux and the completed engine jobs passed, while
Windows and several engine jobs were still running. The earlier CI
47478268896 failed code style for that formatting issue and five
clang-tidy findings in content_profile.cpp; the latter are absent
from the newer style log after the readability corrections.

The automatic formatter commit has no verified CI run of its own yet.
Do not infer that the latest branch head is fully green from checks
run against its parent. The R1 acceptance gate remains open, including
macOS, privileged Windows security, persistence verification and
owner acceptance. No production behavior change is claimed here.

### R1 verified candidate and exit audit

[CI run 47482816030](https://github.com/Eldricos/Reluva3D/actions/runs/47482816030)
passed on c9754a781c1319e823ee126ecf22a62cc6d6d6dc.
Windows job 145557490933 and Linux job 145557491280 each passed
262/262 CTest suites, including content identity, profile and transfer.
Code style job 145557491238 passed formatting (zero of 1393 files),
changed-file tidy, member splitting, comments and license checks.
Docs, engine list, template and all 15 standalone engine jobs passed.
Total: 21 successful jobs, two skipped (macOS and commits).

| Batch | Exit audit disposition |
|---|---|
| R1.1 | Linux and Windows regression evidence current; native macOS and privileged metadata limits remain open |
| R1.2 | Identity and registry regression suite passed; external reference and discovery integration remain later obligations |
| R1.3 | Profile lifecycle and migration suite passed; caller coordination limitations remain |
| R1.4 | Shared storage and retention fixtures passed within the profile suite; runtime containment and deletion authority remain separate |
| R1.5 | Transfer suite passed including recent count and hint fixtures; no runtime authorization inferred |
| R1.6 | Selected historical diff and fixture audit recorded; final platform and owner gates remain open |

This is suite-level evidence, not exhaustive per-assertion proof.
The earlier E5 hints, E1 exclusion, E2 retained metadata, E4 unique
proposal and B2 budget correction checklist has implementation and
current Linux/Windows suite evidence. Exact per-domain recovery
coverage and exhaustive historical attribution are not established.

The build logs also expose nonfatal RMS warnings: deprecated u8path
in content_identity.cpp on both platforms and omitted aggregate
initializers in content_profile.cpp and content_transfer.cpp tests
on Linux. Track these as focused cleanup rather than suppressing
diagnostics or treating the successful build as warning-free.

Remaining acceptance work: review these warnings, native macOS
verification, privileged Windows SACL disposition, residual filesystem
and cooperating-writer limits, and explicit owner approval. Commit
history checks were skipped; do not describe them as passing.
No R2 or Phase 2 work is authorized.

### R1 compiler diagnostics and Unicode regression

Corrected the five RMS warning locations identified in CI
47482816030. Commits 24d3e8c and c12c88e explicitly initialize
the omitted draft reservation, completion and profile revision
fields without changing fixture values. Commit 25a393b replaces
deprecated u8path with C++20 UTF-8 path construction, retaining
the registry decoder's filesystem error handling.

Commit 53bdbca adds a native Unicode folder round-trip fixture
covering registration, persistence, reload and stable identity.
This strengthens A1, A4, F4 and F5 evidence once executed.
No warning suppression or acceptance relaxation is introduced.
Build, formatting, tidy and regression execution for these changes
remain pending. The prior passing CI applies only to its tested
commit. macOS and privileged Windows security disposition remain
open; no R2 work is authorized.

### R1 owner disposition register

The governing plan's acceptance gate is reconciled with the verified
candidate c9754a7. Earlier checkpoints remain historical evidence.
The warning cleanup and Unicode regression through 7171b51 were
queued in CI 47485354398 when inspected, not verified.

| Gate | Evidence and proposed disposition | Status |
|---|---|---|
| F5 native macOS | Obtain native build and regression results; otherwise seek explicit deferral with no macOS support claim | Open |
| C7 privileged Windows security | Owner/group/DACL checks have native suite evidence; SACL preservation is not established. Require privileged verification or explicitly limit the supported metadata contract | Open |
| C2/C7 durability | Generation preparation, synchronization and interruption regressions have suite evidence; no universal power-loss guarantee | Owner review |
| C3/C8 coordination | Require trusted management directories and cooperating writers; external authorities and cross-file operations need caller coordination | Owner review |
| D2/D3 inventory and aliases | Require complete supplied inventory; discovery integration R2 and operation-level containment R5; full filesystem Unicode equivalence not established | Owner review |
| D5/D6/D8 lifecycle | Eligibility inspection only, no recursive deletion; engine session authority and runtime enforcement remain later obligations | Owner review |
| F2 traceability | Selected historical diffs and current fixture index available; exhaustive per-assertion attribution not established | Review |
| F6 compliance | Current style and docs passed at c9754a7; commit checks skipped, remaining history compliance R7 | Review |
| F8 closure | Explicit owner acceptance after required corrections and verification or agreed limitations | Open |

These are proposed dispositions, not owner decisions. Do not close
R1 by treating a skip as a pass, by assuming acceptance of a
limitation, or by assigning an unimplemented shared contract to a
later package. The next candidate must include the warning fixes
and Unicode regression and pass its own checks.

### R1 domain-specific oversized recovery regressions

Commits 196d5c7 and 2b4ae9f extend the profile and registry domain
recovery fixtures. Each resizes a recovered primary to its domain
byte ceiling plus one, checks load refusal and retained in-memory
state, inspects oversized quarantine evidence, and checks committed
quarantine and preserved file size. This supplements generic exact
byte boundary coverage for B2 and domain recovery coverage for C6.
File size preservation is not a content digest or power-loss proof.
Portable draft recovery and other domain-specific boundary evidence
remain separate review items.

CI 47485547974 on the preceding head was queued at inspection.
The new tests are published but not yet executed. The last verified
candidate remains c9754a7; no acceptance or platform gate is changed.

### R1 portable and draft byte boundary regressions

Commit f5e5dc5 extends the transfer fixture with oversized portable
and persistent draft files at kPortableIniLimit plus one. Assertions
cover read and overwrite refusal, unchanged loaded state and file
size, blocked draft inventory, unusable primary and conservative
profile-use checks. The existing malformed draft and portable schema
regressions remain. This adds B2, C6 and F4 domain evidence once
executed; it does not introduce draft quarantine or automatic repair.

Together with 196d5c7 and 2b4ae9f, the new fixtures exercise profile,
registry, portable and draft domain entry points rather than only
the generic reader. Manifest discovery integration remains R2.
Exact-limit domain acceptance, backup-specific oversized behavior
and exact evidence bytes are not established by these new assertions.
CI 47485749837 was queued at inspection. No new execution result
or acceptance disposition is claimed.

### R1 oversized backup evidence regression

Commit f0ad2b2 extends the existing oversized previous-generation
fixture. After a refused publication, inspect the backup explicitly,
confirm quarantine, verify removal from the original backup path,
compare all 129 preserved bytes, and reload the unchanged primary.
This is a bounded synthetic C2/C6/F4 regression, not a universal
oversized-file digest guarantee. Domain-specific backup matrices,
native security verification and execution of the new fixture remain
open. No production behavior or acceptance gate changes.

### R1 previous-generation domain coverage and source correction

Commit ff1eea6 corrects the generic backup fixture's selector to
the declared ConfigRecoveryFile::kPrevious enumerator. Commits
15291fc and 2bf4123 extend registry and profile domain fixtures
with oversized previous-generation inspection, explicit quarantine,
preserved size and continued primary readability. These supplement
the primary-generation tests for B2/C6/F4. They are not executed
evidence. CI 47486461105 and preceding candidate runs were queued
at inspection; c9754a7 remains the last verified baseline.

R1 closure still requires current candidate verification, native
macOS and privileged Windows security disposition, residual owner
review and explicit approval. Do not interpret the accumulated
unexecuted fixtures as a passing acceptance matrix.

### R1 native verification dispatch readiness

Commit 6f6a8fc adds an opt-in verify_macos boolean to the existing
CI workflow dispatch. Automatic push and pull request macOS jobs
remain disabled because runner allocation previously failed.
An authorized operator can select the content-mod-system branch
in Actions, CI, Run workflow and enable verify_macos when runner
access is available. This does not provision a runner or waive
native verification; no dispatch was initiated in this round.

CI 47486817781 on f51cdfa was queued at inspection. A fresh local
git ls-remote attempt failed DNS resolution, and no checkout or
clang-format executable was available in the current container.
The latest candidate remains unverified. Preserve c9754a7 as the
last verified baseline. Prioritize current candidate execution and
owner disposition rather than accumulating unverified fixtures.

### R1 recovery fixture state sentinels

Commits 075f3fa, 0ba076c and 662033b make the metadata limit
header dependency explicit in the three regression suites.
Commit 4008fe1 publishes a nonempty registry generation after
recovery and checks the retained record across backup quarantine
and oversized primary refusal. Commit 172acc6 publishes a changed
profile name and checks its revision across the same boundaries.
The changed generations avoid relying on a no-op save to produce
a previous generation. These are fixture improvements, not new
production recovery semantics.

Oversized quarantine checks object identity and size, unlike
bounded quarantine which additionally verifies observed bytes.
The synthetic 129-byte fixture compares preserved bytes externally;
it does not imply an unbounded production digest guarantee.
CI 47487398301 on 662033b was queued at inspection. Current
candidate execution and owner dispositions remain outstanding.

### R1 draft previous-generation reference refusal

Commit 7fe8e4f extends the transfer regression after draft
reconciliation. An oversized previous generation must fail
draft reference inspection and combined profile/draft inspection,
retain the caller's existing reference result and leave the
oversized evidence in place. The fixture restores its saved
previous generation and verifies reference inspection succeeds
again. Fixture restoration is not a production recovery API.
This supplements B2, C6, C8 and F4 evidence once executed.

CI 47487490307 on 5c0ffaf was queued at inspection. No current
candidate pass or owner disposition is claimed.

### R1 reference and quarantine postconditions

Commits 696d9f8 and 9c05a08 strengthen draft and profile
reference inspection on oversized previous generations.
The combined reference scan preserves both true and false caller
sentinels on failure; draft reference identity and profile reference
count are checked. Fixture restoration permits inspection again.

Commits c57554b and 00d2ac1 require the original primary and
previous paths to be absent after committed oversized quarantine.
Preserved size and retained state checks remain. The profile
reference fixture uses an explicit absolute path for path resolution.
These are B2/C6/C8/F4 regression improvements, not production
changes or new execution evidence.

CI 47487722458 on 9c05a08 was queued at inspection.
The verified baseline remains c9754a7. Do not infer current
candidate success or owner acceptance from these additions.

### R1 current candidate Windows failure

CI 47487979008 on 3dc89b2 completed. Linux, code style, docs,
engine list, template and standalone engines passed. Windows
built successfully and passed 261 of 262 suites, including
identity and transfer. Job 145573953145 reports content_profile
exception 0xc0000409 without a failing assertion or case name.
macOS and commit checks were skipped.

Commit a79768c uses extended Windows paths for quarantine
evidence reads and size checks in profile fixtures. This addresses
a plausible legacy path-length failure, not a proven root cause.
Require a new Windows run; if it fails, isolate the failing case
with case-level diagnostics before further speculative changes.
No production recovery contract or acceptance gate is changed.

### R1 native failure isolation tooling

Commits 8a9ed97 and 1d75763 flush active case names before
fixture setup, support exact --case= selection and reject
unmatched or empty selectors. Commit aab7d2e reports fixture
setup/cleanup errors and catches ordinary C++ case exceptions
as test failures. Native fail-fast termination is not caught.
These shared test-runner changes require compilation and execution
verification; they do not change production persistence behavior.

For focused reproduction, select common.unit.content_profile
and pass "--case=oversized previous generation" (or the actual
case identified by the failing log). Keep full-suite CI as the
acceptance gate; focused execution is diagnostic only.

CI 47538373357 on 1d75763 was queued at inspection. The Windows
exception in 47487979008 remains unresolved pending new evidence.
No platform or owner acceptance is inferred.

### R1 Windows diagnostic artifact retention

Commit 4f889b8 retains CTest temporary logs as the
windows-test-diagnostics artifact on Windows job failure.
The existing full-suite test step remains unchanged.
This supplements case-level logging and does not establish
a successful native verification result.

At inspection, CI 47538094688 on a79768c was in progress;
47538469547 on 865a3a4 was queued. The last completed
candidate evidence remains 47487979008, with one Windows
suite exception. Further corrections require new evidence.

### R1 isolated diagnostic logic smoke check

An isolated C++20 harness reproducing the new case selection,
fixture setup/cleanup and exception reporting logic compiled
with GCC using -Wall -Wextra -Werror. Five scenarios passed:
valid selection, empty selection, unknown selection, selected
throwing case and continuation after a throwing case with an
overall nonzero exit. This is extracted-logic evidence only,
not a build of the repository runner or Windows verification.

Local git ls-remote failed DNS resolution for github.com;
clang-format was not available. CI 47538094688 remained in
progress and 47538773179 was queued at inspection. The
Windows profile exception and full candidate verification
remain open.

### R1 verified post-regression candidate

CI 47544563991 on 688009c completed successfully: 21 jobs
passed, macOS and Commits skipped. Windows job 145750161015
and Linux job 145750160881 reported zero failures out of
262 CTest entries, including content identity, profile and
transfer. Code style job 145750160677 reported zero of 1393
files needing formatting. Docs, template and all 15 standalone
engine jobs passed.

Formatting run 47539254580 published 8a746c0. Earlier CI
47539254604 executed all 52 profile cases without functional
assertion failures, but strict post-case cleanup introduced
failures in profile domain quarantine and Windows msvcrt
fixtures. Commit 688009c restored best-effort cleanup with
case-specific warnings, retaining fatal setup errors and
exception reporting. The cleanup limitations are not resolved
by the green result. Commit 9a7fe5d aligns the header contract.

The original Windows profile process exception did not recur.
This is verified candidate evidence, not proof of its precise
root cause or universal filesystem behavior. Native macOS,
privileged Windows metadata, remaining owner dispositions
and final R1 acceptance remain open.

### R1 final acceptance review candidate

The governing gate was refreshed in 9bcedc1 against verified
688009c. The 48 accepted design decisions remain the baseline;
the selected A1-E8 source and fixture index and F1-F8 process
evidence remain the traceability record. Green suite execution
does not independently prove every assertion or platform case.

| Disposition | Proposed closure condition |
|---|---|
| F5 macOS | Native CI or explicit owner deferral without a macOS support claim |
| C7 Windows metadata | Privileged SACL verification or explicit supported-metadata limitation |
| C2/C7 durability | Accept bounded tested interruption behavior, not universal power-loss guarantees |
| C3/C8 coordination | Accept trusted directories, cooperating writers and caller coordination contract |
| D2/D3 inventory | Accept complete supplied inventory requirement and unresolved full Unicode equivalence; preserve R2/R5 obligations |
| D5/D6/D8 lifecycle | Accept eligibility-only shared contract; preserve engine authority and runtime enforcement obligations |
| F2 evidence | Review selected decision-level evidence; no exhaustive assertion attribution claim |
| F6 compliance | Accept current mechanical evidence; retain commit-history compliance in R7 |
| F8 closure | Explicit owner approval after all preceding dispositions |

Native macOS dispatch is prepared but the available repository
connector has no workflow-dispatch action. An authorized operator
must use CI Run workflow on common/content-mod-system with
verify_macos enabled. No attempt or successful macOS result is
claimed. No owner disposition has been inferred from approval to
perform this audit. R1 remains open.

### R1 current fixture registration audit

At verified 688009c, the three permanent suites register 63
cases: identity 10, profile 52, transfer 1. All three suites
passed on Linux and Windows in CI 47544563991. The physical
alias case conditionally returns if symlink creation fails;
suite success does not establish execution of that branch.

The current source registration was checked against the prior
decision index. Use function names rather than historical line
numbers when locating fixtures after subsequent edits.

| Decisions | Current registered fixture anchors |
|---|---|
| A1-A4 | testIdentity, testBoundedIdentityAllocation, testRegistryAssociations, testRegistryFolderDiagnostics, testRegistryUnicodeFolder |
| A5-A8 | testRegistryRemovalAndRelocation, testRegistryMetadata, testRegistryAssociations, testMigration |
| B1-B4 | testStrictConfig, testManagedLimits, testManagedEncoding, testRecoveryDomainValidation, testTransfer |
| B5-B8 | testCheckedProfileActivation, testStoredProfiles, testProfileLifecycle, testMigration, testTransfer |
| C1-C4 | testRecovery, testSaveTransaction, testSaveFaults, testGenerationFaults, testProcessInterruption, testLockEntryReplacement, testExactSnapshot, testUnifiedDomainRevision |
| C5-C8 | testProfileDomainRecovery, testRegistryDomainRecovery, testRecoveryLimitsAndLateQuarantine, testOversizedPreviousGeneration, testWindowsManagedAccessSecurity, testExtendedMetadataRefusal, testStageRecoveryInterruption |
| D1-D4 | testStorageLayout, testStorageBoundary, testStoragePreparation, testRegistryFolderDiagnostics |
| D5-D8 | testStorageRetention, testProfileLifecycle, testCheckedProfileActivation, testStorageLayout |
| E1-E8 | testTransfer, testRegistryMetadata, testProfileLifecycle, testCheckedProfileActivation |
| F1-F8 | Correction ledger, decision index, registered failure fixtures, CI 47544563991, governing acceptance gate |

This is a current registration reconciliation, not a fresh
assertion-by-assertion production audit. Historical source
and diff evidence remains in the preceding index. Conditional
platform branches and real-data migration are not inferred
from suite success. No owner disposition is changed.

### R1 storage and save evidence consistency review

Commit 6c9724d exercises refusal to create a missing ancestor
of an unavailable protected registry source during writable
directory preparation. Commit 95b41dd adds same-size byte
divergence, receipt source binding and insufficient inspection
budget checks, followed by successful reinspection of the
original receipt. These supplement D2/D3/D6 and C2/C7 evidence.

Reviewed storage path derivation, physical ancestor comparison,
preparation, retention, bounded save observation, adapter result
validation, exact output inspection and receipt reconciliation.
Matching output alone does not manufacture a receipt. These
contracts require complete source inventory and coordinated
writers; they are not runtime containment or authentication.

CI 47546885467 on dd46c53 succeeded. CI 47549053239 on
6c9724d was queued at inspection; the latest assertions are
not yet executed. No platform or owner disposition is waived.

### R1 recovery refusal and managed reference review

Commit 4bc3679 adds original name and revision assertions after
early and late domain recovery refusal. Commit a2eeff0 extends
managed reference inspection and registry removal with oversized
previous main generation refusal, retained output and registry
record, preserved evidence size and successful inspection after
restoring the original backup. This complements the earlier
profile and draft previous-generation regressions for A5/B2/C8.

Reviewed inspectManagedModReferences and removeUnreferencedLocalMod:
main primary and previous embedded references are combined with
profile and draft references, unresolved recovery evidence blocks
inspection, and observed target locks remain held through registry
publication. Generic writers, external reference authorities and
new target creation still require caller coordination.

CI 47549428333 on 4bc3679 was queued at inspection. Intermediate
runs on 6c9724d, 3f0be74, edf53f5 and 9bcedc1 were cancelled.
The latest confirmed green checkpoint remains dd46c53 (CI
47546885467). Cancellation is not a pass or a functional failure.
The accumulated regression changes require a completed candidate
run before acceptance. No owner disposition is inferred.

### R1 verified accumulated regression candidate

CI 47549886064 on 42cef6d911ca9286c9798cecdaf31b2f5c08364c
completed successfully: 21 jobs passed, macOS and Commits
skipped. Windows job 145766907626 and Linux job 145766907953
each reported zero failures out of 262 CTest entries, including
the identity, profile and transfer suites. Code style, docs,
engine list, template and all 15 standalone engines passed.

This supersedes the queued/cancelled verification observations
above and verifies the accumulated missing-source ancestor,
exact migration evidence, recovery revision and oversized main
previous-generation regressions on Linux and Windows. Conditional
platform branches are not inferred from suite success. The
native macOS, privileged metadata, coordination and owner
dispositions remain open; no R2 or Phase 2 gate is released.

### R1 registry relocation consistency correction

Commit d166e80 routes the immediate relocate API through
inspectRelocation and confirmRelocation with existing package
and metadata and no permission for metadata differences. This
unifies missing-folder observation and replacement physical
identity rechecking without changing the explicit caller
coordination contract.

CI 47555681995 on d166e80 passed 21 jobs; macOS and Commits
were skipped. Linux job 145785246140 and Windows job
145785246142 each reported zero failures out of 262 CTest
entries, including identity, profile and transfer. Existing
relocation fixtures passed; no new dedicated regression was
added in this correction. CI 47552309181 on 615880c also passed.
Remaining platform and owner dispositions are unchanged.

### R1 immediate relocation regression verification

cfd670a extends the registry removal and relocation fixture with
missing-destination and existing-source refusal, complete record
preservation, metadata and game association retention across
relocation and reload, and source asset retention after removal.
CI 47559539028 exposed two Windows record comparison failures
and two changed-file declaration readability findings. f0dc1d7
uses the canonical destination path, matching folderPath, and
isolates the declarations without relaxing the assertions.

CI 47562717874 on f0dc1d7 passed 21 jobs, with macOS and Commits
skipped. Windows job 145807472077 and Linux job 145807472154
reported zero failures out of 262 CTest entries each, including
identity, profile and transfer. Production code was unchanged
in this regression correction.

The import update and draft disposition review checked target
locking, stale revision and draft checks, target-aware lifecycle
authority, committed-only output adoption and refusal to abandon
reservations with artifacts. Materialization internals and final
acceptance reconciliation remain to be reviewed. Platform and
owner dispositions remain open.

### R1 import materialization publication review

Reviewed materializeImportDraft: target lifecycle lock, current
draft comparison, engine/game and optional target authority,
durable identity reservation, conflicting reservation refusal,
pending profile transaction refusal, matching existing profile
adoption, revision and choices readback, and committed draft
completion before caller output adoption. Completed drafts
intentionally return the current profile, including later edits,
as exercised by the existing renamed-after-import fixture.
This is not a runtime authorization or non-cooperating writer
exclusion guarantee.

3b4fe46 adds caller profile ID, revision and name preservation
assertions after interrupted profile finalization and failed
draft completion serialization. Existing reconciliation and
matching-profile checks remain. Fresh CI is required; no
production changes or acceptance waivers are made here.
Profile lifecycle consistency and final decision reconciliation
remain open.

### R1 profile lifecycle publication authority

Reviewed creation, duplication, rename, activation and retirement
transitions. c32bc57 passes the held target lifecycle lock into
the shared creation helper, checks the supplied main snapshot
after occupied-ID collection and allocation, and checks the lock
before profile publication. Rename now also checks its held lock
before publication. Activation and retirement already check the
lock before saving main configuration. ConfigOperationLock::check
is const; all four creation helper callers were updated.

These are additional observation checks, not atomic exclusion of
non-cooperating writers. Fresh CI and targeted fault coverage
remain necessary. Legacy migration publication internals and
final decision reconciliation remain open.

### R1 legacy migration publication review

CI 47566760695 on 9d0c0ca failed only Code style: two lines
in content_profile.cpp require formatting. Mechanical cleanup
is deferred by owner direction, not waived for acceptance.

7a7f5f0 rechecks the main snapshot after migration reservation
inventory, rechecks the target lock before new profile
publication, and requires committed activation state before
adopting caller configuration and output. Reviewed explicit
mapping, framed evidence, reservation conflicts, retired
profiles, matching reserved profiles, revision readback and
completed retry without reactivation. 9aa52bd adds five
assertions for caller output fields, absent selection and
reserved state after activation serialization failure.

Fresh CI is required. Final decision reconciliation and
platform/owner dispositions remain open. These targeted
checks do not establish non-cooperating writer exclusion.

### R1 consolidated decision reconciliation at 6eb3cea

CI 47570362152 on 6eb3cea passed 20 jobs, failed Code style
(two lines in content_profile.cpp), and skipped macOS and
Commits. Windows 145831550617 and Linux 145831550631 each
reported zero failures out of 262 CTest entries, including
identity, profile and transfer. This verifies the accumulated
3b4fe46, c32bc57, 7a7f5f0 and 9aa52bd changes. Formatting
remains deferred, not waived.

The following reconciles all 48 indexed decisions against
the preceding selected source, fixture and correction evidence.
"Reviewed" means targeted evidence exists and no new correction
was identified in that review; it does not mean exhaustive
coverage or owner acceptance. Residual obligations are explicit.

| Decision | Current evidence and residual obligation |
|---|---|
| A1 | Reviewed stable identities; engine integration later |
| A2 | Reviewed bounded allocation; c32bc57 final authority checks |
| A3 | Reviewed explicit associations; R2-R4 integration |
| A4 | Reviewed physical folder diagnostics; conditional alias coverage |
| A5 | Reviewed removal and retained records; a2eeff0; caller coordination |
| A6 | Reviewed relocation; d166e80 and f0dc1d7; R6 fingerprints |
| A7 | Reviewed metadata reconciliation; R2 integration |
| A8 | Reviewed schema and embedded conversion; real-data conversion conditional |
| B1 | Reviewed strict managed INI |
| B2 | Reviewed named limits and oversized generation refusal |
| B3 | Selected schema and extension evidence; later capability semantics |
| B4 | Reviewed managed encoding; host equivalence limits |
| B5 | Reviewed selection states; R3 effective release |
| B6 | Reviewed dedicated profiles; c32bc57; Phase 2 integration |
| B7 | Reviewed migration; 7a7f5f0 and 9aa52bd |
| B8 | Reviewed explicit lifecycle dispositions; Phase 2 UI |
| C1 | Reviewed previous generation retention |
| C2 | Reviewed interruption evidence; bounded durability disposition |
| C3 | Reviewed native locks; macOS and coordination dispositions |
| C4 | Reviewed stale snapshots and revisions; c32bc57 |
| C5 | Reviewed inspection-bound recovery; 4bc3679 |
| C6 | Reviewed quarantine and bounded oversized evidence |
| C7 | Reviewed access metadata and sync; privileged SACL and durability dispositions |
| C8 | Reviewed reservation and interruption; 3b4fe46 and 9aa52bd; coordination disposition |
| D1 | Reviewed typed storage roots; integration later |
| D2 | Reviewed protected boundaries; 6c9724d; complete inventory disposition |
| D3 | Reviewed alias boundaries; full Unicode equivalence unresolved |
| D4 | Reviewed compatibility namespace layout; engine semantics later |
| D5 | Reviewed retention eligibility; deletion authority later |
| D6 | Reviewed save evidence and receipts; 95b41dd; engine recognition later |
| D7 | Reviewed lifetime classification; runtime cleanup later |
| D8 | Reviewed temporary vanilla layout; runtime enforcement later |
| E1 | Reviewed portable fields and exclusions; later feature semantics |
| E2 | Reviewed last-known export and missing-copy evidence |
| E3 | Reviewed exact candidate proposals; R3 compatibility |
| E4 | Reviewed explicit resolution; Phase 2 confirmation UI |
| E5 | Reviewed manifestless hints; R6 fingerprints |
| E6 | Reviewed draft recovery and dispositions; 3b4fe46 |
| E7 | Reviewed separation from activation; R3/R6 authorization |
| E8 | Reviewed fresh import and checked update; caller coordination |
| F1 | Correction scope maintained; no later-package release |
| F2 | Selected decision and fixture mapping reconciled; owner evidence disposition |
| F3 | Permanent failure injection evidence; bounded durability |
| F4 | Three suites passed on current Linux/Windows candidate |
| F5 | Linux/Windows verified; native macOS outstanding |
| F6 | Mechanical formatting outstanding; R7 commit compliance retained |
| F7 | R2/R8 and Phase 2 gates retained |
| F8 | Explicit owner acceptance outstanding |

This is a ledger reconciliation of prior targeted reviews, not
a new exhaustive source audit. The earlier nine disposition
groups remain applicable. Before requesting final acceptance,
complete mechanical cleanup, verify the resulting candidate,
and resolve or explicitly defer the platform and contract
dispositions with the owner. No functional failure is observed
in current CI, and no support claim is expanded.

### R1 consolidated mechanical cleanup

Guarded formatting workflow 47577062335 on d88e383 succeeded
and published 7d5d4e83ea881447d2ca654dbafa1854fda5d8ed.
The published diff was inspected: only the parameter wrapping
of createProfileWithReservations in content_profile.cpp changed.
Formatter, layout verification, diff checks and guarded
publication succeeded. The deferred two-line formatting
finding from CI 47570362152 is corrected.

Normal CI on the post-format candidate is still required;
the formatter bot push does not trigger it. This ledger update
provides a normal branch push for verification. Native macOS,
privileged metadata and the remaining owner dispositions are
not waived. R1 remains open.

### R1 post-format acceptance evidence

Normal CI 47577356466 on 2febdba8c33cf9020ebc1d6e5f7d32756c5148c2
succeeded: 21 jobs passed, macOS and Commits skipped.
Windows job 145853622660 and Linux job 145853622724 each
reported zero failures out of 262 CTest entries. Content
identity, profile and transfer suites passed on both.
Code style, documentation, engine list, template and all
15 standalone engines passed. This satisfies the normal
functional and mechanical verification gate for the
formatted candidate; commit-history compliance remains R7.

#### Proposed final acceptance dispositions

The following are pending owner decisions, not approvals:

- F5: run native macOS verification or explicitly defer
  without claiming native verification.
- C7: limit security metadata guarantees to verified scope;
  privileged Windows SACL preservation is unverified.
- C2/C7: accept bounded interruption recovery evidence,
  not a universal power-loss guarantee.
- C3/C8: retain trusted directory and cooperating writer
  requirements, including caller coordination.
- D2/D3: require complete supplied protected inventory;
  retain unresolved filesystem equivalence and R2/R5 duties.
- D5/D6/D8: accept shared eligibility and evidence contracts;
  retain engine authority and runtime enforcement duties.
- F2: accept selected decision-level evidence, not exhaustive
  assertion coverage.

F6 current mechanical evidence is satisfied; F8 explicit
owner closure remains pending. Previous Windows process
crash cause and cleanup warnings remain unresolved, though
the final normal CI passed. No additional functional defect
is currently identified. Do not begin R2 on this evidence
alone. Final acceptance must record actual owner decisions
and any additional platform verification.

### R1 owner disposition record

Owner review on 2026-12-05 accepted six proposed dispositions:

- C7: verified security metadata scope; privileged SACL unverified.
- C2/C7: bounded interruption recovery, not universal power-loss durability.
- C3/C8: trusted directories, cooperating writers and caller coordination.
- D2/D3: complete supplied protected inventory; retain R2/R5 containment
  and unresolved filesystem equivalence obligations.
- D5/D6/D8: shared eligibility and evidence contracts; retain engine
  authority and runtime enforcement obligations.
- F2: selected decision-level reconciliation, not exhaustive assertions.

F5 native macOS verification was marked for further discussion,
not accepted or deferred. F8 final closure remains pending.
The accepted limitations do not change skipped checks into passes
or waive later-package responsibilities. R1 remains open.

### R1 F5 owner decision

On 2026-12-05 the owner selected option B: attempt native macOS
verification before R1 closure; defer only if infrastructure
prevents testing. A native build or test failure is not an
infrastructure deferral. Record actual run evidence and any
infrastructure limitation before resolving F5. No native pass
or deferral is claimed yet. F8 remains pending.

### R1 F5 platform disposition

On 2026-12-05 the owner explicitly deferred native macOS
verification until the test infrastructure works, limiting
current platform acceptance to Linux and Windows. Manual
CI 47586389687 on 3a7685a was cancelled; its macOS job was
cancelled, while Linux and Windows passed. No native macOS
support verification is claimed. Retain the optional workflow
and outstanding native verification obligation.

Normal push CI 47586230388 on the same commit passed.
The manual run separately failed Code style with static-analysis
findings, which are not waived by the platform disposition.
Investigate the difference in check scope and resolve or
explicitly disposition those findings before final closure.

F5 owner disposition is resolved by explicit deferral.
F8 closure remains pending.

### R1 full-branch mechanical and functional acceptance evidence

Manual CI [47606523728](https://github.com/Eldricos/Reluva3D/actions/runs/47606523728) passed on `1980c8f6211998223403097773b88e94ca4d12b4`: 21 jobs passed, none failed, macOS and Commits skipped. Linux job 145946260314 and Windows job 145946260364 each reported zero failures out of 262 CTest entries, including passing identity, profile and transfer suites. The guarded formatting run 47606225218 passed before this manual run.

The manual comparison falls back to origin/main rather than the previous push commit. The original 20 static-analysis findings and seven downstream callback-copy findings were addressed by storage naming and declaration corrections, configuration constness and synchronous callback reference changes, matching fixture namespace references, and downstream identity/profile/transfer forwarding corrections. The retained recovery inspection validator remains owned by value. Intermediate compilation and formatting failures are superseded by the verified combined candidate, not waived. No diagnostic suppression was introduced.

F6 full-branch mechanical verification is satisfied for this candidate. The seven owner dispositions remain resolved, including the explicit macOS deferral. Commit-history verification remains a later R7 obligation. Previously documented security, durability, coordination, inventory and engine-authority boundaries remain in force. The prior Windows crash cause and cleanup warnings have not been independently resolved. F8 explicit owner closure is still required; no R2 or Phase 2 work is authorized by this evidence alone.

### R1 formal closure and R2 handoff

On 2026-12-05 the owner explicitly decided: Accept R1, formally close it and prepare R2. F8 is satisfied. The accepted source baseline is 1980c8f6211998223403097773b88e94ca4d12b4, verified by manual CI 47606523728. Governing design closure is recorded in e3c4b621. Earlier pending status entries are historical.

R2 preparation begins with a source/interface inventory and decision review: registered sources and discovery, bounded manifest parsing, metadata refresh and classification, game association and native hints, required-feature diagnostics, protected inventory completeness and synthetic refusal fixtures. Preserve R1 identity and recovery contracts. Discovery is not authorization. R3-R8 and Phase 2 boundaries remain unchanged. No R2 runtime implementation has yet been approved or performed.

All accepted residual limitations remain in force, including deferred macOS, unverified privileged Windows SACL preservation, bounded durability, cooperating writer assumptions and later engine authority. R7 retains commit-history compliance. The earlier Windows crash cause and cleanup warnings remain unresolved.

### R2.1 bounded provisional discovery

Owner authorized structured R2 work. Governing execution plan e48e073
defines R2.1-R2.5. Source review covered mod_catalog, content_identity,
content_limits, content_profile, content_mount, content_stack and
mod_directory_archive interfaces and the existing catalog fixture.

6744a53 bounds immediate root enumeration and each recursive mod scan
to 65536 entries, limits relative nesting to 32 components and checks
canonical discovered IDs. These are provisional per-scan limits, not
an aggregate catalog work budget or an engine resource budget.
validContentId checks syntax, not length; a separate identifier length
policy remains to be decided. 3865a3c adds a depth boundary and
unchanged-output regression. Entry-count boundary tests and aggregate
work limits remain open. New CI evidence is pending.

Next: complete bounded discovery and manifest review, then design
registry-backed per-record observations without changing legacy ID
semantics. Required-feature vocabulary and metadata encoding policy
remain open. No runtime authorization or R3 changes.

### R2.1 aggregate discovery and manifest regression checkpoint

CI 47611482641 failed compilation because the root entry counter was
missing in 6744a53; code style passed. 23281a4 corrects this and shares
one 65536-entry budget across root and recursive enumeration. 36908e5
adds duplicate key, NUL, reserved ID and duplicate dependency refusal
fixtures with exact catalog preservation.

9ee9f5e and 9ff167d retain the original discovery API and add explicit
smaller ModDiscoveryLimits; zero or expanded limits are rejected.
5690b3d exercises exact aggregate entry accounting with two folders
and two files, one-below-budget refusal and invalid limits, preserving
output on failure. The default maximum depth remains 32. These are
discovery work limits, not runtime resource budgets.

Combined CI remains pending. Identifier length, manifest encoding and
required-feature policy remain open. Next review registry-backed
observations and distinguish local IDs from package evidence without
silently changing legacy catalog semantics.

### R2.2 registered discovery initial implementation

088ac50 defines RegisteredModObservation, retaining the original
LocalModRecord, folder state, metadata usability, observed ModInfo,
package ID and diagnostic. ab249e4 implements inspectRegisteredMods
using registry folder diagnostics and shared bounded folder inspection.
The observed ModInfo ID is the stable local ID; package evidence is
separate and may repeat. Manifest-less copies have no observed package
ID. The provisional discoverMods API is unchanged.

bf8f4cc adds duplicate package copy, missing folder, malformed manifest,
independent valid row and unchanged registry regression coverage.
This is observation only, not an authorized launch catalog. Package
dependency references are not translated to local IDs (R3). Budget
exhaustion currently appears as per-row inspection failure; explicit
global exhaustion semantics, deterministic ordering, fresh directory
identity checks, metadata provenance and refresh remain to review.
Combined CI is pending; earlier R2.1 runs were cancelled as the branch
advanced. No claim of verified R2 completion.

### R2.2 aggregate publication consistency

5558f0e distinguishes global entry exhaustion (whole operation fails,
output unchanged) from per-folder depth or metadata failure (diagnostic
row retained). Successful registered observations are sorted by local ID.
d403b63 documents the contract and adds value equality. 1b9ff1c checks
exact five-entry budget (three registered rows and two manifest files),
four-entry refusal, insufficient row budget and unchanged observations,
plus stable ordering. Combined CI remains pending.

Remaining: directory identity rechecks, explicit metadata provenance,
package mismatch/refresh policy, manifest encoding and required features,
protected inventory integration. Discovery does not authorize launch.

### R2.2/R2.3 observed package provenance

ce00111 and c830913 add manifestPresent and packageMismatch to
registered observations. Successful inspection compares the observed
optional package ID with the persisted optional ID, including removal
of a previously declared package. A mismatch is evidence requiring
reconciliation, not automatic mutation or launch authorization.
manifestPresent indicates a manifest reached the parser, not proof
of absence when folder inspection failed. packageMismatch is meaningful
only when metadataUsable is true. 4aafb45 extends the registered fixture
with changed and removed manifests and unchanged registry checks.

Remaining: physical directory identity consistency, explicit refresh
integration, encoding/required features, native classification and
protected roots. Combined CI not verified.

### R2.3 explicit metadata refresh

471befd and 751235b add refreshRegisteredModMetadata. It rejects
unusable observations, re-inspects the registry within default bounds,
requires exact expected observation equality and stages descriptive
name/version/folder metadata through R1 reconcileMetadata. Native
hints are preserved; package changes require explicit confirmation.
No implicit save, association change, selection or authorization.
22c9993 tests stale manifest refusal, confirmation refusal, accepted
refresh, stable ID/game, stale record refusal and save/reload equality.

The recheck compares parsed observations, not raw manifest bytes or
physical directory identity; concurrent replacement with equivalent
metadata is not excluded. Full registry reinspection is conservative
and may fail because of unrelated aggregate budget exhaustion.
CI remains pending. Next: physical identity consistency, native
classification, manifest feature/encoding policy and protected roots.

### R2.2/R2.3 physical folder observation consistency

8b9fe82, 541d48a, ad09a11 and 9739810 carry the existing R1 physical
folder key through diagnostics into registered observations. Discovery
rechecks all folder diagnostics before publication and refuses changed
states or identities without replacing output. Refresh equality now
includes volume/object identity. 486db8b tests replacement by a new
directory with identical parsed manifest metadata while retaining the
original directory to prevent identity recycling.

This is sampled identity evidence, not continuous handle retention,
raw manifest equality, ancestor containment or a concurrent mutation
sandbox. R1 folder diagnostic API is extended, not a change to the
persistent registry schema. CI remains pending. Native classification,
manifest encoding/required features and protected roots remain open.

### R2.4 registered protected source inventory

944f837 and 3814cf2 add collectRegisteredProtectedRoots, appending
every registered path independently of availability, metadata, package
identity, game association or enablement. Existing caller roots remain;
exact duplicate paths are not appended. Invalid registered root or
record budget failure leaves output unchanged. 64dd62a tests inclusion
of missing copies, retention of caller base root and idempotence.

This supplies the inventory input to existing R1 writable path checks;
call-site integration, ancestor/alias validation and operation-time
containment remain separate. Manifest encoding, feature vocabulary and
native classification remain pending. Combined CI not verified.

### R2.4 registry-aware preparation integration

1077c3a and 657b997 add prepareRegisteredProfileDirectory and
prepareRegisteredContentPaths, collecting every registered root before
delegating to existing preparation checks. Empty save namespace selects
legacy layout; nonempty selects namespaced saves. 033a580 adds refusal
fixtures for available and missing registered sources inside the data
root, unchanged output and no content directory creation.

Existing checkedManagementRoot conservatively refuses any missing
protected root, even disjoint ones. This is safe but may block unrelated
preparation; review against R1 missing-root-aware storage checks before
acceptance. Existing callers must adopt registry-aware entry points.
Manifest policy remains pending; combined CI not verified.

### R2.3/R2.4 encoding and missing source correction

a4430bb replaces the older canonical-existing-only management boundary
comparison with R1 validateContentWriteBoundary. Disjoint missing
sources are permitted; unsafe ancestors and overlapping paths refuse.
34a629f validates UTF-8 manifest bytes after optional BOM removal,
rejecting overlong, truncated, surrogate and out-of-range sequences.
Depth-refused entries now consume the shared entry budget.
045dfc7 adds malformed encoding and disjoint missing-source preparation
regressions, including no recreation of the registered source.

Remaining: required feature vocabulary, native classification, consumer
adoption and consolidated CI. Strict UTF-8 is a compatibility-sensitive
manifest policy; legacy non-UTF-8 files are refused. No local build
verification has been performed.

### R2.3 required manifest features and section uniqueness

Manifest parsing now follows the existing R1 reserved required_features
policy: any nonempty declaration in any section refuses, pending a
supported capability vocabulary. Duplicate case-normalized sections
also refuse, as required by accepted B3. Ordinary unknown optional
metadata and empty feature declarations remain accepted. Regression
fixtures cover both refusal and acceptance with unchanged output on
failure. Native classification and CI remain pending.

Future rounds should batch source, tests and ledger changes into one
fast-forward commit where possible, per owner direction, to reduce CI
triggers.

### R2.3 engine-assisted native classification

Registered discovery accepts an optional NativeModClassifier callback
for manifestless copies only. A nonempty valid UTF-8 native name marks
the observation native; callback errors or invalid hints make the row
unusable. Explicit manifests retain precedence. Refresh reuses the
same classifier and stages recognized native hints through R1 metadata
reconciliation. No executable permission, selection or official
identity is granted. Synthetic regression covers recognition, stale
refresh without classifier, persistence of hints and manifest priority.

The hook is not an engine implementation; adapters must supply bounded
read-only recognition and caller coordination. CI remains queued.
Source, tests and ledger are published in one fast-forward commit.

### R2 consolidated review: Unicode metadata and bounded inventory

Use filesystem u8string for folder-derived descriptive metadata rather
than locale-dependent narrow conversion, including explicit refresh.
Protected-root collection uses a set for exact duplicate detection
instead of quadratic repeated vector searches. Extend native classifier
regression to error and oversized hint refusal, and add Unicode folder
metadata refresh coverage. These are targeted corrections, not proof
of full Unicode filesystem alias equivalence. CI remains unverified.

### R2 consolidated review: ancestor and resource spelling checks

Registered folder observations now inspect existing ancestors for
non-directory or linked entries before sampling the leaf identity.
Discovery validates UTF-8 folder and relative resource spelling and
uses generic_u8string for resource names. Registered unsafe folder
names retain diagnostic rows. A conditional directory symlink fixture
covers replacement of a registered ancestor. This is sampled evidence,
not a concurrent mutation sandbox or full Unicode alias detection.
The latest CI runs were queued; no build result is available.

### R2.5 per-game inventory and requirement reconciliation

registeredModsForGame projects registered observations by explicit
association, retaining missing and unusable rows and duplicate package
copies. It rejects malformed or repeated local IDs and invalid game
IDs without replacing output. This is descriptive, not eligibility.

| Requirement | Evidence | Remaining boundary |
| --- | --- | --- |
| B2 registered roots and copies | Registry observations, per-game projection, protected inventory | UI selection and engine discovery integration |
| B3/B4 manifest policy | Bounded UTF-8 parser, duplicate sections/keys, required feature refusal | Supported capability vocabulary and field defaults review |
| B5 native classification | Optional manifestless classifier, explicit refresh | Engine adapters and authorization in later packages |
| B6 names | UTF-8 metadata/resource spelling, portable path checks | Full Unicode alias equivalence and engine matching |
| G6 source protection | All registered paths, shared storage boundary checks | Consumer adoption and operation-time containment |

Do not impose a new package ID length cap without a compatibility
decision; manifest byte limits and registry limits already bound input.
CI runs were queued; no combined R2 acceptance evidence yet.

### R2.5 first completed combined CI correction

Run 47687706797 at 31da191: Linux, docs, template, engine list and
standalone engines passed; Windows mod_catalog failed four assertions
in successful disjoint registered storage preparation. Code style
reported five files requiring formatting. macOS and Commits skipped.
Windows long encoded storage paths are a plausible cause, not proven:
use existing contentWindowsPath for directory status and creation.
Emit the preparation error on regression failure to aid diagnosis.
Restore exact registry and observation equality after explicit game
association in the discovery fixture. Further CI and full-branch
formatting remain necessary; no acceptance claim.

### R2.5 callback snapshot consistency

Run 47687928073 at 07e15fa reproduced the four Windows storage
assertion failures and style failure; no additional native fixture
failure was reported. Run 47692582322 for the long-path correction
was queued. Registered discovery now scans a stable copy of registry
records and refuses publication if the live records differ at the
end, including reentrant classifier changes. A synthetic classifier
association mutation exercises unchanged output on refusal. This is
not thread synchronization; callers must still coordinate registry
access and classifiers must be read-only in production.

### R2.5 manifest compatibility and diagnostic spelling

Validate nonempty manifest engine and game compatibility identities
against the existing canonical ID contract, rather than accepting
malformed identities that can never match a canonical target.
Empty values remain unrestricted. Add malformed compatibility fixtures.
Use explicit UTF-8 path spelling in discovery error messages as well
as folder metadata, avoiding locale-dependent narrow conversion.

Run 47688157577 at 76b8f21 again reported only the four Windows
storage assertions and style failure. The long-path correction and
snapshot correction remain queued. No new storage diagnosis is
available; do not claim the correction passed. Full-branch formatting
and verification remain required.

### R2.5 Windows extended-length boundary observations

Registered storage preflight now uses extended-length native spelling for Windows
ancestor inspection and physical equivalence checks, including missing source
paths. Shared writable preparation applies the same spelling when inspecting
and creating destination components. The registered-storage regression checks
created directories through native spelling on Windows instead of the CRT's
ordinary path representation. This is a targeted correction for Windows paths
that grow beyond legacy limits; it does not establish race-proof confinement,
Unicode alias equivalence or an engine write authority. A previous completed
run (47688900712) failed four Windows registered-storage assertions and five
files in formatting; its Linux and engine jobs passed. This candidate requires
Windows CI and full-branch formatting before the regression can be marked fixed.

### R2.5 catalog validation and regression consolidation

Apply canonical compatibility ID validation to caller-constructed catalogs,
not only parsed manifests. Add regression checks for malformed catalog IDs,
invalid registered scan budgets, retention of unusable rows in per-game
inventory, invalid native hints (NUL and malformed UTF-8), and caller-supplied
protected-root refusal with unchanged prepared paths. No authorization or
persistent schema changes are introduced.

Run 47693462549 on 3047e03 confirms registered storage preparation itself
succeeded on Windows; only three ordinary-path directory assertions failed.
The extended-path assertion correction in 8ae6422 is therefore directly
relevant. Run 47695175471 is still in progress at this checkpoint. Formatting
remains outstanding; no local compiler or formatter verification is claimed.

### R2.5 consolidated CI evidence and formatting gate

Run 47697422858 on 8bb189e passed Windows and Linux build/tests,
all 15 standalone engines, docs, engine list and template. Windows
registered storage and expanded catalog regressions therefore pass.
Code style alone failed: five files need formatting; clang-tidy had
zero findings, member splitting zero declarations, comments zero
flags and license checks zero missing lines. macOS and Commits skipped.

Use the existing branch-scoped RMS formatting workflow with the exact
five files reported by CI. Keep its full repository check, layout-only
verification, tracked-source restriction and fast-forward guard.
The workflow may publish a separate formatting-only commit; its token
push does not trigger normal CI. Acceptance requires verification of
that resulting head, not merely the successful functional baseline.
No new runtime authority or R3 implementation is included.

### R2.4 protected source integration exit review

The shared registered inventory and preparation interfaces satisfy the
R2.4 implementation boundary. Evidence is recorded separately from
runtime enforcement:

| Case | Evidence | Disposition |
| --- | --- | --- |
| Available, inactive and unrelated-game copies | collectRegisteredProtectedRoots iterates all records without filtering | Implemented |
| Missing copies | testRegisteredDiscovery and testRegisteredStorage | Passed on Windows and Linux at 8bb189e |
| Existing caller roots and repeated collection | testRegisteredDiscovery | Passed |
| Overlapping available or missing registered source | testRegisteredStorage | Refused; output unchanged |
| Disjoint missing registered source | testRegisteredStorage | Preparation succeeds without recreating source |
| Additional caller-supplied protected root | testRegisteredStorage | Refused; output unchanged |
| Typed storage inventory | appendRegisteredProtectedRoots includes every record | Existing R1 contract retained |

The registry-aware profile and writable preparation entry points are
available to consumers. Legacy entry points still require a complete
caller-supplied inventory. Base, official and external library roots
remain caller responsibilities; discovery does not authorize writes.
Operation-time containment is R5 work. No engine or launcher adoption
is claimed, and callers must coordinate registry and filesystem changes.

### R2.5 formatted baseline verification

Normal CI 47702003903 on 34721ae passed Windows, Linux, all 15 standalone
engines, docs, engine list and template; style failed on the pre-format
head. RMS formatting run 47702003929 succeeded and published 5e86769.
The formatting workflow includes full-repository and layout-only checks.
No normal push CI exists for that automated commit. This documentation
checkpoint triggers normal CI on the formatted sources without changing
runtime behavior. R2.4 implementation is ready for consolidated review;
R2 closure remains subject to current-head CI and owner acceptance.

### R2.5 requirement traceability and metadata namespace

CI 47705499905 on dc8332e passed all 22 executed jobs, including
style, Windows, Linux and 15 standalone engines; macOS and Commits
skipped under existing policy. R2.4 implementation exit is verified.

The earlier G6 traceability row incorrectly described only source
protection. G6 also requires metadata isolation. The existing loose
mod archive excludes the root manifest; share its ASCII-insensitive
name predicate with discovery and preserve nested ordinary files.
Use UTF-8 resource spelling in loose archive indexing and listing,
matching discovery instead of locale-dependent generic_string.
Regression checks cover manifest invisibility, nested ordinary metadata,
Unicode lookup and unchanged archive after a manifest-directory refusal.
Full engine resource view isolation remains R4/R6 integration work.

| Original requirement | Shared R2 evidence | Residual boundary |
| --- | --- | --- |
| B2 | Registered observations and explicit game associations | Ambiguous package selection and launch resolution R3 |
| B3 | Per-copy diagnostics and transactional scan publication | Selected launch validity R3 |
| B4 | 64 KiB UTF-8 schema-1 manifest, BOM, duplicate refusal | Supported capability vocabulary R6 |
| B5 | Manifest classification and native classifier hook | Composite capability and engine authority R3/R6 |
| B6 | Portable spelling, UTF-8 discovery and loose archive names | Unicode alias equivalence and engine matching |
| G6 | Root manifest reserved and excluded from loose mod archive | Other management metadata and all engine views R4/R6 |

Schema 1 defaults: absent ID uses folder-derived ID, absent or empty
name uses folder name, absent or empty type means assets; version,
author, description, engine, game and reference lists default empty.
Empty compatibility constraints are unrestricted. Ordinary unknown
fields are ignored, not rewritten; any nonempty required_features
is refused. Values are trimmed, not a lossless editing format.
New source and regression changes require CI; owner acceptance remains
pending. No new namespace beyond the recognized root manifest is imposed.

### R2.5 metadata batch CI correction

Run 47709099431 on d574380 passed Windows, Linux, all standalone
engines, docs, template and engine list. Formatting reported zero
of 1393 files requiring changes. The only failing check was clang-tidy
readability-identifier-naming for the local constexpr manifest name.
Rename it to kManifest and correct the synthetic manifest fixture's
escaped newline. No production behavior change is intended. Current
head verification and owner acceptance remain pending.

### R2.5 verified baseline and owner gate

CI 47711410318 on 8671d12 passed all 21 executed jobs, with zero
failures and two skips (macOS and Commits). This verifies the metadata
namespace and Unicode resource batch including the naming correction.
The earlier checkpoint's count of 22 executed jobs was incorrect.

The plan now contains eight explicit R2-A through R2-H acceptance
dispositions covering original B2-B6/G6 requirements, protected roots,
legacy compatibility, platform evidence and deferred runtime authority.
R2.1-R2.4 implementation and R2.5 technical verification are complete
within the documented shared scope. R2.5 owner acceptance is open.
The current publication is documentation-only; no R3 code is introduced.
Do not treat acceptance recommendations as owner decisions.

### R2 owner acceptance — 2026-12-06

The owner explicitly accepted recommendations R2-A, R2-B, R2-C,
R2-D, R2-E, R2-F, R2-G and R2-H without additional conditions.
The accepted implementation baseline is 8671d12, verified by CI
47711410318 (21 passed, zero failed, two skipped). The documentation
review checkpoint fc96329 has CI 47714270543 queued at recording.
This publication records the owner decisions without runtime changes.
Formal R2 closure and R3 execution are gated on publication CI.
All accepted residual boundaries remain binding; Phase 2 stays gated.

## Sources and checks

**Confidence:** published (repository source and CI logs).

Development branch: `common/content-mod-system`. Baseline source commit:
[ba580b7](https://github.com/Eldricos/Reluva3D/commit/ba580b73318ae49994e0881bb11ceece5b845e2f).

- Locally reported standard Linux build and 121/121 unit suites for
  the C7 patch published as 11682d0; later commits are not covered.
- [CI 2216](https://github.com/Eldricos/Reluva3D/actions/runs/47265143412)
  on 2a81c50: Linux, individual engines and docs passed; Windows tests
  and style failed. Detailed Windows job log was inaccessible.
- [CI 2222](https://github.com/Eldricos/Reluva3D/actions/runs/47270557802),
  [2225](https://github.com/Eldricos/Reluva3D/actions/runs/47272006324),
  [2226](https://github.com/Eldricos/Reluva3D/actions/runs/47272504337) and
  [2227](https://github.com/Eldricos/Reluva3D/actions/runs/47272655561)
  are queued at this checkpoint, not passes.
- macOS job disabled by repository policy because runners were
  unavailable. SACL verification and universal power-loss durability
  are not established.

CI 2248 on e568770 compiled on Linux and Windows. Linux failed the
late primary permission fixture: post-replacement failure is uncertain,
not recovery-required. Windows logs identify long-path readback failures
after successful relocation; extended native spelling now covers the
shared bounded reader and attribute checks. Two fixture names are
shortened to avoid unrelated CRT path limits. Windows DACL snapshot
assertion and quarantine verification remain open. Docs confidence
heading is supplied. New changes are not yet verified.

CI 2252 on 47ffdee passed Linux and all 15 standalone engine jobs,
plus template and engine-list checks. Windows was running when checked.
Docs rejected the second confidence phrase (now removed). Style reports
20 files requiring formatting and a missing compile database for the
member check.

## Used by

This ledger governs the shared content implementation across engines.
Engine-specific integration remains in the approved plan.

### R3.1 start — 2026-12-06

R2 closed: CI 47714681573 on 40ff1e8 and 47714270543 on fc96329
both passed. Owner authorized R3. The main plan records six R3 batches.
The first selected-copy bridge retains caller order, refuses unusable
or mismatched selected rows and duplicate declared packages, and ignores
unselected unusable rows. It is descriptive, not launch authorization.
Legacy dependency IDs are not translated yet. Regression cases cover
explicit duplicate-copy choice, missing copies, repeated selections,
wrong game and unchanged output on failure. Current CI is pending.

### R3.2 initial package ordering

Added a descriptive selected-group package-to-local-ID translation and
stable topological order proposal. Earliest caller position wins among
currently ready nodes. Missing required packages, selected conflicts,
cycles and ambiguous selected copies refuse publication of both outputs.
Absent conflict targets are omitted only in this derived group catalog;
original observations retain their package references. This is not a
launch catalog for native alternatives or future additions. No automatic
selection or order persistence occurs. Regression cases exercise explicit
copy choice, missing requirements, conflicts, cycles and rollback.
Previous CI 47725966927 was still running at publication; style passed.

### R3.2 version comparison foundation

Added a typed descriptive version comparison API with exact labels,
ordered decimal components, unknown installed versions and invalid
constraints distinguished. Numeric comparison uses digit lengths and
lexical comparison rather than integer conversion, avoiding overflow.
Leading zeros and trailing zero components are equivalent for ordered
comparison only. Exact matching is case-sensitive and preserves labels.
No manifest syntax, version override or launch authority is introduced.
Regression cases cover malformed constraints, unknown labels, numeric
ordering, large components and strict/inclusive comparisons. Both prior
CI runs were unfinished at inspection; this batch awaits CI as well.

### R3.2 selected-copy version evidence

CI 47725966927 and 47727321004 passed. CI 47727759974 failed only
formatting in mod_catalog.cpp; clang-tidy had zero findings. Replaced
the comparison expression with explicit operator dispatch. Added typed
caller-supplied version requirements bound to declared dependencies and
explicit selected providers, with match/mismatch/unknown evidence and
transactional refusal of invalid ownership or constraints. This API is
not yet manifest-driven or integrated into launch authorization. Tests
cover provider identity, matching, mismatch and failed evidence retention.

### R3.2 optional dependencies and ordering constraints

Added schema-1 ordinary fields dependencies.optional and ordering.before/after.
Selected optional providers precede dependents; absent optional or ordering
references do not enable content. Duplicate graph edges are coalesced;
contradictory constraints fail transactionally. Derived group catalogs
clear these package-only fields; the proposed order must be accepted and
retained by the caller. Legacy resolver does not enforce these fields;
engine adoption remains gated. CI 47741171448 failed only formatting
(two lines in mod_catalog.cpp), with zero tidy findings. Formatting
remains unverified locally.

### R3.2 manifest version and soft conflict evidence

Added schema-1 [versions] package=constraint fields for declared required
packages, and [conflicts] soft package lists. One constraint per package
is supported; exact labels and decimal ordered operators use the existing
comparison policy. Added registered advice reporting selected provider
identity, version evidence and soft conflicts, without granting overrides.
Derived ordering catalogs discard package-only advice fields; callers must
inspect original observations before authorization. Tests cover manifest
parsing, unknown version, selected soft conflict and transactional failure.
Previous CI 47744554189 was queued at inspection; formatting and builds
remain unverified for this batch.

### R3.2 consolidated group proposal

Added a descriptive group resolution result with ready, review-required
and blocked states. Ordering, legacy engine/game validation and manifest
advice must all succeed before a catalog and proposed order are returned.
Changed order, nonmatching versions and soft conflicts require review.
Blocked results contain a diagnostic and no partial catalog. Ready is not
launch authority or effective-release compatibility. Tests cover all three
states and retained warning evidence. Hard failure details remain textual;
exact warning acceptance and frozen authorization belong to R3.4/R3.5.
CI 47744554189 was running and 47745503716 queued at inspection.

### R3.2 formatting verification

RMS formatting run 47749442757 succeeded and published af0dfd5 after
repository-wide formatting and layout-only verification. Normal CI
47749442761 targets the earlier workflow-trigger commit d41dc2c, not
the corrected sources. This ledger checkpoint triggers normal CI on
the corrected baseline; R3.2 acceptance remains pending its result.

### R3.3 initial trusted release graph

R3.2 corrected baseline 87026e3 passed CI 47749917477. Package proposal
implementation is verified; typed hard failures, exact warning acceptance
and legacy-path gating remain tracked for subsequent hardening.
Added trusted release identities (edition, language, components), directed
transition validation and descriptive reachability. Incremental, cumulative
and branching edges are represented explicitly; cycles, duplicate IDs and
unknown endpoints are refused. Reachability is topology only, not proof of
reconstructability or installation integrity; dependency/conflict-aware path
selection and verified availability remain next. Tests cover branching,
cumulative edges, isolated releases, invalid bases and cycle refusal.

### R3.3 bounded official path reconstruction

Added deterministic shortest-layer reconstruction from explicitly supplied
adapter-verified available layer IDs. Equal-length paths use lexical layer
order. Required earlier layers and conflicts in either direction constrain
search; distinct histories are retained at converging releases. Full catalog
validation and final legacy official resolution are reused. Search limits
(100000 edge attempts, 10000 candidates, 256 layers) fail closed. Tests cover
cumulative preference, incremental fallback, unavailable layers, isolated
releases, asymmetric conflicts and base-only selection. Availability is a
caller assertion, not byte verification; no launch integration or automatic
profile mutation is introduced. Previous graph CI was still running.

### R3.3 reconstructable configuration inventory

Shared bounded path search now supports both explicit target reconstruction
and enumeration of reconstructable release configurations. Enumeration uses
one traversal, retains distinct histories, returns one deterministic proposal
per release in ID order, and fails transactionally on invalid evidence or
budget exhaustion. Topological reachability is not used as availability.
Tests cover unavailable and conflicting paths, base-only evidence, cumulative
availability and unknown layer refusal. Adapter-provided availability remains
an assertion; installation byte verification and launch binding are pending.
Prior graph and reconstruction CI runs had not completed at batch start.

### R3.3 installation evidence proposal binding

Added adapter-supplied opaque installation and per-layer evidence tokens,
transactional configuration proposals and exact recheck of evidence and
reconstructed metadata. Missing tokens, changed installations, changed
layer tokens and changed selected catalog metadata are refused. Tokens
are equality evidence only: the adapter must verify bytes and coordinate
installation mutation. This is not a launch authorization or a substitute
for R6 integrity verification. Regression cases cover stale evidence and
unchanged proposal preservation on failure.

### R3.3 explicit profile choice boundary and formatting refresh

Added a preflight check requiring the saved or pending official layer order
to match the rechecked evidence-bound proposal exactly. It does not silently
substitute a preferred path, mutate the profile or grant launch authority.
Tests cover matching, different, empty and stale choices. CI 47756611882
and 47758049508 reported test-source formatting failures; the existing
formatter workflow now targets the three R3.3 source/test files. Normal CI
on the eventual corrected head remains required.

### R3.3 evidence-bound launch resolution entry point

Formatting run 47760877062 succeeded and published 7de0d4a. Added
resolveProposedContent, a separate entry point that rechecks installation
evidence and explicit official choices before legacy community resolution,
then compares the resulting official layers and release before publication.
Tests cover success, stale evidence, mismatched profile and preservation of
a prior launch plan. Legacy entry points remain available; migration and
frozen evidence enforcement are R3.5 work. Adapter verification and mutation
coordination remain required. Normal CI on this checkpoint is pending.

### R3.4 structured effective-game compatibility foundation

Added trusted effective-game metadata, explicit compatibility requirements,
seven typed diagnostic dimensions and a transactional inspection function.
Identity alternatives use exact matching; components and capabilities require
all named entries. Missing evidence does not satisfy a requirement. Tests
cover all dimensions, unrestricted requirements, missing language and invalid
duplicate requirements with output preservation. No override is granted by
inspection. Manifest integration, severity policy, scoped acceptance and
launch enforcement remain pending.

### R3.4 community manifest compatibility requirements

Community metadata now retains edition, language, component and capability
requirements from the compatibility section. Catalog validation checks
these IDs and the structured inspector accepts ModInfo directly. The legacy
launch resolver refuses enabled mods with new structured requirements rather
than silently ignoring them. Tests cover matching and missing capabilities
and legacy refusal. Structured authorization and manifest fixture coverage
remain pending; no override is granted by this batch.

### R3.4 exact compatibility review scope

Added typed warning versus blocked classification and exact per-mod review
preparation and acceptance. Release, edition, language and component
mismatches are reviewable; engine, game and capability mismatches block.
Acceptance recomputes diagnostics and compares complete mod metadata and
effective game metadata, rejecting changed or incomplete review evidence.
Tests cover warning acceptance, changed mod version, changed release,
omitted diagnostics and capability hard failure. This policy is provisional
pending owner review. Installation identity, group order, version and soft
conflict evidence, and launch enforcement remain to be bound in R3.4/R3.5.

### R3.4 registered group review evidence

Added exact group review preparation and acceptance, binding selected
registered observations, requested and proposed order, translated catalog,
version diagnostics, soft conflicts and per-mod compatibility to effective
game metadata. Acceptance recomputes evidence and rejects changed order,
altered diagnostics and mandatory compatibility failures. Empty-group and
tampered-review regression cases added; populated group fixtures and launch
authorization remain pending. Observation equality is not byte integrity.

### R3.4 combined official and registered review scope

Added InstalledGroupReview to bind official installation proposal and exact
registered group evidence. Acceptance requires matching official choice,
effective release and explicit proposed mod order. Native alternatives are
refused at this boundary pending independent R3.5 authorization. Populated
registered fixtures exercise version and soft conflict acceptance, changed
folder identity, altered diagnostics, stale official evidence and order
refusal. No mounting authority is granted. CI queue remains outstanding.

### R3.5 accepted non-native launch resolution

Added resolveInstalledContent to construct a transactional launch snapshot
only after recomputing combined installation review and accepted order.
Official layers are resolved again and compared exactly; translated group
catalog is validated before mounting. Legacy resolution refuses raw version,
soft conflict and optional ordering requirements. Populated tests cover
successful mounted snapshot and stale evidence/order output preservation.
Native alternatives, frozen evidence retention and adapter mutation exclusion
remain outstanding. Translated descriptive catalogs are not yet sealed types.

### R3.5 retained launch review and translated-catalog guard

Registered launch plans retain a private copy of the exact installed review.
Translated descriptive catalogs carry a marker rejected by legacy launch
resolution. Frozen base selection copies the reviewed snapshot rather than
reinterpreting translated metadata through legacy resolution; mutable native
restart refuses registered plans. Tests cover retained evidence, translated
catalog refusal and frozen selection preservation. The marker is a guard
against accidental API misuse, not a sealed type or hostile caller boundary.
Independent native eligibility and fresh adapter integrity checks remain.

### R3.5 independent legacy native eligibility

Legacy resolution now evaluates base and each enabled native alternative
against only its simultaneous overlay group. Ineligible inactive alternatives
remain enabled but are excluded from available native choices, with diagnostic
reasons. Base eligibility is no longer unconditional. Selected group failure
preserves the previous plan. Tests cover incompatible inactive native and
native-dependent overlay preventing base or another native selection.
Registered native review and bounded candidate evaluation remain pending.

### R3.5 registered native candidate review

Added independent descriptive review of base and enabled native candidates,
filtering other native alternatives before package selection and compatibility
review. Hard failures are separated from reviewable candidates; proposed
orders and warnings still require explicit acceptance. Candidate count and
aggregate selected-group size are bounded. Tests exercise base-only review
and a native dependency that blocks base but permits its native group.
Frozen multi-candidate authorization and switching remain pending.

### R3.5 frozen registered native group authorization

Added explicit accepted candidate map resolution and frozen switching using
only accepted candidate reviews. Recomputes candidate evidence and official
configuration, retains enabled inventory separately from mounted group, and
excludes unaccepted alternatives. Selected candidate must be accepted.
Tests cover native-dependent base refusal, frozen selection and transactional
missing acceptance. Explicit per-candidate order confirmation is represented
by submission of the complete review; UI confirmation and adapter integrity
remain required. Multi-native switch fixtures and CI verification remain.

### R3.5 formatting recovery checkpoint

CI 47871527315 on b11f6e7 passed Windows build/tests, Linux Vulkan,
all standalone engine jobs, documentation and engine template/list checks.
Code style failed on formatting only (three files); clang-tidy reported zero
findings. macOS and commit checks were skipped. Formatting workflow
47878521406 succeeded and published f191695. CI 47878521378 tested the
pre-formatting trigger 82f1dc3, not the corrected head. This documentation
checkpoint requests normal CI against the formatted sources; R3 remains
open pending verification and residual authorization hardening.

### R3.5 native authorization regression hardening

Normal CI 47884702418 passed on 24d6707, establishing the formatted R3
baseline. Registered enabled and available native snapshot metadata now
carries the translated-catalog guard, not just mounted metadata. Added
regressions for switching between independently accepted native groups and
base, withholding acceptance, disabling an alternative, rejecting obsolete
acceptance and changed folder evidence, and preserving the active selection.
New regressions require CI verification. The marker remains descriptive,
not a sealed authority type.

### R3.5 shared registered launch construction

The non-native entry point retains explicit order acceptance and delegates
snapshot construction to the independent candidate resolver using the original
review request order. Its enabled list retains the accepted mounted order.
Registered snapshot metadata uses local copy identity and accepted translated
metadata where mounted. Added equivalence coverage for the two entry points.
CI 47903792691 was still pending when this batch began; new changes are unverified.

### R3.5.1 corrected baseline and continuation

Normal CI 47905116935 and 47936452042 passed Windows build/tests,
Linux Vulkan, all fifteen standalone engine jobs, documentation and
engine template/list checks. Code style failed only formatting; tidy,
member declarations, comments and license checks passed. macOS and
commit checks were skipped. Formatting run 47936452164 passed and
published 2482b05; its bot push has no normal CI run.

Independent Linux GCC C++20 compilation of the common library and
seven RMS suites at 2482b05 passed all 84 cases. This is focused
verification, not the full CMake/platform matrix. The documentation
checkpoint triggers full normal CI without changing runtime sources.

The remaining sequence is R3.5.2 authorization contract hardening,
R3.5.3 typed diagnostics and override scope, R3.5.4 native authorization
regression audit, R3.6.1 consolidated verification and R3.6.2 owner
review and closure. Keep R4 resource work and R6 integrity mechanisms
out of this batch. Phase 2 remains gated.

### R3.5.2 registered authorization contract

The corrected baseline checkpoint 11e7057 triggered CI 47954033328.
The registered metadata guard is now private and can only be set, not
cleared through a public field. Registered discovery marks raw usable
observations as well as translated proposals and launch inventories.
Legacy resolution rejects a marked catalog even when its marked
entries are not mounted. This prevents accidental reuse, not deliberate
reconstruction of arbitrary catalog data by a trusted caller.

Both registered launch entry points now retain the reviewed request
order and original package references in their enabled inventory.
Only mountedMods supplies accepted resource precedence and translated
local dependency IDs. The descriptive native inventory remains stable
when the active candidate changes. Regression assertions cover both
entry points, order and reference distinction, snapshot stability and
refusal of raw, translated, enabled, mounted and native inventory
metadata by the legacy resolver.

The focused GCC C++20 common library and RMS test run passed all
84 cases. Documentation, license headers, comment and whitespace
checks passed. Full CMake/CI and clang-format/tidy/member verification
are pending; those programs and the compile database are unavailable
locally. Next: typed diagnostics, explicit acceptance scope and
candidate-specific authorization regressions. No engine or launcher
integration has been enabled.

### R3.5.3 package resolution failure evidence

Registered group proposals now include a typed failure code and local
copy, package and conflicting provider identities where known. Copy
selection, dependency ordering and version advice supply this evidence
at the refusal site, without interpreting diagnostic strings. Existing
text messages remain available for logs; failed proposals still publish
no catalog or order. Optional failure outputs reset on a successful
operation, independently of transactional data outputs.

A dedicated synthetic case covers missing and unusable copies,
ambiguous packages, repeated selection, missing dependencies, cycles,
hard conflicts, invalid version constraints, incompatible engines and
invalid inventory. It also checks failed proposal rollback and cleared
failure evidence on success. The seven focused Linux suites now pass
85 cases. Documentation, license, comment and whitespace checks
pass; normal CI and Clang checks remain pending. Extend the structured
evidence through installed review and native authorization, then finalize
warning lifetime and scope; do not interpret this batch as R3 acceptance.

### R3.5.3 installed and candidate review diagnostics

Group review and acceptance now return optional structured failure
evidence, distinguishing changed review evidence, unaccepted order,
hard compatibility, invalid compatibility and package resolution
failures. Installed review identifies official configuration refusal
and native selection requiring independent authorization. Native
candidate preparation retains per-candidate structured failures beside
its existing log messages. No failed review publishes a partial
configuration. Tests cover changed evidence, wrong accepted order,
stale official evidence and a native-dependent blocked base candidate.

All 85 focused Linux RMS cases passed; documentation, license,
comment and whitespace checks passed. Full CI and Clang checks remain
pending. Next: propagate typed failures into frozen launch selection
and finalize explicit session warning acceptance and identity scope.

### R3.5.3 frozen launch diagnostic propagation

Registered launch resolution and frozen native selection now expose
optional typed refusal evidence. The frozen plan retains independent
candidate failures and distinguishes unaccepted alternatives from
blocked groups, including their original package failure. Successful
selection clears the failure output; refusal preserves the active
snapshot. Regression assertions cover a blocked base candidate,
unaccepted native alternative, missing acceptance and successful
selection after refusal. All 85 focused Linux cases passed, as did
documentation, license, comment and whitespace checks. CI and Clang
verification remain pending. Explicit session warning acceptance and
target/profile identity scope remain the next implementation batch.

### R3.5.3 session-scoped warning acceptance

Installed reviews require adapter-supplied target ID, profile ID, profile
revision and fresh session token. Exact effective-game equality includes
this scope. Warning-bearing installed reviews now require an explicit
acceptWarnings decision, retaining private copies of the official and
group evidence. Compatibility warnings, mismatched or unknown versions,
and soft conflicts require consent; warning-free groups do not. Native
candidate preparation remains descriptive, and each accepted candidate
is checked independently before publication. Hard failures still refuse
launch regardless of consent. The adapter owns scope issuance and must
cover temporary choices in its revision; this is not persistent consent,
a hostile-caller boundary or byte integrity verification.

Tests cover refusal before consent, changed target/profile/revision/session,
missing scope, edited evidence, native consent, warning-free base and
failed cross-session selection preserving the active plan. Focused GCC
C++20 verification passed all 85 cases; documentation, license, comments
and whitespace checks passed. Full CMake and Clang verification remain
pending. Next: R3.5.4 native authorization regression audit.

### R3.5.4 native authorization regression audit

A previously accepted candidate that becomes blocked now returns its
fresh structured refusal (including package or hard compatibility
reason), rather than collapsing it into changed evidence. Removed or
mismatched candidate reviews still report changed evidence. Refusal
leaves the entire running plan unchanged.

Expanded registered native fixtures cover independent hard-incompatible
alternatives, a native-dependent overlay with a hard conflict, swapped
candidate reviews, duplicate inventory, candidate budget refusal and
frozen switching after failed fresh resolution. Warning acceptance,
dependency order, partial acceptance, stale scope, disabled candidates
and legacy bypass refusal remain covered by the existing fixtures.
This is common-layer verification; adapters still own mutation exclusion
and resource integrity. Focused GCC C++20 tests passed all 85 cases;
documentation, header, comment and whitespace checks passed. Full
CMake/Clang and platform CI remain outstanding. Next: R3.6.1 consolidated
verification and owner review, without enabling Phase 2.

### R3.6.1 consolidated verification preparation

Rebuilt all common C++20 sources and seven RMS suites from clean
objects with GCC on Linux; all 85 existing cases passed. Added a
registered loose-mount authorization fixture, then reran all 86 cases
successfully. It proves that inactive native and disabled resources
are not exposed by the loose stack, and a refused native mount leaves
the existing stack unchanged. The source call-site audit found no
engine or launcher adoption of the registered resolver. The requirement
matrix and owner checklist in content-system.md separate common-layer
evidence from deferred runtime enforcement. Corrected baseline CI
47954033328 was cancelled; subsequent runs remain queued/in progress.
Full normal CI remains a closure gate; no owner acceptance is recorded.

### R3.6.1 CI formatting recovery

Normal CI 47960473926 on 97cd5d1 completed: 20 jobs passed,
including Windows, Linux, all 15 standalone engines, documentation,
engine list and template. Code style failed formatting in four files;
clang-tidy on the changed source reported zero findings, member
declarations, comments and license checks passed. macOS and commit
checks were skipped under existing dispositions. Refresh the existing
branch-scoped formatter for all four reported files, verify the
layout-only diff and require normal CI on the formatted head.
No runtime behavior or owner acceptance changes in this checkpoint.

Formatter run 47991849081 succeeded and published 6ab6ab4; inspection
confirmed layout-only edits to the four reported files. Normal CI
47991849091 checks the preceding unformatted commit and repeats the
same formatting failure; its clang-tidy, other style checks, docs and
standalone engines passed. Require a fresh normal CI run on the
corrected tree before closing verification.

### R3.6.1 consolidated CI passed

Normal CI 47994004763 succeeded on 7ce96c881ff613a7de3a095456c0886b44c85dec.
All 21 executed jobs passed, including Windows and Linux, all 15
standalone engines, documentation, engine list, template and code
style. macOS and commit checks retain their existing deferrals.
Together with the 86 focused cases this completes R3.6.1 verification.
R3.6.2 owner review remains pending; no runtime adapter adoption or
Phase 2 authorization is claimed.

### R3 closure and R4.1 resource contract audit

Owner accepted R3-A through R3-F on 2026-12-08. R3 is formally closed;
R4 is authorized. Phase 2 remains gated. The verified runtime baseline
is 7ce96c8, CI 47994004763.

R4 execution plan and resource contract audit are in content-system.md.
The shared ContentStack now excludes root reluva.mod.ini from generic
archive indexing and deletion evidence, retaining nested ordinary
resources. Synthetic coverage exercises lookup, list, read refusal,
overlap reporting and preservation of nested resources. Focused GCC
C++20 regression testing passed all 87 cases. Full platform CI remains
pending. No engine adoption, archive-member enforcement or write
containment is claimed. Next: directory whiteout and replacement semantics.

### R4.2 directory whiteouts and replacement

Extend the existing deletion set with explicit trailing-separator
subtree whiteouts. Exact deletion behavior remains unchanged. The
shared stack applies subtree deletion to lower descendants only,
supports same-layer replacement and later restoration, rejects
ambiguous file/directory collisions, and records affected resource
provenance in priority order. Trusted official layers use the same
validation. No physical source deletion occurs. Synthetic coverage
includes neighboring prefixes, nested descendants, invalid and
duplicate whiteouts, failed mount preservation, and vanilla restoration.
Focused GCC C++20 tests pass all 88 cases; normal CI remains pending.
Community manifest whiteout syntax and virtual renames require later
contracts. Next: R4.3 unified lookup, enumeration and attributes.

### R4.3 unified visible resource namespace

Publish a normalized winning-file index only after layer validation.
Use it for resource reads, source identity, flat enumeration,
virtual entry attributes and immediate directory enumeration.
Implicit directories derive exclusively from visible descendants;
the root is always present and directories have no single supplier.
Invalid paths and failed queries preserve caller output. The existing
registered mount fixture also checks that inactive native and disabled
content cannot appear in attributes or root enumeration.
The focused GCC C++20 regression suite passes all 89 cases after
recompiling all direct ContentStack consumers. Physical file attributes,
explicit empty directories, streaming and integrity remain outside
this namespace contract. Normal CI is pending. Next: archive-member
addressing and authorized resolution.

### R4.4 container-scoped archive members

Add ContentContainers and a transactional plan-authorized builder
over existing Archive readers. Logical container identities are
normalized independently of member paths. Derive precedence and
kind from the plan's base, official and mounted mod origins; refuse
disabled or inactive native origins, invalid names and duplicate
origin/container rows. Reuse ContentStack for member visibility,
deletions and provenance. Adapter-supplied origin labels are not
physical evidence, and the adapter still owns complete inventory
and native intra-layer ordering. Synthetic reader and registered
mount coverage passes all 90 focused GCC C++20 cases. Full normal
CI, native archive adapters, generated writers and byte integrity
remain outstanding. Next: R4.5 provenance and overlap reporting.

### R4.5 resource provenance and overlap reporting

Add ordered resource history with layer kinds, whiteouts and exact
winning identity. Optional whole-resource reads compare consecutive
file contributions, including across deletion and restoration.
Unreadable contributions report unavailable comparisons and their
own read errors; no fallback or activation change occurs.
Container member histories use the same contract. Registered disabled
and inactive native resources have no history in the mounted view.
All 91 focused GCC C++20 cases pass. CI 48000602577 on b6be9d3 passed
all code and platform jobs but failed Markdown lint on five redundant
blank lines in this ledger; removed those blank lines without changing
the recorded evidence. Full CI for R4.5 remains pending. Next:
R4.6 consolidated verification and owner review.
