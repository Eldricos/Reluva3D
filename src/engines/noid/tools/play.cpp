// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Avoid the Noid command that plays the game: as reluva runs
// it, on a System with no window whose clock moves only as it waits, so a
// run is the same on every machine.

#include "audio/mixer.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/noid/game/session.h"
#include "engines/noid/game_data.h"
#include "engines/noid/tools/wav.h"
#include "engines/noid/formats/picture.h"
#include "image/image.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::noid;

constexpr int kRate = 44100;

struct KeyName {
    const char *name;
    uint32_t key;
};
constexpr KeyName kKeyNames[] = {
    {"left", key::kLeft},     {"right", key::kRight},         {"up", key::kUp},        {"down", key::kDown},
    {"space", key::kSpace},   {"home", key::kHome},           {"pgup", key::kPageUp},  {"end", key::kEnd},
    {"pgdn", key::kPageDown}, {"ins", key::kInsert},          {"enter", key::kReturn}, {"f1", key::kF1},
    {"esc", key::kEscape},    {"backspace", key::kBackspace}, {"f3", key::kF1 + 2},    {"f4", key::kF1 + 3},
    {"f5", key::kF1 + 4},     {"f6", key::kF1 + 5},           {"f9", key::kF1 + 8},    {"quit", key::kUnknown},
};

// Its key; those that type something go by what they type.
std::optional<uint32_t> keyOf(std::string_view name) {
    if (name.size() == 1)
        return uint8_t(name[0]);
    const auto *found = std::ranges::find_if(kKeyNames, [&](const KeyName &k) { return name == k.name; });
    return found == std::end(kKeyNames) ? std::nullopt : std::optional(found->key);
}

// What the player has, as the status bar shows it.
void printStatus(const Status &status) {
    std::printf(" with %d points, %d pizzas, %d Noid Avoiders and %d keys, at %d:%02d\n", status.score, status.lives,
                status.avoiders, status.keys, status.minutes, status.seconds);
}

// The System with a player: keys pressed at given times, for an instant
// each. It says how they're doing each time they come to another floor, or
// lose a pizza.
class PlayingSystem : public HeadlessSystem {
public:
    struct Input {
        uint64_t at;
        Event event;
    };
    std::vector<Input> inputs;
    std::filesystem::path shots; ///< Where a picture is saved each second; empty for none.
    std::span<const Color> colors = kColors;
    const Session *session = nullptr;
    audio::Mixer *mixer = nullptr; ///< What's heard, all of it kept; null to do without.
    std::vector<int16_t> heard;    ///< Left and right by turns.

    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        if (!mixer)
            return;
        const size_t had = heard.size();
        const size_t all = size_t(getMillis()) * kRate / 1000 * 2;
        heard.resize(all);
        mixer->mix(heard.data() + had, int((all - had) / 2));
    }

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        if (session)
            report();
        if (shots.empty() || getMillis() / 1000 == _lastShot)
            return;
        _lastShot = getMillis() / 1000;
        image::Image img;
        img.w = s.w;
        img.h = s.h;
        for (const uint8_t p : s.pixels) {
            const Color &c = colors[p % colors.size()];
            img.rgba.insert(img.rgba.end(), {c.r, c.g, c.b, 255});
        }
        char name[32];
        std::snprintf(name, sizeof name, "%04llu.png", static_cast<unsigned long long>(_lastShot));
        writeFile(shots / name, image::encodePng(img));
    }

    bool pollEvent(Event &event) override {
        if (_next == inputs.size() || inputs[_next].at > getMillis())
            return false;
        event = inputs[_next++].event;
        return true;
    }

private:
    void report() {
        const Game &game = session->game();
        const bool playing = session->playing();
        if (playing == _playing && (!playing || (game.floor() == _floor && game.status().lives == _lives)))
            return;
        _playing = playing;
        _floor = game.floor();
        _lives = game.status().lives;
        std::printf("%6.1f s: ", double(getMillis()) / 1000);
        if (playing)
            std::printf("floor %d,", _floor);
        else
            std::printf(game.won() ? "won," : "game over,");
        printStatus(game.status());
    }

    size_t _next = 0;
    uint64_t _lastShot = ~uint64_t(0);
    bool _playing = false;
    int _floor = 0;
    int _lives = 0;
};

// A key pressed and let go, from "<seconds>:<key>"; false if it's not one.
bool parseKey(std::string_view text, std::vector<PlayingSystem::Input> &out) {
    const size_t colon = text.find(':');
    if (colon == std::string_view::npos)
        return false;
    const std::optional<uint32_t> key = keyOf(text.substr(colon + 1));
    if (!key)
        return false;
    const uint64_t at = uint64_t(std::atof(std::string(text.substr(0, colon)).c_str()) * 1000);
    Event event;
    event.type = *key == key::kUnknown ? EventType::kQuit : EventType::kKeyDown;
    event.key = *key;
    out.push_back({at, event});
    if (event.type == EventType::kKeyDown) {
        event.type = EventType::kKeyUp;
        out.push_back({at, event});
    }
    return true;
}

int cmdPlay(int argc, char **argv) {
    PlayingSystem system;
    std::optional<int> floor;
    std::filesystem::path soundFile;
    MusicDevice music = MusicDevice::kAdLib;
    Card card = Card::kEga;
    bool ok = argc >= 4;
    for (int i = 3; ok && i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--shots" && i + 1 < argc)
            system.shots = argv[++i];
        else if (arg == "--floor" && i + 1 < argc)
            floor = std::clamp(std::atoi(argv[++i]), kStreet, kRoof);
        else if (arg == "--sound" && i + 1 < argc)
            soundFile = argv[++i];
        else if (arg == "--cga")
            card = Card::kCga;
        else if (arg == "--hercules")
            card = Card::kHercules;
        else if (arg == "--speaker")
            music = MusicDevice::kSpeaker;
        else
            ok = parseKey(arg, system.inputs);
    }
    if (!ok || system.inputs.empty() || system.inputs.back().event.type != EventType::kQuit) {
        std::fprintf(stderr,
                     "usage: reluva-tool noid play <game folder> <seconds>:<key>... <seconds>:quit "
                     "[--floor <0-11>] [--shots <folder>] [--cga | --hercules] [--sound <WAV file> [--speaker]]\n"
                     "keys:");
        for (const KeyName &k : kKeyNames)
            std::fprintf(stderr, " %s", k.name);
        std::fprintf(stderr, ", or a letter or digit\n");
        return 2;
    }
    GameData data;
    Console console(system);
    Error e = loadGameData(argv[2], data);
    drawFor(data, card);
    system.colors = colorsOf(card);
    if (!e)
        e = console.open(card);
    if (e) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    std::error_code ec;
    if (!system.shots.empty())
        std::filesystem::create_directories(system.shots, ec);
    audio::Mixer mixer(kRate);
    if (!soundFile.empty())
        system.mixer = &mixer;
    Session session(console, data, 0, system.mixer, music);
    system.session = &session;
    session.run(floor);
    const Figure &player = session.game().player();
    std::printf("left after %.1f s, on floor %d's storey %d at %d, %d,", double(system.getMillis()) / 1000,
                session.game().floor(), player.storey, player.x, player.y);
    printStatus(session.game().status());
    if (!soundFile.empty() && !writeFile(soundFile, toWav(system.heard, kRate, 2))) {
        std::fprintf(stderr, "can't write %s\n", soundFile.string().c_str());
        return 1;
    }
    return 0;
}

const tool::Commands kCommands(
    "noid",
    {
        {"play",
         "<game folder> <seconds>:<key>... <seconds>:quit [--floor <0-11>] [--shots <folder>] "
         "[--cga | --hercules] [--sound <WAV file> [--speaker]]",
         "play the game with keys pressed at given times, and say how it went; what was seen and heard can "
         "be saved, as a CGA or a Hercules shows it rather than an EGA, and with the music on an AdLib or the PC's speaker",
         cmdPlay},
    });

} // namespace
