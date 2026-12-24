// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/host/player.h"

#include "audio/mixer.h"
#include "engines/starcraft/host/game_process.h"

namespace reluva::starcraft {

namespace {

constexpr uint32_t kWmClose = 0x10;
constexpr int kWheelDelta = 120;

int buttonNumber(MouseButton button) {
    return button == MouseButton::kLeft     ? 0
           : button == MouseButton::kRight  ? 1
           : button == MouseButton::kMiddle ? 2
                                            : -1;
}

} // namespace

Player::Player(std::filesystem::path install, std::filesystem::path cd, std::filesystem::path saveFolder,
               audio::Mixer *mixer, x86::Winsock::Options network)
    : _install(std::move(install)), _cd(std::move(cd)), _saveFolder(std::move(saveFolder)), _mixer(mixer),
      _network(std::move(network)) {
}

Player::~Player() {
    {
        std::unique_lock lock(_mutex);
        _closing = true;
        if (_gate)
            _gate->close();
        if (_thread.joinable())
            _changed.wait_for(lock, std::chrono::seconds(3), [this] { return _finished; });
        _stopping = true;
        if (_game) {
            _game->cpu().requestStop();
            _game->process().requestExit(); // for a thread waiting for a message
        }
    }
    if (_thread.joinable())
        _thread.join();
}

void Player::start() {
    _thread = std::thread([this] { work(); });
}

void Player::input(const Event &event) {
    std::lock_guard lock(_mutex);
    _events.push_back(event);
}

bool Player::suspend(std::chrono::milliseconds timeout) {
    std::shared_ptr<x86::PauseGate> gate;
    {
        std::lock_guard lock(_mutex);
        gate = _gate;
        Event lost;
        lost.type = EventType::kFocusLost;
        _events.push_back(lost);
    }
    // Not under the lock, which the game's thread takes on its way to stopping.
    return gate && gate->suspend(timeout);
}

void Player::resume() {
    std::shared_ptr<x86::PauseGate> gate;
    {
        std::lock_guard lock(_mutex);
        gate = _gate;
    }
    if (gate)
        gate->resume();
}

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height) {
    std::lock_guard lock(_mutex);
    if (!_fresh)
        return false;
    _fresh = false;
    pixels = _frame;
    width = _width;
    height = _height;
    return true;
}

void Player::waitForFrame(std::chrono::milliseconds most) {
    std::unique_lock lock(_mutex);
    _changed.wait_for(lock, most, [this] { return _fresh || _finished; });
}

bool Player::pointerShown() {
    std::lock_guard lock(_mutex);
    return _pointerShown;
}

bool Player::takesCommands() {
    std::lock_guard lock(_mutex);
    return _takesCommands;
}

bool Player::onNetwork() {
    std::lock_guard lock(_mutex);
    return _onNetwork;
}

bool Player::finished(std::string &error) {
    std::lock_guard lock(_mutex);
    error = _error;
    return _finished;
}

void Player::work() {
    GameProcess game(_install, _cd, _saveFolder, _mixer, _network);
    x86::Win32Process &process = game.process();
    process.messageBox = [this](const std::string &caption, const std::string &text) {
        std::lock_guard lock(_mutex);
        _lastMessage = caption.empty() ? text : caption + ": " + text;
    };
    game.directX().presented = [this](const x86::DirectX::Frame &shown) {
        {
            std::lock_guard lock(_mutex);
            _frame = shown.pixels;
            _width = shown.width;
            _height = shown.height;
            _fresh = true;
        }
        _changed.notify_all();
        drain();
    };
    process.beforeSuspension = [this] { drain(); };
    process.idle = [this] { drain(); };
    {
        std::lock_guard lock(_mutex);
        _game = &game;
        _gate = process.suspensionHandle();
        if (_stopping)
            game.cpu().requestStop();
    }
    if (_setup)
        _setup(game);
    const audio::SoundHandle sound =
        _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
    Error err = game.load();
    uint32_t exitCode = 0;
    if (!err)
        err = game.run(exitCode);
    if (_mixer)
        _mixer->stop(sound);
    {
        std::lock_guard lock(_mutex);
        _game = nullptr;
        _gate->close();
        _finished = true;
        if (err && !process.exited && !_stopping)
            _error = err.message;
        else if (!_closing && exitCode != 0)
            _error = _lastMessage;
    }
    _changed.notify_all();
}

void Player::drain() {
    std::deque<Event> events;
    bool close = false;
    {
        std::lock_guard lock(_mutex);
        if (!_game)
            return;
        events.swap(_events);
        const x86::Win32Process &p = _game->process();
        _pointerShown = p.cursorShown() && p.cursor() != 0;
        _takesCommands = _game->takesCommands();
        _onNetwork = _game->onNetwork();
        close = _closing && !_closeSent;
    }
    for (const Event &event : events)
        give(event);
    if (close) {
        _closeSent = true;
        x86::Win32Process &p = _game->process();
        p.postMessage(p.mainWindow(), kWmClose, 0, 0);
    }
}

void Player::give(const Event &event) {
    x86::Win32Process &p = _game->process();
    switch (event.type) {
    case EventType::kFocusLost:
        releaseHeld();
        break;
    case EventType::kMouseMove:
        p.mouseMoveTo(event.mouseX, event.mouseY);
        break;
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        p.mouseMoveTo(event.mouseX, event.mouseY);
        if (const int button = buttonNumber(event.button); button >= 0) {
            _heldButtons[size_t(button)] = event.type == EventType::kMouseDown;
            p.mouseButton(button, _heldButtons[size_t(button)]);
        }
        break;
    case EventType::kMouseWheel:
        p.mouseWheel(event.wheelY * kWheelDelta);
        break;
    case EventType::kKeyDown:
    case EventType::kKeyUp: {
        uint32_t virtualKey = 0;
        uint32_t scan = 0;
        if (!x86::windowsKey(event.key, virtualKey, scan))
            break;
        if (event.type == EventType::kKeyDown)
            _heldKeys[virtualKey] = scan;
        else
            _heldKeys.erase(virtualKey);
        p.key(virtualKey, scan, event.type == EventType::kKeyDown);
        break;
    }
    default:
        break;
    }
}

void Player::releaseHeld() {
    x86::Win32Process &p = _game->process();
    for (const auto &[virtualKey, scan] : _heldKeys)
        p.key(virtualKey, scan, false);
    _heldKeys.clear();
    for (size_t i = 0; i < _heldButtons.size(); ++i)
        if (_heldButtons[i])
            p.mouseButton(int(i), false);
    _heldButtons.fill(false);
}

} // namespace reluva::starcraft
