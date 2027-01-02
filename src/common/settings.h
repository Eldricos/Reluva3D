// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"

namespace reluva {
class Config;
} // namespace reluva

#include <array>
#include <vector>
#include <utility>
#include <map>
#include <string>

namespace reluva::settings {

/** Shared calibration of normalized controller state; defaults preserve existing input. */
struct ControllerProfile {
    float deadZone = 0;
    float sensitivity = 1;
    float triggerDeadZone = 0;
    float analogueSmoothing = 0; ///< Maximum normalized jitter band; zero disables filtering.
    float vibration = 1;
    bool invertLeftY = false;
    bool invertRightY = false;
    float wheelDeadZone = 0;
    float wheelSensitivity = 1;
    float pedalDeadZone = 0;
    float wheelForce = 1;
    bool invertSteering = false;
    int steeringAxis = 0; ///< Physical wheel axis; legacy profiles use axis zero.
    int acceleratorAxis = -1;
    int brakeAxis = -1;
    int clutchAxis = -1;
    float steeringLeft = -1;
    float steeringCentre = 0;
    float steeringRight = 1;
    float steeringCurve = 1;
    float pedalCurve = 1;
    float stickCurve = 1;
    bool combinedPedals = false;
    int wheelRotationDegrees = 0; ///< Zero uses the driver's configured physical range.
    float wheelAutoCentre = 1;    ///< Maximum hardware centring strength.
    float wheelConstantGain = 1;
    float wheelSpringGain = 1;
    float wheelDamperGain = 1;
    float wheelVibrationGain = 1;
    bool invertForceFeedback = false; ///< Additional force-direction reversal, independent of steering input.
    float acceleratorRest = 1;
    float acceleratorFull = -1;
    float brakeRest = 1;
    float brakeFull = -1;
    float clutchRest = 1;
    float clutchFull = -1;
    bool acceleratorCalibrated = false;
    bool brakeCalibrated = false;
    bool clutchCalibrated = false;
};
/** Detect a replaced primary or auxiliary device in normalized event history. */
bool controllerSourceChanged(const GamepadState &previous, const GamepadState &current);

/** Time-based smoothing of small changes only; endpoints and large changes bypass it. */
class AnalogueFilter {
public:
    /** Forgets the axes' values, so that the next are taken as they are. */
    void reset();
    /**
     * Smooths `state`'s axes in place.
     * @param band the largest change smoothed.
     * @param now in milliseconds.
     * @param active false resets it, leaving `state` alone.
     */
    void update(GamepadState &state, float band, uint64_t now, bool active);

private:
    std::array<float, 6> _values{};
    uint64_t _time = 0;
    uint64_t _primary = 0;
    uint64_t _pedals = 0;
    bool _primaryReady = false;
    bool _pedalsReady = false;
    bool _valid = false;
};

/** Calibration of an independent pedal device; disabled axes leave primary controls alone. */
struct PedalProfile {
    int axis[3] = {-1, -1, -1}; ///< Accelerator, brake, clutch.
    float rest[3] = {};
    float full[3] = {};
};
/** Parse the device-specific calibration, rejecting invalid or conflicting axes. */
PedalProfile pedalProfile(const std::map<std::string, std::string> &values);
/** Override calibrated primary pedal values, neutralizing unavailable assigned axes. */
void calibrateAuxiliaryPedals(GamepadState &state, const PedalProfile &pedals, const ControllerProfile &response);
/** Read a named profile's settings, with bounded values and neutral defaults. */
ControllerProfile controllerProfile(const std::map<std::string, std::string> &values);
/** Transform normalized gamepad state; wheel calibration is separately configurable. */
void calibrateController(GamepadState &state, const ControllerProfile &profile);
/** Suppress primary input until calibrated controls are neutral; retain device metadata. */
void armReconnectedController(GamepadState &state, bool &armed);
/** Non-mutating checks shared by runtime arming and launcher diagnostics. */
bool controllerNeutralForArming(const GamepadState &state);
bool auxiliaryNeutralForArming(const AuxiliaryInputState &state, const PedalProfile *profile);
/** Require released buttons and calibrated pedal rest before publishing auxiliary input. */
void armReconnectedAuxiliary(AuxiliaryInputState &state, const PedalProfile *profile, bool &armed);
/** Per-channel retry cooldown; stopping is never delayed. */
class ForceRetry {
public:
    /** Whether to send a force now (`now` in milliseconds); stopping one (not `active`) always is. */
    bool ready(uint64_t now, bool active) const;
    /** Tells it how sending went; each failure doubles the wait, from 100 ms to 1600. */
    void result(uint64_t now, bool success);
    /** Forgets the failures. */
    void reset();
    /** Failures since the last success, counted to 5. */
    unsigned consecutiveFailures() const { return _failures; }
    /** Milliseconds until it's ready. */
    uint64_t remaining(uint64_t now) const { return now < _retryAt ? _retryAt - now : 0; }

private:
    uint64_t _retryAt = 0;
    unsigned _failures = 0;
};

/** Scale pad rumble or wheel forces by the selected profile. */
GamepadForce calibrateForce(GamepadForce force, const ControllerProfile &profile, bool wheel);
/** Translate only undelivered constant/periodic channels to low/high pad motors. */
std::pair<float, float> fallbackRumble(const GamepadForce &force, bool constantDelivered, bool periodicDelivered);
/** Direct gear request from a set of mutually exclusive selectors. */
struct GearSelection {
    int gear = 0;       ///< -1 reverse, 0 neutral, 1..8 forward.
    bool valid = false; ///< False for conflicting or unsupported selections.
};
/** Bit zero is reverse; bits 1..8 are forward gears. No buttons means neutral. */
GearSelection decodeGearSelection(uint32_t selected, int forwardGears);
constexpr const char *kControllerProfile = "controller_profile";
constexpr const char *kSecondControllerProfile = "controller_profile_2";
constexpr const char *kControllerDevice = "controller_device";
constexpr const char *kSecondControllerDevice = "controller_device_2";
constexpr const char *kPedalDevice[2] = {"pedal_device", "pedal_device_2"};
constexpr const char *kShifterDevice[2] = {"shifter_device", "shifter_device_2"};
constexpr const char *kTransmissionMode[2] = {"transmission_mode", "transmission_mode_2"};
constexpr const char *kClutchRequired[2] = {"clutch_required", "clutch_required_2"};
constexpr const char *kClutchThreshold[2] = {"clutch_threshold", "clutch_threshold_2"};
/** Eight consecutive calibration samples; reject excessive travel or invalid input. */
class StablePosition {
public:
    /** Forgets the samples. */
    void reset();
    /** Adds a sample; an invalid one starts again. */
    void sample(float x, float y);
    /** The samples' mean; false until there are eight, none further apart than `tolerance`. */
    bool average(float tolerance, float &x, float &y) const;

private:
    std::array<std::array<float, 2>, 8> _samples{};
    unsigned _count = 0;
    unsigned _next = 0;
};

/** Stable calibration window for a complete raw axis layout. */
class StableAxes {
public:
    /** Forgets the samples. */
    void reset();
    /** Adds a sample of every axis; an invalid one, or another number of axes, starts again. */
    void sample(const std::vector<float> &axes);
    /** Each axis's mean; false until all are stable, as StablePosition has it. */
    bool average(float tolerance, std::vector<float> &axes) const;

private:
    std::vector<StablePosition> _axes;
};

enum class TransmissionMode { kNative, kSequential, kHPattern };
/** A player's choice of transmission, and their shifter's calibration. */
struct TransmissionProfile {
    TransmissionMode mode = TransmissionMode::kNative;
    bool clutchRequired = false;
    float clutchThreshold = .75f;
    int gearButton[9] = {-1, -1, -1, -1, -1, -1, -1, -1, -1}; ///< Reverse then gears 1..8.
    bool axisMode = false;
    int positionAxis[2] = {-1, -1}; ///< First required, second optional.
    float position[10][2] = {};     ///< Reverse, 1..8, neutral.
    bool positionSet[10] = {};
    float tolerance = .15f;
    bool valid = true; ///< False for conflicting or malformed assignments.
};
TransmissionProfile transmissionProfile(const std::map<std::string, std::string> &values, int player);
std::string gearButtonKey(int player, int selector);
std::string shifterPositionKey(int player, int selector);
std::string shifterAxisKey(int player, int axis);
std::string shifterAxisModeKey(int player);
std::string shifterToleranceKey(int player);
/** Whether a setting is for pedals, a shifter or the transmission. */
bool drivingSetting(const std::string &key);
/** Whether a controller setting is the second player's. */
bool secondPlayerSetting(const std::string &key);
/** Identity of the assigned hardware and selected axes, saved with each captured position. */
std::string shifterCalibrationKey(int player, int selector);
std::string shifterCalibrationIdentity(const std::map<std::string, std::string> &values, int player);
/** Capture a single button only after a fully released sample; disconnect or ambiguity disarms. */
int captureGearButton(bool connected, uint32_t buttons, bool &armed);
/** Decode held selectors from the player's independent shifter; disconnected is invalid. */
GearSelection selectedGear(const TransmissionProfile &profile, const AuxiliaryInputState &shifter, int forwardGears);
/** NFS opt-in virtual button layout: reverse bit 0, gears 1–8, clutch bit 11. */
uint32_t transmissionButtons(const TransmissionProfile &profile, GearSelection selection, float clutch);
/** Whether a virtual guest button action is owned by the H-pattern profile. */
bool transmissionReservesButton(const TransmissionProfile &profile, const std::string &action);
/** Runtime selector history. Disconnection or replacement requires a new neutral sample. */
class GearSelector {
public:
    /** Forgets the shifter, until it's in neutral again. */
    void reset();
    /** The gear the shifter asks for; invalid until it has been in neutral. */
    GearSelection update(const TransmissionProfile &profile, const AuxiliaryInputState &shifter, int forwardGears);

private:
    uint64_t _instance = 0;
    bool _armed = false;
    GearSelection _last;
};

// The settings every engine has, as kept in reluva.ini: for every game
// ([reluva]), for an engine's games ([engine:<id>]) or for one game (its own
// section); a game gets them merged (Config::settingsFor). A setting not set
// anywhere is Reluva's default, which is how Reluva has always played.
// Each constant is a key; the comment beside it, its values.

// Display (applied by the frontend, System::setDisplayOptions):
constexpr const char *kFullscreen = "fullscreen";          // "1": start in full screen (default "0")
constexpr const char *kWindowScale = "window_scale";       // "" (default): leave the window as it is;
                                                           // "auto": 2x where it fits, else 1x; "1".."8"
constexpr const char *kFit = "fit";                        // "letterbox" (default), "stretch", "fill"
constexpr const char *kIntegerScaling = "integer_scaling"; // "1": whole multiples only, with borders;
                                                           // "vertical": whole multiples down only
constexpr const char *kAspect = "aspect";                  // "square" (default), "auto", "4:3"
constexpr const char *kOverscan = "overscan";              // "0" (default) to "10": percent cut off each edge
constexpr const char *kZoom = "zoom";                      // "100" (default) to "400": percent
constexpr const char *kShaderScaling = "shader_scaling";   // "1": Pixels in the GPU post stage
constexpr const char *kPaletteOnGpu = "palette_on_gpu";    // "1": 8-bit frames' colours looked up by the GPU
constexpr const char *kBlackFrames = "black_frames";       // "1": black refreshes between pictures, 120 Hz and up
constexpr const char *kScanlines = "scanlines";   // "0" (default) to "100": percent (the post stage's, else blended)
constexpr const char *kBrightness = "brightness"; // "100" (default), "50" to "200": percent
constexpr const char *kContrast = "contrast";     // "100" (default), "50" to "200": percent
// "off" (default); "protanopia", "deuteranopia", "tritanopia": corrected for
// one; "show-" and one: as it sees (colourVisionFromSetting)
constexpr const char *kColourVision = "colour_vision";
constexpr const char *kPixels = "pixels";     // "sharp" (default), "nearest", "smooth", "prescaled"
constexpr const char *kMask = "mask";         // "0" (default) to "100": percent
constexpr const char *kVignette = "vignette"; // "0" (default) to "100": percent
// A CRT preset (crt.h): "pc", "tv", "arcade" or "lcd"; the keys below and
// the ones above it name win over it.
constexpr const char *kCrtPreset = "crt_preset";
constexpr const char *kMaskType = "mask_type";      // "grille" (default), "slot", "shadow"
constexpr const char *kConvergence = "convergence"; // "0" (default) to "100": percent of a pixel
constexpr const char *kDoubleScan = "double_scan";  // "0" (default), "1", "auto": 240 lines or fewer
constexpr const char *kCurvature = "curvature";     // "0" (default) to "100": percent
constexpr const char *kCorners = "corners";         // "0" (default) to "100": percent
constexpr const char *kBloom = "bloom";             // "0" (default) to "100": percent
constexpr const char *kHalation = "halation";       // "0" (default) to "100": percent
constexpr const char *kComposite = "composite";     // "0" (default) to "100": percent
constexpr const char *kPersistence = "persistence"; // "0" (default) to "100": percent
constexpr const char *kInterlace = "interlace";     // "0" (default), "1"
// "off" (default); "voodoo": frames given 5:6:5 with a Voodoo's dither and video filter, unless they have their own
constexpr const char *kRendererLook = "renderer_look";
constexpr const char *kScreenshotSource =
    "screenshot_source"; // "shown" (default): the window; "game": the game's picture
// Recordings of the game's picture and sound (video/recorder.h): "mjpeg"
// (default) or "uncompressed"; frames a second, "30" (default), "25",
// "50" or "60"; and the shortcut that starts and stops one, none by default.
constexpr const char *kRecordingFormat = "recording_format";
constexpr const char *kRecordingFps = "recording_fps";
constexpr const char *kShortcutRecord = "shortcut_record";
// The key pixels replaced ("1": smooth), which moveOldKeys moves.
constexpr const char *kOldSmooth = "smooth";
constexpr const char *kVsync =
    "vsync"; // "0": don't wait for the display; "adaptive": not for late frames (default "1")
constexpr const char *kPauseOnFocusLoss = "pause_on_focus_loss"; // "0": no (default "1")
constexpr const char *kTitleLanguage = "title_language";
constexpr const char *kTitleVersion = "title_version";
constexpr const char *kTitleFps = "title_fps";
constexpr const char *kFullscreenMode = "fullscreen_mode";
// Frames a second, a decimal of up to 3 places ("70.086"), or "display"
// for the display's refresh; "0" or unset: the engine's own pace.
constexpr const char *kFpsLimit = "fps_limit";
constexpr const char *kConfineMouse = "confine_mouse";
constexpr const char *kManualPause = "manual_pause";
// "100" (default), "25" to "400": percent of real time, where the engine
// offers it (GameplayCapabilities::gameSpeed)
constexpr const char *kGameSpeed = "game_speed";
constexpr const char *kAudioDevice = "audio_device";
constexpr const char *kScreenshotKey = "screenshot_key"; // a shortcut (shortcuts.h): "F12" (default), "off"...
// In-game shortcuts to change a display setting until the game ends, as
// "Ctrl+F9": none by default.
constexpr const char *kShortcutPixels = "shortcut_pixels";
constexpr const char *kShortcutAspect = "shortcut_aspect";
// Game Speed's next step down and up (shortcuts::kSpeedSteps); none by default
constexpr const char *kShortcutSlower = "shortcut_slower";
constexpr const char *kShortcutFaster = "shortcut_faster";
constexpr const char *kRememberGameWindow = "remember_game_window";
// The display modes a hosted game is offered, for the engines whose games
// choose from them (x86::MediaLibraries::Machine::displayModes):
constexpr const char *kDisplayModes = "display_modes"; // "game" (default): those of its time;
                                                       // "more": later monitors' too, to the desktop's
// The machine a hosted game is told it runs on, for the engines that host
// it on Reluva's Windows (engines/hosted_machine.h): the processor
// (x86::CpuProfile), its clock, the release of Windows
// (x86::WindowsVersion) and the memory (x86::MemoryProfile). A value not
// listed here is the default's.
constexpr const char *kCpu = "cpu";        // "legacy" (default): no profile, CPUID's default; a profile's id
constexpr const char *kCpuMhz = "cpu_mhz"; // "" or "0" (default): the profile's own clock, or 1000 without
                                           // one; else whole MHz, 1..4000
constexpr const char *kWindowsVersion = "windows_version"; // "legacy" (default): no version, so Windows XP's
                                                           // numbers and no loader's; a version's id
// "legacy" (default): DirectX's generic card; a card's id (x86::graphicsCards)
constexpr const char *kGraphicsCard = "graphics_card";
// "" (default) or "off": as Reluva shows frames; "on": a 16-bit frame through the card's video filter
constexpr const char *kCardVideoFilter = "card_video_filter";
// "none" (default); "voodoo1" or "voodoo2": that board as DirectDraw's second device (DirectX::offerVoodoo)
constexpr const char *kVoodooDevice = "voodoo_device";
// "generic" (default): DirectSound's generic card; a card's id (x86::soundCards)
constexpr const char *kSoundCard = "sound_card";
// "speakers" (default); "headphones": DirectSound 3D's and A3D's sounds placed for headphones (audio::Binaural)
constexpr const char *kSound3d = "sound_3d";
constexpr const char *kMemory = "memory"; // "legacy" (default): no profile, 256 MB reported; a profile's id
// Sound (audio::GameAudio applies them to the game's Mixer):
constexpr const char *kMasterVolume = "master_volume"; // percent, 0..200 (default 100)
// Percent, 0..200 (default 100), of each type, times the game's own
constexpr const char *kMusicVolume = "music_volume";
constexpr const char *kSpeechVolume = "speech_volume";
constexpr const char *kEffectsVolume = "effects_volume";
// "off" (default), "prologic", "passive", "headphones" (audio::surroundFromSetting)
constexpr const char *kSurround = "surround";
// "off" (default); an old card's output stage on the mix: "sb20", "sbpro", "sb16" (audio::vintageFromSetting)
constexpr const char *kSoundCharacter = "sound_character";
// "default": each sound as it plays between samples; "nearest", "linear",
// "cubic" (audio::resamplingFromSetting)
constexpr const char *kResampling = "resampling";
// The DOS machine, for every game of the dos engine (engines/dos/machine_settings.h):
constexpr const char *kDosCpuSpeed = "dos_cpu_speed";       // "max" (default): as fast as the host runs it;
                                                            // "pentium", "486", "386": held to one's pace
constexpr const char *kDosSoundCard = "dos_sound_card";     // "sb16" (default), with its MPU-401; "sbpro2",
                                                            // "sbpro", "sb20"; "none"
constexpr const char *kDosMemory = "dos_memory";            // MiB: "32" (default), "8", "16", "64"
constexpr const char *kDosJoystick = "dos_joystick";        // "none" (default); "two-button": the controller's
                                                            // left stick; "four-button": both, as two joysticks
constexpr const char *kDosKeepMachine = "dos_keep_machine"; // "1": the machine kept on quitting, for
                                                            // Continue Game; "0" (default)
// What a game's MIDI plays on (audio/midi_choice.h), for the engines whose
// games have MIDI (GameplayCapabilities::midiSynth): "general", "opl3",
// "file", "windows" or "port"; unset, the engine's own choice, or "file"
// where kMidiInstruments is set.
constexpr const char *kMidiSynth = "midi_synth";
// The output of the player's computer kMidiSynth's "port" sends to, by the
// name its system gives it; unset, the first there is.
constexpr const char *kMidiPort = "midi_port";
// Which synthesizer a game's MIDI was written for (audio/midi_choice.h):
// "mt32" maps a Roland MT-32's programs to General MIDI's; unset or
// "general", played as sent.
constexpr const char *kMidiMap = "midi_map";
// The sound font (.sf2) or DLS file kMidiSynth's "file" plays on.
constexpr const char *kMidiInstruments = "midi_instruments";
// The renderer a game's own program draws with, or the 3D card it finds,
// for the games that have more than one (GraphicsCapabilities::renderers):
// these values are shared; an engine adds its own ("voodoo2": NFS III told
// of a Voodoo2, drawn by Reluva's THRASH). LEGO Island keeps its choice
// under its own key, "device", as stored before.
constexpr const char *kRenderer = "renderer"; // "direct3d", "glide", "opengl", "software"
/** How the launcher names one of kRenderer's shared values; nullptr for an engine's own. */
const char *rendererLabel(const std::string &value);
// A hosted Voodoo, for the engines that host Glide: the board, read by the
// host, then the player's overrides (glide::playerOptions). Unset, the
// engine's own board, its video filter as glideboard's name says (off), the
// rest as the game's Glide asks:
constexpr const char *kGlideBoard = "glideboard";                   // glide::boardByName's: "voodoo2,sli=on"...
constexpr const char *kGlideVideoFilter = "glide_video_filter";     // "off" (default), "on", "game"
constexpr const char *kGlideTextureFilter = "glide_texture_filter"; // "game" (default), "point", "bilinear"
constexpr const char *kGlideLodBias = "glide_lod_bias";             // added to the game's, -8..7.75 (default "0")
constexpr const char *kGlideDither = "glide_dither";                // "game" (default), "off", "2x2", "4x4"
constexpr const char *kGlideGamma = "glide_gamma";                  // "game" (default), or the gamma, above 0 to 20
constexpr const char *kGlideResolution = "glide_resolution"; // "1" (default) to "4": times the board's, on the GPU
// What draws a hosted MiniGL's triangles: "direct3d" (default), Direct3D's
// pixel code; "glide", the Voodoo's pixel pipeline, as far as it can.
constexpr const char *kMiniGlDrawing = "minigl_drawing";
constexpr const char *kGlideSupersampling = "glide_supersampling"; // "1" (default) to "4": samples each way a pixel
constexpr const char *kGlideRotatedGrid = "glide_rotated_grid";    // "1" (default), "2" or "4": samples a pixel

// The Graphics page's keys (GraphicsOptions), for engines on gfx::Renderer3D.
// antialiasing is Jedi Knight's, which reads it with atoi, so its values stay.
constexpr const char *kAntialiasing = "antialiasing";          // "" (as the game), "off", "2", "4", "8"
constexpr const char *kTextureFiltering = "texture_filtering"; // "" (as the game), "trilinear"
constexpr const char *kAnisotropy = "anisotropy";              // "" (as the game), "off", "2", "4", "8", "16"
constexpr const char *kLodBias = "lod_bias";                   // "0" (default), -2 to 2
constexpr const char *kRenderScale = "renderscale";            // "" (the game's own), "1" to "4", "window"
constexpr const char *kSupersampling = "supersampling";        // "" or "off" (none), "2" to "4": samples each way
constexpr const char *kEdgeSmoothing = "edge_smoothing";       // "" (none) or "morphological"
constexpr const char *kSharp2D = "sharp_2d";                   // "" (as drawn) or "on"
constexpr const char *kDither = "dither";                      // "" (rounded) or "game": 16 bits dithered as asked

/** The graphics settings in `settings`, each one unset as the game asks. */
GraphicsOptions graphics(const std::map<std::string, std::string> &settings);

/** The display settings in `settings`, each one unset at its default. A flag is on for any value but "0". */
DisplayOptions display(const std::map<std::string, std::string> &settings);

/**
 * Fits display's frame cap to the range an engine's game may be paced in
 * (GameplayCapabilities' minimumSafeFps and maximumSafeFps): none below
 * `lowest`, `highest` above it; "as the display" kept where there's a range,
 * to be fitted to it once the display's refresh is known.
 */
void fitFrameCap(DisplayOptions &display, int lowest, int highest);

// A display profile: the picture's look kept under a name, as controller
// profiles are, in the section "display-profile:" and its name; the names
// are a list in the global section's kDisplayProfiles.
constexpr const char *kDisplayProfile = "display_profile"; // "none" (default) or a profile's name
constexpr const char *kDisplayProfiles = "display_profiles";
/** The keys a display profile holds: how the picture's filtered and the tube's looks, not its size or place. */
const std::vector<const char *> &lookKeys();
/**
 * A game's settings with a display profile's look in place of its own:
 * each of lookKeys() the profile's where it sets one, else unset, so the
 * profile shows as it was made whatever the game's page has.
 */
std::map<std::string, std::string> withDisplayProfile(std::map<std::string, std::string> settings,
                                                      const std::map<std::string, std::string> &profile);

/**
 * Moves the keys an older Reluva kept to the ones that replaced them, in
 * every section that has one: kOldSmooth to kPixels, and a Star Trek
 * Generations game's kMusicVolume, kSpeechVolume and kEffectsVolume to its
 * start_ ones, its own menu's; a kMidiInstruments file with no kMidiSynth
 * gets kMidiSynth "file". A section that has both keeps the new key.
 * @return Whether anything moved.
 */
bool moveOldKeys(Config &config);
/**
 * A percentage setting (0..200; `fallbackPercent` when unset or not a
 * number) on the Mixer's scale, where audio::kMaxVolume is 100%.
 */
int volume(const std::map<std::string, std::string> &settings, const char *key, int fallbackPercent = 100);

} // namespace reluva::settings
