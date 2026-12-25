// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::stlegacy {

/**
 * The version of the game's interface that the missions' DLLs were built
 * against: what Legacy.exe passes their ScriptExtendInterface and wants back
 * (0x41b0b0, 0x41b0cf), the same in 1.0, 1.1 and 1.2.
 */
constexpr uint32_t kScriptInterfaceVersion = 0x54;

/** How many slots the interface's virtual table has (ScriptInterfaceImp's, 0x6ab314). */
constexpr int kScriptInterfaceSlots = 420;

/**
 * How one of the game's virtual methods takes its arguments and returns:
 * what a stand-in for it has to do for the missions' code to go on as it
 * would. Methods are thiscall (`this` in ECX) unless variadic.
 */
struct MethodAbi {
    int pops = 0;          // bytes of arguments it pops on return; -1 if that isn't known
    bool x87 = false;      // its result is on the x87 stack, not in EAX
    bool variadic = false; // cdecl: `this` the first argument on the stack, and it pops nothing
};

/**
 * A ScriptInterfaceImp method's, by its slot (0 to kScriptInterfaceSlots - 1):
 * as Legacy.exe 1.0, 1.1 and 1.2 have it, which are the same slot for slot
 * (docs/engines/stlegacy/REVERSE_ENGINEERING.md says how that was checked).
 * Two slots, +0x2f0 and +0x2fc, pop what isn't known; no mission calls them.
 */
MethodAbi scriptInterfaceMethod(int slot);

/** The classes of the game's objects that the missions call, as RTTI names them. */
enum class GameClass {
    kScriptInterface,
    kHotInt,   // an integer that rules subscribe to
    kDirtyInt, // a hot_int made dirty from the start (ALWAYS_EVALUATE's)
    kHotFloat,
    kTimerInt, // a hot_int with a time in seconds
    kCharacter,
    kIIIE,   // the rules' engine, inside the character
    kScript, // a list of steps
};

/** The name RTTI gives the class ("hot_int"). */
const char *className(GameClass c);

/**
 * The methods of one of the classes the interface gives out, in their
 * virtual table's order (all thiscall, none variadic): hot_int's is
 * 0x6ad120 in 1.0, and each is the same in 1.1 and 1.2. Empty for
 * kScriptInterface (scriptInterfaceMethod()).
 */
const std::vector<MethodAbi> &methodsOf(GameClass c);

/** One of the interface's getters of the game's own objects, slots +0x020 to +0x090. */
struct GameObjectGetter {
    int offset = 0; // in the interface's table
    GameClass type = GameClass::kHotInt;
    // As the missions' DLLs name the variable they keep it in, less its
    // "p_" ("WORLD" for p_WORLD).
    std::string name;
};

/** The 29 getters, in slot order: the world, then the game's variables. */
const std::vector<GameObjectGetter> &gameObjectGetters();

} // namespace reluva::stlegacy
