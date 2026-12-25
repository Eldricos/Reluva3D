// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/host/player.h"

#include "engines/scoobydoo/host/game_process.h"
#include "engines/scoobydoo/host/mystery_progress.h"
#include "engines/scoobydoo/host/progress_watch.h"

#include "audio/mixer.h"
#include "common/achievements.h"
#include "common/log.h"

#include <algorithm>
#include <atomic>
#include <cstring>

namespace reluva::scoobydoo {

namespace {

// The program's first thread, which makes the frame and waits on the second.
constexpr uint32_t kMainThread = 0x104;
// The program's milliseconds kept between a button or key change taken and
// the next: more than a frame of its animations, 83 ms most often
// (scripts.md), as its idle handler reads the input only between them
// (0x4110e9).
constexpr uint32_t kChangeGapMs = 100;
// How often the game is judged, at most: it moves on every 33 ms, and finds no message far oftener.
constexpr uint32_t kJudgeGapMs = 10;

// The date and time a fixed clock's runs all see: noon on Monday the 1st
// of October 2001, UTC, with no time zone.
void fixDate(x86::Win32Process &process) {
    auto date = [](x86::Cpu &c) {
        if (!c.valid(c.arg(0), 16))
            return 0u;
        const uint16_t words[8] = {2001, 10, 1, 1, 12, 0, 0, 0};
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

void Player::start() {
    _thread = std::thread([this] { work(); });
}

void Player::input(const Event &event) {
    std::lock_guard<std::mutex> lock(_mutex);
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

uint32_t Player::cursor() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _cursor;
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
    game.movies().mixer = _mixer;
    _picture.assign(size_t(kWidth) * kHeight, 0);
    process.messageBox = [this](const std::string &caption, const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        _lastMessage = caption.empty() ? text : caption + ": " + text;
    };
    process.windowDrawn = [this](uint32_t window, const uint32_t *pixels, int width, int height) {
        _windows[window] = {pixels, width, height};
        compose();
        drain(false);
    };
    // Its message loop never waits: when it finds no message, it moves the
    // game on (running.md).
    process.idle = [this] {
        if (_progress)
            judge(_game->process().milliseconds());
        drain(true);
    };
    std::atomic<uint64_t> idleMs{0};
    if (_instructionsPerMs) {
        process.milliseconds = [&game, &idleMs, ipm = _instructionsPerMs] {
            return uint32_t(game.cpu().executed() / ipm + idleMs);
        };
        process.idleTick = [&idleMs] { ++idleMs; };
        fixDate(process);
    }
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        _pause = game.process().suspensionHandle();
        if (_stopping)
            game.cpu().requestStop();
    }
    if (_setup)
        _setup(game);
    const audio::SoundHandle sound =
        _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
    Error e = game.load();
    if (!e) {
        if (_achievements || _onJudged)
            follow(game);
        uint32_t exitCode = 0;
        e = game.run(exitCode);
    }
    if (_mixer)
        _mixer->stop(sound);
    _progress.reset(); // it reads the program's memory
    std::lock_guard<std::mutex> lock(_mutex);
    _game = nullptr;
    _pause->close();
    _finished = true;
    _ended = !e || process.exited.has_value();
    if (e && !_ended && !_stopping)
        _error = e.message;
    // Its exit code says nothing: WinMain returns 1 however it ends
    // (0x401077). What went wrong is in a message box before it exits.
    else if (_ended)
        _error = _lastMessage;
}

void Player::follow(GameProcess &game) {
    _progress = std::make_unique<MysteryProgress>(game.cpu());
    const auto signingIn = [this] {
        if (_achievements)
            _achievements->interrupt();
    };
    if (Error e = watchProgress(game.cpu(), game.process(), *_progress, signingIn)) {
        log::warning("No achievements: %s", e.message.c_str());
        _progress.reset();
    }
}

void Player::judge(uint32_t ms) {
    if (ms - _judgedAt < kJudgeGapMs)
        return;
    _judgedAt = ms;
    _progress->update();
    if (_onJudged)
        _onJudged(*_progress);
    if (_achievements)
        _achievements->tick([this](const std::string &name) { return _progress->fact(name); });
}

void Player::compose() {
    x86::Win32Process &p = _game->process();
    int left = 0;
    int top = 0;
    if (const auto area = p.clientArea(p.mainWindow())) {
        left = (*area)[0];
        top = (*area)[1];
    }
    // A child is drawn over its parent: windows by how deep they are, then
    // in the order they were made.
    std::vector<std::pair<int, uint32_t>> order;
    for (auto it = _windows.begin(); it != _windows.end();) {
        const x86::Win32Process::Window *w = p.window(it->first);
        if (!w) {
            it = _windows.erase(it);
            continue;
        }
        int depth = 0;
        bool shown = w->visible;
        for (const x86::Win32Process::Window *up = w; up && up->parent && depth < 16; ++depth) {
            up = p.window(up->parent);
            shown = shown && up && up->visible;
        }
        if (shown)
            order.emplace_back(depth, it->first);
        ++it;
    }
    std::sort(order.begin(), order.end());
    std::fill(_picture.begin(), _picture.end(), 0);
    for (const auto &[depth, handle] : order) {
        const Drawn &d = _windows[handle];
        const auto area = p.clientArea(handle);
        // A surface made again since (a window resized) waits for its next drawing.
        if (!area || (*area)[2] != d.width || (*area)[3] != d.height)
            continue;
        const int x = (*area)[0] - left;
        const int y = (*area)[1] - top;
        const int from = std::max(0, -x);
        const int to = std::min(d.width, kWidth - x);
        for (int row = std::max(0, -y); row < std::min(d.height, kHeight - y) && from < to; ++row)
            std::memcpy(&_picture[size_t(y + row) * kWidth + size_t(x + from)],
                        d.pixels + size_t(row) * size_t(d.width) + size_t(from), size_t(to - from) * 4);
    }
    std::lock_guard<std::mutex> lock(_mutex);
    _frame = _picture;
    _fresh = true;
}

void Player::drain(bool idle) {
    if (_onTurn && _game && !_onTurn(_game->process().milliseconds(), _picture)) {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        _game->cpu().requestStop();
    }
    // A press and its release given together, while the game was busy,
    // would leave it only the release to see: so one button or key change
    // at a time, the next once it can have polled.
    const auto isChange = [](EventType type) {
        return type == EventType::kMouseDown || type == EventType::kMouseUp || type == EventType::kKeyDown ||
               type == EventType::kKeyUp;
    };
    std::deque<Event> events;
    bool tookChange = false;
    const uint32_t now = _game ? _game->process().milliseconds() : 0;
    const bool changeDue = !_changeNotPolled && now - _changeTakenAt >= kChangeGapMs;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        while (!_events.empty()) {
            const bool change = isChange(_events.front().type);
            if (change && (!changeDue || tookChange))
                break;
            tookChange |= change;
            events.push_back(_events.front());
            _events.pop_front();
        }
        // The cursor the last input's WM_SETCURSOR chose, now it's been handled.
        if (_game) {
            const x86::Win32Process &p = _game->process();
            _cursor = p.cursorShown() ? x86::Win32Process::cursorResource(p.cursor()) : 0;
        }
    }
    // The input goes to the stage, whose loop is the second thread's; the
    // main thread finding no message says nothing of it (running.md).
    const x86::Win32Process::Thread *thread = _game ? _game->process().currentThread() : nullptr;
    if (tookChange) {
        _changeNotPolled = true;
    } else if (_changeNotPolled && idle && events.empty() && thread && thread->id != kMainThread) {
        _changeNotPolled = false; // it has taken the change, and polls from now
        _changeTakenAt = now;
    }
    if (!_game || events.empty())
        return;
    x86::Win32Process &p = _game->process();
    int left = 0;
    int top = 0;
    if (const auto area = p.clientArea(p.mainWindow())) {
        left = (*area)[0];
        top = (*area)[1];
    }
    for (const Event &ev : events) {
        switch (ev.type) {
        case EventType::kMouseMove:
            p.mouseMoveTo(left + ev.mouseX, top + ev.mouseY);
            break;
        case EventType::kMouseDown:
        case EventType::kMouseUp: {
            p.mouseMoveTo(left + ev.mouseX, top + ev.mouseY);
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

} // namespace reluva::scoobydoo
