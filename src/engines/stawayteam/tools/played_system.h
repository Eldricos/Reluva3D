// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A copy of the game for reluva-tool's commands that play it: its main menu
// on a thread of its own, with input the command makes up for it.

#pragma once

#include "backends/networking/sockets/socket_net.h"
#include "common/system.h"
#include "common/types.h"
#include "common/zip.h"
#include "engines/stawayteam/game/options.h"
#include "engines/stawayteam/ui/main_menu.h"

#include <chrono>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

namespace reluva::stawayteam::tools {

/**
 * A copy's machine: no window or sound, its time this machine's, its
 * sockets the system's, and its input pushed in by the command.
 */
class PlayedSystem : public System {
public:
    Error initGraphics(int, int, PixelFormat) override { return Error::success(); }
    void setPalette(const Color *, int, int) override {}
    void updateScreen(const Surface &) override {}
    void setWindowTitle(const std::string &) override {}
    bool pollEvent(Event &ev) override {
        std::unique_lock<std::mutex> lock(_mutex);
        // What the command has to do on the copy's own thread, between its
        // frames.
        while (!_calls.empty()) {
            const std::function<void()> call = std::move(_calls.front());
            _calls.pop_front();
            lock.unlock();
            call();
            lock.lock();
        }
        if (_events.empty())
            return false;
        ev = _events.front();
        _events.pop_front();
        return true;
    }
    uint64_t getMillis() const override {
        return 1000 +
               uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - _start)
                            .count());
    }
    void delayMillis(uint32_t ms) override { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
    Error startAudio(AudioCallback) override { return Error::fail("no sound output"); }
    void stopAudio() override {}
    int audioRate() const override { return 22050; }
    Error openUdp(uint16_t port, std::unique_ptr<net::UdpSocket> &out) override {
        std::string error;
        out = net::openSystemUdp(port, error);
        return out ? Error::success() : Error::fail(error);
    }

    /** Runs `f` on the copy's thread, between two of its frames. */
    void call(std::function<void()> f) {
        std::lock_guard<std::mutex> lock(_mutex);
        _calls.push_back(std::move(f));
    }
    /** Gives the copy an event, as if the player had made it. */
    void push(Event ev) {
        std::lock_guard<std::mutex> lock(_mutex);
        _events.push_back(std::move(ev));
    }
    /** The pointer moved to (x, y) on the screen and the left button clicked there `clicks` times. */
    void click(int x, int y, int clicks = 1) {
        Event ev;
        ev.type = EventType::kMouseMove;
        ev.mouseX = x;
        ev.mouseY = y;
        push(ev);
        for (int i = 1; i <= clicks; ++i) {
            ev.button = MouseButton::kLeft;
            ev.clicks = i;
            ev.type = EventType::kMouseDown;
            push(ev);
            ev.type = EventType::kMouseUp;
            push(ev);
        }
    }
    /** A key pressed and let go, `place` where it is on the keyboard (a USB HID usage). */
    void key(uint32_t code, uint16_t place, uint16_t mods = 0) {
        Event ev;
        ev.type = EventType::kKeyDown;
        ev.key = code;
        ev.place = place;
        ev.mods = mods;
        push(ev);
        ev.type = EventType::kKeyUp;
        push(ev);
    }

private:
    std::mutex _mutex;
    std::deque<Event> _events;
    std::deque<std::function<void()>> _calls;
    std::chrono::steady_clock::time_point _start = std::chrono::steady_clock::now();
};

/** Lets the copies run for `ms` milliseconds. */
inline void wait(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

/** A copy of the game: its machine, files, options and main menu, running on `thread`. */
struct Copy {
    PlayedSystem sys;
    ZipArchive data;
    GameOptions options;
    Surface screen;
    std::unique_ptr<MainMenu> menu;
    std::thread thread;
};

} // namespace reluva::stawayteam::tools
