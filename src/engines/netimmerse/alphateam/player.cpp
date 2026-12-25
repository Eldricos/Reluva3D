// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/netimmerse/alphateam/player.h"

#include "engines/netimmerse/alphateam/game_process.h"
#include "engines/netimmerse/alphateam/mission_progress.h"

#include "common/achievements.h"

#include <algorithm>
#include <cmath>

namespace reluva::netimmerse::alphateam {

namespace {

// The ` key, which begins a word typed for the interface code: NIBLIK and Enter turn its makers' Puzzle Editor on
// or off (0x10027ed8 and 0x10027cb5 in PE0300.DLL). The game has no other use for it.
constexpr uint32_t kTypingKey = 0xc0; // VK_OEM_3

} // namespace

Player::Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _mixer(mixer) {
}

Player::~Player() {
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        if (_game) {
            _game->cpu().requestStop();
            _game->process().closeSuspension();
        }
    }
    if (_thread.joinable())
        _thread.join();
}

bool Player::pause(bool suspend) {
    std::shared_ptr<x86::PauseGate> gate;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_game && !_finished && !_stopping)
            gate = _game->process().suspensionHandle();
    }
    if (!gate)
        return !suspend;
    if (suspend)
        return gate->suspend(std::chrono::milliseconds(500));
    gate->resume();
    return true;
}

void Player::start() {
    _thread = std::thread([this] { work(); });
}

void Player::input(const Event &event) {
    std::lock_guard<std::mutex> lock(_mutex);
    _events.push_back(event);
}

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_frameNumber == _frameTaken)
        return false;
    _frameTaken = _frameNumber;
    pixels = _frame;
    width = _width, height = _height;
    return true;
}

uint64_t Player::framesShown() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _frameNumber;
}

bool Player::finished(bool &ended, std::string &error) {
    std::lock_guard<std::mutex> lock(_mutex);
    ended = _ended;
    error = _error;
    return _finished;
}

std::string Player::takeOutput() {
    std::lock_guard<std::mutex> lock(_mutex);
    std::string out;
    out.swap(_output);
    return out;
}

void Player::work() {
    GameProcess game(_dir);
    game.setSaveFolder(_saveDir);
    if (fairPlay())
        game.leaveOutEarlierProgress();
    if (_achievements)
        _progress = std::make_unique<MissionProgress>(game.cpu());
    game.a3d().mixer = _mixer;
    x86::Win32Process &process = game.process();
    process.output = [this](const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_output.size() < (1u << 20))
            _output += text + (text.empty() || text.back() != '\n' ? "\n" : "");
    };
    // Each frame shown: kept for the engine; then the input waiting. The
    // input is also taken whenever the program looks for a message and
    // finds none.
    //
    // Frames shown a flip late: a frame's drawing goes on while the program
    // works out the next, about a quarter quicker, for a frame's delay.
    game.directX().presentLate = true;
    game.directX().presented = [this](const x86::DirectX::Frame &f) {
        // A flip waits for the display's vertical blank, as the game's
        // (DDFLIP_WAIT) did on a 60 Hz display: no more frames than are
        // shown, rather than the processor's fill drawing ones nobody sees.
        // A frame that came late doesn't make the next ones hurry.
        {
            using namespace std::chrono;
            const auto ticks = [] {
                return uint64_t(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count());
            };
            if (const auto wait = _flipPacer.wait(ticks(), 60))
                std::this_thread::sleep_for(nanoseconds(wait));
            _flipPacer.submitted(ticks());
        }
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _frame = f.pixels;
            _width = f.width, _height = f.height;
            ++_frameNumber;
        }
        judge();
        drain();
    };
    process.idle = [this] { drain(); };
    process.beforeSuspension = [this] { drain(); };
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        if (_stopping)
            game.cpu().requestStop();
    }
    Error e = game.load();
    if (!e)
        e = game.attach();
    uint32_t exitCode = 0;
    if (!e)
        e = game.run(exitCode);
    process.closeSuspension();
    _progress.reset(); // it reads the program's memory
    std::lock_guard<std::mutex> lock(_mutex);
    _game = nullptr;
    _finished = true;
    _ended = !e || process.exited.has_value();
    if (e && !_ended && !_stopping)
        _error = e.message;
}

void Player::judge() {
    if (!_progress)
        return;
    _progress->update();
    _achievements->tick([this](const std::string &name) { return _progress->fact(name); });
}

bool Player::fairPlay() const {
    return _achievements && _achievements->play() == achievements::Play::kFair;
}

void Player::drain() {
    std::deque<Event> events;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        events.swap(_events);
    }
    if (!_game || events.empty())
        return;
    x86::Win32Process &p = _game->process();
    for (const Event &ev : events) {
        switch (ev.type) {
        case EventType::kMouseMove: {
            // The game reads the pointer's movement, so that's what's
            // passed on: whole pixels, keeping the fractions for later.
            _pendingX += ev.moveX;
            _pendingY += ev.moveY;
            const int dx = int(std::trunc(_pendingX));
            const int dy = int(std::trunc(_pendingY));
            _pendingX -= float(dx);
            _pendingY -= float(dy);
            if (dx || dy)
                p.mouseMoveTo(p.cursorX + dx, p.cursorY + dy);
            break;
        }
        case EventType::kMouseDown:
        case EventType::kMouseUp: {
            const int button = ev.button == MouseButton::kLeft     ? 0
                               : ev.button == MouseButton::kRight  ? 1
                               : ev.button == MouseButton::kMiddle ? 2
                                                                   : -1;
            if (button >= 0)
                p.mouseButton(button, ev.type == EventType::kMouseDown);
            break;
        }
        case EventType::kMouseWheel:
            p.mouseWheel(ev.wheelY * 120); // Windows' WHEEL_DELTA a notch
            break;
        case EventType::kKeyDown:
        case EventType::kKeyUp: {
            uint32_t vk = 0;
            uint32_t scan = 0;
            if (x86::windowsKey(ev.key, vk, scan) && !(vk == kTypingKey && fairPlay()))
                p.key(vk, scan, ev.type == EventType::kKeyDown);
            break;
        }
        default:
            break;
        }
    }
}

} // namespace reluva::netimmerse::alphateam
