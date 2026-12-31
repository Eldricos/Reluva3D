// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/netimmerse/alphateam/player.h"

#include "engines/netimmerse/alphateam/game_process.h"

namespace reluva::netimmerse::alphateam {

Player::Player(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer,
               x86::DisplayModeChoice modes, const HostedMachine &machine)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _mixer(mixer), _modes(std::move(modes)),
      _machine(machine) {
    x86::HostedProgram::Options &options = _program.options();
    // The game reads the pointer's movement.
    options.pointer = x86::HostedProgram::Pointer::kMoved;
    options.releaseOnFocus = false;
    // A flip waits for the display's vertical blank, as the game's
    // (DDFLIP_WAIT) did on a 60 Hz display: no more frames than are shown,
    // rather than the processor's fill drawing ones nobody sees.
    options.framesPerSecond = 60;
}

void Player::start() {
    _program.start([this] { return work(); });
}

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height) {
    x86::HostedProgram::Frame f;
    if (!_program.frame(f))
        return false;
    pixels = std::move(f.pixels);
    width = f.width;
    height = f.height;
    _frameLooked = f.looked;
    return true;
}

Error Player::work() {
    GameProcess game(_dir, GameProcess::kMemoryMb, _modes, _machine);
    game.setSaveFolder(_saveDir);
    game.a3d().mixer = _mixer;
    // Frames shown a flip late: a frame's drawing goes on while the program
    // works out the next, about a quarter quicker, for a frame's delay.
    game.directX().presentLate = true;
    const x86::HostedProgram::Hosting hosting = _program.host(game.process(), game.cpu(), &game.directX());
    Error e = game.load();
    if (!e)
        e = game.attach();
    uint32_t exitCode = 0;
    if (!e)
        e = game.run(exitCode);
    return e;
}

} // namespace reluva::netimmerse::alphateam
