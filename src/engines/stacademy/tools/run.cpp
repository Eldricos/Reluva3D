// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool stacademy run: the game played as the engine plays it
// (host/player.h), with no window, by a script, on a clock of its own: the
// program's time is counted from the instructions it runs, so a script does
// the same however fast this machine is
// (docs/engines/stacademy/systems/running.md).

#include "audio/mixer.h"
#include "backends/networking/sockets/socket_net.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/stacademy/host/command_keys.h"
#include "engines/stacademy/host/game_process.h"
#include "engines/stacademy/host/player.h"
#include "image/image.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::stacademy;

constexpr int kRate = 22050;
// About what a Pentium of 1997 ran.
constexpr uint64_t kInstructionsPerMs = 100000;

constexpr const char *kPadName = "Gamepad";

constexpr const char *kUsage = "usage: \"reluva-tool help stacademy run\" says how\n";

struct KeyName {
    const char *name;
    uint32_t key;
};
constexpr KeyName kKeyNames[] = {
    {"return", key::kReturn},
    {"escape", key::kEscape},
    {"space", key::kSpace},
    {"tab", key::kTab},
    {"up", key::kUp},
    {"down", key::kDown},
    {"left", key::kLeft},
    {"right", key::kRight},
    {"insert", key::kInsert},
    {"backspace", key::kBackspace},
    {"delete", key::kDelete},
    {"home", key::kHome},
    {"end", key::kEnd},
    {"pageup", key::kPageUp},
    {"pagedown", key::kPageDown},
    {"shift", key::kLShift},
    {"ctrl", key::kLCtrl},
    {"alt", key::kLAlt},
    {"kp+", key::kKpPlus},
    {"kp-", key::kKpMinus},
    {"kp*", key::kKpMultiply},
    {"kp/", key::kKpDivide},
    {"kpenter", key::kKpEnter},
    {"kp.", key::kKpPeriod},
};

// A key by its name above, "f1" to "f12", "kp0" to "kp9", or its character; 0 for none.
uint32_t keyNamed(const std::string &name) {
    for (const KeyName &k : kKeyNames)
        if (name == k.name)
            return k.key;
    if (name.size() == 1)
        return uint32_t(uint8_t(name[0] >= 'A' && name[0] <= 'Z' ? name[0] - 'A' + 'a' : name[0]));
    if (name.size() > 1 && name[0] == 'f')
        if (const int n = std::atoi(name.c_str() + 1); n >= 1 && n <= 12)
            return key::kF1 + uint32_t(n - 1);
    if (name.size() == 3 && name.compare(0, 2, "kp") == 0 && name[2] >= '0' && name[2] <= '9')
        return key::kKp0 + uint32_t(name[2] - '0');
    return 0;
}

// 16-bit stereo samples at kRate as a WAVE file.
std::vector<uint8_t> waveFile(const std::vector<int16_t> &samples) {
    std::vector<uint8_t> out;
    const auto text = [&out](const char *s) { out.insert(out.end(), s, s + 4); };
    const auto put = [&out](uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i)
            out.push_back(uint8_t(v >> (8 * i)));
    };
    const auto bytes = uint32_t(samples.size() * 2);
    text("RIFF");
    put(36 + bytes, 4);
    text("WAVE");
    text("fmt ");
    put(16, 4);
    put(1, 2); // PCM
    put(2, 2);
    put(kRate, 4);
    put(kRate * 4, 4);
    put(4, 2);
    put(16, 2);
    text("data");
    put(bytes, 4);
    for (const int16_t v : samples)
        put(uint16_t(v), 2);
    return out;
}

Event keyEvent(uint32_t key, bool down) {
    Event ev;
    ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    ev.key = key;
    return ev;
}

Event buttonEvent(MouseButton button, bool down) {
    Event ev;
    ev.type = down ? EventType::kMouseDown : EventType::kMouseUp;
    ev.button = button;
    return ev;
}

Event moveEvent(float x, float y) {
    Event ev;
    ev.type = EventType::kMouseMove;
    ev.moveX = x;
    ev.moveY = y;
    return ev;
}

// The script's lines, read as they're asked for; or, `live`, by a thread of
// their own, so that the game goes on while the next is waited for.
class Lines {
public:
    enum class Next { kLine, kNoneYet, kEnd };

    Lines(std::istream &in, bool live) : _in(in), _live(live) {
        if (!live)
            return;
        // Left to end with the tool: it may be waiting for a line then.
        std::thread([queue = _queue, &in] {
            std::string line;
            while (std::getline(in, line)) {
                std::lock_guard<std::mutex> lock(queue->mutex);
                queue->lines.push_back(line);
            }
            std::lock_guard<std::mutex> lock(queue->mutex);
            queue->ended = true;
        }).detach();
    }
    Next next(std::string &line) {
        if (!_live)
            return std::getline(_in, line) ? Next::kLine : Next::kEnd;
        std::lock_guard<std::mutex> lock(_queue->mutex);
        if (_queue->lines.empty())
            return _queue->ended ? Next::kEnd : Next::kNoneYet;
        line = std::move(_queue->lines.front());
        _queue->lines.pop_front();
        return Next::kLine;
    }

private:
    struct Queue {
        std::mutex mutex;
        std::deque<std::string> lines;
        bool ended = false;
    };
    std::istream &_in;
    bool _live;
    std::shared_ptr<Queue> _queue = std::make_shared<Queue>();
};

// A script played: each line is a wait in the program's seconds, then what
// to do. A line is read when its turn comes, so what to do next can be
// chosen from the pictures when the script is typed or piped.
class Script {
public:
    Script(Lines &in, Player &player, CommandKeys &keys, std::string shots)
        : _in(in), _player(player), _keys(keys), _shots(std::move(shots)) {}

    // Does what's due at the program's `ms`. False once the script is over.
    bool turn(uint32_t ms, const Picture &picture, GameProcess *game) {
        _keys.update(_player);
        while (true) {
            while (!_actions.empty() && _actions.front().at <= ms) {
                if (_actions.front().isEvent)
                    give(_actions.front().event);
                else
                    command(_actions.front().words, ms, picture, game);
                _actions.pop_front();
            }
            if (!_actions.empty())
                return !_failed;
            if (_failed || !readLine(ms))
                return false;
            if (_actions.empty())
                return true;
        }
    }
    bool failed() const { return _failed; }

private:
    struct Action {
        uint32_t at = 0;
        bool isEvent = false;
        Event event;
        std::vector<std::string> words;
    };

    void give(Event event) {
        if (event.key == key::kLShift)
            _shift = event.type == EventType::kKeyDown;
        event.mods = _shift ? keymod::kShift : 0;
        if (!_keys.event(event, _player))
            _player.input(event);
    }

    void add(const Event &event, uint32_t after) {
        _end += after;
        _actions.push_back({_end, true, event, {}});
    }

    bool fail(const std::string &why) {
        std::fprintf(stderr, "%s\n", why.c_str());
        _failed = true;
        return false;
    }

    bool readLine(uint32_t ms) {
        std::string line;
        std::vector<std::string> words;
        while (words.empty()) {
            const Lines::Next next = _in.next(line);
            if (next == Lines::Next::kNoneYet) {
                _end = ms;
                return true;
            }
            if (next == Lines::Next::kEnd)
                return false;
            std::istringstream in(line.substr(0, line.find('#')));
            for (std::string w; in >> w;)
                words.push_back(w);
        }
        _end = std::max(_end, ms) + uint32_t(std::atof(words[0].c_str()) * 1000);
        words.erase(words.begin());
        if (words.empty())
            words.emplace_back("wait");
        return plan(words, line);
    }

    // A line's actions, with the time a hand would take between them.
    bool plan(const std::vector<std::string> &words, const std::string &line) {
        const std::string &what = words[0];
        const auto number = [&](size_t i) { return i < words.size() ? float(std::atof(words[i].c_str())) : 0.0f; };
        if (what == "key" || what == "down" || what == "up") {
            const uint32_t key = words.size() > 1 ? keyNamed(words[1]) : 0;
            if (!key)
                return fail("no such key: " + line);
            if (what != "up")
                add(keyEvent(key, true), 0);
            if (what != "down")
                add(keyEvent(key, false), what == "key" ? 100 : 0);
        } else if (what == "type") {
            for (size_t i = 1; i < words.size(); ++i)
                for (char c : (i > 1 ? " " : "") + words[i]) {
                    const uint32_t key = keyNamed(std::string(1, c));
                    add(keyEvent(key, true), 50);
                    add(keyEvent(key, false), 50);
                }
        } else if (what == "by") {
            add(moveEvent(number(1), number(2)), 0);
        } else if (what == "move" || what == "click" || what == "rightclick") {
            // The program only hears movement: its pointer is sent to its
            // top left corner first, and from there.
            if (words.size() > 2) {
                add(moveEvent(-4000, -4000), 0);
                add(moveEvent(number(1), number(2)), 200);
            }
            const MouseButton button = what == "click" ? MouseButton::kLeft : MouseButton::kRight;
            if (what != "move") {
                add(buttonEvent(button, true), 300);
                add(buttonEvent(button, false), 150);
            }
        } else if (what == "pad") {
            _actions.push_back({_end, false, {}, words});
        } else if (what == "press" || what == "release") {
            add(buttonEvent(MouseButton::kLeft, what == "press"), 0);
        } else if (what == "shot" || what == "peek" || what == "say" || what == "calls" || what == "wait") {
            _actions.push_back({_end, false, {}, words});
        } else {
            return fail("unknown command: " + line);
        }
        return true;
    }

    void command(const std::vector<std::string> &words, uint32_t ms, const Picture &picture, GameProcess *game) {
        const double seconds = ms / 1000.0;
        if (words[0] == "shot") {
            image::Image shot;
            shot.w = picture.width;
            shot.h = picture.height;
            shot.rgba.reserve(picture.pixels.size() * 4);
            for (const uint32_t v : picture.pixels)
                shot.rgba.insert(shot.rgba.end(), {uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v), 255});
            const std::string name = words.size() > 1 ? words[1] : std::to_string(ms);
            const auto file = std::filesystem::path(_shots) / (name + ".png");
            if (!writeFile(file, image::encodePng(shot)))
                fail("can't write " + file.string());
            std::printf("%.2f saved %s, %d x %d\n", seconds, name.c_str(), picture.width, picture.height);
        } else if (words[0] == "peek" && game && words.size() > 1) {
            const uint32_t address = uint32_t(std::strtoul(words[1].c_str(), nullptr, 16));
            const uint32_t count = words.size() > 2 ? uint32_t(std::atoi(words[2].c_str())) : 1;
            std::printf("%.2f %08x:", seconds, address);
            for (uint32_t i = 0; i < count && game->cpu().valid(address + 4 * i, 4); ++i)
                std::printf(" %08x", game->cpu().read32(address + 4 * i));
            std::printf("\n");
        } else if (words[0] == "pad") {
            GamepadState pad;
            pad.name = kPadName;
            for (size_t i = 1; i < words.size() && i < 3; ++i)
                pad.axes[i - 1] = float(std::atof(words[i].c_str()));
            if (words.size() > 3)
                pad.buttons = uint32_t(std::strtoul(words[3].c_str(), nullptr, 16));
            _keys.controller(0, &pad, _player);
            _player.gamepad(0, &pad);
        } else if (words[0] == "calls" && game) {
            auto left = std::make_shared<int>(words.size() > 1 ? std::atoi(words[1].c_str()) : 100);
            const std::string wanted = words.size() > 2 ? words[2] : "";
            game->cpu().nativeTrace = [left, game, wanted](x86::Cpu &, const std::string &name) {
                if (*left <= 0 || name.find(wanted) == std::string::npos)
                    return;
                --*left;
                std::printf("%.3f [call] %s\n", game->process().milliseconds() / 1000.0, name.c_str());
            };
        } else if (words[0] == "say") {
            std::printf("%.2f", seconds);
            for (size_t i = 1; i < words.size(); ++i)
                std::printf(" %s", words[i].c_str());
            std::printf(", CD %d in the drive\n", game ? game->discInDrive() : 0);
        }
    }

    Lines &_in;
    Player &_player;
    CommandKeys &_keys;
    std::string _shots;
    std::deque<Action> _actions;
    uint32_t _end = 0; // when the last action read is due
    bool _shift = false;
    bool _failed = false;
};

int cmdRun(int argc, char **argv) {
    if (argc < 4) {
        std::fputs(kUsage, stderr);
        return 2;
    }
    std::string program = kProgram;
    std::string saveDir;
    std::string shots = ".";
    std::string wavFile;
    std::string log;
    bool files = false;
    bool messages = false;
    bool pad = false;
    uint64_t speed = kInstructionsPerMs;
    int framesPerSecond = 60;
    int resumeSlot = -1;
    x86::Winsock::Options network;
    std::map<std::string, std::string> settings;
    for (int a = 4; a < argc; ++a) {
        const std::string arg = argv[a];
        if (arg == "-files") {
            files = true;
        } else if (arg == "-messages") {
            messages = true;
        } else if (arg == "-pad") {
            pad = true;
        } else if (arg == "-net") {
            network.sockets = net::systemSockets();
        } else if (arg == "-realtime") {
            speed = 0;
        } else if (a + 1 == argc) {
            std::fputs(kUsage, stderr);
            return 2;
        } else if (arg == "-program") {
            program = argv[++a];
        } else if (arg == "-save") {
            saveDir = argv[++a];
        } else if (arg == "-shots") {
            shots = argv[++a];
        } else if (arg == "-wav") {
            wavFile = argv[++a];
        } else if (arg == "-log") {
            log = argv[++a];
        } else if (arg == "-fps") {
            framesPerSecond = std::atoi(argv[++a]);
        } else if (arg == "-continue") {
            resumeSlot = std::atoi(argv[++a]);
        } else if (arg == "-bind") {
            const std::string binding = argv[++a];
            const size_t equals = binding.find('=');
            if (equals == std::string::npos) {
                std::fputs(kUsage, stderr);
                return 2;
            }
            settings["binding.bridge." + binding.substr(0, equals)] = binding.substr(equals + 1);
        } else if (arg == "-netlog") {
            network.log = argv[++a];
        } else if (arg == "-netdrop") {
            char *end = nullptr;
            network.drop = uint32_t(std::strtoul(argv[++a], &end, 10));
            if (*end == ':')
                network.dropFrom = uint32_t(std::strtoul(end + 1, nullptr, 10));
        } else if (arg == "-netaddr" || arg == "-broadcast") {
            net::Address address;
            if (!net::parseAddress(argv[++a], 0, address)) {
                std::fprintf(stderr, "not an address: %s\n", argv[a]);
                return 2;
            }
            if (arg == "-netaddr")
                network.address = address.ip;
            else
                network.broadcastTo.push_back(address.ip);
        } else if (arg == "-speed") {
            speed = std::max<uint64_t>(1, std::strtoull(argv[++a], nullptr, 0));
        } else {
            std::fprintf(stderr, "unknown option %s\n", arg.c_str());
            return 2;
        }
    }
    if (!log.empty() && !std::freopen(log.c_str(), "w", stdout)) {
        std::fprintf(stderr, "can't write %s\n", log.c_str());
        return 1;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    std::ifstream file;
    const std::string scriptName = argv[3];
    if (scriptName != "-") {
        file.open(scriptName);
        if (!file) {
            std::fprintf(stderr, "can't read %s\n", scriptName.c_str());
            return 1;
        }
    }

    audio::Mixer mixer(kRate);
    std::vector<int16_t> sound;
    uint64_t mixed = 0;
    int loudest = 0;
    GameProcess *game = nullptr;
    Player player(argv[2], saveDir, &mixer);
    CommandKeys keys(settings);
    Lines lines(scriptName == "-" ? std::cin : file, speed == 0);
    Script script(lines, player, keys, shots);
    player.setProgram(program);
    player.setTakenCommands(keys.taken());
    player.setFrameRate(framesPerSecond);
    if (resumeSlot >= 0)
        player.setResumeSlot(resumeSlot);
    if (speed)
        player.setFixedClock(speed);
    player.setNetwork(network);
    std::atomic<uint32_t> programMs{0};
    player.setSetup([&](GameProcess &g) {
        game = &g;
        g.process().output = [](const std::string &text) { std::printf("[program] %s\n", text.c_str()); };
        if (messages)
            g.message = [&g](const std::string &text) {
                std::printf("%.2f [message] %s%s", g.process().milliseconds() / 1000.0, text.c_str(),
                            text.ends_with('\n') ? "" : "\n");
            };
        if (files)
            g.process().fileOpened = [&g](const std::string &path, bool found) {
                std::printf("%.2f [file] %s%s\n", g.process().milliseconds() / 1000.0, path.c_str(),
                            found ? "" : " (not found)");
            };
    });
    player.setOnTurn([&](uint32_t ms, const Picture &picture) {
        programMs = ms;
        // The sound, mixed as the program's time goes by.
        const uint64_t due = uint64_t(ms) * kRate / 1000;
        if (due > mixed) {
            std::vector<int16_t> part(size_t(due - mixed) * 2);
            mixer.mix(part.data(), int(due - mixed));
            mixed = due;
            for (const int16_t v : part)
                loudest = std::max(loudest, std::abs(int(v)));
            if (!wavFile.empty())
                sound.insert(sound.end(), part.begin(), part.end());
        }
        return script.turn(ms, picture, game);
    });
    // There from the start, when the program looks for one.
    if (pad) {
        GamepadState centred;
        centred.name = kPadName;
        player.gamepad(0, &centred);
    }
    player.start();
    bool ended = false;
    std::string error;
    while (!player.finished(ended, error))
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    std::printf("%s after %.2f s of the program's, loudest sample %d%s%s\n", ended ? "the game exited" : "stopped",
                programMs / 1000.0, loudest, error.empty() ? "" : ": ", error.c_str());
    if (!wavFile.empty() && !writeFile(wavFile, waveFile(sound))) {
        std::fprintf(stderr, "can't write %s\n", wavFile.c_str());
        return 1;
    }
    return error.empty() && !script.failed() ? 0 : 1;
}

const reluva::tool::Commands kCommands(
    "stacademy",
    {
        {"run",
         "<game folder> <script, or - for standard input> [-save folder] [-shots folder] [-wav file] "
         "[-log file] [-files] [-messages] [-pad] [-speed instructions-per-ms] [-fps frames] [-program sfad3d.exe] "
         "[-bind action=input]... [-continue slot] [-realtime] [-net] [-netaddr address] "
         "[-broadcast address]... [-netlog file] [-netdrop every-nth[:from-ms]]",
         "play the game by a script, with no window, saving pictures and sound: each line is a wait in "
         "seconds, then click x y, rightclick x y, move x y, by dx dy, press, release, key name, down name, "
         "up name, type text, shot name, pad x y [buttons in hex], peek address count, calls count [name], "
         "say text or wait",
         cmdRun},
    });

} // namespace
