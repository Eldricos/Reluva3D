// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/ne.h"
#include "common/types.h"
#include "emulation/x86/cpu16.h"
#include "emulation/x86/segment_memory.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::x86 {

/**
 * Loads 16-bit Windows programs and DLLs for the 16-bit processor: their
 * segments, what they import from each other and from C++, and the thunks
 * for calling a program's functions back (docs/common/x86/ne-loader.md).
 */
class NeLoader {
public:
    /** Both have to outlive this. */
    NeLoader(Cpu16 &cpu, SegmentMemory &memory) : _cpu(cpu), _memory(memory) {}
    ~NeLoader();
    NeLoader(const NeLoader &) = delete;
    NeLoader &operator=(const NeLoader &) = delete;

    /** A program or DLL that's loaded. */
    struct Module {
        std::string name; // in capitals
        NeImage image;
        std::vector<uint8_t> file;       // for its resources
        std::vector<uint16_t> selectors; // of its segments, in order
        uint16_t handle = 0;             // a selector of a copy of its header
        uint16_t instance = 0;           // its automatic data segment, or its handle if it has none
        uint16_t heapSize = 0;           // the bytes at that segment's end for the local heap
        uint16_t stackTop = 0;           // where the stack before them starts, going down; 0 for a DLL
        bool initialized = false;        // a DLL's start-up has been run
    };

    // What C++ gives them. Modules' and functions' names in any case.

    /** Gives a DLL's function, by ordinal and name; either may be 0 or empty. */
    void addFunction(std::string_view module, uint16_t ordinal, std::string_view name, Cpu16::Native function);
    /** Gives one that isn't a function, but a number imported as an offset (KERNEL's `__AHINCR`). */
    void addValue(std::string_view module, uint16_t ordinal, std::string_view name, uint16_t value);
    /** Whether C++ gives anything of a module. */
    bool gives(std::string_view module) const;
    // Reads a DLL's file, by its module name; false if there's none. A
    // module given in C++ isn't looked for.
    std::function<bool(const std::string &module, std::vector<uint8_t> &file)> readLibrary;

    // Loading.

    /**
     * Loads a program or DLL and the DLLs it imports from, without running
     * any of them. What nothing gives is left to fail when it's called
     * (missing()). If it fails, nothing is left loaded.
     */
    Error load(std::vector<uint8_t> file, Module *&out);
    /** A loaded module by name, or null. */
    Module *module(std::string_view name);
    /** A loaded module by its handle, its instance or one of its segments, or null. */
    Module *moduleOf(uint16_t selector);
    /** Imports that nothing gives, as `KERNEL.91` or `LIB.NAME`, in the order they were met. */
    const std::vector<std::string> &missing() const { return _missing; }
    /**
     * Where a module's function is, loaded or C++ (GetProcAddress); 0 if it
     * hasn't that one. By name if there is one, or else by ordinal.
     */
    FarPointer procedure(std::string_view module, std::string_view name, uint16_t ordinal = 0);

    // Running.

    /**
     * Sets the registers as a program starts with them, its stack included.
     * @param psp What ES holds: the selector of the program segment prefix.
     */
    Error enter(const Module &program, uint16_t psp);
    /**
     * Runs the start-up of every DLL that hasn't had its own run, each after
     * those it imports from, on the stack there is. Fails if one says it did.
     */
    Error initializeLibraries();
    /**
     * A thunk that calls `function` with an instance's data segment in AX,
     * for its prologue to load (MakeProcInstance); 0 if there's no room.
     */
    FarPointer makeThunk(FarPointer function, uint16_t instance);
    /** Gives one back (FreeProcInstance); false if it isn't one. */
    bool freeThunk(FarPointer thunk);

private:
    using Key = std::pair<std::string, std::string>; // a module, and a name in capitals or an ordinal as #1

    Error loadOne(std::vector<uint8_t> file);
    Error place(Module &m);
    FarPointer entryOf(const Module &m, uint16_t ordinal) const;
    Error relocate(Module &m, uint16_t number);
    Error apply(const NeRelocation &r, FarPointer target, uint16_t selector);
    void fixPrologues(Module &m);
    FarPointer import(const NeRelocation &r);
    void unload(size_t from);
    bool isThunk(FarPointer p) const;

    Cpu16 &_cpu;
    SegmentMemory &_memory;
    std::vector<std::unique_ptr<Module>> _modules;
    std::vector<Module *> _order; // each after those it imports from, unless they import each other
    std::map<Key, FarPointer> _given;
    std::set<std::string> _native;    // the modules C++ gives something of
    std::map<Key, FarPointer> _stubs; // for what nothing gives
    std::vector<std::string> _missing;
    uint16_t _thunks = 0; // their segment
    std::vector<bool> _thunkUsed;
};

} // namespace reluva::x86
