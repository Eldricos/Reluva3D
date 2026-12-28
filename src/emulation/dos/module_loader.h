// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {
class Cpu;
}

namespace reluva::dos {

class Dpmi;

/**
 * DOS/16M's module loader as a DOS/4GW Professional program finds it
 * (docs/common/dos/glide.md#the-module-loader). After DOS/4G's FF00h, GS
 * selects a kernel block listing one package, LINEXE_LOADER. Its
 * procedures load a module by name and give its procedures' addresses. The
 * modules are the machine's own: has() and find() answer for them.
 * Everything it knows of the layout is what GTA's demo reads of it.
 */
class ModuleLoader {
public:
    /** What it takes in the processor's memory, from place()'s address. */
    static constexpr uint32_t kBytes = 0x1000;

    /**
     * Writes the kernel block, the package and its procedures at `at`, and
     * makes their selectors.
     * @param vector The interrupt its procedures raise, which the machine
     *        passes to call().
     */
    Error place(x86::Cpu &cpu, Dpmi &dpmi, uint32_t at, uint8_t vector);
    /** The kernel block's selector and base, for FF00h's GS. */
    ///@{
    uint16_t kernel() const { return _kernel; }
    uint32_t kernelBase() const { return _at; }
    ///@}
    /**
     * Carries out a call of one of its procedures: an interrupt `vector`
     * raised in its code.
     * @return False if it wasn't one of its procedures.
     */
    bool call(x86::Cpu &cpu, Dpmi &dpmi, uint8_t vector);

    // Whether a module, by its name without folder or extension, in
    // capitals ("GLIDE2X"), is the machine's to give.
    std::function<bool(const std::string &module)> has;
    // A procedure's address in the flat code segment, by the name the
    // program asks for, or none.
    std::function<std::optional<uint32_t>(const std::string &module, const std::string &procedure)> find;
    // Each call, for a log: the procedure, the module and what it gave.
    std::function<void(const std::string &line)> log;

private:
    enum Procedure : uint8_t { kLoadModule, kFreeModule, kGetModHandle, kGetProcAddr, kProcedures };

    std::string string(const x86::Cpu &cpu, const Dpmi &dpmi, uint16_t selector, uint32_t offset) const;
    uint16_t handle(const std::string &path);

    uint32_t _at = 0;
    uint8_t _vector = 0;
    uint16_t _kernel = 0;
    uint16_t _package = 0; // the package's data: its procedures' names, and the strings the program looks for
    uint16_t _code = 0;
    std::vector<std::string> _loaded; // handle - 1 -> module
};

} // namespace reluva::dos
