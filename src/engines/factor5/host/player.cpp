// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/host/player.h"

#include "audio/mixer.h"
#include "engines/factor5/host/game_process.h"

#include <cmath>
#include <cstddef>
#include <memory>
#include <utility>

namespace reluva::factor5 {

namespace {

// The display's: the game's flips waited for its vertical blank. Only
// flight has been checked at other rates.
constexpr int kMenuFramesPerSecond = 60;
constexpr uint32_t kWmClose = 0x10;
constexpr int kWheelDelta = 120; // a notch of the wheel
constexpr size_t kMostOutput = 1u << 20;

} // namespace

int flightRate(std::string_view setting) {
    for (const auto &[name, rate] : {std::pair{"30", 30}, {"120", 120}, {"144", 144}})
        if (setting == name)
            return rate;
    return 60;
}

Player::Player(std::filesystem::path install, std::filesystem::path cdData, std::filesystem::path saveFolder,
               audio::Mixer *mixer, const std::map<std::string, std::string> &settings)
    : _install(std::move(install)), _cdData(std::move(cdData)), _saveFolder(std::move(saveFolder)), _mixer(mixer) {
    if (const auto commandLine = settings.find("commandline"); commandLine != settings.end())
        _commandLine = commandLine->second;
    if (const auto rate = settings.find("framerate"); rate != settings.end())
        _flightRate = flightRate(rate->second);
    if (const auto forces = settings.find("forcefeedback"); forces != settings.end())
        _forces = forces->second != "off";
    _controls.configure(settings);
}

Player::~Player() {
    {
        std::unique_lock<std::mutex> lock(_mutex);
        _closing = true;
        if (_game) {
            _game->process().closeSuspension(); // a paused game has to run to end
            // Its menus don't heed the closed window (0x5876c3); their
            // choices are saved as they're made.
            if (_mouseSteers)
                _frameReady.wait_for(lock, std::chrono::seconds(3), [this] { return _finished; });
        }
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

bool Player::pause(bool suspend) {
    std::shared_ptr<x86::PauseGate> gate;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_game && !_stopping)
            gate = _game->process().suspensionHandle();
        if (suspend)
            _pad = {};
    }
    if (!gate)
        return !suspend;
    if (suspend)
        return gate->suspend(std::chrono::milliseconds(500));
    gate->resume();
    return true;
}

void Player::input(const Event &event) {
    std::lock_guard<std::mutex> lock(_mutex);
    _events.push_back(event);
}

void Player::controller(const GamepadState &pad) {
    std::lock_guard<std::mutex> lock(_mutex);
    _pad = pad;
}

GamepadForce Player::force() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _game ? _game->force(_pad.wheel) : GamepadForce{};
}

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height,
                   std::shared_ptr<const x86::DirectX::Scene> &scene) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_frameWaiting)
        return false;
    _frameWaiting = false;
    pixels.swap(_frame);
    scene = std::move(_scene);
    width = _width;
    height = _height;
    return true;
}

void Player::waitForFrame(std::chrono::milliseconds most) {
    std::unique_lock<std::mutex> lock(_mutex);
    _frameReady.wait_for(lock, most, [this] { return _frameWaiting || _finished; });
}

bool Player::mouseSteers() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _mouseSteers;
}

bool Player::finished(std::string &error) {
    std::lock_guard<std::mutex> lock(_mutex);
    error = _error;
    return _finished;
}

std::string Player::takeOutput() {
    std::lock_guard<std::mutex> lock(_mutex);
    return std::exchange(_output, {});
}

void Player::write(const std::string &text) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_output.size() < kMostOutput)
        _output += text + (text.empty() || text.back() != '\n' ? "\n" : "");
}

void Player::work() {
    GameProcess game(_install, _cdData, _saveFolder, _commandLine, _forces);
    x86::Win32Process &process = game.process();
    process.output = [this](const std::string &text) { write(text); };
    process.messageBox = [this](const std::string &caption, const std::string &text) { write(caption + ": " + text); };
    if (_keepScenes)
        game.directX().sceneCapture = x86::DirectX::SceneCapture::kInstead;
    game.directX().presented = [this](const x86::DirectX::Frame &f) {
        using namespace std::chrono;
        const auto now = [] {
            return uint64_t(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count());
        };
        const int rate = _game->flying() ? _flightRate : kMenuFramesPerSecond;
        if (const uint64_t wait = _pacer.wait(now(), rate))
            std::this_thread::sleep_for(nanoseconds(wait));
        _pacer.submitted(now());
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _frame = f.pixels;
            _scene = f.scene;
            _width = f.width;
            _height = f.height;
            _frameWaiting = true;
        }
        _frameReady.notify_all();
        _pointer.frameShown();
        drain(true);
    };
    process.beforeSuspension = [this] { drain(false); };
    process.idle = [this] { drain(false); };
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        if (_stopping) {
            game.cpu().requestStop();
            process.requestExit();
        }
    }
    const audio::SoundHandle sound =
        _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
    uint32_t exitCode = 0;
    Error e = game.load();
    if (!e && _wideWidth && !game.flyWide(_wideWidth))
        write("Widescreen: only for release 1.3, so it's flown at 4:3.");
    if (!e)
        e = game.run(exitCode);
    if (_mixer)
        _mixer->stop(sound);
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = nullptr;
        _finished = true;
        if (e && !process.exited && !_stopping)
            _error = e.message;
    }
    _frameReady.notify_all();
}

void Player::drain(bool frameShown) {
    std::deque<Event> events;
    bool close = false;
    GameProcess *game = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        game = _game;
        if (!game)
            return;
        const bool menu = game->pointer().has_value();
        _menuSeen = _menuSeen || menu;
        _mouseSteers = !game->pointerKnown() || (_menuSeen && !menu);
        events.swap(_events);
        _playersPad = _pad;
        close = _closing && !_closeSent && game->process().mainWindow();
        _closeSent = _closeSent || close;
    }
    if (close)
        game->process().postMessage(game->process().mainWindow(), kWmClose, 0, 0);
    const FlightControls::SendKey send = [this](uint8_t code, bool down) { pressKey(code, down); };
    if (_controls.active()) {
        const auto pilot = game->flying();
        _controls.setFlight(pilot.has_value(), pilot.value_or(PilotControls{}), send);
    } else {
        game->setController(_playersPad);
    }
    for (Event &event : events)
        if (!_controls.active() || !_controls.event(event, send))
            apply(event);
    if (_controls.active() && frameShown)
        updateControls();
    followPointer();
}

void Player::updateControls() {
    GamepadState pad = _playersPad;
    _controls.update(pad, [this](uint8_t code, bool down) { pressKey(code, down); });
    _game->setController(std::move(pad));
    const uint16_t buttons = _controls.mouseButtons();
    for (int i = 0; i < 3; ++i)
        if ((buttons ^ _controlsButtons) & (1u << i))
            _game->process().mouseButton(i, (buttons & (1u << i)) != 0);
    _controlsButtons = buttons;
}

void Player::pressKey(uint8_t code, bool down) {
    // The keys in Reluva's codes, which Windows' are known by.
    for (uint32_t key = 1; key <= key::kRAlt; ++key) {
        uint32_t virtualKey = 0;
        uint32_t scanCode = 0;
        if (x86::windowsKey(key, virtualKey, scanCode) && directInputKey(key) == code)
            return _game->process().key(virtualKey, scanCode, down);
    }
}

void Player::followPointer() {
    const auto at = _game->pointer();
    if (!at)
        return _pointer.reset();
    if (const auto [dx, dy] = _pointer.movement(*at); dx || dy) {
        x86::Win32Process &p = _game->process();
        p.mouseMoveTo(p.cursorX + dx, p.cursorY + dy);
    }
}

void Player::releaseHeld() {
    x86::Win32Process &p = _game->process();
    for (const auto &[virtualKey, scanCode] : _heldKeys)
        p.key(virtualKey, scanCode, false);
    _heldKeys.clear();
    for (size_t i = 0; i < _heldButtons.size(); ++i)
        if (std::exchange(_heldButtons[i], false))
            p.mouseButton(int(i), false);
}

void Player::apply(const Event &event) {
    x86::Win32Process &p = _game->process();
    switch (event.type) {
    case EventType::kFocusLost:
    case EventType::kFocusGained:
        releaseHeld();
        _movement = {};
        break;
    case EventType::kMouseMove: {
        if (_game->pointer()) {
            _pointer.moveTo(event.mouseX, event.mouseY);
            break;
        }
        _movement[0] += event.moveX;
        _movement[1] += event.moveY;
        const int dx = int(std::trunc(_movement[0]));
        const int dy = int(std::trunc(_movement[1]));
        _movement[0] -= float(dx);
        _movement[1] -= float(dy);
        if (dx || dy)
            p.mouseMoveTo(p.cursorX + dx, p.cursorY + dy);
        break;
    }
    case EventType::kMouseDown:
    case EventType::kMouseUp: {
        const int button = event.button == MouseButton::kLeft     ? 0
                           : event.button == MouseButton::kRight  ? 1
                           : event.button == MouseButton::kMiddle ? 2
                                                                  : -1;
        if (button < 0)
            break;
        if (_game->pointer()) {
            _pointer.moveTo(event.mouseX, event.mouseY);
            followPointer();
        }
        _heldButtons[size_t(button)] = event.type == EventType::kMouseDown;
        p.mouseButton(button, _heldButtons[size_t(button)]);
        break;
    }
    case EventType::kMouseWheel:
        p.mouseWheel(event.wheelY * kWheelDelta);
        break;
    case EventType::kKeyDown:
    case EventType::kKeyUp: {
        uint32_t virtualKey = 0;
        uint32_t scanCode = 0;
        if (!x86::windowsKey(event.key, virtualKey, scanCode))
            break;
        const bool down = event.type == EventType::kKeyDown;
        if (down)
            _heldKeys[virtualKey] = scanCode;
        else
            _heldKeys.erase(virtualKey);
        p.key(virtualKey, scanCode, down);
        break;
    }
    default:
        break;
    }
}

} // namespace reluva::factor5
