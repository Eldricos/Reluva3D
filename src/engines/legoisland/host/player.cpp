// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legoisland/host/player.h"

#include "engines/legoisland/host/game_process.h"

#include "audio/mixer.h"

#include <algorithm>
#include <thread>

namespace reluva::legoisland {

Player::Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _mixer(mixer) {
    // The pointer where it is in the game's picture, which fills its
    // window's client area.
    _program.options().pointer = x86::HostedProgram::Pointer::kInWindow;
    _program.options().pace = [this] {
        const auto now = FramePacer::Clock::now();
        if (const auto at = _pacer.next(now); at > now)
            std::this_thread::sleep_until(at);
    };
}

void Player::start() {
    _program.start([this] { return work(); });
}

bool Player::frame(x86::HostedProgram::Frame &out) {
    return _program.frame(out);
}

FramePacer::Clock::time_point FramePacer::next(Clock::time_point now) {
    if (_rate <= 0)
        return now;
    const auto frame = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / _rate));
    const Clock::time_point at = std::max(_next, now);
    _next = at + frame;
    return at;
}

Error Player::work() {
    GameProcess game(_dir, GameProcess::kMemoryMb, _machine);
    game.setTurningByTime(_turningByTime);
    if (!_saveDir.empty())
        game.setSaveFolder(_saveDir);
    game.setJoystick(_joystick);
    // A frame is shown once the next is given, its drawing done meanwhile.
    game.directX().presentLate = true;
    if (_gpu)
        game.directX().drawThreads = x86::DirectX::DrawThreads::kGpu;
    game.directX().supersampling = _supersampling;
    game.directX().dither = _dither;
    // The samples shown, not only their mean; then the ramp is the window's.
    game.directX().presentDetail = _supersampling > 1;
    game.directX().markDrawn = _marking;
    for (const auto &[name, value] : _settings)
        game.setSetting(name, value);
    const x86::HostedProgram::Hosting hosting =
        _program.host(game.process(), game.cpu(), &game.directX(), &game.joysticks());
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
    return e;
}

} // namespace reluva::legoisland
