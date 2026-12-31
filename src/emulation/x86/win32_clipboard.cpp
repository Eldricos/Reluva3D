// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// USER32's clipboard, as Microsoft documents it: blocks of GlobalAlloc's by
// their format, which belong to the clipboard once put there, and text put
// there in one character set read in the other. It's the process's own: the
// host's clipboard isn't read or changed.

#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include "common/text.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>

namespace reluva::x86 {

namespace {

constexpr uint32_t kText = 1;         // CF_TEXT
constexpr uint32_t kUnicodeText = 13; // CF_UNICODETEXT
constexpr uint32_t kErrorAccessDenied = 5;
constexpr uint32_t kErrorClipboardNotOpen = 1418;

struct Clipboard {
    std::optional<uint32_t> opener; // the window it's open for, 0 for none
    std::map<uint32_t, uint32_t> blocks;
};

uint32_t otherText(uint32_t format) {
    return format == kText ? kUnicodeText : format == kUnicodeText ? kText : 0;
}

} // namespace

void Win32Process::addXpClipboardCalls() {
    const char *u = "USER32.dll";
    auto clipboard = std::make_shared<Clipboard>();
    const auto open = [this, clipboard] {
        if (!clipboard->opener)
            _lastError = kErrorClipboardNotOpen;
        return clipboard->opener.has_value();
    };

    // The window that has it open may open it again.
    addMissing(u, "OpenClipboard", 1, [this, clipboard](Cpu &c) {
        if (clipboard->opener && *clipboard->opener != c.arg(0)) {
            _lastError = kErrorAccessDenied;
            return 0u;
        }
        clipboard->opener = c.arg(0);
        return 1u;
    });
    addMissing(u, "CloseClipboard", 0, [clipboard, open](Cpu &) {
        if (!open())
            return 0u;
        clipboard->opener.reset();
        return 1u;
    });
    addMissing(u, "EmptyClipboard", 0, [this, clipboard, open](Cpu &) {
        if (!open())
            return 0u;
        for (const auto &[format, block] : clipboard->blocks)
            _arena->free(block);
        clipboard->blocks.clear();
        return 1u;
    });
    // SetClipboardData(format, block). No block would have the program make
    // it when it's asked for (WM_RENDERFORMAT), which isn't done.
    addMissing(u, "SetClipboardData", 2, [this, clipboard, open](Cpu &c) {
        const uint32_t block = c.arg(1);
        if (!open() || !block)
            return 0u;
        const auto put = [&](uint32_t format, uint32_t with) {
            const auto old = clipboard->blocks.find(format);
            if (old == clipboard->blocks.end())
                return;
            if (old->second != with)
                _arena->free(old->second);
            clipboard->blocks.erase(old);
        };
        put(c.arg(0), block);
        put(otherText(c.arg(0)), block); // made from the text before
        clipboard->blocks[c.arg(0)] = block;
        return block;
    });
    addMissing(u, "IsClipboardFormatAvailable", 1, [clipboard](Cpu &c) {
        return clipboard->blocks.contains(c.arg(0)) || clipboard->blocks.contains(otherText(c.arg(0))) ? 1u : 0u;
    });
    addMissing(u, "GetClipboardData", 1, [this, clipboard, open](Cpu &c) {
        if (!open())
            return 0u;
        const uint32_t format = c.arg(0);
        if (const auto it = clipboard->blocks.find(format); it != clipboard->blocks.end())
            return it->second;
        const auto other = clipboard->blocks.find(otherText(format));
        if (other == clipboard->blocks.end())
            return 0u;
        // The text ends at its NUL, or where its block does.
        const bool wide = format == kUnicodeText;
        const uint32_t room = _arena->size(other->second) / (wide ? 1 : 2);
        const std::string text = wide ? c.string(other->second, room) : wideString(c, other->second, room);
        const auto length = uint32_t(text.size() + 1);
        const uint32_t block = _arena->alloc(wide ? 2 * length : length);
        if (!block)
            return 0u;
        if (wide)
            writeWide(c, block, text, length);
        else
            c.writeString(block, text, length);
        clipboard->blocks[format] = block;
        return block;
    });
}

} // namespace reluva::x86
