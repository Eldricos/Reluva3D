// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

// What the data viewer and reluva-tool say of a file of any kind.

namespace reluva::jedi {

/**
 * What was read from a file, as a checksum (FNV-1a, 64 bits): it changes
 * when a reader does, and holds nothing of the game's own.
 */
class Checksum {
public:
    /** Adds a number, a text or a list, whatever the machine's byte order. */
    ///@{
    template<typename T>
        requires std::is_integral_v<T>
    void add(T value) {
        for (size_t i = 0; i < 8; ++i)
            addByte(uint8_t(uint64_t(int64_t(value)) >> (i * 8)));
    }
    void add(std::string_view text) {
        for (const char c : text)
            addByte(uint8_t(c));
        addByte(0);
    }
    void add(const std::vector<uint8_t> &bytes) {
        for (const uint8_t b : bytes)
            addByte(b);
    }
    ///@}

    uint64_t value() const { return _hash; }

private:
    void addByte(uint8_t b) { _hash = (_hash ^ b) * 0x100000001b3ull; }

    uint64_t _hash = 0xcbf29ce484222325ull;
};

/**
 * Reads a file by the kind its name ends with, says what it is in a line,
 * and adds all that was read to `sum`.
 */
Error describeFile(std::string_view name, const std::vector<uint8_t> &data, std::string &line, Checksum &sum);

/** The name's ending, in small letters, without the dot: a file's kind. */
std::string kindOf(std::string_view name);

/** Whether describeFile knows the kind; music and films are still to come. */
bool isKnownKind(std::string_view kind);

} // namespace reluva::jedi
