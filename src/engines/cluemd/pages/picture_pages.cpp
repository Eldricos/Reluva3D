// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of pictures: the screens, the cards, the figures and
// the font.

#include "common/events.h"
#include "engines/cluemd/pages/pages.h"

#include <algorithm>
#include <string>

namespace reluva::cluemd {

namespace {

constexpr Color kMark = {255, 255, 85};

// A page of pictures that come for either display. C: the other display.
class PicturePage : public Page {
public:
    PicturePage(Surface &screen, const ViewerData &data) : _screen(screen), _data(data) {}

    void handleKey(uint32_t key) override {
        if (key == 'c' && _data.hasCga)
            _display = _display == Display::kEga ? Display::kCga : Display::kEga;
    }

protected:
    const Pictures &pictures() const { return _data.pictures(_display); }
    std::span<const Color> colours() const { return palette(_display); }
    std::string extension() const { return _display == Display::kEga ? ".EGA" : ".CGA"; }
    std::string keys(const std::string &own) const {
        return own + (_data.hasCga ? "   C: EGA or CGA" : "   (no CGA files)") + "   Tab: next page";
    }

    Surface &_screen;
    const ViewerData &_data;
    Display _display = Display::kEga;
};

/** Left/Right: previous/next screen   C: EGA or CGA */
class ScreensPage : public PicturePage {
public:
    using PicturePage::PicturePage;
    const char *name() const override { return "Screens"; }

    void draw() override {
        beginPage(_screen, screenName(Screen(_current)) + extension(), keys("Left/Right: screen"));
        drawPicture(_screen, pictures().screens[size_t(_current)], colours(), 0, (kPictureH - kScreenH * 2) / 2, 2);
    }

    void handleKey(uint32_t key) override {
        if (key == key::kLeft || key == key::kRight)
            _current = (_current + (key == key::kRight ? 1 : kScreens - 1)) % kScreens;
        PicturePage::handleKey(key);
    }

private:
    int _current = 0;
};

/** Left/Right/Up/Down: another card   C: EGA or CGA */
class CardsPage : public PicturePage {
public:
    using PicturePage::PicturePage;
    const char *name() const override { return "Cards"; }

    void draw() override {
        beginPage(_screen,
                  "CARDS" + extension() + "  " + std::to_string(_current) + ": " + cardName(_data.text, _current),
                  keys("Arrows: card"));
        drawSheet(_screen, pictures().cards, colours(), kColumns, 0, 0, 2);
        drawFrame(_screen, _current % kColumns * kCardW * 2, _current / kColumns * kCardH * 2, kCardW * 2, kCardH * 2,
                  kMark, 2);
    }

    void handleKey(uint32_t key) override {
        int next = _current;
        if (key == key::kLeft || key == key::kRight)
            next += key == key::kRight ? 1 : -1;
        else if (key == key::kUp || key == key::kDown)
            next += key == key::kDown ? kColumns : -kColumns;
        if (next >= 0 && next < kCards)
            _current = next;
        PicturePage::handleKey(key);
    }

    void handleClick(int x, int y) override {
        if (y >= 0 && y < kPictureH)
            _current = std::min(y / (kCardH * 2) * kColumns + x / (kCardW * 2), kCards - 1);
    }

private:
    static constexpr int kColumns = 8;
    int _current = 0;
};

/** Up/Down: previous/next suspect, the victim last   C: EGA or CGA */
class FiguresPage : public PicturePage {
public:
    using PicturePage::PicturePage;
    const char *name() const override { return "Figures"; }

    void draw() override {
        const int first = _who * kFiguresPerSuspect;
        const int last = std::min(first + kFiguresPerSuspect, kFigures);
        beginPage(_screen,
                  "SPRITES" + extension() + "  " + std::to_string(first) + " to " + std::to_string(last - 1) + ": " +
                      (_who < kSuspects ? _data.text.suspects[size_t(_who)] : "the victim"),
                  keys("Up/Down: suspect"));
        // Walking on the first two rows, then with each weapon.
        for (int i = first; i < last; ++i) {
            const int n = i - first;
            const int column = n < kArmed ? n % 5 : (n - kArmed) % 4;
            const int row = n < kArmed ? n / 5 : 2 + (n - kArmed) / 4;
            drawPicture(_screen, pictures().figures[size_t(i)], colours(), column * 120 + 12, row * 110 + 8, 3);
        }
    }

    void handleKey(uint32_t key) override {
        if (key == key::kUp || key == key::kDown)
            _who = std::clamp(_who + (key == key::kDown ? 1 : -1), 0, kSuspects);
        PicturePage::handleKey(key);
    }

private:
    int _who = 0; // kSuspects: the victim
};

/** The letters by ASCII code, and the game's own text in them. */
class FontPage : public Page {
public:
    FontPage(Surface &screen, const ViewerData &data) : _screen(screen), _data(data) {}
    const char *name() const override { return "Font"; }

    void draw() override {
        beginPage(_screen, "CHARSET  " + std::to_string(_data.font.size()) + " letters, by ASCII code",
                  "Tab: next page");
        drawSheet(_screen, _data.font, kInk, 32, 64, 16, 2);
        int y = 100;
        for (const std::string &line : _data.text.about) {
            for (size_t i = 0; i < line.size(); ++i)
                if (const uint8_t c = uint8_t(line[i]); c < _data.font.size())
                    drawPicture(_screen, _data.font[c], kInk, 32 + int(i) * kLetterSize * 2, y, 2);
            y += kLetterSize * 2 + 2;
        }
    }
    void handleKey(uint32_t /*key*/) override {}

private:
    static constexpr Color kInk[] = {{40, 40, 48}, {230, 230, 230}};
    Surface &_screen;
    const ViewerData &_data;
};

} // namespace

std::unique_ptr<Page> makeScreensPage(Surface &screen, const ViewerData &data) {
    return std::make_unique<ScreensPage>(screen, data);
}

std::unique_ptr<Page> makeCardsPage(Surface &screen, const ViewerData &data) {
    return std::make_unique<CardsPage>(screen, data);
}

std::unique_ptr<Page> makeFiguresPage(Surface &screen, const ViewerData &data) {
    return std::make_unique<FiguresPage>(screen, data);
}

std::unique_ptr<Page> makeFontPage(Surface &screen, const ViewerData &data) {
    return std::make_unique<FontPage>(screen, data);
}

} // namespace reluva::cluemd
