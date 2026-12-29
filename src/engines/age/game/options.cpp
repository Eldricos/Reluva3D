// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/game/options.h"

#include "audio/mixer.h"
#include "common/events.h"
#include "common/config.h"
#include "common/log.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <chrono>
#include <iterator>
#include <system_error>
#include <sstream>

namespace reluva::age {

namespace {

GameOptions &current() {
    static GameOptions options;
    return options;
}

// Each control's name in mmlang.dll (the Customize Controls list), and
// its keys by default: the game's, as its help file lists them ("Driving
// with a Keyboard"). The chat's key isn't listed there; Y is Reluva's.
struct ControlInfo {
    uint32_t stringId;
    const char *name;
    uint32_t first;
    uint32_t second;
};
constexpr ControlInfo kInfo[kControls] = {
    {280, "Throttle", key::kUp, 0},
    {281, "Brakes", key::kDown, 0},
    {283, "Steer Left", key::kLeft, 0},
    {284, "Steer Right", key::kRight, 0},
    {307, "Handbrake", key::kSpace, 0},
    {279, "Horn", key::kReturn, 0},
    {291, "Shift Up", 'a', 0},
    {292, "Shift Down", 'z', 0},
    {293, "Reverse", 'r', 0},
    {278, "Transmission", 't', 0},
    {276, "Change Camera", 'c', 0},
    {299, "Map Zoom", 'e', 0},
    {298, "Full Screen Map", 'q', 0},
    {296, "Map Toggle", key::kTab, 0},
    {297, "HUD Toggle", 'h', 0},
    {305, "Rear View Mirror", key::kBackspace, 0},
    {294, "Next Checkpoint", 's', 0},
    {295, "Prev. Checkpoint", 'x', 0},
    {277, "Thrill Cam", 'v', 0},
    {286, "Look Left", key::kKp0 + 4, 0},
    {285, "Look Right", key::kKp0 + 6, 0},
    {287, "Look Back", key::kKp0 + 2, 0},
    {288, "Look Forward", key::kKp0 + 8, 0},
    {289, "Wide Angle", 'w', 0},
    {290, "Dashboard On/Off", 'd', 0},
    {300, "Rotating Map", 'f', 0},
    {301, "Toggle CD Player", '2', 0},
    {302, "Start/Stop CD", '3', 0},
    {304, "Prev. CD Track", '4', 0},
    {303, "Next CD Track", '5', 0},
    {306, "Camera Pan", 0, 0}, // no key in the help's tables
    {308, "Opponent Position", 'i', 0},
    {309, "Enter Chat Msg", 'y', 0},
};

const char *const kControlNames[kControls] = {
    "throttle",     "brakes",   "left",      "right",    "handbrake",   "horn", "shiftup",   "shiftdown", "reverse",
    "transmission", "camera",   "mapzoom",   "fullmap",  "maptoggle",   "hud",  "mirror",    "nextcheck", "prevcheck",
    "thrill",       "lookleft", "lookright", "lookback", "lookforward", "wide", "dashboard", "rotatemap", "cd",
    "cdplay",       "cdprev",   "cdnext",    "pan",      "opponent",    "chat"};

bool readOptionsBytes(const std::filesystem::path &path, bool &exists, std::string &bytes) {
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(path, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return false;
    exists = std::filesystem::exists(status);
    bytes.clear();
    if (!exists)
        return true;
    if (!std::filesystem::is_regular_file(status))
        return false;
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    bytes.assign(std::istreambuf_iterator<char>(in), {});
    return !in.bad();
}

float number(const std::string &s, float lo, float hi) {
    return std::clamp(std::strtof(s.c_str(), nullptr), lo, hi);
}

} // namespace

uint32_t controlStringId(Control c) {
    return kInfo[int(c)].stringId;
}
const char *controlFallbackName(Control c) {
    return kInfo[int(c)].name;
}

std::string keyName(uint32_t k, const GameStrings &strings) {
    switch (k) {
    case 0:
        return "-";
    case key::kUp:
        return strings.say("Up");
    case key::kDown:
        return strings.say("Down");
    case key::kLeft:
        return strings.say("Left");
    case key::kRight:
        return strings.say("Right");
    case key::kSpace:
        return strings.say("Space");
    case key::kReturn:
        return strings.say("Enter");
    case key::kTab:
        return strings.say("Tab");
    case key::kBackspace:
        return strings.say("Backspace");
    case key::kInsert:
        return strings.say("Insert");
    case key::kDelete:
        return strings.say("Delete");
    case key::kHome:
        return strings.say("Home");
    case key::kEnd:
        return strings.say("End");
    case key::kPageUp:
        return strings.say("Page Up");
    case key::kPageDown:
        return strings.say("Page Down");
    case key::kLShift:
        return strings.say("Left Shift");
    case key::kRShift:
        return strings.say("Right Shift");
    case key::kLCtrl:
        return strings.say("Left Ctrl");
    case key::kRCtrl:
        return strings.say("Right Ctrl");
    case key::kLAlt:
        return strings.say("Left Alt");
    case key::kRAlt:
        return strings.say("Right Alt");
    case key::kKpEnter:
        return strings.say("Keypad Enter");
    case key::kKpPeriod:
        return strings.say("Keypad .");
    default:
        break;
    }
    if (k >= key::kF1 && k < key::kF1 + 12)
        return "F" + std::to_string(k - key::kF1 + 1);
    if (k >= key::kKp0 && k < key::kKp0 + 10)
        return strings.say("Keypad %1", {std::to_string(k - key::kKp0)});
    if (k > 32 && k < 127)
        return std::string(1, char(std::toupper(int(k))));
    return strings.say("Key %1", {std::to_string(k)});
}

namespace {

// Canonical shared tokens only. Exclude function keys, Escape, keypad and
// modifiers until their native shortcut and event semantics are verified.
std::string controlToken(uint32_t code) {
    if (code >= 'a' && code <= 'z')
        return "key:" + std::string(1, char(code - 'a' + 'A'));
    if (code >= '0' && code <= '9')
        return "key:" + std::string(1, char(code));
    switch (code) {
    case key::kUp:
        return "key:UpArrow";
    case key::kDown:
        return "key:DownArrow";
    case key::kLeft:
        return "key:LeftArrow";
    case key::kRight:
        return "key:RightArrow";
    case key::kSpace:
        return "key:Space";
    case key::kReturn:
        return "key:Enter";
    case key::kTab:
        return "key:Tab";
    case key::kBackspace:
        return "key:Backspace";
    default:
        return {};
    }
}

} // namespace

bool readControlBindings(const GameOptions &options, Control control, std::vector<std::string> &tokens) {
    if (int(control) < 0 || int(control) >= kControls)
        return false;
    const auto &slots = options.keys[size_t(control)];
    // A second-slot-only binding cannot round-trip through a compact list.
    if ((!slots[0] && slots[1]) || (slots[0] && slots[0] == slots[1]))
        return false;
    std::vector<std::string> translated;
    for (const auto code : slots) {
        if (!code)
            continue;
        auto token = controlToken(code);
        if (token.empty())
            return false;
        translated.push_back(token);
    }
    tokens = std::move(translated);
    return true;
}

bool replaceControlBindings(GameOptions &options, Control control, const std::vector<std::string> &tokens) {
    std::vector<std::string> previous;
    if (!readControlBindings(options, control, previous) || tokens.size() > 2)
        return false;
    std::array<uint32_t, 2> slots{};
    for (size_t i = 0; i < tokens.size(); ++i) {
        uint32_t code = 0;
        for (uint32_t candidate :
             {key::kUp, key::kDown, key::kLeft, key::kRight, key::kSpace, key::kReturn, key::kTab, key::kBackspace})
            if (controlToken(candidate) == tokens[i])
                code = candidate;
        for (uint32_t candidate = '0'; candidate <= 'z'; ++candidate)
            if (!controlToken(candidate).empty() && controlToken(candidate) == tokens[i])
                code = candidate;
        if (!code || (i && slots[0] == code) || options.otherWith(code, control) != Control::kCount)
            return false;
        slots[i] = code;
    }
    options.keys[size_t(control)] = slots;
    return true;
}

bool replaceControlBindingBatch(GameOptions &options, const std::map<Control, std::vector<std::string>> &changes) {
    auto staged = options;
    // Validate all original slots before clearing any participating control.
    for (const auto &[control, tokens] : changes) {
        std::vector<std::string> previous;
        if (!readControlBindings(options, control, previous) || tokens.size() > 2)
            return false;
        staged.keys[size_t(control)] = {};
    }
    // Unchanged controls retain ownership, including opaque native keys.
    for (const auto &[control, tokens] : changes)
        if (!replaceControlBindings(staged, control, tokens))
            return false;
    options.keys = staged.keys;
    return true;
}

const std::array<Resolution, 5> &resolutions() {
    static const std::array<Resolution, 5> kR{{{640, 480}, {800, 600}, {1024, 768}, {1280, 960}, {1600, 1200}}};
    return kR;
}

void GameOptions::resetAudio() {
    const GameOptions d;
    soundFx = d.soundFx;
    commentary = d.commentary;
    music = d.music;
    ambient = d.ambient;
    effectsVolume = d.effectsVolume;
    musicVolume = d.musicVolume;
    balance = d.balance;
}

void GameOptions::resetGraphics() {
    const GameOptions d;
    texturedSky = d.texturedSky;
    pedestrians = d.pedestrians;
    smartRendering = d.smartRendering;
    vehicleReflections = d.vehicleReflections;
    fullScreen = d.fullScreen;
    resolution = d.resolution;
    visibility = d.visibility;
    lightingQuality = d.lightingQuality;
    objectDetail = d.objectDetail;
    textureQuality = d.textureQuality;
    cloudShadows = d.cloudShadows;
}

void GameOptions::resetControls() {
    autoReverse = true;
    startInCar = false;
    forceFeedback = true;
    steering = 0.5f;
    controller = kGamePad;
    deadZone = 0.3f;
    for (int i = 0; i < kControls; ++i)
        keys[size_t(i)] = {kInfo[i].first, kInfo[i].second};
}

Control GameOptions::controlOf(uint32_t key) const {
    if (key == 0)
        return Control::kCount;
    for (int i = 0; i < kControls; ++i)
        if (keys[size_t(i)][0] == key || keys[size_t(i)][1] == key)
            return Control(i);
    return Control::kCount;
}

Control GameOptions::otherWith(uint32_t key, Control except) const {
    if (key == 0)
        return Control::kCount;
    for (int i = 0; i < kControls; ++i)
        if (Control(i) != except && (keys[size_t(i)][0] == key || keys[size_t(i)][1] == key))
            return Control(i);
    return Control::kCount;
}

std::string GameOptions::text() const {
    std::ostringstream o;
    o << "# Reluva's options for Midtown Madness 2\n";
    o << "soundfx " << soundFx << "\ncommentary " << commentary << "\nmusic " << music << "\nambient " << ambient
      << "\neffectsvolume " << effectsVolume << "\nmusicvolume " << musicVolume << "\nbalance " << balance << "\nsky "
      << texturedSky << "\npedestrians " << pedestrians << "\nsmartrendering " << smartRendering << "\nreflections "
      << vehicleReflections << "\nfullscreen " << fullScreen << "\nresolution " << resolution << "\nvisibility "
      << visibility << "\nlighting " << lightingQuality << "\nobjectdetail " << objectDetail << "\ntexturequality "
      << textureQuality << "\ncloudshadows " << cloudShadows << "\nautoreverse " << autoReverse << "\nforcefeedback "
      << forceFeedback << "\nstartincar " << startInCar << "\nsteering " << steering << "\ncontroller " << controller
      << "\ndeadzone " << deadZone << "\n";
    if (!meetingServer.empty())
        o << "meetingserver " << meetingServer << "\n";
    for (int i = 0; i < kControls; ++i)
        o << "key " << kControlNames[i] << " " << keys[size_t(i)][0] << " " << keys[size_t(i)][1] << "\n";
    return o.str();
}

Error GameOptions::parse(const std::string &text) {
    *this = GameOptions();
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream l(line);
        std::string name;
        std::string value;
        if (!(l >> name) || name[0] == '#' || !(l >> value))
            continue;
        const bool on = value == "1";
        if (name == "soundfx")
            soundFx = on;
        else if (name == "commentary")
            commentary = on;
        else if (name == "music")
            music = on;
        else if (name == "ambient")
            ambient = on;
        else if (name == "effectsvolume")
            effectsVolume = number(value, 0, 1);
        else if (name == "musicvolume")
            musicVolume = number(value, 0, 1);
        else if (name == "balance")
            balance = number(value, -1, 1);
        else if (name == "sky")
            texturedSky = on;
        else if (name == "pedestrians")
            pedestrians = on;
        else if (name == "smartrendering")
            smartRendering = on;
        else if (name == "reflections")
            vehicleReflections = on;
        else if (name == "fullscreen")
            fullScreen = on;
        else if (name == "resolution")
            resolution = int(number(value, 0, float(resolutions().size() - 1)));
        else if (name == "visibility")
            visibility = number(value, 0, 1);
        else if (name == "lighting")
            lightingQuality = number(value, 0, 1);
        else if (name == "objectdetail")
            objectDetail = int(number(value, 0, 3));
        else if (name == "texturequality")
            textureQuality = int(number(value, 0, 3));
        else if (name == "cloudshadows")
            cloudShadows = int(number(value, 0, 2));
        else if (name == "autoreverse")
            autoReverse = on;
        else if (name == "startincar")
            startInCar = on;
        else if (name == "forcefeedback")
            forceFeedback = on;
        else if (name == "steering")
            steering = number(value, 0, 1);
        else if (name == "controller")
            controller = int(number(value, 0, 3));
        else if (name == "deadzone")
            deadZone = number(value, 0, 1);
        else if (name == "meetingserver")
            meetingServer = value;
        else if (name == "key") {
            std::string second;
            l >> second;
            for (int i = 0; i < kControls; ++i)
                if (value == kControlNames[i])
                    keys[size_t(i)] = {uint32_t(std::strtoul(second.c_str(), nullptr, 10)), 0};
            uint32_t other = 0;
            if (l >> other)
                for (int i = 0; i < kControls; ++i)
                    if (value == kControlNames[i])
                        keys[size_t(i)][1] = other;
        }
    }
    return Error::success();
}

Error GameOptions::load(const std::filesystem::path &folder) {
    if (folder.empty())
        return Error::success();
    const auto path = folder / kFileName;
    bool exists = false;
    std::string bytes;
    if (!readOptionsBytes(path, exists, bytes)) {
        _observationValid = false;
        return Error::fail("Cannot read options: " + path.string());
    }
    if (Error err = parse(bytes))
        return err;
    _observedPath = path;
    _observedExists = exists;
    _observedBytes = std::move(bytes);
    _observationValid = true;
    return Error::success();
}

bool GameOptions::fileUnchanged(const std::filesystem::path &folder) const {
    if (folder.empty() || !_observationValid)
        return false;
    const auto path = folder / kFileName;
    bool exists = false;
    std::string bytes;
    return (_observedPath.empty() || _observedPath == path) && readOptionsBytes(path, exists, bytes) &&
           exists == _observedExists && bytes == _observedBytes;
}

bool GameOptions::bindingStorageSafe(const std::filesystem::path &folder) const {
    if (!fileUnchanged(folder))
        return false;
    // Binding transactions own only the keys, not unsaved options edits.
    // Exact serialization also rejects unknown lines and lossy parses.
    return text() == (_observedExists ? _observedBytes : GameOptions{}.text());
}

bool GameOptions::restoreBindingStorage(const std::filesystem::path &folder, const GameOptions &previous) {
    if (!bindingStorageSafe(folder) || !previous._observationValid ||
        (!previous._observedPath.empty() && previous._observedPath != folder / kFileName))
        return false;
    if (previous._observedExists) {
        auto staged = previous;
        staged._observedPath = _observedPath;
        staged._observedExists = _observedExists;
        staged._observedBytes = _observedBytes;
        if (staged.save(folder))
            return false;
    } else {
        std::error_code ec;
        if (!std::filesystem::remove(folder / kFileName, ec) || ec)
            return false;
    }
    *this = previous;
    return true;
}

OptionsBindingAdapter::OptionsBindingAdapter(GameOptions &options, std::filesystem::path folder,
                                             std::map<std::string, Control> controls)
    : _options(options), _folder(std::move(folder)), _controls(std::move(controls)) {
}

bool OptionsBindingAdapter::storageUnchanged() const {
    if (!_options.bindingStorageSafe(_folder))
        return false;
    std::set<Control> owners;
    for (const auto &[id, control] : _controls)
        if (id.empty() || int(control) < 0 || control >= Control::kCount || !owners.insert(control).second)
            return false;
    return true;
}

input::BindingSnapshot OptionsBindingAdapter::readBindings() const {
    input::BindingSnapshot snapshot;
    if (!storageUnchanged())
        return snapshot;
    for (const auto &[id, control] : _controls) {
        std::vector<std::string> tokens;
        if (readControlBindings(_options, control, tokens))
            snapshot.emplace(id, std::move(tokens));
    }
    return snapshot;
}

bool OptionsBindingAdapter::stage(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                                  GameOptions &staged) const {
    if (!storageUnchanged() || readBindings() != expected)
        return false;
    std::map<Control, std::vector<std::string>> batch;
    for (const auto &[id, tokens] : changes) {
        const auto it = _controls.find(id);
        if (it == _controls.end() || !expected.count(id) || !batch.emplace(it->second, tokens).second)
            return false;
    }
    staged = _options;
    return replaceControlBindingBatch(staged, batch);
}

bool OptionsBindingAdapter::canApplyBindings(const input::BindingSnapshot &expected,
                                             const input::BindingSnapshot &changes) const {
    GameOptions staged;
    return stage(expected, changes, staged);
}

bool OptionsBindingAdapter::applyBindings(const input::BindingSnapshot &expected,
                                          const input::BindingSnapshot &changes) {
    GameOptions staged;
    if (!stage(expected, changes, staged))
        return false;
    if (changes.empty())
        return true;
    if (_before || staged.save(_folder))
        return false;
    _before = _options;
    _written = staged;
    _options = std::move(staged);
    return true;
}

bool OptionsBindingAdapter::rollbackBindings(const input::BindingSnapshot &expected,
                                             const input::BindingSnapshot &previous) {
    if (!_before || !_written || !storageUnchanged() || readBindings() != expected ||
        _options.text() != _written->text())
        return false;
    for (const auto &[id, tokens] : previous) {
        const auto it = _controls.find(id);
        std::vector<std::string> original;
        if (it == _controls.end() || !readControlBindings(*_before, it->second, original) || original != tokens)
            return false;
    }
    if (!_options.restoreBindingStorage(_folder, *_before))
        return false;
    finishTransaction();
    return true;
}

void OptionsBindingAdapter::finishTransaction() {
    _before.reset();
    _written.reset();
}

input::BindingSyncResult synchronizeOptionsBindings(Config &config, const std::string &target, GameOptions &options,
                                                    const std::filesystem::path &folder,
                                                    const std::vector<input::Action> &actions,
                                                    const std::map<std::string, Control> &controls,
                                                    std::optional<input::BindingSyncAuthority> authority,
                                                    const input::BindingConflictResolution *review) {
    input::ConfigBindingAdapter launcher(config, target, actions);
    OptionsBindingAdapter native(options, folder, controls);
    std::set<std::string> invalid;
    auto baseline = launcher.readBaseline(invalid);
    if (!invalid.empty() || !launcher.storageUnchanged() || !native.storageUnchanged())
        return {};
    const auto launcherValues = launcher.readBindings();
    const auto nativeValues = native.readBindings();
    std::vector<input::Action> enrolled;
    for (const auto &action : actions) {
        const auto key = input::bindingKey(action);
        if (!authority) {
            if (baseline.count(key))
                enrolled.push_back(action);
        } else if (nativeValues.count(key) && launcherValues.count(key) &&
                   (*authority == input::BindingSyncAuthority::kNative || config.has(target, key))) {
            // Export only complete keyboard alternatives; never replace a
            // controller override by an implicit keyboard default.
            const auto &tokens = launcherValues.at(key);
            if (*authority == input::BindingSyncAuthority::kNative &&
                std::any_of(tokens.begin(), tokens.end(),
                            [](const std::string &token) { return !token.starts_with("key:"); }))
                continue;
            enrolled.push_back(action);
        }
    }
    if (enrolled.empty())
        return {};
    if (authority) {
        const auto selected = input::bindingAuthorityBaseline(enrolled, launcherValues, nativeValues, *authority);
        for (const auto &[key, tokens] : selected)
            baseline[key] = tokens;
    }
    if (review && !authority) {
        input::BindingSnapshot comparison;
        if (!input::bindingResolutionBaseline(enrolled, baseline, launcherValues, nativeValues, *review, comparison))
            return {};
        baseline = std::move(comparison);
    }
    input::BindingSyncCoordinator coordinator;
    return coordinator.synchronize(enrolled, baseline, launcher, native, {}, authority.has_value() || review);
}

Error GameOptions::save(const std::filesystem::path &folder) const {
    if (!fileUnchanged(folder))
        return Error::fail("Options unavailable or changed externally: " + folder.string());
    const auto path = folder / kFileName;
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    if (ec)
        return Error::fail("Cannot create options folder: " + folder.string());
    const auto staging =
        folder / ("options.tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!std::filesystem::create_directory(staging, ec))
        return Error::fail("Cannot reserve options staging directory");
    const auto temp = staging / kFileName;
    const auto bytes = text();
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out << bytes;
    out.close();
    if (!out || !fileUnchanged(folder)) {
        std::filesystem::remove(temp, ec);
        std::filesystem::remove(staging, ec);
        return Error::fail("Cannot stage options or file changed: " + path.string());
    }
    std::filesystem::rename(temp, path, ec);
    if (ec) {
        std::filesystem::remove(temp, ec);
        std::filesystem::remove(staging, ec);
        return Error::fail("Cannot replace options: " + path.string());
    }
    std::filesystem::remove(staging, ec);
    _observedPath = path;
    _observedExists = true;
    _observedBytes = bytes;
    return Error::success();
}

void applySoundOptions(const GameOptions &o, audio::Mixer *mixer) {
    if (!mixer)
        return;
    auto level = [](bool on, float v) { return on ? int(std::clamp(v, 0.0f, 1.0f) * audio::kMaxVolume) : 0; };
    mixer->setTypeVolume(audio::SoundType::kEffects, level(o.soundFx, o.effectsVolume));
    mixer->setTypeVolume(audio::SoundType::kMusic, level(o.music, o.musicVolume));
    mixer->setTypeVolume(audio::SoundType::kSpeech, level(o.commentary, 1));
    mixer->setBalance(int(o.balance * audio::kMaxPan));
}

GameOptions loadOptions(const std::filesystem::path &folder) {
    GameOptions o;
    if (Error err = o.load(folder))
        log::warning("%s", err.message.c_str());
    setCurrentOptions(o);
    return o;
}

void startOptionsFrom(const std::filesystem::path &own, const std::filesystem::path &shared) {
    std::error_code ec;
    if (own.empty() || shared.empty() || !std::filesystem::is_regular_file(shared / GameOptions::kFileName, ec))
        return;
    // Never over the profile's own; failing leaves the defaults, as a
    // first start does.
    std::filesystem::create_directories(own, ec);
    std::filesystem::copy_file(shared / GameOptions::kFileName, own / GameOptions::kFileName, ec);
}

const GameOptions &currentOptions() {
    return current();
}
void setCurrentOptions(const GameOptions &options) {
    current() = options;
}

} // namespace reluva::age
