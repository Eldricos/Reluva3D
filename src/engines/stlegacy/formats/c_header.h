// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The configuration the game reads as C declarations (its IParser):
// RTS_CFG.h and what it includes, game_cfg.h, the AI's .aip plans and .frm
// formations, AI/strategic_AI_config.txt. See
// docs/engines/stlegacy/formats/c-headers.md.

#include "common/types.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::stlegacy {

/** A number or a string, as a declaration or a `#define` gives it. */
struct CValue {
    enum class Type {
        kInteger, // int, long and char, and expressions of integers alone
        kReal,    // float and double
        kString,  // a char array's text
    };
    Type type = Type::kInteger;
    int32_t integer = 0;
    double real = 0;
    std::string string;

    /** As a number, whichever it holds; 0 for a string. */
    double number() const { return type == Type::kInteger ? double(integer) : type == Type::kReal ? real : 0.0; }
};

/** A field of a struct, or a variable's type: a basic type or a struct's name. */
struct CField {
    /** `int`, `long`, `char`, `float`, `double`, or a struct declared before. */
    std::string type;
    std::string name;
    /** A char array's size; 0 when it isn't an array. */
    int chars = 0;
};

/** A struct declared in a file. */
struct CStruct {
    std::string name;
    std::vector<CField> fields;
};

/** A variable declared in a file. */
struct CVariable {
    CField declared;
    /** How many elements, when it's an array of structs; 0 when it isn't an array. */
    int count = 0;
    /**
     * Its value, or a struct array's fields, element after element (count
     * times its struct's fields); empty when it has no initializer.
     */
    std::vector<CValue> values;
};

/** What a file declares, with what it includes. */
struct CDeclarations {
    std::vector<CStruct> structs;
    std::vector<CVariable> variables;
    /** `#define NAME value`, in order; a value of a single number or string, or empty. */
    std::vector<std::pair<std::string, CValue>> defines;
    /** Every `#include`'s name, in the order they came, and those not found. */
    ///@{
    std::vector<std::string> includes;
    std::vector<std::string> missing;
    ///@}
    /** What IParser logs as an error and goes on past: a name not declared. */
    std::vector<std::string> warnings;

    /** The last variable of a name, as a later declaration takes its place; null when there's none. */
    const CVariable *find(std::string_view name) const;
};

/** A file's text by the name an `#include` gives; nothing when there's no such file. */
using CIncludeReader = std::function<std::optional<std::string>(std::string_view name)>;

/**
 * Reads a file's declarations as IParser does (0x627c40): `#include`d files
 * where they're named, `#define`, structs of the basic types and char
 * arrays, variables with an initializer of an expression over numbers and
 * earlier names, and arrays of structs filled field after field.
 * Arithmetic is taken to be C's: integers alone stay integers.
 * @param include Reads an included file; a name it can't find is listed in `missing`.
 * @return An error, with its line, for what isn't a declaration.
 */
Error parseCDeclarations(std::string_view data, const CIncludeReader &include, CDeclarations &out);

} // namespace reluva::stlegacy
