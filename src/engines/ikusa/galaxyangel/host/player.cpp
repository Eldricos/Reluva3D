// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/host/player.h"

#include "engines/ikusa/galaxyangel/host/game_process.h"
#include "engines/ikusa/galaxyangel/host/screens.h"

#include "audio/mixer.h"
#include "common/code_page.h"

#include <algorithm>
#include <memory>

namespace reluva::ikusa::galaxyangel {

namespace {

// The game shows a frame at each refresh of the screen, 60 a second.
constexpr std::chrono::nanoseconds kFrameTime{1'000'000'000 / 60};
constexpr std::chrono::milliseconds kLookTime{5}; // as often as the engine gives input
constexpr size_t kMostOutput = 1u << 20;

} // namespace

Player::Player(std::filesystem::path gameDir, std::filesystem::path saveDir,
               const std::map<std::string, std::string> &settings, audio::Mixer *mixer, int resume)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _mixer(mixer), _controls(settings) {
    if (resume > 0)
        _resumer.emplace(resume);
    _resuming = _resumer.has_value();
}

Player::~Player() {
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        if (_game) {
            _game->cpu().requestStop();
            _game->process().closeSuspension(); // a paused program would never stop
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

void Player::gamepad(const GamepadState *pad) {
    std::lock_guard<std::mutex> lock(_mutex);
    _pad = pad ? std::optional(*pad) : std::nullopt;
}

bool Player::isResuming() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _resuming;
}

bool Player::showsPointer() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _showsPointer;
}

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_frameNew)
        return false;
    _frameNew = false;
    pixels.swap(_frame);
    width = _width;
    height = _height;
    return true;
}

bool Player::finished(std::string &error) {
    std::lock_guard<std::mutex> lock(_mutex);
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
    GameProcess game(_dir, _saveDir, _mixer);
    // A frame is shown once the next is given, its drawing done meanwhile.
    game.directX().presentLate = true;
    x86::Win32Process &process = game.process();
    process.output = [this, &process](const std::string &text) {
        const std::string shown = text::toUtf8(process.codePage(), text);
        std::lock_guard<std::mutex> lock(_mutex);
        if (_output.size() < kMostOutput)
            _output += shown + (shown.empty() || shown.back() != '\n' ? "\n" : "");
    };
    // Each frame shown is kept for the engine, then the input waiting is
    // taken; it's also taken whenever the program looks for a message and
    // finds none.
    game.directX().presented = [this](const x86::DirectX::Frame &f) {
        if (resume())
            return;
        const auto now = Clock::now();
        if (_nextFrame > now)
            std::this_thread::sleep_until(_nextFrame);
        _nextFrame = std::max(_nextFrame, now) + kFrameTime;
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _frame = f.pixels;
            _width = f.width;
            _height = f.height;
            _frameNew = true;
        }
        drain();
    };
    process.idle = [this] { drain(); };
    connectControls();
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game; // from here on, as the controls need it
        if (_stopping)
            game.cpu().requestStop();
    }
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
    if (e && _error.empty() && !process.exited && !_stopping)
        _error = text::toUtf8(process.codePage(), e.message);
}

// A control goes to the program as Windows would give it.
void Player::connectControls() {
    _controls.key = [this](uint32_t key, bool down) {
        uint32_t vk = 0;
        uint32_t scan = 0;
        if (x86::windowsKey(key, vk, scan))
            _game->process().key(vk, scan, down);
    };
    _controls.button = [this](int button, bool down) { _game->process().mouseButton(button, down); };
    _controls.wheel = [this](int notches) { _game->process().mouseWheel(notches * 120); }; // Windows' WHEEL_DELTA
    // The game's picture fills its window's client area.
    _controls.pointer = [this](int x, int y) {
        x86::Win32Process &p = _game->process();
        if (const auto area = p.clientArea(p.mainWindow())) {
            x += (*area)[0];
            y += (*area)[1];
        }
        p.mouseMoveTo(x, y);
    };
}

bool Player::resume() {
    if (!_resumer)
        return false;
    if (_pressed) {
        _controls.button(0, false);
        _pressed = false;
    } else if (const auto click = _resumer->next(_game->cpu())) {
        _controls.pointer(click->x, click->y);
        _controls.button(0, true);
        _pressed = true;
    }
    if (_resumer->state() == Resumer::State::kLoading)
        return true;
    const bool failed = _resumer->state() == Resumer::State::kFailed;
    _resumer.reset();
    std::lock_guard<std::mutex> lock(_mutex);
    if (failed) {
        _error = "the game didn't open it. It may still load from the game's own title screen.";
        _game->cpu().requestStop();
    } else {
        _resuming = false;
    }
    return failed;
}

void Player::drain() {
    // The program can look for messages thousands of times a second.
    const auto now = Clock::now();
    std::deque<Event> events;
    std::optional<GamepadState> pad;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_resuming) {
            _events.clear();
            return;
        }
        if (_events.empty() && now < _nextLook)
            return;
        _nextLook = now + kLookTime;
        events.swap(_events);
        pad = _pad;
        _showsPointer = !_game || _game->process().cursorShown();
    }
    if (!_game)
        return;
    _controls.setBattle(shownScreen(_game->cpu()).kind == kBattle);
    for (const Event &event : events)
        _controls.event(event);
    const x86::Win32Process &p = _game->process();
    if (const auto area = p.clientArea(p.mainWindow()))
        _controls.pointerIsAt(p.cursorX - (*area)[0], p.cursorY - (*area)[1]);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    _controls.update(pad ? &*pad : nullptr, _width, _height, uint64_t(ms));
}

} // namespace reluva::ikusa::galaxyangel
