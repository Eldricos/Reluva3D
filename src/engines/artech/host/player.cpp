// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/artech/host/player.h"

#include "audio/mixer.h"
#include "emulation/x86/pause_gate.h"
#include "engines/artech/host/game_process.h"

#include <cmath>

namespace reluva::artech {

Player::Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _mixer(mixer) {
}

Player::~Player() {
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        if (_game) {
            _game->cpu().requestStop();
            _game->process().requestExit(); // for a thread waiting
        }
        // A program held by suspend() would never reach its stop.
        if (_pause)
            _pause->close();
    }
    if (_thread.joinable())
        _thread.join();
}

void Player::start() {
    _thread = std::thread([this] { work(); });
}

void Player::input(const Event &event) {
    std::lock_guard<std::mutex> lock(_mutex);
    _events.push_back(event);
    if (event.type == EventType::kKeyDown)
        _keysHeld.insert(event.key);
    else if (event.type == EventType::kKeyUp)
        _keysHeld.erase(event.key);
    else if (event.type == EventType::kMouseDown)
        _buttonsHeld.insert(event.button);
    else if (event.type == EventType::kMouseUp)
        _buttonsHeld.erase(event.button);
}

bool Player::suspend(std::chrono::milliseconds timeout) {
    std::shared_ptr<x86::PauseGate> pause;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (!_game || !_pause)
            return false;
        pause = _pause;
        // Taken when it goes on.
        for (const uint32_t key : _keysHeld) {
            Event up;
            up.type = EventType::kKeyUp;
            up.key = key;
            _events.push_back(up);
        }
        for (const MouseButton button : _buttonsHeld) {
            Event up;
            up.type = EventType::kMouseUp;
            up.button = button;
            _events.push_back(up);
        }
        _keysHeld.clear();
        _buttonsHeld.clear();
    }
    // Not under the lock: the game's thread takes it as it drains input.
    return pause->suspend(timeout);
}

void Player::resume() {
    std::shared_ptr<x86::PauseGate> pause;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        pause = _pause;
    }
    if (pause)
        pause->resume();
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

void Player::work() {
    GameProcess game(_dir, _saveDir);
    x86::Win32Process &process = game.process();
    // Each frame shown is kept for the engine, then the input waiting is
    // taken; it's also taken whenever the program looks for a message and
    // finds none. The game keeps its own time by a multimedia timer
    // (0x437740), so frames aren't paced here.
    game.directX().presented = [this](const x86::DirectX::Frame &f) {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _frame = f.pixels;
            _width = f.width, _height = f.height;
            ++_frameNumber;
        }
        drain();
    };
    process.idle = [this] { drain(); };
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        _pause = process.suspensionHandle();
        if (_stopping) {
            game.cpu().requestStop();
            process.requestExit();
        }
    }
    // The sound card's output, for as long as the game runs.
    const audio::SoundHandle sound =
        _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
    Error e = game.load();
    uint32_t exitCode = 0;
    if (!e)
        e = game.run(exitCode);
    if (_mixer)
        _mixer->stop(sound);
    std::lock_guard<std::mutex> lock(_mutex);
    _game = nullptr;
    _finished = true;
    _ended = !e || process.exited.has_value();
    if (e && !_ended && !_stopping)
        _error = e.message;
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
            // The game reads the mouse's movement and keeps its own
            // pointer from it (0x44f892): whole pixels are passed on, the
            // fractions kept for later.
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
        case EventType::kKeyDown:
        case EventType::kKeyUp: {
            uint32_t vk = 0;
            uint32_t scan = 0;
            if (x86::windowsKey(ev.key, vk, scan))
                p.key(vk, scan, ev.type == EventType::kKeyDown);
            break;
        }
        default:
            break;
        }
    }
}

} // namespace reluva::artech
