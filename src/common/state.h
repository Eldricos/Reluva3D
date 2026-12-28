// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace reluva {

/**
 * A machine's state, saved or loaded by the same calls
 * (docs/common/state.md): each part lists what it holds once, in
 * `sync(SavedState &)`, and the same list writes it and reads it back.
 *
 * Little-endian on every host. A load that runs short, or meets a part
 * that isn't the one it expects, fails, and every later read gives 0, so
 * a part can read on without checking; the caller asks error() at the end.
 */
class SavedState {
public:
    /**
     * A saved state as a file's bytes: Reluva's mark, `kind` and its
     * `version`, the contents' length and MD5, then the contents.
     */
    static std::vector<uint8_t> seal(std::string_view kind, uint32_t version, const std::vector<uint8_t> &contents);
    /**
     * The contents of a file seal() made, in `contents` (a view into
     * `file`): fails for another kind or version, or a file cut short or
     * changed since.
     */
    static Error unseal(std::span<const uint8_t> file, std::string_view kind, uint32_t version,
                        std::span<const uint8_t> &contents);

    /** A state to write into, from empty. */
    static SavedState saving() { return SavedState(false, {}); }
    /** A state to read `bytes` from; they must outlive it. */
    static SavedState loading(std::span<const uint8_t> bytes) { return SavedState(true, bytes); }

    bool isLoading() const { return _loading; }
    /** What was written, for a state being saved. */
    std::vector<uint8_t> take() { return std::move(_out); }
    /** Why the load failed, or success. */
    Error error() const { return _error.empty() ? Error::success() : Error::fail(_error); }
    /** What's left to read. */
    size_t remaining() const { return _in.size() - _at; }
    /** Fails the load (or the save) for `why`, if it hasn't failed already. */
    void fail(const std::string &why) {
        if (_error.empty())
            _error = why;
    }

    /** A part's name, written before it, so a load can tell it's reading the part it expects. */
    void part(std::string_view name);

    /** A number, flag or enumeration. */
    template<typename T>
        requires std::is_integral_v<T> || std::is_enum_v<T>
    void io(T &v) {
        if constexpr (std::is_same_v<T, bool>) {
            uint8_t b = v ? 1 : 0;
            io(b);
            v = b != 0;
        } else if constexpr (std::is_enum_v<T>) {
            auto u = static_cast<std::underlying_type_t<T>>(v);
            io(u);
            v = static_cast<T>(u);
        } else {
            using U = std::make_unsigned_t<T>;
            uint64_t bits = uint64_t(U(v));
            number(bits, sizeof(T));
            v = T(U(bits));
        }
    }
    /** Doubles and floats by their bits, so they come back exactly. */
    void io(double &v) {
        auto bits = std::bit_cast<uint64_t>(v);
        io(bits);
        v = std::bit_cast<double>(bits);
    }
    void io(float &v) {
        auto bits = std::bit_cast<uint32_t>(v);
        io(bits);
        v = std::bit_cast<float>(bits);
    }
    void io(std::string &s);
    template<typename T, size_t N>
    void io(std::array<T, N> &a) {
        for (T &v : a)
            io(v);
    }
    template<typename T>
    void io(std::vector<T> &v) {
        uint64_t n = v.size();
        io(n);
        if (_loading) {
            if (n > remaining()) { // each element is at least a byte
                fail("a list longer than the state");
                n = 0;
            }
            v.assign(size_t(n), T{});
        }
        for (T &e : v)
            io(e);
    }
    void io(std::vector<uint8_t> &v);
    void io(std::vector<bool> &v);
    template<typename A, typename B>
    void io(std::pair<A, B> &p) {
        io(p.first);
        io(p.second);
    }
    template<typename K, typename V>
    void io(std::map<K, V> &m) {
        std::vector<std::pair<K, V>> all(m.begin(), m.end());
        io(all);
        if (_loading)
            m = std::map<K, V>(all.begin(), all.end());
    }
    template<typename T>
    void io(std::set<T> &m) {
        std::vector<T> all(m.begin(), m.end());
        io(all);
        if (_loading)
            m = std::set<T>(all.begin(), all.end());
    }
    template<typename T>
    void io(std::optional<T> &v) {
        bool has = v.has_value();
        io(has);
        if (_loading && has != v.has_value())
            v = has ? std::optional<T>(T{}) : std::nullopt;
        if (v)
            io(*v);
    }
    /** `size` raw bytes at `data`, as they are in memory: for plain data only, on one host's layout. */
    void bytes(void *data, size_t size);
    /**
     * A block of memory, its runs of zeros written short: a machine's
     * memory is mostly empty. Its size must be the same when loading.
     */
    void memory(uint8_t *data, size_t size);

private:
    SavedState(bool loading, std::span<const uint8_t> in) : _loading(loading), _in(in) {}
    void number(uint64_t &v, size_t size);
    bool take(void *to, size_t size);

    bool _loading = false;
    std::span<const uint8_t> _in;
    size_t _at = 0;
    std::vector<uint8_t> _out;
    std::string _error;
};

} // namespace reluva
