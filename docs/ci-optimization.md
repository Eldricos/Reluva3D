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

### 2. Windows generator comparison (in progress)

Run the existing Visual Studio 2022 and Ninja/MSVC generators on fresh
Windows 2022 runners, with Release, x64 and tests enabled. No caches.
Build all targets and run the entire test suite on both.
Compare CTest names, labels and outcomes from JSON and JUnit artifacts.
Keep the Ninja log and Ninja statistics for per-edge timing analysis.
Measure configure, build, test and total duration. Accept only when both
builds pass, with equal test coverage and outcomes.

### Remaining phases

3. Add compiler caches: sccache for MSVC, ccache for Linux. Measure cold
   and warm runs and cache statistics; never cache test results.
4. Cache pinned dependency sources where useful, not build trees.
   Verify invalidation after compiler, dependency and header changes.
5. Separate standard pushes and comprehensive PRs. Retain full enabled
   engine tests and renderer checks in both.
6. Select affected isolation jobs on pushes, all jobs on PRs and on
   ambiguous or shared-code changes. Test the selection logic and keep
   automatic discovery, including disabled engines.
7. Cancel obsolete runs and evaluate duplicate push/PR work.
8. Restore macOS by opt-in runner verification, then Metal and tests.
9. Benchmark cold and warm builds and compare test inventories. Initial
   targets: cold Windows job under 20 minutes, warm under 10 minutes,
   minor-change warm under 5 minutes. Coverage takes precedence.
10. Document final modes and integrate after review.

## Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-12-10 | Keep Release on push | The interpreter and software rasterizer are slower in Debug. |
| 2026-12-10 | Keep the complete CTest invocation | Tests take less than a minute; filtering them buys little. |
| 2026-12-10 | Compare generators before caching | Isolate the generator effect on equal configurations. |
| 2026-12-10 | Keep Visual Studio support | Ninja is a CI option, not a new local build requirement. |
| 2026-12-10 | Defer test parallelism | Small potential gain and possible shared-state conflicts. |
