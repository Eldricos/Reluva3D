// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Director command that plays Battlegammon with its scripts
// and a mouse and keys told beforehand, without a window and faster than
// real time.

#include "common/headless_system.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/director/battlegammon/corrections.h"
#include "engines/director/battlegammon/rules.h"
#include "engines/director/battlegammon/saved_games.h"
#include "engines/director/player/player.h"
#include "engines/director/tools/hand.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::director;

/** Something to do: "click:215,160" is a `what` of "click" and the rest. */
struct Step {
    std::string what;
    std::string rest;
};

/** A system whose player does one step after another. */
class SteppingSystem : public HeadlessSystem {
public:
    explicit SteppingSystem(std::vector<Step> steps) : _steps(std::move(steps)) {}

    void follow(const Player &player, battlegammon::Rules &rules) {
        _player = &player;
        _rules = &rules;
    }
    bool failed() const { return _failed; }

    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        if (_perFrame > 0) {
            if (_nextFrameAt > getMillis())
                delayMillis(uint32_t(_nextFrameAt - getMillis()));
            _nextFrameAt = getMillis() + _perFrame;
        }
        if (_screen.pixels == screen.pixels)
            return;
        _screen = screen;
        _changedAt = getMillis();
    }

    bool pollEvent(Event &event) override {
        if (_hand)
            return playOn(event);
        while (_events.empty() && !waits()) {
            if (_next > _steps.size())
                return false;
            if (_next < _steps.size()) {
                begin(_steps[_next++]);
                continue;
            }
            ++_next;
            event = {};
            event.type = EventType::kQuit;
            return true;
        }
        if (_events.empty())
            return false;
        event = _events.front();
        _events.pop_front();
        return true;
    }

private:
    // What a player's hand takes from one thing to the next.
    static constexpr uint64_t kPause = 200;

    // Lets the hand play till its game is over.
    bool playOn(Event &event) {
        const std::optional<Event> next = _hand->next(getMillis(), _changedAt);
        const std::string sight = _pictures.empty() ? std::string() : _hand->takeSight(getMillis());
        if (!sight.empty())
            write(_pictures + "/" + std::to_string(getMillis()) + "-" + sight + ".png");
        if (next)
            event = *next;
        if (!_hand->isDone())
            return next.has_value();
        std::printf("%s\n", _hand->story().c_str());
        if (!_hand->fault().empty()) {
            std::printf("%s\n", _hand->fault().c_str());
            _failed = true;
        }
        _hand.reset();
        _until = getMillis() + kPause;
        tell("");
        return false;
    }

    void write(const std::string &file) {
        _failed |= !writeFile(file, image::encodePng({_screen.w, _screen.h, _screen.pixels}));
    }

    bool waits() {
        if (!_label.empty()) {
            constexpr uint64_t kLongest = 90 * 1000; // more than any film
            if (labelNow() != _label && getMillis() - _began < kLongest)
                return true;
            if (labelNow() != _label) {
                std::printf("%s never came\n", _label.c_str());
                _failed = true;
                _next = _steps.size();
            }
            _label.clear();
            _until = getMillis() + kPause;
            tell("");
        }
        return getMillis() < _until;
    }

    std::string labelNow() const {
        const ScorePlayer &score = _player->score();
        for (const Label &label : score.movie().labels())
            if (label.frame == score.frame())
                return label.name;
        return "frame " + std::to_string(score.frame());
    }

    void tell(const std::string &step) const {
        uint64_t sum = 0xcbf29ce484222325ull;
        for (const uint8_t byte : _screen.pixels)
            sum = (sum ^ byte) * 0x100000001b3ull;
        std::printf("%-24s at %7llu ms  %-14s %016llx\n", step.c_str(), static_cast<unsigned long long>(getMillis()),
                    labelNow().c_str(), static_cast<unsigned long long>(sum));
    }

    void mouse(EventType type, const std::string &place) {
        Event event;
        event.type = type;
        event.button = type == EventType::kMouseMove ? MouseButton::kNone : MouseButton::kLeft;
        event.clicks = 1;
        const size_t comma = place.find(',');
        event.mouseX = std::atoi(place.c_str());
        event.mouseY = comma == std::string::npos ? 0 : std::atoi(place.c_str() + comma + 1);
        _events.push_back(event);
    }

    void begin(const Step &step) {
        _began = getMillis();
        _until = _began + kPause;
        tell(step.what + ":" + step.rest);
        if (step.what == "to") {
            _label = step.rest;
        } else if (step.what == "wait") {
            _until = _began + uint64_t(std::max(std::atoi(step.rest.c_str()), 0));
        } else if (step.what == "move") {
            mouse(EventType::kMouseMove, step.rest);
        } else if (step.what == "down") {
            mouse(EventType::kMouseDown, step.rest);
        } else if (step.what == "up") {
            mouse(EventType::kMouseUp, step.rest);
        } else if (step.what == "type") {
            for (const char c : step.rest) {
                Event event;
                event.type = EventType::kTextInput;
                event.text[0] = c;
                _events.push_back(event);
            }
        } else if (step.what == "key") {
            Event event;
            event.type = EventType::kKeyDown;
            event.key = uint32_t(std::atoi(step.rest.c_str()));
            _events.push_back(event);
        } else if (step.what == "screen") {
            write(step.rest);
            _until = _began;
        } else if (step.what == "cap") {
            constexpr int kSecond = 1000;
            const int rate = std::max(1, std::atoi(step.rest.c_str()));
            _perFrame = uint64_t((kSecond + rate - 1) / rate);
            _until = _began;
        } else if (step.what == "open") {
            _until = _began;
        } else if (step.what == "game" || step.what == "tour") {
            const size_t comma = std::min(step.rest.find(','), step.rest.size());
            _pictures = step.rest.substr(std::min(comma + 1, step.rest.size()));
            _hand.emplace(*_rules, *_player, uint32_t(std::atoi(step.rest.c_str())), step.what == "tour");
        }
    }

    std::vector<Step> _steps;
    size_t _next = 0;
    std::deque<Event> _events;
    std::string _label;
    uint64_t _began = 0;
    uint64_t _until = 0;
    Surface _screen;
    uint64_t _perFrame = 0; // milliseconds at least, by the step `cap`
    uint64_t _nextFrameAt = 0;
    uint64_t _changedAt = 0; // when the screen last did
    const Player *_player = nullptr;
    battlegammon::Rules *_rules = nullptr;
    std::optional<Hand> _hand;
    std::string _pictures; // where the hand's game leaves some
    bool _failed = false;
};

int cmdRun(int argc, char **argv) {
    static const std::vector<std::string> kWhats = {"to",  "wait",   "move", "down", "up",   "click", "type",
                                                    "key", "screen", "game", "tour", "open", "cap"};
    std::vector<Step> steps;
    bool isRight = argc >= 5;
    for (int i = 4; i < argc; ++i) {
        const std::string text = argv[i];
        const size_t colon = std::min(text.find(':'), text.size());
        const Step step = {text.substr(0, colon), text.substr(std::min(colon + 1, text.size()))};
        isRight = isRight && std::find(kWhats.begin(), kWhats.end(), step.what) != kWhats.end();
        if (step.what != "click") {
            steps.push_back(step);
            continue;
        }
        for (const char *part : {"move", "down", "up"})
            steps.push_back({part, step.rest});
    }
    if (!isRight) {
        std::fprintf(stderr, "usage: reluva-tool director run <game folder> <saves folder> <step>...\n"
                             "steps: to:<label> wait:<ms> move:<x>,<y> click:<x>,<y> down:<x>,<y> up:<x>,<y>\n"
                             "       type:<text> key:<code> screen:<file.png>\n"
                             "       open:<saved game>, first of all; cap:<frames a second>\n"
                             "       game:<seed>[,<folder>] tour:<seed>[,<folder>]\n");
        return 2;
    }
    // The dice and the films are by the first game's number too.
    const auto game = std::find_if(steps.begin(), steps.end(),
                                   [](const Step &step) { return step.what == "game" || step.what == "tour"; });
    const uint32_t seed = game == steps.end() ? 0 : uint32_t(std::atoi(game->rest.c_str()));
    const std::string opened = steps.front().what == "open" ? steps.front().rest : std::string();
    SteppingSystem system(std::move(steps));
    battlegammon::Rules rules(argv[2], argv[3], [seed] { return seed + 1; });
    PlayerSetup setup;
    setup.folder = argv[2];
    setup.saves = argv[3];
    setup.title = "Battlegammon";
    setup.seed = seed;
    setup.libraries = {&rules};
    setup.corrections = battlegammon::corrections();
    if (!opened.empty())
        setup.beginning = battlegammon::continueFrom(opened);
    Player player(system, std::move(setup));
    system.follow(player, rules);
    if (Error err = player.open("Battlegammon")) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    player.run();
    std::printf("%s at %llu ms\n", player.left() ? "left" : "quit",
                static_cast<unsigned long long>(system.getMillis()));
    return system.failed() ? 1 : 0;
}

const tool::Commands kCommands(
    "director",
    {
        {"run", "<game folder> <saves folder> <step>...",
         "play Battlegammon with its scripts, doing one step after another: to:<label> waits for a frame, wait:<ms>, "
         "click:<x>,<y>, move, down and up the same, type:<text>, key:<code>, and screen:<file.png>. "
         "game:<seed>[,<folder>] plays a game to its end with the mouse, with pictures of the pieces' films in the "
         "folder, and tour: the same with the view changed in play. cap:<number> draws no more frames a second than "
         "the launcher's frame cap would. open:<saved game>, first of all, begins as Continue Game does. Each step is "
         "listed with its time, the frame it came in and a checksum of the stage",
         cmdRun},
    });

} // namespace
