// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/host/player.h"

#include "engines/hasbroclassic/host/game_process.h"
#include "engines/hasbroclassic/host/resuming.h"

#include <algorithm>
#include <atomic>
#include <utility>

namespace reluva::hasbroclassic {

namespace {

// The least time a turn of the program's main loop takes. It turns without
// end, and moves its animations on once more than 25 ms have passed since
// it last did (0x56170d, 0x4d7c0f). It looks at the clock once a turn, so
// held to a display's 60 a second it would move on every 33 ms, not 26,
// and play a fifth slower (running.md).
constexpr std::chrono::milliseconds kTurnTime{2};
// The least time from one picture kept for the engine to the next: far
// fewer than are drawn, and more than a display shows.
constexpr std::chrono::milliseconds kPictureTime{5};
// How far the program's clock is moved on each turn when it's hurried, as on
// the way to a saved game: past the 25 ms its animations wait for.
constexpr uint32_t kHurriedStep = 26;
// How long the program may draw without looking for a message before a
// picture is kept in the middle of it, which may be drawn in part.
constexpr std::chrono::milliseconds kBusyPictureTime{50};

// The date a fixed clock's runs all see: noon on Monday the 1st of March
// 1999, UTC, with no time zone.
void fixDate(x86::Win32Process &process) {
    auto date = [](x86::Cpu &c) {
        if (!c.valid(c.arg(0), 16))
            return 0u;
        const uint16_t words[8] = {1999, 3, 1, 1, 12, 0, 0, 0};
        for (uint32_t i = 0; i < 8; ++i)
            c.write16(c.arg(0) + 2 * i, words[i]);
        return 0u;
    };
    process.provideStdcall("KERNEL32.dll", "GetLocalTime", 1, date);
    process.provideStdcall("KERNEL32.dll", "GetSystemTime", 1, date);
    // TIME_ZONE_INFORMATION, 172 bytes: a bias of 0 and no changes.
    process.provideStdcall("KERNEL32.dll", "GetTimeZoneInformation", 1, [](x86::Cpu &c) {
        if (!c.valid(c.arg(0), 172))
            return 0xffffffffu;
        for (uint32_t i = 0; i < 172; i += 4)
            c.write32(c.arg(0) + i, 0);
        return 0u; // TIME_ZONE_ID_UNKNOWN
    });
}

} // namespace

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

void Player::setSavedGame(SavedGame save, int player) {
    _resuming = std::make_unique<Resuming>(std::move(save), player);
    _skipOpeningMovies = true;
}

void Player::start() {
    _thread = std::thread([this] { work(); });
}

void Player::input(const Event &event) {
    std::lock_guard<std::mutex> lock(_mutex);
    // Moves still waiting become one, as on Windows: the program takes a
    // message a turn, and would trail behind a mouse that sends more.
    if (event.type == EventType::kMouseMove && !_events.empty() && _events.back().type == EventType::kMouseMove)
        _events.pop_back();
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
    case EventType::kFocusLost: // the releases go to another window
        letGo();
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
        up.mouseX = _pointerX;
        up.mouseY = _pointerY;
        _events.push_back(up);
    }
    _keysHeld.clear();
    _buttonsHeld.clear();
}

bool Player::suspend(std::chrono::milliseconds timeout) {
    std::shared_ptr<x86::PauseGate> pause;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (!_game || !_pause || _game->directPlay().inSession())
            return false;
        pause = _pause;
        letGo(); // given when it goes on
    }
    // Not under the lock: the game's thread takes it on its way to stopping.
    return pause->suspend(timeout);
}

bool Player::inSession() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _game && _game->directPlay().inSession();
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

bool Player::pointerShown() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _pointerShown;
}

bool Player::finished(bool &ended, std::string &error) {
    std::lock_guard<std::mutex> lock(_mutex);
    ended = _ended;
    error = _error;
    return _finished;
}

void Player::work() {
    GameProcess game(_dir, _saveDir, _mixer, _withCd, _sockets);
    game.directPlay().network = _network;
    if (_skipOpeningMovies)
        game.setSkipOpeningMovies();
    x86::Win32Process &process = game.process();
    process.messageBox = [this](const std::string &caption, const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        _lastMessage = caption.empty() ? text : caption + ": " + text;
    };
    game.directX().presented = [this](const x86::DirectX::Frame &) {
        if (!_instructionsPerMs && !_resuming)
            keepPicture(kBusyPictureTime);
    };
    // Its main loop looks for a message once a turn, and seldom finds one.
    process.idle = [this] {
        // Hurried, its waits are cut short, a step of its animations to a turn.
        if (_resuming || _hurried) {
            _ahead += kHurriedStep;
        } else if (!_instructionsPerMs) {
            std::this_thread::sleep_until(_turnedAt + kTurnTime);
            _turnedAt = std::chrono::steady_clock::now();
        }
        // On a fixed clock each turn's is kept, or which one a step sees would go by the host's.
        if (resumed())
            keepPicture(_instructionsPerMs ? std::chrono::milliseconds(0) : kPictureTime);
        drain();
    };
    std::atomic<uint64_t> idleMs{0};
    if (_instructionsPerMs) {
        process.milliseconds = [&game, &idleMs, ipm = _instructionsPerMs] {
            return uint32_t(game.cpu().executed() / ipm + idleMs);
        };
        process.idleTick = [&idleMs] { ++idleMs; };
        fixDate(process);
    }
    process.milliseconds = [this, clock = process.milliseconds] { return clock() + _ahead; };
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        _pause = process.suspensionHandle();
        _frame.assign(size_t(kWidth) * kHeight, 0xff000000u);
        if (_stopping)
            game.cpu().requestStop();
    }
    if (_setup)
        _setup(game);
    _sound = _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
    if (_mixer && _resuming)
        _mixer->setVolume(_sound, 0);
    uint32_t exitCode = 0;
    Error e = game.load();
    if (!e)
        e = game.run(exitCode);
    if (_mixer)
        _mixer->stop(_sound);
    std::lock_guard<std::mutex> lock(_mutex);
    _game = nullptr;
    _pause->close();
    _finished = true;
    _ended = !e || process.exited.has_value();
    if (!_resumeError.empty())
        _error = _resumeError;
    else if (e && !_ended && !_stopping)
        _error = e.message;
    else if (_ended && process.exited.value_or(exitCode) != 0)
        _error = _lastMessage;
}

void Player::keepPicture(std::chrono::milliseconds since) {
    const x86::DirectX::Frame &shown = _game->directX().frame();
    if (shown.number == _keptNumber || shown.width != kWidth || shown.height != kHeight)
        return;
    const auto now = std::chrono::steady_clock::now();
    if (now - _keptAt < since)
        return;
    _keptNumber = shown.number;
    _keptAt = now;
    std::lock_guard<std::mutex> lock(_mutex);
    _frame = shown.pixels;
    _fresh = true;
    _pointerShown = _game->process().cursorShown();
}

bool Player::resumed() {
    if (!_resuming || !_resumeError.empty())
        return !_resuming;
    const Error e = _resuming->turn(_game->cpu(), _game->process().milliseconds());
    if (e) {
        _resumeError = "The saved game can't be loaded: " + e.message + ".";
        _game->cpu().requestStop();
    } else if (_resuming->loaded()) {
        _resuming.reset();
        if (_mixer)
            _mixer->setVolume(_sound, audio::kMaxVolume);
        return true;
    }
    return false;
}

void Player::drain() {
    x86::Win32Process &p = _game->process();
    // The frame is only written on this thread, so it's read without the lock.
    if (_onTurn && !_onTurn(p.milliseconds ? p.milliseconds() : 0, _frame)) {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        _game->cpu().requestStop();
    }
    std::deque<Event> events;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        events.swap(_events);
    }
    // What's pressed meanwhile would be the player's answer to a screen they aren't shown.
    if (_resuming)
        return;
    for (const Event &ev : events) {
        switch (ev.type) {
        // The program's window is the whole screen, so the picture's places are the screen's.
        case EventType::kMouseMove:
            p.mouseMoveTo(ev.mouseX, ev.mouseY);
            break;
        case EventType::kMouseDown:
        case EventType::kMouseUp: {
            p.mouseMoveTo(ev.mouseX, ev.mouseY);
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

} // namespace reluva::hasbroclassic
