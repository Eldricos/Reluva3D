# Boggle: outstanding evidence and limits

Companion to [inspection.md](inspection.md). These items are not verified
by the static inspection and must not become undocumented assumptions in code.

- Exact retail edition, patch level and original CD pressing. A 1997 PE
  timestamp and December 2000 copied-file timestamps are not release proof.
- The owner can run the original in a Windows VM and has confirmed Classic
  Original's timer, minimum length and scoring. Broader input, pause presentation,
  graphics, timing and network observations remain needed. See
  [Classic evidence](../../engines/boggle/classic.md).
- `cd/data.z` contents and independent local hashing. Its provider-reported
  SHA-256 is now recorded by the [source refresh](inspection.md#verified-source-refresh),
  but the 32 MiB transfer limit still prevents local archive inspection. No
  compressed installation archive was extracted or installer run.
- Full registry/CD lookup contract, marker semantics and behavior without
  the original CD. Strings such as `SourceDirectory` are research leads.
- Multilingual normalization and Spanish legacy-byte lookup aliases; AI and
  multilingual user dictionary behavior. English deferred review and native
  persistence now exist:
  [evidence and limits](../../engines/boggle/user-dictionary.md).
  Binary `.dic` structure and English membership
  are now validated: [dictionary specification](../../engines/boggle/formats/dictionary.md).
- English INSO entry/word-index decoding, rich definitions and supported
  query ordering are now implemented and validated; see
  [definitions](../../engines/boggle/definitions.md). Other reference-library
  APIs/languages and exact original pixel typography remain separate.
- Exact purpose of duplicate or unused-looking dictionary files. Determine
  the files the selected language actually opens before pruning an import.
- Original generator seed and shuffle equivalence. Native play uses an
  independent generator with fresh seeds; Classic adjacency, no cube reuse and
  complete multi-letter faces are confirmed in executable analysis.
- The five modes' board sizes, rules, scoring, timers, difficulty, player
  counts, camera behavior, animations and AI behavior.
- Original save/high-score file interoperability, multilingual dictionary
  behavior and original import/editor interoperability. English dictionary
  labels/defaults, Clear and immediate refusal are corroborated; the native
  editor is complete for the supported scope. Deferred
  scoring and path eligibility are corroborated by the owner in the VM.
  Native English user words persist separately from the original installation.
- Network wire protocol, DirectPlay/Third-i session model, host authority,
  timeouts, discovery, synchronization and interoperability.
- The separate title-sequence paths `Bitmaps/Title1.bmp`, `Bitmaps/Title3.bmp`,
  `Bitmaps/hasbro1.bmp` and `Bitmaps/hasbro3.bmp` are absent from both supplied
  expanded trees. `GS1CS.bmp` was incorrectly listed as absent earlier; it is
  present in both manifests and copies. See [frontend evidence](../../engines/boggle/frontend.md). Determine whether they are unused paths, require other
  packaging/extraction, or reflect incomplete resources before promising
  original menu/intro behavior. Present-file reader checks do not resolve this.
- Classic roll/lid and WAV playback now exist; the owner has corroborated startup,
  selection, writing, final-countdown ticking and expiry ringing in the VM.
  A subsequent VM check confirms distinct seven- and eight-letter cues replacing
  Writing; native Windows music/effects playback also passed the owner's test.
  Precise sequence timing still needs comparison. Full original overlays,
  full original frontend dialogs remain unsupported. Indexed timer AVI now decodes;
  the native Classic layout uses installed panels with approximate cube geometry.
  Cinepak intro and available mode-button animation now exist; exact original
  hover triggers, menu sound and audio/video latency still need comparison. Native selection and Classic setup now exist with installed
  selection artwork and a one-human Players confirmation. The owner has confirmed
  the original screen order and Escape behavior; the native post-intro stage
  order and Escape handling now follow those observations. Exact layout and
  full player configuration still need implementation/comparison. See
  [presentation evidence](../../engines/boggle/presentation.md).
- Exact UI layout and appearance across resource DLLs, fonts, palette modes
  and display settings. Successful media decoding is not a rendering match.
- A proven minimum runtime file set. The inspection proposes a conservative
  resource set; only dependency tracing and end-to-end runs can establish
  sufficiency for all original features. A tested Classic import set now covers
  the native English Classic Original/Master slice and existing detection markers
  (53 files with Classic/menu artwork and handwriting font, or the earlier 39/40/45/46/52-file subsets);
  the owner also confirmed that CD importing works. See
  [import scope](../../engines/boggle/import.md). It is not a full-game minimum.

Research evidence must cite a manifest SHA-256 and file offset/RVA or a
repeatable observation. Keep retail assets, dictionary entries, screenshots,
decompiler output and raw logs outside Git. Record confirmed results in the
inspection/specifications and remove an uncertainty only when evidence resolves it.

- WAV background music now supports the fifteen installed tracks and an independent
  launcher selector. Original CD-device music remains unsupported. Track timing
  and continuity still need VM listening checks; see [music evidence](../../engines/boggle/music.md).

The next presentation comparison is the new [Classic layout](../../engines/boggle/layout.md):
verify timer/word/score positions in both variants, then refine calibration and font. Native dice now use a consistent
projective plane with perspective-correct texture sampling. This does not block the existing playable Classic slice.
The owner has now confirmed both startup movies play.

The owner confirmed the installed Classic artwork works on Windows. The next
projection refinement retains measured tray corners; exact original camera,
the exact original orientation generator and fonts remain unverified.

The owner confirmed the projective dice refinement works on Windows and
observed the original auto-orient setting: aligned cubes when enabled, quarter
turns permitted when disabled. Native orientation settings now implement that
display choice. The original default and exact random-turn assignment still need verification.
The owner subsequently confirmed random orientations at start and no manual
rotation control; native interaction follows that behavior.

The owner confirmed the orientation update works. The next font pass adds
installed KPSI handwriting to the Classic word list with a native ASCII
rasterizer; exact original text sizing, weight and layout still need comparison.
See [font evidence and limits](../../engines/boggle/fonts.md).

The owner confirmed the handwriting update works. Native word-history arrows
now follow the measured original one-row direction/step behavior, with bounded
ranges, full-page keys and wheel support. Original font-dependent list capacity
and exact wheel/key behavior remain unverified. See
[history controls and evidence](../../engines/boggle/history.md).

The owner confirmed the word-history controls compile and work. The next native
Players step adds one human name with isolated persistence; original name-entry
workflow, original player database and multi-player/high-score associations
remain unverified. See [player naming and evidence](../../engines/boggle/players.md).

The owner confirmed name changing works. The native completed-round review now
shows final kept-word totals, selectable stored paths and direct replay/new-board
controls. Original Game Over dialog 16008 and word-review dialog 15700 are
identified, but exact original navigation and end-of-round lid state still need
VM corroboration. The setup routine's close/raise sequence is not evidence of
round-end behavior. See [results evidence and native scope](../../engines/boggle/results.md).

The owner confirmed native final scores work. All Words now discovers playable
English and saved custom words after adjudication, with potential points kept
separate from final score. Dialog 15700 establishes the original feature's
presence; original filtering, view navigation and INSO definitions remain
unverified. See [all-word discovery and limits](../../engines/boggle/all-words.md).

The owner confirmed the All Words update works. The native high-score table
now records finalized positive round scores in isolated storage. VM checks
confirm one shared Classic board across versions/durations and qualification
for manually ended rounds. A subsequent VM check confirms repeated names are
allowed and the board holds ten scores; native storage now preserves each
qualifying round, including repeated names and identical scores. Tie and zero-score qualification now match isolated original insertion checks;
original replay UI eligibility and score-file persistence remain unverified. See
[high-score scope and evidence](../../engines/boggle/highscores.md).

The owner confirmed the corrected ten-score table works, including repeated
player names. Normal Classic launches, menu re-entry and New Board now use
fresh native seeds; Replay retains its board/orientations. Tests and resource
tools retain explicit seeds. Original RNG equivalence remains unverified. See
[board randomization scope](../../engines/boggle/randomization.md).

The owner confirmed fresh boards and Replay work. The next Classic player
stage has an independent final competition-scoring model: shared words cancel
for every owner, after dictionary decisions finish. Original routines passed
16,384 isolated synthetic score comparisons, and four player controls plus
four opponent levels were identified in the DLL/caller. Live player turns,
AI timing/strength, the Traditional/Chess Timer options and full configuration
remain unimplemented and need VM corroboration. See [competition evidence](../../engines/boggle/competition.md).

Owner VM corroboration now confirms four player dropdowns containing previously
used human names and Beginner/Intermediate/Advanced/Mr. Boggle opponents, plus
end-of-round cancellation of shared words in human/human and human/computer
games. Original name-history restart persistence, player-turn sequencing and
AI timing/strength remain unresolved. See [confirmed player observations](../../engines/boggle/competition.md#owner-vm-corroboration).

The owner confirmed the competition foundation compiles and works. Native Players
now recalls saved human names through a dropdown, with a bounded per-target
most-recent history and version-1 profile migration. Original history lifetime,
ordering/capacity and on-disk format remain unverified. Additional live player
slots, computers and their turn/timing behavior remain future work. See
[human selection and native history policies](../../engines/boggle/players.md).

The owner has now confirmed the broad turn modes: Traditional gives each human
or computer a whole-round turn, while Chess Timer advances after each word.
Concurrent computer play and computer cursor movement are separately selectable.
Precise timer accounting, rejected/repeated-attempt turn boundaries and computer
strength/cadence remain unverified; the live turn controller is not implemented.
See [owner turn-mode observations](../../engines/boggle/competition.md#owner-vm-corroboration).

Live Traditional Classic now supports one to four local humans, with session
roster selection, full per-player rounds on the same board, hidden handoffs,
shared-word review and atomic final score batches. Broad turn/scoring rules
follow owner VM observations. Original multi-player dictionary-review timing,
name-slot edge cases and exact transition dialogs remain unverified; computer
opponents and Chess Timer are not implemented. See [Traditional scope and
validation](../../engines/boggle/traditional.md).

The owner confirmed Traditional works, then clarified Chess Timer: each player's
clock stops during other turns; repeats pass without adding another entry;
unknown words wait for review; short words show a notice; and expired players
do not end the match, with a finished/next-player notice on later rotation.
Local-human [Chess Timer](../../engines/boggle/chess.md) now implements this flow.
An external harness also matches 4,608 original positive-budget pause/resume
observations. Exact animation/dialog timing, no-path/short-attempt turn boundaries
and multiplayer review scheduling remain open; AI is still unimplemented.

The owner confirmed Chess Timer compiles and works. The next stage adds playable
turn-based Beginner, Intermediate, Advanced and Mr. Boggle opponents, including
all-computer rosters, using an independently written native strength/pacing
policy. Both turn controllers retain shared-word cancellation; computers stay
out of human history and the high-score table. New imports include `AI.dic`.
Original AI cadence/strength, exhaustion behavior, background play and cursor
movement remain open. See [computer evidence, limits and checks](../../engines/boggle/computers.md).

The owner confirmed the first computer-opponent stage compiles and works. A VM
check also established hidden background participation in both Classic turn
modes, final computer score then word-list presentation, and high-score
exclusion. Native [background play](../../engines/boggle/background.md) now adds
an independent Players switch and keeps computers out of the human rotation.
A further owner check confirms a continuous computer budget through switches,
visible current scores, full-budget computer completion when all humans end a
timed game early, and stopping with the last human in untimed play. The native
implementation incorporates these corrections. Original AI strength/cadence,
precise initial-start and intermediate dictionary-review timing remain
unverified. Optional visible computer cursor movement remains future work.

The next stage adds [optional visible computer cursor movement](../../engines/boggle/cursor.md)
for both boards and turn modes. It previews legal cube paths without changing
word plans, scoring or submission timing, restores the user pointer across
handoffs/exits, and stays inactive in background play. The original `MoveCursor`
profile references corroborate the option. The owner then confirmed ordered cube visits followed by moving to the word
list to submit in both turn modes, plus word-list click submission for humans.
Both are implemented. Exact highlighting, input progression and sound still
need comparison; interpolation and arrow appearance remain explicitly native.

The owner confirmed the cursor/list-submission stage works. The next pass
corrects [AI vocabulary and Classic search limits](../../engines/boggle/computers.md):
the first three levels use the auxiliary dictionary and a nine-letter prefix
boundary, while Mr. Boggle uses the complete main-dictionary board vocabulary.
Eight isolated original entry-point probes and six recursive boundary probes
agree, including the final-Qu edge. The former native minimum+N caps are removed;
sampling, ordering and pacing remain native, and full original AI equivalence is
not claimed. Mr. Boggle-only rosters no longer require the auxiliary file.

The owner then confirmed that Mr. Boggle tries longest words first and ends when
all its words are found in timed and untimed play. This pass also implements
those rules, avoiding an extra empty Chess turn after its final word.
Common-opponent sampling/order, Mr. Boggle equal-length tie order and all thinking
cadences remain native policies; common-opponent exhaustion needs a separate
reference check.

The next pacing pass measures the common opponents' base-word thinking delays.
An isolated harness runs original selection/configuration/timing with invented
candidate lists: 2,304 timing contracts match, covering level, candidate-count
scarcity, successive base-word attempts, Classic minimum lengths and background
flags. The native planner now applies these measured bounds to its retained
words with repeatable native jitter. Its sampled lists and related-word behavior
still differ, so this is not full original AI cadence. Mr. Boggle retains its
native one-second interval. See [thinking-time specification and limits](../../engines/boggle/thinking.md).

The owner confirmed the base-word pacing stage works. The next bounded pass
adds selected `S`/`ES` [plural follow-ups](../../engines/boggle/plurals.md) for the
common opponents. Ninety-six isolated original contracts verify selection,
non-consuming preview, consuming advancement and zero extra thinking; two more
verify first-eligible-plural classification. Native disjoint pairing preserves
the selected legal-word pool and uses a one-second presentation interval.
Original probability gates, full candidate order, other suffixes/shared-prefix
groups and exact cursor/submission timing remain open. Mr. Boggle is unchanged.

The next stage extends common groups with [bounded past forms](../../engines/boggle/past-tense.md):
append `D` after final `E`, append `ED` after measured consonant endings, or
double a final consonant before `ED` when the preceding letter is a vowel.
16,224 isolated classifier contracts, 48 selection/timing contracts and 96
base/plural/past ordering contracts match the original. The native grouping
pass preserves prior plural pairs and the selected legal-word pool, with one
thinking phase per root and native follow-up presentation intervals. Other
suffixes, shared-prefix groups, probability gates, full candidate ordering,
original cursor/submission cadence and Mr. Boggle timing remain open.


The Classic AI behavior milestone now replaces native vocabulary samples/hash
ordering, suffix-pair construction and fixed cadence with measured difficulty
gates, small-pool fallback, suffix/ending/prefix recognition, stable Mr. Boggle
ties, nominal travel/hold schedules and empty-search retirement. Whole-plan
comparisons include supplied-board candidates. See [the milestone specification](../../engines/boggle/ai-milestone.md)
for evidence and closure scope. Native randomness, geometry, idle-pointer
presentation and exact whole-round VM timing remain documented differences;
other languages and network play remain separate milestones.


The [Classic gameplay edge pass](../../engines/boggle/edges.md) now freezes
foreground/background clocks on focus loss, defers multiplayer dictionary
review until all players finish, shares approvals across subsequent reviews,
expands keyboard Q to Qu, and corrects tie/zero-score qualification. Short/no-path
Chess turn behavior and manual pause commands were subsequently corroborated
by the owner: too-short attempts keep the turn and show a notice; impossible
words cannot enter through either input method; Pause has no shortcut, and
minimizing/switching away pauses. Native incremental entry and mouse-only
Pause/Resume now implement those contracts. Exact keyboard path choice, pause
UI placement and audio pause behavior remain unverified.


The owner confirmed the live keyboard constraint, minimum-length notice and
manual-pause update compiles and works on Windows. The next
[presentation fidelity pass](../../engines/boggle/presentation-fidelity.md) uses
installed raised/pressed computer cursors and records measured camera/grid
contracts. Camera projection, animated cube overlays and exact dialog behavior
remain separate comparison work; original pause audio and round-end lid state
are pending VM observations.


The owner confirmed the installed computer cursor pass works on Windows. The
[playing-camera pass](../../engines/boggle/camera.md) now replaces the tray fit
with measured final poses and a native perspective camera. The original
initialization poses were not the playing poses: opening frames 42/43 adjust
them, and the real viewport is 640x480. Screen-coordinate and depth contracts
match the supplied retained-mode math within documented tolerances. Mesh shapes,
moving cube overlays, original dialogs and pause audio remain unverified.

### Settled dice during lid transitions

The owner confirmed the preceding playing-camera build works. Native settled
dice now overlay the lid video with observed per-frame clipping and camera
poses for both variants; see [lid composition](../../engines/boggle/lid-animation.md).
Original mesh shading and VM appearance comparison remain outstanding. The
subsequent [human cursor pass](../../engines/boggle/human-cursor.md) corrects
the earlier roll/tumble assumption: the supplied AVI already contains the
covered-tray shake. This does not resolve the existing question
about the original lid state during round-end review.

### Human gameplay pointer

The owner confirmed the settled-dice lid build compiles and works. The next
[human cursor pass](../../engines/boggle/human-cursor.md) uses the existing
raised/pressed hand for active human play and restores the system pointer on
focus/window exit, modal views and round transitions. Exact original dialog
cursor behavior and whole-screen Windows appearance remain unverified.

### Complete cube geometry preparation

The owner confirmed the human hand-cursor update works. The next
[cube preparation stage](../../engines/boggle/cube-geometry.md) validates the
complete rounded/angular meshes, measures uniform scale, identifies six letter
groups and adds optional script imports. Full cube-body rendering, original
lighting and the settled full/one-sided visual choice remain unverified. A
face-only preview omitted the cube shoulders and was rejected; no gameplay
renderer change from that experiment is included.

### Complete cube rendering

The owner confirmed the cube-preparation build compiles. The next
[renderer pass](../../engines/boggle/cube-renderer.md) draws full installed
bodies with upward lettering, material/normal shading, depth-tested picking
and matching computer centers in both variants. Source +Y is a canonical
settled face; side-letter assignments, complete rolled orientations and the
original full/one-sided switching remain unverified. Native Lambert/Gouraud
lighting uses measured scene inputs but does not establish original specular,
shadow or palette behavior. Whole-screen Windows/VM comparison remains open.

### Physical die sides and poses

The owner confirmed full cubes and upward letters render correctly. The next
[die orientation stage](../../engines/boggle/die-orientation.md) retains the
six supplied faces, binds them to measured source axes and rotates full geometry,
normals and picking. External read-only checks match all 96 settled-pose cases
and all six face-input bindings. Original seeded shuffle, exact side bitmap UV
orientation and original full/one-sided switching remain unverified. This stage
preserves native board generation and introduces no retail data into Git.

### Cube texture mapping

The owner confirmed physical side letters and full cube rotation work. The next
[texture mapping correction](../../engines/boggle/cube-textures.md) applies the
original loader's horizontal U mirrors on rounded input faces 1, 2, 4 and 5.
An external read-only probe checks all six faces of both supported styles with
three asymmetric invented vertices each (36 checks). Angular previews remain
unchanged; rounded previews change side lettering while top alignment and picking
remain covered. Native texture filtering and exact whole-screen matching remain
comparison work, along with full/one-sided switching and the cube-style UI/default.

### Cube-style selection

The owner confirmed corrected side lettering works. The next
[cube-style stage](../../engines/boggle/cube-style.md) exposes the already supported
rounded/angular meshes through a per-target launcher choice. Automatic preserves
the previous available-resource policy. Three external profile/path checks
corroborate the original `CubeQuality` resource selection. The original UI's
label/default remain pending VM confirmation; native Automatic is a compatibility
policy. Full/one-sided switching, pause audio, dialogs and exact whole-screen
appearance remain comparison work.

### Manual-pause lid presentation

The owner confirmed cube-style selection works. The next
[pause presentation stage](../../engines/boggle/pause-presentation.md) uses the
installed closed-lid still during manual pause and restores the existing board
on Resume. Twenty-four external wrapper checks distinguish explicit-pause lid
calls from focus-only pause calls. This stage preserves existing clock/audio
behavior and uses immediate settled views. Original pause animation timing,
modal styling, audio and the lid state during round-end review remain comparison
work; no full-fidelity pause claim is made.

### Owner-confirmed pause, focus music and round-end flow

The owner confirmed that explicit Pause and Resume each animate the lid while
music continues. Focus loss pauses the game and stops music. Round end has no
lid animation. The [updated pause flow](../../engines/boggle/pause-presentation.md)
now follows these observations: focus suspends only the music channel, manual
pause closes/reopens on a separate focus-aware presentation clock, and round
end goes directly to review/results. This supersedes earlier still-frame pause,
continuing-focus-music and end-closing policies. Exact modal styling remains open.

### Dictionary-review dialog placement

The next [dialog-layout stage](../../engines/boggle/dialogs.md) adds a bounded
standard/extended Windows template reader and uses the installed Unknown Word
control placement. All 99 supplied templates decode, including 10 extended
layouts and 729 controls. Review actions remain tied to their logical choices;
mouse tests cover all four decisions in Original/Master with unchanged points.
Native fonts, colors, dialog-unit scaling and explanatory wording remain native
policies. Exact original dialog styling and the other modal screens remain open.

### Minimum-word notice placement

The owner confirmed the dictionary-review layout works. The next
[notice pass](../../engines/boggle/dialogs.md#minimum-word-length-notice) uses
the installed shared-message template for the short-word warning, including its
single active OK control. Three isolated button-mode checks corroborate the
source mapping. Original/Master tests retain frozen Traditional/Chess clocks,
focus nesting, keyboard/mouse acknowledgment and scoring. Native font metrics,
colors, wording and other dialog skins remain outside this placement claim.

### High-score dialog placement

The owner confirmed installed minimum notices work. The next
[score-table pass](../../engines/boggle/dialogs.md#high-score-table) derives all
ten row positions and Close from the installed template and fits its wider
client area to the native viewport. Ranking, persistence, retry and keyboard
behavior remain unchanged, with dedicated checks for replay guards and the
separate multiplayer-results Close target. Fonts, colors, unsupported mode
controls and exact original skill-column semantics remain native scope limits.

### Multiplayer results dialog placement

The owner confirmed the high-score layout works. The next
[match-summary pass](../../engines/boggle/dialogs.md#multiplayer-match-results)
uses the installed local-results template's four name/score rows and High Scores /
OK controls. Original/Master four-human checks preserve shared-word totals,
player review, rankings and event-batch guards. Nested rankings return to the
summary; direct rankings return to word review. These navigation keys and native
styling remain explicit policies, with exact original modal behavior, fonts and
skins still open for comparison.

### Settled pause view and toggle control

The owner confirmed the multiplayer results stage works. The next
[pause-control refinement](../../engines/boggle/pause-presentation.md#pause-control-and-settled-view)
leaves the installed closed lid unobstructed and changes the native Pause control
to Resume in place. Twenty isolated original command checks support a menu toggle
without constructing a modal dialog. Exact original paused-screen appearance is
pending the requested VM observation; the bottom control remains a native UI
choice. Existing lid, focus, music, clock and round-end behavior is preserved.

### Game-selection mode-button placement

The owner confirmed the pause-control refinement works. The next
[selection-layout pass](../../engines/boggle/frontend.md#installed-mode-button-placement)
binds the five mode positions from the installed template and fits available
button clips to their bounds. Only Classic launches; native labels, unavailable
mode notices and navigation remain. Exact Windows metrics, original hover
triggers, frontend skins and later setup-screen layouts remain comparison work.

### Multiplayer turn-handoff placement

The owner confirmed installed game-selection placement works. The next
[handoff pass](../../engines/boggle/dialogs.md#multiplayer-turn-handoff) binds the
installed next-player message and acknowledgment rectangles. Existing full-screen
privacy, Traditional/Chess budgets, retirement notices and input-batch guards
remain. Exact original Windows metrics, skinning and transition timing remain
comparison work; no turn, scoring or persistence policy changes in this pass.

### Player-name editor placement

The owner confirmed the installed turn-handoff layout works. The next
[name-editor pass](../../engines/boggle/frontend.md#installed-player-name-editor)
uses the installed name-entry field, caption and Save rectangles. Native Cancel
and footer help/errors remain, with unchanged input limits, selection, keyboard
controls, profile history and persistence. Exact Windows metrics, original skins
and registry/profile interoperability remain outside this placement claim.

### Local-player roster placement

The owner confirmed the installed name editor works. The next
[roster pass](../../engines/boggle/frontend.md#installed-local-player-roster)
uses the installed four selector positions and action buttons, with explicit
handling of combo popup heights outside the client. Native labels, dropdowns,
Installed roster portraits are now supported as described below. Editable combo
widgets and exact popup/font metrics remain comparison work. The owner subsequently confirmed that Cancel discards
all player-dialog changes. Native roster edits are now provisional until Done;
Cancel/Escape restores the previous names/types without profile/history writes.

### Classic setup options panel

The owner confirmed the roster Cancel correction works. The next
[options panel](../../engines/boggle/frontend.md#classic-options-panel) uses the
installed full Classic property page for timing, turn mode, computer settings
and auto-orient. Native Done/Cancel, keyboard controls and session-only storage
wrap that layout. Exact Windows metrics/skins, original property-sheet behavior,
exact trackbar/capture behavior and original settings persistence remain
comparison work.

### Round-length dragging

The owner confirmed the Classic options panel works. Native ruler dragging now
uses the existing nine-step duration mapping with final-release, focus, window
exit, No Timer and Cancel guards; see
[frontend interaction](../../engines/boggle/frontend.md#round-length-ruler-dragging).
Exact original Windows capture behavior and settings persistence remain open.

### Roster portrait resources

The owner confirmed round-length dragging works. The next
[portrait pass](../../engines/boggle/frontend.md#installed-roster-portraits)
adds a bounded independent DIB reader and uses the installed human/computer/empty
bitmap resources in their roster template controls. Draft type selection and
Cancel restoration drive the pictures without name heuristics. Native labels,
sampling and dialog metrics remain explicit policies; exact Windows static
control/skinning behavior remains comparison work.

### Player-name keyboard editing

The owner confirmed installed roster portraits work. The next
[keyboard-editing refinement](../../engines/boggle/players.md#keyboard-caret-and-selection)
adds a visible caret, movement, Shift selection and insertion/deletion within
the name in both installed and fallback fields. Save/Cancel and profile/history
policies remain. These are independently implemented native controls; exact
original edit-widget behavior, clipboard, IME and Windows metrics remain
comparison work. Native mouse caret/drag selection is implemented below.

### Player-name mouse editing

The owner confirmed keyboard name editing works. The next
[mouse-editing refinement](../../engines/boggle/players.md#mouse-caret-and-selection)
adds click placement, Shift-click and drag selection in installed and fallback
fields, with final-release and focus/window interruption guards. Ctrl+A retains
select-all; field-click now places the caret. Save/Cancel and native name/history
policies remain. Exact original edit-widget behavior, double-click selection,
clipboard, IME and Windows metrics remain comparison work.

### Original/Master selection placement

The owner confirmed mouse name editing works. The next
[version-layout pass](../../engines/boggle/frontend.md#installed-version-selection)
uses the installed Original/Master button and prompt rectangles. Native duration
controls sit below the template; existing keyboard navigation, Players gate,
remembered duration and fallback remain. Original bitmap skins, exact Windows
metrics and modal behavior remain comparison work. This changes presentation,
not board rules, player configuration or persistence.

### Version-selection background

The owner confirmed Original/Master selection placement works. The next
[background pass](../../engines/boggle/frontend.md#installed-version-selection-background)
uses the external `Bitmaps/GS1CS.bmp` loaded by original initialization. Ordinal
214 in the template does not prove an embedded bitmap exists. Runtime reads the
external file only; new imports include it optionally and old imports retain the
plain panel. Native scaling, control skins, fonts and original Windows metrics
remain comparison work. Board rules, clocks, Players navigation and persistence
are unchanged.

## Dictionary completion pass

Item 2 is functionally complete for supported U.S. English Classic Original
and Master. See [completion tracker](classic-completion.md),
[dictionary controls](../../engines/boggle/dictionary-editor.md) and
[definitions](../../engines/boggle/definitions.md). The previous sections are
historical milestone notes, not an outstanding requirement to finish those
already implemented English features. Exact font metrics/skins are tracked
under appearance, and multilingual modes remain outside the supported scope.
