// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/canvas.h"

#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/graphics.h"

#include <algorithm>
#include <span>
#include <utility>

namespace reluva::keen::galaxy {

namespace {

constexpr int kGlyph = 8;
constexpr int kScreenColumns = 40;
constexpr int kScreenRows = 25;
constexpr uint8_t kWhite = 15;

// A place to the byte before it.
int toByte(int x) {
    return x & ~7;
}

// Each line of some text.
template<typename Take>
void eachLine(std::string_view text, Take take) {
    while (!text.empty()) {
        const size_t end = std::min(text.find('\n'), text.size());
        take(text.substr(0, end), end < text.size());
        text.remove_prefix(std::min(end + 1, text.size()));
    }
}

// What a key types on a US keyboard, with Shift or without; 0 for nothing.
char typed(uint8_t code, bool shift) {
    const char c = keyCharacter(code);
    if (c < ' ')
        return '\0';
    if (!shift)
        return c;
    constexpr std::string_view kPlain = "1234567890-=[];'`\\,./";
    constexpr std::string_view kShifted = "!@#$%^&*()_+{}:\"~|<>?";
    const size_t at = kPlain.find(c);
    return at == std::string_view::npos ? upperCase(c) : kShifted[at];
}

} // namespace

const Font &Canvas::font() const {
    return _graphics.fonts[size_t(_letters)];
}

// Words.

void Canvas::setArea(const Area &area) {
    _area = area;
    _x = area.left;
    _y = area.top;
}

void Canvas::open(int columns, int rows) {
    const int left = (kScreenColumns - columns) / 2 * kGlyph;
    const int top = (kScreenRows - rows) / 2 * kGlyph;
    setArea({left, top, columns * kGlyph, rows * kGlyph});
    fill(_area, kWhite);
    enum { kTopLeft, kTop, kTopRight, kLeft, kUnused, kRight, kBottomLeft, kBottom, kBottomRight };
    const int right = left + _area.width;
    const int bottom = top + _area.height;
    corner(kTopLeft, left - kGlyph, top - kGlyph);
    corner(kBottomLeft, left - kGlyph, bottom);
    for (int x = left; x < right; x += kGlyph) {
        corner(kTop, x, top - kGlyph);
        corner(kBottom, x, bottom);
    }
    corner(kTopRight, right, top - kGlyph);
    corner(kBottomRight, right, bottom);
    for (int y = top; y < bottom; y += kGlyph) {
        corner(kLeft, left - kGlyph, y);
        corner(kRight, right, y);
    }
}

void Canvas::print(std::string_view text) {
    eachLine(text, [this](std::string_view line, bool ends) {
        _x = write(_x, _y, line);
        if (ends) {
            _x = _area.left;
            _y += font().height;
        }
    });
}

void Canvas::printCentred(std::string_view text) {
    eachLine(text, [this](std::string_view line, bool) {
        write(_area.left + (_area.width - measure(line).width) / 2, _y, line);
        _y += font().height;
    });
}

void Canvas::printInMiddle(std::string_view text) {
    const Size size = measure(text);
    write(_area.left + (_area.width - size.width) / 2, _area.top + (_area.height - size.height) / 2, text);
}

int Canvas::write(int x, int y, std::string_view text) {
    // The program counts the pixels before the text in its first byte twice (0x1eb23).
    const int next = x + (x & 7) + measure(text).width;
    x += _page->panX() & kGlyph;
    y += _page->panY();
    const Font &letters = font();
    for (const char c : text) {
        const Font::Glyph &glyph = letters.glyphs[uint8_t(c)];
        for (size_t i = 0; i < glyph.pixels.size(); ++i)
            if (glyph.pixels[i])
                _page->flip(x + int(i) % glyph.width, y + int(i) / glyph.width, _color);
        x += glyph.width;
    }
    return next;
}

Canvas::Size Canvas::measure(std::string_view text) const {
    Size size;
    eachLine(text, [&](std::string_view line, bool) {
        const auto *bytes = reinterpret_cast<const uint8_t *>(line.data());
        size.width = std::max(size.width, font().measure({bytes, line.size()}));
        size.height += font().height;
    });
    return size;
}

std::optional<std::string> Canvas::type(int x, int y, const std::string &text, const Limits &limits) {
    // How long the cursor is there, and then isn't, in ticks.
    constexpr uint32_t kBlink = 35;
    // The font's own cursor, a pixel left of where it's put.
    constexpr std::string_view kCursor = "\x80";
    std::string line = text;
    std::string shown = line;
    size_t at = line.size();
    bool cursor = false;
    uint32_t turned = _console.clock() - 2 * kBlink;
    write(x, y, shown);
    const auto flipCursor = [&](size_t place) {
        write(x + measure(std::string_view(line).substr(0, place)).width - 1, y, kCursor);
    };
    _console.keyboard().setTyping(true);
    _console.forgetKeys();
    std::optional<std::string> result;
    for (bool done = false; !done;) {
        const uint8_t key = _console.key();
        const bool shift = _console.keyboard().held(scan::kLeftShift) || _console.keyboard().held(scan::kRightShift);
        if (key) {
            _console.keyboard().forgetLast();
            if (std::exchange(cursor, false))
                flipCursor(at);
            turned = _console.clock() - 2 * kBlink;
        }
        switch (key) {
        case scan::kLeft:
            at -= at > 0;
            break;
        case scan::kRight:
            at += at < line.size();
            break;
        case scan::kHome:
            at = 0;
            break;
        case scan::kEnd:
            at = line.size();
            break;
        case scan::kEnter:
            result = line;
            done = true;
            break;
        case scan::kEscape:
            done = limits.canCancel;
            break;
        case scan::kBackspace:
            if (at > 0)
                line.erase(--at, 1);
            break;
        case scan::kDelete:
            if (at < line.size())
                line.erase(at, 1);
            break;
        default:
            if (const char c = typed(key, shift);
                c && line.size() < limits.characters && (limits.width == 0 || measure(line).width < limits.width))
                line.insert(at++, 1, c);
            break;
        }
        if (line != shown) {
            write(x, y, shown);
            write(x, y, line);
            shown = line;
        }
        if (!done && _console.clock() - turned > kBlink) {
            turned = _console.clock();
            cursor = !cursor;
            flipCursor(at);
        }
        show();
        _console.frames(1);
    }
    _console.keyboard().setTyping(false);
    _console.forgetKeys();
    return result;
}

std::optional<int> Canvas::askNumber(int columns, std::string_view question, int most) {
    open(columns, 3);
    _y += 6;
    print(question);
    const auto answer = type(_x, _y, "", {.characters = 2});
    if (!answer || answer->empty() || !std::ranges::all_of(*answer, [](char c) { return c >= '0' && c <= '9'; }))
        return std::nullopt;
    const int number = std::stoi(*answer);
    return number > most ? std::nullopt : std::optional(number);
}

// Pictures.

void Canvas::picture(size_t chunk, int x, int y) {
    const size_t number = chunk - Graphics::kFirstPicture;
    if (number < _graphics.pictures.size())
        _page->draw(_graphics.pictures[number], toByte(x) + (_page->panX() & kGlyph), y + _page->panY());
}

void Canvas::glyph(int number, int x, int y) {
    if (size_t(number) < _graphics.glyphs.size())
        _page->draw(_graphics.glyphs[size_t(number)], toByte(x) + (_page->panX() & kGlyph), y + _page->panY());
}

void Canvas::corner(int number, int x, int y) {
    if (size_t(number) < _graphics.maskedGlyphs.size())
        _page->draw(_graphics.maskedGlyphs[size_t(number)], x + (_page->panX() & kGlyph), y + _page->panY());
}

void Canvas::sprite(size_t chunk, int x, int y) {
    const Sprite &sprite = _graphics.sprites[chunk - Graphics::kFirstPicture - _graphics.pictures.size()];
    const int step = kGlyph / sprite.shifts;
    const int left = x + (_page->panX() & kGlyph) + (sprite.originX >> 4);
    _page->draw(sprite.picture, left - (left % kGlyph) % step, y + _page->panY() + (sprite.originY >> 4));
}

void Canvas::fill(const Area &area, uint8_t color) {
    _page->fill(area.left + (_page->panX() & kGlyph), area.top + _page->panY(), area.width, area.height, color);
}

void Canvas::across(int left, int right, int y, uint8_t color) {
    fill({left, y, right - left + 1, 1}, color);
}

void Canvas::down(int top, int bottom, int x, uint8_t color) {
    fill({x, top, 1, bottom - top + 1}, color);
}

void Canvas::show() {
    _console.show(*_page);
}

void Canvas::showAndWait(int frames) {
    show();
    _console.frames(frames);
    _console.forgetKeys();
    _console.waitForKey();
}

} // namespace reluva::keen::galaxy
