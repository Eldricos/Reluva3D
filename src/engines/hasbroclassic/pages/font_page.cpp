// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Fonts page: the menus' fonts, every character each has and a line of text.
//   Left/Right: previous/next font

#include "engines/hasbroclassic/pages/pages.h"

#include "common/events.h"
#include "graphics/font.h"

namespace reluva::hasbroclassic {

namespace {

constexpr int kColumns = 16;
constexpr int kCellW = 48;
constexpr int kCellH = 34;
constexpr int kTop = 60;

class FontPage : public Page {
public:
    FontPage(Surface &screen, GameFiles &files) : _screen(screen), _files(files) {}

    const char *name() const override { return "Fonts"; }
    size_t count() const override { return _files.fonts().size(); }
    void activate(uint64_t) override { draw(); }

    void handleKey(uint32_t key, uint64_t) override {
        if (moveBy(key, key::kLeft, key::kRight, 1, int(count()), _font))
            draw();
    }

    std::string title() const override { return "Classic Card Games fonts: " + _files.menus().fonts[size_t(_font)]; }

private:
    void draw() {
        fillRect(_screen, 0, 0, kPageW, kPictureH, {40, 60, 50});
        const Font &font = _files.fonts()[size_t(_font)];
        font.draw(_screen, 16, 16, "The quick brown fox jumps over the lazy dog. 0123456789");
        int letters = 0;
        for (int c = 0; c < 256; ++c) {
            const std::string one(1, char(c));
            if (font.measure(one) == 0)
                continue;
            const int x = 16 + letters % kColumns * kCellW;
            const int y = kTop + letters / kColumns * kCellH;
            font::drawText(_screen, x, y, std::to_string(c), {130, 160, 140});
            font.draw(_screen, x + 20, y, one);
            ++letters;
        }
        drawInfo(_screen,
                 "font " + std::to_string(_font + 1) + "/" + std::to_string(count()) + "   " +
                     _files.menus().fonts[size_t(_font)],
                 std::to_string(letters) + " characters, " + std::to_string(font.height()) + " pixels tall");
    }

    Surface &_screen;
    GameFiles &_files;
    int _font = 0;
};

} // namespace

std::unique_ptr<Page> makeFontPage(Surface &screen, GameFiles &files) {
    return std::make_unique<FontPage>(screen, files);
}

} // namespace reluva::hasbroclassic
