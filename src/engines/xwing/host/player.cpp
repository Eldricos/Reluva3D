// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/host/player.h"

#include "audio/mixer.h"
#include "engines/xwing/host/flight_stick.h"
#include "engines/xwing/host/game_process.h"

#include <utility>

namespace reluva::xwing {

namespace {

// The display's: the game's flips waited for its vertical blank.
constexpr int kFramesPerSecond = 60;
constexpr uint32_t kWmClose = 0x10;
constexpr int kWheelDelta = 120; // a notch of the wheel
constexpr size_t kMostOutput = 1u << 20;
const char *const kForceJoystick = "Force Feedback Joystick";

} // namespace

Player::Player(std::filesystem::path install, CdFolders cds, std::filesystem::path saveFolder, audio::Mixer *mixer,
               std::string commandLine)
    : _install(std::move(install)), _cds(std::move(cds)), _saveFolder(std::move(saveFolder)),
      _commandLine(std::move(commandLine)), _mixer(mixer) {
}

Player::~Player() {
    {
        std::unique_lock<std::mutex> lock(_mutex);
        _closing = true;
        if (_game) {
            _game->process().closeSuspension(); // a paused game has to run to end
            // In flight it doesn't end when its window is closed.
            if (!_game->flying())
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
        if (_game && suspend && _game->directPlay().inSession())
            return false;
        if (_game && !_stopping)
            gate = _game->process().suspensionHandle();
        if (suspend)
            _joystick = {};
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

void Player::joystick(const x86::Joysticks::State &state) {
    std::lock_guard<std::mutex> lock(_mutex);
    _joystick = state;
}

void Player::setForceFeedback(bool given) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (std::exchange(_forceFeedback, given) != given && _game)
        _game->directInput().setForceJoystick(given ? kForceJoystick : "");
}

GamepadForce Player::force() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _game ? _game->directInput().force() : GamepadForce{};
}

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height,
                   std::shared_ptr<const x86::DirectX::Scene> &scene) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_frameWaiting)
        return false;
    _frameWaiting = false;
    pixels.swap(_frame);
    width = _width;
    height = _height;
    scene = std::move(_scene);
    return true;
}

void Player::waitForFrame(std::chrono::milliseconds most) {
    std::unique_lock<std::mutex> lock(_mutex);
    _frameReady.wait_for(lock, most, [this] { return _frameWaiting || _finished; });
}

bool Player::flying() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _game && _game->flying();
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
    GameProcess game(_install, _cds, _saveFolder, _commandLine);
    // Before the program starts: it looks for joysticks as it does.
    const x86::Joysticks::Device stick = FlightStick::device();
    game.joysticks().connect(0, &stick);
    x86::Win32Process &process = game.process();
    process.output = [this](const std::string &text) { write(text); };
    process.messageBox = [this](const std::string &caption, const std::string &text) { write(caption + ": " + text); };
    game.directX().presented = [this](const x86::DirectX::Frame &f) {
        using namespace std::chrono;
        const auto now = [] {
            return uint64_t(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count());
        };
        if (const uint64_t wait = _pacer.wait(now(), kFramesPerSecond))
            std::this_thread::sleep_for(nanoseconds(wait));
        _pacer.submitted(now());
        _frameX = f.x;
        _frameY = f.y;
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _frame = f.pixels;
            _scene = f.scene;
            _width = f.width;
            _height = f.height;
            _frameWaiting = true;
        }
        _frameReady.notify_all();
        drain();
    };
    if (_across)
        game.useWidescreen(_across, _down);
    if (_keepScenes)
        game.directX().sceneCapture = x86::DirectX::SceneCapture::kInstead;
    process.beforeSuspension = [this] { drain(); };
    game.directPlay().network = _network;
    game.directPlay().log = [this](const std::string &line) { write("network: " + line); };
    process.idle = [this, &game] {
        drain();
        game.directPlay().update();
    };
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        if (_forceFeedback)
            game.directInput().setForceJoystick(kForceJoystick);
        if (_stopping) {
            game.cpu().requestStop();
            process.requestExit();
        }
    }
    const audio::SoundHandle sound =
        _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
    uint32_t exitCode = 0;
    Error e = game.load();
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

void Player::drain() {
    std::deque<Event> events;
    x86::Joysticks::State joystick;
    bool close = false;
    GameProcess *game = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        game = _game;
        if (!game)
            return;
        events.swap(_events);
        joystick = _joystick;
        close = _closing && !_closeSent;
        _closeSent = _closeSent || close;
    }
    if (close)
        game->process().postMessage(game->process().mainWindow(), kWmClose, 0, 0);
    game->joysticks().set(0, joystick);
    // Again and again: a pilot made or loaded brings its own choice.
    if (_keepScenes && !game->flying())
        game->useDirect3D();
    for (const Event &event : events)
        apply(event);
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
        break;
    case EventType::kMouseMove:
        p.mouseMoveTo(_frameX + event.mouseX, _frameY + event.mouseY);
        break;
    case EventType::kMouseDown:
    case EventType::kMouseUp: {
        const int button = event.button == MouseButton::kLeft     ? 0
                           : event.button == MouseButton::kRight  ? 1
                           : event.button == MouseButton::kMiddle ? 2
                                                                  : -1;
        if (button < 0)
            break;
        const bool down = event.type == EventType::kMouseDown;
        if (!down && !_heldButtons[size_t(button)])
            break; // pressed for the flight stick
        p.mouseMoveTo(_frameX + event.mouseX, _frameY + event.mouseY);
        _heldButtons[size_t(button)] = down;
        p.mouseButton(button, down);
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

} // namespace reluva::xwing
