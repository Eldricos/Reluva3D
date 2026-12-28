# Visible computer cursor movement

The [completed AI milestone](ai-milestone.md) replaces the former final-second
preview with each plan's measured travel/press/release timeline. Timing still
applies with the cursor hidden. The installed raised/pressed hand now replaces the native arrow when its
resources are available. Measured 50 ms integer movement now also drives the
displayed travel; see the service-step comparison below. See the
[presentation fidelity pass](presentation-fidelity.md).

On Players, assign a computer through **Local Players / M**, then click
**Computer Cursor** or press **V**. This is independent of Traditional / Chess
Timer. It defaults to off and lasts for the frontend session. The private target
setting `classic_cursor` accepts only `0` or `1`; it adds no launcher checkbox.

With the option enabled, an animated pointer visits a visible computer's planned
cubes, highlights the selected prefix and builds the input one cube at a time.
Qu contributes two letters in a single cube step. The word enters the list and
scores at its existing scheduled submission time, with the existing word-length
sound cue. Computer strength, word ordering and submission cadence are unchanged.
Partial traces disappear if time expires or the player ends before submission.

The pointer is drawn inside the game framebuffer and follows the current board
geometry, including the installed perspective artwork or the prototype board.
It uses the installed raised/pressed hand images, with a native arrow fallback. The system pointer is hidden during visible
computer turns. The [human cursor pass](human-cursor.md) also uses the installed
hand during active human play when installed artwork is enabled. Handoffs,
results and leaving the game restore the system pointer. Its desktop position is never moved. F1 / End Player and Menu / F3 remain
available during tracing. Human input cannot submit words for a computer.

Background play keeps this option inactive: hidden words remain hidden and the
human gameplay pointer stays available. An all-computer roster still uses visible turns,
so its cursor option remains available even if background play was requested.
Disabling background play restores the session's saved cursor preference.

Replay resets the trace and word plan for the same board. New Board starts a new
plan. Clicking the word list during human play also submits the current selection or
typed input, using the same validation, repeat and dictionary-review rules as
Enter. History arrows retain their scrolling action, and clicking a completed
result still reviews that word's path.

No separate cursor bitmap or other new import file is needed; existing computer-capable
imports work unchanged.

## Reference evidence and native presentation policy

The owner previously corroborated an optional computer cursor control, separate
from background play and from Traditional / Chess Timer. In the supplied
`Boggle.exe` (SHA-256
`5768d2fbdaf5435deb2cc2e076f1756736f0178532195f73b2e19ee114395639`),
Classic setup at `0x41dceb` references the `MoveCursor` setting. The following
profile read stores its result at `0x488030`. The options code also reads that
setting at `0x44f19d` and writes it back around `0x44f1ef`. These read-only
observations establish a configurable option, not the native interpolation rule.
No disassembly or original cursor data was translated into this implementation.

The owner subsequently confirmed that the cursor visits cubes one at a time in
word order, then moves to the word list to submit. This is the same in Traditional
and Chess Timer. Clicking the word list also submits human selections in the
original. The implementation now follows these broad interaction rules.

The live animation follows each plan's measured cube travel, press, hold, release
and word-list submission timeline. Press boundaries advance the displayed input
by one cube, including a complete Qu face. Travel uses the native scene's cube
centers; the arrow follows the same 50 ms integer steps used to calculate those
boundaries, without consuming or rescheduling a word. Late frames can skip intermediate positions without causing
a catch-up burst of visible submissions.

The installed cursor/state mapping and service-step travel are now established;
whole-window/device latency remains unverified. [Thinking motion](idle-cursor.md)
now supplies measured acceleration and targets before word entry. [Playing-camera projection](camera.md)
now provides verified camera/grid geometry for the cursor destinations.
Pointer yielding is now implemented as described below; frame-for-frame VM and
OS cursor handoff matching remain part of presentation comparison. Selection, nominal timing and retirement evidence are
in the [completed AI milestone](ai-milestone.md).

## Validation

`boggle.unit.cursor` checks cube-to-list movement, Qu prefixes,
invalid geometry, drawing clips and strict settings. Scripted tests cover both
boards, both renderers and both turn modes, comparing cursor-on and cursor-off
final results. They also cover input isolation, Chess handoffs, manual ending,
expiry, quit/menu exits, Replay/New Board, background suppression and keyboard/
mouse setup controls. Word-list clicks are compared with Enter for selection,
repeats, invalid words and dictionary review. Pointer visibility must be restored after every exit.
All fixtures are invented and contain no retail cursor, board or word data.

The existing metadata-only `computer-check` now also previews every planned
path and verifies that previewing cannot consume/reschedule it. After the
[AI vocabulary correction](computers.md), its supplied-file survey covers
64 plans and 3,817 canonical submissions, including timing/motion metadata.
The optional game-data suite repeats that validation on the install and a fresh
external imported copy. No retail images or decoded word lists are exported.


## Service-step presentation comparison

Planned computer travel now holds a position between 50 ms service boundaries,
advances with the measured speed for that segment, and truncates each new screen
coordinate toward zero. Submission travel uses its separate speed. The same
movement primitive calculates the planner's deadlines and the displayed points;
linear interpolation across the whole segment no longer conceals diagonal
rounding or the final arrival check. The already measured press and release
boundaries still control cube highlighting and the raised/pressed hand.

This applies to runtime plans for all four computer levels, Original/Master,
both renderers and Traditional/Chess. Scene geometry still supplies the native
cube centers, origin and submit destination; this does not reproduce the
original random seed or OS cursor position. Stateless sampling uses active-game
time, so pausing or another player's Chess turn cannot accumulate cursor steps.
Late frames sample the current position without replaying intermediate clicks.
Hidden play, final words, scores and plan deadlines are unchanged. Standalone
legacy previews without a measured speed profile keep their earlier behavior.

The evidence is the previously established service/movement contract at
`0x4015c0`, `0x403700` and `0x4039e0`, documented in the [AI milestone](ai-milestone.md).
No new claim about original idle wandering is inferred from it. An external
ASan/UBSan comparison against our preceding authored motion implementation
checked 5,000 invented plans: press/release/deadline values matched exactly,
and 271,752 cursor boundary samples completed without sanitizer findings.
This is a native regression comparison, not a new original-executable oracle
run. All probe sources and output remain outside Git.

Synthetic tests assert exact axis/diagonal positions, negative-coordinate
truncation, 640/800 scaling, distinct cube/submit speeds, early/late frames,
zero-distance arrival, invalid/stalled movement, host-clock limits and the
complete cube-to-list sequence. Plan previews on both board sizes also leave
word choice, deadlines and retirement unchanged. Existing game-loop tests cover
visible/background play, handoffs, pause/focus and exit cleanup. No game files
or new imports are required.

## Pending-word thinking movement

The [thinking-cursor implementation and comparison](idle-cursor.md#native-integration)
adds cached 50 ms positions before word entry. Frames in that phase contain no
selected cubes or mouse press. At the transition, ordinary travel begins at the
last thinking position, so the display and planner share the same origin and
revised deadline. Independent target randomness preserves vocabulary, holds and
native replay. The existing player/active clocks suspend the phase during pauses
and other Chess turns. Late samples remain stateless; hidden play uses the same
plan without displaying a cursor.

The subsequent [final-search pass](idle-cursor.md#final-empty-search-motion) keeps
the cursor moving without selecting letters after a common opponent's last word.
It preserves the established retirement time and restores the user pointer at
turn completion. The search preview shares active/player clocks, remains
stateless and is absent from background play and Mr. Boggle's immediate finish.

## Pointer yielding

[Player movement during a visible computer turn](idle-cursor.md#player-movement-during-a-visible-computer-turn)
now yields the software pointer at the service boundary. Repeated displacement
extends the wait; a stationary check restores the computer and resets thinking
velocity. Only its plan is delayed. Round timers, audio and lid state continue
normally, and human input still cannot submit for the computer. Background and
cursor-disabled play retain their existing schedules. Native tests cover both
boards/renderers/turn modes and expiry during a yield; OS pointer warping and
frame-for-frame device matching are outside this software-cursor comparison.
