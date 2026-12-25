// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's command that shows Test Drive's screens by a script, to
// compare with the original's own (tools/testdrive-re/screens.py).

#include "audio/pc_speaker.h"
#include "common/headless_system.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game/game.h"
#include "engines/testdrive/game_data.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::testdrive;

constexpr uint64_t kTickMillis = 10;

/** A key as events have it, but that a capital stands for its letter with Shift. */
struct Key {
    uint32_t key = 0;
    bool withControl = false;
};

/** What's done to the game, and when. */
struct Script {
    std::deque<std::pair<uint64_t, Key>> keys; ///< By their ticks.
    std::deque<StageEnd> drives;
    uint64_t until = 0;
};

std::optional<Key> keyByName(const std::string &name) {
    constexpr std::array<std::pair<std::string_view, Key>, 13> kKeys = {{{"up", {key::kUp}},
                                                                         {"down", {key::kDown}},
                                                                         {"left", {key::kLeft}},
                                                                         {"right", {key::kRight}},
                                                                         {"insert", {key::kInsert}},
                                                                         {"delete", {key::kDelete}},
                                                                         {"enter", {key::kReturn}},
                                                                         {"esc", {key::kEscape}},
                                                                         {"backspace", {key::kBackspace}},
                                                                         {"space", {key::kSpace}},
                                                                         {"pause", {'p', true}},
                                                                         {"sound-on", {'s', true}},
                                                                         {"sound-off", {'q', true}}}};
    for (const auto &[known, key] : kKeys)
        if (name == known)
            return key;
    return name.size() == 1 ? std::optional(Key{uint32_t(uint8_t(name[0]))}) : std::nullopt;
}

// "key <tick> <key>", "drive <end, over or left> <stretches> <steps>", "until <tick>".
bool readScript(const std::filesystem::path &path, Script &out) {
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        std::string name;
        if (what == "key") {
            uint64_t tick = 0;
            words >> tick >> name;
            const std::optional<Key> key = keyByName(name);
            if (!key)
                return false;
            out.keys.emplace_back(tick, *key);
        } else if (what == "drive") {
            StageEnd end;
            words >> name >> end.stretches >> end.steps;
            end.way = name == "end"    ? StageEnd::Way::kDone
                      : name == "over" ? StageEnd::Way::kGameOver
                                       : StageEnd::Way::kLeft;
            out.drives.push_back(end);
        } else if (what == "until") {
            words >> out.until;
        }
        if (words.fail())
            return false;
    }
    return out.until > 0;
}

/**
 * Types the script's keys, and prints when the picture changes and a
 * checksum of what it changes to, and when the speaker's note does.
 */
class ScriptSystem : public HeadlessSystem {
public:
    ScriptSystem(Script script, std::filesystem::path shots) : _script(std::move(script)), _shots(std::move(shots)) {}

    void close() { _script.until = 0; }

    void setPalette(const Color *colors, int start, int count) override {
        for (int i = 0; i < count; ++i)
            _colors[size_t(start + i) % _colors.size()] = colors[i];
    }
    void setTextInput(bool on) override { _isTyping = on; }
    void updateScreen(const Surface &screen) override {
        const uint32_t sum = crc32(screen.pixels.data(), screen.pixels.size());
        if (frames() > 0 && sum == _sum)
            return;
        HeadlessSystem::updateScreen(screen);
        _sum = sum;
        std::printf("%llu %08x\n", static_cast<unsigned long long>(tick()), sum);
        if (!_shots.empty())
            writeShot(screen);
    }
    void hear(const audio::SpeakerTone &tone) {
        const int note = tone.isOn ? tone.divisor : 0;
        if (note == _note)
            return;
        _note = note;
        std::printf("note %llu %s\n", static_cast<unsigned long long>(tick()),
                    note != 0 ? std::to_string(note).c_str() : "off");
    }
    bool pollEvent(Event &event) override {
        event = {};
        if (tick() >= _script.until) {
            event.type = EventType::kQuit;
            return true;
        }
        if (_script.keys.empty() || _script.keys.front().first > tick())
            return false;
        const auto [code, withControl] = _script.keys.front().second;
        _script.keys.pop_front();
        if (_isTyping && !withControl && code >= key::kSpace && code < key::kDelete) {
            event.type = EventType::kTextInput;
            event.text[0] = char(code);
        } else {
            event.type = EventType::kKeyDown;
            event.key = code;
            event.mods = withControl ? keymod::kCtrl : 0;
        }
        return true;
    }

private:
    uint64_t tick() const { return getMillis() / kTickMillis; }
    void writeShot(const Surface &screen) const {
        image::Image picture{Display::kWidth, Display::kHeight, {}};
        for (const uint8_t pixel : screen.pixels) {
            const Color color = _colors[pixel % _colors.size()];
            picture.rgba.insert(picture.rgba.end(), {color.r, color.g, color.b, 255});
        }
        char name[32];
        std::snprintf(name, sizeof name, "%06llu.png", static_cast<unsigned long long>(tick()));
        const std::vector<uint8_t> png = image::encodePng(picture);
        std::ofstream(_shots / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    }

    Script _script;
    std::filesystem::path _shots;
    std::array<Color, 16> _colors{};
    bool _isTyping = false;
    uint32_t _sum = 0;
    int _note = 0; ///< By its divisor; 0 while there's none.
};

/** Ends each stage as the script says, without a picture, and the game when there are none left. */
class ScriptDriver : public StageDriver {
public:
    ScriptDriver(ScriptSystem &system, std::deque<StageEnd> ends) : _system(system), _ends(std::move(ends)) {}

    Error drive(const StageStart &start, StageEnd &end) override {
        std::printf("drive %zu %zu %d %d\n", start.car, start.stage, start.isDemonstration ? 1 : 0, start.carsLeft);
        if (_ends.empty()) {
            _system.close();
            return Error::success();
        }
        end = _ends.front();
        end.carsLeft = start.carsLeft;
        _ends.pop_front();
        return Error::success();
    }

private:
    ScriptSystem &_system;
    std::deque<StageEnd> _ends;
};

int cmdScreens(int argc, char **argv) {
    if (argc < 4 || argc > 6) {
        std::fprintf(stderr, "usage: reluva-tool testdrive screens <game folder> <script> [scores folder [shots]]\n");
        return 2;
    }
    GameData data;
    if (const Error err = data.open(argv[2])) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    Script script;
    if (!readScript(argv[3], script)) {
        std::fprintf(stderr, "%s isn't a script\n", argv[3]);
        return 1;
    }
    std::deque<StageEnd> drives = script.drives;
    ScriptSystem system(std::move(script), argc > 5 ? argv[5] : "");
    ScriptDriver driver(system, std::move(drives));
    Display display(system, data, [&](const audio::SpeakerTone &tone) { system.hear(tone); });
    if (const Error err = Game(display, data, driver, argc > 4 ? argv[4] : "").run()) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    if (!display.isClosed())
        std::printf("left %llu\n", static_cast<unsigned long long>(system.getMillis() / kTickMillis));
    return 0;
}

const Commands
    kCommands("testdrive",
              {
                  {"screens", "<game folder> <script> [scores folder [shots folder]]",
                   "show the game's screens by a script's keys, its drives ending as the script says, and "
                   "print when the picture changes, with a checksum of it, and the speaker's note; the shots are "
                   "PNGs of the pictures",
                   cmdScreens},
              });

} // namespace
