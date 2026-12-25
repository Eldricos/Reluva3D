// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/text.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace reluva::keen::galaxy {

namespace {

constexpr int kScreenWidth = 320;
constexpr int kScreenHeight = 200;
constexpr int kLines = 18;
constexpr int kLineHeight = 10;
constexpr int kTop = 10;
constexpr int kLeft = 10;
constexpr int kRight = 310;
constexpr int kMargin = 8; // between a picture and the words beside it
constexpr int kSpace = 7;  // a space's width, whatever the font says
constexpr size_t kLongestWord = 80;
constexpr uint8_t kFirstColor = 10 ^ kPageColor;
constexpr uint8_t kCommand = '^';

uint8_t upper(uint8_t c) {
    return c >= 'a' && c <= 'z' ? uint8_t(c - 'a' + 'A') : c;
}

// Goes through a text once, a page at a time (0x95e2 and what it calls).
class Setter {
public:
    Setter(std::span<const uint8_t> text, const Graphics &graphics) : _text(text), _graphics(graphics) {}

    Error setPage(TextPage &page) {
        _page = &page;
        _left.fill(kLeft);
        _right.fill(kRight);
        _line = 0;
        _x = kLeft;
        _y = kTop;
        _color = kFirstColor;
        _done = false;
        _error = Error::success();
        while (peek() <= ' ' && !over())
            ++_at;
        if (peek() != kCommand || upper(peek(1)) != 'P')
            return Error::fail("a page doesn't start with ^P");
        skipLine();
        while (!_done && !_error) {
            if (over())
                return Error::fail("it has no end");
            if (peek() == kCommand)
                command();
            else if (peek() <= ' ')
                space();
            else
                word();
        }
        return _error;
    }

    bool atEnd() const { return peek() == kCommand && upper(peek(1)) == 'E'; }

private:
    bool over() const { return _at >= _text.size(); }
    uint8_t peek(size_t ahead = 0) const { return _at + ahead < _text.size() ? _text[_at + ahead] : 0; }

    void skipLine() {
        while (!over() && _text[_at++] != '\n') {}
    }

    int number() {
        const auto digit = [&] { return peek() >= '0' && peek() <= '9'; };
        while (!over() && !digit())
            ++_at;
        int value = 0;
        for (; digit(); ++_at)
            value = std::min(value * 10 + (peek() - '0'), 0x7fff);
        return value;
    }

    void newLine() {
        if (++_line < kLines) {
            _x = _left[size_t(_line)];
            _y += kLineHeight;
            return;
        }
        // What the page has no room for isn't shown.
        _done = true;
        while (!over() && !(peek() == kCommand && (upper(peek(1)) == 'E' || upper(peek(1)) == 'P')))
            ++_at;
    }

    void space() {
        if (_text[_at++] == '\n')
            newLine();
    }

    void word() {
        std::string text;
        for (; peek() > ' '; ++_at)
            text += char(peek());
        if (text.size() >= kLongestWord) {
            _error = Error::fail("it has too long a word");
            return;
        }
        const auto *bytes = reinterpret_cast<const uint8_t *>(text.data());
        const int width = _graphics.fonts.front().measure({bytes, text.size()});
        while (!_done && _x + width > _right[size_t(_line)])
            newLine();
        if (_done)
            return;
        _page->words.push_back({_x, _y, _color, std::move(text)});
        _page->order.push_back(TextPage::Part::kWord);
        for (_x += width; peek() == ' '; ++_at)
            _x += kSpace;
    }

    void command() {
        ++_at;
        const uint8_t letter = upper(peek());
        switch (letter) {
        case 'P':
        case 'E':
            _done = true;
            --_at;
            return;
        case 'C': {
            ++_at;
            const uint8_t digit = upper(peek());
            if (digit >= '0' && digit <= '9')
                _color = uint8_t(digit - '0');
            else if (digit >= 'A' && digit <= 'F')
                _color = uint8_t(digit - 'A' + 10);
            ++_at;
            return;
        }
        case 'L': {
            const int y = number();
            _line = std::clamp((y - kTop) / kLineHeight, 0, kLines - 1);
            _y = kTop + _line * kLineHeight;
            _x = number();
            skipLine();
            return;
        }
        case 'B': {
            TextPage::Bar bar;
            bar.y = number();
            bar.x = number();
            bar.width = number();
            bar.height = number();
            _page->bars.push_back(bar);
            _page->order.push_back(TextPage::Part::kBar);
            skipLine();
            return;
        }
        case 'G':
        case 'T':
            picture(letter == 'T');
            return;
        default:
            // The letter is left to be a word, or part of one.
            return;
        }
    }

    void picture(bool timed) {
        TextPage::Image image;
        image.y = number();
        const int x = number();
        const int chunk = number();
        image.x = x & ~7;
        if (timed)
            image.ticks = number();
        skipLine();
        image.picture = size_t(chunk) - Graphics::kFirstPicture;
        if (chunk < int(Graphics::kFirstPicture) || image.picture >= _graphics.pictures.size()) {
            _error = Error::fail("it shows a picture that isn't there");
            return;
        }
        _page->images.push_back(image);
        _page->order.push_back(TextPage::Part::kImage);
        if (timed)
            return;
        // The lines beside it are cut short, on the side it's nearer to.
        const Picture &picture = _graphics.pictures[image.picture];
        const bool onRight = x + picture.width / 2 > kScreenWidth / 2;
        const int first = std::max((image.y - kTop) / kLineHeight, 0);
        const int last = std::min((image.y + picture.height - kTop) / kLineHeight, kLines - 1);
        for (int line = first; line <= last; ++line) {
            if (onRight)
                _right[size_t(line)] = x - kMargin;
            else
                _left[size_t(line)] = x + picture.width + kMargin;
        }
        _x = std::max(_x, _left[size_t(_line)]);
    }

    std::span<const uint8_t> _text;
    const Graphics &_graphics;
    size_t _at = 0;
    TextPage *_page = nullptr;
    std::array<int, kLines> _left{};
    std::array<int, kLines> _right{};
    int _line = 0;
    int _x = 0;
    int _y = 0;
    uint8_t _color = 0;
    bool _done = false;
    Error _error;
};

void draw(const Picture &from, int x, int y, Picture &to) {
    for (int row = std::max(0, -y); row < from.height && y + row < to.height; ++row)
        for (int column = std::max(0, -x); column < from.width && x + column < to.width; ++column) {
            uint8_t &pixel = to.pixels[size_t(y + row) * size_t(to.width) + size_t(x + column)];
            const uint8_t over = from.at(column, row);
            pixel = over & kClear ? pixel | (over & ~kClear) : over;
        }
}

void draw(const Font &font, const TextPage::Word &word, Picture &to) {
    int x = word.x;
    for (const char c : word.text) {
        const Font::Glyph &glyph = font.glyphs[uint8_t(c)];
        for (int row = 0; row < font.height && word.y + row < to.height; ++row)
            for (int column = 0; column < glyph.width && x + column < to.width; ++column)
                if (glyph.pixels[size_t(row) * size_t(glyph.width) + size_t(column)])
                    to.pixels[size_t(word.y + row) * size_t(to.width) + size_t(x + column)] = word.color;
        x += glyph.width;
    }
}

} // namespace

Error layOutText(std::span<const uint8_t> text, const Graphics &graphics, std::vector<TextPage> &out) {
    out.clear();
    if (graphics.fonts.empty())
        return Error::fail("there's no font");
    Setter setter(text, graphics);
    do {
        if (Error err = setter.setPage(out.emplace_back()))
            return err;
    } while (!setter.atEnd());
    return Error::success();
}

Picture drawPage(const TextPage &page, const Graphics &graphics, size_t frame, bool numbered, size_t parts) {
    Picture screen{kScreenWidth, kScreenHeight, std::vector<uint8_t>(size_t(kScreenWidth) * kScreenHeight, kPageColor)};
    constexpr std::array<std::pair<int, int>, 5> kFrame = {{{0, 0}, {0, 8}, {312, 8}, {8, 176}, {8, 192}}};
    constexpr size_t kWithNumber = 3;
    constexpr size_t kWithout = 4;
    for (size_t i = 0; i < kFrame.size(); ++i) {
        const size_t picture = frame - Graphics::kFirstPicture + i;
        if (picture < graphics.pictures.size() && i != (numbered ? kWithout : kWithNumber))
            draw(graphics.pictures[picture], kFrame[i].first, kFrame[i].second, screen);
    }
    auto word = page.words.begin();
    auto image = page.images.begin();
    auto bar = page.bars.begin();
    for (const TextPage::Part part : std::span(page.order).first(std::min(parts, page.order.size()))) {
        switch (part) {
        case TextPage::Part::kWord:
            draw(graphics.fonts.front(), *word++, screen);
            break;
        case TextPage::Part::kImage:
            draw(graphics.pictures[image->picture], image->x, image->y, screen);
            ++image;
            break;
        case TextPage::Part::kBar:
            draw({bar->width, bar->height, std::vector<uint8_t>(size_t(bar->width) * size_t(bar->height), kPageColor)},
                 bar->x, bar->y, screen);
            ++bar;
            break;
        }
    }
    return screen;
}

} // namespace reluva::keen::galaxy
