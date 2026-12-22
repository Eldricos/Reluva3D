# Reluva3D CI optimization: plan

## Goal

Reduce standard push CI time without removing engine tests. Keep a full
Windows and Linux Release build, the full registered CTest suite, and
Linux renderer validation on pushes. Comprehensive pull requests must
also check every engine in isolation and the engine template.

## Phases

### 1. Baseline (complete)

Main commit: d591bc02c292132a7069c3103f3a88710a3be723.
Times below are from job log timestamps, excluding runner queueing.

| Main run | Configure | Windows build | CTest | Total job |
|---|---:|---:|---:|---:|
| [46100167960](https://github.com/Eldricos/Reluva3D/actions/runs/46100167960) | 41 s | 21:16 | 42 s | 22:49 |
| [46105369254](https://github.com/Eldricos/Reluva3D/actions/runs/46105369254) | 45 s | 22:50 | 45 s | 24:30 |
| [46698399863](https://github.com/Eldricos/Reluva3D/actions/runs/46698399863) | 38 s | 17:19 | 39 s | 18:44 |
| [46751931161](https://github.com/Eldricos/Reluva3D/actions/runs/46751931161) | 42 s | 24:57 | 46 s | 26:35 |
| [46775429250](https://github.com/Eldricos/Reluva3D/actions/runs/46775429250) | 44 s | 22:50 | 44 s | 24:28 |

Median build: 22:50. Latest Linux build: 8:38.
Both latest platforms registered 255 tests: 128 passed, 127 skipped
(game data unavailable), none failed. The coverage test passed.
Thirteen engines are enabled, New Worlds is disabled under MSVC, and the
testbed is always built. The Linux isolation matrix still tests New Worlds.

SDL3 and ImGui completed within 66 seconds of the latest Windows build
start; the emulation library completed at 3:32, the launcher and viewer
around 14:30, the tool at 19:11 and the test executable at 22:49.
These are cumulative completion times, not exclusive target durations.
Compilation and linking together consumed 93% of that job.

### 2. Windows generator comparison (complete)

Run the existing Visual Studio 2022 and Ninja/MSVC generators on fresh
Windows 2022 runners, with Release, x64 and tests enabled. No caches.
Build all targets and run the entire test suite on both.
Compare CTest names, labels and outcomes from JSON and JUnit artifacts.
Keep the Ninja log and Ninja statistics for per-edge timing analysis.
Measure configure, build, test and total duration. Accept only when both
builds pass, with equal test coverage and outcomes.

`48660586544` [passed](https://github.com/Eldricos/Reluva3D/actions/runs/48660586544)
with matching registrations, labels and outcomes: 255 registered,
128 passed, 127 skipped and no failures. All 15 isolation jobs passed.

| Measurement | MSBuild | Ninja |
|---|---:|---:|
| Configure | 51.4 s | 28.5 s |
| Build | 25:09 | 19:13 |
| Tests | 45.9 s | 47.7 s |
| Total job | 27:02 | 20:44 |

Ninja reduced compilation and linking time by 23.6%. This is one
same-revision comparison, not a guarantee of future run times.

### 3. Persistent compiler caching (complete)

Use sccache 0.21.0 with MSVC and ccache with the Linux compiler in the
full Ninja Release builds. Keep MSBuild uncached for test parity.
Restore only compiler-result directories, not build trees or test
results. Keys distinguish platform, configuration, runner image and
CMake inputs; the compilers' own cache keys cover compiler binaries,
flags, sources and included headers. Each successful non-PR run saves
an updated snapshot using its run ID and attempt; restore the newest
matching snapshot on subsequent runs. PRs restore but do not save.
Keep the Windows cache bounded at 1 GiB and Linux at 512 MiB.
Record cache statistics and timings. Cold and warm runs must both
pass full tests and Windows parity, and warm runs must show cache hits.
The isolation matrix remains unchanged until the next phase.

[Cold-cache run 48666140419](https://github.com/Eldricos/Reluva3D/actions/runs/48666140419):
Windows and Linux each recorded 781 cache misses and saved a snapshot.
Windows Ninja build took 23:54 (including cache population); Linux
build took 10:40. Windows cache occupied 82 MiB. Both Windows generators
registered 255 tests, passed 128 and skipped 127, with no failures.
All engine isolation jobs passed. The only failing job was Markdown
lint, due to a missing blank line in this plan. The documentation-only
correction also provides a warm-cache comparison without source changes.

[Warm-cache run 48670915165](https://github.com/Eldricos/Reluva3D/actions/runs/48670915165):
all checks passed, with unchanged Windows test parity. Linux restored
its snapshot and hit all 781 cacheable compilations; its build took
31 seconds (cold: 10:40), and the job took 2:15. Windows was allocated
a different runner image, so its image-specific key missed. It saved
a second snapshot after a 24:00 build. Allow a Windows fallback across
runner images within the same cache-tool version, OS, architecture and
configuration; sccache still hashes the actual compiler and inputs.
An exact image and CMake match remains the preferred restore key.

[Final warm-cache run 48675824035](https://github.com/Eldricos/Reluva3D/actions/runs/48675824035):
both platforms restored caches, with 781 hits and no misses each.
Windows build took 39.8 seconds and the job took 2:25; Linux build
29.7 seconds and the job took 1:53. Windows generator parity passed
(255 registered, 128 passed, 127 skipped), as did all other enabled
checks. Windows matched its original runner image; cross-image fallback
remains available but was not exercised in this run.

### 4. Dependency and isolation cache reuse (complete)

Restore the full Linux compiler cache in every isolation and template
job, with separate read-only restore namespaces. These jobs do not
publish competing cache snapshots. Keep the normal compiler content
checks and allow compatible fallback across Linux runner images and
CMake changes, as on Windows. Every isolated build still configures
with its own engine list, links and runs its complete test suite.

The full warm configuration takes about 20 seconds on Linux and 30
seconds on Windows, including FetchContent and CMake checks. Source
archive caching is deferred: the pinned SDL3 and ImGui sources are
already cheap to retrieve, and caching them would add transfer overhead
and source-validation complexity. Their compiled objects are already
covered by the compiler caches.

Run a small compiler probe before each full Ninja build to check that
unchanged input, modified source, modified dependency headers and changed
compiler options produce correct executable results, rebuilding from
scratch each time. Reset cache statistics before the normal build so
probe operations do not distort Reluva timings. Compiler version changes
remain to be checked during final clean and changed-input benchmarks.

[Step 4 run 48685253722](https://github.com/Eldricos/Reluva3D/actions/runs/48685253722):
all checks passed. Both full builds hit 781 cached compilations and
passed all five probe cases (one hit and four misses). Windows built
in 31.8 seconds, Linux in 26.8 seconds. All 15 isolation jobs restored
caches and passed; 14 hit rates were 98.81–99.21%, New Worlds 81.37%.
Isolation builds took 24.1–43.9 seconds and the template built in
27.1 seconds (96.51% hits). Windows parity remained 255 registered,
128 passed, 127 expected skips and no failures.

### 5. Standard and comprehensive modes (complete)

Keep one workflow so the test configuration cannot drift between modes.
Pushes run standard CI. Pull requests run comprehensive CI, including
all standard checks and MSBuild, Windows generator parity, the engine
template, Doxygen and commit standards. Manual dispatch defaults to
comprehensive and also offers standard and clean modes. Clean mode runs
the comprehensive build checks without compiler cache installation,
restore, launchers or save. Commit standards remain PR-only. macOS
remains disabled pending runner verification in phase 8.

| Check | Standard | Comprehensive | Clean |
|---|---|---|---|
| Windows Ninja, Linux Ninja, full CTest and Linux rendering | Yes | Yes | Yes |
| All engine isolation jobs | Yes | Yes | Yes |
| Style, documentation links and Markdown | Yes | Yes | Yes |
| MSBuild, generator parity, template, Doxygen | No | Yes | Yes |
| Commit standards | No | PR only | No |
| Compiler cache | Yes | Yes | No |

At phase 5, no engine selection is performed. Schedule and duplicate
push/PR cancellation are deferred to later phases. Verify job selection
on a real push, then comprehensive and clean mode during integration.

[First standard run 48689552394](https://github.com/Eldricos/Reluva3D/actions/runs/48689552394):
2:41 elapsed, including all 15 isolation jobs. Windows Ninja and Linux
both registered 255 tests and had no failures, with 781 cache hits each.
Windows built in 39.0 seconds and Linux in 26.1 seconds. MSBuild, parity,
template and Doxygen were correctly skipped. The only failure was a
Markdown heading-spacing error, corrected with this benchmark record.

[Successful standard run 48690179822](https://github.com/Eldricos/Reluva3D/actions/runs/48690179822):
all enabled checks passed in 2:41, including all 15 isolation jobs.
Windows built in 41.0 seconds and Linux in 26.6 seconds, each with
781 cache hits and no misses. Both registered 255 tests and had no
failures. Hosted comprehensive and clean runs remain integration checks.

### 6. Engine-aware isolation selection (complete)

Standard pushes select isolation configurations using the complete
push diff, not only the last commit. Full Windows and Linux builds,
CTest and Linux rendering are unchanged.

| Change | Isolation | Template |
|---|---|---|
| Engine-local source or tests | Affected engines | No |
| Documentation-only Markdown | None | No |
| Shared code, testbed, CMake, CI or unknown paths | All | Yes |
| New branch, missing base, non-ancestor or empty diff | All | Yes |
| Pull request or manual dispatch (any mode) | All | Yes |

Disabled engines remain discoverable. Configuration and source folder
mismatches fail discovery. Renames are evaluated as deletion and addition,
so both affected engines are checked. The selector's regression tests run
before the matrix is generated. A job-level condition guards an empty
matrix.

[Step 6 run 48730286814](https://github.com/Eldricos/Reluva3D/actions/runs/48730286814):
all six selector tests, all 15 isolation jobs, template, full Windows and
Linux jobs and style passed. CI changes correctly selected all engines.
The only failure was Markdown heading spacing, corrected in this
record. The documentation-only correction also tests the empty matrix.

[Documentation-only run 48820684087](https://github.com/Eldricos/Reluva3D/actions/runs/48820684087):
the empty matrix and template were skipped correctly. Windows, style,
and documentation passed. Linux initially failed at package setup
(HTTP 403 from Microsoft's apt repository), then passed on attempt two.
All enabled checks passed; single- and multi-engine selection are
covered by the regression tests.

### 7. Concurrency and duplicate runs (complete)

Group automatic runs by workflow, event and ref. A new push cancels
an obsolete push on that ref; a new PR run cancels its obsolete PR
run. Manual runs have unique groups and cannot cancel one another.
Push and PR groups are separate: a push must never cancel a PR's
comprehensive checks.

To avoid losing isolation coverage after cancellation, look up a
successful push CI ancestor on the same branch, using read-only Actions
access. Compare that revision to HEAD, including any intervening
cancelled pushes. If no suitable ancestor is confirmed, select every
isolation configuration and the template. Changed-file style checks
also use the confirmed base when available.

Keep push and PR triggers independent for now. Suppressing pushes based
on an open PR introduces races, loses head-commit checks and could
prevent cache publication. PR checks use the merge revision and remain
comprehensive.

[Step 7 run 48829083916](https://github.com/Eldricos/Reluva3D/actions/runs/48829083916):
all enabled jobs passed, including the six selector tests and all 15
isolation builds. The selector confirmed the prior successful push
revision. Actual overlapping-run cancellation remains unexercised;
the native groups are scoped by event and ref.

### 8. macOS runner and Metal verification (blocked)

Restore the existing macOS 14 job with explicit Release tests enabled,
a nonempty CTest requirement and Metal reference-frame validation.
Record OS, architecture and Xcode version. Keep the runner uncached
until availability and correctness have been demonstrated.

Temporarily enable the job on pushes to the CI optimization branch only
to verify runner availability. All other pushes remain unaffected.
Manual runs may explicitly opt in with the macOS input; PRs opt in via
the repository variable RELUVA_CI_MACOS set to true. Neither opt-in
is enabled by default. Remove the temporary branch probe after review.
Do not make macOS required until it has successfully built and tested.

[Step 8 run 48831948085](https://github.com/Eldricos/Reluva3D/actions/runs/48831948085):
macOS was cancelled before any steps ran, with no available job logs.
All other enabled jobs passed. Remove the temporary push probe and
retain manual and PR opt-in; macOS remains unverified.

### 9. Final performance benchmarks (complete with limitations)

Compare full test inventories and outcomes, cache statistics and
Windows build and job times. Targets are cold Windows job under
20 minutes, warm under 10 minutes, and minor-change warm under
5 minutes. Coverage takes precedence over timing targets.

| Observed Windows benchmark | Build | Job |
|---|---:|---:|
| Latest main MSBuild baseline | 22:50 | 24:28 |
| Uncached Ninja comparison | 19:13 | 20:44 |
| Cold cache population | 23:54 | Not recorded here |
| Warm cache, phase 3 | 39.8 s | 2:25 |

The warm target is met by existing evidence. Cold Ninja narrowly
missed the job target; the cache population run is not a clean build.
Run a final clean comprehensive benchmark without macOS. Because
manual dispatch may not be available until the workflow is on the
default branch, use a temporary optimization-branch-only commit
message marker to select clean mode. The same cache conditions apply
as for manual clean dispatch. Remove this marker before integration.
Retain full Windows generator parity, all isolation configurations,
template and Doxygen checks.

[Clean run 48836017018](https://github.com/Eldricos/Reluva3D/actions/runs/48836017018):
all enabled checks passed in 31:40, including 15 isolation builds,
template, Doxygen and Windows generator parity. Ninja configured in
30.5 seconds, built in 21:49 and tested in 47.6 seconds (23:24 job).
MSBuild built in 25:09 and its job took 27:26. Both registered 255
tests, 128 passed and 127 skipped, none failed. Cold job target was
not met. Linux built in 9:11 and passed tests and rendering.

For a warm minor-change benchmark, temporarily clarify one AWE test
failure diagnostic (no behavioral or registration changes). Expect
only AWE isolation and the full platform tests. Restore this diagnostic
before integration.

[Minor-change run 48864001705](https://github.com/Eldricos/Reluva3D/actions/runs/48864001705):
all enabled checks passed in 2:29. Windows built in 36.0 seconds
and its job took 2:20; Linux built in 39.2 seconds and its job took
2:10. Both recorded 780 cache hits and one miss (99.87%), registered
255 tests and had no failures. Only AWE isolation ran, with 55
registered tests and no failures. The minor-change target was met.
Compared with the 24:28 main job baseline, Windows elapsed time was
90.5% lower (10.5 times speedup).

The cache probe verifies source, dependency-header and compiler-option
invalidation, not actual compiler or dependency upgrades. Such upgrades
remain unverified and should be checked when they occur, using a clean
run for comparison. Cold performance missed its target; no tests were
removed to meet it.

### 10. Integration preparation (in progress)

The temporary clean benchmark marker and AWE diagnostic change are
removed. The final workflow has no optimization-branch exceptions.
The following table describes the final modes.

| Check | Push | PR | Manual standard | Manual comprehensive | Manual clean |
|---|---|---|---|---|---|
| Full Windows and Linux Ninja builds and CTest | Yes | Yes | Yes | Yes | Yes |
| Linux renderer | Yes | Yes | Yes | Yes | Yes |
| Isolation | Affected or all | All | All | All | All |
| Engine template | Shared or uncertain changes | Yes | Yes | Yes | Yes |
| MSBuild and Windows generator parity | No | Yes | No | Yes | Yes |
| Style, links and Markdown | Yes | Yes | Yes | Yes | Yes |
| Doxygen | No | Yes | No | Yes | Yes |
| Commit standards | No | Yes | No | No | No |
| Compiler cache | Read/write | Read only | Read/write | Read/write | Off |
| macOS | No | Opt-in | Opt-in | Opt-in | Opt-in |

Pushes compare against a successful ancestor on the same branch.
Documentation-only changes skip isolation and template; uncertain
history selects all. Full tests are never filtered. Cache snapshots
contain compiler results only; fresh build trees are configured and
linked every time.

After integration, use Actions, CI, Run workflow to choose standard,
comprehensive (default), or clean. Select macOS explicitly for a
Metal verification attempt. A repository administrator can set the
RELUVA_CI_MACOS variable to true to opt in on PRs. Do not make macOS
required until a successful runner and Metal result are recorded.
Clean mode is available on demand; no scheduled cold rebuild is
introduced to avoid unnecessary runner consumption.

Review the final branch CI and a comprehensive PR run before merging.
Resolve commit-standard findings, including contributor sign-offs,
with the author before integration. No main or other development
branch changes are part of this preparation.

## Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-12-10 | Keep Release on push | The interpreter and software rasterizer are slower in Debug. |
| 2026-12-10 | Keep the complete CTest invocation | Tests take less than a minute; filtering them buys little. |
| 2026-12-10 | Compare generators before caching | Isolate the generator effect on equal configurations. |
| 2026-12-10 | Keep Visual Studio support | Ninja is a CI option, not a new local build requirement. |
| 2026-12-10 | Defer test parallelism | Small potential gain and possible shared-state conflicts. |
