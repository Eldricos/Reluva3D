// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter's `play` command: the game played by itself as the
// launcher plays it (Player), into its first mission, with what a player
// does there checked. It says only what's the same in every run.

#include "common/events.h"
#include "devtools/tool.h"
#include "engines/starfighter/host/player.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using starfighter::Player;

using Clock = std::chrono::steady_clock;

// To the first mission from the start takes a minute on a 4-processor
// machine with no graphics card.
constexpr auto kLongest = std::chrono::minutes(5);
constexpr auto kStep = std::chrono::milliseconds(20);
constexpr auto kPressed = std::chrono::milliseconds(200);

// The game running, and what's done to it.
class Session {
public:
    Session(const std::filesystem::path &game, const std::filesystem::path &saves,
            std::map<std::string, std::string> settings)
        : _player(game, saves, {}, nullptr) {
        _player.controls(std::move(settings));
        _player.start();
    }

    Player &player() { return _player; }

    /** Waits until `done`; false if the game ends first, or it takes too long. */
    bool until(const std::function<bool()> &done) {
        std::string error;
        while (!done()) {
            if (_player.finished(error) || Clock::now() > _end) {
                std::printf("stopped waiting: %s\n", error.empty() ? "out of time, or left" : error.c_str());
                return false;
            }
            std::this_thread::sleep_for(kStep);
        }
        return true;
    }
    void press(Event event, EventType down, EventType up) {
        event.type = down;
        _player.input(event);
        std::this_thread::sleep_for(kPressed);
        event.type = up;
        _player.input(event);
    }
    void key(uint32_t code) {
        Event event;
        event.key = code;
        press(event, EventType::kKeyDown, EventType::kKeyUp);
    }
    void button(MouseButton which) {
        Event event;
        event.button = which;
        press(event, EventType::kMouseDown, EventType::kMouseUp);
    }

    /** Whether the game has been the same way, in flight or not, for a while. */
    bool settled(bool flight, std::chrono::milliseconds how) {
        if (_player.inFlight() != flight)
            _since = Clock::now();
        return Clock::now() - _since >= how;
    }

    /** Whether it's time to press something again. */
    bool due(std::chrono::milliseconds gap) {
        if (Clock::now() < _next)
            return false;
        _next = Clock::now() + gap;
        return true;
    }

private:
    Player _player;
    Clock::time_point _next;
    Clock::time_point _end = Clock::now() + kLongest;
    Clock::time_point _since = Clock::now();
};

// Through the logos, the title and the menus, naming a new game, into a
// mission. Enter and a letter in turn are enough for all of them: the
// letter is the name's, and nothing anywhere else.
bool toMission(Session &session) {
    using namespace std::chrono_literals;
    // The logos are shown with a pilot's controls in force, and Esc ends each.
    if (!session.until([&] { return session.player().inFlight(); }) || !session.until([&] {
            if (session.player().inFlight() && session.due(1s))
                session.key(key::kEscape);
            return session.settled(false, 1s);
        }))
        return false;
    bool letter = false;
    return session.until([&] {
        if (!session.player().inFlight() && session.due(1500ms)) {
            session.key(letter ? 'a' : key::kReturn);
            letter = !letter;
        }
        // A mission's loading has the pilot's controls too, for a few seconds.
        return session.settled(true, 8s);
    });
}

int cmdPlay(int argc, char **argv) {
    if (argc != 4) {
        std::fputs("usage: reluva-tool starfighter play <game folder> <folder for its saves>\n", stderr);
        return 2;
    }
    // A line at a time, as a long run may be stopped.
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    using namespace std::chrono_literals;
    const std::filesystem::path saves = argv[3];
    // Pausing by a mouse's button, and firing by the key Esc had.
    Session session(argv[2], saves, {{"binding.flight.pause", "mouse:right"}, {"binding.flight.fire", "key:Escape"}});
    Player &player = session.player();
    const auto failed = [](const char *what) {
        std::printf("failed: %s\n", what);
        return 1;
    };
    if (!toMission(session))
        return failed("no mission was reached");
    std::printf("in flight: yes\n");

    session.key(key::kEscape);
    std::this_thread::sleep_for(1s);
    if (!player.inFlight())
        return failed("the key Pause was taken off still pauses");
    session.button(MouseButton::kRight);
    if (!session.until([&] { return session.settled(false, 1s); }))
        return failed("the button Pause is on doesn't pause");
    std::printf("paused by the mouse: yes\n");
    // Continue, once the menu has opened and takes it.
    if (!session.until([&] {
            if (!player.inFlight() && session.due(1500ms))
                session.key(key::kReturn);
            return session.settled(true, 1s);
        }))
        return failed("the pause menu's Continue doesn't");
    std::printf("continued: yes\n");

    if (!player.pause(true))
        return failed("the program doesn't stop");
    const uint64_t shown = player.framesShown();
    std::this_thread::sleep_for(1s);
    if (player.framesShown() != shown)
        return failed("frames are shown while it's stopped");
    if (!player.pause(false) || !session.until([&] { return player.framesShown() > shown + 10; }))
        return failed("the program doesn't go on");
    std::printf("stopped and let go on by the launcher: yes\n");

    std::vector<std::string> files;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(saves, ec);
         it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec))
            files.push_back(std::filesystem::relative(it->path(), saves, ec).generic_string());
    std::sort(files.begin(), files.end());
    for (const std::string &file : files)
        std::printf("written: %s\n", file.c_str());
    std::printf("everything checked: yes\n");
    return 0;
}

const Commands kCommands("starfighter",
                         {
                             {"play", "<game folder> <folder for its saves>",
                              "play the game into its first mission and check what a player does there", cmdPlay},
                         });

} // namespace
