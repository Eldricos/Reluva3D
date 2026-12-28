// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"
#include "emulation/x86/opengl/gl_constants.h"

#include <bit>
#include <cstdint>

namespace reluva::x86::gl {

/** Bytes a number of a type takes (GL_BYTE to GL_DOUBLE); 0 for no such type. */
inline uint32_t typeSize(uint32_t type) {
    switch (type) {
    case kByte:
    case kUnsignedByte:
        return 1;
    case kShort:
    case kUnsignedShort:
        return 2;
    case kInt:
    case kUnsignedInt:
    case kFloat:
        return 4;
    case kDouble:
        return 8;
    default:
        return 0;
    }
}

/** A number of a type in the program's memory. */
inline double readNumber(const Cpu &c, uint32_t type, uint32_t at) {
    switch (type) {
    case kByte:
        return int8_t(c.read8(at));
    case kUnsignedByte:
        return c.read8(at);
    case kShort:
        return int16_t(c.read16(at));
    case kUnsignedShort:
        return c.read16(at);
    case kInt:
        return int32_t(c.read32(at));
    case kUnsignedInt:
        return c.read32(at);
    case kFloat:
        return double(std::bit_cast<float>(c.read32(at)));
    case kDouble:
        return std::bit_cast<double>(uint64_t(c.read32(at)) | uint64_t(c.read32(at + 4)) << 32);
    default:
        return 0;
    }
}

/**
 * A whole number of a type as the fraction it stands for, in a colour or a
 * normal: 0 to 1 unsigned, and -1 to 1 signed, where 0 isn't quite 0 (the
 * specification's table 2.6). A floating point one is as it is.
 */
inline double fractionOf(uint32_t type, double value) {
    switch (type) {
    case kByte:
        return (2 * value + 1) / 255;
    case kUnsignedByte:
        return value / 255;
    case kShort:
        return (2 * value + 1) / 65535;
    case kUnsignedShort:
        return value / 65535;
    case kInt:
        return (2 * value + 1) / 4294967295.0;
    case kUnsignedInt:
        return value / 4294967295.0;
    default:
        return value;
    }
}
inline double readFraction(const Cpu &c, uint32_t type, uint32_t at) {
    return fractionOf(type, readNumber(c, type, at));
}

} // namespace reluva::x86::gl
