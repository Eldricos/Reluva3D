// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::stacademy {

/** One of a script's procedures. */
struct ScriptProcedure {
    /** What its flags say. */
    enum Flags : uint32_t {
        kTimed = 1,       ///< Called at a time.
        kConditional = 2, ///< Called once a condition holds.
        kImported = 4,    ///< In another script: it has no body here.
        kExported = 8,    ///< For other scripts to call.
        kCritical = 16,   ///< Not to be interrupted by the other scripts running.
    };
    std::string name;
    uint32_t flags = 0;
    uint32_t condition = 0; ///< Where its condition's code starts, or 0.
    uint32_t body = 0;      ///< Where its code starts, in the file; 0 if imported.
    uint32_t arguments = 0;
};

/** One instruction. */
struct ScriptOp {
    /** The four with a value after them. */
    ///@{
    static constexpr uint16_t kInteger = 0xc001;
    static constexpr uint16_t kFloat = 0xa001;
    static constexpr uint16_t kString = 0x9001;
    static constexpr uint16_t kBuiltString = 0x9801;
    ///@}
    uint32_t at = 0; ///< Where it is in the file, as jumps give it.
    uint16_t code = 0;
    uint32_t value = 0; ///< For those four.
};

/** A compiled script (`.INT`; docs/engines/stacademy/formats/int.md). */
struct Script {
    std::vector<ScriptProcedure> procedures;
    std::map<uint32_t, std::string> names;   ///< Of procedures and exported variables, by place in their table.
    std::map<uint32_t, std::string> strings; ///< By place in theirs.
    std::vector<ScriptOp> ops;
};

/** Whether `data` starts as a script: `CSHIP.INT`, a list of ships' names, doesn't. */
bool isScript(const uint8_t *data, size_t size);
/** Reads a script. */
Error readScript(const uint8_t *data, size_t size, Script &out);

/** An instruction's name: as the program's own messages have it, else its number ("op_804d"). */
std::string scriptOpName(uint16_t code);
/** The script as text: each procedure with its instructions, a line each. */
std::vector<std::string> disassemble(const Script &script);

} // namespace reluva::stacademy
