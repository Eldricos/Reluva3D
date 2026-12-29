// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/surfacethunder/host/player.h"

#include "engines/surfacethunder/host/game_process.h"

#include "audio/mixer.h"

#include <algorithm>
#include <utility>

namespace reluva::surfacethunder {

Player::Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer,
               x86::DirectPlay::Network network)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _mixer(mixer), _network(std::move(network)) {
}

Player::~Player() {
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        if (_game)
            _game->cpu().requestStop();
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
}

void Player::gamepad(int index, const GamepadState *pad) {
    if (index < 0 || index >= int(_pads.size()))
        return;
    std::lock_guard<std::mutex> lock(_mutex);
    _pads[size_t(index)].connected = pad != nullptr;
    if (pad)
        _pads[size_t(index)].state = *pad;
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

std::string Player::takeOutput() {
    std::lock_guard<std::mutex> lock(_mutex);
    std::string out;
    out.swap(_output);
    return out;
}

void Player::work() {
    GameProcess game(_dir, _saveDir);
    x86::Win32Process &process = game.process();
    process.output = [this](const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_output.size() < (1u << 20))
            _output += text + (text.empty() || text.back() != '\n' ? "\n" : "");
    };
    // Each frame shown is kept for the engine, then the input waiting is
    // taken; it's also taken whenever the program looks for a message and
    // finds none, and at each slice of the interpreter's, as some of the
    // game's loops poll keys until they're let go, drawing nothing.
    game.directX().presented = [this, &process](const x86::DirectX::Frame &f) {
        // No more frames than a 60 Hz display shows; a frame that came
        // late doesn't make the next ones hurry.
        {
            using namespace std::chrono;
            constexpr auto kFrame = duration_cast<steady_clock::duration>(duration<double>(1.0 / 60));
            const auto now = steady_clock::now();
            if (_nextFrame > now)
                std::this_thread::sleep_until(_nextFrame);
            _nextFrame = std::max(_nextFrame, now) + kFrame;
        }
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _frame = f.pixels;
            _width = f.width;
            _height = f.height;
            _pointerShown = process.cursorShown();
            ++_frameNumber;
        }
        drain();
    };
    if (_network.open)
        game.useDirectPlay().network = _network;
    // The network is answered too: the other copies wait on it while this
    // one's program runs, or waits, without calling DirectPlay.
    process.idle = [this, &game] {
        drain();
        game.updateNetwork();
    };
    process.onSlice = [this, &game](x86::Cpu &) {
        drain();
        game.updateNetwork();
    };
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
    if (!e)
        e = game.attach();
    uint32_t exitCode = 0;
    if (!e)
        e = game.run(exitCode);
    if (_mixer)
        _mixer->stop(sound);
    std::lock_guard<std::mutex> lock(_mutex);
    _game = nullptr;
    _finished = true;
    _ended = !e || process.exited.has_value();
    if (e && !_ended && !_stopping)
        _error = e.message;
}

void Player::offerPads() {
    std::array<std::pair<bool, GamepadState>, x86::Joysticks::kConnectable> now;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        for (size_t i = 0; i < _pads.size(); ++i)
            now[i] = {_pads[i].connected, _pads[i].state};
    }
    x86::DirectInput &input = _game->directInput();
    for (size_t i = 0; i < now.size(); ++i) {
        const auto &[connected, pad] = now[i];
        Pad &p = _pads[i]; // given and givenName are the game thread's alone
        if (connected != p.given || (connected && pad.name != p.givenName)) {
            const x86::Joysticks::Device device = x86::Joysticks::fromGamepad(pad);
            input.connectJoystick(int(i), connected ? &device : nullptr);
            p.given = connected;
            p.givenName = pad.name;
        }
        if (connected)
            input.setJoystick(int(i), x86::Joysticks::stateOf(pad));
    }
}

void Player::drain() {
    std::deque<Event> events;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        events.swap(_events);
    }
    if (!_game)
        return;
    offerPads();
    if (events.empty())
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
    // The game reads whether a key or button is down once a frame, so one
    // let go too soon after it was pressed would be missed: it waits, with
    // what came after it, until it has been down longer than a frame.
    constexpr auto kHeldAtLeast = std::chrono::milliseconds(50);
    const auto now = std::chrono::steady_clock::now();
    for (size_t i = 0; i < events.size(); ++i) {
        const Event &ev = events[i];
        const bool isKey = ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp;
        const bool isButton = ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp;
        if (isKey || isButton) {
            const uint32_t id = isKey ? ev.key : 0x10000u + uint32_t(ev.button);
            if (ev.type == EventType::kKeyDown || ev.type == EventType::kMouseDown) {
                _pressedAt[id] = now;
            } else if (const auto it = _pressedAt.find(id); it != _pressedAt.end()) {
                if (now - it->second < kHeldAtLeast) {
                    std::lock_guard<std::mutex> lock(_mutex);
                    _events.insert(_events.begin(), events.begin() + std::ptrdiff_t(i), events.end());
                    return;
                }
                _pressedAt.erase(it);
            }
        }
        switch (ev.type) {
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
            if (button >= 0)
                p.mouseButton(button, ev.type == EventType::kMouseDown);
            break;
        }
        case EventType::kMouseWheel:
            p.mouseWheel(ev.wheelY * 120); // Windows' WHEEL_DELTA a notch
            break;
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

} // namespace reluva::surfacethunder
