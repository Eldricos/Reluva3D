// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/formats/script.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// What a TorqueScript text says, before it's compiled. The language was
// worked out by giving the program's own compiler scripts of ours
// (docs/engines/tgb/games/majestymanor/systems/scripts.md, The language).

namespace reluva::tgb {

struct Expression;
struct Statement;
/** Shared, as each case of a `switch` has the same value to test. */
using ExpressionPtr = std::shared_ptr<Expression>;
using Statements = std::vector<Statement>;

/** Something with a value. */
struct Expression {
    enum class Kind {
        kInteger,  ///< `integer`.
        kNumber,   ///< `number`.
        kText,     ///< `text`, in double quotes.
        kTagged,   ///< `text`, in single quotes.
        kName,     ///< `text`, without quotes.
        kVariable, ///< `text` with its `$` or `%`; its index, if any, in `parts`.
        kField,    ///< Of the object in `parts`; then its index, if any.
        kSum,      ///< `op` on the two numbers in `parts`.
        kBits,     ///< `op` on two integers.
        kCompare,  ///< `op` on two numbers; gives an integer.
        kLogic,    ///< `op` is the jump that leaves the second part out.
        kJoin,     ///< Two texts, with `joiner` between them.
        kSame,     ///< Whether two texts are the same, or aren't if `isNot`.
        kNot,
        kBitNot,
        kNegate,
        kChoice, ///< `a ? b : c`.
        kAssign, ///< A variable or a field, and its value.
        kChange, ///< The same, with `op`: `+=`, `++`.
        kCall,   ///< Its arguments in `parts`, the object first for a method.
        kNew,    ///< Makes `object`.
    };
    /** What a call calls: the numbers that the code has for it. */
    enum class CallKind : uint32_t { kFunction, kMethod, kParent };
    /** An object that a script makes. */
    struct NewObject {
        struct Field {
            std::string name;
            ExpressionPtr index; ///< Null for none.
            ExpressionPtr value;
        };
        ExpressionPtr className;
        ExpressionPtr name;
        std::string parent; ///< The object whose fields it starts with.
        std::vector<ExpressionPtr> arguments;
        std::vector<Field> fields;
        std::vector<NewObject> children;
        bool isDatablock = false;
    };

    Kind kind = Kind::kInteger;
    uint32_t line = 0; ///< A text's, for the compiler's messages.
    std::string text;
    std::string space; ///< A call's `Space::`.
    uint32_t integer = 0;
    float number = 0;
    Op op = Op::kReturn;
    char joiner = 0; ///< 0 for none.
    bool isNot = false;
    CallKind call = CallKind::kFunction;
    int depth = 1; ///< How many are within one another here, held low so that going through them can't fill the stack.
    std::vector<ExpressionPtr> parts;
    std::unique_ptr<NewObject> object;
};

struct Statement {
    enum class Kind { kExpression, kIf, kLoop, kReturn, kBreak, kContinue, kFunction };
    Kind kind = Kind::kExpression;
    uint32_t line = 0;
    ExpressionPtr value; ///< What's worked out, given back or, for kIf and kLoop, tested. Null for none.
    ExpressionPtr first; ///< Before a loop.
    ExpressionPtr next;  ///< After each time round it.
    Statements body;
    Statements otherwise;
    // A function's:
    std::string name;
    std::string space;
    std::string package;
    std::vector<std::string> arguments;
};

/** A text's statements, or the line of what isn't TorqueScript in it. */
struct ParsedScript {
    Statements statements;
    uint32_t errorLine = 0; ///< 0 for none.
};

ParsedScript parseScript(std::string_view text);

} // namespace reluva::tgb
