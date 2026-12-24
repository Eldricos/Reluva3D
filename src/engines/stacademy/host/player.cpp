// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/host/player.h"

#include "engines/stacademy/host/game_process.h"

#include "audio/mixer.h"

#include <cmath>
#include <utility>

namespace reluva::stacademy {

namespace {

// The program's milliseconds kept between one mouse button's change and the
// next: it only reads the buttons as they are at each of its frames
// (0x542cb4), so a click given whole between two would be missed. More than
// a film's frame, 67 ms.
constexpr uint32_t kButtonGapMs = 70;

// The program's milliseconds after which it's given its input, and what it
// has drawn is shown, though it hasn't looked for messages.
constexpr uint32_t kLongestWithoutInputMs = 100;

// The program's milliseconds since it last took commands for it to be in
// play: it takes them once a frame there.
constexpr uint32_t kInPlayMs = 300;

// Between one Escape and the next, skipping the films before a saved game:
// longer than a film takes to begin.
constexpr uint32_t kSkipMs = 500;

// The date and time a fixed clock's runs all see: noon on Monday the 1st of
// September 1997, UTC, with no time zone.
void fixDate(x86::Win32Process &process) {
    auto date = [](x86::Cpu &c) {
        if (!c.valid(c.arg(0), 16))
            return 0u;
        const uint16_t words[8] = {1997, 9, 1, 1, 12, 0, 0, 0};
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

int buttonNumber(MouseButton button) {
    switch (button) {
    case MouseButton::kLeft:
        return 0;
    case MouseButton::kRight:
        return 1;
    case MouseButton::kMiddle:
        return 2;
    default:
        return -1;
    }
}

// The whole pixels in `amount`, which keeps the rest.
int takeWhole(float &amount) {
    const float whole = std::trunc(amount);
    amount -= whole;
    return int(whole);
}

} // namespace

Player::Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _program(kProgram), _mixer(mixer) {
}

Player::~Player() {
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        if (_game) {
            _game->cpu().requestStop();
            _game->process().requestExit(); // for a thread waiting for a message
        }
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

void Player::queue(const Input &input) {
    // Moves between two of the program's frames add up, however many come.
    if (input.kind == Input::Kind::kMove && !_inputs.empty() && _inputs.back().kind == Input::Kind::kMove) {
        _inputs.back().moveX += input.moveX;
        _inputs.back().moveY += input.moveY;
        return;
    }
    _inputs.push_back(input);
}

void Player::input(const Event &event) {
    Input in;
    std::lock_guard<std::mutex> lock(_mutex);
    switch (event.type) {
    case EventType::kMouseMove:
        in.moveX = event.moveX;
        in.moveY = event.moveY;
        queue(in);
        break;
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        in.kind = Input::Kind::kButton;
        in.button = buttonNumber(event.button);
        in.down = event.type == EventType::kMouseDown;
        if (in.button < 0)
            break;
        _buttonsHeld[size_t(in.button)] = in.down;
        queue(in);
        break;
    case EventType::kKeyDown:
    case EventType::kKeyUp:
        in.kind = Input::Kind::kKey;
        in.down = event.type == EventType::kKeyDown;
        if (!x86::windowsKey(event.key, in.virtualKey, in.scan))
            break;
        if (in.down)
            _keysHeld[in.virtualKey] = in.scan;
        else
            _keysHeld.erase(in.virtualKey);
        queue(in);
        break;
    default:
        break;
    }
}

bool Player::inPlay() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _inPlay;
}

bool Player::networked() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _game && _game->networked();
}

bool Player::submenuOpen() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _inPlay && _submenu;
}

void Player::press(int command, int typedCode) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_inPlay)
        _pressed.emplace_back(command, typedCode);
}

void Player::hold(const std::set<int> &commands) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_inPlay)
        return;
    for (const int command : commands)
        if (!_held.count(command))
            _newlyHeld.insert(command);
    _held = commands;
}

void Player::gamepad(int index, const GamepadState *pad) {
    if (index < 0 || size_t(index) >= _pads.size())
        return;
    std::lock_guard<std::mutex> lock(_mutex);
    _pads[size_t(index)].connected = pad != nullptr;
    if (pad)
        _pads[size_t(index)].state = *pad;
}

bool Player::suspend(std::chrono::milliseconds timeout) {
    std::shared_ptr<x86::PauseGate> pause;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (!_game || !_pause || _game->networked())
            return false;
        pause = _pause;
        for (const auto &[virtualKey, scan] : _keysHeld) {
            Input up;
            up.kind = Input::Kind::kKey;
            up.virtualKey = virtualKey;
            up.scan = scan;
            queue(up);
        }
        _keysHeld.clear();
        _pressed.clear();
        _held.clear();
        _newlyHeld.clear();
        for (size_t i = 0; i < _buttonsHeld.size(); ++i) {
            if (!std::exchange(_buttonsHeld[i], false))
                continue;
            Input up;
            up.kind = Input::Kind::kButton;
            up.button = int(i);
            queue(up);
        }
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

bool Player::frame(Picture &picture) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_fresh)
        return false;
    _fresh = false;
    picture = _frame;
    return true;
}

void Player::waitForFrame(std::chrono::milliseconds most) {
    std::unique_lock<std::mutex> lock(_mutex);
    _changed.wait_for(lock, most, [this] { return _fresh || _finished; });
}

bool Player::finished(bool &ended, std::string &error) {
    std::lock_guard<std::mutex> lock(_mutex);
    ended = _ended;
    error = _error;
    return _finished;
}

void Player::work() {
    GameProcess game(_dir, _saveDir, _program, _network);
    x86::Win32Process &process = game.process();
    process.messageBox = [this](const std::string &caption, const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        _lastMessage = caption.empty() ? text : caption + ": " + text;
    };
    if (_instructionsPerMs) {
        process.milliseconds = [this, &game] {
            return uint32_t(game.cpu().executed() / _instructionsPerMs + _addedMs);
        };
        process.idleTick = [this] { ++_addedMs; };
        fixDate(process);
    }
    game.directX().presented = [this](const x86::DirectX::Frame &f) { shown(f.width, f.height, f.pixels); };
    // It puts each frame on the screen in as many as 40 parts, a Lock of the
    // primary surface each (0x5521d0), then looks for its messages.
    game.directX().gatherChanges = true;
    process.idle = [this, &game] {
        if (game.directX().showGathered())
            return;
        drain();
        // It looks for messages over and over until its next film frame is due.
        if (!_instructionsPerMs)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    };
    // Calibrating a joystick, it waits for its buttons without looking for
    // messages.
    process.onSlice = [this, &game](x86::Cpu &) {
        if (game.process().milliseconds() - _drainedAt >= kLongestWithoutInputMs && !game.directX().showGathered())
            drain();
    };
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        _pause = process.suspensionHandle();
        if (_stopping) {
            game.cpu().requestStop();
            process.requestExit();
        }
    }
    game.commandTaken = [this](int command) { return _taken.count(command) != 0; };
    game.takeCommands = [this](bool heldDue) { return commandsDue(heldDue); };
    if (_resumeSlot >= 0) {
        game.resumeSlot(_resumeSlot);
        _skipping = true;
        game.resumed = [this] { _skipping = false; };
    }
    // It looks for joysticks as it starts.
    offerPads();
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
        _ended = !_stopping && (!e || process.exited.has_value());
        if (_ended)
            _error = _lastMessage;
        else if (e && !_stopping)
            _error = e.message;
    }
    _changed.notify_all();
}

void Player::shown(int width, int height, const std::vector<uint32_t> &pixels) {
    pace();
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _frame.width = width;
        _frame.height = height;
        _frame.pixels = pixels;
        _fresh = true;
    }
    _changed.notify_all();
    if (_onTurn)
        _picture = {width, height, pixels};
    drain();
}

void Player::pace() {
    using namespace std::chrono;
    if (_instructionsPerMs) {
        const auto now = [this] { return uint64_t(_game->process().milliseconds()) * 1000000; };
        _addedMs += (_pacer.wait(now(), _framesPerSecond) + 999999) / 1000000;
        _pacer.submitted(now());
        return;
    }
    const auto now = [] {
        return uint64_t(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count());
    };
    if (const uint64_t wait = _pacer.wait(now(), _framesPerSecond))
        std::this_thread::sleep_for(nanoseconds(wait));
    _pacer.submitted(now());
}

CommandTurn Player::commandsDue(bool heldDue) {
    const bool submenu = _game->submenuOpen();
    _commandsAt = _game->process().milliseconds();
    CommandTurn turn;
    std::lock_guard<std::mutex> lock(_mutex);
    _inPlay = true;
    _submenu = submenu;
    for (const auto &[command, typedCode] : std::exchange(_pressed, {})) {
        const int wanted = submenu && typedCode >= 0 ? _game->submenuCommand(typedCode) : command;
        if (wanted >= 0 && (!submenu || typedCode >= 0))
            turn.commands.push_back(wanted);
    }
    if (heldDue) {
        std::set<int> held = std::exchange(_newlyHeld, {});
        held.insert(_held.begin(), _held.end());
        turn.held = !held.empty();
        turn.commands.insert(turn.commands.end(), held.begin(), held.end());
    }
    return turn;
}

void Player::skipFilms(uint32_t now) {
    if (!_skipping || now - _skippedAt < kSkipMs)
        return;
    _skippedAt = now;
    uint32_t virtualKey = 0;
    uint32_t scan = 0;
    if (!x86::windowsKey(key::kEscape, virtualKey, scan))
        return;
    _game->process().key(virtualKey, scan, true);
    _game->process().key(virtualKey, scan, false);
}

void Player::offerPads() {
    x86::Joysticks &joysticks = _game->joysticks();
    std::lock_guard<std::mutex> lock(_mutex);
    for (size_t i = 0; i < _pads.size(); ++i) {
        Pad &pad = _pads[i];
        if (pad.connected != pad.given || (pad.connected && pad.state.name != pad.givenName)) {
            const x86::Joysticks::Device device = x86::Joysticks::fromGamepad(pad.state);
            joysticks.connect(int(i), pad.connected ? &device : nullptr);
            pad.given = pad.connected;
            pad.givenName = pad.state.name;
        }
        if (pad.connected)
            joysticks.set(int(i), x86::Joysticks::stateOf(pad.state));
    }
}

void Player::drain() {
    x86::Win32Process &p = _game->process();
    const uint32_t now = p.milliseconds();
    _drainedAt = now;
    if (_onTurn && !_onTurn(now, _picture)) {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        _game->cpu().requestStop();
        p.requestExit();
    }
    offerPads();
    skipFilms(now);
    std::deque<Input> inputs;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_inPlay && now - _commandsAt >= kInPlayMs) {
            _inPlay = false;
            _pressed.clear();
            _held.clear();
            _newlyHeld.clear();
        }
        while (!_inputs.empty()) {
            if (_inputs.front().kind == Input::Kind::kButton) {
                if (_buttonGiven && now - _buttonGivenAt < kButtonGapMs)
                    break;
                _buttonGiven = true;
                _buttonGivenAt = now;
            }
            inputs.push_back(_inputs.front());
            _inputs.pop_front();
        }
    }
    for (const Input &in : inputs) {
        switch (in.kind) {
        case Input::Kind::kMove: {
            _moveX += in.moveX;
            _moveY += in.moveY;
            const int dx = takeWhole(_moveX);
            const int dy = takeWhole(_moveY);
            // The program reads the mouse's movement through DirectInput,
            // and moves a pointer of its own.
            if (dx || dy)
                p.mouseMoveTo(p.cursorX + dx, p.cursorY + dy);
            break;
        }
        case Input::Kind::kButton:
            p.mouseButton(in.button, in.down);
            break;
        case Input::Kind::kKey:
            p.key(in.virtualKey, in.scan, in.down);
            break;
        }
    }
}

} // namespace reluva::stacademy
