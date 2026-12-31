// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::x86 {
class Arena;
class Win32Process;
} // namespace reluva::x86

namespace reluva::nightfire {

/**
 * Where the hosted game's modules and memory go in the emulator's address
 * space (docs/engines/nightfire/systems/hosting.md, The memory layout).
 */
struct Layout {
    // A 32-bit Windows process's own half of the address space, so every
    // module's base fits; it costs only the pages used.
    static constexpr uint32_t kMemory = 0x80000000u;
    // engine.dll's image, kept at its own base, which covers RenderD3D.dll's
    // (0x44000000): the renderer is the one moved.
    static constexpr uint32_t kEngineBase = 0x43000000u;
    static constexpr uint32_t kEngineSize = 0x1baa000u;
    // The block the launcher hands the engine as its heap (Sys_EngineAPI's
    // entry 23, its second and third arguments): at a place of its own,
    // between the modules that share 0x10000000 and client.dll's 0x41000000.
    static constexpr uint32_t kHeapBase = 0x20000000u;
    static constexpr uint32_t kHeapMb = 64;
    static constexpr uint32_t kHeapMbMost = 512;
    // Platform.dll's memory bank, which the launcher sets up first and the
    // Gearbox modules allocate from: wherever VirtualAlloc finds room.
    static constexpr uint32_t kMembankMb = 128;
    static constexpr uint32_t kMembankMbMost = 512;
};

/**
 * The game's modules the launcher loads before the engine runs, in the
 * order their DllMains run: Platform.dll, which the launcher imports;
 * then RenderD3D.dll, GUI.dll and engine.dll, which it loads by name, each
 * after the modules it imports. Each loads after those it imports, so they
 * are also the order they're mapped in.
 */
const std::vector<std::string> &launcherModules();

/**
 * Where a DLL goes whose own base is taken: the first room at or above
 * that base, in 64 KB steps, that ends at or below `end`, claimed in
 * `arena`; 0 if there's none. So the DLLs that share 0x10000000 follow
 * each other there, and RenderD3D.dll goes after engine.dll's image.
 */
uint32_t placeAbove(x86::Arena &arena, uint32_t wanted, uint32_t size, uint32_t end);

/** The display the engine is told of through the registry, from Reluva's settings. */
struct Display {
    uint32_t width = 640;
    uint32_t height = 480;
    uint32_t depth = 32;
    uint32_t refreshRate = 60;
    uint32_t multisampleCount = 0;
    bool vsync = true;
};

/** The display from a game's settings (GameTarget::settings): only Reluva's vsync is used so far. */
Display displayFrom(const std::map<std::string, std::string> &settings);

/**
 * Puts what the game reads from the registry in place
 * (docs/engines/nightfire/systems/game-files.md, Where the game writes):
 * the region under the local machine's key, and the display the engine's
 * video settings keep under the user's, as DWORDs.
 */
void seedRegistry(x86::Win32Process &process, const Display &display);

} // namespace reluva::nightfire
