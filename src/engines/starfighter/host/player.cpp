// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/host/player.h"

#include "audio/mixer.h"
#include "emulation/x86/directx/dinput.h"
#include "engines/starfighter/host/game_process.h"

#include <chrono>
#include <cmath>
#include <memory>
#include <utility>

namespace reluva::starfighter {

namespace {

// Flips waited for the display's vertical blank; most displays of the time
// were at 60 Hz or more.
constexpr int kFramesPerSecond = 60;

} // namespace

Player::Player(std::filesystem::path installDir, std::filesystem::path saveDir, const Picture &picture,
               audio::Mixer *mixer)
    : _dir(std::move(installDir)), _saveDir(std::move(saveDir)), _picture(picture), _mixer(mixer) {
}

Player::~Player() {
    {
        const std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        if (_game) {
            _game->cpu().requestStop();
            _game->process().requestExit(); // for threads that wait, or are paused
        }
    }
    if (_thread.joinable())
        _thread.join();
}

void Player::start() {
    _thread = std::thread([this] { work(); });
}

void Player::input(const Event &event) {
    const std::lock_guard<std::mutex> lock(_mutex);
    _events.push_back(event);
}

void Player::gamepad(const GamepadState *pad) {
    const std::lock_guard<std::mutex> lock(_mutex);
    _pad = pad ? std::optional<GamepadState>(*pad) : std::nullopt;
}

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height) {
    const std::lock_guard<std::mutex> lock(_mutex);
    if (_frameNumber == _frameTaken)
        return false;
    _frameTaken = _frameNumber;
    pixels = _frame;
    width = _width;
    height = _height;
    return true;
}

uint64_t Player::framesShown() {
    const std::lock_guard<std::mutex> lock(_mutex);
    return _frameNumber;
}

bool Player::mouseHeld() {
    const std::lock_guard<std::mutex> lock(_mutex);
    return _mouseHeld;
}

bool Player::inFlight() {
    const std::lock_guard<std::mutex> lock(_mutex);
    return _inFlight;
}

bool Player::finished(std::string &error) {
    const std::lock_guard<std::mutex> lock(_mutex);
    error = _error;
    return _finished;
}

std::string Player::takeOutput() {
    const std::lock_guard<std::mutex> lock(_mutex);
    return std::exchange(_output, {});
}

bool Player::pause(bool suspend) {
    std::shared_ptr<x86::PauseGate> gate;
    {
        const std::lock_guard<std::mutex> lock(_mutex);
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

void Player::work() {
    {
        const std::lock_guard<std::mutex> lock(_mutex);
        _sticks = _pad.has_value();
    }
    _controls.configure(_settings, _sticks);
    GameProcess game(_dir, _saveDir, _picture, _controls.keys());
    x86::Win32Process &process = game.process();
    process.output = [this](const std::string &text) {
        const std::lock_guard<std::mutex> lock(_mutex);
        if (_output.size() < (1u << 20))
            _output += text + (text.empty() || text.back() != '\n' ? "\n" : "");
    };
    if (_gpu)
        game.directX().drawThreads = x86::DirectX::DrawThreads::kGpu;
    // A frame is shown once the next is given, its drawing done meanwhile.
    game.directX().presentLate = true;
    game.directX().presented = [this](const x86::DirectX::Frame &f) {
        const auto ticks = [] {
            using namespace std::chrono;
            return uint64_t(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count());
        };
        if (const uint64_t wait = _pacer.wait(ticks(), kFramesPerSecond))
            std::this_thread::sleep_for(std::chrono::nanoseconds(wait));
        _pacer.submitted(ticks());
        std::vector<uint32_t> pixels = f.pixels;
        int width = f.width;
        int height = f.height;
        _picture.average(pixels, width, height);
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            _frame = std::move(pixels);
            _width = width;
            _height = height;
            ++_frameNumber;
        }
        drain();
    };
    process.idle = [this] { drain(); };
    process.beforeSuspension = [this] { drain(); };
    {
        const std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        if (_stopping) {
            game.cpu().requestStop();
            process.requestExit();
        }
    }
    drain(); // the controller, which the program looks for as it starts
    const audio::SoundHandle sound =
        _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
    Error e = game.load();
    uint32_t exitCode = 0;
    if (!e)
        e = game.run(exitCode);
    if (_mixer)
        _mixer->stop(sound);
    process.closeSuspension();
    const std::lock_guard<std::mutex> lock(_mutex);
    _game = nullptr;
    _finished = true;
    if (e && !_stopping)
        _error = e.message;
}

void Player::press(uint32_t code, bool down) {
    constexpr uint32_t kNoVirtualKey = 0xff; // the game reads keys by their codes alone
    _game->process().key(kNoVirtualKey, (code & 0x7f) | (code & 0x80 ? 0x100 : 0), down);
}

void Player::letGo() {
    x86::Win32Process &p = _game->process();
    for (const auto &[key, scan] : std::exchange(_heldKeys, {}))
        p.key(key, scan, false);
    for (size_t i = 0; i < _heldButtons.size(); ++i)
        if (std::exchange(_heldButtons[i], false))
            p.mouseButton(int(i), false);
    _pendingX = _pendingY = 0;
}

void Player::moveMouse(const Event &event) {
    x86::Win32Process &p = _game->process();
    if (!_game->mouseHeld()) {
        int left = 0;
        int top = 0;
        if (const auto area = p.clientArea(p.mainWindow())) {
            left = (*area)[0];
            top = (*area)[1];
        }
        p.mouseMoveTo(left + event.mouseX, top + event.mouseY);
        return;
    }
    _pendingX += event.moveX;
    _pendingY += event.moveY;
    const int dx = int(std::trunc(_pendingX));
    const int dy = int(std::trunc(_pendingY));
    _pendingX -= float(dx);
    _pendingY -= float(dy);
    if (dx || dy)
        p.mouseMoveTo(p.cursorX + dx, p.cursorY + dy);
}

void Player::drain() {
    // Another of the game's threads is at it: what's waiting is its to pass on.
    const std::unique_lock<std::mutex> draining(_draining, std::try_to_lock);
    if (!draining)
        return;
    std::deque<Event> events;
    std::optional<GamepadState> pad;
    bool flight = false;
    {
        const std::lock_guard<std::mutex> lock(_mutex);
        if (!_game)
            return;
        events.swap(_events);
        pad = _pad;
        _mouseHeld = _game->mouseHeld();
        _inFlight = flight = _game->inFlight();
    }
    x86::Win32Process &p = _game->process();
    const Controls::Send send = [this](uint32_t code, bool down) { press(code, down); };
    _controls.setFlight(flight, send);
    const GamepadState given = _controls.controller(pad ? &*pad : nullptr);
    // One the game started with stays, let go of, when it's unplugged.
    _game->directInput().setGamepad(0, pad || _sticks ? &given : nullptr);
    for (Event &event : events) {
        if (!_controls.event(event, send))
            continue;
        switch (event.type) {
        // What was held as the window lost focus was let go of where the
        // game couldn't see it.
        case EventType::kFocusLost:
        case EventType::kFocusGained:
            letGo();
            break;
        case EventType::kMouseMove:
            moveMouse(event);
            break;
        case EventType::kMouseDown:
        case EventType::kMouseUp: {
            const int button = event.button == MouseButton::kLeft     ? 0
                               : event.button == MouseButton::kRight  ? 1
                               : event.button == MouseButton::kMiddle ? 2
                                                                      : -1;
            if (button < 0)
                break;
            _heldButtons[size_t(button)] = event.type == EventType::kMouseDown;
            p.mouseButton(button, _heldButtons[size_t(button)]);
            break;
        }
        case EventType::kMouseWheel:
            p.mouseWheel(event.wheelY * 120); // WHEEL_DELTA a notch
            break;
        case EventType::kKeyDown:
        case EventType::kKeyUp: {
            const bool down = event.type == EventType::kKeyDown;
            uint32_t key = 0;
            uint32_t scan = 0;
            if (!x86::windowsKey(event.key, key, scan))
                break;
            if (down)
                _heldKeys[key] = scan;
            else
                _heldKeys.erase(key);
            p.key(key, scan, down);
            break;
        }
        default:
            break;
        }
    }
    using namespace std::chrono;
    _controls.update(uint32_t(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count()), send);
}

} // namespace reluva::starfighter
