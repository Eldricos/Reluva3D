// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sith/host/fair_play.h"

#include "common/fs.h"
#include "emulation/x86/win32.h"

#include <array>
#include <cstdint>

namespace reluva::sith {

namespace {

constexpr uint32_t kCallSize = 5; // CALL rel32

struct Code {
    const char *program;
    // In the function a typed line goes to before the console's own commands: the test of what looking the word up
    // found, then a short jump past the cheat where that is nothing.
    uint32_t cheatFound;
    std::array<uint8_t, 4> cheatFoundCode;
    // What restores a saved game, given its file's name, and each call of it.
    uint32_t restore;
    std::array<uint32_t, 3> restoreCalls;
};

constexpr Code kPrograms[] = {
    {"JK.EXE",
     0x41fdec,                 // in 0x41fd60
     {0x85, 0xf6, 0x74, 0x24}, // test esi, esi; je 0x41fe14
     0x4dab70,
     {0x4da75b, 0x4da9dd, 0x4dab47}},
    {"JKM.EXE",
     0x4232a7,                 // in 0x4231f0
     {0x85, 0xf6, 0x74, 0x25}, // test esi, esi; je 0x4232d0
     0x529ee0,
     {0x529a0b, 0x529d4d, 0x529eb7}},
};

const Code *codeOf(const std::string &program) {
    for (const Code &code : kPrograms)
        if (fs::toLower(code.program) == fs::toLower(program))
            return &code;
    return nullptr;
}

Error unknown(const std::string &program) {
    return Error::fail("This " + program + " isn't one Reluva can give achievements for.");
}

} // namespace

Error leaveOutCheats(x86::Cpu &cpu, const std::string &program) {
    const Code *code = codeOf(program);
    if (!code || !cpu.valid(code->cheatFound, uint32_t(code->cheatFoundCode.size())))
        return unknown(program);
    for (uint32_t i = 0; i < code->cheatFoundCode.size(); ++i)
        if (cpu.read8(code->cheatFound + i) != code->cheatFoundCode[i])
            return unknown(program);
    cpu.write8(code->cheatFound + 2, 0xeb); // the jump always taken
    return Error::success();
}

Error watchLoading(x86::Cpu &cpu, x86::Win32Process &process, const std::string &program,
                   const std::function<void(bool)> &loading) {
    const Code *code = codeOf(program);
    if (!code)
        return unknown(program);
    for (const uint32_t call : code->restoreCalls)
        if (!cpu.valid(call, kCallSize) || cpu.read8(call) != 0xe8 ||
            cpu.read32(call + 1) != code->restore - (call + kCallSize))
            return unknown(program);
    // push [esp + 4]; call `starts`; call the restoring; push eax; call `ends`; pop eax; pop ecx; ret
    constexpr std::array<uint8_t, 23> kPiece = {0xff, 0x74, 0x24, 0x04, 0xe8, 0, 0, 0, 0,    0xe8, 0,   0,
                                                0,    0,    0x50, 0xe8, 0,    0, 0, 0, 0x58, 0x59, 0xc3};
    const auto tell = [&cpu, &loading](bool starts) {
        return cpu.addNative(starts ? "progress: a saved game loading" : "progress: a saved game loaded",
                             [loading, starts](x86::Cpu &) {
                                 loading(starts);
                                 return 0u;
                             });
    };
    const uint32_t piece = process.memory().alloc(uint32_t(kPiece.size()));
    for (uint32_t i = 0; i < kPiece.size(); ++i)
        cpu.write8(piece + i, kPiece[i]);
    const auto aim = [&cpu](uint32_t call, uint32_t to) { cpu.write32(call + 1, to - (call + kCallSize)); };
    aim(piece + 4, tell(true));
    aim(piece + 9, code->restore);
    aim(piece + 15, tell(false));
    for (const uint32_t call : code->restoreCalls)
        aim(call, piece);
    return Error::success();
}

} // namespace reluva::sith
