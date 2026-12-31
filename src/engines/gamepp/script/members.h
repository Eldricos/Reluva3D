// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace reluva::gamepp {

/** The most words a value takes: a Transformation's. */
constexpr uint32_t kMostWords = 12;
using ScriptValue = std::array<uint32_t, kMostWords>;

/** How many 4-byte words a type's value takes; 1 for a type it doesn't know. */
uint32_t wordsOf(uint32_t type);

/** A member of a structure, as a line's part gives it. */
struct ScriptMember {
    uint32_t type = 0;
    uint32_t offset = 0;   ///< In words, from the structure's start.
    bool computed = false; ///< Worked out from the structure (computeMember), so it can't be written.
};
/** Member 0 is the structure itself. Nothing for a member its type doesn't have. */
std::optional<ScriptMember> memberOf(uint32_t type, uint32_t member);
/** A computed member's value. */
ScriptValue computeMember(uint32_t type, uint32_t member, std::span<const uint32_t> structure);

/** One of a type's named constants, such as the Color yellow. */
std::optional<ScriptValue> constantOf(uint32_t type, uint32_t which);

} // namespace reluva::gamepp
