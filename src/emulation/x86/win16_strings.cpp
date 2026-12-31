// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// USER's functions for strings: made, compared, loaded and drawn.

#include "emulation/x86/win16_block.h"

#include "common/ne.h"
#include "common/text.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace reluva::x86 {

using namespace win16;

namespace {

constexpr uint32_t kReturnAddress = 4; // bytes of it on the stack under a call's arguments

// Windows' own letters, by Windows-1252.
uint8_t upperOf(uint8_t c) {
    constexpr uint8_t kFirstAccented = 0xe0;
    constexpr uint8_t kDivision = 0xf7;
    constexpr uint8_t kLastAccented = 0xfe;
    const bool letter = (c >= 'a' && c <= 'z') || (c >= kFirstAccented && c <= kLastAccented && c != kDivision);
    return uint8_t(letter ? c - ('a' - 'A') : c);
}

// Below 0, 0 or above, whatever the letters' case.
int compareNoCase(const std::string &a, const std::string &b) {
    for (size_t i = 0; i < std::max(a.size(), b.size()); ++i) {
        const int x = i < a.size() ? upperOf(uint8_t(a[i])) : -1;
        const int y = i < b.size() ? upperOf(uint8_t(b[i])) : -1;
        if (x != y)
            return x < y ? -1 : 1;
    }
    return 0;
}

// DrawText's flags (DT_).
constexpr uint16_t kCentered = 0x001;
constexpr uint16_t kRightAligned = 0x002;
constexpr uint16_t kMiddle = 0x004;
constexpr uint16_t kBottom = 0x008;
constexpr uint16_t kWrapped = 0x010;
constexpr uint16_t kOneLine = 0x020;
constexpr uint16_t kExpandsTabs = 0x040;
constexpr uint16_t kTabStops = 0x080;
constexpr uint16_t kNotClipped = 0x100;
constexpr uint16_t kExternalLeading = 0x200;
constexpr uint16_t kOnlyMeasures = 0x400;
constexpr uint16_t kNoPrefix = 0x800;

} // namespace

// wsprintf's conversions: %[-][#][0][width][.precision][l] and one of d i u x X c s.
std::string Win16User::format(FarPointer format, FarPointer arguments) const {
    constexpr size_t kMost = 1024;
    const std::string f = _cpu.string(format);
    std::string out;
    const auto word = [&] { return _cpu.read16(std::exchange(arguments, arguments + 2)); };
    const auto dword = [&] { return _cpu.read32(std::exchange(arguments, arguments + 4)); };
    for (size_t i = 0; i < f.size() && out.size() < kMost; ++i) {
        if (f[i] != '%') {
            out += f[i];
            continue;
        }
        bool left = false;
        bool prefix = false;
        bool isLong = false;
        char pad = ' ';
        for (++i; i < f.size() && (f[i] == '-' || f[i] == '#'); ++i)
            (f[i] == '-' ? left : prefix) = true;
        if (i < f.size() && f[i] == '0')
            pad = '0', ++i;
        const auto number = [&](size_t none) {
            size_t n = 0;
            const size_t start = i;
            for (; i < f.size() && f[i] >= '0' && f[i] <= '9'; ++i)
                n = std::min<size_t>(n * 10 + size_t(f[i] - '0'), kMost);
            return i == start ? none : n;
        };
        const size_t width = number(0);
        size_t precision = std::string::npos;
        if (i < f.size() && f[i] == '.')
            ++i, precision = number(0);
        if (i < f.size() && f[i] == 'l')
            isLong = true, ++i;
        if (i >= f.size())
            break;
        std::string s;
        const char kind = f[i];
        switch (kind) {
        case 'd':
        case 'i': {
            const int64_t v = isLong ? int64_t(int32_t(dword())) : int64_t(int16_t(word()));
            s = std::to_string(v);
            break;
        }
        case 'u':
            s = std::to_string(isLong ? dword() : uint32_t(word()));
            break;
        case 'x':
        case 'X': {
            const uint32_t v = isLong ? dword() : uint32_t(word());
            constexpr size_t kDigits = 8;
            s.resize(kDigits);
            s.resize(size_t(std::to_chars(s.data(), s.data() + kDigits, v, 16).ptr - s.data()));
            if (kind == 'X')
                s = text::toUpper(s);
            break;
        }
        case 'c':
            s = std::string(1, char(word()));
            break;
        case 's':
            s = _cpu.string(dword()).substr(0, precision);
            break;
        default:
            out += kind;
            continue;
        }
        const bool isNumber = kind != 'c' && kind != 's';
        if (isNumber && precision != std::string::npos) {
            const size_t sign = s.starts_with('-');
            if (s.size() - sign < precision)
                s.insert(sign, precision - (s.size() - sign), '0');
        }
        if (prefix && (kind == 'x' || kind == 'X'))
            s.insert(0, kind == 'x' ? "0x" : "0X");
        if (s.size() < width) {
            const size_t missing = width - s.size();
            if (left)
                s.append(missing, ' ');
            else
                s.insert(pad == '0' && s.starts_with('-') ? 1 : 0, missing, pad);
        }
        out += s;
    }
    return out.substr(0, kMost);
}

// They're in resources of sixteen, each after its length.
std::string Win16User::resourceString(uint16_t instance, uint16_t id) {
    constexpr uint16_t kInEach = 16;
    const std::vector<uint8_t> data = _process.resource(instance, kResourceString, uint16_t(id / kInEach + 1));
    size_t at = 0;
    for (int before = id % kInEach; before > 0 && at < data.size(); --before)
        at += 1u + data[at];
    if (at >= data.size())
        return {};
    const size_t length = std::min<size_t>(data[at], data.size() - at - 1);
    return {data.begin() + ptrdiff_t(at + 1), data.begin() + ptrdiff_t(at + 1 + length)};
}

// Broken at its line ends, and between words where they'd be wider than
// `width`, if that's above 0.
std::vector<std::string> Win16User::linesOf(const Win16Gdi::DeviceContext &dc, const std::string &text, int width) {
    std::vector<std::string> lines;
    for (std::string line : text::split(text, '\n')) {
        std::erase(line, '\r');
        if (width <= 0) {
            lines.push_back(std::move(line));
            continue;
        }
        std::string row;
        for (const std::string &next : text::split(line, ' ')) {
            const std::string longer = row.empty() ? next : row + ' ' + next;
            if (!row.empty() && _gdi.measure(dc, longer).x > width) {
                lines.push_back(std::exchange(row, next));
                continue;
            }
            row = longer;
        }
        lines.push_back(std::move(row));
    }
    return lines;
}

// Gives the height of all of it. With DT_CALCRECT it's only measured, and
// the rectangle becomes as big as it is.
int Win16User::drawText(Win16Gdi::DeviceContext &dc, const std::string &text, Rect &r, uint16_t flags) {
    if (flags & (kExpandsTabs | kTabStops | kExternalLeading)) {
        _cpu.abort("DrawText with tabs or leading isn't supported");
        return 0;
    }
    std::vector<std::string> lines = {text};
    if (!(flags & kOneLine))
        lines = linesOf(dc, text, flags & kWrapped ? r.width() : 0);
    const auto shown = [&](const std::string &line) { return flags & kNoPrefix ? line : withoutMnemonic(line); };
    const int each = _gdi.measure(dc, "X").y;
    const int height = each * int(lines.size());
    if (flags & kOnlyMeasures) {
        int width = 0;
        for (const std::string &line : lines)
            width = std::max(width, _gdi.measure(dc, shown(line)).x);
        r.right = r.left + width;
        r.bottom = r.top + height;
        return height;
    }
    int y = r.top;
    if (flags & kOneLine)
        y = flags & kMiddle ? (r.top + r.bottom - height) / 2 : flags & kBottom ? r.bottom - height : r.top;
    const std::optional<Area> clip = dc.state.clip;
    if (!(flags & kNotClipped))
        _gdi.clip(dc, r);
    for (const std::string &line : lines) {
        const Point size = _gdi.measure(dc, shown(line));
        const int spare = r.width() - size.x;
        const int x = r.left + (flags & kCentered ? spare / 2 : flags & kRightAligned ? spare : 0);
        if (dc.state.opaque)
            _gdi.fill(dc, Rect(x, y, x + size.x, y + size.y), dc.state.backColor);
        if (flags & kNoPrefix)
            _gdi.text(dc, x, y, line, dc.state.textColor);
        else
            drawLabel(dc, x, y, line, dc.state.textColor);
        y += each;
    }
    dc.state.clip = clip;
    return height;
}

void Win16User::provideStrings() {
    provide(176, "LoadString", {2, 2, 4, 2}, [this](const Arguments &a) -> uint32_t {
        return copyString(_cpu, a.dword(2), a.word(3), resourceString(a.word(0), a.word(1)));
    });
    provide(85, "DrawText", {2, 4, 2, 4, 2}, [this](const Arguments &a) -> uint32_t {
        Win16Gdi::DeviceContext *dc = _gdi.context(a.word(0));
        if (!dc)
            return 0;
        std::string text = a.string(1);
        if (signedWord(a.word(2)) >= 0) {
            const uint8_t *bytes = _cpu.at(a.dword(1), a.word(2));
            text = bytes ? std::string(bytes, bytes + a.word(2)) : std::string();
        }
        Rect r = readRect16(_cpu, a.dword(3));
        const int height = drawText(*dc, text, r, a.word(4));
        if (a.word(4) & kOnlyMeasures)
            writeRect16(_cpu, a.dword(3), r);
        return uint32_t(height);
    });
    // Letters of either case are together, the small ones first.
    provide(430, "lstrcmp", {4, 4}, [](const Arguments &a) -> uint32_t {
        const std::string first = a.string(0);
        const std::string second = a.string(1);
        const int order = compareNoCase(first, second);
        return uint16_t(order ? order : first == second ? 0 : first > second ? -1 : 1);
    });
    provide(471, "lstrcmpi", {4, 4},
            [](const Arguments &a) -> uint32_t { return uint16_t(compareNoCase(a.string(0), a.string(1))); });
    // A string where it is, or with no selector one character.
    provide(431, "AnsiUpper", {4}, [this](const Arguments &a) -> uint32_t {
        if (!(a.dword(0) >> 16))
            return upperOf(uint8_t(a.dword(0)));
        std::string s = a.string(0);
        std::ranges::transform(s, s.begin(), [](char c) { return char(upperOf(uint8_t(c))); });
        copyString(_cpu, a.dword(0), uint32_t(s.size() + 1), s);
        return a.dword(0);
    });
    provide(421, "wvsprintf", {4, 4, 4}, [this](const Arguments &a) -> uint32_t {
        const std::string s = format(a.dword(1), a.dword(2));
        if (uint8_t *to = _cpu.at(a.dword(0), uint32_t(s.size() + 1)))
            std::copy_n(s.c_str(), s.size() + 1, to);
        return uint32_t(s.size());
    });
    // wsprintf is a C function: its arguments are on the stack, for the
    // caller to take off, the format's address after the first.
    _process.loader().addFunction("USER", 420, "_wsprintf", [this](Cpu16 &cpu) {
        const FarPointer stack = farPointer(cpu.segment(Cpu16::SS), cpu.get16(Cpu16::SP));
        const std::string s = format(cpu.arg32(4), stack + kReturnAddress + 8);
        if (uint8_t *to = cpu.at(cpu.arg32(0), uint32_t(s.size() + 1)))
            std::copy_n(s.c_str(), s.size() + 1, to);
        cpu.set16(Cpu16::AX, uint16_t(s.size()));
        return uint16_t(0);
    });
    // The character before one, not before the string's start.
    provide(473, "AnsiPrev", {4, 4},
            [](const Arguments &a) -> uint32_t { return a.dword(1) > a.dword(0) ? a.dword(1) - 1 : a.dword(0); });
}

} // namespace reluva::x86
