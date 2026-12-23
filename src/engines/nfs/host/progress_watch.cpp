// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Where the retail nfs3.exe tells of the player's progress
// (docs/engines/nfs/games/nfs3/systems/achievements.md).

#include "engines/nfs/host/game_host.h"

#include <algorithm>
#include <iterator>

namespace reluva::nfs {

using x86::Cpu;

namespace {

constexpr uint32_t kCallSize = 5; // CALL rel32

// The calls of the sound a code makes as it's taken (0x4181d0), in the
// routine that takes them (0x4524e0): each typed name's, first the digits'.
constexpr uint32_t kCodeTaken[] = {0x4525e8, 0x452665, 0x45269a, 0x4526d2, 0x45270a, 0x452742, 0x45276d,
                                   0x45279a, 0x4527c6, 0x4527e4, 0x452802, 0x452820, 0x45283e, 0x45285c};

} // namespace

Error GameHost::watchProgress(ProgressWatch watch) {
    const auto calls = [this](uint32_t at, uint32_t target) {
        return _cpu->read8(at) == 0xe8 && at + kCallSize + _cpu->read32(at + 1) == target;
    };
    const auto bytes = [this](uint32_t at, std::initializer_list<uint8_t> expected) {
        return std::all_of(expected.begin(), expected.end(), [&](uint8_t b) { return _cpu->read8(at++) == b; });
    };
    // A race's step, in the loop's branch for playing, not for a replay.
    constexpr uint32_t kStepCall = 0x4c53e1;
    constexpr uint32_t kStep = 0x4c48d0;
    // What a race won the player, as its results are made ready.
    constexpr uint32_t kResultsCall = 0x44efe7;
    constexpr uint32_t kResults = 0x44e1a0;
    // In there: the last knockout race survived, and the tournament's points the most.
    constexpr uint32_t kKnockoutCall = 0x44e235;
    constexpr uint32_t kKnockout = 0x442b60;
    constexpr uint32_t kTournament = 0x44e2fb;
    constexpr uint32_t kCodeSound = 0x4181d0;
    if (!calls(kStepCall, kStep) || !calls(kResultsCall, kResults) || !calls(kKnockoutCall, kKnockout) ||
        !bytes(kTournament, {0x8a, 0x35, 0xa8, 0xd2, 0x6f, 0x00}) || // mov dh, [0x6fd2a8]
        !std::all_of(std::begin(kCodeTaken), std::end(kCodeTaken), [&](uint32_t at) { return calls(at, kCodeSound); }))
        return Error::fail("This release's " + _options.program + " isn't one whose progress Reluva can follow");

    // Each place calls a piece of code of its own: what was there, and a
    // native that touches no register.
    constexpr uint32_t kPieceSize = 16;
    const auto redirect = [&](uint32_t at, const char *name, std::function<void()> told, bool before) {
        const uint32_t piece = _process->memory().alloc(kPieceSize);
        const uint32_t native = _cpu->addNative(name, [told = std::move(told)](Cpu &) {
            if (told)
                told();
            return 0u;
        });
        uint32_t to = piece;
        const auto call = [&](uint32_t target) {
            _cpu->write8(to, 0xe8);
            _cpu->write32(to + 1, target - (to + kCallSize));
            to += kCallSize;
        };
        if (before)
            call(native);
        if (_cpu->read8(at) == 0xe8) {
            call(at + kCallSize + _cpu->read32(at + 1));
        } else {
            for (uint32_t i = 0; i < 6; ++i)
                _cpu->write8(to++, _cpu->read8(at + i));
            _cpu->write8(at + kCallSize, 0x90); // nop, past the call
        }
        if (!before)
            call(native);
        _cpu->write8(to, 0xc3); // ret
        _cpu->write8(at, 0xe8);
        _cpu->write32(at + 1, piece - (at + kCallSize));
    };
    redirect(kStepCall, "progress: step", std::move(watch.step), false);
    redirect(kResultsCall, "progress: race over", std::move(watch.raceOver), false);
    const auto won = std::move(watch.cupWon);
    const auto cup = [won](nfs3::Cup which) {
        return [won, which] {
            if (won)
                won(which);
        };
    };
    redirect(kKnockoutCall, "progress: knockout won", cup(nfs3::Cup::kKnockout), true);
    redirect(kTournament, "progress: tournament won", cup(nfs3::Cup::kTournament), true);
    for (const uint32_t at : kCodeTaken)
        redirect(at, "progress: code", watch.code, false);
    return Error::success();
}

} // namespace reluva::nfs
