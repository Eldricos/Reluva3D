// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game/savestate.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace reluva::newworlds::save {

void Serializer::raw(void *p, size_t n) {
    auto *b = static_cast<uint8_t *>(p);
    if (_saving) {
        const size_t at = _bytes.size();
        _bytes.insert(_bytes.end(), b, b + n);
        if constexpr (std::endian::native == std::endian::big)
            std::reverse(_bytes.begin() + std::ptrdiff_t(at), _bytes.end());
        return;
    }
    if (!ok() || _bytes.size() - _pos < n) {
        fail("the state ends early");
        std::memset(b, 0, n);
        return;
    }
    std::memcpy(b, _bytes.data() + _pos, n);
    if constexpr (std::endian::native == std::endian::big)
        std::reverse(b, b + n);
    _pos += n;
}

void Serializer::blob(void *p, size_t n) {
    auto *b = static_cast<uint8_t *>(p);
    if (_saving) {
        _bytes.insert(_bytes.end(), b, b + n);
        return;
    }
    if (!ok() || _bytes.size() - _pos < n) {
        fail("the state ends early");
        std::memset(b, 0, n);
        return;
    }
    std::memcpy(b, _bytes.data() + _pos, n);
    _pos += n;
}

uint32_t Serializer::count(size_t n, size_t minBytes) {
    uint32_t c = uint32_t(n);
    raw(&c, 4);
    if (loading() && ok() && uint64_t(c) * std::max<size_t>(minBytes, 1) > _bytes.size() - _pos) {
        fail("a list longer than the state");
        c = 0;
    }
    return ok() ? c : 0;
}

} // namespace reluva::newworlds::save
