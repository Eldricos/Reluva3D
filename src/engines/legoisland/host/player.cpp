// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legoisland/host/player.h"

#include "engines/legoisland/host/game_process.h"
#include "engines/legoisland/host/island_progress.h"

#include "audio/mixer.h"
#include "common/achievements.h"

#include <algorithm>
#include <memory>

namespace reluva::legoisland {

Player::Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _mixer(mixer) {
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

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_frameNumber == _frameTaken)
        return false;
    _frameTaken = _frameNumber;
    pixels = _frame;
    width = _width;
    height = _height;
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

FramePacer::Clock::time_point FramePacer::next(Clock::time_point now) {
    if (_rate <= 0)
        return now;
    const auto frame = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / _rate));
    const Clock::time_point at = std::max(_next, now);
    _next = at + frame;
    return at;
}

void Player::work() {
    GameProcess game(_dir);
    game.setTurningByTime(_turningByTime);
    if (!_saveDir.empty())
        game.setSaveFolder(_saveDir);
    game.setJoystick(_joystick);
    if (_achievements) {
        game.setFairPlay(_achievements->play() == achievements::Play::kFair);
        // What a player loaded had done before isn't done again.
        game.setPlayerLoading([this] { _achievements->interrupt(); });
    }
    // A frame is shown once the next is given, its drawing done meanwhile.
    game.directX().presentLate = true;
    if (_gpu)
        game.directX().drawThreads = x86::DirectX::DrawThreads::kGpu;
    for (const auto &[name, value] : _settings)
        game.setSetting(name, value);
    x86::Win32Process &process = game.process();
    process.output = [this](const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_output.size() < (1u << 20))
            _output += text + (text.empty() || text.back() != '\n' ? "\n" : "");
    };
    // Each frame shown is kept for the engine, then the input waiting is
    // taken; it's also taken whenever the program looks for a message and
    // finds none.
    game.directX().presented = [this](const x86::DirectX::Frame &f) {
        const auto now = FramePacer::Clock::now();
        if (const auto at = _pacer.next(now); at > now)
            std::this_thread::sleep_until(at);
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _frame = f.pixels;
            _width = f.width;
            _height = f.height;
            ++_frameNumber;
        }
        judge();
        drain();
    };
    process.idle = [this] { drain(); };
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        if (_stopping)
            game.cpu().requestStop();
    }
    // The sound card's output, for as long as the game runs.
    const audio::SoundHandle sound =
        _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
    Error e = game.load();
    if (!e && _achievements)
        _progress = std::make_unique<IslandProgress>(game.cpu(), game.libraryBase());
    if (!e)
        e = game.attach();
    uint32_t exitCode = 0;
    if (!e)
        e = game.run(exitCode);
    if (_mixer)
        _mixer->stop(sound);
    _progress.reset(); // it reads the program's memory
    std::lock_guard<std::mutex> lock(_mutex);
    _game = nullptr;
    _finished = true;
    _ended = !e || process.exited.has_value();
    if (e && !_ended && !_stopping)
        _error = e.message;
}

void Player::judge() {
    if (_progress)
        _achievements->tick([this](const std::string &name) { return _progress->fact(name); });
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
    // The pointer is where it is in the game's picture, which fills its
    // window's client area.
    auto moveTo = [&p](const Event &ev) {
        int left = 0;
        int top = 0;
        if (const auto area = p.clientArea(p.mainWindow())) {
            left = (*area)[0];
            top = (*area)[1];
        }
        p.mouseMoveTo(left + ev.mouseX, top + ev.mouseY);
    };
    for (const Event &ev : events) {
        switch (ev.type) {
        // Whatever was held as the window lost or got back focus was let
        // go of where the game couldn't see it, so the game is told now.
        case EventType::kFocusLost:
        case EventType::kFocusGained:
            for (const auto &[vk, scan] : _heldKeys)
                p.key(vk, scan, false);
            _heldKeys.clear();
            for (size_t i = 0; i < _heldButtons.size(); ++i)
                if (_heldButtons[i])
                    p.mouseButton(int(i), false);
            _heldButtons.fill(false);
            _pad = x86::Joysticks::State();
            _game->joysticks().set(0, _pad);
            break;
        case EventType::kMouseMove:
            moveTo(ev);
            break;
        case EventType::kMouseDown:
        case EventType::kMouseUp: {
            const int button = ev.button == MouseButton::kLeft     ? 0
                               : ev.button == MouseButton::kRight  ? 1
                               : ev.button == MouseButton::kMiddle ? 2
                                                                   : -1;
            moveTo(ev);
            if (button >= 0) {
                _heldButtons[size_t(button)] = ev.type == EventType::kMouseDown;
                p.mouseButton(button, ev.type == EventType::kMouseDown);
            }
            break;
        }
        case EventType::kJoyAxis:
            if (ev.joyAxis >= 0 && ev.joyAxis < int(_pad.axes.size()))
                _pad.axes[size_t(ev.joyAxis)] = uint16_t(std::clamp(ev.joyValue, -32768, 32767) + 32768);
            _game->joysticks().set(0, _pad);
            break;
        case EventType::kJoyButtonDown:
        case EventType::kJoyButtonUp:
            if (ev.joyButton >= 0 && ev.joyButton < 32) {
                const uint32_t bit = 1u << ev.joyButton;
                _pad.buttons = ev.type == EventType::kJoyButtonDown ? _pad.buttons | bit : _pad.buttons & ~bit;
            }
            _game->joysticks().set(0, _pad);
            break;
        case EventType::kJoyHat: {
            // Hundredths of a degree clockwise from ahead, a diagonal between.
            const bool up = ev.joyHat & joyhat::kUp;
            const bool right = ev.joyHat & joyhat::kRight;
            const bool down = ev.joyHat & joyhat::kDown;
            const bool left = ev.joyHat & joyhat::kLeft;
            _pad.pov = up && right     ? 4500
                       : down && right ? 13500
                       : down && left  ? 22500
                       : up && left    ? 31500
                       : up            ? 0
                       : right         ? 9000
                       : down          ? 18000
                       : left          ? 27000
                                       : x86::Joysticks::kPovCentred;
            _game->joysticks().set(0, _pad);
            break;
        }
        case EventType::kJoyRemoved: // let go: centred, nothing held
            _pad = x86::Joysticks::State();
            _game->joysticks().set(0, _pad);
            break;
        case EventType::kMouseWheel:
            p.mouseWheel(ev.wheelY * 120); // Windows' WHEEL_DELTA a notch
            break;
        case EventType::kKeyDown:
        case EventType::kKeyUp: {
            uint32_t vk = 0;
            uint32_t scan = 0;
            if (x86::windowsKey(ev.key, vk, scan)) {
                const std::pair<uint32_t, uint32_t> key{vk, scan};
                std::erase(_heldKeys, key);
                if (ev.type == EventType::kKeyDown)
                    _heldKeys.push_back(key);
                p.key(vk, scan, ev.type == EventType::kKeyDown);
            }
            break;
        }
        default:
            break;
        }
    }
}

} // namespace reluva::legoisland
