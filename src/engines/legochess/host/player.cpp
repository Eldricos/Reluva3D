// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legochess/host/player.h"

#include "engines/legochess/host/certificates.h"
#include "engines/legochess/host/game_process.h"

#include "audio/mixer.h"

#include <chrono>
#include <memory>
#include <utility>

namespace reluva::legochess {

Player::Player(std::filesystem::path gameDir, std::filesystem::path saveDir, const PlaySettings &settings,
               audio::Mixer *mixer, std::shared_ptr<const audio::MidiInstruments> instruments)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _settings(settings), _mixer(mixer),
      _instruments(std::move(instruments)) {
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

void Player::start() {
    _thread = std::thread([this] { work(); });
}

void Player::input(const Event &event) {
    std::lock_guard<std::mutex> lock(_mutex);
    // Whatever was held as the window lost or got back focus was let go of
    // where the game couldn't see it.
    if (event.type == EventType::kFocusLost || event.type == EventType::kFocusGained)
        _input.releaseAll();
    else
        _input.push(event);
}

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_fresh)
        return false;
    _fresh = false;
    pixels = _frame;
    width = _width;
    height = _height;
    return true;
}

bool Player::pointerShown() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _pointer;
}

bool Player::typing() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _typing;
}

bool Player::inNetworkGame() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _networkGame;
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

bool Player::pause(bool suspend) {
    std::shared_ptr<x86::PauseGate> gate;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_game && !_stopping && !(suspend && _networkGame)) {
            gate = _game->process().suspensionHandle();
            if (suspend)
                _input.releaseAll();
        }
    }
    if (!gate)
        return !suspend;
    // Not under the lock: the game's thread takes it on its way to stopping.
    if (suspend)
        return gate->suspend(std::chrono::milliseconds(500));
    gate->resume();
    return true;
}

void Player::work() {
    GameProcess game(_dir, _saveDir, _settings, _mixer, _instruments);
    x86::Win32Process &process = game.process();
    game.directPlay().network = network;
    process.output = [this](const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_output.size() < (1u << 20))
            _output += text + (text.empty() || text.back() != '\n' ? "\n" : "");
    };
    process.messageBox = [this](const std::string &caption, const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        _lastMessage = caption.empty() ? text : caption + ": " + text;
    };
    game.directX().presented = [this](const x86::DirectX::Frame &frame) {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _frame = frame.pixels;
            _width = frame.width;
            _height = frame.height;
            _fresh = true;
            _pointer = _game && _game->process().cursorShown();
        }
        drain(false);
    };
    game.printed = [this, &process](const std::vector<uint32_t> &pixels, int width, int height) {
        std::filesystem::path file;
        const Error e = keepCertificate(_saveDir / "certificates", pixels, width, height, file);
        process.output(e ? e.message : "Certificate kept: " + file.string());
    };
    process.idle = [this] {
        _game->directPlay().update();
        drain(true);
    };
    // An arrow held is waited out in a loop that looks for no messages (0x4535c0).
    process.keyAsked = process.idle;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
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
    if (process.exited || !e)
        _error = _lastMessage;
    else if (!_stopping)
        _error = e.message;
}

void Player::drain(bool idle) {
    const uint32_t now = _game->process().milliseconds();
    const bool typing = _game->typing();
    const bool networkGame = _game->directPlay().inSession();
    std::vector<Event> events;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _typing = typing;
        _networkGame = networkGame;
        events = idle ? _input.takeWhenIdle(now) : _input.takeAtFrame(now);
    }
    for (const Event &event : events)
        _game->input(event);
}

} // namespace reluva::legochess
