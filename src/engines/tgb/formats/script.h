// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

// A compiled TorqueScript file (.dso), and its code taken apart
// (docs/engines/tgb/games/majestymanor/formats/dso.md, where each
// operation's work is described).

namespace reluva::tgb {

/** The operations of the scripts' stack machine, by their codes in a file. */
enum class Op : uint8_t {
    kDeclareFunction,
    kCreateObject,
    kRegisterObject,
    kFinishObject,
    kGoIfNumberZero,
    kGoIfZero,
    kGoIfNumber,
    kGoIfNotZero,
    kGoIfZeroOrTake,
    kGoIfNotZeroOrTake,
    kGo,
    kReturn,
    kEqual,
    kGreater,
    kGreaterOrEqual,
    kLess,
    kLessOrEqual,
    kNotEqual,
    kBitXor,
    kRemainder,
    kBitAnd,
    kBitOr,
    kNot,
    kNotNumber,
    kBitNot,
    kShiftRight,
    kShiftLeft,
    kBoth,
    kEither,
    kAdd,
    kSubtract,
    kMultiply,
    kDivide,
    kNegate,
    kVariable,
    kMakeVariable,
    kNamedVariable,
    kMakeNamedVariable,
    kVariableToInteger,
    kVariableToNumber,
    kVariableToText,
    kIntegerToVariable,
    kNumberToVariable,
    kTextToVariable,
    kObject,
    kNewObject,
    kField,
    kFieldIndex,
    kFieldToInteger,
    kFieldToNumber,
    kFieldToText,
    kIntegerToField,
    kNumberToField,
    kTextToField,
    kTextToInteger,
    kTextToNumber,
    kDropText,
    kNumberToInteger,
    kNumberToText,
    kDropNumber,
    kIntegerToNumber,
    kIntegerToText,
    kDropInteger,
    kInteger,
    kNumber,
    kTaggedText,
    kText,
    kName,
    kFindAndCall,
    kCall,
    kNextText,
    kNextTextAfterCharacter,
    kNextTextAfterUnderscore,
    kNextTextAfterNul,
    kJoinText,
    kPreviousText,
    kCompareText,
    kEndArgument,
    kStartCall,
    kDebuggerStop,
};

/** How many operations there are: a code from this on isn't one. */
constexpr uint32_t kOpCount = 80;

/** What follows an operation in the code. */
struct Operand {
    /** What the code means. */
    enum class Kind { kCount, kPlace, kName, kText, kNumber, kCharacter };
    Kind kind = Kind::kCount;
    uint32_t code = 0;
    std::string text; ///< The name, the text or the character; a number written out.
};

/** One operation of a script's code, with what follows it. */
struct Instruction {
    uint32_t place = 0; ///< In codes from the file's first, as jumps count.
    Op op = Op::kReturn;
    bool inFunction = false; ///< Its texts and numbers are then the functions'.
    std::vector<Operand> operands;
};

/** A compiled script, as its file has it. */
class CompiledScript {
public:
    /** A place in the code, and the line of the source it's from. */
    struct LineMark {
        uint32_t place;
        uint32_t line;
    };

    /** Reads a file; fails, with nothing kept, if it isn't one or is damaged. */
    Error read(const std::vector<uint8_t> &file);

    const std::vector<uint32_t> &code() const { return _code; }
    const std::vector<LineMark> &lineMarks() const { return _lineMarks; }
    /** A text, by its offset in the functions' table or the other one; empty past the table's end. */
    std::string text(uint32_t offset, bool inFunction) const;
    /** The numbers of functions, or those outside them. */
    const std::vector<double> &numbers(bool inFunction) const { return inFunction ? _functionNumbers : _numbers; }
    /** The name that goes in the code at a place; empty for none. */
    std::string nameAt(uint32_t place) const;

    /**
     * Takes the code apart, in order. Fails at an operation that isn't
     * one, at one cut short, and at a jump into the middle of another.
     */
    Error takeApart(std::vector<Instruction> &out) const;

private:
    Error readParts(const std::vector<uint8_t> &file);
    bool isNameMissing(uint32_t place) const;

    std::string _texts; // each ended by a NUL
    std::string _functionTexts;
    std::vector<double> _numbers;
    std::vector<double> _functionNumbers;
    std::vector<uint32_t> _code;
    std::vector<LineMark> _lineMarks;
    std::map<uint32_t, uint32_t> _names; // place in the code -> offset in _texts
};

/** An operation's name, in words: "go if zero". */
const char *opName(Op op);

/** The code as lines of text, for reading: a place, the operation and what follows it. */
std::vector<std::string> listScript(const std::vector<Instruction> &code);

} // namespace reluva::tgb
