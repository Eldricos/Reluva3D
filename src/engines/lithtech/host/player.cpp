// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/lithtech/host/player.h"

#include "engines/lithtech/host/game_process.h"
#include "emulation/x86/directx/dinput.h"

#include "audio/mixer.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <utility>

namespace reluva::lithtech {

namespace {

// The display's vertical blanks, which its flips wait for.
constexpr double kFrameMs = 1000.0 / 60;
constexpr auto kQuitTime = std::chrono::seconds(3);

} // namespace

Player::Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _mixer(mixer) {
}

Player::~Player() {
    {
        std::unique_lock<std::mutex> lock(_mutex);
        _closing = true;
        if (_pause)
            _pause->close(); // a program held by suspend() would never quit
        if (_game)
            _changed.wait_for(lock, kQuitTime, [this] { return _finished; });
        _stopping = true;
        if (_game) {
            _game->cpu().requestStop();
            _game->process().requestExit(); // for threads that wait
        }
    }
    if (_thread.joinable())
        _thread.join();
}

void Player::start() {
    _thread = std::thread([this] { work(); });
}

void Player::input(const Event &event) {
    std::lock_guard<std::mutex> lock(_mutex);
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
    case EventType::kFocusLost:
        letGo();
        break;
    default:
        break;
    }
    _events.push_back(event);
}

void Player::letGo() {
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

bool Player::suspend(std::chrono::milliseconds timeout) {
    std::shared_ptr<x86::PauseGate> pause;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (!_game)
            return false;
        pause = _pause;
        letGo();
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

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_fresh)
        return false;
    _fresh = false;
    pixels = _frame;
    width = _width;
    height = _height;
    return true;
}

void Player::waitForFrame(std::chrono::milliseconds most) {
    std::unique_lock<std::mutex> lock(_mutex);
    _changed.wait_for(lock, most, [this] { return _fresh || _finished; });
}

bool Player::finished(std::string &error) {
    std::lock_guard<std::mutex> lock(_mutex);
    error = _error;
    return _finished;
}

void Player::work() {
    GameProcess game(_dir, _saveDir);
    x86::Win32Process &process = game.process();
    process.messageBox = [this](const std::string &caption, const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        _lastMessage = caption.empty() ? text : caption + ": " + text;
    };
    uint64_t frames = 0;
    game.directX().presented = [this, &frames](const x86::DirectX::Frame &f) {
        if (f.width <= 0 || f.height <= 0)
            return;
        pace();
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _frame = f.pixels;
            _width = f.width;
            _height = f.height;
            _fresh = true;
        }
        _changed.notify_all();
        ++frames;
        if (_onFrame)
            _onFrame(frames, f.pixels, f.width, f.height);
        drain();
    };
    std::atomic<uint64_t> idleMs{0};
    if (_instructionsPerMs) {
        process.milliseconds = [&game, &idleMs, ipm = _instructionsPerMs] {
            return uint32_t(game.cpu().executed() / ipm + idleMs);
        };
        process.idleTick = [&idleMs] { ++idleMs; };
        process.fixedDate = x86::Win32Process::kTestDate;
    }
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        _pause = process.suspensionHandle();
        givePad();
        if (_stopping)
            game.cpu().requestStop();
    }
    if (_setup)
        _setup(game);
    const audio::SoundHandle sound =
        _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
    Error e = game.load();
    if (!e) {
        uint32_t exitCode = 0;
        e = game.run(exitCode);
    }
    if (_mixer)
        _mixer->stop(sound);
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = nullptr;
        _pause->close();
        _finished = true;
        const bool ended = !e || process.exited.has_value();
        if (ended)
            _error = _lastMessage;
        else if (!_stopping)
            _error = e.message;
    }
    _changed.notify_all();
}

void Player::gamepad(const GamepadState *pad) {
    const std::lock_guard<std::mutex> lock(_mutex);
    _pad = pad ? std::optional(*pad) : std::nullopt;
    if (_game)
        givePad();
}

void Player::givePad() {
    if (!_joystick)
        return;
    std::optional<GamepadState> pad = _pad;
    if (pad)
        _controls.mask(*pad);
    _game->directInput().setGamepad(0, pad ? &*pad : nullptr);
}

void Player::move(x86::Win32Process &process, float across, float down) {
    // Its pointer goes by the movement alone, and it puts Windows' back in
    // the middle each time round its loop (0x1ca699f).
    _moveX += across;
    _moveY += down;
    const int dx = int(std::trunc(_moveX));
    const int dy = int(std::trunc(_moveY));
    _moveX -= float(dx);
    _moveY -= float(dy);
    if (dx || dy)
        process.mouseMoveTo(process.cursorX + dx, process.cursorY + dy);
}

void Player::pace() {
    // The other threads run while this one waits, the sound's among them.
    // A late frame doesn't make the next ones hurry.
    x86::Win32Process &p = _game->process();
    const double now = p.milliseconds();
    if (now < _nextFrame)
        p.wait([] { return false; }, uint32_t(std::ceil(_nextFrame - now)));
    _nextFrame = std::max(_nextFrame, now - kFrameMs) + kFrameMs;
}

void Player::drain() {
    std::deque<Event> events;
    std::optional<GamepadState> pad;
    bool close = false;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        close = std::exchange(_closing, false);
        pad = _pad;
        // The game looks once a frame at which keys and buttons are down:
        // of a press and its release, the second waits for the next.
        std::set<uint32_t> keys;
        std::set<MouseButton> buttons;
        while (!_events.empty()) {
            const Event &ev = _events.front();
            const bool key = ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp;
            const bool button = ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp;
            if ((key && !keys.insert(ev.key).second) || (button && !buttons.insert(ev.button).second))
                break;
            events.push_back(ev);
            _events.pop_front();
        }
    }
    if (close)
        _game->close();
    x86::Win32Process &p = _game->process();
    const auto press = [&p](uint32_t key, bool down) {
        uint32_t vk = 0;
        uint32_t scan = 0;
        if (x86::windowsKey(key, vk, scan))
            p.key(vk, scan, down);
    };
    if (_controls.active())
        _controls.setPlaying(_game->playing());
    for (Event &ev : events) {
        if (!_controls.pass(ev))
            continue;
        switch (ev.type) {
        case EventType::kMouseMove:
            move(p, ev.moveX, ev.moveY);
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
        case EventType::kKeyUp:
            press(ev.key, ev.type == EventType::kKeyDown);
            break;
        default:
            break;
        }
    }
    if (_controls.active()) {
        _controls.controller(pad ? &*pad : nullptr);
        const Controls::Frame frame = _controls.frame();
        for (const auto &[key, down] : frame.keys)
            press(key, down);
        move(p, frame.aim, 0);
    }
}

} // namespace reluva::lithtech
