# Classic thinking-cursor evidence

The restored executable establishes that thinking motion is a separate state
from selecting and submitting a word. This page records the original-program
contract implemented by the native thinking cursor. It uses its own acceleration
and target selection, then starts word entry at the actual thinking endpoint.

## Observed contract

The service checks a 50 ms interval. With a pending word and positive thinking
budget, it moves toward a cube without pressing or adding letters. A target
already in progress is retained. When it needs another target:

- At 1,600 ms remaining or more, it draws a start index modulo the board's cell
  count, then scans forward with wraparound until it finds an eligible cube.
  If none is eligible, it ends the thinking phase.
- Below 1,600 ms, it chooses the first cube of the pending word's path instead
  of drawing a random index. This preference applies when acquiring a target;
  it does not immediately replace a target already being approached.
- Projection and client-to-screen conversion supply the destination. Reaching
  the arrival threshold discards the target rather than snapping the cursor to
  that center. No cube is clicked during this phase.

The constructor's thinking speed is 0.1 nominal pixels/ms. At a 50 ms service
interval this requests a movement vector of length five pixels. Each component
of the requested velocity can change by at most 0.5 pixels per service; the
floating component velocities persist between calls. The resulting screen
coordinates are truncated toward zero. This creates acceleration and reversal
behavior unlike the word-entry movement, whose component limits are zero.

An isolated axis probe starting at (100,100), approaching a point to its right,
observes X velocities 0.5, 1, 1.5, ... up to 5. The first ten X positions are
100, 101, 102, 104, 106, 109, 112, 116, 120, 125. Reversing the destination keeps
motion in the old direction until the retained velocity has decelerated.
These are invented coordinates and derived behavioral observations, not game
resources or reference screenshots.

The thinking budget is reduced by elapsed service time. Its expiry clears the
component limits and advances the state toward word entry. Consequently the
word-entry origin can depend on thinking motion. An implementation must reconcile
that origin with planned press/deadline times and keep presentation random draws
from accidentally changing native vocabulary selection. Merely drawing a wandering
pointer while retaining the old word-list origin is not original equivalence.

## Evidence and scope

The owner-provided `Boggle.exe` has SHA-256
`5768d2fbdaf5435deb2cc2e076f1756736f0178532195f73b2e19ee114395639`.
Classic's mode ID is `0x2af9`. The relevant entry points and observations are:

- `0x401110`: default thinking speed.
- `0x401638`: service interval gate.
- `0x401cd0`–`0x401e71`: pending-word thinking state, 1,600 ms threshold,
  target selection, eligibility scan and projection.
- `0x401f49`–`0x40206e`: movement, target retirement and budget transition.
- `0x4039e0`: normalization, component acceleration and integer coordinates.
- `0x402070`: transition into the ordinary word movement routine.

External probes use Reluva's independently authored x86 interpreter with invented
objects, cell positions, eligibility masks, random samples and time values.
They execute the original movement/normalization body; the CRT conversion is a
stand-in with its established truncation semantics. Full-service probes also
replace OS calls, board/object access and projection with controlled services.
No original instruction bytes, object dumps or oracle programs are included in Git
or loaded by the game engine at runtime.

The movement helper supplies 48 observations spanning zero/0.5 component limits
and destination reversal. Another 160 Classic service cases cover 16/25-cell
boards, five budget boundaries (1, 100, 1599, 1600, 5000 ms), four random samples,
and four eligibility masks. Target choice, wraparound, random-call counts,
no-eligible exit, initial acceleration and thinking countdown agree with the
contract above. These are isolated original-function observations, not complete
Windows turns or seed-equivalent AI runs.

A subsequent external comparison executes 672 original/native trajectories and
checks all 30,720 sampled positions and random-call counts. It spans 16/25 cells,
budgets 0, 1, 100, 1599, 1600, 5000 and 12345 ms, four random samples, four
eligibility masks and three starting positions, including a negative origin.
Controlled projection and OS services remain the same comparison limits.

## Native integration

`ai_thinking.cpp` independently computes integer points for each active 50 ms
service. The plan caches these points and starts ordinary word travel at the
last one. Its existing rounded pre-word budget is retained; actual cube press
and submission times can change because travel starts at a different position.
Thinking frames select no cubes, press nothing and consume no words. Previewing
an earlier or later frame has no effect on the cached plan. Focus/manual pauses
and Chess handoffs use the existing active/player clocks.

Target selection has its own deterministic native random stream, keeping the
word-selection and cube-hold streams unchanged. This preserves native replay;
it does not claim the original executable's seed mapping. First words, suffix
follow-ups and Mr. Boggle have no extra thinking phase. Background play uses
the same revised schedule even though its cursor is hidden. A plan is bounded
to one million thinking service steps and fails explicitly if that bound is
exceeded, without installing a partial plan.

A comparison against the preceding authored planner preserves vocabulary,
order, paths, cube holds, pre-word budgets and relative final-search waits for
64 supplied-data plans containing 3,817 words. Of those, 561 thinking phases
contain 62,975 cached positions; 1,252 cumulative submission deadlines differ
because of the actual thinking origins. Regression metadata therefore changes
for computer/background plans and their imported-copy checks. No dictionary,
scoring, resource or media payload changes.

`boggle.unit.thinking` covers acceleration, threshold/eligibility behavior,
invalid input and work bounds, phase transitions, suspended clocks, independent
randomness and replay. `computer-check` also previews and hashes every cached
thinking point across its supplied-data plans, checking that no letters/clicks
appear and that sampling leaves word/deadline state unchanged. The changed
motion/planner/cursor code passes the focused ASan/UBSan suite.

The final-empty-search phase and visible pointer yielding are implemented below.
Whole-window/device latency remains a separate comparison gap. Original binaries, disassembly, PCM, probe
code and raw observations remain outside all Git worktrees.

## Final empty-search motion

After a common opponent's last submitted word, its final search moves among
eligible board cubes with the same speed, acceleration, integer rounding and
arrival-without-snapping rules. Without a pending word, the 1,600 ms lookahead
condition cannot choose a first cube: every newly acquired target uses the
random-start/forward-scan rule even near expiry. There are no cube presses,
letters or further submissions. Mr. Boggle still retires on its last word;
an initially empty native plan still retires directly.

The native plan caches this final trajectory using the remaining work allowance
and the existing independent cursor-target stream. Sampling starts after the
rounded between-word gap, reaches the final thinking endpoint one service before
retirement, and holds it until the existing retirement boundary. Visible play
starts the search at the word-list submission point. Hidden play retains the
same schedule without displaying a cursor. Manual/focus pauses and inactive
Chess turns use the same active/player clocks as pending-word thinking. Replay,
late frames, manual ending, timer expiry and rebuilding a plan cannot create
extra submissions or carry search state into a new round.

Original evidence comes from Classic service `0x4015c0`, its empty-string branch
at `0x4020a9`, random target acquisition at `0x401d03`–`0x401dc6`, and retirement
at `0x4021a7`. The final wait is still the measured 10–16.999 seconds plus gap
and the next service, as established by `0x42f070`.

An external isolated comparison checks 1,344 original/native empty-search
trajectories and 108,912 service positions/random-call counts across 16/25 cells,
seven positive budgets (including 1, 1599, 1600 and 16999 ms), four random samples,
four eligibility masks, three origins and visible/background flags. With eligible
cells, it also checks that retirement occurs on the next service after expiry.
It uses invented objects/coordinates and stand-ins for CString, the empty search,
projection and OS callbacks; it does not test original dictionary search or OS
cursor latency. Original code remains outside Git and outside the engine runtime.

A separate comparison against the preceding authored planner preserves all word
choices, paths, cube presses/releases, cached pending-word thinking positions,
submission deadlines and millisecond retirement boundaries for 64 supplied-data
plans / 3,817 words. Final-search animation therefore changes no planned timing
or results. `computer-check` now previews final-search positions, verifies
stateless replay and records only metadata; only its digest and the matching
imported-copy row change.

The thinking suite covers random targeting with no pending path, empty/missing
random sources, visible/late/replayed final searches, rebuild cleanup, exact
retirement, manual/focus suspension and Chess clocks. The cursor suite compares
native game-loop pixels against the sampled search cursor on both boards,
renderers and turn modes, including its disappearance at retirement. During
search this compares the board/list/cursor region above the input strip; at
retirement it compares the full frame. These checks establish the native
integration, not full original Windows pixel parity.

## Player movement during a visible computer turn

The original samples pointer displacement before its movement/word service.
With cursor movement enabled and background play off, an eligible displacement
saves the computer position once, displays the player's pointer, and defers its
next service. The next displacement check is 350 active milliseconds later
(300 ms future service timestamp plus the 50 ms gate). Further movement seen
at that check defers it again without overwriting the saved computer position.
When the pointer is stationary at the check, the computer restores its saved
position, zeroes both component velocities and resumes. Its pressed-cube guard
suppresses yielding. Background/cursor-disabled paths skip this arbitration.

Evidence is the verified executable's `0x401638`–`0x401792`: the service gate,
configuration/background checks, observed versus stored coordinates, pressed
state guard, saved position, future service timestamp, restoration and velocity
reset. An external isolated comparison covers 192 controlled original/native
input streams, 297,792 sampled arbitration states and 21 restoration boundaries.
It includes enabled/disabled and visible/background flags, pressed states,
stationary/repeated/reversed motion, valid/negative/unknown starting coordinates
and one-millisecond boundary samples. OS reads/warps and the normal service's
clock update are stand-ins; these checks compare arbitration, not a complete
Windows turn. Another 2,016 original/native thinking trajectories / 92,160
positions compare explicit zero-velocity recoveries while retaining the target.

`ComputerPointerYield` implements the service/check/restore rules. Visible play
freezes the computer preview at its last displayed sample while showing the
supplied mouse position. Late frames retain that actual sample time instead of
assuming the last display coincided with a service boundary. It does not submit or retire the computer during this interval.
On restoration, `ComputerPlan::resumeCursor` shifts that plan's word/retirement
schedule by the lost service time. If it interrupted thinking, the plan replays
the cached phase with a velocity reset at that service and recalculates word
travel from the new endpoint. The retained target and the prefix before the
reset are preserved. Cube holds, word choices and paths are unchanged. During
ordinary word travel the existing path resumes; final empty-search recovery
updates its remaining movement and delays its retirement boundary.

Round and player clocks continue running: taking the pointer can reduce the
computer's score in a timed game because fewer submissions fit before expiry.
It does not trigger a pause overlay, lid animation or audio pause. Manual/focus
pauses and Chess turn suspension still use their established active/player clocks.
Typing or clicking cubes cannot submit a human word for a computer. Manual end,
timeout, results and handoffs discard any outstanding pointer yield; Replay/New
Board rebuild all plan/yield state. Hidden play never receives this interaction.

Recovery is independently authored and bounded by the existing per-phase work
limit. Reset indexes are ordered, unique and bounded by the phase length. Each
cached phase replays its native target seed; subsequent cached phases retain
their existing target seeds. Word selection/hold randomness is unaffected. This
is a deterministic native policy, not a claim about the original global random
stream or native/original seed identity under arbitrary input.

Native checks cover the 50/350 ms boundaries, repeated motion, pressed/unknown
position guards, cancellation, backwards/saturated clocks, velocity-reset bounds,
trajectory prefixes, hold/word preservation, delayed retirement, both boards,
renderers and turn modes, blocked word injection and expiry while yielding.
The engine draws a software cursor and does not warp the host OS pointer. Exact
OS handoff pixels, cross-window cursor ownership and real device/frame latency
remain Windows/application comparison limits.
