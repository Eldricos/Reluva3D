// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/environment.h"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace reluva::x86 {

/**
 * One of EAX 2.0's two property sets, by which a program sets the
 * environment and each source in it (docs/common/audio/environments.md).
 * The first property is the structure of all the others, which are its
 * fields, of four bytes each, in its order.
 */
class EaxProperties {
public:
    enum class Set { kListener, kSource };
    /** The set a program names by its GUID, as ComHost::guid writes it. */
    static std::optional<Set> named(std::string_view guid);

    explicit EaxProperties(Set set);

    /** Whether a property's in the set; its number may say it's deferred. */
    bool has(uint32_t property) const;
    /** Whether that's no property, but asks for the deferred ones to be applied. */
    static bool commits(uint32_t property);
    /** How many four-byte values it is. */
    uint32_t valuesOf(uint32_t property) const;
    /**
     * Sets a property from its `values`: with the deferred ones, or, if it
     * says it's deferred, once they're applied. Values out of its range are
     * taken as the nearest in it.
     */
    void set(uint32_t property, const std::vector<uint32_t> &values);
    std::vector<uint32_t> get(uint32_t property) const;
    void commit() { _now = _next; }

    /** What the listener's set comes to. */
    audio::Environment environment() const;
    /** What a source's comes to. */
    audio::EnvironmentSource source() const;

private:
    void put(size_t field, uint32_t bits);
    float real(size_t field) const;
    int32_t whole(size_t field) const { return int32_t(_now[field]); }

    Set _set;
    std::vector<uint32_t> _now;
    std::vector<uint32_t> _next; // with those deferred
};

} // namespace reluva::x86
