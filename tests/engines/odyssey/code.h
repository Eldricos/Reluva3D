// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Compiled scripts built in a test, an instruction at a time
// (docs/engines/odyssey/games/kotor/formats/ncs.md).

#include "common/bytes.h"
#include "engines/odyssey/formats/ncs.h"

#include <bit>
#include <cstdint>
#include <string_view>
#include <vector>

namespace reluva::odyssey::testing {

struct Code {
    std::vector<uint8_t> bytes;

    Code &op(NCSOp o, uint8_t type) {
        bytes.push_back(uint8_t(o));
        bytes.push_back(type);
        return *this;
    }
    Code &u16(uint16_t v) {
        bytes.push_back(uint8_t(v >> 8));
        bytes.push_back(uint8_t(v));
        return *this;
    }
    Code &u32(uint32_t v) {
        uint8_t b[4];
        writeBE32(b, v);
        bytes.insert(bytes.end(), b, b + 4);
        return *this;
    }
    Code &text(std::string_view s) {
        u16(uint16_t(s.size()));
        bytes.insert(bytes.end(), s.begin(), s.end());
        return *this;
    }
    // The script: the header, its size field the whole file's.
    std::vector<uint8_t> script() const {
        std::vector<uint8_t> out{'N', 'C', 'S', ' ', 'V', '1', '.', '0', 0x42, 0, 0, 0, 0};
        out.insert(out.end(), bytes.begin(), bytes.end());
        writeBE32(&out[9], uint32_t(out.size()));
        return out;
    }
};

inline Code &action(Code &c, uint16_t routine, uint8_t args) {
    c.op(NCSOp::kAction, 0).u16(routine).bytes.push_back(args);
    return c;
}

inline Code &constInt(Code &c, int32_t v) {
    return c.op(NCSOp::kConst, ncs_type::kInt).u32(uint32_t(v));
}

inline Code &constFloat(Code &c, float v) {
    return c.op(NCSOp::kConst, ncs_type::kFloat).u32(std::bit_cast<uint32_t>(v));
}

inline Code &constString(Code &c, std::string_view v) {
    return c.op(NCSOp::kConst, ncs_type::kString).text(v);
}

// Writes the top into the RSADD below it, and returns.
inline Code &giveBack(Code &c) {
    c.op(NCSOp::kCopyDownSP, 1).u32(uint32_t(-8)).u16(4);
    c.op(NCSOp::kMoveSP, 0).u32(uint32_t(-4));
    return c.op(NCSOp::kReturn, 0);
}

} // namespace reluva::odyssey::testing
