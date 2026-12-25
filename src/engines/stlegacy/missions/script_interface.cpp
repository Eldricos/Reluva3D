// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/missions/script_interface.h"

#include <algorithm>
#include <iterator>

namespace reluva::stlegacy {

namespace {

// The words (4 bytes) each ScriptInterfaceImp method pops, slot 0 first, 32
// slots a row, '?' where it isn't known: by each method's ret in Legacy.exe
// 1.0's table (0x6ab314), the same in 1.1's (0x6a9304) and 1.2's (0x6a930c).
// +0x2f0 and +0x2fc go on through another object's table (jmp [eax+0x44] at
// 0x408f08, jmp [eax+0x1c8] at 0x408f98).
constexpr const char *kPops[] = {
    "11111111000000000000000000000000", // +0x000
    "00000011011221222211222222222111", // +0x080
    "14457586765543211111211211111112", // +0x100
    "11111121222223222221002111222222", // +0x180
    "22211002232111121115541114425232", // +0x200
    "2222412211111331222110016413?10?", // +0x280
    "02300123427420042112137644421222", // +0x300
    "02222112324222221112122123212222", // +0x380
    "32112122233212122113111221122222", // +0x400
    "15502001103100500114111234345454", // +0x480
    "43435454612011114433443322331000", // +0x500
    "01112111121121001123111031131222", // +0x580
    "12223325101112222222113100010011", // +0x600
    "4521",                             // +0x680
};

// The slots whose result is left on the x87 stack: each ends with an fld,
// or by calling one that does (+0x17c calls +0x180, +0x198 calls +0x19c).
constexpr int kX87[] = {0x094, 0x0a4, 0x0a8, 0x0b4, 0x130, 0x134, 0x138, 0x154, 0x168, 0x16c, 0x170, 0x174, 0x178,
                        0x17c, 0x180, 0x184, 0x188, 0x18c, 0x190, 0x194, 0x198, 0x19c, 0x3c8, 0x588, 0x5e8};

// cdecl, `this` on the stack: (this, flag, format, ...) formatted with
// _vsnprintf into 0x800 bytes (0x408c90), and (this, x, y, z, format, ...)
// the same (0x408d50).
constexpr int kVariadic[] = {0x334, 0x338};

} // namespace

MethodAbi scriptInterfaceMethod(int slot) {
    MethodAbi m;
    if (slot < 0 || slot >= kScriptInterfaceSlots) {
        m.pops = -1;
        return m;
    }
    const char word = kPops[slot / 32][slot % 32];
    m.pops = word == '?' ? -1 : 4 * (word - '0');
    const int offset = 4 * slot;
    m.x87 = std::find(std::begin(kX87), std::end(kX87), offset) != std::end(kX87);
    m.variadic = std::find(std::begin(kVariadic), std::end(kVariadic), offset) != std::end(kVariadic);
    return m;
}

const char *className(GameClass c) {
    switch (c) {
    case GameClass::kScriptInterface:
        return "ScriptInterface";
    case GameClass::kHotInt:
        return "hot_int";
    case GameClass::kDirtyInt:
        return "dirty_int";
    case GameClass::kHotFloat:
        return "hot_float";
    case GameClass::kTimerInt:
        return "timer_int";
    case GameClass::kCharacter:
        return "character";
    case GameClass::kIIIE:
        return "IIIE";
    case GameClass::kScript:
        return "script";
    }
    return "?";
}

const std::vector<MethodAbi> &methodsOf(GameClass c) {
    // Every variable's first seven are their base's, hot_type's (0x6ad148):
    // the destructor, subscribe and unsubscribe a rule, one more on the
    // rules (0x419d00), then the word at +4: read, cleared, set. Then set
    // (+0x1c) and get (+0x20): hot_float's get is fld [ecx+0x20] (0x419b80).
    // A timer has four more, the last fld [ecx+0x24] (0x41b2d0).
    static const std::vector<MethodAbi> kVariable = {{4}, {4}, {4}, {0}, {0}, {0}, {0}, {4}, {0}};
    static const std::vector<MethodAbi> kFloat = {{4}, {4}, {4}, {0}, {0}, {0}, {0}, {4}, {0, true}};
    static const std::vector<MethodAbi> kTimer = {{4}, {4}, {4}, {0}, {0}, {0},      {0},
                                                  {4}, {0}, {4}, {0}, {4}, {0, true}};
    // The world's rules (lea eax, [ecx+0x28], 0x4196d0) and a new script
    // by name (0x419820).
    static const std::vector<MethodAbi> kCharacter = {{0}, {4}};
    // +4 adds a rule (condition, action, name) and returns it (0x419df0);
    // +0xc removes one (0x419f00).
    static const std::vector<MethodAbi> kIIIE = {{12}, {12}, {4}, {4}};
    // Adds a step (0x41aed0).
    static const std::vector<MethodAbi> kScript = {{4}};
    static const std::vector<MethodAbi> kNone;
    switch (c) {
    case GameClass::kHotInt:
    case GameClass::kDirtyInt:
        return kVariable;
    case GameClass::kHotFloat:
        return kFloat;
    case GameClass::kTimerInt:
        return kTimer;
    case GameClass::kCharacter:
        return kCharacter;
    case GameClass::kIIIE:
        return kIIIE;
    case GameClass::kScript:
        return kScript;
    case GameClass::kScriptInterface:
        break;
    }
    return kNone;
}

const std::vector<GameObjectGetter> &gameObjectGetters() {
    // Each "mov eax, imm32; ret": the world (0x763158 in 1.0, 0x761158 in
    // 1.1 and 1.2), then the game's variables. Their classes are as the
    // DLLs' exported pointers name them (?p_WORLD@@3PAVcharacter@@A).
    static const std::vector<GameObjectGetter> kGetters = [] {
        std::vector<GameObjectGetter> g = {{0x020, GameClass::kCharacter, "WORLD"},
                                           {0x024, GameClass::kDirtyInt, "ALWAYS_EVALUATE"},
                                           {0x028, GameClass::kHotInt, "isCineractiveCancel"},
                                           {0x02c, GameClass::kHotInt, "isCineractiveDone"}};
        for (int team = 1; team <= 8; ++team)
            g.push_back({0x02c + 4 * team, GameClass::kHotInt, "moons_team_" + std::to_string(team)});
        for (int team = 1; team <= 8; ++team)
            g.push_back({0x04c + 4 * team, GameClass::kHotFloat, "strength_team_" + std::to_string(team)});
        for (int team = 1; team <= 8; ++team)
            g.push_back({0x06c + 4 * team, GameClass::kHotInt, "tried_warp_team_" + std::to_string(team)});
        g.push_back({0x090, GameClass::kHotInt, "band_selected"});
        return g;
    }();
    return kGetters;
}

} // namespace reluva::stlegacy
