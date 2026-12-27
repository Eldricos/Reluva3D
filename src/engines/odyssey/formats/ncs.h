// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::odyssey {

class NWScript;

/**
 * The opcodes of a compiled script, by Torlack's names
 * (docs/engines/odyssey/games/kotor/formats/ncs.md#the-opcodes).
 */
enum class NCSOp : uint8_t {
    kCopyDownSP = 0x01,
    kReserve = 0x02,
    kCopyTopSP = 0x03,
    kConst = 0x04,
    kAction = 0x05,
    kLogicalAnd = 0x06,
    kLogicalOr = 0x07,
    kInclusiveOr = 0x08,
    kExclusiveOr = 0x09,
    kBitwiseAnd = 0x0a,
    kEqual = 0x0b,
    kNotEqual = 0x0c,
    kGreaterOrEqual = 0x0d,
    kGreater = 0x0e,
    kLess = 0x0f,
    kLessOrEqual = 0x10,
    kShiftLeft = 0x11,
    kShiftRight = 0x12,
    kUnsignedShiftRight = 0x13,
    kAdd = 0x14,
    kSubtract = 0x15,
    kMultiply = 0x16,
    kDivide = 0x17,
    kModulus = 0x18,
    kNegate = 0x19,
    kComplement = 0x1a,
    kMoveSP = 0x1b,
    kStoreStateAll = 0x1c,
    kJump = 0x1d,
    kJumpSubroutine = 0x1e,
    kJumpIfZero = 0x1f,
    kReturn = 0x20,
    kDestruct = 0x21,
    kNot = 0x22,
    kDecrementSP = 0x23,
    kIncrementSP = 0x24,
    kJumpIfNotZero = 0x25,
    kCopyDownBP = 0x26,
    kCopyTopBP = 0x27,
    kDecrementBP = 0x28,
    kIncrementBP = 0x29,
    kSaveBP = 0x2a,
    kRestoreBP = 0x2b,
    kStoreState = 0x2c,
    kNoOp = 0x2d,
};

/** The type bytes the scripts use, as ncs.md's table of types has them. */
namespace ncs_type {
constexpr uint8_t kNone = 0;
constexpr uint8_t kInt = 3;
constexpr uint8_t kFloat = 4;
constexpr uint8_t kString = 5;
constexpr uint8_t kObject = 6;
constexpr uint8_t kEngineFirst = 0x10; ///< Effect, event, location, talent: 0x10 plus the structure's number.
constexpr uint8_t kStructures = 0x24;  ///< Two structures, compared with a u16 size.
} // namespace ncs_type

/** One instruction, as it lies in the file. */
struct NCSInstruction {
    uint32_t at = 0;   ///< From the file's start, where jumps count from.
    uint32_t size = 0; ///< In bytes, the opcode and type included.
    NCSOp op = NCSOp::kNoOp;
    uint8_t type = 0;
    /**
     * What the operands say, by opcode:
     * - copies (`CPDOWNSP`, `CPTOPSP`, `CPDOWNBP`, `CPTOPBP`): `value` the
     *   offset, `count` the bytes;
     * - `CONST`: `value` an int or object, `real` a float, `text` a string;
     * - `ACTION`: `value` the routine's number, `count` the arguments;
     * - `EQUAL`, `NEQUAL` of type 0x24: `count` the bytes compared;
     * - `MOVSP`, `DECISP`, `INCISP`, `DECIBP`, `INCIBP`: `value` the offset;
     * - jumps: `value` the distance from this instruction's start;
     * - `DESTRUCT`: `value` the bytes removed, `count` the offset of those
     *   kept, `kept` how many;
     * - `STORE_STATE`: `value` the bytes from BP, `count` those from SP.
     */
    int32_t value = 0;
    int32_t count = 0;
    int32_t kept = 0;
    float real = 0;
    std::string text;
};

/** The name ncs.md gives an opcode, as `CPDOWNSP`; "?" for one it doesn't know. */
const char *ncsOpName(NCSOp op);

/**
 * A compiled script (`.ncs`): its instructions decoded end to end, as
 * docs/engines/odyssey/games/kotor/formats/ncs.md lays them out.
 */
class NCSScript {
public:
    /**
     * Reads a script from its bytes.
     * @return An error naming the first thing that doesn't read: the
     *         signature, an opcode or type it doesn't know, operands past
     *         the end, a jump that doesn't land on an instruction. The
     *         script is then left empty.
     */
    Error parse(const std::vector<uint8_t> &data);

    const std::vector<NCSInstruction> &instructions() const { return _instructions; }
    /** The file's bytes, as read: what a save holds of the code. */
    const std::vector<uint8_t> &bytes() const { return _bytes; }
    /** The header's size field, which every script of the game's gives as its own size. */
    uint32_t sizeField() const { return _sizeField; }
    /** The index of the instruction starting at `at`, or -1 if none does. */
    int indexAt(uint32_t at) const;

private:
    std::vector<NCSInstruction> _instructions;
    std::vector<uint8_t> _bytes;
    uint32_t _sizeField = 0;
};

/**
 * The script as text, an instruction a line: where it starts, in hex, its
 * name, its type and operands; a jump's target and, with `routines`, a
 * routine's name.
 */
std::string disassemble(const NCSScript &script, const NWScript *routines = nullptr);

} // namespace reluva::odyssey
