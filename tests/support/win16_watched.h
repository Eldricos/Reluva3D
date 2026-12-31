// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A 16-bit Windows whose windows' messages are kept, and dialog templates
// made up, for tests of its USER.

#include "tests/support/win16_desktop.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace reluva::test {

/** A message that a window had. */
struct Seen {
    uint16_t window = 0;
    uint16_t message = 0;
    uint16_t word = 0;
    uint32_t data = 0;
};

struct Win16Watched : Win16Desktop {
    using Win16Desktop::Win16Desktop;

    std::vector<Seen> seen;
    // Whether destroying a watched window ends the loop, with 5.
    bool closing = false;
    // What the first message of the program's own does.
    std::function<void()> onUser;

    /** A class whose windows only keep their messages. */
    void addWatched(const char *name, uint16_t background = x86::win16::kColorWindow + 1, uint16_t style = 0) {
        addClass(
            name,
            [this](uint16_t w, uint16_t m, uint16_t p, uint32_t l) {
                seen.push_back({w, m, p, l});
                if (m == x86::win16::kUser && onUser)
                    onUser();
                if (m == x86::win16::kDestroy && closing)
                    userCall("PostQuitMessage", 5);
                return defaultFor(w, m, p, l);
            },
            background, style);
    }
    int count(uint16_t message, uint16_t window = 0) const {
        return int(std::ranges::count_if(
            seen, [&](const Seen &s) { return s.message == message && (!window || s.window == window); }));
    }
    /** The last of a message; its number is 0 if there was none. */
    Seen last(uint16_t message) const {
        for (auto i = seen.rbegin(); i != seen.rend(); ++i)
            if (i->message == message)
                return *i;
        return {};
    }
    int placeOf(uint16_t message) const {
        const auto found = std::ranges::find(seen, message, &Seen::message);
        return found == seen.end() ? -1 : int(found - seen.begin());
    }
    uint16_t brush(uint32_t color) { return uint16_t(call("GDI", "CreateSolidBrush", Long{color})); }
};

/** A dialog template, as resources have them. */
struct DialogTemplate {
    // Windows' own controls.
    static constexpr uint8_t kButton = 0x80;
    static constexpr uint8_t kEdit = 0x81;
    static constexpr uint8_t kStatic = 0x82;
    static constexpr uint8_t kList = 0x83;
    static constexpr uint32_t kTabStop = x86::win16::kMaximizeBox; // the same bit, for controls

    Bytes bytes;

    DialogTemplate(uint32_t style, int controls, const Rect &at, const std::string &title) {
        dword(style);
        bytes.push_back(uint8_t(controls));
        place(at);
        bytes.insert(bytes.end(), 2, 0); // no menu, no class of its own
        string(title);
    }
    void control(uint8_t type, uint16_t id, uint32_t style, const Rect &at, const std::string &text) {
        place(at);
        add16(bytes, id);
        dword(style | x86::win16::kVisible | x86::win16::kChild);
        bytes.push_back(type);
        string(text);
        bytes.push_back(0);
    }

private:
    void dword(uint32_t v) {
        add16(bytes, v);
        add16(bytes, v >> 16);
    }
    void place(const Rect &r) {
        for (const int v : {r.left, r.top, r.width(), r.height()})
            add16(bytes, uint32_t(v));
    }
    void string(const std::string &s) { bytes.insert(bytes.end(), s.c_str(), s.c_str() + s.size() + 1); }
};

} // namespace reluva::test
