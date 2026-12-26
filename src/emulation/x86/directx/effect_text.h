// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// An effect's text as D3DX's effect compiler takes it (HLSL with
// techniques, `.fx`), read for what a program asks of the effect: its
// parameters with their types, semantics, annotations and starting values,
// and its techniques and passes with their annotations and states. No
// shader code is compiled: functions are only counted, and a pass's states
// are kept as their text (docs/common/x86/d3dx9.md).

namespace reluva::x86::fx {

/** D3DXPARAMETER_CLASS. */
enum class Class : uint32_t { kScalar = 0, kVector = 1, kMatrixRows = 2, kMatrixColumns = 3, kObject = 4, kStruct = 5 };

/** D3DXPARAMETER_TYPE's values used. */
enum class Type : uint32_t {
    kVoid = 0,
    kBool = 1,
    kInt = 2,
    kFloat = 3,
    kString = 4,
    kTexture = 5,
    kTexture1d = 6,
    kTexture2d = 7,
    kTexture3d = 8,
    kTextureCube = 9,
    kSampler = 10,
    kSampler1d = 11,
    kSampler2d = 12,
    kSampler3d = 13,
    kSamplerCube = 14,
    kPixelShader = 15,
    kVertexShader = 16,
};

/** A state assigned in a pass or a sampler_state: `Name[index] = value;`, the value as its text. */
struct State {
    std::string name;
    std::optional<uint32_t> index;
    std::string value;
};

/** What every variable, annotation and struct member is. */
struct Variable {
    std::string name;
    std::string semantic;
    std::string typeName; // as written: "float4x4", "texture", a struct's name
    Class cls = Class::kScalar;
    Type type = Type::kFloat;
    uint32_t rows = 1;
    uint32_t columns = 1;
    uint32_t elements = 0; // an array's; 0 if it isn't one
    std::vector<Variable> annotations;
    std::vector<Variable> members; // a struct's
    // The starting value, a word a component (a float's bits, an int, a
    // bool as 0 or 1), rows by columns, element by element; zeros where the
    // text gives none or isn't read.
    std::vector<uint32_t> value;
    std::string text;          // a string's value
    std::vector<State> states; // a sampler's sampler_state
    bool valueRead = true;     // false where an initializer was there but wasn't plain numbers
    /** Components of one element; a struct's all its members'. */
    uint32_t components() const;
    /** D3DXPARAMETER_DESC's Bytes: the value's, or a pointer's for an object. */
    uint32_t bytes() const;
};

/** A pass: its annotations and states; the shaders' profiles named by its compile states. */
struct Pass {
    std::string name;
    std::vector<Variable> annotations;
    std::vector<State> states;
    std::string vertexProfile; // "vs_2_0"; empty without a vertex shader
    std::string pixelProfile;
};

struct Technique {
    std::string name;
    std::vector<Variable> annotations;
    std::vector<Pass> passes;
};

/** An effect, as read. */
struct Effect {
    std::vector<Variable> parameters; // in the order declared
    std::vector<Technique> techniques;
    uint32_t functions = 0;
};

/** A #define given from outside the text: D3DXMACRO's name and definition. */
using Define = std::pair<std::string, std::string>;
/**
 * Finds an included file's text: `system` for one in <>; nothing if
 * there's none (D3DX's ID3DXInclude::Open).
 */
using Include = std::function<std::optional<std::string>(const std::string &name, bool system)>;

/**
 * Runs the preprocessor over `text`: comments and line joins, #define with
 * and without arguments, #undef, #if, #ifdef, #ifndef, #elif, #else,
 * #endif, #include (through `include`), #error; #pragma and #line are
 * dropped. Macros are expanded in what's left.
 * @return An error naming the line, for #error, an include not found or a
 *         block not closed.
 */
Error preprocess(const std::string &text, const std::vector<Define> &defines, const Include &include, std::string &out);

/**
 * Reads preprocessed text's declarations: the global variables that are
 * parameters (not `static`), struct types, functions (counted and
 * skipped) and techniques.
 * @return An error naming the place where the text isn't an effect.
 */
Error parse(const std::string &text, Effect &out);

} // namespace reluva::x86::fx
