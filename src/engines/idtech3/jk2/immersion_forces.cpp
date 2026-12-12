// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/jk2/immersion_forces.h"

#include "common/fs.h"
#include "engines/idtech3/formats/lexer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace reluva::idtech3::jk2 {

namespace {

// The channels' names (0x4fe244).
constexpr const char *kChannelNames[ImmersionForces::kChannels] = {
    "FF_CHANNEL_WEAPON", "FF_CHANNEL_MENU",  "FF_CHANNEL_TOUCH", "FF_CHANNEL_DAMAGE",
    "FF_CHANNEL_BODY",   "FF_CHANNEL_FORCE", "FF_CHANNEL_FOOT"};

// A number at a token's start, as the original's "%d" reads "2.fff".
bool leadingInteger(std::string_view token, int &out) {
    return std::sscanf(std::string(token).c_str(), "%d", &out) == 1;
}

std::vector<std::string> pathParts(const std::string &path) {
    std::vector<std::string> parts;
    std::stringstream in(path);
    for (std::string part; std::getline(in, part, '/');)
        parts.push_back(part);
    return parts;
}

// A force as the device is given it: the project's levels (0..10000)
// times its gain, its microseconds in milliseconds.
GamepadEffect gamepadEffect(const IfrFile::Periodic &p) {
    GamepadEffect e;
    e.wave = GamepadEffect::Wave(p.wave);
    const float gain = float(std::clamp(p.gain, 0, 10000)) / 10000.0f;
    auto level = [&](int32_t v) { return std::clamp(float(v) / 10000.0f * gain, 0.0f, 1.0f); };
    e.magnitude = level(p.magnitude);
    e.offset = std::clamp(float(p.offset) / 10000.0f, -1.0f, 1.0f) * gain;
    e.phase = uint16_t(((p.phase % 36000) + 36000) % 36000);
    e.periodMs = uint32_t(std::max<int64_t>(1, std::llround(double(uint32_t(p.period)) / 1000.0)));
    e.lengthMs = uint32_t(p.duration) == 0xffffffffu ? -1 : int32_t(uint32_t(p.duration) / 1000);
    e.delayMs = uint32_t(p.startDelay) / 1000;
    e.direction = p.direction;
    e.attackLevel = level(p.attackLevel);
    e.attackMs = uint32_t(p.attackTime) / 1000;
    e.fadeLevel = level(p.fadeLevel);
    e.fadeMs = uint32_t(p.fadeTime) / 1000;
    return e;
}

} // namespace

ImmersionForces::ImmersionForces(System &sys, CvarStore &cvars, const SearchSet &files,
                                 std::function<void(const std::string &)> print, std::function<uint64_t()> clock)
    : _sys(sys), _cvars(cvars), _files(files), _print(std::move(print)), _clock(std::move(clock)) {
}

ImmersionForces::~ImmersionForces() {
    shutDown();
}

void ImmersionForces::start() {
    // CL_InitFF (0x4b1220).
    _cvars.create("use_ff", "1", CvarStore::kArchive);
    if (_cvars.integer("use_ff") == 0 || !init(false))
        shutDown();
}

bool ImmersionForces::init(bool keepHandles) {
    // FF_Init (0x4b18e0) and the system's own (0x4c24b0).
    _commands = true;
    if (!_running) {
        _cvars.create("use_ff", "1", CvarStore::kArchive);
        _cvars.create("ff_ensureShake", "1", CvarStore::kTemp);
        _cvars.create("ff_developer", "0", CvarStore::kTemp);
        _cvars.create("ff_channels", "0,0;1,0;2,0;3,0;4,0;5,0", CvarStore::kArchive);
        _cvars.create("ff_delay", "40", CvarStore::kArchive);
    }
    // Starting again keeps each handle's number: their names registered
    // again in order.
    std::vector<std::pair<std::string, int32_t>> saved;
    if (_running && keepHandles)
        for (size_t i = 1; i < _handles.size(); ++i)
            saved.emplace_back(_handles[i].name, _handles[i].channel);
    for (auto &[key, e] : _loaded)
        dropEffects(*e);
    _loaded.clear();
    _projects.clear();
    _handles.assign(1, Handle{});
    _failed.clear();
    _running = false;
    _shake = 0;
    _defaults.clear();
    _sets.clear();
    _order.clear();
    _channelOn.fill(false);

    std::vector<uint8_t> config;
    if (_files.read("fffx/fffx.cfg", config) || !parseConfig(std::string(config.begin(), config.end())))
        return false;
    // The devices, each with its set (0x4bdeb0): here the controller alone.
    _print("Feedback devices:\n");
    GamepadState pad;
    if (_sys.readGamepad(pad) && pad.forceFeedback) {
        _deviceName = pad.name;
        chooseSet(pad);
        _print("0) " + _deviceName + "\n");
    }
    if (_order.empty())
        return false;
    parseChannels(_cvars.string("ff_channels"));
    _running = true;
    if (!saved.empty()) {
        for (const auto &[name, channel] : saved)
            registerOn(name, channel);
    } else {
        _shake = registerOn("fffx/player/shake", 4);
    }
    return true;
}

void ImmersionForces::shutDown() {
    // FF_Shutdown (0x4b19b0).
    _commands = false;
    _plays.clear();
    _loopsAsked.clear();
    _loops.clear();
    _running = false;
    for (auto &[key, e] : _loaded)
        dropEffects(*e);
    _loaded.clear();
    _projects.clear();
    _handles.clear();
    _failed.clear();
    _shake = 0;
    _order.clear();
    _defaults.clear();
    _sets.clear();
}

bool ImmersionForces::parseConfig(const std::string &text) {
    // fffx.cfg (0x4b61a0): ffdefaults and ffsets blocks; anything else
    // fails it all. Errors are shown with ff_developer.
    Lexer lex(text);
    auto fail = [&](const std::string &why, std::string_view token) {
        if (_cvars.integer("ff_developer")) {
            std::istringstream lines(text);
            std::string line;
            for (int i = 0; i < lex.line() && std::getline(lines, line);)
                ++i;
            const size_t at = line.find(token);
            const int column = int(at == std::string::npos ? 0 : at) + 1;
            char caret[16];
            std::snprintf(caret, sizeof caret, "%*c", column, '^');
            _print("Parse error: " + why + "\n" + line + "\n" + caret + "\n");
        }
        return false;
    };
    auto expect = [&](std::string_view what) {
        const auto t = lex.next();
        return t && *t == what;
    };
    while (const auto top = lex.next()) {
        if (*top == "ffdefaults") {
            if (!expect("{"))
                return fail("", *top);
            for (auto t = lex.next(); t && *t != "}"; t = lex.next()) {
                int tech = 0;
                if (!leadingInteger(*t, tech))
                    return fail("TechType fields should begin with integers", *t);
                for (const auto &d : _defaults)
                    if (d.first == tech)
                        return fail("Redefinition of TechType index", *t);
                if (!expect("{"))
                    return false;
                std::map<int, std::string> types;
                for (auto u = lex.next(); u && *u != "}"; u = lex.next()) {
                    int type = 0;
                    if (!leadingInteger(*u, type))
                        return fail("DeviceType field should begin with an integer", *u);
                    if (types.count(type))
                        return fail("Redefinition of DeviceType index", *u);
                    const auto set = lex.next();
                    if (!set)
                        return false;
                    types[type] = std::string(*set);
                }
                _defaults.emplace_back(tech, std::move(types));
            }
        } else if (*top == "ffsets") {
            if (!expect("{"))
                return false;
            for (auto name = lex.next(); name && *name != "}"; name = lex.next()) {
                Set &set = _sets[std::string(*name)];
                if (!expect("{"))
                    return false;
                for (auto key = lex.next(); key && *key != "}"; key = lex.next()) {
                    std::vector<std::string> *list = *key == "includes"  ? &set.includes
                                                     : *key == "devices" ? &set.devices
                                                                         : nullptr;
                    if (!list)
                        return fail("Invalid set parameter. Should be 'includes' or 'devices'", *key);
                    if (!expect("{"))
                        return false;
                    for (auto item = lex.next(); item && *item != "}"; item = lex.next())
                        list->emplace_back(*item);
                }
            }
        } else {
            return false;
        }
    }
    return true;
}

void ImmersionForces::chooseSet(const GamepadState &pad) {
    // 0x4b7010: the set naming the product, the last such by name; else
    // the first technology the device has all of whose table has its kind.
    // A controller's kind as IFC's: one that only rumbles taken as
    // vibration ("ihd", 4), else full force feedback (2); a joystick 2, a
    // wheel 3, a pad 4 *(inferred)*.
    std::string chosen;
    for (const auto &[name, set] : _sets)
        if (std::find(set.devices.begin(), set.devices.end(), pad.name) != set.devices.end())
            chosen = name;
    if (chosen.empty()) {
        const int tech = pad.rumbleOnly ? 4 : 2;
        const int type = pad.joystick ? 2 : pad.wheel ? 3 : 4;
        for (const auto &[t, types] : _defaults)
            if ((tech & t) == t)
                if (const auto it = types.find(type); it != types.end()) {
                    chosen = it->second;
                    break;
                }
    }
    if (chosen.empty())
        return;
    // Then what it includes, depth first, each once.
    std::function<void(const std::string &)> add = [&](const std::string &name) {
        if (std::find(_order.begin(), _order.end(), name) != _order.end())
            return;
        _order.push_back(name);
        if (const auto it = _sets.find(name); it != _sets.end())
            for (const std::string &included : it->second.includes)
                add(included);
    };
    add(chosen);
}

void ImmersionForces::parseChannels(const std::string &text) {
    // 0x4b5230: "channel,device[,device...]" groups split by ';'. With one
    // device, a channel is on if it names device 0.
    std::stringstream groups(text);
    for (std::string group; std::getline(groups, group, ';');) {
        std::stringstream fields(group);
        std::string field;
        if (!std::getline(fields, field, ','))
            continue;
        int channel = -1;
        if (!leadingInteger(field, channel) || channel < 0 || channel >= kChannels)
            continue;
        while (std::getline(fields, field, ',')) {
            int device = -1;
            if (leadingInteger(field, device) && device == 0)
                _channelOn[size_t(channel)] = true;
        }
    }
}

ImmersionForces::Loaded *ImmersionForces::find(const std::string &name) {
    // FFSet::Register (0x4ba0c0), each set in order: the folders the name
    // shares with the set's left off; then from its last '/' back, the
    // part before as the project (.ifr added) and the rest as the effect.
    for (const std::string &set : _order) {
        std::vector<std::string> parts = pathParts(name);
        const std::vector<std::string> setParts = pathParts(set);
        size_t shared = 0;
        while (shared < parts.size() && shared < setParts.size() &&
               fs::toLower(parts[shared]) == fs::toLower(setParts[shared]))
            ++shared;
        parts.erase(parts.begin(), parts.begin() + long(shared));
        for (size_t split = parts.size(); split-- > 1;) {
            std::string file;
            std::string effect;
            for (size_t i = 0; i < parts.size(); ++i)
                (i < split ? file : effect) += (i == 0 || i == split ? "" : "/") + parts[i];
            if (file.size() < 4 || fs::toLower(file.substr(file.size() - 4)) != ".ifr")
                file += ".ifr";
            const std::string path = set + "/" + file;
            auto project = _projects.find(path);
            if (project == _projects.end()) {
                // Read once; a missing or bad one is remembered as such.
                std::vector<uint8_t> data;
                std::optional<IfrFile> ifr;
                if (!_files.read(path, data)) {
                    ifr.emplace();
                    if (!parseIfr(data, *ifr)) {
                        ifr.reset();
                        if (_cvars.integer("ff_developer"))
                            _print("...Corrupt or invalid file: " + path + "\n");
                    } else if (_cvars.integer("ff_developer")) {
                        _print("...Adding file \"" + path + "\"\n");
                    }
                }
                project = _projects.emplace(path, std::move(ifr)).first;
            }
            if (!project->second)
                continue;
            const IfrFile::Effect *found = project->second->find(effect);
            if (!found)
                continue;
            const std::string key = path + "/" + effect;
            auto &loaded = _loaded[key];
            if (!loaded) {
                loaded = std::make_unique<Loaded>();
                loaded->key = key;
                loaded->parts = found->parts;
                // ChangeStartDelay(ff_delay) as a compound's: the earliest
                // part waits that long, the rest as they did after it. The
                // library takes microseconds.
                if (!loaded->parts.empty()) {
                    int32_t earliest = loaded->parts[0].startDelay;
                    for (const IfrFile::Periodic &p : loaded->parts)
                        earliest = std::min(earliest, p.startDelay);
                    for (IfrFile::Periodic &p : loaded->parts)
                        p.startDelay += _cvars.integer("ff_delay") - earliest;
                }
                makeEffects(*loaded);
            }
            return loaded.get();
        }
    }
    return nullptr;
}

int32_t ImmersionForces::registerEffect(const std::string &name, int32_t channel) {
    // Call 39 (0x4b1b00).
    if (!_running || _cvars.integer("use_ff") == 0 || name.empty())
        return 0;
    return registerOn(name, channel);
}

int32_t ImmersionForces::registerOn(const std::string &name, int32_t channel) {
    // 0x4b1b30: found, the handle with the same channel and effects; not
    // found, the one that failed with the name before, whatever its
    // channel. Either way a new one otherwise.
    if (channel < 0 || channel >= kChannels)
        channel = kChannels;
    Loaded *found = _channelOn[size_t(channel)] ? find(name) : nullptr;
    if (found) {
        for (size_t i = 1; i < _handles.size(); ++i)
            if (_handles[i].channel == channel && _handles[i].effects.size() == 1 && _handles[i].effects[0] == found)
                return int32_t(i);
        _handles.push_back({name, channel, {found}});
        return int32_t(_handles.size() - 1);
    }
    if (const auto it = _failed.find(name); it != _failed.end())
        return it->second;
    _handles.push_back({name, channel, {}});
    const auto number = int32_t(_handles.size() - 1);
    _failed[name] = number;
    return number;
}

size_t ImmersionForces::handleEffects(int32_t h) const {
    return handle(h).effects.size();
}

const ImmersionForces::Handle &ImmersionForces::handle(int32_t h) const {
    static const Handle kNone;
    return h > 0 && size_t(h) < _handles.size() ? _handles[size_t(h)] : kNone;
}

bool ImmersionForces::makeEffects(Loaded &e) {
    bool ok = true;
    for (const IfrFile::Periodic &p : e.parts) {
        e.ids.push_back(_sys.addGamepadEffect(gamepadEffect(p)));
        ok &= e.ids.back() >= 0;
    }
    return ok;
}

void ImmersionForces::dropEffects(Loaded &e) {
    for (const int id : e.ids)
        if (id >= 0)
            _sys.removeGamepadEffect(id);
    e.ids.clear();
}

bool ImmersionForces::startEffect(Loaded &e) {
    // 0x4bd5ca: not until its earliest part's start delay has passed since
    // it last started, the delay's microseconds counted as the clock's
    // milliseconds *(inferred)*; then each part, as many times as the
    // project says. (The original's clock is the time since Windows
    // started, so its first start always passes.)
    if (e.parts.empty())
        return false;
    int32_t earliest = e.parts[0].startDelay;
    for (const IfrFile::Periodic &p : e.parts)
        earliest = std::min(earliest, p.startDelay);
    const uint64_t now = _clock();
    if (e.lastStart && *e.lastStart + uint64_t(std::max(earliest, 0)) >= now)
        return false;
    e.lastStart = now;
    bool ok = true;
    for (size_t i = 0; i < e.parts.size(); ++i) {
        const int32_t iterations = e.parts[i].iterations;
        if (e.ids[i] < 0) {
            ok = false;
            continue;
        }
        _sys.playGamepadEffect(e.ids[i], iterations < 0 ? 0 : uint32_t(std::max(iterations, 1)));
    }
    return ok;
}

bool ImmersionForces::effectPlaying(const Loaded &e) {
    return std::any_of(e.ids.begin(), e.ids.end(), [&](int id) { return id >= 0 && _sys.gamepadEffectPlaying(id); });
}

bool ImmersionForces::playHandle(int32_t h, bool ensure) {
    // FF_Play (0x4b1e50) and the ensuring kind (0x4bd690): all started,
    // or with ensure, nothing if they're all playing still.
    if (!_running || _cvars.integer("use_ff") == 0)
        return false;
    const Handle &hd = handle(h);
    if (hd.effects.empty())
        return false;
    if (ensure && std::all_of(hd.effects.begin(), hd.effects.end(), [&](Loaded *e) { return effectPlaying(*e); }))
        return true;
    bool ok = true;
    for (Loaded *e : hd.effects)
        ok &= startEffect(*e);
    return ok;
}

bool ImmersionForces::stopHandle(int32_t h) {
    if (!_running || _cvars.integer("use_ff") == 0)
        return false;
    const Handle &hd = handle(h);
    for (Loaded *e : hd.effects)
        for (const int id : e->ids)
            if (id >= 0)
                _sys.stopGamepadEffect(id);
    return !hd.effects.empty();
}

bool ImmersionForces::stopEverything() {
    // 0x4be070: every effect of every project loaded.
    if (!_running || _cvars.integer("use_ff") == 0)
        return false;
    for (auto &[key, e] : _loaded)
        for (const int id : e->ids)
            if (id >= 0)
                _sys.stopGamepadEffect(id);
    return true;
}

void ImmersionForces::developer(const std::string &call, const std::string &what, bool quoted, bool ok) {
    if (!_cvars.integer("ff_developer"))
        return;
    _print(call + ": " + (quoted ? "\"" + what + "\"" : what) + " [" + (ok ? "SUCCEEDED" : "FAILED") + "]\n");
}

void ImmersionForces::play(int32_t h, int32_t clientNum) {
    // Call 35 (0x4b1280): queued for the frame's end.
    if (clientNum == 0 || clientNum == -2)
        ++_plays[h];
}

void ImmersionForces::stop(int32_t h, int32_t clientNum) {
    // Call 36 (0x4b12a0, FF_Stop 0x4b1f80): at once.
    if (clientNum != 0 && clientNum != -2)
        return;
    const bool ok = stopHandle(h);
    developer("FF_Stop", handle(h).name, true, ok);
}

void ImmersionForces::stopAll() {
    // Call 37 (FF_StopAll, 0x4b1f10).
    const bool ok = stopEverything();
    if (_cvars.integer("ff_developer"))
        _print(std::string("FF_StopAll [") + (ok ? "SUCCEEDED" : "FAILED") + "]\n");
}

void ImmersionForces::loop(int32_t h, int32_t clientNum) {
    // Call 40 (0x4b12c0): wanted this frame.
    if (clientNum == 0 || clientNum == -2)
        _loopsAsked.insert(h);
}

void ImmersionForces::playMenuForce(const std::string &name) {
    // The menus' (0x4a4390, 0x4a4380): the menu channel, no player check.
    if (const int32_t h = registerEffect(name, 1))
        ++_plays[h];
}

void ImmersionForces::shake(int32_t intensity, int32_t duration) {
    // Call 38, FF_Shake (0x4b2040): the shake effect's duration and gain
    // set (as a compound's: each part moved by the change to its longest
    // and strongest, the envelope's times in step), then played. The
    // library reads the duration in microseconds, so the client game's
    // milliseconds make it that many microseconds.
    bool ok = _running && _cvars.integer("use_ff") != 0;
    if (ok) {
        for (Loaded *e : handle(_shake).effects) {
            uint32_t longest = 0;
            uint32_t strongest = 0;
            for (const IfrFile::Periodic &p : e->parts) {
                longest = std::max(longest, uint32_t(p.duration));
                strongest = std::max(strongest, uint32_t(p.gain));
            }
            for (IfrFile::Periodic &p : e->parts) {
                const uint32_t current = uint32_t(p.duration);
                p.duration = int32_t(current + (uint32_t(duration) - longest));
                if (current != 0) {
                    const float scale = float(uint32_t(duration)) / float(current);
                    p.attackTime = int32_t(uint32_t(float(uint32_t(p.attackTime)) * scale));
                    p.fadeTime = int32_t(uint32_t(float(uint32_t(p.fadeTime)) * scale));
                }
                p.gain = int32_t(uint32_t(p.gain) + (uint32_t(intensity) - strongest));
            }
            dropEffects(*e);
            makeEffects(*e);
        }
        ok = playHandle(_shake, _cvars.integer("ff_ensureShake") != 0);
    }
    developer("FF_Shake", "intensity=" + std::to_string(intensity) + ", duration=" + std::to_string(duration), false,
              ok);
}

void ImmersionForces::update() {
    // FF_Update (0x4bf1b0): the plays asked for, each once (0x4bf440);
    // the loops not asked for this frame stopped, the new ones started
    // (0x4bf1e0), marked as playing whether they started or not.
    for (const auto &[h, count] : _plays)
        if (count > 0 && h != 0) {
            const bool ok = playHandle(h, false);
            developer("FF_Play", handle(h).name, true, ok);
        }
    _plays.clear();
    for (auto it = _loops.begin(); it != _loops.end();) {
        if (!_loopsAsked.count(it->first)) {
            stopHandle(it->first);
            it = _loops.erase(it);
        } else {
            ++it;
        }
    }
    for (const int32_t h : _loopsAsked) {
        bool &playing = _loops[h];
        if (!playing) {
            playHandle(h, false);
            playing = true;
        }
    }
    _loopsAsked.clear();
}

bool ImmersionForces::command(const std::vector<std::string> &w) {
    if (w.empty())
        return false;
    const std::string cmd = fs::toLower(w[0]);
    if (cmd == "ff_restart") {
        // 0x408f00: started again keeping the handles' numbers; with
        // nothing running the original restarts the video, which starts
        // force feedback afresh: here, that part alone.
        if (_running) {
            if (!init(true))
                shutDown();
        } else {
            start();
        }
        return true;
    }
    if (!_commands)
        return false;
    if (cmd == "ff_stopall") {
        _print(stopEverything() ? "stopping all effects\n" : "failed to stop all effects\n");
        return true;
    }
    if (cmd != "ff_info")
        return false;
    // 0x4b21d0.
    const bool dev = _cvars.integer("ff_developer") != 0;
    const std::string usage = dev ? "Usage: ff_info [devices] [channels] [order] [files] [effects]\n"
                                  : "Usage: ff_info [devices] [channels]\n";
    if (w.size() < 2) {
        _print(usage);
        return true;
    }
    std::vector<std::string> invalid;
    for (size_t i = 1; i < w.size(); ++i) {
        const std::string arg = fs::toLower(w[i]);
        if (arg == "devices") {
            _print("[initialized devices]\n");
            if (_running)
                _print("0) " + _deviceName + "\n");
        } else if (arg == "channels") {
            _print("[available channels]\n");
            for (int c = 0; c < kChannels; ++c)
                _print(std::to_string(c) + ") " + kChannelNames[c] +
                       "  devices:" + (_running && _channelOn[size_t(c)] ? " 0" : "") + "\n");
        } else if (arg == "effects") {
            if (!dev)
                continue;
            _print("[registered effects]\n");
            if (_running)
                _print(_deviceName + "...\n");
            char line[512];
            for (size_t h = 1; h < _handles.size(); ++h)
                for (const Loaded *e : _handles[h].effects) {
                    std::snprintf(line, sizeof line, "%3d) \"%s\" channel=%d\n", int(h), e->key.c_str(),
                                  _handles[h].channel);
                    _print(line);
                }
            _print("Failed Registrants...\n");
            for (const auto &[name, h] : _failed) {
                std::snprintf(line, sizeof line, "%3d) \"%s\" channel=%d\n", int(h), name.c_str(),
                              _handles[size_t(h)].channel);
                _print(line);
            }
        } else {
            invalid.push_back(w[i]);
        }
    }
    if (!invalid.empty()) {
        std::string text = "invalid parameters:";
        for (const std::string &arg : invalid)
            text += " " + arg;
        _print(text + "\n" + usage);
    }
    return true;
}

} // namespace reluva::idtech3::jk2
