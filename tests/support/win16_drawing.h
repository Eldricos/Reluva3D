// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A 16-bit Windows' screen to draw on, for tests of its GDI.

#include "tests/support/win16_desktop.h"

#include <cstdint>
#include <initializer_list>

namespace reluva::test {

struct Win16Drawing : Win16Desktop {
    using Win16Desktop::Win16Desktop;

    uint16_t dc = userCall("GetDC", int(call("USER", "GetDesktopWindow")));

    template<typename... A>
    uint32_t gdiCall(const char *name, const A &...arguments) {
        return call("GDI", name, arguments...);
    }
    x86::FarPointer rect(int left, int top, int right, int bottom) {
        const x86::FarPointer r = room(8);
        x86::writeRect16(cpu, r, Rect(left, top, right, bottom));
        return r;
    }
    x86::FarPointer words(std::initializer_list<int> values) {
        const x86::FarPointer at = room(uint16_t(values.size() * 2));
        uint32_t offset = 0;
        for (const int v : values) {
            cpu.write16(at + offset, uint16_t(v));
            offset += 2;
        }
        return at;
    }
    /** A DIB's header, with room for its colours. */
    x86::FarPointer header(int width, int height, int bits, int colors) {
        const x86::FarPointer h = room(uint16_t(40 + colors * 4));
        cpu.write32(h, 40);
        cpu.write32(h + 4, uint32_t(width));
        cpu.write32(h + 8, uint32_t(height));
        cpu.write16(h + 12, 1);
        cpu.write16(h + 14, uint16_t(bits));
        cpu.write32(h + 32, uint32_t(colors));
        return h;
    }
    /** How much of the screen has a colour. */
    int count(const Rect &r, uint32_t color) const {
        int n = 0;
        for (int y = r.top; y < r.bottom; ++y)
            for (int x = r.left; x < r.right; ++x)
                n += pixel(x, y) == color;
        return n;
    }
};

} // namespace reluva::test
