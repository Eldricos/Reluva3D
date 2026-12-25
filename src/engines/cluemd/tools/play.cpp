// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool cluemd play: the game run as reluva runs it, on a System with
// no window whose clock moves only as it waits, by what's told on the
// command line. For the game-files test
// (tests/engines/cluemd/gamedata.cmake), and for comparing its screens with
// the original's (docs/engines/cluemd/TESTING.md). And reluva-tool cluemd
// deal.

#include "common/headless_system.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/cluemd/game/chance.h"
#include "engines/cluemd/game/match.h"
#include "engines/registry.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

namespace {

using namespace reluva;
using namespace reluva::tool;

/** A System played by steps: each an event, a wait or a picture to keep. */
class SteppedSystem : public HeadlessSystem {
public:
    struct Step {
        uint64_t wait = 0; ///< Milliseconds before it.
        Event event;
        std::filesystem::path picture;
    };
    std::deque<Step> steps;
    bool failed = false; ///< A picture couldn't be written.

    void setPalette(const Color *colours, int start, int count) override {
        for (int i = 0; i < count; ++i)
            _palette.at(size_t(start + i)) = colours[i];
    }
    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        _shown = s;
    }
    bool pollEvent(Event &event) override {
        while (!steps.empty() && getMillis() >= _last + steps.front().wait) {
            const Step step = std::move(steps.front());
            steps.pop_front();
            _last = getMillis();
            if (!step.picture.empty())
                keep(step.picture);
            event = step.event;
            if (event.type != EventType::kNone)
                return true;
        }
        if (!steps.empty())
            return false;
        event.type = EventType::kQuit;
        return true;
    }

private:
    void keep(const std::filesystem::path &path) {
        image::Image img;
        img.w = _shown.w;
        img.h = _shown.h;
        for (const uint8_t pixel : _shown.pixels) {
            const Color &c = _palette[pixel];
            img.rgba.insert(img.rgba.end(), {c.r, c.g, c.b, 255});
        }
        if (writeFile(path, image::encodePng(img)))
            return;
        std::fprintf(stderr, "can't write %s\n", path.string().c_str());
        failed = true;
    }

    std::array<Color, 256> _palette = {};
    Surface _shown;
    uint64_t _last = 0;
};

// Adds what one word of the command line says; false if it says nothing known.
bool addStep(std::deque<SteppedSystem::Step> &steps, const std::filesystem::path &folder, const std::string &word) {
    constexpr uint64_t kPauseMs = 100; // for each to be shown
    const size_t colon = word.find(':');
    if (colon == std::string::npos)
        return false;
    const std::string verb = word.substr(0, colon);
    const std::string rest = word.substr(colon + 1);
    SteppedSystem::Step step;
    step.wait = kPauseMs;

    int x = 0;
    int y = 0;
    if (std::sscanf(rest.c_str(), "%d,%d", &x, &y) == 2 && (verb == "move" || verb == "press" || verb == "click")) {
        step.event.mouseX = x;
        step.event.mouseY = y;
        step.event.type = EventType::kMouseMove;
        steps.push_back(step);
        step.event.button = MouseButton::kLeft;
        for (const EventType type : {EventType::kMouseDown, EventType::kMouseUp}) {
            if (verb == "move" || (verb == "press" && type == EventType::kMouseUp))
                break;
            step.event.type = type;
            steps.push_back(step);
        }
        return true;
    }
    if (verb == "release") {
        const auto pressed = std::ranges::find(steps.rbegin(), steps.rend(), EventType::kMouseDown,
                                               [](const SteppedSystem::Step &s) { return s.event.type; });
        if (pressed == steps.rend())
            return false;
        step.event = pressed->event;
        step.event.type = EventType::kMouseUp;
    } else if (verb == "wait") {
        step.wait = std::stoull("0" + rest);
    } else if (verb == "shot") {
        step.picture = folder / (rest + ".png");
    } else if (verb == "type") {
        step.event.type = EventType::kTextInput;
        std::strncpy(step.event.text, rest.c_str(), sizeof step.event.text - 1);
    } else if (verb == "key") {
        const std::pair<const char *, uint32_t> names[] = {
            {"enter", key::kReturn}, {"escape", key::kEscape}, {"backspace", key::kBackspace}};
        for (const auto &[name, code] : names)
            if (rest == name)
                step.event.key = code;
        step.event.type = EventType::kKeyDown;
        if (step.event.key == key::kUnknown)
            return false;
        steps.push_back(step);
        step.event.type = EventType::kKeyUp;
    } else {
        return false;
    }
    steps.push_back(step);
    return true;
}

int cmdPlay(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool cluemd play <game folder> <output folder> [step...]\n"
                             "  first: set:key=value, one of the game's settings; saves:folder, where it saves games;\n"
                             "         resume:name, one of those to go on with\n"
                             "  steps: move:x,y press:x,y release: click:x,y key:enter|escape|backspace type:text\n"
                             "         wait:milliseconds, and shot:name, the screen as a PNG in the output folder\n");
        return 2;
    }
    const std::filesystem::path folder = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    SteppedSystem system;
    GameTarget target;
    target.gameId = "cluemd";
    target.path = argv[2];
    int first = 4;
    for (; first < argc; ++first) {
        const std::string word = argv[first];
        const std::string rest = word.substr(std::min(word.find(':') + 1, word.size()));
        if (word.starts_with("saves:")) {
            target.savePath = rest;
        } else if (word.starts_with("resume:")) {
            target.resumeSave = rest;
        } else if (word.starts_with("set:") && rest.find('=') != std::string::npos) {
            const size_t equals = rest.find('=');
            target.settings[rest.substr(0, equals)] = rest.substr(equals + 1);
        } else {
            break;
        }
    }
    for (int i = first; i < argc; ++i)
        if (!addStep(system.steps, folder, argv[i])) {
            std::fprintf(stderr, "no step %s\n", argv[i]);
            return 2;
        }

    const Error err = findEngine("cluemd")->create(system, target)->run();
    std::printf("result: %s\n", err ? err.message.c_str() : "ok");
    std::printf("played: %.1f s\n", double(system.getMillis()) / 1000);
    std::printf("steps left: %zu\n", system.steps.size());
    return err || system.failed ? 1 : 0;
}

// What the original deals, and who begins, for tools/cluemd-re/emu/deal.py to
// compare with the original itself.
int cmdDeal(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool cluemd deal <seed, 0 to 99> <suspect playing, 0 to 9>...\n");
        return 2;
    }
    cluemd::Players players;
    for (int i = 3; i < argc; ++i) {
        const int who = std::atoi(argv[i]);
        if (who < 0 || who >= cluemd::kSuspects) {
            std::fprintf(stderr, "no suspect %s\n", argv[i]);
            return 2;
        }
        players[size_t(who)].kind = cluemd::PlayerKind::kHuman;
    }
    const cluemd::Board board;
    cluemd::Chance chance(cluemd::Chance::Kind::kOriginal, uint32_t(std::atoi(argv[2])));
    cluemd::Match match(board, players, chance);
    match.begin(chance);
    const cluemd::Theory &solution = match.solution();
    std::printf("solution: %d %d %d\n", solution.room, solution.suspect, solution.weapon);
    for (int who = 0; who < cluemd::kSuspects; ++who) {
        std::printf("%d:", who);
        for (const uint8_t card : match.seats[size_t(who)].cards)
            std::printf(" %d", card);
        std::printf("\n");
    }
    const cluemd::Dice dice = chance.dice();
    std::printf("begins: %d, throwing %d and %d\n", match.current, dice.first, dice.second);
    return 0;
}

const Commands kCommands("cluemd",
                         {{"play", "<game folder> <output folder> [step...]",
                           "play the game without a window, a step at a time (run it alone for the steps)", cmdPlay},
                          {"deal", "<seed> <suspect playing>...",
                           "the original's deal, for a hundredth of a second it's started at", cmdDeal}});

} // namespace
