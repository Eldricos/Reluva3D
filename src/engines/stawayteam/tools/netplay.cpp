// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's check of a network game on the game's own files: two
// copies of the main menu in one process, each on a thread of its own with
// input made up for it, over UDP on this machine
// (docs/engines/stawayteam/TESTING.md). Add a command as a function and a
// line in the table at the end (src/devtools/tool.h).

#include "devtools/tool.h"

#include "backends/networking/sockets/socket_net.h"
#include "common/fs.h"
#include "common/zip.h"
#include "engines/stawayteam/formats/text_object.h"
#include "engines/stawayteam/game/options.h"
#include "engines/stawayteam/ui/main_menu.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::stawayteam;
using namespace reluva::tool;

// A copy's machine: its input given it by the check, the time this
// machine's, its sockets the system's.
class PlayedSystem : public System {
public:
    Error initGraphics(int, int, PixelFormat) override { return Error::success(); }
    void setPalette(const Color *, int, int) override {}
    void updateScreen(const Surface &) override {}
    void setWindowTitle(const std::string &) override {}
    bool pollEvent(Event &ev) override {
        std::unique_lock<std::mutex> lock(_mutex);
        // What the check has to do on the copy's own thread, between its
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

    void call(std::function<void()> f) {
        std::lock_guard<std::mutex> lock(_mutex);
        _calls.push_back(std::move(f));
    }
    void push(Event ev) {
        std::lock_guard<std::mutex> lock(_mutex);
        _events.push_back(std::move(ev));
    }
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
    // A key pressed and let go, `place` where it is (a USB HID usage).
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

void wait(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

// A copy of the game: its machine, files, options and main menu.
struct Copy {
    PlayedSystem sys;
    ZipArchive data;
    GameOptions options;
    Surface screen;
    std::unique_ptr<MainMenu> menu;
    std::thread thread;
};

// Where officer `o` is nearest a spawn point of `map`'s.
float fromSpawn(const MapScreen &map, const MapScreen::Officer &o) {
    float nearest = 1e9f;
    for (int n = 1; n <= 6; ++n) {
        float x = 0.0f;
        float y = 0.0f;
        if (map.partPosition("Away Team Spawn Point " + std::to_string(n), x, y))
            nearest = std::min(nearest, std::hypot(o.x - x, o.y - y));
    }
    return nearest;
}

// Two copies from Choose Netgame into Mission 1, the camera's scripts
// skipped by the other, the view on the first officer in both; then `play`
// on them, and both stopped. False if the files aren't there.
bool playNetGame(const std::filesystem::path &game, Copy &host, Copy &other, TextObject &rules,
                 const std::function<void()> &play) {
    const auto dat = fs::findFile(game, "DATA.dat");
    if (!dat)
        return false;
    for (Copy *c : {&host, &other}) {
        if (c->data.open(*dat))
            return false;
        c->screen.create(640, 480, PixelFormat::kRGBA32);
    }
    std::vector<uint8_t> bytes;
    if (host.data.read("Rules.txt", bytes) || readTextObject(std::string(bytes.begin(), bytes.end()), rules))
        return false;
    host.options.netPlayerName = "Kirk";
    other.options.netPlayerName = "Spock";
    for (Copy *c : {&host, &other}) {
        c->menu = std::make_unique<MainMenu>(c->sys, c->screen, c->data, game, rules, c->options, nullptr);
        c->thread = std::thread([c] { c->menu->run(); });
    }
    // The screens' places are the retail Rules.txt's. PLAY NETWORK GAME;
    // the host's CREATE GAME, the other's REFRESH LIST, its game chosen and
    // JOIN GAME; Mission 1 chosen in the lobby and START GAME.
    wait(1500);
    for (Copy *c : {&host, &other})
        c->sys.key('n', 0x11, keymod::kAlt);
    wait(1500);
    host.sys.click(380, 253);
    wait(1000);
    other.sys.click(380, 309);
    wait(2000);
    other.sys.click(182, 160);
    wait(300);
    other.sys.click(380, 289);
    wait(2500);
    host.sys.click(70, 258);
    wait(800);
    host.sys.click(500, 412);
    // The countdown, then END BRIEFING in both; the other skips the
    // camera's scripts, which goes to the host as a command.
    wait(7000);
    for (Copy *c : {&host, &other})
        c->sys.key('e', 0x08, keymod::kAlt);
    wait(3000);
    for (int i = 0; i < 8; ++i) {
        other.sys.key(' ', 0x2c);
        wait(700);
    }
    wait(2000);
    for (Copy *c : {&host, &other})
        c->sys.click(35, 30, 2);
    wait(1500);
    play();
    Event quit;
    quit.type = EventType::kQuit;
    for (Copy *c : {&host, &other}) {
        c->sys.push(quit);
        c->thread.join();
    }
    return true;
}

int cmdNetPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stawayteam net-play <game folder>\n");
        return 2;
    }
    const std::filesystem::path game = argv[2];
    bool passed = true;
    {
        // The other chooses the whole team and sends them off.
        Copy host;
        Copy other;
        TextObject rules;
        if (!playNetGame(game, host, other, rules, [&] {
                other.sys.key('a', 0x04);
                wait(500);
                other.sys.click(330, 330);
                wait(15000);
            })) {
            std::fprintf(stderr, "%s: no DATA.dat or Rules.txt\n", argv[2]);
            return 1;
        }
        // The menus stopped: what they had, read now.
        const MapScreen *hostMap = host.menu->shownMap();
        const MapScreen *otherMap = other.menu->shownMap();
        if (!hostMap || !otherMap) {
            std::printf("FAILED: %s never reached the map\n", !hostMap ? "the host" : "the other");
            return 1;
        }
        std::printf("both copies on the map\n");
        std::printf("the camera's scripts skipped: %s\n", hostMap->scripted() ? "no" : "yes");
        const auto &h = hostMap->officers();
        const auto &o = otherMap->officers();
        bool same = h.size() == o.size() && !h.empty();
        for (size_t i = 0; same && i < h.size(); ++i)
            same = std::abs(h[i].x - o[i].x) <= 1.0f && std::abs(h[i].y - o[i].y) <= 1.0f;
        const bool moved = !h.empty() && fromSpawn(*hostMap, h[0]) > 40.0f;
        bool otherChose = !o.empty();
        for (const auto &each : o)
            otherChose = otherChose && each.chosen;
        bool hostChose = !h.empty() && h[0].chosen;
        for (size_t i = 1; i < h.size(); ++i)
            hostChose = hostChose && !h[i].chosen;
        std::printf("the other's order carried out by the host: %s\n", moved ? "yes" : "no");
        std::printf("the officers where the host has them: %s\n", same ? "yes" : "no");
        std::printf("each player's own choice: %s\n", otherChose && hostChose ? "yes" : "no");
        if (!same)
            for (size_t i = 0; i < h.size() && i < o.size(); ++i)
                std::printf("  officer %zu: host %.1f,%.1f, other %.1f,%.1f\n", i, h[i].x, h[i].y, o[i].x, o[i].y);
        passed = !hostMap->scripted() && moved && same && otherChose && hostChose;
    }
    {
        // The host's mission failed: its End Game Menu has RESTART first, no
        // LOAD GAME in a network game (0x50d137), and its restart begins the
        // mission again for both (its camera's scripts playing again); then
        // the other's END GAME, and the host plays on.
        Copy host;
        Copy other;
        TextObject rules;
        TextObject failed;
        (void)readTextObject("CDisplayMissionFailedScreenAction\n{\n\tScript=Mission Ending Messages\n}\n", failed);
        bool restarted = false;
        bool otherBack = false;
        (void)playNetGame(game, host, other, rules, [&] {
            host.sys.call([&] {
                if (MapScreen *map = host.menu->shownMap())
                    map->runAction(&failed);
            });
            wait(3000);
            host.sys.key(key::kReturn, 0x28);
            wait(6000);
            host.sys.call([&] { restarted = host.menu->shownMap() && host.menu->shownMap()->scripted(); });
            other.sys.call([&] { otherBack = other.menu->shownMap() != nullptr; });
            wait(500);
            other.sys.key(key::kEscape, 0x29);
            wait(500);
            other.sys.key('n', 0x11, keymod::kAlt);
            wait(500);
            other.sys.key('y', 0x1c, keymod::kAlt);
            wait(3000);
        });
        const MapScreen *hostMap = host.menu->shownMap();
        const bool playsOn = hostMap != nullptr && other.menu->shownMap() == nullptr;
        std::printf("the host's restart for both: %s\n", restarted && otherBack ? "yes" : "no");
        std::printf("the other gone, the host playing on: %s\n", playsOn ? "yes" : "no");
        passed = passed && restarted && otherBack && playsOn;
    }
    {
        // The host wins the mission: both copies' debriefings, then the
        // next mission begun for both. The host leaves it, and the other's
        // told so, back at the main menu.
        Copy host;
        Copy other;
        TextObject rules;
        int hostNext = 0;
        int otherNext = 0;
        bool otherAtMenu = false;
        (void)playNetGame(game, host, other, rules, [&] {
            host.sys.call([&] {
                if (MapScreen *map = host.menu->shownMap())
                    map->runAction(map->progress()->mission.winAction);
            });
            // Its Win Action's delays and camera script: about 16 s.
            wait(22000);
            for (Copy *c : {&host, &other})
                c->sys.key(key::kReturn, 0x28);
            wait(3000);
            for (int i = 0; i < 16; ++i) {
                for (Copy *c : {&host, &other})
                    c->sys.key(' ', 0x2c);
                wait(600);
            }
            wait(3000);
            host.sys.call([&] { hostNext = host.menu->missionNumber(); });
            other.sys.call([&] { otherNext = other.menu->missionNumber(); });
            wait(500);
            host.sys.key('x', 0x1b, keymod::kAlt);
            wait(500);
            host.sys.key('y', 0x1c, keymod::kAlt);
            wait(3000);
            other.sys.call([&] { otherAtMenu = other.menu->noticeShown() && other.menu->shownMap() == nullptr; });
            wait(500);
        });
        std::printf("the next mission begun for both: %s (host %d, other %d)\n",
                    hostNext == 2 && otherNext == 2 ? "yes" : "no", hostNext, otherNext);
        std::printf("the host gone, the other told: %s\n", otherAtMenu ? "yes" : "no");
        passed = passed && hostNext == 2 && otherNext == 2 && otherAtMenu;
    }
    std::printf("%s\n", passed ? "net-play: passed" : "net-play: FAILED");
    return passed ? 0 : 1;
}

const Commands
    kCommands("stawayteam",
              {
                  {"net-play", "<game folder>",
                   "play a network game's start on the game's files: two copies over UDP on this machine, "
                   "the other's order and restart carried out by the host, the host playing on alone, the next "
                   "mission for both, the host leaving",
                   cmdNetPlay},
              });

} // namespace
