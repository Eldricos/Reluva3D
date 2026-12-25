// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sith/host/player.h"

#include "audio/mixer.h"
#include "common/achievements.h"
#include "engines/sith/host/episode_progress.h"
#include "engines/sith/host/game_process.h"

#include <algorithm>
#include <cmath>

namespace reluva::sith {

Player::Player(GameFolders folders, std::filesystem::path saveFolder, audio::Mixer *mixer,
               x86::DirectPlay::Network network, std::string commandLine)
    : _folders(std::move(folders)), _saveFolder(std::move(saveFolder)), _commandLine(std::move(commandLine)),
      _mixer(mixer), _network(std::move(network)) {
}

Player::~Player() {
    // The game is asked to close its window first, as Windows would when the
    // player closes it: it then saves what it saves only as it ends (its
    // Setup's display and 3D choices, 0x4148f0), and is stopped only if it
    // hasn't ended in a few seconds.
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _closing = true;
        if (_game)
            _game->process().closeSuspension();
    }
    const auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (std::chrono::steady_clock::now() < giveUp) {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            if (_finished || !_game)
                break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        if (_game) {
            // In play the game takes the close for itself and goes on: its
            // settings are saved for it once it's stopped (work()).
            _forced = true;
            _game->cpu().requestStop();
            _game->process().requestExit(); // for a thread waiting for a message
        }
    }
    if (_thread.joinable())
        _thread.join();
}

bool Player::pause(bool suspend) {
    std::shared_ptr<x86::PauseGate> gate;
    {
        std::lock_guard lock(_mutex);
        if (_game && !_finished && !_stopping)
            gate = _game->process().suspensionHandle();
        if (suspend) {
            if (_network.open)
                return false;
            for (auto &pad : _pads) {
                GamepadState neutral;
                neutral.name = pad.state.name;
                neutral.wheel = pad.state.wheel;
                pad.state = std::move(neutral);
            }
        }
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
    std::shared_ptr<const x86::DirectX::Scene> scene;
    return frame(pixels, width, height, scene);
}

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height,
                   std::shared_ptr<const x86::DirectX::Scene> &scene) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_frameNumber == _frameTaken)
        return false;
    _frameTaken = _frameNumber;
    pixels = _frame;
    width = _width;
    height = _height;
    scene = _scene;
    return true;
}

bool Player::waitForFrame(std::chrono::milliseconds most) {
    std::unique_lock<std::mutex> lock(_mutex);
    return _frameReady.wait_for(lock, most, [this] { return _frameNumber != _frameTaken || _finished; });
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
    GameProcess game(_folders, _saveFolder, _commandLine);
    game.directPlay().network = _network;
    if (_achievements) {
        game.setFairPlay(_achievements->play() == achievements::Play::kFair);
        // What a saved game brings with it isn't the player's doing now.
        game.setLoading([this](bool loading) {
            if (_progress)
                _progress->setLoading(loading);
            _achievements->interrupt();
        });
    }
    if (_wideWidth)
        game.useWidescreen(_wideWidth, _keepScenes);
    // Drawn on the GPU: the game's 3D acceleration on, without which it
    // draws in software and there'd be no scene to draw.
    if (_keepScenes) {
        game.directX().sceneCapture = x86::DirectX::SceneCapture::kInstead;
        game.useDirect3D();
    }
    // The game looks for joysticks as it starts.
    offerPads(game);
    x86::Win32Process &process = game.process();
    process.output = [this](const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_output.size() < (1u << 20))
            _output += text + (text.empty() || text.back() != '\n' ? "\n" : "");
    };
    // Each frame shown: kept for the engine; then the input waiting. The
    // input is also taken whenever the program looks for a message and
    // finds none, as it does while its menus wait.
    game.directX().presented = [this](const x86::DirectX::Frame &f) {
        // No more frames than a display of the rate set shows: the game's
        // flips waited for its vertical blank. A late frame doesn't make
        // the next ones hurry.
        {
            using namespace std::chrono;
            const auto ticks = [] {
                return uint64_t(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count());
            };
            if (const auto wait = _flipPacer.wait(ticks(), _framesPerSecond))
                std::this_thread::sleep_for(nanoseconds(wait));
            _flipPacer.submitted(ticks());
        }
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _frame = f.pixels;
            _scene = f.scene;
            _width = f.width;
            _frameX = f.x;
            _frameY = f.y;
            _height = f.height;
            ++_frameNumber;
        }
        _frameReady.notify_all();
        judge();
        drain();
    };
    // While every thread waits, the network is still answered.
    process.beforeSuspension = [this] { drain(); };
    process.idle = [this, &game] {
        drain();
        game.directPlay().update();
    };
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        if (_stopping) {
            game.cpu().requestStop();
            process.requestExit();
        }
    }
    // The sound card's output, for as long as the game runs.
    game.cdAudio().mixer = _mixer;
    const audio::SoundHandle sound =
        _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
    Error e = game.load();
    if (!e && _updateEveryFrame)
        game.updateEveryFrame();
    if (!e && _achievements && _folders.game)
        _progress = std::make_unique<EpisodeProgress>(game.cpu(), _folders.game->program);
    uint32_t exitCode = 0;
    if (!e)
        e = game.run(exitCode);
    _progress.reset(); // it reads the program's memory
    bool forced = false;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        forced = _forced;
    }
    if (forced)
        game.saveSettings();
    if (_mixer)
        _mixer->stop(sound);
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = nullptr;
        _finished = true;
        _ended = !e || process.exited.has_value();
        if (e && !_ended && !_stopping)
            _error = e.message;
    }
    _frameReady.notify_all();
}

void Player::gamepad(int index, const GamepadState *pad) {
    if (index < 0 || index >= int(_pads.size()))
        return;
    std::lock_guard<std::mutex> lock(_mutex);
    _pads[size_t(index)].connected = pad != nullptr;
    if (pad)
        _pads[size_t(index)].state = *pad;
}

void Player::offerPads(GameProcess &game) {
    std::array<std::pair<bool, GamepadState>, x86::Joysticks::kConnectable> now;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        for (size_t i = 0; i < _pads.size(); ++i)
            now[i] = {_pads[i].connected, _pads[i].state};
    }
    x86::Joysticks &joysticks = game.joysticks();
    for (size_t i = 0; i < now.size(); ++i) {
        const auto &[connected, pad] = now[i];
        Pad &p = _pads[i]; // given and givenName are the game thread's alone
        if (connected != p.given || (connected && pad.name != p.givenName)) {
            const x86::Joysticks::Device device = x86::Joysticks::fromGamepad(pad);
            joysticks.connect(int(i), connected ? &device : nullptr);
            p.given = connected;
            p.givenName = pad.name;
        }
        if (connected)
            joysticks.set(int(i), x86::Joysticks::stateOf(pad));
    }
}

void Player::judge() {
    if (_progress)
        _achievements->tick([this](const std::string &name) { return _progress->fact(name); });
}

void Player::drain() {
    std::deque<Event> events;
    bool close = false;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        events.swap(_events);
        if (_game)
            _pointerShown = _game->pointerShown();
        close = _closing && !_closeSent;
        _closeSent = _closeSent || close;
    }
    if (!_game)
        return;
    if (close) {
        x86::Win32Process &p = _game->process();
        p.postMessage(p.mainWindow(), 0x10, 0, 0); // WM_CLOSE
    }
    offerPads(*_game);
    x86::Win32Process &p = _game->process();
    const bool pointer = _game->pointerShown();
    for (const Event &ev : events) {
        switch (ev.type) {
        case EventType::kFocusLost:
        case EventType::kFocusGained:
            for (const auto &[vk, scan] : _heldGuestKeys)
                p.key(vk, scan, false);
            _heldGuestKeys.clear();
            for (size_t i = 0; i < _heldGuestButtons.size(); ++i)
                if (_heldGuestButtons[i])
                    p.mouseButton(int(i), false);
            _heldGuestButtons.fill(false);
            _pendingX = _pendingY = 0;
            break;
        case EventType::kMouseMove:
            if (pointer) {
                p.mouseMoveTo(_frameX + ev.mouseX, _frameY + ev.mouseY);
            } else {
                // In play the game reads the mouse's movement: whole
                // pixels, the fractions kept for later.
                _pendingX += ev.moveX;
                _pendingY += ev.moveY;
                const int dx = int(std::trunc(_pendingX));
                const int dy = int(std::trunc(_pendingY));
                _pendingX -= float(dx);
                _pendingY -= float(dy);
                if (dx || dy)
                    p.mouseMoveTo(p.cursorX + dx, p.cursorY + dy);
            }
            break;
        case EventType::kMouseDown:
        case EventType::kMouseUp: {
            const int button = ev.button == MouseButton::kLeft     ? 0
                               : ev.button == MouseButton::kRight  ? 1
                               : ev.button == MouseButton::kMiddle ? 2
                                                                   : -1;
            if (pointer) // where it was pressed, as the pointer is there
                p.mouseMoveTo(_frameX + ev.mouseX, _frameY + ev.mouseY);
            if (button >= 0) {
                _heldGuestButtons[size_t(button)] = ev.type == EventType::kMouseDown;
                p.mouseButton(button, _heldGuestButtons[size_t(button)]);
            }
            break;
        }
        case EventType::kMouseWheel:
            p.mouseWheel(ev.wheelY * 120); // WHEEL_DELTA a notch
            break;
        case EventType::kKeyDown:
        case EventType::kKeyUp: {
            uint32_t vk = 0;
            uint32_t scan = 0;
            if (x86::windowsKey(ev.key, vk, scan)) {
                if (ev.type == EventType::kKeyDown)
                    _heldGuestKeys[vk] = scan;
                else
                    _heldGuestKeys.erase(vk);
                p.key(vk, scan, ev.type == EventType::kKeyDown);
            }
            break;
        }
        default:
            break;
        }
    }
}

} // namespace reluva::sith
