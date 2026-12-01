# Gameplay integration

Shared services belong in the frontend and System backend. Engines must not include SDL
headers or independently implement frontend preferences. Game settings inherit global,
engine and target values through GameTarget::settings.

## Capability contract and implementation status

The declarations in src/engines/engine.h are opt-in contracts, not claims that existing
games implement them. At present no game has been certified for these new capabilities.

| Feature | Shared implementation | Required game integration | Status |
|---|---|---|---|
| Screenshots and gallery | Capture presented 2D/3D frames, PNG files under target data | Check rendering paths; respect hidden paused frames | Capture and list/preview gallery connected; tests pending |
| Continue Game | Select latest valid native save and pass resumeSave | Enumerate and validate saves; load during startup | Frontend connected; native engine implementations pending |
| Manual pause | Backend pause, input release, clock/audio suspension | Test timers and input; forbid pause during live network play | Backend and capability gating connected; tests pending |
| Controller profiles | Store reusable device calibration and bindings | Implement action handling, axis semantics and contexts | Pending |
| Keyboard remapping | Capture keys, conflicts, reset and storage | Register action IDs and consume bindings | Contract added; frontend and engines pending |
| Mouse confinement | Backend focused window grab | Release in menus where appropriate | Backend and settings connected; tests pending |
| Fullscreen | Backend desktop/exclusive modes | Check engine video-mode requests | Backend added; UI and testing pending |
| Game window geometry | Per-target frontend persistence | Respect explicit geometry when engine requests a mode | Frontend geometry persistence connected; engine mode changes need verification |
| FPS limiter | Shared frame pacing | Verify simulation timing and declare safe cap | Backend added; capability gating and tests pending |
| Audio output | Enumerate SDL devices and fall back to default | Verify channel format, mixing and hotplug | Backend added; UI and testing pending |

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
should be adapted rather than duplicated. The binding serialization format and
profile editor are not yet implemented.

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
