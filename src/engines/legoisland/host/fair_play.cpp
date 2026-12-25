// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legoisland/host/fair_play.h"

#include "emulation/x86/win32.h"

#include <array>

namespace reluva::legoisland {

namespace {

// From where LEGO1.DLL is loaded; its own addresses are these from 0x10000000.
constexpr uint32_t kWord = 0xf66c0; // "OGEL", what has to be typed (0x10055816)
// What each key does before the word is looked at: a byte for each from Pause (0x13) to F12 (0x7b), 7 for nothing
// (0x10055809).
constexpr uint32_t kKeys = 0x56634;
constexpr uint8_t kFirstKey = 0x13;
constexpr uint8_t kNothing = 7;

struct MakersKey {
    uint8_t key;
    uint8_t does;
};

constexpr std::array<MakersKey, 3> kMakersKeys = {{
    {0x5a, 3}, // Z: sets off every plant and building near the player (0x100562ea)
    {0x6b, 4}, // the numeric keypad's +: puts the next islander in front of the player (0x10056459)
    {0x6d, 5}, // its -: the one before
}};

constexpr uint32_t kLoadingCall = 0x3a40c;
constexpr uint32_t kLoad = 0x399e0;
constexpr uint32_t kCallSize = 5; // CALL and JMP rel32

Error unknown() {
    return Error::fail("This LEGO1.DLL isn't one Reluva can give achievements for.");
}

} // namespace

Error leaveOutMakersKeys(x86::Cpu &cpu, uint32_t dllBase) {
    const uint32_t word = dllBase + kWord;
    const auto does = [dllBase](const MakersKey &key) { return dllBase + kKeys + key.key - kFirstKey; };
    if (!cpu.valid(word, 5) || cpu.string(word, 5) != "OGEL")
        return unknown();
    for (const MakersKey &key : kMakersKeys)
        if (!cpu.valid(does(key), 1) || cpu.read8(does(key)) != key.does)
            return unknown();
    // The program compares a key with this letter as a signed one, which no key is.
    cpu.write8(word, 0xff);
    for (const MakersKey &key : kMakersKeys)
        cpu.write8(does(key), kNothing);
    return Error::success();
}

Error watchLoading(x86::Cpu &cpu, x86::Win32Process &process, uint32_t dllBase, const std::function<void()> &loading) {
    const uint32_t call = dllBase + kLoadingCall;
    const uint32_t load = dllBase + kLoad;
    if (!cpu.valid(call, kCallSize) || cpu.read8(call) != 0xe8 || cpu.read32(call + 1) != load - (call + kCallSize))
        return unknown();
    // The call goes by a piece of code of its own: a native that touches no register, then on to what was called,
    // which finds the stack as it was left for it.
    constexpr uint32_t kPieceSize = 16;
    const uint32_t piece = process.memory().alloc(kPieceSize);
    const uint32_t native = cpu.addNative("progress: a player loaded", [loading](x86::Cpu &) {
        loading();
        return 0u;
    });
    cpu.write8(piece, 0xe8);
    cpu.write32(piece + 1, native - (piece + kCallSize));
    cpu.write8(piece + kCallSize, 0xe9);
    cpu.write32(piece + kCallSize + 1, load - (piece + 2 * kCallSize));
    cpu.write32(call + 1, piece - (call + kCallSize));
    return Error::success();
}

} // namespace reluva::legoisland
