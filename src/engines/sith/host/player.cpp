// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sith/host/player.h"

#include "audio/mixer.h"
#include "engines/sith/host/game_process.h"

namespace reluva::sith {

Player::Player(GameFolders folders, std::filesystem::path saveFolder, audio::Mixer *mixer,
               x86::DirectPlay::Network network, std::string commandLine)
    : _folders(std::move(folders)), _saveFolder(std::move(saveFolder)), _commandLine(std::move(commandLine)),
      _mixer(mixer), _network(std::move(network)) {
    x86::HostedProgram::Options &options = _program.options();
    // The mouse's place in the frame while the game shows its pointer, its
    // movement while it hides it (in play, where it turns the view).
    options.pointer = x86::HostedProgram::Pointer::kAtFrame;
    options.pointerShown = [this] { return _game && _game->pointerShown(); };
    // The game is asked to close its window first, as Windows would when
    // the player closes it: it then saves what it saves only as it ends
    // (its Setup's display and 3D choices, 0x4148f0), and is stopped only
    // if it hasn't ended in a few seconds.
    options.closeWait = std::chrono::seconds(3);
}

bool Player::pause(bool suspend) {
    if (suspend) {
        if (_network.open)
            return false;
        std::lock_guard lock(_padMutex);
        for (auto &pad : _pads) {
            GamepadState neutral;
            neutral.name = pad.state.name;
            neutral.wheel = pad.state.wheel;
            pad.state = std::move(neutral);
        }
    }
    return _program.pause(suspend);
}

void Player::start() {
    // No more frames than a display of the rate set shows: the game's
    // flips waited for its vertical blank.
    _program.options().framesPerSecond = _framesPerSecond;
    _program.start([this] { return work(); });
}

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height) {
    std::shared_ptr<const x86::DirectX::Scene> scene;
    return frame(pixels, width, height, scene);
}

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height,
                   std::shared_ptr<const x86::DirectX::Scene> &scene) {
    x86::HostedProgram::Frame f;
    if (!_program.frame(f))
        return false;
    pixels = std::move(f.pixels);
    width = f.width;
    height = f.height;
    _frameLooked = f.looked;
    scene = std::move(f.scene);
    return true;
}

Error Player::work() {
    GameProcess game(_folders, _saveFolder, _commandLine, _machine);
    game.directPlay().network = _network;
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
    _game = &game;
    _program.beforeInput = [this] {
        _pointerShown = _game->pointerShown();
        offerPads(*_game);
    };
    // While every thread waits, the network is still answered.
    _program.afterIdle = [this] { _game->directPlay().update(); };
    Error e;
    {
        const x86::HostedProgram::Hosting hosting = _program.host(game.process(), game.cpu(), &game.directX());
        // The sound card's output, for as long as the game runs.
        game.cdAudio().mixer = _mixer;
        const audio::SoundHandle sound =
            _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
        e = game.load();
        if (!e && _updateEveryFrame)
            game.updateEveryFrame();
        uint32_t exitCode = 0;
        if (!e)
            e = game.run(exitCode);
        // In play the game takes the close for itself and goes on: its
        // settings are saved for it once it's stopped.
        if (_program.forced())
            game.saveSettings();
        if (_mixer)
            _mixer->stop(sound);
    }
    _game = nullptr;
    return e;
}

void Player::gamepad(int index, const GamepadState *pad) {
    if (index < 0 || index >= int(_pads.size()))
        return;
    std::lock_guard<std::mutex> lock(_padMutex);
    _pads[size_t(index)].connected = pad != nullptr;
    if (pad)
        _pads[size_t(index)].state = *pad;
}

void Player::offerPads(GameProcess &game) {
    std::array<std::pair<bool, GamepadState>, x86::Joysticks::kConnectable> now;
    {
        std::lock_guard<std::mutex> lock(_padMutex);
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

} // namespace reluva::sith
