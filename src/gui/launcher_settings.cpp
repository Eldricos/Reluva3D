// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/launcher.h"
#include "gui/launcher_parts.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "audio/midi_choice.h"
#include "audio/midi_port.h"
#include "audio/vintage.h"
#include "common/developer.h"
#include "common/frame_pacer.h"
#include "common/settings.h"
#include "common/shortcuts.h"
#include "engines/registry.h"
#include "gui/desktop_integration.h"
#include "gui/discord_presence.h"
#include "gui/game_metadata.h"
#include "gui/library_layout.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <imgui.h>
#include <string>
#include <tuple>
#include <utility>

namespace reluva {

using namespace launcher_parts;

const std::vector<GameOption> &launcher_parts::sharedSettings() {
    static const std::vector<GameOption> kList = [] {
        std::vector<GameOption> v;
        v.push_back({settings::kFullscreen,
                     "Start In",
                     "Alt+Enter switches between the two in a game.",
                     true,
                     {{"0", "A Window"}, {"1", "Full Screen"}}});
        v.push_back({settings::kFullscreenMode,
                     "Fullscreen Mode",
                     "Borderless uses the desktop mode. Exclusive requests a supported display mode.",
                     true,
                     {{"borderless", "Borderless"}, {"exclusive", "Exclusive"}}});
        v.push_back({settings::kConfineMouse,
                     "Confine Mouse While Focused",
                     "Keep the visible pointer inside the focused game window; engines may release it for menus.",
                     false,
                     {}});
        v.push_back({settings::kRememberGameWindow,
                     "Remember Game Window",
                     "Restore the last windowed size and position for this installation.",
                     true,
                     {}});
        v.push_back({settings::kWindowScale,
                     "Window Size",
                     "The window's size for a game, as a multiple of the game's own picture.",
                     true,
                     {{"", "As It Is"},
                      {"auto", "2x Where It Fits, Else 1x"},
                      {"1", "1x"},
                      {"2", "2x"},
                      {"3", "3x"},
                      {"4", "4x"},
                      {"5", "5x"},
                      {"6", "6x"},
                      {"7", "7x"},
                      {"8", "8x"}}});
        v.push_back({settings::kFit,
                     "Fit",
                     "How the picture fills the window or screen. Stretch changes its shape; Fill keeps it and cuts "
                     "off what's beyond the window's edges. Whole multiples, below, win over this.",
                     true,
                     {{"letterbox", "Letterbox"}, {"stretch", "Stretch"}, {"fill", "Fill, Edges Cut Off"}}});
        v.push_back({settings::kIntegerScaling,
                     "Scaling",
                     "Whole multiples keep every pixel sharp, with black borders.\n"
                     "They only show where the picture is scaled by an uneven amount (most full screens).",
                     true,
                     {{"0", "Any Size"}, {"1", "Whole Multiples Only"}, {"vertical", "Whole Multiples Down Only"}}});
        v.push_back({settings::kAspect,
                     "Aspect",
                     "The picture's shape. Auto shows the modes a 4:3 monitor filled (320x200, 640x350, 640x400 "
                     "and the like) at 4:3, as they were seen, and others with square pixels; 4:3 shows any "
                     "picture at 4:3.",
                     true,
                     {{"square", "Square Pixels"}, {"auto", "Auto"}, {"4:3", "4:3"}}});
        v.push_back({settings::kOverscan,
                     "Overscan",
                     "Cut off the picture's edges, as a monitor's bezel hid them.",
                     true,
                     {{"0", "None"},
                      {"2", "2% Each Edge"},
                      {"4", "4% Each Edge"},
                      {"6", "6% Each Edge"},
                      {"8", "8% Each Edge"},
                      {"10", "10% Each Edge"}}});
        v.push_back({settings::kZoom,
                     "Zoom",
                     "Enlarge the picture about its centre, its edges cut off.",
                     true,
                     {{"100", "None"}, {"110", "110%"}, {"125", "125%"}, {"150", "150%"}, {"200", "200%"}}});
        v.push_back({settings::kPixels,
                     "Pixels",
                     "How the picture's pixels look when it's scaled by an uneven amount. Sharp keeps each as wide "
                     "as the next; Nearest leaves some a column wider, and shrinks a picture drawn larger than the "
                     "window without smoothing it; Smoothed blurs them; Prescaled enlarges them by a whole multiple, "
                     "then smooths only the rest, for renderers whose Sharp is Nearest.",
                     true,
                     {{"sharp", "Sharp"}, {"nearest", "Nearest"}, {"smooth", "Smoothed"}, {"prescaled", "Prescaled"}}});
        // The post stage's: on the GPU renderer alone, so said where it isn't.
        v.push_back({settings::kShaderScaling,
                     "Pixels On the GPU",
                     "Sharp weighs each window pixel by how much of each picture pixel it covers; Smoothed "
                     "blends them as light, so edges between bright and dark don't darken. Needs a Vulkan or "
                     "Metal GPU; elsewhere, as Off.",
                     true,
                     {{"0", "Off"}, {"1", "On"}}});
        v.push_back({settings::kPaletteOnGpu,
                     "Palette On the GPU",
                     "An 8-bit game's colours looked up by the GPU rather than the processor: the same picture, "
                     "less work for the processor. Needs a Vulkan or Metal GPU; elsewhere, as Off.",
                     true,
                     {{"0", "Off"}, {"1", "On"}}});
        v.push_back({settings::kScanlines,
                     "Scanlines",
                     "Dark gaps between the picture's lines, as on a tube; with a Vulkan or Metal GPU, each line's "
                     "beam wider where it's brighter. Shown where a line is two or more window pixels high.",
                     true,
                     {{"0", "None"}, {"25", "Light"}, {"50", "Medium"}, {"75", "Strong"}, {"100", "Full"}}});
        v.push_back({settings::kBrightness,
                     "Brightness",
                     "More or less light, worked out as light so colours keep their shade. Without a Vulkan or "
                     "Metal GPU, on 2D frames alone.",
                     true,
                     {{"100", "100%"}, {"75", "75%"}, {"125", "125%"}, {"150", "150%"}, {"200", "200%"}}});
        v.push_back({settings::kContrast,
                     "Contrast",
                     "Lights lighter and darks darker about middle grey, black kept black. Without a Vulkan or "
                     "Metal GPU, on 2D frames alone.",
                     true,
                     {{"100", "100%"}, {"75", "75%"}, {"125", "125%"}, {"150", "150%"}}});
        v.push_back({settings::kColourVision,
                     "Colour Vision",
                     "Colours the game tells apart by red and green, or blue and yellow, made easier to tell apart "
                     "for a colour-blind player; or the picture shown as one sees it. Without a Vulkan or Metal "
                     "GPU, on 2D frames alone.",
                     true,
                     {{"off", "Off"},
                      {"protanopia", "Corrected for Protanopia"},
                      {"deuteranopia", "Corrected for Deuteranopia"},
                      {"tritanopia", "Corrected for Tritanopia"},
                      {"show-protanopia", "Shown as Protanopia"},
                      {"show-deuteranopia", "Shown as Deuteranopia"},
                      {"show-tritanopia", "Shown as Tritanopia"}}});
        v.push_back({settings::kCrtPreset,
                     "CRT Preset",
                     "A tube's look to start from: its mask, scanlines, vignette and convergence. Any of them set "
                     "below wins over it.",
                     true,
                     {{"", "None"}, {"pc", "PC Monitor"}, {"tv", "Television"}, {"arcade", "Arcade"}, {"lcd", "LCD"}}});
        v.push_back({settings::kMask,
                     "Mask",
                     "A tube's red, green and blue phosphors over the picture, by the window's pixels; it darkens "
                     "the picture.",
                     true,
                     {{"0", "None"}, {"25", "Light"}, {"50", "Medium"}, {"75", "Strong"}}});
        v.push_back({settings::kMaskType,
                     "Mask Type",
                     "An aperture grille's stripes, a slot mask's stripes broken into slots, or a shadow mask's dots.",
                     true,
                     {{"grille", "Aperture Grille"}, {"slot", "Slot Mask"}, {"shadow", "Shadow Mask"}}});
        v.push_back({settings::kConvergence,
                     "Convergence",
                     "Red and blue landing either side of green, as a tube's three beams did when not quite aligned. "
                     "Needs a Vulkan or Metal GPU.",
                     true,
                     {{"0", "None"}, {"25", "A Quarter Pixel"}, {"50", "Half a Pixel"}, {"100", "A Pixel"}}});
        v.push_back({settings::kCurvature,
                     "Curvature",
                     "The picture bulging as a tube's glass did, the mouse following it. Needs a Vulkan or Metal "
                     "GPU.",
                     true,
                     {{"0", "Flat"}, {"25", "Slight"}, {"50", "Medium"}, {"100", "Strong"}}});
        v.push_back({settings::kCorners,
                     "Rounded Corners",
                     "The picture's corners rounded, as a tube's were. Needs a Vulkan or Metal GPU.",
                     true,
                     {{"0", "Square"}, {"25", "Slight"}, {"50", "Medium"}, {"100", "Round"}}});
        v.push_back({settings::kBloom,
                     "Bloom",
                     "The picture's bright parts glowing out over what's beside them. Needs a Vulkan or Metal GPU.",
                     true,
                     {{"0", "None"}, {"25", "Light"}, {"50", "Medium"}, {"100", "Strong"}}});
        v.push_back({settings::kHalation,
                     "Halation",
                     "A faint, warm haze of all the picture's light, as a tube's glass spread it. Needs a Vulkan or "
                     "Metal GPU.",
                     true,
                     {{"0", "None"}, {"25", "Light"}, {"50", "Medium"}, {"100", "Strong"}}});
        v.push_back({settings::kRendererLook,
                     "Renderer Look",
                     "The picture as a 3dfx Voodoo would have shown it: its colour cut to 16 bits with the card's "
                     "fine dither, then smoothed by its video output's filter, short of edges. An approximation, "
                     "for games drawn in 32 bits or by Reluva itself; pictures that came through a Voodoo card of "
                     "their own already have its look and keep it. Needs a Vulkan or Metal GPU.",
                     true,
                     {{"off", "Off"}, {"voodoo", "3dfx Voodoo (Approximate)"}}});
        v.push_back({settings::kComposite,
                     "Composite Colour",
                     "Colour smeared across the picture as a television's composite signal carried it, the "
                     "brightness kept sharp. Needs a Vulkan or Metal GPU.",
                     true,
                     {{"0", "None"}, {"25", "Light"}, {"50", "Medium"}, {"100", "Strong"}}});
        v.push_back({settings::kPersistence,
                     "Persistence",
                     "Each frame's light fading over the next few, as a slow phosphor's did. Needs a Vulkan or Metal "
                     "GPU.",
                     true,
                     {{"0", "None"}, {"25", "Short"}, {"50", "Medium"}, {"100", "Long"}}});
        v.push_back({settings::kInterlace,
                     "Interlace",
                     "Every other line drawn each frame, the rest kept from the last, as a television's fields "
                     "were. Needs a Vulkan or Metal GPU.",
                     true,
                     {{"0", "Off"}, {"1", "On"}}});
        v.push_back({settings::kDoubleScan,
                     "Double Scan",
                     "Each of the picture's lines shown as two of the tube's, as VGA showed its 200-line modes; "
                     "Auto does it for pictures of 240 lines or fewer.",
                     true,
                     {{"0", "Off"}, {"auto", "Auto"}, {"1", "On"}}});
        v.push_back({settings::kVignette,
                     "Vignette",
                     "The picture's corners darkened, as a tube's were.",
                     true,
                     {{"0", "None"}, {"25", "Light"}, {"50", "Medium"}, {"100", "Strong"}}});
        v.push_back({settings::kVsync,
                     "Vertical Sync",
                     "Wait for the display's refresh: no tearing. Adaptive doesn't wait for a frame that's "
                     "late, tearing it rather than halving the rate, where the renderer offers it (SDL's GPU "
                     "renderer doesn't: there it's On).",
                     true,
                     {{"1", "On"}, {"0", "Off"}, {"adaptive", "Adaptive"}}});
        {
            GameOption black{settings::kBlackFrames,
                             "Black Frame Insertion",
                             "Experimental. On a display of 120 Hz or more, each picture followed by black "
                             "refreshes, as a tube's glow faded between them: motion sharper, the picture darker. "
                             "The game is shown at the display's rate over a whole number of refreshes, near 60 a "
                             "second, or its Maximum FPS.",
                             true,
                             {{"0", "Off"}, {"1", "On"}}};
            black.advanced = true;
            black.requirement =
                GameOption::Requirement{settings::kVsync, "1", {"0", "adaptive"}, "Needs Vertical Sync On."};
            v.push_back(std::move(black));
        }
        v.push_back(
            {settings::kPauseOnFocusLoss,
             "Pause When Window Loses Focus",
             "Suspend gameplay and its clock when switching to another window. Games may hide their picture or disallow pausing during multiplayer.",
             true,
             {{"1", "Yes"}, {"0", "No"}}});
        v.push_back({settings::kTitleLanguage,
                     "Window Title: Language",
                     "Include the detected game language.",
                     false,
                     {{"0", "No"}, {"1", "Yes"}}});
        v.push_back({settings::kTitleVersion,
                     "Window Title: Version",
                     "Include the detected game release or patch version.",
                     false,
                     {{"0", "No"}, {"1", "Yes"}}});
        v.push_back({settings::kTitleFps,
                     "Window Title: FPS",
                     "Include the measured frame presentation rate in windowed mode.",
                     false,
                     {{"0", "No"}, {"1", "Yes"}}});
        GameOption volume;
        volume.key = settings::kMasterVolume;
        volume.label = "Master Volume";
        volume.tooltip = "Every sound, as a share of how the game plays it.";
        // settings::volume's range; any whole percent in it is played.
        volume.slider = GameOption::Slider{0, 200, 5, 100, "%"};
        v.push_back(volume);
        // Each a share of the game's own volume of that kind, where its
        // menus set one.
        for (const auto &[key, label, tooltip] :
             {std::tuple{settings::kMusicVolume, "Music Volume", "The music, and the movies' soundtracks."},
              std::tuple{settings::kSpeechVolume, "Speech Volume", "The voices."},
              std::tuple{settings::kEffectsVolume, "Effects Volume", "Every other sound."}}) {
            GameOption type = volume;
            type.key = key;
            type.label = label;
            type.tooltip = std::string(tooltip) + " A share of how the game plays them, as Master Volume is.";
            v.push_back(type);
        }
        GameOption surround{settings::kSurround,
                            "Surround",
                            "The game's stereo through a model of a Pro Logic decoder, for games mixed for Dolby "
                            "Surround: to a 4.0 or 5.1 device, the passive matrix alone, or folded back to stereo "
                            "for headphones.",
                            true,
                            {{"off", "Off (Stereo as Mixed)"},
                             {"prologic", "Pro Logic"},
                             {"passive", "Passive"},
                             {"headphones", "Headphones"}}};
        surround.advanced = true;
        v.push_back(std::move(surround));
        GameOption resampling{
            settings::kResampling,
            "Resampling",
            "How sounds are heard between their samples, played at another rate than they were "
            "made at. By default, the game's sounds on a line between each two, and an emulated "
            "sound card's as it mixed them. Nearest Sample is harsher, as cheaper cards were; "
            "Cubic is smoother, with less of the high ringing of the others.",
            true,
            {{"default", "Default"}, {"nearest", "Nearest Sample"}, {"linear", "Linear"}, {"cubic", "Cubic"}}};
        resampling.advanced = true;
        v.push_back(std::move(resampling));
        GameOption vintage{settings::kSoundCharacter,
                           "Vintage Sound",
                           "The whole mix as an old sound card's output made it sound: its DAC's 8-bit steps, "
                           "its filter taking the highs away, and a little hiss; the Sound Blaster 2.0's in mono. "
                           "Reluva's guess at what was heard, not a recording of a card. Off, the mix as it is.",
                           true,
                           {{"off", "Off"}}};
        for (const audio::Vintage &character : audio::vintageCharacters())
            vintage.choices.emplace_back(character.id, "Like a " + std::string(character.name));
        vintage.advanced = true;
        v.push_back(std::move(vintage));
        return v;
    }();
    return kList;
}

namespace {

// The host's MIDI outputs, asked again at most every two seconds: asking
// opens the system's MIDI API, too slow for every frame the page draws.
const std::vector<std::string> &hostMidiOutputs() {
    static std::vector<std::string> outputs;
    static std::chrono::steady_clock::time_point asked;
    static bool ever = false;
    const auto now = std::chrono::steady_clock::now();
    if (!ever || now - asked > std::chrono::seconds(2)) {
        outputs = audio::host_midi::outputs();
        asked = now;
        ever = true;
    }
    return outputs;
}

// A checkbox option as a list, for showing it beside its inherited value.
GameOption asChoices(const GameOption &o) {
    if (!o.choices.empty() || o.text || o.slider)
        return o;
    GameOption c = o;
    c.choices = o.defaultOn ? std::vector<std::pair<std::string, std::string>>{{"1", "On"}, {"0", "Off"}}
                            : std::vector<std::pair<std::string, std::string>>{{"0", "Off"}, {"1", "On"}};
    return c;
}

std::string shownValue(const GameOption &o, const std::string &value) {
    if (o.slider)
        return launcher_parts::sliderText(*o.slider, launcher_parts::sliderValue(*o.slider, value));
    for (const auto &[v, text] : o.choices)
        if (v == value)
            return text;
    return value;
}

// A row's tooltip, with why it's drawn off first if it is.
std::string rowTooltip(const GameOption &o, const std::string &off, const char *more) {
    std::string tip = off.empty() ? std::string() : "Off: " + off;
    for (const std::string &part : {o.tooltip, std::string(more ? more : "")})
        if (!part.empty())
            tip += (tip.empty() ? "" : "\n\n") + part;
    return tip;
}

// A choice's own tooltip while it's pointed at in its list.
void choiceTooltip(const GameOption &o, const std::string &value) {
    const auto it = o.choiceTooltips.find(value);
    if (it != o.choiceTooltips.end() && ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", it->second.c_str());
}

// Where a setting's control starts, beside its label, from the left of the
// window or page; 0 puts it under the label, on a narrow page or for a
// label too long for the column.
bool labelRow(const char *label) {
    const float scale = ImGui::GetStyle().FontScaleDpi;
    const float start = ImGui::GetCursorStartPos().x;
    const float width = ImGui::GetWindowWidth() - 2 * start;
    float column = 0;
    if (layout::labelsBeside(width, scale))
        column = start + std::min(width * .4f, 340 * scale);
    // A label too long for its column goes above its control instead.
    if (ImGui::GetCursorPosX() + ImGui::CalcTextSize(label).x + ImGui::GetStyle().ItemSpacing.x > column)
        column = 0;
    if (column > 0)
        ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    // A row drawn off still says why when its label is pointed at.
    const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
    if (column > 0)
        ImGui::SameLine(column);
    ImGui::SetNextItemWidth(-1);
    return hovered;
}

// Keeps a row of buttons on one line while the next one fits.
void sameLineIfFits(const char *label) {
    const ImGuiStyle &style = ImGui::GetStyle();
    const float width = ImGui::CalcTextSize(label).x + 2 * style.FramePadding.x;
    ImGui::SameLine();
    if (ImGui::GetContentRegionAvail().x < width)
        ImGui::NewLine();
}

// A tab of a window's pages; the page scrolls under the tabs, which stay.
bool beginPage(const char *name) {
    if (!ImGui::BeginTabItem(name))
        return false;
    ImGui::BeginChild("page");
    return true;
}

void endPage() {
    ImGui::EndChild();
    ImGui::EndTabItem();
}

} // namespace

std::vector<SettingEntry> launcher_parts::settingEntries(const GameOption &o, const std::string &inherited,
                                                         const std::string &inheritedText) {
    std::vector<SettingEntry> entries;
    const bool listed =
        std::any_of(o.choices.begin(), o.choices.end(), [&](const auto &c) { return c.first == inherited; });
    if (!listed)
        entries.push_back({inherited, inheritedText, true});
    for (const auto &[v, text] : o.choices)
        entries.push_back(v == inherited ? SettingEntry{v, inheritedText, true} : SettingEntry{v, text, false});
    return entries;
}

int launcher_parts::sliderValue(const GameOption::Slider &slider, const std::string &stored) {
    char *end = nullptr;
    const long n = std::strtol(stored.c_str(), &end, 10);
    if (stored.empty() || !end || *end)
        return slider.defaultValue;
    const long lowest = slider.lowest;
    const long highest = std::max(slider.lowest, slider.highest);
    const long step = std::max(1, slider.step);
    const long from = std::clamp(n, lowest, highest) - lowest;
    // Halfway between two steps goes to the higher, as rounding does.
    long snapped = lowest + (from + step / 2) / step * step;
    if (snapped > highest)
        snapped -= step;
    return int(snapped);
}

std::string launcher_parts::sliderText(const GameOption::Slider &slider, int value) {
    return std::to_string(value) + slider.unit;
}

std::vector<GameOption> launcher_parts::midiSettings(const std::string &fallback, bool windowsDls,
                                                     const std::vector<std::string> &ports) {
    namespace choice = audio::midi_choice;
    std::vector<std::pair<std::string, std::string>> kinds{
        {choice::kGeneral, "Reluva's General MIDI Set"},
        {choice::kFm, "OPL3 FM"},
        {choice::kFile, "Instruments File"},
    };
    if (windowsDls)
        kinds.emplace_back(choice::kWindows, "Windows' gm.dls");
    if (!ports.empty())
        kinds.emplace_back(choice::kPort, "A MIDI Output of This Computer");
    std::stable_partition(kinds.begin(), kinds.end(), [&](const auto &k) { return k.first == fallback; });
    GameOption synth{settings::kMidiSynth, "MIDI Synthesizer",
                     "What the game's MIDI music plays on, whichever way the game sends it: Reluva's own "
                     "instruments, worked out from partials and noise; a sound card's OPL3 FM voices; a sound "
                     "font (.sf2) or DLS file of your own, Windows' gm.dls among them; Windows' own gm.dls "
                     "where this is Windows; or a MIDI output of this computer: a synthesizer program, or a "
                     "device such as an MT-32 or SC-55 wired to it.",
                     true, std::move(kinds)};
    GameOption file{settings::kMidiInstruments,
                    "Music Instruments",
                    "The sound font (.sf2) or DLS file the MIDI plays on. One that can't be read plays the "
                    "synthesizer above's first choice instead, and says so.",
                    true,
                    {}};
    file.text = true;
    file.fileTypes = "sf2;dls";
    std::vector<std::string> notFile;
    for (const auto &[value, label] : synth.choices)
        if (value != choice::kFile)
            notFile.push_back(value);
    std::vector<std::string> notPort;
    for (const auto &[value, label] : synth.choices)
        if (value != choice::kPort)
            notPort.push_back(value);
    file.requirement = GameOption::Requirement{settings::kMidiSynth, fallback, std::move(notFile),
                                               "Needs MIDI Synthesizer: Instruments File."};
    GameOption map{settings::kMidiMap,
                   "Music Written For",
                   "The synthesizer the game's music was written for. A Roland MT-32's has its own instruments "
                   "at other numbers: this plays each on the General MIDI instrument most like it. Leave it "
                   "at General MIDI for an MT-32 wired to a MIDI output, which plays them itself.",
                   true,
                   {{audio::midi_choice::kGeneral, "General MIDI"}, {audio::midi_choice::kMt32, "Roland MT-32"}}};
    if (ports.empty())
        return {std::move(synth), std::move(file), std::move(map)};
    GameOption output{settings::kMidiPort,
                      "MIDI Output",
                      "The output the music goes to. The game's own MIDI volume isn't applied: the device's "
                      "is. One that's gone plays the synthesizer above's first choice instead, and says so.",
                      true,
                      {{"", "The First There Is"}}};
    for (const std::string &port : ports)
        output.choices.emplace_back(port, port);
    output.requirement = GameOption::Requirement{settings::kMidiSynth, fallback, std::move(notPort),
                                                 "Needs MIDI Synthesizer: A MIDI Output of This Computer."};
    return {std::move(synth), std::move(file), std::move(output), std::move(map)};
}

bool launcher_parts::requirementOff(const GameOption::Requirement &requirement, const std::string *value) {
    const std::string &is = value ? *value : requirement.whenUnset;
    return std::find(requirement.offWhen.begin(), requirement.offWhen.end(), is) != requirement.offWhen.end();
}

ControllerScope launcher_parts::controllerScope(const std::vector<GameplayCapabilities> &games, bool drivingLevel,
                                                const std::map<std::string, std::string> &saved) {
    ControllerScope scope;
    for (const auto &game : games) {
        if (game.localPlayers > 1)
            scope.players = 2;
        if (drivingLevel && game.drivingControls)
            scope.driving = true;
    }
    for (const auto &[key, value] : saved) {
        if (value.empty())
            continue;
        if (settings::secondPlayerSetting(key))
            scope.players = 2;
        if (settings::drivingSetting(key))
            scope.driving = true;
    }
    return scope;
}

ControllerLabels launcher_parts::controllerLabels(int player, int players) {
    const std::string prefix = players > 1 ? "Player " + std::to_string(player + 1) + " " : "";
    return {prefix + "Controller Profile", prefix + "Controller", prefix + "Pedals", prefix + "Shifter",
            prefix + "Transmission Setup"};
}

void Launcher::loadOptions() {
    if (_optionsFor != _gameSettingsTarget) {
        _optionsFor = _gameSettingsTarget;
        _options.clear();
        if (_config.hasSection(_gameSettingsTarget) && _gameSettingsTarget != Config::kGlobalSection)
            if (const MetaEngine *meta = findEngine(_config.get(_gameSettingsTarget, "engine")))
                _options =
                    meta->options(_config.get(_gameSettingsTarget, "gameid"), _config.get(_gameSettingsTarget, "path"));
    }
    const bool haveGame = _config.hasSection(_gameSettingsTarget) && _gameSettingsTarget != Config::kGlobalSection &&
                          !Config::isEngineSection(_gameSettingsTarget);
    if (!haveGame)
        _options.clear();
}

void Launcher::drawOptionList(bool advanced) {
    const std::string engineId = _config.get(_gameSettingsTarget, "engine");
    for (const GameOption &o : _options) {
        if (o.advanced != advanced)
            continue;
        const std::string off = offReason(_gameSettingsTarget, engineId, o);
        ImGui::BeginDisabled(!off.empty());
        if (!o.choices.empty()) {
            const std::string value = _config.get(_gameSettingsTarget, o.key, o.choices.front().first);
            std::string shown = o.choices.front().second;
            for (const auto &[v, text] : o.choices)
                if (v == value)
                    shown = text;
            if (labelRow(o.label.c_str()) && (!o.tooltip.empty() || !off.empty()))
                ImGui::SetTooltip("%s", rowTooltip(o, off, nullptr).c_str());
            if (ImGui::BeginCombo(("##" + o.key).c_str(), shown.c_str())) {
                for (const auto &[v, text] : o.choices) {
                    if (ImGui::Selectable(text.c_str(), v == value)) {
                        saveSetting(_gameSettingsTarget, o.key, v);
                        _listOptions.erase(_gameSettingsTarget);
                    }
                    choiceTooltip(o, v);
                }
                ImGui::EndCombo();
            }
            ImGui::EndDisabled();
            continue;
        }
        bool on = _config.get(_gameSettingsTarget, o.key, o.defaultOn ? "1" : "0") != "0";
        if (ImGui::Checkbox(o.label.c_str(), &on)) {
            saveSetting(_gameSettingsTarget, o.key, on ? "1" : "0");
            _listOptions.erase(_gameSettingsTarget);
        }
        if ((!o.tooltip.empty() || !off.empty()) && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", rowTooltip(o, off, nullptr).c_str());
        ImGui::EndDisabled();
    }
}

void Launcher::drawSettings(const std::string &section, const std::string &engineId,
                            const std::vector<GameOption> &rows, bool gameOptions) {
    if (gameOptions)
        drawOptionList(false);
    for (const GameOption &o : rows)
        if (!o.advanced)
            drawSetting(section, engineId, o);
    const auto advanced = [](const GameOption &o) { return o.advanced; };
    const bool any = std::any_of(rows.begin(), rows.end(), advanced) ||
                     (gameOptions && std::any_of(_options.begin(), _options.end(), advanced));
    if (!any || !ImGui::CollapsingHeader(("Advanced##" + section).c_str()))
        return;
    if (gameOptions)
        drawOptionList(true);
    for (const GameOption &o : rows)
        if (o.advanced)
            drawSetting(section, engineId, o);
}

std::string Launcher::offReason(const std::string &section, const std::string &engineId,
                                const GameOption &option) const {
    if (!option.requirement)
        return {};
    const GameOption::Requirement &r = *option.requirement;
    // The other setting as this level has it: here, else the levels above.
    const std::string engineSection = engineId.empty() ? std::string() : Config::engineSection(engineId);
    std::optional<std::string> value;
    for (const std::string &level : {section, engineSection, std::string(Config::kGlobalSection)})
        if (!value && !level.empty() && _config.has(level, r.key))
            value = _config.get(level, r.key);
    return launcher_parts::requirementOff(r, value ? &*value : nullptr) ? r.reason : std::string();
}

void Launcher::drawControllerSettings(const std::string &section, const std::string &engineId,
                                      const GameplayCapabilities *capabilities) {
    // A game's own capabilities, or those of every game the level covers;
    // the testbed, for developers only, doesn't widen Every Game.
    std::vector<GameplayCapabilities> covered;
    if (capabilities)
        covered.push_back(*capabilities);
    else
        for (const auto &[engine, game] : metadata::games())
            if (engineId.empty() ? engine != "testbed" : engine == engineId)
                if (const MetaEngine *meta = findEngine(engine))
                    covered.push_back(meta->gameplayCapabilities(game));
    const auto scope = controllerScope(covered, capabilities || !engineId.empty(), _config.values(section));
    const auto profiles = decodeCollections(_config.get(Config::kGlobalSection, "controller_profiles"));
    for (int player = 0; player < scope.players; ++player) {
        const auto labels = controllerLabels(player, scope.players);
        GameOption profile{player == 0 ? settings::kControllerProfile : settings::kSecondControllerProfile,
                           labels.profile,
                           "Reusable calibration; native defaults preserve existing controls.",
                           true,
                           {{"default", "Game Defaults"}}};
        for (const auto &name : profiles)
            profile.choices.emplace_back(name, name);
        drawSetting(section, engineId, profile);
        GameOption device{player == 0 ? settings::kControllerDevice : settings::kSecondControllerDevice,
                          labels.controller,
                          "Explicit devices remain inactive when disconnected.",
                          true,
                          {{"auto", "Automatic"}, {"disabled", "Disabled"}}};
        const auto connected = SdlSystem::controllerDevices();
        device.choices.insert(device.choices.end(), connected.begin(), connected.end());
        const auto saved = _config.get(section, device.key);
        if (!saved.empty() && std::none_of(device.choices.begin(), device.choices.end(),
                                           [&](const auto &choice) { return choice.first == saved; }))
            device.choices.emplace_back(saved, saved + " (disconnected)");
        ImGui::PushID(player);
        const bool identify = drawSetting(section, engineId, device, "Identify...");
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Choose a controller by pressing a button on it.");
        if (identify) {
            _identifySection = section;
            _identifyKey = device.key;
            _identifyArmed = false;
            ImGui::OpenPopup("Identify Controller");
        }
        if (ImGui::BeginPopupModal("Identify Controller", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("Release all controller buttons, then press a button on the desired controller.");
            const auto detected = SdlSystem::identifyController();
            if (detected.empty())
                _identifyArmed = true;
            if (_identifyArmed && !detected.empty()) {
                const auto before = _config;
                _config.set(_identifySection, _identifyKey, detected);
                saveOrRestore(before, _status);
                ImGui::CloseCurrentPopup();
            }
            if (ImGui::Button("Cancel"))
                ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if (scope.driving) {
            for (const bool pedals : {true, false}) {
                GameOption auxiliary{
                    pedals ? settings::kPedalDevice[player] : settings::kShifterDevice[player],
                    pedals ? labels.pedals : labels.shifter,
                    "Explicit raw joystick assignment. Duplicate auxiliary assignments remain inactive.",
                    true,
                    {{"disabled", "Disabled"}}};
                for (const auto &choice : SdlSystem::controllerDevices(true))
                    if (std::none_of(connected.begin(), connected.end(),
                                     [&](const auto &primary) { return primary.first == choice.first; }))
                        auxiliary.choices.push_back(choice);
                const auto selected = _config.get(section, auxiliary.key);
                if (!selected.empty() && std::none_of(auxiliary.choices.begin(), auxiliary.choices.end(),
                                                      [&](const auto &choice) { return choice.first == selected; }))
                    auxiliary.choices.emplace_back(selected, selected + " (unavailable)");
                drawSetting(section, engineId, auxiliary);
            }
            if (ImGui::TreeNode(labels.transmission.c_str())) {
                if (player != 0 || (engineId != "age" && engineId != "nfs"))
                    ImGui::TextWrapped(
                        "Shared profile only: this player/engine does not yet consume transmission settings.");
                GameOption mode{settings::kTransmissionMode[player],
                                "Transmission Mode",
                                "Shared transmission configuration; engine support is being integrated.",
                                true,
                                {{"native", "Game Defaults"}, {"sequential", "Sequential"}, {"hpattern", "H-Pattern"}}};
                drawSetting(section, engineId, mode);
                const auto transmission = settings::transmissionProfile(_config.settingsFor(section), player);
                if (engineId == "nfs" && player == 0) {
                    ImGui::TextWrapped(
                        "The guest game must support and bind direct gear controls. Sequential/manual mode is selected in the game.");
                    if (transmission.mode == settings::TransmissionMode::kHPattern)
                        ImGui::TextWrapped(
                            "H-pattern reserves virtual button 1 (reverse), 2–9 (gears 1–8), and 12 (clutch switch). Existing bindings are retained but inactive. Buttons 10–11 and POV remain available. No new guest clutch physics are provided.");
                }
                if (transmission.mode == settings::TransmissionMode::kHPattern) {
                    GameOption clutch{settings::kClutchRequired[player],
                                      "Require Clutch",
                                      "Require calibrated clutch travel for a gear change in supporting engines.",
                                      true,
                                      {{"0", "No"}, {"1", "Yes"}}};
                    drawSetting(section, engineId, clutch);
                    GameOption threshold{settings::kClutchThreshold[player],
                                         "Clutch Threshold",
                                         "Minimum clutch depression for gear changes.",
                                         true,
                                         {{"0.25", "25%"}, {"0.5", "50%"}, {"0.75", "75%"}, {"1", "100%"}}};
                    drawSetting(section, engineId, threshold);
                    GameOption selectorMode{settings::shifterAxisModeKey(player),
                                            "Selector Type",
                                            "Buttons or calibrated analogue positions.",
                                            true,
                                            {{"0", "Buttons"}, {"1", "Axes"}}};
                    drawSetting(section, engineId, selectorMode);
                    if (transmission.axisMode) {
                        for (int a = 0; a < 2; ++a) {
                            GameOption axis{settings::shifterAxisKey(player, a),
                                            a ? "Second Selector Axis" : "First Selector Axis",
                                            "Choose the physical shifter axis.",
                                            true,
                                            {{"-1", "Unassigned"}}};
                            for (int i = 0; i < 32; ++i)
                                axis.choices.emplace_back(std::to_string(i), "Axis " + std::to_string(i));
                            drawSetting(section, engineId, axis);
                        }
                        drawSetting(
                            section, engineId,
                            {settings::shifterToleranceKey(player),
                             "Position Tolerance",
                             "Maximum distance from calibrated position on each axis.",
                             true,
                             {{"0.05", "0.05"}, {"0.1", "0.10"}, {"0.15", "0.15"}, {"0.2", "0.20"}, {"0.3", "0.30"}}});
                        const auto effective = _config.settingsFor(section);
                        const auto current = settings::transmissionProfile(effective, player);
                        const auto it = effective.find(settings::kShifterDevice[player]);
                        const auto shifter = it == effective.end() ? std::string{} : it->second;
                        int uses = 0;
                        for (int other = 0; other < 2; ++other)
                            for (const auto *role : {settings::kPedalDevice[other], settings::kShifterDevice[other]}) {
                                const auto found = effective.find(role);
                                if (found != effective.end() && found->second == shifter)
                                    ++uses;
                            }
                        std::vector<float> axes;
                        uint32_t buttons = 0;
                        const int x = current.positionAxis[0];
                        const int y = current.positionAxis[1];
                        const bool ready = !shifter.empty() && shifter != "disabled" && shifter != "auto" &&
                                           uses == 1 &&
                                           std::none_of(connected.begin(), connected.end(),
                                                        [&](const auto &d) { return d.first == shifter; }) &&
                                           SdlSystem::inspectController(shifter, axes, buttons) && x >= 0 &&
                                           x < int(axes.size()) && y < int(axes.size()) && x != y &&
                                           std::isfinite(axes[x]) && (y < 0 || std::isfinite(axes[y]));
                        const auto captureIdentity =
                            section + "\n" + settings::shifterCalibrationIdentity(effective, player);
                        const int frame = ImGui::GetFrameCount();
                        auto &capture = _shifterCapture[player];
                        if (!ready || _shifterCaptureIdentity[player] != captureIdentity ||
                            _shifterCaptureFrame[player] != frame - 1)
                            capture.reset();
                        _shifterCaptureIdentity[player] = captureIdentity;
                        _shifterCaptureFrame[player] = frame;
                        if (ready)
                            capture.sample(axes[x], y < 0 ? 0.0f : axes[y]);
                        float captureX = 0;
                        float captureY = 0;
                        const bool stable = ready && capture.average(current.tolerance * .5f, captureX, captureY);
                        ImGui::TextWrapped(
                            "Hold each gear or neutral steady for eight samples before capturing. Recalibrate all positions after changing axes.");
                        if (ready && !stable)
                            ImGui::TextDisabled("Waiting for stable position...");
                        for (int selector = 0; selector < 10; ++selector) {
                            ImGui::PushID(selector);
                            const auto key = settings::shifterPositionKey(player, selector);
                            const auto label = selector == 9   ? std::string("Neutral")
                                               : selector == 0 ? std::string("Reverse")
                                                               : "Gear " + std::to_string(selector);
                            ImGui::Text("%s: %s", label.c_str(),
                                        current.positionSet[selector] ? "Calibrated" : "Unassigned");
                            ImGui::SameLine();
                            ImGui::BeginDisabled(!stable);
                            if (ImGui::SmallButton("Capture Position")) {
                                const auto before = _config;
                                _config.set(section, key, std::to_string(captureX) + "," + std::to_string(captureY));
                                _config.set(section, settings::shifterCalibrationKey(player, selector),
                                            settings::shifterCalibrationIdentity(effective, player));
                                saveOrRestore(before, _status);
                            }
                            ImGui::EndDisabled();
                            ImGui::SameLine();
                            if (ImGui::SmallButton("Clear Position")) {
                                const auto before = _config;
                                _config.set(section, key, "");
                                _config.set(section, settings::shifterCalibrationKey(player, selector), "");
                                saveOrRestore(before, _status);
                            }
                            ImGui::PopID();
                        }
                        if (!current.valid)
                            ImGui::TextWrapped(
                                "Incomplete, stale or overlapping positions: recapture or clear invalid positions.");
                    } else
                        for (int selector = 0; selector < 9; ++selector) {
                            const auto key = settings::gearButtonKey(player, selector);
                            GameOption gear{
                                key,
                                selector ? "Gear " + std::to_string(selector) : "Reverse Gear",
                                "Physical button on the assigned standalone shifter; duplicate buttons are invalid.",
                                true,
                                {{"-1", "Unassigned"}}};
                            for (int button = 0; button < 32; ++button)
                                gear.choices.emplace_back(std::to_string(button), "Button " + std::to_string(button));
                            drawSetting(section, engineId, gear);
                            ImGui::PushID(selector);
                            const auto effective = _config.settingsFor(section);
                            const auto assigned = effective.find(settings::kShifterDevice[player]);
                            const std::string shifter = assigned == effective.end() ? "" : assigned->second;
                            int uses = 0;
                            for (int other = 0; other < 2; ++other)
                                for (const auto *role :
                                     {settings::kPedalDevice[other], settings::kShifterDevice[other]}) {
                                    const auto it = effective.find(role);
                                    if (it != effective.end() && it->second == shifter)
                                        ++uses;
                                }
                            const bool eligible = !shifter.empty() && shifter != "disabled" && shifter != "auto" &&
                                                  uses == 1 &&
                                                  std::none_of(connected.begin(), connected.end(),
                                                               [&](const auto &d) { return d.first == shifter; });
                            ImGui::BeginDisabled(!eligible);
                            if (ImGui::SmallButton("Capture Gear Button...")) {
                                _gearCaptureSection = section;
                                _gearCaptureDevice = shifter;
                                _gearCaptureSelector = selector;
                                _gearCaptureArmed = false;
                                _gearCaptureMessage.clear();
                                ImGui::OpenPopup("Capture Gear");
                            }
                            ImGui::EndDisabled();
                            if (ImGui::BeginPopupModal("Capture Gear", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                                ImGui::TextWrapped(
                                    "Return the assigned shifter to neutral, then engage the desired gear.");
                                std::vector<float> axes;
                                uint32_t buttons = 0;
                                const bool ready = eligible && _gearCaptureSection == section &&
                                                   _gearCaptureDevice == shifter && _gearCaptureSelector == selector &&
                                                   SdlSystem::inspectController(shifter, axes, buttons);
                                const int captured = settings::captureGearButton(ready, buttons, _gearCaptureArmed);
                                if (!ready)
                                    ImGui::TextDisabled("Assigned shifter unavailable or changed.");
                                else if (!_gearCaptureArmed)
                                    ImGui::TextDisabled("Waiting for neutral.");
                                else
                                    ImGui::TextDisabled("Ready; engage a single gear.");
                                if (captured >= 0) {
                                    bool duplicate = false;
                                    for (int other = 0; other < 9; ++other)
                                        if (other != selector && transmission.gearButton[other] == captured)
                                            duplicate = true;
                                    if (duplicate)
                                        _gearCaptureMessage = "Button is assigned to another gear. Release and retry.";
                                    else {
                                        const auto before = _config;
                                        _config.set(section, key, std::to_string(captured));
                                        if (saveOrRestore(before, _gearCaptureMessage))
                                            ImGui::CloseCurrentPopup();
                                    }
                                }
                                if (!_gearCaptureMessage.empty())
                                    ImGui::TextWrapped("%s", _gearCaptureMessage.c_str());
                                if (ImGui::Button("Cancel"))
                                    ImGui::CloseCurrentPopup();
                                ImGui::EndPopup();
                            }
                            ImGui::PopID();
                        }
                    if (!transmission.axisMode) {
                        if (!transmission.valid)
                            ImGui::TextWrapped("Duplicate gear buttons: selection disabled until corrected.");
                        ImGui::TextDisabled("Release all assigned gear selectors for neutral.");
                    }
                }
                ImGui::TreePop();
            }
        }
        ImGui::PopID();
    }
    if (ImGui::Button("Manage Controller Profiles..."))
        _controllerProfilesOpen = true;
    sameLineIfFits("Monitor Assigned Controllers...");
    if (ImGui::Button("Monitor Assigned Controllers...")) {
        _assignedMonitorTarget = section;
        for (auto &filter : _assignedFilter)
            filter.reset();
        _assignedPreview[0] = {};
        _assignedPreview[1] = {};
        _assignedMonitorOpen = true;
    }
    const bool actions = capabilities && capabilities->actionBindings;
    if (actions)
        sameLineIfFits("Configure Game Actions...");
    if (actions && ImGui::Button("Configure Game Actions...")) {
        _bindingsTarget = section;
        _pendingBindings.clear();
        _bindingCapture.clear();
        _bindingError.clear();
        if (const auto *meta = findEngine(engineId))
            for (const auto &action : meta->inputActions(_config.get(section, "gameid"))) {
                const auto key = "binding." + action.context + "." + action.id;
                if (_config.has(section, key))
                    _pendingBindings[key] = _config.get(section, key);
            }
        _inputBindingsOpen = true;
    }
}

void Launcher::drawGameplaySettings(const std::string &section, const std::string &engineId,
                                    const GameplayCapabilities *capabilities) {
    drawSetting(section, engineId,
                {settings::kScreenshotKey,
                 "Screenshot Shortcut",
                 "Capture the displayed game frame as a PNG. The chosen key, with no Ctrl, Alt or Shift held, "
                 "is reserved by Reluva; with them, the game has it.",
                 true,
                 {{"F12", "F12"}, {"F11", "F11"}, {"PrintScreen", "Print Screen"}, {"off", "Disabled"}}});
    drawSetting(section, engineId,
                {settings::kScreenshotSource,
                 "Screenshot Of",
                 "The window as it shows the game, filters and borders and all; or the game's own picture, at "
                 "the size it drew it, without them.",
                 true,
                 {{"shown", "The Window"}, {"game", "The Game's Picture"}}});
    // Unbound by default, so no game loses a key it had.
    const std::vector<std::pair<std::string, std::string>> chords{
        {"", "None"},           {"Ctrl+F7", "Ctrl+F7"},   {"Ctrl+F8", "Ctrl+F8"},
        {"Ctrl+F9", "Ctrl+F9"}, {"Ctrl+F10", "Ctrl+F10"}, {"Ctrl+F11", "Ctrl+F11"}};
    drawSetting(section, engineId,
                {settings::kShortcutPixels, "Next Pixels Shortcut",
                 "Switch between sharp, nearest and smoothed pixels in the game, until it ends.", true, chords});
    drawSetting(section, engineId,
                {settings::kShortcutAspect, "Next Aspect Shortcut",
                 "Switch between square pixels, auto and 4:3 in the game, until it ends.", true, chords});
    drawSetting(section, engineId,
                {settings::kShortcutSlower, "Slower Shortcut",
                 "Game Speed a step slower, in a game that offers it, until it ends.", true, chords});
    drawSetting(section, engineId,
                {settings::kShortcutFaster, "Faster Shortcut",
                 "Game Speed a step faster, in a game that offers it, until it ends.", true, chords});
    drawSetting(section, engineId,
                {settings::kShortcutRecord, "Record Shortcut",
                 "Start and stop recording the game's picture and sound to an AVI file in its saves folder's "
                 "recordings, as the game drew it, without the window's filters.",
                 true, chords});
    drawSetting(section, engineId,
                {settings::kRecordingFormat,
                 "Recording Format",
                 "Motion JPEG is small and read by most players. Uncompressed keeps every pixel, at about 28 MB "
                 "a second for a 640x480 game at 30 frames.",
                 true,
                 {{"mjpeg", "Motion JPEG"}, {"uncompressed", "Uncompressed"}}});
    drawSetting(section, engineId,
                {settings::kRecordingFps,
                 "Recording Frame Rate",
                 "Frames a second in the recording. A game drawing more has some left out; one drawing fewer has "
                 "its frames shown again.",
                 true,
                 {{"30", "30"}, {"25", "25"}, {"50", "50"}, {"60", "60"}}});
    GameOption output{settings::kAudioDevice,
                      "Playback Device",
                      "Applied at game startup. Missing or unavailable devices fall back to the system default.",
                      true,
                      {{"", "System Default"}}};
    int count = 0;
    if (auto *devices = SDL_GetAudioPlaybackDevices(&count)) {
        for (int i = 0; i < count; ++i) {
            const char *name = SDL_GetAudioDeviceName(devices[i]);
            if (name && *name && std::none_of(output.choices.begin(), output.choices.end(), [&](const auto &choice) {
                    return choice.first == name;
                }))
                output.choices.emplace_back(name, name);
        }
        SDL_free(devices);
    }
    const auto configured = _config.get(section, settings::kAudioDevice);
    if (!configured.empty() && std::none_of(output.choices.begin(), output.choices.end(),
                                            [&](const auto &choice) { return choice.first == configured; }))
        output.choices.emplace_back(configured, configured + " (unavailable)");
    drawSetting(section, engineId, output);
    if (!capabilities) {
        ImGui::TextWrapped(
            "Manual pause and custom frame rate limits are available in Game Settings only for verified games.");
        return;
    }
    if (!capabilities->midiSynth.empty())
        for (const GameOption &row :
             midiSettings(capabilities->midiSynth, !audio::midi_choice::windowsGmDls().empty(), hostMidiOutputs()))
            drawSetting(section, engineId, row);
    if (capabilities->manualPause)
        drawSetting(section, engineId,
                    {settings::kManualPause,
                     "Manual Pause (Pause/Break)",
                     "Suspend gameplay only when the engine permits it.",
                     false,
                     {}});
    if (capabilities->gameSpeed) {
        GameOption speed{settings::kGameSpeed,
                         "Game Speed",
                         "Slow motion or fast-forward: the game's clock, its sound and its frames' cap at this share "
                         "of real time. The sound's pitch moves with it. A game that keeps its own pace by the "
                         "display's refresh isn't changed by it.",
                         true,
                         {}};
        for (const int step : shortcuts::kSpeedSteps)
            speed.choices.emplace_back(std::to_string(step), std::to_string(step) + "%");
        std::stable_partition(speed.choices.begin(), speed.choices.end(),
                              [](const auto &choice) { return choice.first == "100"; });
        drawSetting(section, engineId, speed);
    }
    if (capabilities->maximumSafeFps >= 15) {
        GameOption fps{settings::kFpsLimit,
                       "Maximum FPS",
                       "Presentation cap within the supported range; VSync and native pacing may run slower. "
                       "59.94 is NTSC television's rate, 70.086 a VGA's; As the Display is its refresh, "
                       "within the range.",
                       true,
                       {{"0", "Engine Default"}, {"display", "As the Display"}}};
        for (const char *rate : {"15", "30", "45", "50", "59.94", "60", "70.086", "75", "85", "90", "100", "120", "144",
                                 "165", "240", "360"})
            if (const FrameRate exact = FrameRate::parse(rate);
                rateWithin(exact, capabilities->minimumSafeFps, capabilities->maximumSafeFps) == exact)
                fps.choices.emplace_back(rate, std::string(rate) + " FPS");
        drawSetting(section, engineId, fps);
    } else if (!capabilities->fpsRestriction.empty()) {
        ImGui::TextWrapped("%s", capabilities->fpsRestriction.c_str());
    }
}

void Launcher::drawGameSettingsWindow() {
    if (!_gameSettingsOpen)
        return;
    if (!_config.hasSection(_gameSettingsTarget) || _gameSettingsTarget == Config::kGlobalSection ||
        Config::isEngineSection(_gameSettingsTarget)) {
        _gameSettingsOpen = false;
        return;
    }
    if (beginWindow("Game Settings", &_gameSettingsOpen, WindowSize::kLarge)) {
        ImGui::TextWrapped("%s", listLabel(_gameSettingsTarget).c_str());
        const std::string engineId = _config.get(_gameSettingsTarget, "engine");
        const MetaEngine *meta = findEngine(engineId);
        const auto own = meta ? meta->engineOptions() : std::vector<GameOption>{};
        const auto capabilities =
            meta ? meta->gameplayCapabilities(_config.get(_gameSettingsTarget, "gameid")) : GameplayCapabilities{};
        if (ImGui::BeginTabBar("pages")) {
            // The game's own options and its engine's, where it has any.
            loadOptions();
            if ((!_options.empty() || !own.empty()) && beginPage("Game")) {
                drawSettings(_gameSettingsTarget, engineId, own, true);
                endPage();
            }
            if (beginPage("Display and Sound")) {
                drawSettings(_gameSettingsTarget, engineId, sharedSettings());
                drawDisplayProfileSetting(_gameSettingsTarget, engineId);
                endPage();
            }
            const auto graphics = launcher_parts::graphicsSettings(
                meta ? meta->graphicsCapabilities(_config.get(_gameSettingsTarget, "gameid")) : GraphicsCapabilities{});
            if (!graphics.empty() && beginPage("Graphics")) {
                drawSettings(_gameSettingsTarget, engineId, graphics);
                endPage();
            }
            if (beginPage("Controllers")) {
                drawControllerSettings(_gameSettingsTarget, engineId, &capabilities);
                endPage();
            }
            if (beginPage("Gameplay")) {
                drawGameplaySettings(_gameSettingsTarget, engineId, &capabilities);
                endPage();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}

std::string Launcher::inheritedValue(const std::string &section, const std::string &engineId, const GameOption &o,
                                     std::string &from) const {
    const std::string engineSection = engineId.empty() ? std::string() : Config::engineSection(engineId);
    if (section != engineSection && !engineSection.empty() && _config.has(engineSection, o.key)) {
        from = "engine's";
        return _config.get(engineSection, o.key);
    }
    if (section != Config::kGlobalSection && _config.has(Config::kGlobalSection, o.key)) {
        from = "every game's";
        return _config.get(Config::kGlobalSection, o.key);
    }
    from = "default";
    if (o.slider)
        return std::to_string(o.slider->defaultValue);
    return o.text ? std::string() : o.choices.front().first;
}

bool Launcher::drawSetting(const std::string &section, const std::string &engineId, const GameOption &option,
                           const char *button) {
    const GameOption o = asChoices(option);
    const std::string off = offReason(section, engineId, o);
    ImGui::BeginDisabled(!off.empty());
    const bool pressed = drawSettingControl(section, engineId, o, off, button);
    ImGui::EndDisabled();
    return pressed;
}

bool Launcher::drawSettingControl(const std::string &section, const std::string &engineId, const GameOption &o,
                                  const std::string &off, const char *button) {
    const bool set = _config.has(section, o.key);
    std::string from;
    const std::string inherited = inheritedValue(section, engineId, o, from);
    // Unset, it's what the level above has: shown with where that is.
    const std::string inheritedText = shownValue(o, inherited) + " (" + from + ")";
    const std::string value = _config.get(section, o.key);
    // Set here to what the level above has: shown as the one entry for it.
    const std::string shown = set && value != inherited ? shownValue(o, value) : inheritedText;
    if (o.slider) {
        // Dragged, it's held here and saved once let go; Reset follows the level above again.
        const char *reset = "Reset";
        if (labelRow(o.label.c_str()))
            ImGui::SetTooltip("%s", rowTooltip(o, off,
                                               set ? "Set here; Reset takes the level above's again."
                                                   : "Not set here: as the level above has it (engine's: all this "
                                                     "engine's games; every game's: Settings..., Every game).")
                                        .c_str());
        const std::string id = section + "\n" + o.key;
        const auto held = _sliderHeld.find(id);
        int now =
            held != _sliderHeld.end() ? held->second : launcher_parts::sliderValue(*o.slider, set ? value : inherited);
        const ImGuiStyle &style = ImGui::GetStyle();
        if (set)
            ImGui::SetNextItemWidth(-(ImGui::CalcTextSize(reset).x + 2 * style.FramePadding.x + style.ItemSpacing.x));
        // ImGui's format: the number, then its unit and where it's from, any % doubled.
        std::string format = "%d";
        for (const char c : o.slider->unit + (set ? "" : " (" + from + ")"))
            format += c == '%' ? std::string("%%") : std::string(1, c);
        if (ImGui::SliderInt(("##" + section + o.key).c_str(), &now, o.slider->lowest, o.slider->highest,
                             format.c_str(), ImGuiSliderFlags_AlwaysClamp))
            _sliderHeld[id] = launcher_parts::sliderValue(*o.slider, std::to_string(now));
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            saveSetting(section, o.key, std::to_string(_sliderHeld.count(id) ? _sliderHeld[id] : now));
            _sliderHeld.erase(id);
        }
        if (set) {
            ImGui::SameLine();
            if (ImGui::Button((std::string(reset) + "##" + section + o.key).c_str()))
                saveSetting(section, o.key, std::nullopt);
        }
        return false;
    }
    if (o.text) {
        // Typed in, kept as it's typed; emptied, the level above's again.
        if (labelRow(o.label.c_str()))
            ImGui::SetTooltip("%s", rowTooltip(o, off,
                                               "Left empty: as the level above has it (engine's: all this engine's "
                                               "games; every game's: Settings..., Every game).")
                                        .c_str());
        std::array<char, 512> line{};
        (set ? value : std::string()).copy(line.data(), line.size() - 1);
        const std::string hint = inherited.empty() ? "Not set" : inherited + " (" + from + ")";
        const char *browse = "Browse...";
        const ImGuiStyle &style = ImGui::GetStyle();
        ImGui::SetNextItemWidth(
            o.fileTypes.empty() ? -1
                                : -(ImGui::CalcTextSize(browse).x + 2 * style.FramePadding.x + style.ItemSpacing.x));
        if (ImGui::InputTextWithHint(("##" + section + o.key).c_str(), hint.c_str(), line.data(), line.size()) &&
            ImGui::IsItemEdited())
            saveSetting(section, o.key, line[0] ? std::optional<std::string>(line.data()) : std::nullopt);
        if (!o.fileTypes.empty()) {
            ImGui::SameLine();
            ImGui::BeginDisabled(_pickState->pending);
            if (ImGui::Button((std::string(browse) + "##" + section + o.key).c_str()))
                pickSettingFile(section, o);
            ImGui::EndDisabled();
        }
        return false;
    }
    if (labelRow(o.label.c_str()))
        ImGui::SetTooltip("%s", rowTooltip(o, off,
                                           set ? "Set here; the choice marked with where it comes from takes the "
                                                 "level above's again."
                                               : "Not set here: as the level above has it (engine's: all this "
                                                 "engine's games; every game's: Settings..., Every game).")
                                    .c_str());
    const ImGuiStyle &style = ImGui::GetStyle();
    if (button)
        ImGui::SetNextItemWidth(-(ImGui::CalcTextSize(button).x + 2 * style.FramePadding.x + style.ItemSpacing.x));
    if (ImGui::BeginCombo(("##" + section + o.key).c_str(), shown.c_str())) {
        const std::string current = set ? value : inherited;
        for (const SettingEntry &entry : settingEntries(o, inherited, inheritedText)) {
            if (ImGui::Selectable((entry.text + "##" + entry.value).c_str(), entry.value == current))
                saveSetting(section, o.key, entry.inherit ? std::nullopt : std::optional<std::string>(entry.value));
            choiceTooltip(o, entry.value);
        }
        ImGui::EndCombo();
    }
    if (!button)
        return false;
    ImGui::SameLine();
    return ImGui::Button(button);
}

void Launcher::drawSettingsWindow() {
    if (!_settingsOpen)
        return;
    if (!beginWindow("Settings", &_settingsOpen, WindowSize::kLarge)) {
        ImGui::End();
        return;
    }
    const MetaEngine *engine = _settingsEngine.empty() ? nullptr : findEngine(_settingsEngine);
    const std::string section = engine ? Config::engineSection(engine->id()) : Config::kGlobalSection;
    const std::string engineId = engine ? engine->id() : "";
    // Whose settings the games' pages are: every game's, or one engine's games'.
    auto settingsFor = [&] {
        const std::string current = engine ? std::string("All ") + engine->name() + " Games" : "Every Game";
        if (labelRow("Settings For"))
            ImGui::SetTooltip("For one game's settings, select it in the library and open Game Settings.");
        if (ImGui::BeginCombo("##settingsfor", current.c_str())) {
            if (ImGui::Selectable("Every Game", !engine))
                _settingsEngine.clear();
            for (const MetaEngine *e : allEngines()) {
                if (std::string(e->id()) == "testbed")
                    continue;
                // An engine with one game has only that game's settings, but
                // any set for all its games before stay reachable, to change.
                if (!e->runsSeveralGames() && _config.values(Config::engineSection(e->id())).empty() &&
                    _settingsEngine != e->id())
                    continue;
                if (ImGui::Selectable((std::string("All ") + e->name() + " Games").c_str(), engine == e))
                    _settingsEngine = e->id();
            }
            ImGui::EndCombo();
        }
        ImGui::Separator();
    };
    if (ImGui::BeginTabBar("pages")) {
        const auto own = engine ? engine->engineOptions() : std::vector<GameOption>{};
        if (!own.empty() && beginPage(engine->name())) {
            settingsFor();
            drawSettings(section, engineId, own);
            endPage();
        }
        if (beginPage("Display and Sound")) {
            settingsFor();
            drawSettings(section, engineId, sharedSettings());
            drawDisplayProfileSetting(section, engineId);
            endPage();
        }
        // For every game, what any engine's games take; for one engine's, what its games do.
        GraphicsCapabilities graphicsFor;
        for (const MetaEngine *e : allEngines())
            if (!engine || e == engine)
                for (const auto &[gameEngine, gameId] : metadata::games())
                    if (gameEngine == e->id()) {
                        const GraphicsCapabilities c = e->graphicsCapabilities(gameId);
                        graphicsFor.multisampling = graphicsFor.multisampling || c.multisampling;
                        graphicsFor.textureQuality = graphicsFor.textureQuality || c.textureQuality;
                        graphicsFor.textureDetail = graphicsFor.textureDetail || c.textureDetail;
                    }
        const auto graphics = launcher_parts::graphicsSettings(graphicsFor);
        if (!graphics.empty() && beginPage("Graphics")) {
            settingsFor();
            drawSettings(section, engineId, graphics);
            endPage();
        }
        if (beginPage("Controllers")) {
            settingsFor();
            drawControllerSettings(section, engineId, nullptr);
            endPage();
        }
        if (beginPage("Gameplay")) {
            settingsFor();
            drawGameplaySettings(section, engineId, nullptr);
            endPage();
        }
        if (beginPage("Library")) {
            ImGui::SeparatorText("Library Preferences");
            if (ImGui::Checkbox("Remember Active Filters", &_rememberFilters))
                saveLibraryFilters();
            if (ImGui::Button("Customize Library Columns..."))
                _columnsOpen = true;
            sameLineIfFits("Manage Collections...");
            if (ImGui::Button("Manage Collections..."))
                _collectionsOpen = true;
            sameLineIfFits("Manage Library Folders...");
            if (ImGui::Button("Manage Library Folders..."))
                _libraryFoldersOpen = true;
            ImGui::SeparatorText("Library Transfer");
            ImGui::BeginDisabled(libraryBusy());
            if (ImGui::Button("Export Library..."))
                pickMaintenance(Pick::kExportLibrary);
            sameLineIfFits("Import Library...");
            if (ImGui::Button("Import Library..."))
                pickMaintenance(Pick::kImportLibrary);
            ImGui::EndDisabled();
            endPage();
        }
        if (beginPage("Launcher")) {
            drawAppearanceSettings();
            drawDesktopSettings();
            ImGui::TextWrapped("Use Tab or controller navigation to move between controls; activate Start to launch.");
            endPage();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

void Launcher::startUpdateCheck(bool manual) {
    if (_updateRunning)
        return;
    _updateRunning = true;
    _updateSuccess = false;
    _updateManual = manual;
    _updateCancel = false;
    _updateDone = false;
    try {
        _updateThread = std::thread([this] {
            try {
                _updateResult = desktop::checkUpdates(_updateAvailable, _updateSuccess, &_updateCancel);
            } catch (const std::exception &e) {
                _updateAvailable = false;
                _updateSuccess = false;
                _updateResult = e.what();
            } catch (...) {
                _updateAvailable = false;
                _updateSuccess = false;
                _updateResult = "Update check failed unexpectedly.";
            }
            _updateDone = true;
        });
    } catch (const std::exception &e) {
        _updateResult = e.what();
        _updateAvailable = false;
        _updateDone = true;
        finishUpdateCheck();
    }
}

void Launcher::finishUpdateCheck() {
    if (!_updateDone)
        return;
    if (_updateThread.joinable())
        _updateThread.join();
    _updateDone = false;
    _updateRunning = false;
    _updateMessage = _updateResult;
    _updateNotice = _updateManual || _updateAvailable;
    const auto now =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    desktop::recordUpdateCheck(_config, now, _updateMessage, _updateSuccess);
    if (Error err = _config.save())
        _status = "Could not save update history: " + err.message;
}

bool Launcher::saveSetting(const std::string &section, const std::string &key,
                           const std::optional<std::string> &value) {
    const bool had = _config.has(section, key);
    const auto old = _config.get(section, key);
    if (value)
        _config.set(section, key, *value);
    else
        _config.unset(section, key);
    if (Error err = _config.save()) {
        if (had)
            _config.set(section, key, old);
        else
            _config.unset(section, key);
        _status = "Not saved: " + err.message;
        return false;
    }
    return true;
}

void Launcher::drawSystemInformation() {
    if (!_systemInfoOpen)
        return;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    if (beginWindow("System Information", &_systemInfoOpen, WindowSize::kLarge)) {
        if (ImGui::Button("Copy"))
            SDL_SetClipboardText(sysinfo::text(_systemInfo).c_str());
        ImGui::SameLine();
        // Controllers and displays come and go while the launcher is open.
        if (ImGui::Button("Refresh"))
            _systemInfo = sysinfo::gather(_sys.renderer(), _libraryDir.parent_path());
        ImGui::SameLine();
        if (ImGui::Button("Save Diagnostic Report"))
            saveDiagnosticReport({});
        if (ImGui::BeginChild("system_info", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
            for (const auto &section : _systemInfo) {
                ImGui::SeparatorText(section.title.c_str());
                if (ImGui::BeginTable(section.title.c_str(), 2, ImGuiTableFlags_SizingStretchProp)) {
                    ImGui::TableSetupColumn("##label", ImGuiTableColumnFlags_WidthFixed, 150 * scale);
                    ImGui::TableSetupColumn("##value", ImGuiTableColumnFlags_WidthStretch);
                    for (const auto &[label, value] : section.fields) {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::TextDisabled("%s", label.c_str());
                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextWrapped("%s", value.c_str());
                    }
                    ImGui::EndTable();
                }
            }
        }
        ImGui::EndChild();
    }
    ImGui::End();
}

void Launcher::applyAppearance() {
    auto &style = ImGui::GetStyle();
    style = ImGuiStyle{};
    const bool light = _theme == "light" || (_theme == "system" && SDL_GetSystemTheme() == SDL_SYSTEM_THEME_LIGHT);
    if (light)
        ImGui::StyleColorsLight(&style);
    else
        ImGui::StyleColorsDark(&style);
    if (_theme == "custom") {
        auto color = [](const float *rgb, float alpha = 1.0f) { return ImVec4(rgb[0], rgb[1], rgb[2], alpha); };
        auto &c = style.Colors;
        c[ImGuiCol_WindowBg] = color(_customBackground);
        c[ImGuiCol_ChildBg] = c[ImGuiCol_PopupBg] = color(_customPanel);
        c[ImGuiCol_Text] = color(_customText);
        c[ImGuiCol_TextDisabled] = color(_customText, 0.5f);
        c[ImGuiCol_Button] = color(_customButton);
        c[ImGuiCol_ButtonHovered] = color(_customAccent, 0.85f);
        c[ImGuiCol_ButtonActive] = color(_customAccent);
        c[ImGuiCol_Header] = color(_customSelection);
        c[ImGuiCol_HeaderHovered] = color(_customSelection, 0.8f);
        c[ImGuiCol_HeaderActive] = color(_customAccent);
        c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = color(_customAccent);
        c[ImGuiCol_FrameBg] = color(_customPanel);
        c[ImGuiCol_FrameBgHovered] = color(_customSelection, 0.7f);
        c[ImGuiCol_FrameBgActive] = color(_customSelection);
        c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = color(_customPanel);
        c[ImGuiCol_SeparatorHovered] = c[ImGuiCol_SeparatorActive] = color(_customAccent);
    }
    style.WindowRounding = 6;
    style.ChildRounding = 4;
    style.FrameRounding = 4;
    style.PopupRounding = 5;
    style.GrabRounding = 3;
    style.ScrollbarRounding = 5;
    style.ItemSpacing = ImVec2(8, 6);
    style.FramePadding = ImVec2(8, 5);
    const float scale = _dpiScale * _interfaceScale;
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
}

void Launcher::drawAppearanceSettings() {
    ImGui::SeparatorText("Appearance");
    bool changed = false;
    const std::pair<const char *, const char *> themes[] = {
        {"Dark", "dark"}, {"Light", "light"}, {"System", "system"}, {"Custom", "custom"}};
    const char *themeShown = _theme.c_str();
    for (const auto &[label, value] : themes)
        if (_theme == value)
            themeShown = label;
    labelRow("Theme");
    if (ImGui::BeginCombo("##theme", themeShown)) {
        for (const auto &[label, value] : themes)
            if (ImGui::Selectable(label, _theme == value)) {
                _theme = value;
                changed = true;
            }
        ImGui::EndCombo();
    }
    const std::pair<const char *, float *> palette[] = {
        {"accent", _customAccent}, {"background", _customBackground}, {"text", _customText},
        {"panel", _customPanel},   {"selection", _customSelection},   {"button", _customButton}};
    if (_theme == "custom") {
        // In the palette's order; the palette's keys name the saved values.
        const char *names[] = {"Accent", "Background", "Text", "Panel", "Selection", "Button"};
        for (size_t i = 0; i < std::size(palette); ++i) {
            labelRow(names[i]);
            changed |= ImGui::ColorEdit3((std::string("##") + palette[i].first).c_str(), palette[i].second);
        }
        const float ratio =
            std::min({layout::contrast(_customText, _customBackground), layout::contrast(_customText, _customPanel),
                      layout::contrast(_customText, _customButton), layout::contrast(_customText, _customSelection)});
        ImGui::Text("Minimum text contrast: %.2f:1", ratio);
        if (ratio < 4.5f)
            ImGui::TextWrapped("Some custom colours may be difficult to read. Aim for at least 4.5:1 contrast.");
        if (ImGui::Button("Reset Custom Colours")) {
            const float defaults[][3] = {{.26f, .52f, .85f}, {.08f, .09f, .11f}, {.94f, .94f, .94f},
                                         {.12f, .13f, .16f}, {.19f, .36f, .62f}, {.20f, .30f, .45f}};
            for (size_t i = 0; i < 6; ++i)
                std::copy_n(defaults[i], 3, palette[i].second);
            changed = true;
        }
    }
    int percent = static_cast<int>(_interfaceScale * 100 + 0.5f);
    labelRow("Interface Scale");
    if (ImGui::SliderInt("##interfacescale", &percent, 75, 200, "%d%%")) {
        _interfaceScale = percent / 100.0f;
        changed = true;
    }
    ImGui::TextWrapped("Interface scale is relative to display DPI and does not change game resolution.");
    if (ImGui::Button("Reset Interface Scale")) {
        _interfaceScale = 1.0f;
        changed = true;
    }
    if (ImGui::Button("Reset Sidebar Width")) {
        _sidebarWidth = 240.0f;
        changed = true;
    }
    if (changed) {
        _appearanceDirty = true;
        const auto section = Config::kGlobalSection;
        _config.set(section, "launcher_theme", _theme);
        _config.set(section, "interface_scale", std::to_string(_interfaceScale));
        _config.set(section, "sidebar_width", std::to_string(_sidebarWidth));
        for (const auto &[key, rgb] : palette)
            for (int i = 0; i < 3; ++i)
                _config.set(section, std::string("theme_") + key + "_" + std::to_string(i), std::to_string(rgb[i]));
        if (Error err = _config.save())
            _status = err.message;
    }
    if (ImGui::Checkbox("Minimise Launcher to System Tray", &_minimizeToTray)) {
        _config.set(Config::kGlobalSection, "minimize_to_tray", _minimizeToTray ? "1" : "0");
        if (Error err = _config.save())
            _status = err.message;
    }
}

void Launcher::rememberLauncherWindow() {
    const auto flags = SDL_GetWindowFlags(_sys.window());
    if (_trayHidden || (flags & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIDDEN)))
        return;
    _windowMaximized = (flags & SDL_WINDOW_MAXIMIZED) != 0;
    if (_windowMaximized)
        return;
    int w = 0;
    int h = 0;
    int x = 0;
    int y = 0;
    if (SDL_GetWindowSize(_sys.window(), &w, &h) && w > 0 && h > 0) {
        _windowW = w;
        _windowH = h;
    }
    if (SDL_GetWindowPosition(_sys.window(), &x, &y)) {
        _windowX = x;
        _windowY = y;
        _windowPositionValid = true;
    }
}

void Launcher::restoreLauncherWindow() {
    SDL_RestoreWindow(_sys.window());
    SDL_Rect bounds{};
    SDL_DisplayID display = SDL_GetPrimaryDisplay();
    if (_windowPositionValid) {
        SDL_Point point{_windowX + std::max(0, _windowW / 2), _windowY + std::max(0, _windowH / 2)};
        const auto candidate = SDL_GetDisplayForPoint(&point);
        if (candidate)
            display = candidate;
    }
    if (_windowW > 0 && _windowH > 0 && SDL_GetDisplayUsableBounds(display, &bounds)) {
        const int w = std::min(std::max(320, _windowW), bounds.w);
        const int h = std::min(std::max(240, _windowH), bounds.h);
        SDL_SetWindowSize(_sys.window(), w, h);
        if (_windowPositionValid)
            SDL_SetWindowPosition(_sys.window(), std::clamp(_windowX, bounds.x, bounds.x + bounds.w - w),
                                  std::clamp(_windowY, bounds.y, bounds.y + bounds.h - h));
    }
    if (_windowMaximized)
        SDL_MaximizeWindow(_sys.window());
    SDL_SyncWindow(_sys.window());
}

void Launcher::saveLauncherSession() {
    const auto section = Config::kGlobalSection;
    _config.set(section, "last_selected", _lastSelected);
    _config.set(section, "launcher_w", std::to_string(_windowW));
    _config.set(section, "launcher_h", std::to_string(_windowH));
    _config.set(section, "launcher_x", std::to_string(_windowX));
    _config.set(section, "launcher_y", std::to_string(_windowY));
    _config.set(section, "launcher_position_valid", _windowPositionValid ? "1" : "0");
    _config.set(section, "launcher_maximized", _windowMaximized ? "1" : "0");
    _config.set(section, "sidebar_width", std::to_string(_sidebarWidth));
    if (Error err = _config.save())
        _status = err.message;
}

bool Launcher::hideToTray() {
    if (_trayHidden)
        return true;
    // Do not hide the only way to cancel an ongoing file operation.
    if (libraryBusy() || _portableRestartRequired || _importPlan)
        return false;
    SDL_Surface *icon = SDL_CreateSurface(24, 24, SDL_PIXELFORMAT_RGBA32);
    if (icon) {
        SDL_FillSurfaceRect(icon, nullptr, SDL_MapSurfaceRGBA(icon, 35, 79, 140, 255));
        SDL_Rect stem{6, 5, 3, 14};
        SDL_Rect arm{9, 5, 8, 3};
        SDL_Rect leg{9, 11, 8, 3};
        const auto white = SDL_MapSurfaceRGBA(icon, 255, 255, 255, 255);
        SDL_FillSurfaceRect(icon, &stem, white);
        SDL_FillSurfaceRect(icon, &arm, white);
        SDL_FillSurfaceRect(icon, &leg, white);
    }
    _tray = SDL_CreateTray(icon, "Reluva");
    if (icon)
        SDL_DestroySurface(icon);
    if (!_tray) {
        _status = "System tray unavailable; using normal minimisation.";
        return false;
    }
    auto *menu = SDL_CreateTrayMenu(_tray);
    auto *restore = menu ? SDL_InsertTrayEntryAt(menu, -1, "Restore Reluva", SDL_TRAYENTRY_BUTTON) : nullptr;
    auto *quit = menu ? SDL_InsertTrayEntryAt(menu, -1, "Quit", SDL_TRAYENTRY_BUTTON) : nullptr;
    if (!restore || !quit) {
        destroyTray();
        _status = "System tray menu unavailable; using normal minimisation.";
        return false;
    }
    SDL_SetTrayEntryCallback(
        restore, [](void *data, SDL_TrayEntry *) { static_cast<Launcher *>(data)->_trayRestore = true; }, this);
    SDL_SetTrayEntryCallback(
        quit, [](void *data, SDL_TrayEntry *) { static_cast<Launcher *>(data)->_trayQuit = true; }, this);
    if (!SDL_HideWindow(_sys.window())) {
        destroyTray();
        return false;
    }
    _trayHidden = true;
    saveLauncherSession();
    return true;
}

void Launcher::destroyTray() {
    if (_tray) {
        SDL_DestroyTray(_tray);
        _tray = nullptr;
    }
    _trayHidden = false;
}

void Launcher::drawDesktopSettings() {
    ImGui::SeparatorText("Desktop and Updates");
    bool portable = desktop::portableMode();
    ImGui::BeginDisabled(_portableRestartRequired || libraryBusy());
    if (ImGui::Checkbox("Portable Mode (Restart Required)", &portable)) {
        if (portable && !_portableAtStartup)
            _portableChoiceOpen = true;
        else {
            const auto err = desktop::setPortableMode(portable);
            _status = err ? err.message : "Restart Reluva to switch data directories. Existing data was not moved.";
            if (!err)
                _portableRestartRequired = true;
        }
    }
    ImGui::EndDisabled();
    if (portable != _portableAtStartup)
        ImGui::TextWrapped("Restart required. Current session continues using its original data directory.");
    if (kDeveloperKeys) {
        bool developer = developerMode();
        if (ImGui::Checkbox("Developer Mode", &developer)) {
            if (saveSetting(Config::kGlobalSection, "developer_mode", developer ? "1" : "0"))
                setDeveloperMode(developer);
            // Engines list their Developer: settings only in developer mode.
            _listOptions.clear();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("The games' debug keys and each game's Developer: settings. In builds for developers "
                              "only.");
    }
    ImGui::Text("Version: %s", desktop::version());
    ImGui::SameLine();
    if (ImGui::SmallButton("System Information...")) {
        _systemInfo = sysinfo::gather(_sys.renderer(), _libraryDir.parent_path());
        _systemInfoOpen = true;
    }
    bool updates = _config.get(Config::kGlobalSection, "check_updates", "1") == "1";
    ImGui::BeginDisabled(!desktop::updateCheckAvailable());
    if (ImGui::Checkbox("Automatically Check for Updates", &updates)) {
        saveSetting(Config::kGlobalSection, "check_updates", updates ? "1" : "0");
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(_updateRunning || !desktop::updateCheckAvailable());
    if (ImGui::Button("Check for Updates"))
        startUpdateCheck(true);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("View Releases"))
        SDL_OpenURL("https://github.com/Eldricos/Reluva3D/releases");
    if (_updateRunning)
        ImGui::TextDisabled("Checking...");
    else if (!desktop::updateCheckAvailable())
        ImGui::TextWrapped("%s", desktop::updateCheckMissing());
    else {
        const auto last =
            _updateMessage.empty() ? _config.get(Config::kGlobalSection, "update_check_result") : _updateMessage;
        if (!last.empty())
            ImGui::TextWrapped("Last check: %s", last.c_str());
        ImGui::TextDisabled("Automatic checks: daily; retry after one hour on failure.");
    }
    bool presence = _config.get(Config::kGlobalSection, "discord_presence", "0") == "1" && discord::available();
    ImGui::BeginDisabled(!discord::available());
    if (ImGui::Checkbox("Discord Rich Presence", &presence)) {
        saveSetting(Config::kGlobalSection, "discord_presence", presence ? "1" : "0");
    }
    ImGui::EndDisabled();
    if (!discord::available())
        ImGui::TextWrapped("%s", discord::missing());
    else {
        ImGui::TextWrapped("Shares the game title with the local Discord client while playing.");
        if (presence)
            ImGui::TextWrapped("%s", discord::statusText());
        ImGui::BeginDisabled(!presence);
        bool showTitle = _config.get(Config::kGlobalSection, "discord_title", "1") == "1";
        if (ImGui::Checkbox("Show Game Title", &showTitle)) {
            saveSetting(Config::kGlobalSection, "discord_title", showTitle ? "1" : "0");
        }
        bool elapsed = _config.get(Config::kGlobalSection, "discord_elapsed", "1") == "1";
        if (ImGui::Checkbox("Show Elapsed Play Time", &elapsed)) {
            saveSetting(Config::kGlobalSection, "discord_elapsed", elapsed ? "1" : "0");
        }
        ImGui::EndDisabled();
    }
}

} // namespace reluva
