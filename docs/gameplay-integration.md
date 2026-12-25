# Gameplay integration

Shared services belong in the frontend and System backend. Engines must not include SDL
headers or independently implement frontend preferences. Game settings inherit global,
engine and target values through GameTarget::settings.

## Capability contract and implementation status

To integrate a game, start from
[launcher-integration.md](launcher-integration.md): every launcher
feature, its hook and how to test it. This page holds the rules behind
them and the record of how each came about.

The declarations in src/engines/engine.h are opt-in contracts. The current
implementation and automated verification baseline are summarized below; the
later sections retain the historical integration notes. Retail runtime and
hardware certification remain separate from automated build and regression checks.

| Feature | Shared implementation | Required game integration | Status |
|---|---|---|---|
| Screenshots and gallery | Capture presented 2D/3D frames, PNG files under target data | Check rendering paths; respect hidden paused frames | Capture and list/preview gallery connected; tests pending |
| Continue Game | Select latest valid native save and pass resumeSave | Enumerate and validate saves; load during startup | Six engine integrations; offline regression coverage |
| Manual pause | Backend pause, input release, clock/audio suspension | Test timers and input; forbid pause during live network play | Engine applicability reviewed; runtime certification pending |
| Controller profiles | Store reusable device calibration and bindings | Implement action handling, axis semantics and contexts | Shared calibration, assignments and profile editor connected; opt-in calibrated event mode added; engine verification pending |
| Keyboard remapping | Capture keys, mouse and controller input, conflicts, reset and storage | Register action IDs and consume bindings | Engine adapters implemented; Add Binding takes any input; native synchronization varies |
| Mouse confinement | Backend focused window grab | Release in menus where appropriate | Backend and settings connected; tests pending |
| Fullscreen | Backend desktop/exclusive modes | Check engine video-mode requests | Backend and settings (Start In, Fullscreen Mode) connected; tests pending |
| Game window geometry | Per-target frontend persistence | Respect explicit geometry when engine requests a mode | Frontend geometry persistence connected; engine mode changes need verification |
| FPS limiter | Shared frame pacing | Verify simulation timing and declare safe cap | Engine-specific ranges and runtime bypasses implemented |
| Audio output | Enumerate SDL devices and fall back to default | Verify channel format, mixing and hotplug | Backend and Playback Device setting connected; tests pending |

## Screenshots

The player frontend reserves F12 by default; F11, Print Screen and Disabled
are alternatives inherited through screenshot_key. The SDL backend reads the
composed backbuffer before presentation on the shared 2D and GPU paths and
encodes PNG into games/<target>/screenshots. It does not capture paused frames.
The More / Screenshots window lists PNGs, previews a selected image and asks
before deleting it. Captures remain separate from original installations.
Current limitations: composed display resolution only, synchronous readback
and encoding, log-only notification, no thumbnail grid. Verify both rendering
paths, static screens, cursor rendering, shortcut conflicts, pause concealment
and PNG output; engines with unusual presentation paths may need integration.

## Resume support

Implement MetaEngine::savedGames(target) as a read-only enumeration of compatible
native saves in target.savePath (or a documented original save location). Return
SavedGameInfo with a stable opaque ID, display label and modification time in Unix
seconds. Validate game/release compatibility and reject corrupt, incompatible,
truncated or unsafe files. Do not follow untrusted paths outside the save directory.
Only advertise GameplayCapabilities::resume after the engine consumes
GameTarget::resumeSave at startup and can safely report load failure. Never
automatically overwrite a save when resuming. No generic memory snapshots.

The intended launcher selects the newest valid save and offers normal Start as
an alternative. Revalidate at launch, since files can disappear after enumeration.

## Action bindings and controller profiles

Use MetaEngine::inputActions(gameId) for stable, untranslated action IDs,
human-readable labels, context IDs and default bindings. IDs must remain stable
across releases. Define contexts such as gameplay, menus, text input, vehicle,
spectator and player index where needed. The shared frontend should store
device calibration and profile assignments; the engine resolves actions within
the active context, not by replacing raw key codes globally. Reserve frontend
hotkeys, preserve text input, support binding conflict checks within contexts,
and reset to native defaults. Wheel axes, pedals, force feedback and split-screen
controllers require individual verification. Existing native binding systems
should be adapted rather than duplicated. The launcher stores reusable profiles in `[engine:controller-profile:<name>]`
sections, with the registry in the global controller_profiles key.
The inherited assignment keys are controller_profile, controller_profile_2,
controller_device and controller_device_2. Explicit disconnected selections
remain inactive. Device preferences use GUID plus hardware serial when available,
then SDL connection path, and finally model ordinal. Connection paths can
change when moving USB ports or after driver changes; they are not guaranteed
hardware identities. Serial-based keys may require reselection
after upgrading. Identical devices without serials can be identified by
pressing a button in the launcher, but reconnect order can still change.
The launcher also offers live raw axes and button monitoring.

Shared calibration applies to System::readGamepad for player indices 0 and 1,
and to setGamepadForce. Engines consuming physical joystick events retain
the legacy behaviour by default. They may call System::setRawJoystickEvents(false)
to receive synthesized calibrated player-one events with six normalized axes
and standard pad buttons/hat. Do not interpret those events as arbitrary
physical axis/button numbers; do not apply calibration again. Call System::setJoystickEventPlayers(2) to opt into both players; Event::joyPlayer identifies the source. Use normalized polling for physical shifter buttons and raw axis samples.
Verify focus transitions, disconnects and held input before opting in.

Wheel calibration includes separate steering endpoints and centre, independent
pedal endpoints, inversion, combined pedals, clutch, dead zones, response
curves and force scaling. The launcher wizard samples axis zero for steering,
then detects pedal axes from movement relative to their resting positions.
Release other pedals before each sample. Calibration changes are saved only
on confirmation. A raw wheel's steering axis is still assumed to be zero.
Physical rotation-range programming remains driver-specific. Reluva scales
engine forces and supports adjustable hardware autocentre gain when SDL
reports support. Forces are stopped on focus loss, pause and device closure;
engines must resend their intended forces after resume. Hardware behaviour
still requires physical testing. GamepadState::clutch
is normalized from zero to one when calibrated; existing games can ignore it.
Native engine pedal requests are overridden only when a profile explicitly
specifies the corresponding axis.

## Shared action resolver

Use common/input_actions.h (input::Resolver) instead of implementing a new
binding parser in each engine. MetaEngine::inputActions returns input::Action
declarations (also aliased as InputAction). Each declaration has a stable
context, ID, label, default bindings and an analogue flag. Use ASCII context
and action IDs without dots or INI delimiters. IDs must be unique within a
context. Configure the resolver using the declarations and GameTarget::settings,
select the active context, call beginFrame before processing a tick, feed Event
values and calibrated GamepadState samples, then query value(actionId).
Supply nullptr for disconnected controllers. Do not feed gameplay actions
during text entry or focus loss. Context switches clear held state.
The resolver selects the strongest alternative; digital values use a threshold
and analogue values may be signed or exceed one for mouse motion.

Overrides use binding.<context>.<action-id> keys. Missing keys use native
defaults, empty values unbind, and semicolon-separated tokens supply up to
32 alternatives. Examples: key:W;pad:GamepadFaceDown, key:Ctrl+F, mouse:left,
wheel:up, motion:x, axis:0-, axis2:5+, pad2:GamepadFaceDown, joyaxis:3+,
joybutton:12, hat:up, clutch:1. Axis 0..5 means normalized stick/trigger
order; raw joyaxis and joybutton accept indices 0..31. A signed axis suffix
selects one direction; an unsuffixed axis supplies its signed value.
Raw event tokens only refer to the event stream the engine has selected.
The launcher captures supported keyboard and controller buttons and offers
explicit menus for other input types. Physical capture samples an armed resting
baseline and detects new button presses or significant axis movement. It emits
physical:/physical2: button tokens or physicalaxis:/physicalaxis2: axis tokens,
which resolve against the selected player's raw samples, not calibrated axes.
Use calibrated axis tokens for gameplay pedals that rest at an endpoint.
The editor checks duplicate and overlapping full/directional axis tokens within
a context, including equivalent key names. Cross-interface aliases (raw versus
normalized mappings) still require device-specific conflict validation. F11/F12, Ctrl+F5 and Alt+Enter remain reserved.

For native menu synchronization, engines must define a single authoritative
binding representation, import supported native mappings and translate
changes in both directions without overwriting unknown native commands.
Each engine reports what a title's own key configuration is to these
bindings (`GameplayCapabilities::nativeControls`): Launcher only (it has
none), Synced (opt-in two-way synchronization) or Limited (it has one that
can't follow, with a notice the launcher shows in its controls editor).
Clue and Cluedo expose every control: the four camera moves and Camera
Faster (Shift, held with a move), and `input::AdventurePointer`'s basic set
(`PointerCommands::kBasic`: the pointer, the left button, Escape and Enter),
whose mapped inputs reach the game as mouse and key events, so a controller
plays the menus and the board. The camera accepts keyboard, mouse, joystick
events and polled controller bindings, its controller defaults on the right
stick and D-pad as the left moves the pointer; native arrow repeat is
retained. Note entry and modal menus suppress camera input, and typed text
suppresses mapped keys. The adapter has automated build and regression
coverage; retail game acceptance remains open.
AWE's Murder on the Orient Express exposes inventory, game menu, save/load
menus and quick-save/load shortcuts in the adventure context. The adapter
calls native handlers, keeps Escape and ordinary pointer interaction native,
and suppresses polled actions during dialogue, movies, puzzles, menus, save
name entry, loading and locked scripts. Controller shortcuts require a fresh
press after returning to gameplay. And Then There Were None remains excluded.
Elite Force's id Tech 3 PlayerInput supports explicit launcher overrides of
movement, turning, looking, jump/crouch, primary/alternate attack and
modifiers in single player and Holomatch. Missing overrides leave native
bindings in charge; an explicit empty override suppresses standalone native
commands for that action. Compound native bindings, mod commands, native
mouse look and original analogue joystick behaviour remain intact. Overrides
are session-local and are not written into reluva.cfg; native control menus
continue to edit and save that file. Reset the launcher override to return
authority to the native menu. This is coexistence, not bidirectional menu
synchronization; native menus do not display launcher-only alternatives.
The shared adapter is disabled in menus, console/text entry and cinematics.
Sith (Jedi Knight and Mysteries of the Sith) exposes two virtual joystick
contexts. Explicit overrides map shared inputs to calibrated stick/trigger
axes and standard buttons before the existing WINMM translation. Unchanged
outputs preserve the original controller mapping; the game's Setup assigns
the resulting joystick controls to movement, weapons and Force powers.
Native keyboard/mouse input remains untouched, and the original joystick
enable setting still applies. Overrides operate when the hosted game hides
its pointer, not in pointer-visible menus. A connected physical controller
is required for each mapped virtual device. Negative directional axis
tokens produce positive magnitudes; use signed full-axis tokens to retain
direction, and native Setup for axis inversion. This is device-level mapping,
not native action-menu synchronization.
NFS II SE and NFS III expose a virtual DirectInput controller with explicit
steering, directional steering, accelerator, brake, stick/rotation, button
and hat overrides. The first controller must be connected at launch; a
second controller can provide sources for its virtual outputs. The original
combined pedal representation and native button assignments remain unchanged.
Virtual buttons can be assigned to physical shifter buttons or a clutch
threshold; a twelfth advertised button is now writable. There is no new
native analogue clutch axis, H-pattern gear-selection logic, or second
virtual device. Native keyboard and pointer events are not suppressed by
these device-level overrides. Mappings are active across the hosted game's
menus as well as racing, since no verified race-context signal is available.
Focus loss releases keyboard, pointer and virtual controller state and
stops force feedback; controllers must return to rest before rearming.
Software and GPU presentation both forward forces. DirectInput's existing
dead zone remains in addition to shared calibration. Native menu
synchronization and hardware testing are still outstanding.
AGE (Midtown Madness 2) exposes driving overrides for directional steering,
accelerator, brake, handbrake, horn, reverse, sequential shifts, transmission,
camera and HUD controls. Missing overrides retain native keys and controller
defaults; explicit empty overrides disable those actions. Calibrated inputs
from either assigned controller may be bound, subject to the native
Keyboard Only option. Resolved values use the existing PadDrive, driving
bits and shift fields so replay recording needs no format change. Shared
actions are gated by driving context, focus, menus, chat and replay playback.
The native control menu edits options.txt; with native synchronization
turned on in the launcher, its keyboard slots and the launcher's bindings
are kept in step at launch, at DONE and at exit.
Direct H-pattern selection, neutral and analogue clutch require simulation
and replay changes and are not advertised. Unreal's The Fallen exposes eleven gameplay overrides for movement, turning,
looking, jump, crouch and fire. Directional axes feed the existing scripted
player controls as proportional magnitudes; jump and fire retain native exec
calls on the rising edge. Missing overrides preserve the existing key path.
Explicit empty overrides disable the corresponding gameplay action.
The adapter clears state at focus loss, menu transitions and level teardown;
it does not run in paused gameplay, HUD menus, UWindow options, free camera
or letterboxed scenes. Numeric weapon keys and function-key bindings continue
to use the game's existing configuration. Native mouse dragging and console
input remain unchanged. The unidentified UE1 target and data viewer are not
opted in. Native control-menu synchronization and broader scripted action
coverage remain outstanding. NetImmerse's LEGO Alpha Team exposes twelve pointer-interface actions:
four proportional pointer directions, three mouse buttons, wheel up/down,
Enter, Escape and Space. Default controller bindings provide pointer
movement, clicking/dragging and basic keyboard navigation. Either assigned
controller can supply custom alternatives. Physical mouse and keyboard
input remain available; their held buttons are combined with the mapped
outputs so releasing one source does not release another. Focus loss and
quit confirmation release held inputs, and mapped inputs require neutral
before rearming. Pointer movement uses elapsed time with a capped step.
The mappings are active in menus and missions because the hosted game
draws its own pointer in both. They are device-interface mappings, not
mission-specific commands; native menu synchronization is not provided.
BOTF exposes eight interface actions for the currently implemented main
menu and setup screens: four proportional pointer directions, selection
(including dragging and holding timer arrows), dialog accept/cancel and
next multiplayer text field. The controller pointer is drawn separately
from the cached screen; native mouse input remains available. Focus and
screen transitions cancel pending presses, repeats and slider drags
without activating a button, and mapped inputs require neutral before
rearming. Mapped accept/cancel is restricted to dialogs rather than
triggering the main menu's Escape-to-quit shortcut. Text entry remains
native keyboard input. Strategy play and actual save/load and multiplayer
sessions are not implemented in BOTF, so no commands for those systems
are advertised. This completes the initial nine-engine adapter pass;
other engines remain to be assessed.

Generations and Harbinger now expose shared controller pointer and native
interface-key mappings through their existing platform event loops.
Generations supports left/right/middle clicks, scrolling, Escape, Enter,
Space and Tab (the native combat next-target key). Harbinger supports
left/right click, Escape, Enter and M (the native deck map shortcut).
Both expose four analogue pointer directions, allow either assigned
controller and retain native keyboard/mouse input. Mapped keys are
suppressed while entering text, and focus changes clear mappings.
Pointer motion is time-based with a 420-pixel/second maximum per axis.
A presentation-only marker follows the controller pointer while the
game's pointer is visible; indexed Harbinger frames currently use
palette indices 0 and 255. These are interface mappings. Generations
also exposes the Controls screen's 14 away and 17 starship actions, with
the game's defaults; overrides move an action's keys in play's copy of the
key map, controller inputs arrive as the same actions, and native
synchronization keeps settings.ini's maps and the launcher in step
(docs/engines/stgenerations/formats/menu.md). New Worlds has Game
Controls for its keys, mouse buttons and wheel (commit e041387e); testbed is not a game target. None of these adapters has been compiled or exercised yet. Keep that capability false until its consumer and native
defaults have been verified. Hosted engines should adapt their emulated
input interface, rather than injecting arbitrary key events globally.

## Pause and timing

Use System::getMillis for simulation time and poll regularly. The backend
manual-pause implementation uses Pause/Break and the existing focus-loss
suspension path. Only enable GameplayCapabilities::manualPause after testing
audio, held controls, timers, animation, physics, resume, and quit while paused.
Call setFocusPauseAllowed(false) during online sessions and other non-pausable
states, restoring true after leaving. This permission applies to both automatic
and manual pauses. Use setFocusPauseScreen to choose dimmed, normal or black
presentation; timed puzzles may require black.

Declare maximumSafeFps only when simulation and input remain correct at different
presentation frequencies. Zero means no shared override is certified. Do not
assume a rendering cap fixes frame-dependent physics. Test both VSync settings,
low rates and the declared maximum. The current backend pacing requires tests
on both presentation paths.

## Mouse, window and sound

The backend owns pointer confinement. Engines may call
System::setMouseConfinementAllowed(false) while menus or dialogs require a free
cursor, and restore true for play. Relative mouse mode remains authoritative.
Test focus loss, Alt+Tab, native dialogs and return to launcher.
Jedi Knight and Mysteries of the Sith release it while the game's menus
show its pointer, and allow it again in play, where the window holds the
mouse; untried by hand.

Keep the game's internal rendering resolution independent of its desktop window.
Test fullscreen toggling, exclusive-mode fallback, window resizes and return to
launcher. Audio device selection uses a preferred playback name rather than
ephemeral SDL device IDs. Identically named devices are currently ambiguous;
test default fallback, stereo and supported multichannel layouts.

## Per-game verification

Record tested capabilities and unsupported modes in the game's own documentation.
Include native save compatibility, supported action contexts, device types,
pause restrictions and tested frame-rate range. New games must not inherit a
capability solely because they share an engine. Test with locally supplied game
files; never commit original assets, save files or screenshots. Synthetic fixtures
belong in the engine's tests.

All new shared backend behaviour and capability contracts on this branch require
compilation and runtime verification before release.

## Shared input regression coverage

The common.unit.input_actions suite covers resolver alternatives, explicit
unbinding, overlapping axis assignments, modifier controls, player isolation,
focus loss, transient input and calibration math. The existing SDL virtual
controller suite covers device polling and rumble. Run both alongside the
engine-specific input tests before advertising a capability. These newly
added tests have not been executed on the development branch.

Input capture (Add Binding, see [Add Binding](#add-binding-one-way-to-bind)):
simultaneous axis/button motion is rejected instead of guessing a binding.
Raw directional axis capture requires a direction that is inactive at
rest and crosses the digital activation threshold; calibrated pedal or
clutch tokens are taken for a calibrated pedal. Modifier-only keys are
captured on release to allow the main key of a keyboard chord to arrive
first.

Stage 3 calibration: the wheel wizard begins with a neutral sample, detects
the steering axis from isolated motion, validates opposite steering endpoints
and checks the return to neutral before measuring pedals. Multiple moving
axes, shared clutch axes and same-direction combined pedals are rejected.
Profiles now support physical axis indices 0–31; the selected steering axis
is excluded from pedal autodetection. Legacy profiles default to steering
axis zero. Manual axis reassignment invalidates its previous calibration.
The wizard measures logical travel, not hardware rotation range.

Stage 3 auxiliary discovery: the live hardware monitor includes raw SDL
joysticks in addition to gamepads and wheels, including button-only devices.
Other joysticks are marked auxiliary and cannot start wheel calibration.
Primary player selection, identification and automatic assignment still use
only gamepads and wheels. Auxiliary runtime assignments and calibration are
not yet available.

Auxiliary assignment keys are `pedal_device`, `shifter_device` and their
`_2` variants. Each role is disabled unless explicitly assigned a raw
non-primary joystick. Duplicate role assignments are inactive. The shared
controller sample keeps auxiliary axes and buttons separate; action tokens
are `pedalaxis:0-`, `pedalbutton:0`, `shifteraxis:0+`, `shifterbutton:0`
and corresponding `2:` prefixes for player two. Disconnected devices
contribute zero. Raw auxiliary values are not calibrated yet; use manual
binding tokens until auxiliary capture and pedal calibration are added.

The physical binding editor can now select a primary, pedal or shifter
role for either player. Capture uses effective inherited assignments,
rejects disabled, duplicate or unavailable auxiliary roles, and emits the
role-specific tokens. The manual input menu also includes auxiliary tokens.
Raw axis capture still requires an inactive-at-rest direction; standalone
pedal calibration is a separate remaining task.

Standalone pedal calibration is stored by device preference key in
`[engine:pedal-device:<key>]`. The hardware monitor's standalone wizard
captures rest, accelerator, brake, optional clutch and a final rest check.
Axis zero is permitted; combined pedals need opposite travel from a shared
rest, and the clutch must be independent. Calibrated axes replace the
corresponding standard accelerator, brake and clutch outputs after primary
calibration, using the player's pedal curve and dead zone. Assigned calibrated
axes become neutral if the device is unavailable or the axis is missing.
Raw auxiliary binding tokens remain available independently.

Binding conflict checks now recognize redundant modifier-only chords and
known aliases between device-calibrated standalone pedals and standard
accelerator, brake and clutch bindings. Raw directions are conservatively
checked across the measured range, including nonzero rest positions. The
binding editor rejects new same-context conflicts and displays overlaps in
existing bindings without rewriting them. Unknown primary SDL mappings and
legacy raw versus normalized joystick events are not assumed equivalent.

For explicit connected primary controllers, the binding editor also checks
SDL button-to-button and axis-to-axis gamepad mappings, or raw-wheel button
order and calibrated steering/pedal axes. Gamepad axis mappings are treated
conservatively as full-axis overlaps. Automatic or unavailable devices and
unresolved legacy event mappings remain unknown; no bindings are rewritten.

Cross-type SDL mappings (physical axis to standard button and physical
button to standard axis) participate in primary alias detection. Normalized
joystick event aliases cover axes, buttons and D-pad hats per player; the
editor reports these as possible overlaps rather than hard conflicts when
the engine's event mode is unknown. Raw legacy joystick indices are not
assumed equivalent. Resolver alternatives remain strongest-value, not additive.

The shared resolver supports opt-in exclusive actions and confirmed binding
aliases. Earlier exclusive declarations reserve overlapping active inputs
within the current context; independent alternatives remain available.
Nonexclusive actions keep their historical behavior. Engines must explicitly
opt in and supply confirmed aliases; this is not yet enabled engine-wide.

Action declarations can specify a conflict scope independently of their
persistent binding context, plus an intentional sharing group. NFS uses the
controller scope for both steering directions and controller actions; the
three steering actions intentionally share their inputs. AGE driving overrides
and explicitly remapped NFS actions opt into exclusive resolver arbitration.
Native defaults remain unchanged; runtime hardware aliases are not yet supplied
by these engines.

Runtime controller samples now carry player-qualified hardware binding aliases.
The SDL backend caches primary aliases when opening the actual selected device
(including automatic assignments) and attaches auxiliary calibration aliases
when sampling connected pedals. Resolvers use those sample aliases alongside
explicitly supplied aliases; replacing or clearing a sample removes its mappings.
Exclusive AGE and NFS overrides consume them without SDL-specific engine code.
Mappings are refreshed on device reopen or profile/auxiliary assignment changes.

Exclusive arbitration is now enabled for explicit gameplay overrides in id Tech 3,
Unreal and each Sith virtual joystick, and for shared pointer/interface actions
in BOTF, NetImmerse, Generations and Harbinger. Accepted active tokens alone
reserve inputs: a suppressed intermediate action cannot block another independent
action. The split event/controller resolvers in Clue and AWE still need coordination;
Sith's separate player resolvers do not arbitrate across virtual devices.

Clue and AWE enable exclusive arbitration in both their event and polled
resolvers. A backend query identifies normalized joystick events at runtime;
when a matching polled binding is active, the transient duplicate event is
suppressed in favor of polling. Independent event bindings and legacy raw
events remain available. Existing repeat and edge-trigger behavior is retained.

Hardware and normalized event aliases can now be joined through their shared
standardized control for launcher warnings and split-resolver suppression.
The join is restricted to hardware-to-event pairs rather than unrestricted
transitive closure, preserving opposite-direction and player isolation.

Sith explicitly remapped virtual joystick outputs now share one runtime resolver
and conflict scope. Player-qualified action IDs avoid collisions while original
configuration keys remain unchanged. Native unmapped outputs remain independent.

Auxiliary samples are cleared before each read, including unfocused reads.
The resolver rejects auxiliary axes beyond the actual sampled axis count and
ignores invalid joystick player and axis indices rather than routing malformed
events to another player's controls. Regression cases cover these boundaries.

Primary controller recovery preserves a still-connected second controller,
including its force-feedback state. Automatic assignments prefer their last
opened device when available and skip the other player's active device.
Automatic preference is session-local and cleared on returning to the launcher;
if the previous device is absent, automatic selection may use another free device.

Newly opened primary devices require a neutral calibrated sample before input
or force commands are accepted. The arming sample itself publishes zero primary
axes and buttons; auxiliary devices retain independent sampling. The neutral
threshold is 0.15 in calibrated units and physical buttons must be released.
Unmapped raw axes are not used to decide neutrality because their rest positions
are device-specific; auxiliary rearming and raw-event recovery remain separate.

Auxiliary devices independently rearm after opening, disconnecting or losing
focus. Calibrated pedals must return within 15% of their measured rest-to-full
span, and physical buttons must be released. The arming sample is withheld
from raw and calibrated consumers. Uncalibrated axes and axis-based shifters
have no known neutral reference, so only buttons gate their rearming.

Device enumeration retains the ordinals of still-connected SDL instances and
assigns new instances unused ordinals within their GUID/serial/path identity.
Primary-only and auxiliary-inclusive enumeration use the same identity space.
SDL gamepad remapping refreshes the affected open controller's hardware aliases,
stops its force effects and requires neutral input before rearming. Other devices
remain open. Devices lacking a distinguishing serial/path cannot be reliably
identified across unplug/replug or process restart; ordinals are best effort.

Legacy raw joystick events now respect explicit player-one assignments and
exclude devices assigned to auxiliary roles or player two. Automatic selection
prefers an already opened primary controller, retaining support for legacy raw
joysticks. Device loss is delivered before a replacement is opened, and mode
changes release both players' event state. Raw axes retain their legacy values;
neutral arming for raw events is not yet implemented.

Legacy raw event sources rearm only after their buttons and hats are released
and the pending SDL event queue is drained. Focus loss also disarms the source.
Raw axis values are not used for arming because legacy devices may rest at
nonzero positions; axis motion is suppressed while disarmed but can resume
after digital controls are neutral. No synthetic axis events are generated.

Automatic controller preferences are persisted per game target and player after
play. They are hints, not explicit assignments: unavailable devices permit
fallback. Legacy raw input also prefers and records its automatic selection.
Player one avoids player two's remembered automatic device when another candidate
exists, unless both preferences name the same device. Explicit assignments
retain precedence. No device identity is inferred beyond SDL serial/path keys.

Runtime controller samples now include normalized joystick aliases only when
SDL is configured to emit normalized events for that player. The action
resolver joins configured and sampled alias sets before conflict checks, so
physical-to-standard-to-event overlap is recognized even across alias sources.
Raw event mode does not assume standardized event indices. Launcher mode
validation remains conservative until engine declarations are available.

Meta engines can declare raw or normalized joystick event mode and player count.
Startup applies explicit declarations, and launcher conflict validation uses the
same declaration. Normalized aliases are definitive only for declared players;
unknown engines retain possible-overlap warnings. All eleven action-binding engines explicitly retain the existing raw startup
mode for supported targets. Normalized mode remains available for future opt-in;
these declarations do not change any later engine-controlled event-mode switch.
Other targets retain the unspecified default.

The controller profile monitor displays raw axes/buttons alongside calibrated
primary output or standalone pedal output using the currently edited profile.
Primary previews reuse gameplay sampling and calibration without opening haptics
or changing runtime assignments. Automatic wheel pedal discovery is temporary
in the preview, so explicit calibration is recommended. The preview intentionally
omits runtime arming and combined device assignments and reports disconnects.

Game controller settings now offer a separate assigned-controller monitor for
both players, including profile-calibrated primary input, standalone pedal
overrides and raw shifter axes/buttons. Duplicate auxiliary assignments are
inactive, and unavailable calibrated pedals produce neutral overrides. Automatic
selection is an estimate based on saved preferences and connected devices;
monitoring does not change assignments, preferences, arming or force feedback.

The assigned monitor also previews declared actions by context using the shared
resolver and current calibrated samples. It reports binding overlaps using
connected hardware aliases and declared normalized event mode. Native controls,
keyboard/mouse and event-only inputs are not simulated; engine-specific runtime
arbitration and context changes may differ from the declaration preview.

Controller previews retain automatic wheel pedal discovery across frames in
separate caller-owned histories. Discovery resets on disconnect, instance or
axis layout changes, axis assignment changes and monitor closure. Expandable
comparisons show standardized input before response calibration alongside final
output (including auxiliary overrides in the assigned monitor). Raw physical
axes remain separately visible in the device monitor. No haptic handles are opened.

Assigned-device diagnostics now display reconnect readiness using the same
non-mutating neutral predicates as gameplay arming. Readiness is a current
sample assessment, not a live runtime latch; monitoring never suppresses inputs
or changes gameplay state. Shifter readiness checks buttons only. Regression
coverage checks held controls, missing axes, inverted pedal rest and unchanged
samples.

Force commands are sanitized to their documented finite ranges before profile
scaling. Wheel gain also limits spring saturation. Inactive effects release
hardware slots, failed updates recreate effects, and failed starts are destroyed.
Switching to an unsupported periodic waveform stops the previous effect rather
than leaving it running. Disconnected or disarmed devices cannot refresh rumble.

Wheel profiles support independent constant, spring, damper and periodic gain
multipliers, defaulting to 100%, plus optional constant-force direction reversal.
Spring gain limits both coefficient and saturation. The launcher can explicitly
inspect reported haptic/rumble capabilities and effect capacity without creating
or running effects. Capability snapshots are not proof that a driver can start
an effect successfully.

An explicit launcher diagnostic pulse uses a separate device handle, requires
focus and neutral calibrated controls, and respects profile vibration gains.
It uses a finite 250 ms duration and at most 10% command amplitude, with cleanup
on timeout, disconnect, focus loss, stop, monitor closure and launcher exit.
Wheel tests use sine only; non-wheel rumble is the alternative. Unsupported
square gameplay effects may fall back to sine; the reverse substitution is not
made. A successful start reports driver acceptance, not measured motor output.

Runtime haptic failures are reported once per opened device and effect category.
Non-wheel gamepads with rumble can substitute motor output for unsupported or
failed constant and periodic channels, without doubling successfully delivered
haptic effects. Spring and damper are not translated into rumble, and wheels
never use the gamepad fallback. Motor routing and clipping have regression
assertions; actual driver delivery still requires hardware verification.

NFS refreshes unchanged force commands at 250 ms intervals to allow recovery
from transient driver failures. Backend samples expose connection identity and
pre-sample neutral arming readiness; NFS resets its input and force cache on
replacement, capability change or suppressed input, including a reconnect that
occurs between polls. The guest's initial joystick layout remains unchanged.

AGE collision pulses are cancelled when driving input is inactive, force feedback
is disabled or keyboard-only control is selected. Cancelling clears the pulse
deadline as well as the hardware command. Invalid impact and strength values
are ignored. The shared direct-gear decoder is the first transmission primitive:
no active selector means neutral, a single supported selector means that gear,
and simultaneous or out-of-range selectors are invalid. Engine integration
and selector configuration are separate subsequent steps.

Per-player transmission settings now persist through the launcher: native,
sequential or H-pattern mode, clutch requirement and threshold, and standalone
shifter buttons for reverse and gears 1–8. Duplicate mappings invalidate the
selector profile; disconnected or wholly unassigned shifters report invalid,
not neutral. These settings are preparatory until engine integration is complete.

AGE offline driving now consumes player one's transmission profile. H-pattern
requests select neutral or a supported gear, require the configured clutch
threshold on engagement and reject direction changes above 1 m/s. Clutch travel
scales drivetrain coupling and engine braking; disengaged engines free-rev.
The shifter must pass through neutral after input release or disconnection.
Sequential mode selects the existing manual shift path. Multiplayer and replay
playback retain legacy controls pending recording and network compatibility.

The launcher supports explicit gear button capture on an eligible assigned
standalone shifter, requiring a released sample before a single button press.
Ambiguous samples and disconnections disarm capture; duplicate gear mappings
are rejected, and failed saves roll back. The assigned monitor displays both
players' decoded gear requests and configured clutch threshold status. These
are selector diagnostics, not actual vehicle gear or runtime arming state.

Analogue H-pattern selectors use one or two physical axes and explicit captured
neutral and gear coordinates. Position matching uses per-axis tolerance;
missing, overlapping, malformed and unmatched positions are invalid, rather
than treated as neutral. The same decoder is used by the assigned monitor and
AGE. Suppressed auxiliary reconnect samples are marked not ready. Axis changes
require recapturing positions; hardware stability and hysteresis are untested.

Each analogue position now records its assigned device and axis identity.
Legacy unsigned positions and positions captured with another device or axis
selection require recapture. AGE uses a shared stateful selector: replacement,
disconnection and suppressed input reset arming; neutral is required before
engagement. An engaged analogue gear has a 25% wider exit tolerance, but a
valid new selection takes priority. The monitor continues to show raw requests.

AGE replay version 4 records effective manual mode, direct gear requests and
full-precision clutch depression and threshold per frame. Playback uses saved
transmission controls rather than the connected hardware or current profile.
Versions 1–3 retain legacy transmission defaults. The decoder checks frame
sizes and transmission ranges. Multiplayer remains on the legacy input path.

AGE multiplayer now permits local sequential and H-pattern transmission controls.
Peers simulate their own cars and exchange existing position, velocity, RPM,
throttle and lamp snapshots; the wire format is unchanged and remote cars do
not reproduce the sender's actual selected gear or clutch position. Starting or
ending a network race and entering chat explicitly release local driving input
and reset the gear selector. Multiplayer replays remain unsupported.

NFS opt-in H-pattern mode maps player one's shared selector to the existing
12-button guest DirectInput device: button 1 is reverse, buttons 2–9 are
forward gears 1–8, and button 12 is the calibrated clutch threshold switch.
Neutral releases all gear buttons. These reserved buttons replace native and
remapped inputs in H-pattern mode; buttons 10–11 and POV remain available.
Configure direct gear bindings in the guest if it supports them. The clutch
switch does not add analogue clutch physics to the guest; an analogue clutch
can separately be mapped to an available rotation axis through action bindings.
Native and sequential modes retain the existing guest button mappings; guest
transmission options still need to be configured in-game. Direct gear support
in individual NFS executables has not been verified.

NFS reserved virtual gear/clutch actions are now excluded from the runtime
binding resolver and launcher conflict checks while H-pattern is selected.
Existing overrides are preserved for native mode. The launcher labels these
outputs as reserved and explains guest binding requirements and the current
player-one/engine limitations.

Analogue shifter position capture averages eight consecutive launcher samples.
Capture is enabled only when each axis spans at most half the configured
position tolerance. Invalid samples, assignment or axis changes, and gaps in
sampling discard the window. Runtime gear selection and hysteresis are unchanged.

Wheel and standalone pedal wizard captures also average eight consecutive
launcher samples, requiring every raw axis to remain within a 0.04 normalized
peak-to-peak spread. Each wizard step starts a fresh window. Held buttons,
invalid samples, interrupted sampling, changed axis layouts and device loss
prevent stale samples from being captured. Existing travel and axis-conflict
checks use the averaged values; no runtime filtering is introduced.

Optional runtime analogue smoothing is configured per controller profile with
`analogue_smoothing` (0 by default, maximum 0.10 normalized units). The SDL
polling and normalized event paths share a time-based 12 ms smoothing time
constant for small increases in magnitude only. Releases, reversals, endpoints
and changes outside the selected band pass immediately. Physical axes, buttons,
raw auxiliary bindings and clutch thresholds are unchanged. Device readiness or
identity changes, focus suspension, profile changes and gaps over 100 ms reset
history. The calibration preview remains unfiltered.

Focus loss and manual suspension disarm primary and auxiliary controls, stop
forces, and reset smoothing. Unfocused primary polling returns neutral,
unavailable input. Resume requires fresh neutral arming samples. Losing player
one's primary closes only that device, preserving player two's smoothing and
force state. Normalized event history emits a player-specific removal before
publishing a changed primary or auxiliary instance's state.

Force delivery failures use independent retry cooldowns for constant, spring,
damper, periodic, rumble and automatic centring commands. Repeated active
failures back off from 100 ms to a maximum of 1600 ms; successful delivery or
suspension resets history. Stop requests bypass the cooldown. Haptic open,
hardware gain and stop failures are logged once per opened device and category
with the SDL error. Existing gamepad rumble fallback remains in use; a failed
physical stop cannot be guaranteed by software alone.

Split event/polling resolvers mask duplicate joystick events without erasing
held event state. Recompute suppression each frame; a held event becomes
available again when its polled owner releases, even without a new SDL event.
Only bindings accepted by exclusive arbitration can suppress event input.

SDL axis-to-axis hardware aliases distinguish positive and negative ranges,
including inverted stick profiles and split trigger mappings. A full raw axis
still overlaps either sign. Wheel steering with a shifted calibrated centre
retains a conservative full-axis alias in the SDL gamepad layout. These aliases
are shared by runtime arbitration and launcher conflict warnings.

The assigned controller monitor now compares primary pre-calibration axes,
calibrated values including auxiliary pedals, and optional filtered values.
Live action previews consume the filtered sample. The monitor uses independent
filter history per player and actual SDL device instances, resets on settings
changes or interrupted sampling, and does not simulate gameplay neutral arming.
No force feedback is applied by this preview.

The launcher force capability inspector reports driver inspection errors and
session-local historical force warnings by device, including warnings retained
when gameplay handles close. The explicit bounded vibration test reports its
end reason and may fall back to gamepad rumble when sine startup fails (not
for wheels). Historical warnings are not proof of a currently failing effect;
retry timing is informational, not a live recovery counter. No effects start
merely by displaying history. Clear diagnostic history discards retained reports.

Controller polling, raw joystick events, filtering and force delivery share a
focus/suspension gate, including the interval before the manual pause loop
starts. Suspension clears queued normalized events and disarms all devices.
A delivered focus-loss event remains effective until focus is restored.

Player-two polling reserves the primary device through discovery only; it does
not consume player one's neutral arming sample, update its auxiliary inputs or
analogue filter, or refresh its rumble. Each player's sampled state advances
only when that player's input is actually read.

SDL mapping endpoints use sign-specific normalization to preserve full-range
symmetry and fractional endpoints. A failed rumble stop suppresses active
refresh and subsequent active commands until a zero command succeeds; the
polling path retries the stop and records a stop-specific driver warning.

The virtual SDL manual-pause regression exercises the actual pause event loop,
including the pending-pause interval, force shutdown, discarded gameplay key
events and neutral rearming on resume. The pause loop tolerates a missing
window or renderer for headless backend tests.

Haptic initialization failures are retried independently of effect delivery,
using the shared 100–1600 ms retry backoff. Polling retries only while the
player is armed and input is permitted. A reopened handle must successfully
stop effects and disable supported automatic centring before use. No cached
haptic effects are replayed; subsequent game force requests create new effects.
Devices not reported as haptic are not repeatedly probed. Recovery of an
already-open but malfunctioning haptic handle remains separate from open retry.

An already-open haptic handle is retired when every currently requested,
supported active haptic channel has accumulated at least three actual failed
delivery attempts. A healthy requested channel prevents this whole-handle
recovery. Effects and rumble are stopped before closing, and reopening is
eligible after a 1600 ms minimum delay, followed by the existing initialization
backoff and neutral checks. The failing command is not replayed. Historical
warning bit 2048 records scheduled handle recovery. Hardware validation of
this policy remains necessary.

The launcher separates historical force warnings from a read-only live snapshot
of owned, connected force handles. Live diagnostics include haptic reopen and
per-channel retry cooldowns, suspension of automatic reopening, and pending
rumble stops. Viewing diagnostics neither opens nor drives hardware; when no
force handle is active only session history is available.

The NFS combined event/polling resolver supplies normalized joystick aliases
only when the backend explicitly reports normalized events. Legacy raw event
indices are not assumed to match standardized controls. The shared regression
covers exclusive arbitration, held event restoration and player isolation.

AWE and Clue use the SDL normalized-event batch's read-only controller snapshot
when suppressing duplicate polled bindings. Event dispatch no longer performs
extra hardware reads or advances controller arming, smoothing and force
refresh for each queued joystick event. Regular gameplay polling is unchanged.
Legacy raw events and unavailable snapshots are not treated as normalized input.

AGE native driving controls, remapped actions and transmission selection now
share the same primary controller sample per race update. Normalized event
aliases are supplied to the driving resolver only when the backend advertises
normalized events; native synthetic key events remain outside that resolver.
Keyboard-only mode does not read the controller.

AGE explicit driving remappings reserve matching native controller inputs,
including confirmed physical aliases and directional axis overlap. Native
menu navigation and Start/pause remain available. The original controller
sample is passed unchanged to the remapping and transmission resolver.
Reservation is configuration-based, so an analogue input does not activate
its native action below the remapped digital action's threshold. Native
keyboard assignments are not altered by this controller-only reservation.

NFS explicit controller remappings reserve conflicting native joystick outputs
before mapped outputs are written. Physical and normalized event aliases and
individual axis directions are respected. Reserved H-pattern output actions
are excluded from the remapping claims, and the original controller sample
remains available for gear selection and clutch gating. Guest keyboard and
mouse forwarding are unchanged.

id Tech 3's native joystick adapter consumes only player-one joystick events;
shared action remappings retain both player sources. Focus loss clears the
native adapter's held buttons, axes and hat, allowing the next frame to emit
releases. Shared gameplay arbitration uses normalized event aliases only when
advertised by the backend.

id Tech 3 reserves native joystick event outputs for explicit gameplay remappings
before generating legacy key transitions and analogue movement. Reservations
use direct event tokens in raw mode and confirmed normalized aliases when
available. Menu and text contexts retain their existing native handling.
The underlying held event state remains intact so removing a reservation can
restore native input. Keyboard and mouse bindings are unchanged.

Raw event arming now checks mapped gamepad axes and known wheel calibration.
Wheel steering is checked against its configured centre and calibrated pedals
against their recorded rest positions, within 15% of travel. Uncalibrated
pedal axes and unknown legacy devices retain button/hat-only arming checks.
Raw event values themselves are unchanged.

Sith's explicit virtual joystick overrides require neutral action values after
menu and focus transitions. Held event state is retained across menu changes
for neutral detection; transient movement is discarded. Native unmapped
outputs and the retail game's menu controls are unchanged.

Sith now reserves native virtual joystick sources claimed by explicit gameplay
bindings across both players, respecting axis directions and confirmed aliases.
Original controller samples remain available to the resolver; native menu
outputs are unchanged. Shared native masking supports player-qualified tokens.

Unreal gameplay reservations suppress native drag initiation for explicitly
bound left mouse buttons and mask reserved motion directions before native
mouse look. Menu mouse dispatch and free-camera dragging remain native.

NetImmerse pointer overrides reserve explicitly assigned native keys, mouse
buttons, wheel directions and relative motion directions before forwarding
native input. Unassigned native controls remain available; normalized event
aliases participate in controller action arbitration.

Clue's polled board-camera actions require a neutral sample after focus,
board-screen, note-entry and modal-window transitions before resuming the
100 ms camera repeat. Native keyboard repeat and board clicks are unchanged.

Clue also retains a separate held joystick-event resolver across board and
note/dialog transitions. Raw event camera actions are suppressed until a
neutral action sample is observed during an active board update. Keyboard
repeat and pointer processing retain their existing paths.

AWE tracks held raw joystick shortcut actions independently of single-event
dispatch. Adventure shortcuts rearm only after neutral on return from inactive
contexts; repeated axis or hat events cannot retrigger the same held shortcut.
Native Escape, pointer handling and save-name entry remain unchanged.

The shared Generations/Harbinger pointer adapter now feeds mouse button events
into its resolver before native click merging, reserves explicitly remapped
buttons, keys outside text entry and vertical wheel directions, and includes
normalized controller event aliases. Absolute mouse coordinates remain native
for scene picking.

BOTF interface input reserves explicitly mapped native buttons, vertical wheel
and keyboard sources before native dispatch. Reserved clicks do not establish
a native drag; the resolver receives them even when a native release would
otherwise be ignored. Escape and keyboard input on multiplayer and load/save
screens remain native, and absolute pointer positioning is preserved.

Generations/Harbinger merge native and mapped interface-key held states.
Releasing one source does not release a key held by the other; native repeat
and modifiers are preserved. Text-entry transitions release mapped key
ownership immediately without releasing physically held native keys.

SDL joystick removal invalidates pending normalized events and the event
snapshot for each player whose primary, pedal or shifter instance was removed.
Unrelated player batches are retained; a release precedes replacement sampling.

The SDL event loop discards keyboard, mouse and text input between focus-loss
and focus-gain notifications even when automatic focus pause is disabled.
Window and quit events continue to be processed. A synthetic event queue
regression checks that input after focus gain remains deliverable.

SDL tracks native key and mouse button presses delivered to the game. Focus
loss, manual pause and launcher reset clear that ownership; orphan releases
and keyboard repeats without a delivered press are discarded. Fresh presses,
matching releases and subsequent native repeat remain available.

SDL derives gameplay modifiers and global keyboard chords from delivered
modifier presses rather than SDL's physical modifier snapshot. Focus and pause
boundaries clear ownership; either side of a modifier remains active until
both delivered presses have been released. Fresh modifiers restore chords.

Native quit confirmation now suspends controller forces and clears native
press ownership before opening the dialog. Cancelling discards queued dialog
input, sends an explicit focus-loss/recovery boundary before resumed gameplay,
and blocks controller sampling until that boundary is delivered. If the game
window is still unfocused, recovery waits for its real focus-gain event.
Native message-box behaviour requires platform runtime verification.

The shared adventure pointer adapter delivers its pending events before
reading additional native events, ensuring that consecutive focus changes
cannot erase queued releases. A synthetic SDL regression covers a native
interface-key press followed by focus loss, release and focus gain.

The SDL synthetic adventure pointer regression checks native/mapped Enter
ownership in both release orders, mixed mouse/keyboard click ownership, and
mapped key release when text entry begins. No retail game assets are needed.

The cancelled-dialog recovery routine is shared with a headless SDL regression.
The test checks input flushing, focus boundary ordering, blocked controller
sampling before recovery, held-pad neutral rearming and fresh keyboard input.
The OS message box itself still requires interactive platform testing.

AWE uses shared ActionEdges tracking for raw and polled shortcuts. Regression
coverage checks held-axis suppression, neutral rearming, repeat suppression
and device removal. Polled actions leaving the adventure context disarm both
sources immediately.

Clue uses the shared ActionEdges neutral gate for continuous camera movement
with separate raw-event and polled-controller gates. Regression coverage checks
independent arming, continuous held movement, and direction changes without
an intervening neutral sample. The 100 ms polled repeat is unchanged.

The NetImmerse pointer adapter is now independently instantiable with an
input sink. Synthetic regressions exercise the production adapter's mixed
native/mapped Enter and click ownership and focus-loss release without the
LEGO Alpha Team executable or assets.

Sith's production virtual joystick mapping is independently testable with a
receiver and SDL virtual gamepad. Regression coverage exercises native menu
controls, reserved source masking, neutral rearming on gameplay entry and
focus recovery, and disabled joystick publication without retail assets.

Unreal's explicit gameplay overrides are now independently testable through
GameplayInput, including neutral arming, continuous analogue values, unbound
native suppression, and one-shot Jump/Fire edges. Normalized event aliases
are supplied when the backend publishes normalized joystick events.

BOTF's production interface adapter is independently testable. Screen
transitions preserve held resolver state while disarming output, and text
entry still feeds key releases to clear earlier mapped presses. Regression
coverage includes text isolation, dialog gating, held shortcuts and native
pointer ownership. Strategy gameplay is not implemented.

NetImmerse reconciles digital mappings on each incoming event as well as
polled updates, preserving short taps between samples. Wheel impulses are
consumed individually and do not discard accumulated mouse movement. Tests
cover complete key/click taps and consecutive remapped wheel events.

Generations and Harbinger reconcile mapped digital outputs after individual
native events, preserving complete taps between timed samples. Generations
consumes wheel impulses separately. Text-entry transitions retain held state
while disarming outputs, and key releases still reach the resolver. Synthetic
SDL regression coverage checks batched taps and repeated wheel impulses.

BOTF reconciles digital outputs on every native event, drains mapped events
before reading the next backend event, and consumes wheel impulses separately.
Timed samples still integrate pointer movement. The short-input regression
covers batched taps, dialog gating, native drag priority and repeated wheel
shortcuts without retail assets.

Unreal captures mapped Jump and Fire exec edges at event time, and latches
short Jump, Fire and Duck presses for the next simulation tick. Wheel-bound
exec actions consume individual impulses; held actions do not repeat exec
calls. Focus/context clearing discards pending pulses. Regression coverage
checks multiple taps, wheel impulses and pulse lifetime.

Unreal suspends mapped gameplay output while retaining physical input state
across menu and free-camera transitions. Key releases outside gameplay still
reach the resolver, and returning to gameplay requires neutral mapped input.
Pending digital pulses are discarded on suspension. Regression coverage
checks held inputs spanning transitions and new inputs pressed outside play.

SDL global Ctrl+F5 and Alt+Enter shortcuts accept only fresh key presses;
repeats retain original native ownership. id Tech 3 stops dispatching a
joystick frame as soon as a callback changes its input context, even if it
returns to the same context. Regression tests cover both boundaries.

id Tech 3 suspends shared gameplay mappings across menus and text entry
without forgetting held physical inputs; inactive events continue updating
physical state. AWE records shortcut deliveries in the alternate source's
edge tracker to suppress a duplicate edge before the next sample. Tests
cover output suspension and cross-source edge acknowledgement.

id Tech 3 reserves explicitly mapped keyboard, mouse-button, wheel and
mouse-motion sources from native gameplay bindings. Short mapped presses
are retained until user-command construction, and suspension discards pending
pulses. Regression coverage checks native source reservation and directional
mouse motion filtering.

Clue camera rearming now requires both raw event and polled controller
sources to be observed neutral together. While disarmed, polling checks
neutrality independently of the normal 100 ms movement cadence. Regression
tests distinguish raw joyaxis tokens from calibrated axis tokens, including
AWE's raw edge regression.

id Tech 3 latches action edges rather than repeatedly latching held inputs
on unrelated events. Attack pulses reach user commands even without a prior
held-button entry. Device removal conservatively drops pending pulses and
requires neutral rearming. Command-level regressions cover attack, jump,
crouch, suspension, held-release and removal.

Changing a live automatic controller preference now retires the old slot
and its normalized event batch before selecting a replacement. Explicit
primary assignment changes also invalidate the other slot when an old or
new duplicate assignment changes its eligibility. A virtual-device test
covers preference switching and preservation of explicit assignments.

Primary and auxiliary assignments now enforce exclusive physical ownership
in both primary-selection paths and in auxiliary sampling. Conflicting
explicit assignments remain unavailable until resolved. Changing a role
retires affected handles and queued events, resets affected auxiliary arming
and filters, and leaves unrelated primary force feedback alone. A virtual
controller regression checks conflict introduction and recovery.

Live engine pedal-axis changes now disarm the affected primary controller,
stop its forces, invalidate its normalized event batch and reset its analogue
filter; unchanged settings do not interrupt gameplay. Poll-detected primary
disconnection invalidates the affected slot immediately. A failed rumble
stop is serviced before a new force request is accepted. A virtual-device
regression covers changed and unchanged pedal assignment recovery.

Switching between raw and normalized joystick modes now suspends controller
state and forces before enabling the replacement mode. Changing the number
of normalized event players preserves player one's state and pending events,
retiring only player two. Repeated requests for the same count are no-ops.
Virtual-controller coverage checks held input across mode and count changes.

Auxiliary role edits preserve unaffected shifter handles and primary force
feedback while refreshing calibration aliases in place. Duplicate assignment
changes retire only affected auxiliary roles. Poll-detected auxiliary loss
invalidates the affected normalized event batch and analogue filter. A
virtual shifter regression covers independent pedal edits and duplicate
assignment recovery with held controls.

The id Tech 3 mapped held state is reconciled at event time, so release
and removal take effect before the next controller sample; transient motion
cannot leave held output after frame clearing. Unreal clears pending output
on focus loss or joystick removal and retires expired transient edge markers
at frame boundaries. Regression coverage checks immediate command release,
removal, focus loss and repeated wheel input across frames.

Generations and Harbinger observe physical keys during text entry without
emitting mapped commands, and rearm only after leaving text entry and reaching
neutral. Their shared pointer adapter and NetImmerse release mapped output on
joystick removal; native held inputs remain separate. NetImmerse preserves
horizontal-only wheel events. Sith requires fresh neutral rearming following
joystick removal or disabled virtual-controller sampling. Regression cases
cover NetImmerse immediate release and Sith disable/re-enable recovery.

AWE now couples raw and polled neutral gates before dispatching controller
shortcuts and disarms both on removal. Clue likewise requires neutral recovery
after device removal. BOTF observes physical text-entry keys without mapped
output, disarms on controller removal and emits a pending mapped select
release. Regression coverage checks neutral text recovery and removal during
mapped selection. These changes complete the planned first final-audit pass
across the nine engine groups; build and runtime validation remain separate.

Final compatibility audit: BOTF quarantines typed physical keys until release
instead of disabling all controller navigation in text-capable dialogs. This
preserves mapped gamepad accept, cancel, selection and field navigation.
NetImmerse emits mapped releases before forwarding a joystick-removal
notification to the host. Regression coverage includes a typed key carried
into a non-text context.

Shared resolver input guards reject unsupported mouse button values and mask
unknown hat bits. A regression checks malformed input and player-specific
removal isolation. id Tech 3 native joystick loss rearms its context gate;
interrupted frame dispatch rolls back undispatched unambiguous JOY button
changes so new contexts do not receive orphan releases. Overlapping native
axis/hat key numbers retain conservative release behavior pending validation.

id Tech 3 now aggregates native joystick buttons and directional outputs by
Quake key number. A shared key is pressed once and released only when its
last physical owner releases. Interrupted dispatch rolls back all undispatched
key transitions, including overlapping axis and button numbers. Releases are
ordered before new presses. Regression coverage checks shared ownership and
interrupted directional output. Final validation must still exercise real
menu transitions and original game bindings.

## Stage 3 verification and closure gates

The nine engine integration groups have received their final source-audit
pass. This is implementation coverage, not a claim of passing builds or
hardware validation. Before marking Stage 3 complete, record the branch
commit and results of the following checks:

- [x] All executed CI builds and automated tests pass at the same commit (macOS skipped; see acceptance record).
- [x] Shared resolver, SDL virtual controller and engine-specific regression
  cases execute successfully in the recorded CI baseline.
- [ ] Verify native and remapped input in each engine group: movement or
  pointer, press/release, explicit unbinding, overlapping physical ownership,
  text/menu transitions, focus loss and return to launcher.
- [ ] Verify two independent players, automatic/explicit assignment, duplicate
  assignments, device disconnect/reconnect and neutral rearming.
- [ ] Verify calibrated wheel, accelerator, brake, clutch and independent
  shifter operation on supported physical hardware, including reversed and
  endpoint-rest axes.
- [ ] Verify force-feedback start, update, stop, failed-stop recovery and
  disconnect/focus-loss cleanup on supported hardware.
- [ ] Record unavailable hardware or game assets explicitly; do not mark
  an unexecuted case as passing.

id Tech 3 generic mapped button pulses now contribute to command bitfields
alongside held sources. Mouse-filter history is discarded when filtering is
disabled, preventing old motion from returning after a setting toggle.
Regression coverage checks filter toggling and suspension.

CI run 47417453563 compiled the full Windows target and passed 204 of 205
suites; the shared SDL suite failed 18 assertions across configurations.
Legacy pedal reassignment tests now explicitly release controls before
expecting the new mapping. Synthetic SDL wheel events populate the integer
fields used by SDL 3, and synthetic keyboard/focus tests retry empty poll
cycles without skipping unexpected delivered events. The backend handles flipped vertical wheel direction. The shared Event API
currently exposes only vertical wheel deltas; horizontal support is deferred.
Verification requires a fresh CI run; formatting remains a separate gate.

CI run 47426233416 identified a shared compilation regression caused by
writing a nonexistent Event::wheelX member. The unsupported writes are
removed while retaining vertical direction handling. The previous SDL test
corrections still require execution after compilation succeeds.

## Stage 3 acceptance record

Implementation and automated verification are complete as of commit
`83c55866a239426357db9775815a17d0ebad039e` on `launcher/library-details`.
[CI run 47462338506](https://github.com/Eldricos/Reluva3D/actions/runs/47462338506)
completed successfully: 19 jobs passed, including Windows and Linux full
builds and tests, all 13 standalone engine jobs, new-engine template, code
style, documentation and engine list. macOS (Metal) and Commits were skipped.
The automated baseline is immutable evidence, not certification of physical
devices or retail game compatibility. Changes after this baseline need fresh
verification.

### Manual acceptance procedure

Use a build from the recorded baseline or a later passing commit. Back up
launcher configuration and native game saves, record the game release,
platform, device model, driver, connection type and assigned player/role.
Use the launcher profile editor to create a disposable test profile; do not
overwrite original game bindings. Repeat relevant cases on Windows and Linux;
record macOS separately if available. For each case record PASS, FAIL,
BLOCKED (with reason), or NOT RUN. A passing automated test is not a manual
PASS. Capture actual behavior, reproduction steps and relevant logs for
failures. Never leave a force-producing wheel unattended; start at low gain
and stop immediately if force persists unexpectedly.

### Shared hardware and lifecycle matrix

| ID | Scenario and procedure | Expected result | Status |
|---|---|---|---|
| S01 | Launch with default keyboard/mouse and no controller | Native controls and launcher shortcuts behave as before | NOT RUN |
| S02 | Assign a gamepad explicitly, capture buttons/axes, save and relaunch | Correct device, stable bindings and persistence | NOT RUN |
| S03 | Bind two alternative sources; hold both, release each independently | One action remains active until its last source releases | NOT RUN |
| S04 | Explicitly unbind an action, then reset to default | Unbound action is inactive; reset restores native/default behavior | NOT RUN |
| S05 | Hold movement, button and mouse input; open menu or enter text; return | No carried gameplay action; fresh neutral input required | NOT RUN |
| S06 | Hold controls through focus loss, pause, modal dialog and launcher return | Output and forces stop; no stale presses or modifier state | NOT RUN |
| S07 | Unplug a held controller and reconnect; repeat with another device | Release on loss; no activation until neutral; explicit unavailable selection respected | NOT RUN |
| S08 | Assign two distinct controllers and exercise both; duplicate an explicit assignment | Independent player states; conflicting assignment unavailable until resolved | NOT RUN |
| S09 | Change automatic preference and primary/auxiliary role live | Only affected ownership is retired; no stale events or unrelated force stop | NOT RUN |
| S10 | Calibrate steering endpoints/centre and each pedal, including reversed and endpoint-rest axes | Correct zero/rest, direction and full scale; settings survive restart | NOT RUN |
| S11 | Test combined pedals, separate clutch and auxiliary shifter, then reassign pedal role | Correct independent outputs; unaffected shifter remains usable | NOT RUN |
| S12 | Test force start/update/stop, focus loss, disconnect and reconnect at low gain | Forces stop at lifecycle boundaries; fresh intended output after rearm | NOT RUN |
| S13 | Test key repeat, native global shortcuts, wheel direction and explicit mouse reservations | One correct shortcut per press, no orphan releases or duplicate mapped output | NOT RUN |

### Engine-specific acceptance matrix

Execute S01–S07 and S13 where applicable in each row; S08–S12 apply to
engines with relevant device support. Use only owned, supported retail assets.
Record each title separately even if it shares an adapter.

| ID | Engine / title | Specific acceptance checks | Status |
|---|---|---|---|
| E01 | AGE / Midtown Madness 2 | Steering, pedals, handbrake, shift, horn, camera, replay and Keyboard Only | NOT RUN |
| E02 | NFS / NFS II SE and NFS III | Virtual DirectInput axes/buttons/hat, combined pedals, shifter bindings and force cleanup | NOT RUN |
| E03 | id Tech 3 / Elite Force single player and Holomatch | Movement, look, attack, jump/crouch, native cfg coexistence, overlapping JOY keys, menu/console transitions | NOT RUN |
| E04 | Unreal | Movement, view, attack/jump/duck, native mouse arbitration and menu/focus recovery | NOT RUN |
| E05 | AWE / Murder on the Orient Express | Inventory, menus, save/load shortcuts, dialogue, puzzles and locked scripts | NOT RUN |
| E06 | Clue and Cluedo | Board camera, Shift/repeat, notes, modal windows and raw/polled recovery | NOT RUN |
| E07 | Generations and Harbinger | Pointer, drag, native/mapped ownership, text entry, wheel/keys and deck map where supported; record separately | NOT RUN |
| E08 | NetImmerse | Host-relative pointer, drag, buttons, wheel, keys and removal release ordering | NOT RUN |
| E09 | Sith / Jedi Knight and Mysteries of the Sith | Native Setup, two virtual joystick contexts, enabled/disabled input and menu/gameplay transition | NOT RUN |
| E10 | Birth of the Federation | Interface pointer/drag, accept/cancel, text fields and controller navigation | NOT RUN |

AGE and NFS were earlier engine integrations and remain in the acceptance
matrix alongside the subsequent Stage 3 integrations. The matrix enumerates
actual adapters and titles rather than assuming that an engine group certifies
every supported title.

### Known limitations and sign-off

- Native control menus do not universally synchronize launcher overrides;
  id Tech 3 keeps native cfg authority for non-overridden commands.
- Sith and NFS use virtual device outputs, not guessed retail action IDs.
  NFS has no new H-pattern logic or analogue clutch output; Sith needs an
  attached physical device for each advertised virtual joystick.
- BOTF coverage is interface-only, not unimplemented strategy gameplay.
  AWE's adapter excludes And Then There Were None.
- Horizontal wheel deltas are not exposed by the current shared Event API.
- Serial-less identical controllers can change identity/order on reconnect.
  Hardware force features and rotation range depend on device/driver support.
- macOS, physical controllers, force feedback and actual retail game sessions
  remain unverified. No unavailable hardware or assets are counted as passes.

Release decision: implementation complete and CI verified; manual acceptance
open. Record tester, date, commit, platform/device/game release, case ID,
result, evidence and defect reference for each executed case. Re-run affected
cases following a fix. Close manual acceptance only after required cases pass
or an explicit maintainer waiver records the residual risk and scope. Do not
change the passing implementation solely to close a checklist.

## Stage 4 native binding synchronization

The shared reconciliation planner in common/input_actions.h uses complete
snapshots keyed by bindingKey(action). A missing entry means unavailable or
not representable, whereas an empty vector is an explicit unbinding. Adapters
must omit actions containing unsupported or compound native commands rather
than return a partial translation. Keep the last acknowledged common snapshot
per target; without a baseline, differing values require explicit resolution.
A one-sided change proposes an update to the other store; divergent edits
are conflicts, and identical values require no write. Invalid or oversized
binding lists are unavailable, never silently converted to empty bindings.
The planner is pure and does not modify settings or native configuration.
Adapters must check cross-action conflicts, inherited setting provenance,
reserved keys and native representability before applying a plan. Advance the
baseline only after successful writes and readback. Unknown native commands
remain untouched. Engines without a lossless adapter retain Stage 3 behavior.

This is the initial shared planner, not a live synchronization service.
Persistence, adapter transactions, conflict resolution UI and native menu
integration remain to be implemented and verified.

The second shared batch adds a native adapter contract with side-effect-free
preflight and compare-and-apply semantics, strict snapshot decoding, scoped
binding provenance, acknowledged readback snapshots and detection of newly
introduced cross-action overlaps (including device aliases). Existing
intentional overlaps are not automatically removed. Missing snapshot entries
are not default values; adapters must supply complete effective snapshots for
conflict checking. Persist acknowledged snapshots only after both stores
have been read back; retain unresolved baseline entries separately. Native
adapters must implement atomicity themselves; the interface does not provide
file transactions or a launcher persistence service.

The transaction coordinator now preflights both stores, rejects divergent
edits and newly introduced conflicts, applies native then launcher changes,
verifies complete readback and saves the acknowledged baseline. On failure it
attempts compare-and-apply rollback in reverse order; a failed rollback or
unexpected readback requires explicit recovery. The coordinator rejects
reentrant calls on the same instance; it is not a cross-thread lock. Baseline
metadata uses target-local sync.binding.* keys; do not read these through
merged settings or export them as ordinary bindings. Store implementations
must preserve exact scoped settings during rollback (including inheritance),
make failed writes side-effect-free, and save baseline metadata atomically.
This coordinator does not guarantee crash atomicity across independent files.
Concrete launcher persistence and native adapters are still required before
live synchronization can be enabled.

The ConfigBindingAdapter connects the coordinator to the existing INI store.
It saves a staged Config copy before replacing the live instance, writes only
known target action keys, and restores the exact prior target-local value or
absence on rollback. Baseline keys are saved in the target section and read
without inheritance. Unrelated target and global settings are preserved.
The adapter assumes exclusive ownership of the in-process Config during the
transaction; optimistic external-file checks are described below. Cross-file
crash recovery remains open. After a recovery-required result, discard the adapter and inspect both
stores before retrying. Which engines use it, and how, is in "Stage 4 native
controls: groups, rules and decisions" below.

### Stage 4 id Tech 3 translation adapter

The native adapter operates on the existing KeyBindings table, staging
changes on a copy before committing in memory. Only complete standalone
commands from PlayerInput::inputActions are eligible. It covers every key
both sides name, in the launcher's spelling (key:W, key:UpArrow, key:F1,
key:Comma), three mouse buttons and the vertical wheel. The game's one
Shift, Ctrl and Alt stand for the launcher's left and right keys together,
so a list must hold both or neither to be written. With the joystick on,
its directions press the arrow keys, in the game as here, so a binding on
an arrow also answers the joystick. Keys only the game names (the keypad,
JOY and AUX keys, the fourth and fifth mouse buttons, the console key) stay
as the game has them and aren't listed. An action a compound command
mentions is omitted, not partially imported. The adapter rejects a write
that would overwrite another native command, cannot round trip, or was
based on stale readback. Alternatives come back in the launcher's order
when they are the same keys.

The base frontend now supplies a session-scoped Config pointer for safe
registered targets. Elite Force's unmodified-game session supports an opt-in
native_binding_sync setting and already enrolled baseline actions. At launch
and successful exit/mod transition it reconciles the enrolled actions; native
writes use staged key tables and checked temporary-file replacement of
reluva.cfg. Acknowledged native bindings no longer activate duplicate shared
runtime overrides. Native menu edits then operate on the authoritative native
table during the session. Mods retain Stage 3 behavior and separate configs.
Initial enrollment and explicit conflict resolution UI remain outstanding;
no automatic first-run import or overwrite occurs. Cross-file crash recovery
remains open; optimistic external-file detection is described below. A failed native save prevents
baseline advancement. The normal exit save is retained for other settings.

Initial enrollment and explicit conflict resolution are now available in the
Elite Force input editor through confirmed native import or launcher export
requests. Requests apply at the next base-game launch and are consumed once,
even if validation rejects the operation. Launcher export selects only
explicit target-local overrides; native import selects complete translated
actions. Existing unsupported bindings are not enrolled. Equal values can
be acknowledged without rewriting either binding table. Disable stops future
synchronization without deleting native controls or baseline metadata. The
editor closes on confirmation; unsaved changes are discarded as disclosed.
The input editor also displays the last process-local session outcome and
allows individual authority choices for divergent enrolled actions. Choices
must be explicitly confirmed; exact reviewed baseline and binding snapshots
are checked again on entry. Cross-action overlaps require editing bindings
rather than silently choosing a winner. Whole-store requests and reviewed
choices are process-local, target-specific and consumed once; restarting
requires fresh confirmation. Legacy persisted authority keys are ignored.
Whole-store confirmation is invalidated by changed effective launcher
settings, including inherited values, except the frontend's launch counter.
The frontend owns one Config for the launcher and engine session; launch
bookkeeping is saved before engine entry. Native commands continue to be
protected by adapter preflight.

Both launcher INI and native reluva.cfg saves now compare exact observed
file bytes and existence before staging and replacement. The coordinator
checks backing-store provenance even for baseline-only or native-only
transactions and verifies it before publishing the baseline and when
checking rollback. External edits cause rejection or recovery-required
rather than deliberate overwrite. These are optimistic checks, not
interprocess locks; a comparison-to-rename race and cross-file crash
recovery remain open. After a recovery-required result inspect both files,
reload settings and review authority again. The session blocks further automatic
synchronization after recovery-required, malformed baseline or stale reviewed
choices; explicit requests are consumed before baseline validation. These implementation changes
and regression fixtures still require compiled and practical acceptance.

## Stage 4 native controls: groups, rules and decisions

Every game's controls can be customized in Reluva (Stage 3). Where a game
has a key configuration of its own, Stage 4 keeps it and the launcher in
step, so the player can change controls either way. Each title is in one
of three groups, reported by its engine
(`GameplayCapabilities::nativeControls`) and shown in the launcher's
controls editor; `gui.unit.library_maintenance` pins each title's group.

| Group | The game has | With Reluva's bindings on |
|---|---|---|
| Launcher only | no key configuration of its own | Reluva's bindings are the whole answer; a note says controls are set in Reluva |
| Synced | a key configuration that translates without loss | opt-in two-way sync per target |
| Limited | a key configuration that can't be synced | a notice (`nativeControlsNotice`); a hosted game's program isn't changed, so it gets the notice only |

The titles, and why each is where it is:

| Title | Group | Why |
|---|---|---|
| Elite Force (id Tech 3) | Synced | its config's key binds |
| Midtown Madness 2 (AGE) | Synced | its options' two key slots an action (mm2 options.md) |
| The Fallen (Unreal) | Synced | User.ini's `[Engine.Input]`, through its aliases (playing.md) |
| Star Trek Generations | Synced | its Controls screen's two VK-indexed key maps, kept in Reluva's settings.ini (menu.md); Mouse Look takes buttons only, and the screen still shows two keys an action |
| Jedi Knight, Mysteries of the Sith (Sith, hosted) | Synced | the player's `.plr` (jk formats/plr.md), each game with its own table of functions |
| Need for Speed III (hosted) | Synced | `config.dat`'s 13 key records (nfs3 net.md); one key an action, an arrow and its keypad digit one key, digits, F keys and Shift refused by its menu |
| NFS II SE (hosted) | Limited | its `config.dat` is read for its keys, not written: the rest isn't recorded |
| Clue/Cluedo | Launcher only | Prefs.ini holds switches and volumes; the arrows and Shift are fixed |
| Murder on the Orient Express, And Then There Were None | Launcher only | their registry settings hold no keys; shortcuts are fixed. Orient Express's Game Controls has I, P, S, L, F2 and F3; And Then There Were None's I, F2 and F3, as Escape alone opens its menus (`0x416f0c`) |
| LEGO Alpha Team | Launcher only | Options sets mouse speed only |
| Harbinger | Launcher only | mouse-driven; M is its one key |
| Birth of the Federation | Launcher only, less surely | its code is encrypted; the manual's Options and Stbof.ini hold no keys, but strategy play's hotkeys aren't reviewed |
| LEGO Island (hosted) | Launcher only | it reads the arrows and the mouse as they are; its setup (CONFIG.EXE) only turns the joystick on or off, an engine option here. No Game Controls, so its controls are fixed |
| Ultimate Yahtzee (hosted) | Launcher only | Options → Game Settings holds advice, sound and scoring, no keys (systems/startup.md). No Game Controls, so its controls are fixed |
| New Worlds | Launcher only | Game Options holds the volumes and the screen size alone; its keys, mouse buttons and wheel turns are fixed, so Game Controls moves them |
| SimAnt (hosted) | Launcher only | its keys are fixed in its program; Reluva gives it those for what's bound (its systems/controls.md) |

The testbed diagnostic has no group, and nor has James Bond 007:
Nightfire, which Reluva doesn't run yet.

A *Launcher only* game without Game Controls (LEGO Island, Ultimate
Yahtzee) shows "None: its controls are fixed" in the details panel, not
"None: set controls in Reluva".

**The rules every synced title keeps.** Launcher edits reach the game's
own menu at launch, and the game's edits return to the launcher after a
session that ends without error; both persist across restarts. All go
through `input::synchronizeNativeBindings` (common/native_binding_sync)
over the shared coordinator, `ConfigBindingAdapter` and stable action
keys, and every adapter passes the one contract in
`tests/support/native_binding_contract.h`. Only mappings that translate
completely are enrolled; missing is not unbound. Opaque commands,
inherited settings, reserved keys, the game's own order, unrelated
settings and existing intentional overlaps are kept. Divergent edits are
never resolved silently: the player chooses. Sync is opt-in per target,
and mods and other editions don't share a baseline. A key isn't run twice
(launcher and game) in play. The baseline advances only after checked
writes and readback; failure and recovery-required are reported apart, and
no crash atomicity across files is claimed. An import, export or reviewed
choice that's refused isn't tried again in that session. A refused sync
names each change a side won't take.

**The launcher's side.** An action can say the game takes one input for
it (`Action::oneBinding`: capture replaces rather than adds) and which
inputs the game can't tell apart (`Action::boundTogether`: bound, removed
and checked for conflicts together). A refusal is shown beside the action
being bound. For a hosted game with sync off, a launcher key sends the
game's own key for its action, and the game's key of a moved action does
nothing (`input::NativeKeyTranslation`, used by NFS III and the Sith
games). The Sith games' actions bound to a mouse or controller input press
the game's key for them as well, the input held back from the game in
play (`sith::ActionKeys`).

**Decisions.** The maintainer owns every supported game and runs retail
acceptance; a case that can't be run is recorded as blocked, never as a
pass. A game's original default keys are its defaults in Reluva, checked
against the retail files, so an action the player hasn't changed keeps
the game's key. Every command a game lets the player rebind belongs in the
binding system, not only movement; only Reluva's own viewer keys and the
key that opens the game's menu stay out. The Fallen's look speed is its
aliases' 100.

The Fallen's keypad, mouse buttons and wheel, and joystick buttons and
hat are launcher actions and take part in its sync, by DefUser.ini's
names for them
([playing.md](engines/unreal/games/ds9fallen/systems/playing.md#the-players-input)).

**Still open.** The games whose controls can't all be remapped to any
input are in [Remapping controls](launcher-integration.md#remapping-controls).
NFS II SE's keys are read
from its `config.dat`, not written to it, as the rest of the file isn't
recorded; NFS III's menu hasn't been checked for Ctrl, Alt,
Enter, Backspace, Period, Minus, Slash and the keys beside the keypad.

## Stage 4 native controls acceptance record

The maintainer ran each synced game on Windows, with the retail release
Reluva supports (Elite Force 1.2 with the Expansion Pack), and reported a
pass; the dates and branch revisions below are those of the reports. The
Windows version and the input devices weren't recorded.

| Game | Group | Revision at the report | Checks run | Result |
|---|---|---|---|---|
| The Fallen (Unreal) | Synced | `5b316ac9d` (2026-12-10) | First import, launcher to game, game to launcher, unbind and reset, restart, divergent edits, refused keys (Left Ctrl alone, Delete), controls page with sync off | PASS |
| Elite Force (id Tech 3), single player | Synced | `f5cdc99fd` (2026-12-11) | Import, two-way sync, a launcher-moved key in play | PASS on the rerun; the first run failed (see below) |
| Midtown Madness 2 (AGE) | Synced | `79a962235` (2026-12-11) | The checklist in [options.md](engines/age/games/mm2/systems/options.md): cancellation, defaults, duplicate keys, failed writes, external edits, two-slot order, Keyboard Only and controller modes | PASS |
| Star Trek Generations | Synced | `e1d3c35af` (2026-12-11) | Controls screen against the launcher, import, two-way sync, launcher keys in play on foot and in starship combat | PASS |
| Jedi Knight (Sith, hosted) | Synced | `d1cfc9d93` (2026-12-12) | Launcher keys in play with sync off; sync with the player's file | PASS on the rerun; the first run failed (see below) |
| Mysteries of the Sith (Sith, hosted) | Synced | `d1cfc9d93` (2026-12-12) | Sync with the player's file | PASS |
| Need for Speed III (NFS, hosted) | Synced | `db4fce0fa` (2026-12-12) | Launcher keys in play with sync off; export of an arrow, a letter and Comma, seen in the game's Controls menu and config.dat; game to launcher; F1, Shift and digits refused; arrows bound and removed with their keypad digits | PASS after four failed runs (see below) |

Elite Force's first run, at `f290ef843`, failed: import and sync changed
nothing, and a launcher key tapped once stayed held until the game menu
opened. The adapter spelled letters unlike the launcher (`key:w` for
`key:W`) and left out every action with an arrow, modifier or punctuation
key, and single player never cleared a tap's one-frame pulse. Both were
fixed in `f5cdc99fd`, the revision of the passing rerun.

Jedi Knight's first run, at `f4f6e79fc`, failed with sync on, though
launcher keys moved onto the game's with it off. The maintainer's player
was only in the install, where the game reads it through drive C, and
the adapter looked for it in the save folder alone. Fixed in
`d1cfc9d93`, which reads as the emulator does and writes to the save
folder.

NFS III's runs before `db4fce0fa` failed, each on something the game
showed that the files hadn't:

- At `d1cfc9d93`: the launcher named the steering, gas and brake keys as
  the keypad's, where the game's menu shows the arrows. The game drops
  DirectInput's 0x80, so an arrow and its keypad digit are one key to
  it (net.md). Fixed in `b6174c6fd`, which names both.
- At `b6174c6fd`: sync wrote nothing. The launcher captures one arrow
  and the adapter took only the pair, so the export was refused while
  the launcher's keys still worked moved onto the game's. The menu also
  refuses digits, F keys and Shift, and the launcher couldn't capture
  Comma, nor the arrows, which its navigation took. Fixed in
  `6cda34f91`, `43e1ed1f9` and `2121fe775`.
- At `2121fe775`: rejected without a reason. Capture added a key to the
  action's list, and the game takes one. Fixed in `13a408728`: capture
  replaces it for such an action, and a rejected sync names what was
  refused.
- At `13a408728`, sync worked, but an arrow removed with its keypad
  digit left behind could part the game's one key between actions.
  Fixed in `db4fce0fa`, which binds and removes the two together.

Not covered by these runs: Elite Force's Holomatch; controller bindings,
which the sync leaves to each game; and the Launcher only titles (Clue and
Cluedo, Murder on the Orient Express, And Then There Were None, LEGO Alpha
Team, Harbinger, Birth of the Federation), which have no key settings of
their own to sync. Of package D, NFS II SE is Limited.

The automated side is the shared contract in
`tests/support/native_binding_contract.h`, run by `idtech3.unit.input`,
`age.unit.game`, `unreal.unit.script`, `stgenerations.unit.campaign`,
`nfs.unit.controls` and `sith.unit.controls`.

## Stage 4 installation recovery and update checks

Moving a game copies to a sibling directory named .reluva-move-* and
verifies its files before publishing the final directory and changing the
library entry. The original installation is retained, including when
configuration publication fails. After an interruption, inspect both
locations; do not treat a staging directory as a complete installation.
Verify the destination in Reluva before manually removing the old copy.
Automatic deletion or resumption of interrupted copies is not supported.

Portable migration retains the original profile and skips active root logs.
If publication succeeds but enabling portable mode fails, the verified data
remains in reluva-data. Inspect that directory before using portable mode
without migration. An existing nonempty portable profile is not overwritten.

Restore preserves prior saves in a .target-before-restore-* directory (the
dot keeps any game target from taking it), under
its saves subdirectory. If recovery fails, keep both copies and inspect the
reported recovery path before retrying. Library imports cannot grant
uninstall ownership or carry portable-relative paths to a different profile.

Update checks contact the stable GitHub release endpoint using HTTPS when
built with libcurl. They compare numeric two- or three-component tags,
optionally prefixed with v. Prerelease and other tag formats are not compared.
No update is downloaded or installed automatically. Network, rate-limit,
missing-release and unsupported-build messages are distinct. The regression
suite exercises version comparison without network access; live endpoint,
platform TLS and packaged build behavior still need certification.

The release response reader accepts only a single top-level tag_name string,
checks the surrounding JSON structure and bounds nesting and response size.
The launcher displays the most recent check result for the current session,
recovers worker failures, and disables HTTPS controls in builds without curl.
Manual release-page access remains available in all builds.

Automatic update checks are due once per 24 hours after definitive results
and once per hour following failures. A changed installed build or invalid
clock/history triggers a new check. The launcher polls eligibility once per
minute while open; manual checks bypass the interval. The last result,
build and Unix timestamp are saved in the global configuration. No check
is performed automatically in the viewer or when the preference is disabled.

## Stage 4 Discord activity

Discord activity is opt-in and requires a registered application ID supplied
as RELUVA_DISCORD_APP_ID at build time. The local IPC worker uses Windows
named pipes or Unix domain sockets on Linux and macOS. It sends a game title
and optional session start timestamp, not file paths, save data or account
credentials. The worker retries unavailable connections without blocking
normal gameplay and attempts to clear activity at session exit. Unregistered
builds remain disabled. Protocol framing and payload construction are covered
by offline tests; live client handshake, event handling, reconnect behavior
and platform certification remain open.

The IPC worker now waits for a READY event before sending activity, reads
incoming frames while connected, answers ping with pong, and reconnects after
close, malformed frame or ERROR events. Idle sockets are not treated as
failures. Additional Linux sandbox endpoint candidates are checked. Header
validation and top-level event selection have offline coverage. This is not
a full JSON RPC implementation; nonce-matched acknowledgements and a mock
server transport test remain outstanding.

Activity requests now carry explicit nonces, and matching SET_ACTIVITY
responses are required within three seconds before activity is considered
acknowledged. The launcher exposes the last worker outcome and allows
sharing a generic activity instead of the game title. Elapsed time remains
independently optional. Acknowledgement is not proof of public visibility;
Discord account privacy settings and client behavior determine visibility.

The IPC reader validates the entire envelope before accepting a requested
field, rejects duplicate requested fields and malformed nested values, and
requires READY to be a DISPATCH event. Clearing activity uses a separate
nonce and a short acknowledgement window; the launcher distinguishes a
confirmed clear from an unconfirmed one. Offline tests cover malformed
handshakes and acknowledgements. Transport tests with a mock endpoint and
live registered-client certification are still required.

The connected Discord session exchange is now independent of platform socket
setup. Production transports and a scripted in-memory mock use the same
handshake, ping, activity acknowledgement and clear logic. Tests exercise
normal clearing, rejection, disconnect, invalid handshake, failed write,
unconfirmed clearing and cancellation before handshake. The mock does not
exercise OS pipe/socket I/O or timed reconnect scheduling; those require
separate transport and live-client checks.

## Stage 4 Continue Game

Clue and Cluedo now advertise local resume support. Discovery scans only the
eight engine-owned save slots in the selected target's saves folder, checks
the save and play format versions, excludes linked files and sorts by file
modification time. The native Play loader validates the complete state at
startup; a failed resume returns an error instead of starting a new game.
Discovery is structural, not full board-state validation. Network sessions
are not resumed. Other engine capabilities remain disabled until their own
startup paths and save validation are implemented. Retail game acceptance
and CI execution remain outstanding.

Murder on the Orient Express now enumerates parsed native local saves and
starts the existing asynchronous preload/load sequence, checking the saved
scene against the installed archive. Harbinger enumerates recognizable DS9
save headers and starts through its native loader with stricter truncation,
scene and script-position checks than menu recovery. Developer start modes
are excluded. Neither engine falls back to a new game when a requested
resume fails. Discovery tests use synthetic files; actual startup with retail
assets, cross-release compatibility and full validation remain unverified.

The Fallen now discovers local .dsa/.dss saves, validates native package
headers and Level records, and resumes through the existing load travel
path instead of playing the intro. Elite Force resumes local single-player
saves matching the installed original/expansion DLL, validates native header
chunks, skips save relocation and input recording truncation on launcher
resume, and returns startup errors. Modded and unclassified saves are
excluded for now. Native engine loading remains the definitive validation.

Star Trek: Generations now supports launcher resume for its nine manual
slots and automatic slot. Only local campaign saves with bridge-capable
supported format versions are listed; resource viewer positions, developer
story/combat starts and unsafe identifiers are excluded. Resume initializes
the existing campaign and bridge before calling the native state loader,
without the intro or main menu. Header discovery is not complete validation.

Remaining engine applicability review: AGE has persistent driver records
and replays rather than a resumable live race; NetImmerse persists Game.txt
progress through the retail program; NFS persists retail game settings and
progress. No verified direct resume entry point was found for those engines.
Sith runs the retail executable and has a configurable command line, but a
verified saved-game startup argument and compatible save validation are
still needed. Birth of the Federation can read save summaries but its
playable load path is explicitly unimplemented. New Worlds has no saved
games at all (the player confirmed the original has none): a mission is
played from its start and `game.ini` keeps only each race's progress, so it
offers no resume and says why. Testbed has no game state. These engines keep resume disabled rather
than offering a button that only opens their normal menu.

The launcher caches discovery for the selected target for ten seconds and
invalidates on target, install/save path or settings changes and on return
from gameplay. Continue Game picks the latest unique identifier; Saved Games
allows explicit selection and refresh. Both paths revalidate immediately
before launch, and the executable checks again before engine startup.
Discovery exceptions and unsafe target names are reported. The list displays
labels and IDs; calendar timestamps require normalization of the remaining
engines' file clock values. Discovery is synchronous on cache refresh.

Save modification timestamps now use Unix seconds across all six integrated
engines and the picker displays local calendar dates. Selected-target
background discovery uses a single worker with a copied target/settings
snapshot, discards superseded results and reports an explicit checking
state. Worker completion is joined before leaving the launcher; the
final user-requested revalidation is deliberately synchronous. A blocked
filesystem read can therefore still delay shutdown or a requested launch.

Additional offline discovery fixtures cover Unreal legacy save versions,
truncated headers, unsupported versions and ordering, and Elite Force
original/expansion discrimination, unknown formats and reserved slots.
Elite Force discovery reads only the size observed before opening, rejecting
files that change length during the read. Library import, relocation and
backup restoration drain the discovery worker before modifying files.
These fixtures check discovery, not full retail state restoration.

Manual pause source-level support is enabled for local Clue/Cluedo, The
Fallen and Generations sessions. Clue disables backend suspension while
its network session exists, including lobbies. Generations cancels held
mission, combat, bridge and menu input before handling focus transitions,
with an idempotent focus pause contribution. The backend synchronizes
clock snapshots, updates the paused window title and permits Ctrl+F5
while paused. Actual SDL audio, rendering, network and retail gameplay
acceptance remains required; other engines are not enabled by this batch.

Manual pause is also enabled for Murder on the Orient Express, Harbinger
and Elite Force. AWE currently excludes active puzzles from backend
suspension pending puzzle-specific timing and drag certification. Harbinger
forwards focus boundaries and clears pending arcade shots; its fixed-step
clock uses the backend's suspended time. Elite Force limits suspension to
the start and single-player pages and clears legacy joystick and UI keys on
focus transitions. Holomatch pages are deliberately excluded, including
offline bot matches, until finer network-state gating is verified. These
are source-level integrations, not live gameplay certification.

AGE (Midtown Madness 2) now opts into manual suspension for local races,
using its existing input release and backend simulation clock. Network
menus, garage selection for multiplayer and active sessions forbid both
manual and focus-loss suspension. Sith, NetImmerse and NFS run retail code
on independent workers: backend-only suspension is explicitly disabled
until a cooperative virtual-machine pause and virtual-clock contract is
implemented. The shared pause clock is extracted for deterministic tests
covering tick zero, repeated requests and consecutive suspension intervals.

The x86 layer now contains a cooperative pause gate with bounded controller
acknowledgement, cancellation of timed-out requests and shutdown release.
Win32 execution checks it at instruction slices and scheduler idle boundaries;
the default virtual Windows clock excludes acknowledged suspension time.
This is infrastructure only: retail player hosts do not yet invoke the gate,
custom deterministic/scaled clocks are not yet coordinated, and audio,
network and native-call wait boundaries require further integration. The
three retail engines therefore retain their existing pause prohibition.

LEGO Alpha Team now uses a worker acknowledgement callback before the SDL
frontend freezes. A failed or expired request leaves the frontend running.
The player retains a shared suspension handle without holding its frame/input
mutex during the wait, drains pending releases before acknowledging, and
closes the gate before joining. The callback is removed before player teardown.
Sith and NFS remain disabled pending network and custom-clock integration.
Audio/device synchronization and actual retail acceptance remain unverified.

Sith and NFS now connect the cooperative worker handshake for explicitly
offline installations only (Network play = Off). The default network-enabled
setting remains unchanged and prevents suspension. Sith releases held guest
keys/buttons and neutralizes offered controllers, and disables DirectPlay
transport in offline mode. NFS drains queued input at suspension boundaries,
removes callbacks when leaving its play page, and releases the gate before
joining the host. Scaled NFS timing follows suspended virtual elapsed time;
instruction-based deterministic timing does not advance while parked.
These changes require live verification of input delivery, native waits,
audio, offline network exclusion and both retail games.

Manual pause applicability review is complete for the 13 engines. Birth of
the Federation supports suspension in its currently implemented local menus
only (strategy gameplay and multiplayer are not implemented). Testbed
exposes pause for clock, rendering and audio diagnostics. New Worlds
supports manual pause in play: time, sound and held keys stop with it. The cooperative gate now
waits for the previous thaw before acknowledging a new request, and tests
exercise twenty consecutive cycles, repeated requests and close while parked.
SDL reports a failed handshake in the window title for three seconds and
attempts to cancel partially completed requests. Native long-running waits
still may time out; actual retail audio and network certification remain
pending. No claim is made of full gameplay support for unfinished engines.

Shared FPS pacing now uses a monotonic presentation boundary for both 2D
and 3D submission. Time already spent rendering or waiting for VSync counts
toward the next interval; late frames do not create catch-up bursts. Reset
pacing on graphics recreation, display settings changes and pause resume.
Explicit limits below the engine minimum revert to native defaults; limits
above its maximum are clamped. Only Testbed (15–360) and the implemented
BOTF menus (30–60) opt in initially. These are source-level conservative
ranges, not measured runtime certification. All other games keep native
pacing pending their individual simulation and network review.

Native FPS review: Clue and Orient Express expose provisional 30–60 FPS
presentation caps, Harbinger 50–60 (its simulation steps every 20 ms), and
Elite Force, Midtown Madness 2 and The Fallen 60–120. These ranges restrict
explicit caps, not the actual achieved FPS. A runtime bypass resets pacing
when entering or leaving timing-sensitive modes: Clue network sessions,
AWE puzzles and movies, Holomatch pages, AGE network menus/races and
replays. Generations keeps native pacing because its punch animation and
mission updates remain coupled to rendered frames. None of these ranges
has been certified with retail assets, and VSync remains independent.

FPS applicability review covers all 13 engines. Sith and LEGO Alpha Team
reuse the monotonic frame pacer at their worker-side virtual display flips,
using actual submission timestamps rather than planned wake times. Sith
retains its existing native Frame rate option; Alpha Team retains 60 Hz.
NFS retains original guest timing and asynchronous render-queue behavior.
Generations preserves original one-animation-frame-per-tick punch behavior,
with zero-duration and elapsed-counter overflow guards. These four engines
show explanations for unavailable shared FPS caps instead of adding a
second limiter. Harbinger's 50 FPS boundary is now selectable. New Worlds
allows 30–60: play moves in fixed 50 ms ticks, the camera too, whatever
the frame rate. The original default timing and network restrictions remain.

Compiled game metadata is now parsed by a shared validator. Duplicate keys,
malformed sections and missing required descriptive fields are rejected.
Tests cover all compiled records, regional aliases and malformed inputs.
Unknown historical values remain blank rather than inferred.

Metadata distinguishes viewer-only engines and diagnostic utilities from
retail gameplay. New Worlds launches through the normal player into its
front end (partial: no multiplayer yet); its data viewer is still there.
Testbed has its own non-retail record. Original features and current engine
capabilities have separate sections, including action remapping and FPS
restrictions. Player-count syntax is validated, but unknown historical
counts, release dates and languages are intentionally not invented.

Launcher layout switches to stacked panels below 580 logical pixels,
wraps the search toolbar in narrow panels, bounds grid column counts,
and uses the same launch eligibility checks in all three library views.
The Continue Game tooltip guards against a cleared save list after launch.
Layout geometry has deterministic unit coverage; visual DPI testing remains.

Appearance refinement adds consistent control rounding and spacing, custom
palette contrast feedback (opaque text against four backgrounds), a scale
reset, DPI-aware initial dialog sizes bounded by the viewport, and shared
icon rendering across library views. Contrast feedback is advisory, not
an accessibility certification. Visual and controller navigation tests remain.

Library navigation follows focused rows and tiles when ImGui navigation is
visible; launching still requires explicit Start activation or mouse double
click. Single-result filters select their result, matching counts and selected
game headings clarify context, and double-clicking the sidebar splitter resets
its width. Settings are grouped by purpose. Stacked sizing reserves space at
high scales and invalid DPI is ignored. Physical navigation tests remain.

## Stage 4 completion baseline and acceptance checklist

The final Stage 4 code review baseline is commit
`e58e96341e30c81e75ddcc67755296dbc967ddd6` on launcher/library-details.
[CI run 47586498440](https://github.com/Eldricos/Reluva3D/actions/runs/47586498440)
completed with 19 successful jobs, no failures and two skipped jobs (macOS
and commit policy). Windows, Linux, all 13 standalone engine jobs,
documentation, code style, engine list and template checks passed.
Stage 4 code-level review is complete; retail and hardware certification
remains open.

| Engine | Local resume | Manual pause | Explicit shared FPS range |
|---|---|---|---|
| AGE (MM2) | No | Local races | 60–120 |
| AWE (Orient Express) | Yes | Outside active puzzles | 30–60 |
| BOTF | No | Implemented menus only | 30–60 |
| Clue / Cluedo | Yes | Local sessions | 30–60 |
| id Tech 3 (Elite Force) | Yes | Start and single-player pages | 60–120 |
| NetImmerse (Alpha Team) | No | Cooperative guest pause | Native 60 Hz |
| New Worlds | No (the game has no saves) | Local gameplay | 30–60 |
| NFS II SE / III | No | Explicit offline mode | Native timing |
| Sith (JK / MotS) | No | Explicit offline mode | Native frame-rate setting |
| Generations | Yes | Local gameplay | Native cadence |
| Harbinger | Yes | Local gameplay | 50–60 |
| SimAnt (hosted) | No | Everywhere | Its program's pace |
| Unreal (The Fallen) | Yes | Local gameplay | 60–120 |
| Testbed | No | Diagnostic | 15–360 |

Ranges are provisional explicit presentation limits, not measured FPS or
simulation guarantees. Native defaults and runtime restrictions take precedence.

For release acceptance, record the platform, game release, build revision,
settings, expected and observed results for each applicable check:

- Resume: create two native saves, check ordering and explicit selection,
  remove or corrupt a save after discovery, verify failure without overwriting
  another slot or silently starting a new game. Check developer and network
  modes remain excluded where required.
- Pause and pacing: hold movement during pause and focus changes, resume,
  quit while paused, compare timers and audio, exercise both VSync settings
  and supported cap endpoints. Verify online sessions cannot suspend.
- Input: disconnect and reconnect each assigned controller while held, switch
  focus and contexts, test identical devices, wheel endpoints, clutch, shifter,
  and force feedback stopping on pause and disconnect.
- Storage: use disposable copies to test cancellation, destination collision,
  failed configuration publication, backup/restore and uninstall recovery.
  Staged save writes preserve old files until replacement is ready; abandoned
  .part-* directories are not automatically recovered or removed. Uninstall
  recovery directories contain original-path.txt for manual recovery.
- Desktop: verify all library layouts at narrow widths and high DPI, keyboard
  and controller navigation, contrast, dialogs, fullscreen and audio fallback.
- Network services: test HTTPS success, offline and rate-limit handling,
  cancellation, registered Discord client reconnect and activity clearing.
  The in-memory mock does not certify operating-system IPC transport.

Do not mark an untested mode as certified. Record failures separately from
unsupported modes and retain the successful automated baseline until a
consolidated correction is ready.

New backups publish their version-two completion record only after verified
save copying succeeds. The record distinguishes settings-only backups from
backups containing saves; restore rejects a missing or unexpected saves
directory. Version-one backups remain readable for compatibility, without
this completion check. Uninstall recovery cleanup removes only its known
record and empty container after installation cleanup or rollback.

## Stage 5 engine capabilities: rules and decisions

Stage 5 of the launcher roadmap (December 2026) made every launcher
feature that depends on the game come from its engine, and every game
answer for it: it offers the feature, or says why not.

### Rules

- **Say why not.** A game without Continue Game, manual pause or the
  shared frame cap gives a reason (`GameplayCapabilities`'
  `resumeRestriction`, `pauseRestriction`, `fpsRestriction`), shown in the
  details panel. Reasons are the engine's facts, not guesses;
  `library_maintenance`'s *capability reasons* test holds every game to it.
- **Verify Game Files** (`common/verify.h`): an engine lists the files it
  needs, each with a test: its release's size and hash, where detection
  knows the release whole (else being there); an archive that opens, with
  every file in it read back where the format allows (gob, zip, ar, viv,
  pac), or its header and directory (Unreal packages, New Worlds' cat).
  The result names every file at fault. Files left on a game's CDs aren't
  asked for. Moving a game verifies its copy the same way.
- **Compatibility status** follows each game's own docs, not hope: no game
  is `complete` until its docs record a whole playthrough by a person in
  Reluva. `known_issues` names the game's KNOWN_DIFFERENCES.md, which the
  details panel opens on the project's site.
- **Documents** (`MetaEngine::documents`): only files recorded in our docs
  or reported from an install by the maintainer; opened by the platform's
  viewer, or named with where the game itself shows them.
- **Metadata** (ESRB, players, languages): only with a source cited beside
  the value; otherwise blank.

### Decisions

- **Continue Game** gained no game. mm2 has no saved games; botf has no
  game to start after setup; nfs2se and nfs3 have none that can be loaded
  (the maintainer); legoalphateam's Adventures resume through its own
  menu; jk's and mots' `.jks` saves are known, but no way to start the
  hosted program in one is (no command-line option recorded or known to
  the maintainer; the loader at `0x4dab70` is reached only from *Load
  Game*, untraced).
- **Verify Game Files** for awe, clue and stharbinger, kept to
  detection's check at first, now reads their files with each game's own
  readers (December 2026; [Deeper Verify Game Files](#deeper-verify-game-files)).
- **Compatibility**, reviewed with the maintainer: attwn playable (a new
  game to the credits, all four endings); mots playable (jk's evidence);
  botf detection_only; mm2 partial (no playthrough by hand recorded), its
  pages and the README matching; nfs2se partial, for the same reason
  (the maintainer, December 2026).
- **Still blank, no source found:** ESRB for nfs2se (only Need for Speed
  II's listing) and stgenerations; maximum players for mm2, botf, stvef,
  nfs3, nfs2se (two raced, its lobby with eight rows), jk and mots.
  nfs2se's developer is EA Canada, by Wikipedia's text, the maintainer's
  choice where its infobox has EA Seattle for the PC. Other games' manuals wait for the maintainer's list
  of what each install holds.

## Stage 6 desktop integrations: rules and decisions

Stage 6 of the launcher roadmap (December 2026) let a game in the library
be started from the desktop like any other program, and made a build say
which optional integrations it has.

### Rules

- **Shortcuts** (`gui/desktop_integration.h`): one writer,
  `writeShortcut`, for the desktop and the system's menu of programs
  (`menuFolder`: a Reluva folder in the Start menu's Programs; Linux's
  `$XDG_DATA_HOME/applications`; `~/Applications/Reluva`). Each starts
  Reluva with the target, is named "Reluva - <game>", and never replaces
  a file: a Windows `.lnk`, a Linux `.desktop` entry, a macOS `.app`
  bundle (`writeAppBundle`: an `Info.plist` and a launch script).
- **Icons:** the launcher's cached PNG of the game's icon. Linux entries
  name it; a Windows `.lnk` names a one-image `.ico` written beside it
  (`writeIconFile`); a macOS bundle keeps the system's icon, as it would
  need an `.icns`.
- **Removal:** each shortcut made is recorded with its game
  (`desktop_shortcut`, `menu_entry`; left out of a library export), and
  Remove offers to delete them: a file only, or a bundle holding nothing
  but what Reluva wrote and Finder's `.DS_Store`.
- **Play history outlives removal:** Remove keeps the last played date,
  time played and launch count under the game's engine and id
  (`engine:play-history`), and adding that game again, from any folder,
  adds them to the new entry.
- **Optional features say so:** configure prints whether update checks
  (libcurl) and Discord presence (`RELUVA_DISCORD_APP_ID`) are built in,
  and why not; the launcher's settings tell the player the same.
  DEVELOPMENT.md says how to turn each on.
- **Tests:** the writers that can are built on every system, so
  the Linux tests check the `.desktop` entry, the `.ico` and the bundle.

### Decisions

- Launching a chosen game when Reluva starts is off the roadmap for now,
  by the maintainer's decision.
- Checked by the maintainer on Windows: desktop and Start menu shortcuts
  with the game's icon, their removal, and play history surviving a
  removal. Linux's entries and the macOS bundle wait for a machine to
  check them on; the CI's tests cover their files.
- Discord presence stays out of every build until the project registers
  a Discord application id.

## Stage 7 launcher additions and data safety: rules and decisions

Stage 7 of the launcher roadmap (December 2026) added what a player needs
to report a problem or start over, then read the launcher against two
rules: it never loses or damages a player's data, and it reads as
CODING_GUIDE.md asks.

### Rules

- **Additions:** `date_added` (Unix seconds) when a game is added, kept
  by a library import, blank for games added before; launcher keys
  (Enter, Delete asks, Ctrl+F), only while the game list or nothing has
  the keyboard; a log per run (`logs/<target>/`, the newest five, pruned
  by name only) and *View Logs...*, which reads at most 4 MB from a log's
  end; *System Information*; *Save Diagnostic Report*, with the home
  folder and the account name hidden and the launcher's own state left
  out; *Reset Settings...*, which keeps a game's identity, install,
  history, favourite, collections and recorded shortcuts; *Developer
  mode*, off unless set, and absent from builds without
  `RELUVA_DEVELOPER_KEYS`.
- **Settings are saved whole or not at all:** written, flushed, renamed
  into place and the folder synced (`Config::save`). A change that can't
  be saved goes back to what it was and says so; Locate Game, the
  library folders and a move roll back whole. After a portable move the
  settings are frozen until Reluva restarts.
- **Nothing is deleted on a value alone:** an install only when Reluva
  made it (its `import_owned` setting and the folder's owner
  marker agree) or the player asked;
  a shortcut only when it is in the desktop or menu folder, named
  "Reluva - ...", and our kind of file, and only once the settings are
  saved. Backups don't carry shortcut paths.
- **A failure leaves what was there:** an import or patch sets aside each
  file it replaces until the whole plan has worked, and can't write
  outside its folder; a new import that fails leaves nothing. A restore
  sets the old saves aside in a dot folder.
- **A move deletes only what Reluva made, unchanged:** the copy is
  checked, marked as Reluva's (`maintenance::markInstallOwner`) and
  saved as the game's place; then the old folder is deleted only if it
  is Reluva's (`maintenance::ownedInstall`, checked before and after the
  copy) and still holds what it did when copying began
  (`maintenance::folderState`). It is renamed aside before the
  comparison and put back if it changed. A player's own install is only
  copied; its copy is Reluva's, so Remove can uninstall it.
- **The launcher's code** is `src/gui/launcher*.cpp`, one file a window
  (library, details, input, settings, maintenance), sharing
  `launcher_parts.h`. What can be tested without a window lives outside
  `Launcher`: `library_view.h` (search, filters, favourites, collections,
  order) and `library_maintenance.h` (backup, restore, shortcuts,
  reports, locate, scan).

### Decisions

- Kept as they are, on purpose: play time and window placement that fail
  to save stay in memory and go with the next save; settings values lose
  spaces at either end on reload (nothing that deletes trusts a value
  alone); the library's view is saved with the next save, not on its own.
- Left in place rather than shared, each shorter to read where it is:
  the three library views' row handling, the wheel calibration's resets,
  the Discord exchange's three receive loops.
- Player builds don't carry the debug keys (the maintainer's decision).
- Items 1 to 8 checked by the maintainer on Windows.

## Stage 8 launcher and Verify Game Files tests

Stage 8 (December 2026) tested, without a window or a game, what the
library does with a player's games:

- `gui.unit.library_view`: search, each filter, favourites only and
  first, a collection's members, renaming and deleting one across every
  game, and the order by each kind of column with blanks last.
- `gui.unit.library_scan`: Locate Game to the game, another game, an
  empty folder, and a folder another game has; Scan for Games through
  subfolders, not following folder links, leaving out games already
  added, stopping when cancelled, and on a missing folder.
- Verify Game Files for every engine on its made-up install, through
  `test::checkVerifyGameFiles` (`tests/support/verify.h`): a whole
  install passes; a missing file and a damaged archive are named, a
  whole one isn't. awe, clue and stharbinger, which check what
  detection does, get the pass and the missing case. New Worlds knows
  its release only by `glblgame.cat`'s hash, so its test checks only
  what is named. Unreal's Verify now names the release's files
  (`unreal::releaseFiles`) where it said only "not the game".

Each Verify test was seen to fail with Verify's damage check, and the
detection-only default, broken.

## LEGO Island and Ultimate Yahtzee in the launcher

Both came from `main` before the launcher checklist
([launcher-integration.md](launcher-integration.md#checklist))
applied to them, and were brought in line in December 2026:

- **Game details:** `metadata/legoisland.ini` and `metadata/yahtzee.ini`,
  each value with its source. Ultimate Yahtzee's developer is blank, as
  sources disagree; LEGO Island's languages are blank, as Reluva knows
  only the English 1.0 release.
- **Icons:** `ISLE.EXE`; the edition's program in `YAHTZEE/`, where an
  import puts it, or at the top of a game folder added as it is.
- **Window title:** the game's name, and LEGO Island's 1.0 where its
  files are 1.0's; the language comes from detection.
- **Capabilities:** none offered, each with its reason: both run the
  game's own program in the x86 interpreter, which keeps its own saves,
  and pausing it or capping its frames hasn't been tested. LEGO Island
  has its own frame rate setting, and its losing focus stops its program
  and clock through the pause handshake (as Jedi Knight's and LEGO Alpha
  Team's), releasing what was held; Pause/Break waits for a check by
  hand. Neither has launcher action bindings.
  Both are *Launcher only*, as neither has key settings of its own
  (Stage 4 native controls), and the details panel says their controls
  are fixed.
- **Documents:** Ultimate Yahtzee's readme and rules for each edition;
  the rules are read from the game's Help menu. LEGO Island's readme,
  `README.HLP`, added since
  ([Manuals the games ship](#manuals-the-games-ship)).
- **Verify Game Files:** LEGO Island checks its release's files and
  `ISLE.EXE`, reads `WORLD.WDB`, and reads the CD's SI archives an import
  copies to `lego/Scripts/`, each as long as its header says: for 1.0
  all 26, for another release those there. Its engine test damages an
  archive and the world database; its game-files test verifies a real
  copy. Ultimate Yahtzee checks the edition's files by size and hash; its
  tests use made-up files, so a whole install is left to the game-files
  test.

## The game's name in the library

The library list (and the Compact List and Large Icons views) is the only
place the launcher names a game: not above Start, nor at the top of the
details panel. It shows the engine's structured title (`titleInfo`): the
plain name, then an installed expansion in brackets, then any options
turned from their defaults. The release and language that detection
descriptions carry ("(US, 1.0)", "(2.2, CD)", "(German)", "(unknown
release)") are left out, as the Version and Language columns show them.

- Every engine with such a description gives a `titleInfo`: age, awe,
  botf, clue, netimmerse, nfs, sith and unreal were added for this,
  besides idtech3, legoisland and yahtzee. NFS III's Classics release is
  its version; Clue's CD-or-install is left out, as it's where the game
  runs from, not what it is.
- A game whose folder is missing keeps its name, without the expansion
  or version, which need its files.
- Star Trek: Generations, New Worlds and Harbinger give their plain
  names. Generations' description, which says when its CDs are missing
  (an entry added before Discs Needed, below), still shows where
  descriptions are used.
- The description is still used where the release matters: import
  plans, duplicate and missing-game dialogs, errors.

## Discs Needed: games not added without their CDs

A game whose install can't be played without its CDs isn't added to the
library as it is. Six games are:

- **Star Trek: Generations** reads its story, space combat, music and
  movies from its two CDs as it runs. It asks its resource search, the
  same the game makes when it starts, whether every data file is in the
  folder, in the CD folders the entry's `cd1=`/`cd2=` name (for Locate
  Game, where there's an entry), or else in the folder's `disc1/` and
  `disc2/`. An import's folder passes; an install alone doesn't.
- **LEGO Island** plays its worlds from the SI archives in its CD's
  `LEGO\SCRIPTS` folder, and the installer copies only `NOCD.SI` of them
  ([game-files.md](engines/legoisland/systems/game-files.md)). A folder
  passes with any other of the CD's archives under `LEGO/SCRIPTS`: the
  CD, an import, or an install with them copied in.
- **Harbinger** reads disc 2's scenes from it when they're reached, and
  can't ask for it ([KNOWN_DIFFERENCES.md](engines/stharbinger/KNOWN_DIFFERENCES.md)).
  A folder with disc 1 and not disc 2 is asked for it; both CDs, side by
  side or imported, pass, and so does a folder with no CD's mark
  (`DS9/TORPEDOS/CD`: an install or an extracted copy), which can't be
  told apart from a complete one.
- **Need for Speed II SE** reads its tracks from its CD; its install
  has none ([README.md](engines/nfs/games/nfs2se/README.md#using-it)).
  It looks for the CD's copy as the game does: where the entry's
  `cdpath=` says, in the folder itself, or beside it. The CD, an import
  and an install with the CD's copy beside it pass.
- **Jedi Knight** checks for a CD before its opening and before each step
  of its episode, and asks for it until it's in: CD 1 for levels 1 to 8,
  CD 2 for 9 to 21 and their cut scenes
  ([jk-cd.md](engines/sith/games/jk/formats/jk-cd.md)). **Mysteries of the
  Sith** asks for its own CD the same way, and once for Jedi Knight's CD 2
  on its first start ([README.md](engines/sith/games/mots/README.md#proof-of-owning-jedi-knight)).
  Asked for while a copy of either CD isn't found where the engine finds
  them (`sith::findFolders`): the entry's `cd1path`/`cd2path`, in the
  folder (an import's `cd1/` and `cd2/`) or beside it.

The rule is each engine's (`MetaEngine::missingParts`). Then:

- **Add Game** on such a folder opens *Discs Needed*: the engine's reason,
  then *Add Disc...* and *Cancel*. A disc that's accepted turns the
  request into an import of the install with that disc (`planImport`,
  `addToImport`), shown in the Import Game window, which adds the other
  disc with its own button. A folder that isn't a disc of the game keeps
  the popup open, with why.
- **Import Game** won't start while the plan says it's incomplete
  (`ImportPlan::incomplete`): for Generations, until the install and both
  CDs' files are in it; for LEGO Island, until the game's own files and
  the CD's scripts are; for Harbinger, until both CDs are; for NFS II
  SE, until its CD is; for Jedi Knight, until CD 2 is, and for Mysteries
  of the Sith until Jedi Knight's CD 2 is (CD 1 or the game's own CD is
  what the import starts from). The reason is shown under the plan's
  notes and on
  the disabled Import button.
- **Choose Game** (several games in one folder) goes the same way as Add
  Game. **Scan for Games** lists such an install unticked and greyed,
  with *Add Discs...* beside it, which closes the scan and opens Discs
  Needed for it; Select All leaves it out.
- **Locate Game** (an entry whose folder is gone, pointed at a new one)
  checks the same, with the entry's settings: a folder without the discs
  opens Discs Needed for that entry, and the import that follows points
  the entry at the imported folder instead of adding a new one, so its
  settings, saves and play history stay. The folder is marked Reluva's
  (`import_owned` and the owner marker), as a new import's is.
- **Developer mode** adds a third button to the popup: *Add Folder as It
  Is* (from Add Game, Choose Game or Scan), or *Use Folder as It Is* (from
  Locate Game). It adds or points the entry at the folder without the
  check, for playing from the CDs where they are: the game then needs
  `cd1=`/`cd2=` in the entry's `reluva.ini` section to find them (a
  developer setting the launcher doesn't show). Without developer mode
  the popup has only *Add Disc...* and *Cancel*.
- **Not changed:** entries already in the library, until they're located
  again.
- **Tested** by stgenerations.unit.detection's "add game asks for the CDs"
  (install alone asked for; one CD still incomplete; both importable; the
  import's folder passes; cd1/cd2 settings naming the CDs pass) and its
  piece-by-piece import, and gui.unit.library_scan's "locate game needs
  discs". The popup was checked rendered with made-up files: asked for,
  a wrong folder refused, one CD into Import Game with Import disabled,
  both enabling it; from Locate Game through to the entry pointed at
  the import, its play time kept; and in developer mode, Add Folder as It
  Is shown and adding the install. library_scan also checks Locate's
  bypass. legoisland.unit.import checks an install alone asked for, the
  CD and the import passing, and the plan incomplete until it has both
  parts; stharbinger.unit.detection, disc 1 alone asked for, both discs,
  an install and the import passing, and the plan incomplete until it has
  both discs. Neither has been tried in the popup with real discs.
  sith.unit.folders' "missing discs" checks each game with neither CD,
  one, both, and the second found through `cd2path`; sith.unit.import, each
  plan incomplete until its CD 2 is added; library_scan's "locate game",
  a Jedi Knight install alone asked for and taken as it is with the check
  off. Not yet tried in the popup.

## Missing content: what a game plays without

Some games can be played without part of what's on their CD, but play
silent or with less: Discs Needed would lock them out. The launcher says
what's missing instead, and adds the game. How to choose between the two,
and the games that still need one, are in
[Files left on the CD](launcher-integration.md#files-left-on-the-cd).

- **The rule** is the engine's (`MetaEngine::missingContent`):
  - **Birth of the Federation:** a minimum install leaves `music.snd` and
    the movies on the CD ([game-files.md](engines/botf/systems/game-files.md)).
    Missing when the game's own search (`GameFiles`: the folder, its
    language folder, `Stbof.ini`'s `CDPATH` and its language folder)
    finds no `music.snd`, or no `open.avi`. It says which, and to copy
    them in.
  - **Clue:** the music is the CD's audio tracks, which no file on the
    disc holds ([KNOWN_DIFFERENCES.md](engines/clue/KNOWN_DIFFERENCES.md)).
    Missing when none of `track02` to `track05` (`.wav` or `.mp3`) is
    among the game's files, run from the CD or an install. It names
    `reluva-tool cue-rip`.
  - **James Bond 007: Nightfire:** an install may leave the 35 mission
    movies on CD 2, and CD 1 doesn't have them
    ([game-files.md](engines/nightfire/systems/game-files.md#in-the-launcher)).
    Missing when any of them isn't in the game's `bond/movies`, by
    name in any case. It says how many, and to copy them from the CD or
    import again with CD 2. Tested by nightfire.unit.import's "missing
    content".
  - **Jedi Knight and Mysteries of the Sith:** the music is the audio
    tracks of the CD in the drive, played from those beside a CD copy's
    files: a cue sheet's, or ripped as `track02` and on
    ([hosting.md](engines/sith/games/jk/systems/hosting.md)). Missing when
    a CD copy that's found has none: either of Jedi Knight's, or
    Mysteries of the Sith's own (Jedi Knight's CD 2 isn't its music).
    It says which, and to import again from an image or put the ripped
    tracks there. Tested by sith.unit.folders' "missing music".
  - **Ultimate Yahtzee:** the movies and every mode but Classic read the
    CD's files, found beside the game (`YAHTZEE.ID` above or in its
    folder). Missing when they aren't, as after an import from the SETUP
    archives alone. It says to import again from the CD or an image.
- **Shown** under Installation in the details panel, as *Missing
  Content*, in the Partial colour, for a game whose files are found. It's
  asked again with the other checks the library makes every ten seconds,
  so it goes once the content is added. Add Game's status line adds
  "Some of its content is missing: see Installation in its details."
- **Not shown** in the list, nor at Scan or Import: an import's own notes
  say what it lacks.
- **Tested** by botf.unit.archives' "missing content" (both missing,
  then the music alone, then found through `CDPATH`), clue.unit.detection's
  "missing music" (missing, then a ripped track), and
  yahtzee.unit.detection's "missing content" (an install alone, then
  with `YAHTZEE.ID` beside it). The panel was checked rendered, with a
  made-up minimum install of Birth of the Federation.

## Manuals the games ship

The launcher's *Manual and Documents* (`MetaEngine::documents`) offered
the files of six games. More games ship readmes, but each file has to
be recorded where an install has it, not guessed.

- **Added:**
  - **Murder on the Orient Express** and **And Then There Were None:**
    `readme.txt`, the setup's "Txt Files", beside the program in an
    install and in Reluva's import ([motoe](engines/awe/games/motoe/README.md),
    [attwn](engines/awe/games/attwn/README.md)).
  - **Jedi Knight:** `README.TXT` and the troubleshooting guide,
    `Jedi.doc`. **Mysteries of the Sith:** `README.TXT`, the
    troubleshooting guide (`Sith.doc`) and `License.txt`. All in the
    install's own folder, by listings of a retail install of each
    (`Sith.doc` being the guide is inferred). The import copies only
    the game's files, so an imported game shows none.
  - **Need for Speed III:** `readme.txt`, in the install and on the CD
    (the same file, by its hash: nfs3 [PLAN.md](engines/nfs/games/nfs3/PLAN.md)),
    and `Patch/README.txt`, on the CD's online updater, which an import
    has, as it copies the CD whole ([net.md](engines/nfs/games/nfs3/systems/net.md)).
  - **LEGO Alpha Team:** `readme.txt` and `license.txt`, which are on
    the CD only, once its import has copied them beside the game.
  - **Need for Speed II SE:** `readme.txt` (the CD's `README.TXT`) and
    `license.txt`, which the setup copies beside the program, by an
    English install's listing; the CD alone has the readme
    ([first-survey.md](engines/nfs/games/nfs2se/research/first-survey.md#the-set-up)).
    Other languages' setups copy their own, presumably by the same
    names. The CD's `EAHELP.HLP` is Windows Help, which nothing here
    opens.
  - **LEGO Island:** `README.HLP`, a Windows Help readme, on the CD's top
    and copied beside the program by the installer and by Reluva's
    import ([game-files.md](engines/legoisland/systems/game-files.md)).
  - **SimAnt:** `README.WRI`, in the install, and `SIMANT.HLP`, which
    Reluva shows in the game.
  - **Star Trek: Generations:** `readme.txt`, the European release's
    readme, which the setup copies beside `sgens.exe` from disc 1's
    `README.TXT` (the same file, by its hash) and opens in Notepad; the
    import copies it too
    ([README.md](engines/stgenerations/README.md#releases)).
  - **Harbinger:** disc 1's `README.TXT`, at the CD's top and in an
    import's `disc1/`, by a listing of both CDs
    ([stharbinger](engines/stharbinger/README.md#in-the-launcher)).
    Where an install keeps one isn't recorded.
  - **Midtown Madness 2:** its booklet (`Booklet.pdf`), Readme
    (`Readme.rtf`) and troubleshooting (`TROUBLE.RTF`) beside its help
    file, by listings of a retail install and CD
    ([mm2](engines/age/games/mm2/README.md#the-install-and-the-cd)). The
    CD has the first two at its top, which its import copies too.
  - **James Bond 007: Nightfire:** `EA Support/readme.txt`, which the
    setup installs and the import keeps at the same path, by a listing
    of a retail 1.0 install; an import from CD 1 takes it from the CD's
    `Support/EA Support/`
    ([game-files.md](engines/nightfire/systems/game-files.md#the-install)).
    The rest of `EA Support/` is EA's, not the game's, and isn't copied.
- **Not added, and why:**
  - **LEGO Island's `W95TECHS.HLP`:** on the CD only, Mindscape's
    Windows 95 troubleshooting guide for its games, not the game's.
  - **`Jedi.txt` and `Sith.txt`:** small text files beside the readmes,
    whose content isn't recorded.
  - **The Voodoo3 patch's readme:** its name isn't recorded.
  - **Elite Force's 1.2 patch readme:** an RTF inside the patch's
    installer, not copied out.
  - **Clue:** its readme is quoted in the docs, but its name isn't
    recorded.
- **Tested** by gui.unit.library_maintenance's "game documents", which
  covers these games, and Readme was seen listed in the details
  panel for a made-up Orient Express folder.

## Import for more games

*Import Game...* copies a game into Reluva's library folder from its CD
and install, so the entry plays from one folder of its own. Five more
games have it, each copying only files recorded in its docs. The folder
copy they share (`addFolderToImport`, `common/detection.h`) keeps the
spelling of a folder already in the plan, so a CD in capitals merged
into a mixed-case install makes one folder, not two, and drops the CD's
`;1` versions.

- **Midtown Madness 2:** its CD's `GAME` folder, or the installed
  folder, copied whole; the CD's setup is left out. Either alone has
  everything the game needs ([mm2](engines/age/games/mm2/README.md)).
- **LEGO Alpha Team:** the install (the setup's cabinets aren't read, so
  the CD alone can't be imported), and from the CD its `lmiintro.avi`,
  `readme.txt` and `license.txt`, which the setup leaves there. The plan
  is incomplete without `LEGOATeam.exe`; the import then offers the
  readme and licence under Manual and Documents
  ([legoalphateam](engines/netimmerse/games/legoalphateam/README.md)).
- **Need for Speed II SE and III:** the install, then the CD whole but
  for its `SETUP`, `REDIST` and `DIRECTX` folders, files the install has
  already left out. The CD plays alone, so the plan is complete once
  any of its music (`GameData/Audio/pc/*.mus`) is in it, and an install
  alone is incomplete. The imported folder is its own CD
  ([nfs2se](engines/nfs/games/nfs2se/README.md),
  [nfs3](engines/nfs/games/nfs3/README.md)). Another game's CD is
  refused.
- **Birth of the Federation:** the install, and from the CD what a
  minimum install leaves on it: `music.snd`, and in the install's
  language folder (`Stbof.ini`'s `LANGUAGE`) the movies and the
  end-of-game narration ([game-files.md](engines/botf/systems/game-files.md)).
  The game finds them beside it, so Missing Content goes. The CD alone
  is incomplete (Reluva doesn't install the game); an install alone
  isn't, as it plays silent, but its note asks for the CD.
- **James Bond 007: Nightfire:** the install but SafeDisc's, Wise's and
  EA's files (its readme kept); from CD 1, a copy of its files or an
  image, its `Nightfire/` folder and `Support/EA Support/readme.txt`
  alone; from CD 2, its mission movies into `bond/movies/`, also when
  the folder chosen is the disc's own `Nightfire/` or a folder in it.
  Without the install or CD 1 the plan is incomplete; one without all
  the mission movies says how many are missing. Its buttons are
  *Add CD 1 or Installed Game...* and *Add CD 2...*
  ([game-files.md](engines/nightfire/systems/game-files.md#importing-it)).
- **Not added: The Fallen.** Which of its files are on the CD only, and
  where, isn't recorded, so there's nothing to copy that wouldn't be a
  guess.
- **Shown** as every import: the Import Game window, with *Add CD or
  Installed Game...* for the other part, the notes saying what's there
  and what's missing.
- **Tested** by common.unit.files' "folder into an import" (the merged
  spelling, `;1`, a folder skipped), age.unit.detection's "import",
  netimmerse.unit.import, nfs.unit.detection's "import" and "nfs2se
  import" (the folder then played from: its tracks and 3dfx program found),
  botf.unit.detection's "import", and nightfire.unit.import: each with
  made-up files, from the install and the CD apart and together, then
  imported and found again. Only Nightfire's has been tried on a real
  CD's files: planned from images of both its discs, and from copies of
  their files ([TESTING.md](engines/nightfire/TESTING.md#last-checked)).

## Patches and versions

The details panel's *Latest Supported Patch* and *Apply Patch...*
(`MetaEngine::addons`, `addToImport`) are for a patch Reluva can tell
from its files. Two more games have one; the rest of the list waits on
files not yet recorded.

- **Added: Need for Speed III's Voodoo3 patch.** The Classic CD's
  `Patch/Voodoo3` folder: a `voodoo2a.dll` built for Glide 3, and a
  `3ddata.dat`, which its readme says to copy into the install
  ([thrash.md](engines/nfs/games/nfs3/systems/thrash.md#the-voodoo3-patchs-voodoo2adll)).
  - Recognised by the install's `voodoo2a.dll`: installed when it's the
    patch's (110,592 bytes, naming `glide3x.dll`), available when it's
    another, unsupported with none.
  - *Apply Patch...* takes the CD (or a copy of it) or the patch's
    folder, and copies the two files as the readme says. In Import Game
    it's *Add Voodoo3 Patch...*, given the patch's folder: the CD itself
    is copied whole there, the patch's folder with it, unapplied.
  - Applied, `renderer=glide` (*Voodoo on Glide*) runs the patch's DLL on
    Reluva's Glide 3, on a Voodoo3, without `glidedll=`; the other
    renderers don't load it.
- **Added: Clue 2.2,** from a zip of the patch's files
  ([README](engines/clue/README.md#the-22-patch)).
  - Recognised by `Clue.exe`: 2.2 installed, 2.0 available, an unknown
    release unsupported. Cluedo is offered it too, but keeps its own
    dialogs, as the patch's `dialogInfo.res` is the US game's; the rest
    is the same for both languages.
  - *Apply Patch...* and Import Game's *Add Patch...* take `Patch.exe`
    (or any file beside it) once unzipped, and put its eight game files
    beside `Clue.exe`, where Reluva looks first. Import Game copies an
    install or the CD whole.
- **Apply Patch picks a file:** both patches take a file in the patch's
  folder for the folder (the Voodoo3 patch's `voodoo2a.dll`, Clue's
  `Patch.exe`).
- **Not added, and why:**
  - **LEGO Island 1.1:** only a hash of the whole of 1.1's `LEGO1.DLL`
    is published; Reluva knows a release by its files' sizes and the
    hash of their start, and the game runs its own code in the x86
    emulator, which hasn't run 1.1
    ([game-files.md](engines/legoisland/systems/game-files.md#telling-releases-apart)).
  - **Birth of the Federation 1.0.2:** the copy recorded draws "1.0.2"
    on its main menu ([screens.md](engines/botf/systems/screens.md)), but
    whether that copy was updated, and what an update's files are, isn't
    recorded ([executable.md](engines/botf/formats/executable.md)).
  - **The Fallen's other patch levels and languages:** to be added from
    owned copies (`src/engines/unreal/games.cpp`); none recorded yet.
- **Tested** by nfs.unit.detection's "voodoo3 patch" (made-up DLLs of
  each size: recognised, applied to a game's folder from the CD, and to
  an import from a file in the patch's folder) and clue.unit.detection's
  "import" (the CD's plans, offered as one game's two languages; what
  isn't the patch refused; Cluedo's own dialogs read in a copy of the CD
  patched for Clue).
  Clue's patch can't be made up (it's known by its `Clue.exe`'s hash):
  `reluva-tool import` of a made-up 2.0 install with the real patch
  (`-patch <its Patch.exe>`, and its folder) gave Clue 2.2 with the eight
  files, without `Patch.exe` and the readme. The Voodoo3 DLL had run on
  Reluva's Glide 3 through `glidedll=` before.
- **Checked in the launcher** (December 2026, offscreen, with made-up
  files and the real Clue patch): Apply Patch on an NFS III entry from
  the patch's `voodoo2a.dll` (the window, then the details: *Installed*,
  Apply Patch disabled, the Readme listed); Import Game of NFS III's
  install, then its CD, then the patch, imported and added; Clue's
  install with the patch's `Patch.exe`, imported as 2.2; Birth of the
  Federation's install, then its CD, imported with its music, movies and
  narration. Midtown Madness 2's and Alpha Team's imports, through the
  same windows, only by their unit tests.

## Deeper Verify Game Files

Four games' Verify Game Files checked only the files detection knows
them by. Each now reads what the game reads, with its own readers, and
names every file at fault:

- **Clue:** `Clue.exe` by its release's signature (2.0 or 2.2; another
  release only for being there); `dialogInfo.res` as a RESI file; `clue.lvl`
  as a data drive and a level; every resource drive (`.res`, `.a`, `.o`)
  opening as one. A RESI file has the `.res` extension too, so
  `dialogInfo.res` is the one `.res` not opened as a drive. It reads what
  the game finds (`GameData`): the install's `Data/Classic`, or the CD's
  language and shared folders, files beside `Clue.exe` first.
- **Harbinger:** each part of the game (each CD, or the install) has
  every `.LST`'s `.ALL` beside it, and each offset the `.LST` gives
  ascending and within the `.ALL`, as the archive reader requires
  ([archives.md](engines/stharbinger/formats/archives.md)); without
  reading the `.ALL`s whole. Disc 1's `SSE/SSE.ALL`, `.LST` and `.CAT`
  by the release's signature where it's known. Each file is named with its
  part's folder (`disc2/...`). A folder without the scene scripts and data
  isn't checked: it can't be played.
- **Murder on the Orient Express and And Then There Were None:** the
  release's files (the executable and the item list, by signature where
  known); every scene in `Locations`, `Cutscenes` and `Interface/Scenes`
  (`.ac2`, or `.ac1` for And Then There Were None) through the scene
  reader; And Then There Were None's scrambled text files (`.act`)
  unscrambled. The scene readers had read every retail scene of both
  games without an error (their READMEs and TESTING.md), so a scene they
  refuse is damaged, not unknown.
- **Not checked:** what the readers don't read whole: Harbinger's `.ALL`
  entries, Clue's images one by one (the game's files test does), the
  AWE games' models and textures.
- **Tested** by clue.unit.detection's, stharbinger.unit.detection's and
  awe.unit.attwn's "verify game files": a whole made-up install passes,
  and a damaged file of each kind, and one missing, is named. Not run on
  the real games yet.

## Settings For: engines with several games

Settings' *Settings For* list had *All <engine> Games* for every engine,
so a game with an engine of its own showed as "All Clue Games", one game
under two names.

- An engine says whether it's made to run several games
  (`MetaEngine::runsSeveralGames`), whether or not Reluva runs more than
  one of them yet: age, awe, idtech3, netimmerse, nfs, sith and unreal do.
  Only those are listed. botf, clue, legoisland, newworlds,
  stgenerations, stharbinger and yahtzee are named for their one game.
- Nothing is lost for those: an engine's own settings are in each of its
  games' Game Settings too, and the shared ones are there for every game.
- An engine left out is listed after all when its section in reluva.ini
  has something set (from before this), so what's set there, which its
  games show as "(engine's)", can still be changed or unset.
- Tested by gui.unit.library_maintenance's "engines with several games".

## Setting lists: each choice once

A setting's list used to start with the value it follows, marked with
where it comes from ("Off (default)"), then every choice again ("Off",
"On"): the second Off set Off at this level, so it stayed Off if the
level above changed. Two entries for one value read as a mistake, and
the difference is seldom wanted.

- Each choice is listed once, in the option's order. The one that is
  the level above's value carries where it comes from, and picking it
  unsets the setting (`launcher_parts::settingEntries`).
- To keep a game's setting whatever the level above does, set it while
  the level above differs; one already set to the same value as the
  level above shows as that one entry.
- A followed value that isn't a choice any more (an older reluva.ini's)
  is listed first, on its own, so it can still be picked back.
- Tested by gui.unit.labels' "setting entries".

## Controller assignments: players and driving devices

Game Settings offered Player 2's controller, and pedals, a shifter and a
transmission for both players, for every game, under labels like
"Player 1 device". Most games have one player at the computer, and few
drive.

- A game says how many people at one computer have their own controls
  (`GameplayCapabilities::localPlayers`, default 1). A game that takes
  turns on one set, as Clue does, has 1: its hot seat of up to six
  players passes one keyboard and mouse round, so there's no second set
  to offer. Need for Speed III has 2: in its split screen, player 2's
  bindings name a joystick of their own, Player 2's controller
  (nfs3 PLAN.md, Player 2's joystick). The testbed has 2 as well, to check two
  controllers.
- A game says whether it uses pedals, a shifter and a transmission
  (`drivingControls`): NFS II SE, NFS III and Midtown Madness 2 do, and
  the testbed, which shows them.
- Game Settings shows a game what it has. *All <engine> Games* covers its
  engine's games, so All Need for Speed Games has the driving devices
  and the Angel Game Engine's too. Every Game never has them; it has Player 2 only
  if a game (not the testbed, for developers) has two players.
- Where a level has something saved for what it no longer shows (from
  before this, or another game's), it's shown after all, so it can be
  changed or unset. A game started from the launcher doesn't use what it
  doesn't show: those values are left out as if unset (`src/base/main.cpp`).
- One player's settings have no number: "Controller Profile",
  "Controller", "Pedals", "Shifter", "Transmission Setup"; with two,
  "Player 1 Controller" and so on (`launcher_parts::controllerLabels`).
- The Controls window and the controller monitor follow the game: no
  Player 2, pedals, shifter or clutch meter for what the game doesn't
  have.
- Tested by gui.unit.labels' "controller labels", "controller settings
  shown" and "driving games".

## Add Binding: one way to bind

Game Controls had three ways to bind an action: Add Binding took a key or
the first gamepad's button; Capture Axis / Shifter, on every action, had
a player and device chosen and capture armed by hand; Choose Input listed
every raw token. Bindings were shown as tokens ("pad:GamepadFaceDown").

- Add Binding opens a popup that takes the next input used: a key (with
  Ctrl, Shift or Alt), a mouse button (left included: anywhere but on the
  popup's buttons) or the wheel, or the player's controller, and for a
  driving game their pedals and shifter. An analogue action offers the
  mouse's movement as buttons, since moving the mouse to the popup's
  Cancel would otherwise be taken. Escape or Cancel stops it.
- The controller listened to is the one Game Settings gives the player;
  with Automatic, any connected one the other player hasn't been given.
  Inputs are sampled when the popup opens, and one held then (the button
  that opened it) is ignored until let go and used again. More than one
  input at once is refused.
- What it saves is what every engine with bindings reads each frame
  (`System::readGamepad`, through the action resolver), whatever its
  joystick event mode: the standard layout's pad: and axis: where the
  controller has them, physical: and physicalaxis: for the rest (a
  wheel's extra buttons), a calibrated pedal as the axis it drives
  (axis:5+, axis:4+, clutch:N), and pedal and shifter tokens otherwise.
  The joystick event tokens (joyaxis:, joybutton:, hat:) aren't taken.
- An analogue action whose defaults take a whole axis (steering: axis:0)
  gets the whole axis; one that takes a direction (Pointer Left: axis:0-)
  gets the direction moved (`capture::wholeAxis`).
- A two-player game has one *Bindings For* choice of player above the
  actions, rather than one in each capture.
- Choose Input, every token in a list, is for developer mode only, for
  checking an engine's handling of each.
- Bindings are shown by name ("South Button (A / Cross)", "Left Stick
  Up", "Ctrl+Left Arrow", "Player 2 Right Trigger"; a driving game's
  axes as "Steering", "Brake (Left Trigger)"); developer mode shows the
  token on hover (`capture::bindingName`).
- Tested by gui.unit.binding_capture. Not yet tried with real
  controllers, pedals or shifters.

## The launcher's windows

Settings, Game Settings, More and the launcher's other windows opened at
one spot over the game list, at sizes from before most of their content,
and could be moved and resized: Game Controls held over five windows' worth
of scrolling, Settings and Game Settings three, and the small ones were
mostly empty. Nothing behind them needs using while one is open.

- Each opens centred and stays centred if Reluva's window is resized; it
  can't be moved, resized or collapsed (`Launcher::beginWindow`).
- The long ones (Settings, Game Settings, Game Controls, the controller
  monitor, Logs, Screenshots, System Information) take three quarters of
  the launcher's width, at most 980 (scaled), and 88% of its height
  (`layout::largeWindowWidth`, `largeWindowHeight`). The short ones (More,
  Collections, Library Columns, Library Folders, Controller Profiles) are
  their content's height, up to that.
- While one is open the launcher is dimmed and takes no input; a window
  opened from another (Game Controls from Game Settings) goes over it and
  dims it too. Only the newest takes clicks, keys and controller
  navigation. Escape closes it, once nothing in it is being edited or
  open. Questions and messages (Remove Game?, a maintenance result) still
  show over all of them.
- Settings and Game Settings are on tabs, each scrolling under the tab
  row. Settings has one tab for the selected engine's own options (when it
  has any), Display and Sound, Controllers, Gameplay, Library and
  Launcher; the first four start with Settings For, which says whose
  settings they are. Game Settings has Game (the game's and its engine's
  options, when there are any), Display and Sound, Controllers and
  Gameplay.
- A label sits beside its control, in a column 40% of the window across
  (at most 340, scaled), when the window is at least 520 wide (scaled) and
  the label fits; otherwise it sits above (`layout::labelsBeside`). Rows of
  buttons share a line while they fit.
- Game Controls is a table, one row an action: its name, its bindings
  (each with a button that removes it) and Add Binding, Clear and Default.
  A game with actions in more than one context (Generations' away team and
  starship) has a heading for each, which folds. Save and Cancel stay
  below the list, and a binding message above it, wherever it's scrolled.
- More puts Game Files and Diagnostics beside Shortcuts and Backup and
  Restore (with Reset Settings), the two columns sharing rows so their
  buttons line up; Library Columns lists its columns two to a row. Each
  falls back to one column when it's too narrow.
- The controller monitor pairs its meters (a stick's X beside its Y, the
  brake beside the accelerator) and, when the window is wide enough for
  two panes of about 400 (scaled), shows Live Action Preview beside them
  rather than under them, so moving a control shows both at once. It is
  not a tab: the preview reads the samples the meters take in the same
  frame.
- Collections is for creating, renaming and deleting collections; games
  go in and out of them from the library's right-click menu, as before.
- Tested by gui.unit.library_maintenance's "responsive library geometry"
  for the sizes; the rest was checked on screen.

## Deferred items

Known, and left for later by the maintainer's decision (December 2026):

- NFS II SE's `config.dat` is read for its keys, not written: the rest
  of the file isn't recorded, and the game writes it only as it exits.
  Its controls stay Limited.
- NFS III's Controls menu hasn't been checked for Ctrl, Alt, Enter,
  Backspace, Period, Minus, Slash and the keys beside the keypad.
- Discord activity needs a registered application id
  (`RELUVA_DISCORD_APP_ID`).
- macOS hasn't been built or run; it waits for hardware.
- Retail discs and real controllers and wheels are to be tested by the
  maintainer when there is time.

## Practical certification execution register

Use the latest combined-branch baseline recorded below for initial runs. Do not use irreplaceable
installations or saves for destructive tests. Record the exact revision,
OS, game edition, device model, settings, expected and observed result,
and relevant logs. Use Pass, Fail, Blocked, Not applicable or Not run;
only a recorded observation may change Not run to Pass or Fail.

| ID | Test group | Initial status |
|---|---|---|
| C01 | Testbed pause, clocks, audio and frame pacing | Not run |
| C02 | Six supported engines: native save and resume | Not run |
| C03 | Local pause and FPS endpoints by engine | Not run |
| C04 | Network and replay exclusions | Not run |
| C05 | Keyboard, mouse, focus and held-input release | Not run |
| C06 | Controller assignment, reconnect and identical devices | Not run |
| C07 | Wheel calibration, pedals, shifter and force feedback | Not run |
| C08 | Disposable installation and backup recovery | Not run |
| C09 | Library views, keyboard navigation and DPI | Not run |
| C10 | Desktop shortcuts and portable migration | Not run |
| C11 | Live update service and Discord IPC | Not run |
| C12 | macOS build and native runtime | Blocked (runner deferred) |

### First execution batch

Start with Testbed on Windows and Linux: native pacing, 15, 60 and 360 FPS
requests with VSync off and on; pause and resume repeatedly; hold input
across focus changes; quit while paused. Record achieved presentation rate
separately from simulation time and audio continuity. Hardware and display
limits may prevent reaching a requested cap without constituting a defect.
Then exercise all three library views with keyboard and controller, a narrow
window and high DPI, and use disposable copies for storage tests. Run retail
resume and timing checks only after these shared checks are recorded.

Keep the baseline unchanged for comparisons. Group reproducible fixes by
subsystem and rerun affected tests before publishing a correction batch.
No live retail, physical-device or native desktop results are recorded yet.

Automated certification supplement: the shared pacing test sweeps every
integer cap from 15 through 360 with alternating short and overdue frames,
checking reset and submission boundaries. Save replacement tests exercise
existing and dangling symbolic links when the platform permits creating
links. These checks supplement C01 and C08; they do not certify live display
pacing or native filesystem behavior on untested platforms.

Input certification supplement: existing SDL virtual-device tests cover
assignment conflicts, disconnects, event modes, focus loss and rumble
recovery. Additional deterministic checks repeat neutral rearming with
held axes, buttons, clutch and nonfinite samples, and verify nonfinite
force components are zeroed for both wheel and pad profiles. These tests
supplement C05 through C07 without replacing physical-device acceptance.

Launcher certification supplement: deterministic geometry sweeps exercise
five scales and viewport dimensions from 64 through 4096 logical pixels.
Portable path recording tests cover internal and external installations,
clearing stale relative paths and directory aliases escaping the root when
symlinks are permitted. Resume cache tests cover target, engine, game and
installation identity changes as well as save paths and settings. These
checks supplement C02, C09 and C10 without changing executable behavior.

Further automated certification: FPS capability range checks sweep invalid,
unsupported and clamped requests for shared 30–60 and 60–120 ranges.
Discord framing tests exercise all supported opcodes at payload boundaries,
and release parsing rejects additional non-string tag values. C03 and C11
remain subject to engine and live-service acceptance. C12 remains blocked
by runner availability: the existing macOS CI job is explicitly disabled
because repository jobs were cancelled before a runner started. No CI
configuration change or macOS certification is implied by this review.

Replay certification supplement: the AGE fixture checks every incomplete
prefix of a valid replay, retaining the previously decoded replay on failure.
Additional nonfinite conditions and transmission controls are rejected.
Existing loopback network tests cover session joins, host departure,
sealed sessions and meeting-server routing. This extends C04 replay
coverage, not live multiplayer or engine pause certification.

### Testbed diagnostic reports

Use F2 to reset the measurement window, then F1 to print a snapshot to
stderr (also captured in the normal application log). Exiting prints a
final report. The report compares steady wall time and engine time, counts
completed screen updates, reports average FPS and minimum/maximum update
intervals, and counts audio callback frames. Audio rate zero indicates
startup failure. Frame intervals include pauses and are not GPU scanout
measurements. Focus transitions, key repeats, held input counts and
controller removal events are counted; held input tracking clears on
focus transitions. Both player controller samples include connection
identity, readiness, normalized axes, clutch and auxiliary presence.
No forces are applied by the diagnostic. Reset before each test case.
macOS acceptance is deferred at the user's request until a runner returns.

Reports also include interval counts below 8 ms, from 8 to below 25 ms,
from 25 to below 100 ms, and at least 100 ms. The largest difference
between wall and engine intervals is a pause investigation aid, not an
exact pause duration. Key and mouse down/up totals are separate from
held-state tracking. Connected auxiliary devices report their connection
identity, readiness, raw buttons and bounded physical axis samples.

Testbed also samples both primary controllers at most ten times per
second, logging observed connection and readiness changes. Axis ranges
cover finite ready samples for the current connection, with index six
representing clutch. Short transitions between samples may be missed.
The pause handshake records requests and completed handshake intervals
in wall milliseconds, engine milliseconds and audio callback frames.
These boundaries include backend suspension and resumption overhead;
quit while paused may leave an incomplete interval, marked pending.

The same bounded history calculation now covers primary, pedal and shifter
roles (0, 1 and 2 respectively) for both players. Histories reset on
connection identity or axis-count changes; nonfinite and oversized samples
are excluded. Regression tests cover identity changes, suppressed samples,
range accumulation, resets and frame interval boundaries.

Pause accounting is shared with regression tests for duplicate boundaries,
completed intervals, backwards samples and resets. Reports have versioned
begin/end markers for extraction from the application log. These markers also delimit the F3 exported file described below. The backend calls the handshake before suspending
its clock/audio and after resuming them, so small advances are expected.

F3 writes the same versioned text report to `testbed-diagnostics.txt` in
Testbed's assigned save directory, using staged replacement. An existing
report is replaced; no file is written if the save directory is unknown.
The log records export success or failure. Report lines use real newline
separators. Testbed restores its callback, audio, cursor and controller
settings on destruction as well as normal exit.

Diagnostic reporting consumes the normalized event sample rather than
polling controllers again, avoiding diagnostic-induced rearming or filter
updates. Export regression tests verify complete report publication,
replacement, exact bytes and rejection of missing directories or incomplete
reports (an assigned directory may be created by staged replacement).

Certification note: normalized controller snapshots describe input available
to gameplay, not physical USB presence. Focus suspension can appear as a
connection transition. For C01, reset with F2, measure a baseline, pause
for a known wall duration, resume and export with F3. Repeat at each cap
and VSync setting; retain the report with the exact revision and settings.
For C06/C07, record the assigned devices, neutral rearming and deliberate
axis sweeps, and compare the exported ranges with observed gameplay.

AWE refreshes its puzzle and movie restrictions on exit from scene
activation, event handling and updates, including early returns. For C03,
enter and leave a puzzle and a movie, then immediately request pause or
change focus; verify that the current scene policy applies rather than
that of the previous frame. Movie playback excludes the FPS override;
puzzle playback excludes both pause and the FPS override.

BOTF conservatively excludes its multiplayer setup screen from launcher
pause and FPS overrides, even though network gameplay is not implemented.
C03/C04: enter multiplayer setup, request pause and change focus, cancel
back to the main menu, and verify local pause and pacing are restored.
Repeat with controller navigation and quit from multiplayer setup.

Sith checks both the explicit offline setting and the guest network-open
state before suspending; NetImmerse releases pointer input before its
cooperative suspension request. C01/C05: verify guest progress, held input
release, audio and recovery after both accepted and refused suspension.
These source observations do not certify guest execution or retail assets.

Clue refreshes both pause and FPS restrictions after event handling and
network updates, not just screen changes. C04: browse for games, host,
join, cancel browsing, disconnect and return to local play. Verify that
an active network session cannot be suspended or capped, including when
browsing starts without a subsequent screen transition. Verify local
pause and pacing return after the session is destroyed.

Generations and Harbinger translate both focus transitions through their
platform adapters. C05 must still verify that held controls are released
in the actual game, rather than treating event translation as proof.

Diagnostic reports now distinguish suppressed controller samples (not ready)
from rejected samples (nonfinite or oversized). These counters span the
measurement window, while axis ranges remain connection-specific. Backwards
engine clocks are counted and elapsed values clamp to zero instead of wrapping.
Pause intervals with backwards counters or nonfinite wall samples are flagged;
valid individual counter deltas remain available for investigation. Regression
tests cover these cases. No live certification status changes.

Frame interval aggregation is now shared with deterministic tests for bucket
boundaries, zero intervals, invalid samples, reset and sustained 50 FPS.
Reports count rejected intervals separately; FPS uses accepted intervals only.
Storage regression coverage now exhausts all 100 staging reservations and
checks that the original bytes and reservations survive, and verifies an empty
replacement. These are automated supplements to C01 and C08, not live results.

Testbed held-input histories now report duplicate downs, unmatched ups and
controls cleared at focus boundaries. Reset preserves currently held controls
but clears measurement counters. Repeated keys and synthetic releases can
legitimately contribute to these observations; they are not automatic failures.
Audio reports include completed positive-length callbacks, tone frames and
current tone state. Audio counters are independent atomic observations, not a
transactional snapshot or proof of audible output. Controller regression tests
also exercise axis-count changes, readiness loss and direct identity replacement.

Diagnostic export validates a single version-one envelope with complete
prefixed lines, no embedded report boundaries or control characters, and a
nonempty body. Invalid exports leave the previous report intact; a directory
at the destination is rejected. This is structural validation, not a semantic
certification of the measurements. Pause history regression coverage now
includes 100 repeated idempotent suspend/resume cycles with frozen game and
audio counters. Live C01/C08 acceptance remains outstanding.

Restore now reserves an exclusive workspace before copying backup saves. The
workspace remains reserved through activation and settings rollback, so a
rollback does not reuse an unreserved timestamp path. Recovery failures retain
available copies and identify their locations. Regression tests cover settings
write failure with and without existing saves, workspace cleanup, import
rollback and profile copy overlap/existing-destination rejection. This does not
certify power-loss recovery or concurrent external filesystem modification.

Desktop integration supplements cover malformed and future update timestamps,
UTF-8-safe result truncation, Discord disconnect after acknowledgement, clear
rejection/write failure and cancellation before activity acknowledgement.
Idle IPC polling now yields briefly in all three exchange phases. These mock
transport tests do not certify a registered Discord application or live HTTPS.

### Consolidated Stage 4 verification checkpoint

CI run [2894](https://github.com/Eldricos/Reluva3D/actions/runs/47727288333)
for revision `1602032a388e02a94ce66cb6d6deb312dc8b2a40` completed with
18 successful jobs, one failed job and two skipped jobs. Windows and Linux
build/test jobs and all 13 standalone engine jobs passed. The style job
reported formatting differences in `src/engines/testbed/diagnostics.h`,
`src/engines/testbed/testbed.cpp` and `tests/gui/library_maintenance.cpp`;
its tidy, member, comment and license checks reported no findings. The
macOS and commit-policy jobs were skipped. This checkpoint is not a green
CI baseline: formatting must be corrected and CI rerun before sign-off.

For final acceptance, retain the revision, platform, engine/game, settings,
fixture or device identity, expected outcome, observed outcome and evidence
for each C01–C12 case. Record blocked cases separately from failures and
passes. In particular, automated mock IPC, synthetic input, save fixtures
and diagnostic histories cannot replace live service, physical controller,
native save or gameplay checks. Keep macOS deferred until a runner returns.
Do not enable uncertified engine capabilities merely to close the register.

Formatting recovery uses the existing isolated-branch temporary workflow,
which runs the repository formatter, verifies the result and checks the diff
before publishing a style-only commit. The ordinary CI gate remains unchanged.

The temporary formatting workflow completed successfully in run
[14](https://github.com/Eldricos/Reluva3D/actions/runs/47741114943), publishing
`b3178d2a478721dabf8558663a6bc288a55dc4cc`. Its formatter verification and
whitespace checks passed. The temporary workflow is removed after use;
ordinary CI must verify the cleanup revision before code-level sign-off.
The formatting bot commit itself did not trigger ordinary CI.

CI run [2911](https://github.com/Eldricos/Reluva3D/actions/runs/47744504927)
passed all 19 executed jobs on `1d4a7be`; macOS and commit policy were skipped.
The combined launcher branch retains the independent BOTF and Clue policy
fixes and engine acceptance notes. Combined-revision CI remains required.

### Combined launcher baseline and execution handoff

The two launcher development branches were merged in `6d81a72`. CI run
[2918](https://github.com/Eldricos/Reluva3D/actions/runs/47748718773) passed
all build and functional jobs but exposed two constant naming findings and
five grouped member declarations. The style-only correction `b96bc78` passed
[CI run 2926](https://github.com/Eldricos/Reluva3D/actions/runs/47755465605):
19 successful jobs, zero failures, two skips (macOS and commit policy).
This supersedes the isolated formatting branch as the automated baseline.
Continue on `launcher/library-details`; do not integrate into `main`.

The code-level gate is satisfied at this revision. Practical acceptance is
not inferred from CI. Use the following execution batches, retaining a
separate result for every applicable platform, engine and device:

| Batch | Cases | Required evidence |
|---|---|---|
| Shared runtime | C01, C05 | F3 reports before/after pause, focus and quit; observed audio and input recovery |
| Physical devices | C06, C07 | Device identities, assignments, calibration ranges, reconnect and force recovery observations |
| Native engines | C02, C03, C04 | Save identity, resume outcome, pause and pacing observations, network/replay exclusion checks |
| Launcher and storage | C08, C09, C10 | Disposable save comparisons, recovery paths, layout screenshots and shortcut/portable launch outcomes |
| External services | C11 | Sanitized update results and Discord activity/clear observations |
| Deferred platform | C12 | Runner availability, native build and runtime evidence |

Record each case with revision, OS, engine/game edition, device or fixture,
settings, steps, expected outcome, observed outcome, status and evidence.
A blocked case must name the missing prerequisite; a failure must include
reproduction steps. Never attach credentials or private save contents.
Retain the green baseline until a reproducible defect warrants a correction.

Diagnostic arithmetic now rejects overflowing pause deltas and totals while
retaining independent valid measurements. Frame rate reporting returns zero
when a positive interval produces a nonrepresentable rate. Regression cases
exercise finite extremes and counter wrap prevention; ordinary runtime
certification remains outstanding.

Storage acceptance supplements reject incomplete game identities before backup
or restore, avoid creating a saves root for settings-only restores, and reset
both import result counters when settings publication fails. Regression cases
cover settings-only restores with and without existing saves, contradictory
completion records and incomplete identities. These do not certify external
filesystem races or power-loss recovery.

Desktop protocol regression cases reject malformed numeric tokens in release
and Discord envelopes and retain valid signed exponent handling. Portable
path recording excludes the profile root itself and empty paths, matching
the resolver's restrictions. Live desktop acceptance is still required.

Shared action resolution now treats nonfinite axis and clutch samples as
neutral, rejects nonfinite action claims before exclusive arbitration, and
ignores transient mouse or wheel additions that would make an accumulator
nonfinite. Regression coverage exercises both player slots, auxiliary pedals,
clutch, digital and analogue claims, valid recovery and null controller state.
Physical device certification remains outstanding.

Settings-only restores now avoid inspecting the current save entry when no
save payload is present. Backup and export record initialization errors
are propagated, and imports with no new targets avoid rewriting the active
configuration. Regression cases cover a save root occupied by a regular
file and duplicate-only imports with an unwritable configuration path.

Launcher geometry helpers now choose conservative finite dimensions and a
single-pane layout for nonfinite viewport or scale inputs. Invalid colour
channels are treated as zero for contrast calculations. Regression tests
cover NaN, positive and negative infinity, and invalid action row sizes.
The preceding storage batch passed Windows and Linux tests; CI #2949
reported only a formatting failure. Live visual and DPI checks remain open.
