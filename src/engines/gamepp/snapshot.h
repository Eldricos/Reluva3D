// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/serializer.h"

#include <array>
#include <bit>
#include <deque>
#include <map>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace reluva::gamepp {

/**
 * All that a saved game keeps, written and read by the same code
 * (docs/engines/gamepp/systems/saved-games.md). A type of our own says what
 * it has in a member:
 *
 *     void keep(Snapshot &s) { s(_health, _name); }
 */
class Snapshot {
public:
    explicit Snapshot(Serializer &to) : _to(to) {}

    bool isLoading() const { return _to.isLoading(); }
    bool failed() const { return _to.err(); }
    void fail() { _to.fail(); }

    template<typename... Values>
    void operator()(Values &...values) {
        (keep(values), ...);
    }

private:
    template<typename T>
    void keep(T &value) {
        if constexpr (std::is_same_v<T, float>) {
            auto bits = std::bit_cast<uint32_t>(value);
            _to.syncAsUint32(bits);
            value = std::bit_cast<float>(bits);
        } else if constexpr (std::is_same_v<T, bool>) {
            _to.syncAsBool(value);
        } else if constexpr (std::is_integral_v<T>) {
            _to.syncAsInt(value, int(sizeof(T)));
        } else if constexpr (std::is_enum_v<T>) {
            auto number = std::underlying_type_t<T>(value);
            keep(number);
            value = T(number);
        } else {
            value.keep(*this);
        }
    }
    void keep(std::string &value) { _to.syncString(value); }
    // The standard fixes its text for all systems.
    void keep(std::mt19937 &value) {
        std::stringstream text;
        text << value;
        std::string all = text.str();
        keep(all);
        if (isLoading() && !(std::istringstream(all) >> value))
            fail();
    }
    template<typename T, size_t Count>
    void keep(std::array<T, Count> &values) {
        for (T &v : values)
            keep(v);
    }
    template<typename T>
    void keep(std::vector<T> &values) {
        _to.syncVector(values, [this](Serializer &, T &v) { keep(v); });
    }
    template<typename T>
    void keep(std::optional<T> &value) {
        bool has = value.has_value();
        keep(has);
        if (isLoading())
            value = has ? std::optional(T()) : std::nullopt;
        if (value)
            keep(*value);
    }
    template<typename Key, typename T>
    void keep(std::map<Key, T> &values) {
        uint32_t count = uint32_t(values.size());
        keep(count);
        if (isLoading()) {
            values.clear();
            for (uint32_t i = 0; i < count && !failed(); ++i) {
                Key key{};
                keep(key);
                keep(values[key]);
            }
            return;
        }
        for (auto &[key, value] : values) {
            Key copy = key;
            keep(copy);
            keep(value);
        }
    }
    template<typename T>
    void keep(std::deque<T> &values) {
        std::vector<T> all(values.begin(), values.end());
        keep(all);
        values.assign(all.begin(), all.end());
    }
    template<typename A, typename B>
    void keep(std::pair<A, B> &value) {
        keep(value.first);
        keep(value.second);
    }

    Serializer &_to;
};

} // namespace reluva::gamepp
