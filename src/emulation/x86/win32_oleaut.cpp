// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// OLEAUT32's strings (BSTRs), part of Win32Process::provideXpCalls, as
// Microsoft documents them: UTF-16 text, its length in bytes in the 32 bits
// before the first character, and a NUL after the last, which the length
// doesn't count.

#include "emulation/x86/win32.h"

#include <cstdint>

namespace reluva::x86 {

void Win32Process::addXpAutomationCalls() {
    const char *o = "OLEAUT32.dll";
    // SysAllocString(text): a copy of the NUL-terminated text, or 0 for
    // none or with no room.
    addMissing(o, "SysAllocString", 1, [this](Cpu &c) {
        const uint32_t text = c.arg(0);
        if (!text)
            return 0u;
        uint32_t bytes = 0;
        while (c.valid(text + bytes, 2) && c.read16(text + bytes))
            bytes += 2;
        const uint32_t block = _arena->alloc(4 + bytes + 2);
        if (!block)
            return 0u;
        c.write32(block, bytes);
        for (uint32_t i = 0; i < bytes; i += 2)
            c.write16(block + 4 + i, c.read16(text + i));
        c.write16(block + 4 + bytes, 0);
        return block + 4;
    });
    // SysFreeString(string): 0, or one that isn't a BSTR's, is let be.
    addMissing(o, "SysFreeString", 1, [this](Cpu &c) {
        const uint32_t string = c.arg(0);
        if (string >= 4 && _arena->size(string - 4))
            _arena->free(string - 4);
        return 0u;
    });
    // Programs linked with OLEAUT32's import library bind them by ordinal.
    addSame(o, "#2", "SysAllocString");
    addSame(o, "#6", "SysFreeString");
}

} // namespace reluva::x86
