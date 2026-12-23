// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/terraglyph/host/player.h"

#include "engines/terraglyph/host/game_process.h"

#include "audio/mixer.h"

#include <algorithm>
#include <utility>

namespace reluva::terraglyph {

Player::Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _mixer(mixer) {
}

Player::~Player() {
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        if (_game)
            _game->cpu().requestStop();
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
    // A button's change elsewhere than the pointer is: the pointer goes
    // there first, as the program moves it only by motion.
    if ((event.type == EventType::kMouseDown || event.type == EventType::kMouseUp) &&
        (event.mouseX != _pointerX || event.mouseY != _pointerY)) {
        Event move;
        move.type = EventType::kMouseMove;
        move.mouseX = event.mouseX;
        move.mouseY = event.mouseY;
        _events.push_back(move);
    }
    _events.push_back(event);
    switch (event.type) {
    case EventType::kKeyDown:
        _keysHeld.insert(event.key);
        break;
    case EventType::kKeyUp:
        _keysHeld.erase(event.key);
        break;
    case EventType::kMouseDown:
        _buttonsHeld.insert(event.button);
        break;
    case EventType::kMouseUp:
        _buttonsHeld.erase(event.button);
        break;
    default:
        break;
    }
    if (event.type == EventType::kMouseMove || event.type == EventType::kMouseDown ||
        event.type == EventType::kMouseUp) {
        _pointerX = event.mouseX;
        _pointerY = event.mouseY;
    }
}

bool Player::suspend(std::chrono::milliseconds timeout) {
    std::shared_ptr<x86::PauseGate> pause;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (!_game || !_pause)
            return false;
        pause = _pause;
        // Given when it goes on.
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
            up.mouseX = _pointerX;
            up.mouseY = _pointerY;
            _events.push_back(up);
        }
        _keysHeld.clear();
        _buttonsHeld.clear();
    }
    // Not under the lock: the game's thread takes it on its way to stopping.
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

bool Player::frame(std::vector<uint32_t> &pixels) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_fresh)
        return false;
    _fresh = false;
    pixels = _frame;
    return true;
}

bool Player::cursorShown() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _cursorShown;
}

bool Player::finished(bool &ended, std::string &error) {
    std::lock_guard<std::mutex> lock(_mutex);
    ended = _ended;
    error = _error;
    return _finished;
}

namespace {

std::function<void(GameProcess &)> &processHook() {
    static std::function<void(GameProcess &)> hook;
    return hook;
}

} // namespace

void Player::setProcessHook(std::function<void(GameProcess &)> hook) {
    processHook() = std::move(hook);
}

void Player::work() {
    GameProcess game(_dir, _saveDir, _mixer);
    if (processHook())
        processHook()(game);
    x86::Win32Process &process = game.process();
    process.messageBox = [this](const std::string &caption, const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        _lastMessage = caption.empty() ? text : caption + ": " + text;
    };
    game.directX().presented = [this](const x86::DirectX::Frame &f) {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _frame.assign(size_t(kWidth) * kHeight, 0);
            const int w = std::min(f.width, kWidth);
            for (int y = 0; y < std::min(f.height, kHeight); ++y)
                for (int x = 0; x < w; ++x)
                    _frame[size_t(y) * kWidth + size_t(x)] =
                        f.pixels[size_t(y) * size_t(f.width) + size_t(x)] & 0xffffff;
            _fresh = true;
        }
        drain(true);
    };
    // Its loop never waits: it polls for messages, then reads DirectInput
    // (running.md). Between frames, only the pointer's moves.
    process.idle = [this] { drain(false); };
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        _pause = process.suspensionHandle();
        if (_stopping)
            game.cpu().requestStop();
    }
    const audio::SoundHandle sound =
        _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
    Error e = game.load();
    if (!e)
        e = game.attach();
    if (!e) {
        uint32_t exitCode = 0;
        e = game.run(exitCode);
    }
    if (_mixer)
        _mixer->stop(sound);
    std::lock_guard<std::mutex> lock(_mutex);
    _game = nullptr;
    _pause->close();
    _finished = true;
    _ended = !e || process.exited.has_value();
    if (e && !_ended && !_stopping)
        _error = e.message;
    else if (_ended)
        _error = _lastMessage;
}

void Player::drain(bool frameShown) {
    if (!_game)
        return;
    x86::Win32Process &p = _game->process();
    // The program reads DirectInput's state, not its changes, once a frame
    // (0x43f4a0): a press and its release in one frame would leave it only
    // the release to see. So one button or key change a frame. It finds
    // what's under the pointer a frame before it acts on a button, so a
    // button's change waits a frame after the pointer moves.
    std::deque<Event> events;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _cursorShown = p.cursorShown();
        while (!_events.empty()) {
            const EventType type = _events.front().type;
            const bool button = type == EventType::kMouseDown || type == EventType::kMouseUp;
            const bool change = button || type == EventType::kKeyDown || type == EventType::kKeyUp;
            if (change && (!frameShown || (button && _pointerMoved)))
                break;
            events.push_back(_events.front());
            _events.pop_front();
            if (type == EventType::kMouseMove)
                _pointerMoved = true;
            if (change)
                break;
        }
        if (frameShown)
            _pointerMoved = false;
    }
    for (const Event &ev : events) {
        switch (ev.type) {
        case EventType::kMouseMove:
            _game->pointTo(ev.mouseX, ev.mouseY);
            break;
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

} // namespace reluva::terraglyph
