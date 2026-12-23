// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/savestate.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace reluva::newworlds::save {

void Serializer::raw(void* p, size_t n) {
    auto* b = static_cast<uint8_t*>(p);
    if (saving_) {
        const size_t at = bytes_.size();
        bytes_.insert(bytes_.end(), b, b + n);
        if constexpr (std::endian::native == std::endian::big)
            std::reverse(bytes_.begin() + std::ptrdiff_t(at), bytes_.end());
        return;
    }
    if (!ok() || bytes_.size() - pos_ < n) {
        fail("the state ends early");
        std::memset(b, 0, n);
        return;
    }
    std::memcpy(b, bytes_.data() + pos_, n);
    if constexpr (std::endian::native == std::endian::big)
        std::reverse(b, b + n);
    pos_ += n;
}

void Serializer::blob(void* p, size_t n) {
    auto* b = static_cast<uint8_t*>(p);
    if (saving_) {
        bytes_.insert(bytes_.end(), b, b + n);
        return;
    }
    if (!ok() || bytes_.size() - pos_ < n) {
        fail("the state ends early");
        std::memset(b, 0, n);
        return;
    }
    std::memcpy(b, bytes_.data() + pos_, n);
    pos_ += n;
}

uint32_t Serializer::count(size_t n, size_t minBytes) {
    uint32_t c = uint32_t(n);
    raw(&c, 4);
    if (loading() && ok() && uint64_t(c) * std::max<size_t>(minBytes, 1) > bytes_.size() - pos_) {
        fail("a list longer than the state");
        c = 0;
    }
    return ok() ? c : 0;
}

} // namespace reluva::newworlds::save
