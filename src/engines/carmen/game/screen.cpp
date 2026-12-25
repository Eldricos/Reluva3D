// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/game/screen.h"

#include <algorithm>
#include <utility>

namespace reluva::carmen {

namespace {

constexpr int kBanks = 16;
// The banks below this are for the sets that say which they take (0857:a995).
constexpr int kFirstFreeBank = 9;

// The game's timer: the PC's clock of 1,193,181 Hz counted down from 16,571 (0857:8fab), nearly 72 a second.
constexpr uint64_t kClock = 1193181;
constexpr uint64_t kMillisPerTick = 16571 * 1000; // over kClock

constexpr int kRevealPasses = 5;
constexpr int kRevealTicks = 4;

constexpr uint8_t kPointerAround = 0;
constexpr uint8_t kPointerInside = 14;

bool same(const std::array<Color, 256> &a, const std::array<Color, 256> &b) {
    return std::ranges::equal(a, b, [](Color x, Color y) { return x.r == y.r && x.g == y.g && x.b == y.b; });
}

} // namespace

PictureBank::PictureBank(Screen &screen, int bank, std::vector<Picture> pictures)
    : _screen(&screen), _bank(bank), _pictures(std::move(pictures)) {
    _screen->_banks |= uint16_t(1 << _bank);
    for (Picture &picture : _pictures)
        if (picture.bits > 1)
            for (uint8_t &pixel : picture.pixels)
                pixel = pixel ? color(pixel) : 0; // black, and what's seen through, stays the first of all
}

PictureBank::PictureBank(PictureBank &&other) noexcept
    : _screen(std::exchange(other._screen, nullptr)), _bank(other._bank), _pictures(std::move(other._pictures)) {
}

PictureBank::~PictureBank() {
    if (_screen)
        _screen->_banks &= uint16_t(~(1 << _bank));
}

Screen::Screen(System &sys, const GameData &data, const std::map<std::string, std::string> &settings)
    : _sys(sys), _data(data), _controls(settings) {
    restoreColors();
}

Error Screen::open() {
    if (Error err = _sys.initGraphics(kScreenWidth, kScreenHeight, PixelFormat::kCLUT8))
        return err;
    _sys.setMouseCursorVisible(false); // the game's own is part of the picture
    present();
    return Error::success();
}

void Screen::restoreColors() {
    std::ranges::copy(_data.program().colors(), _colors.begin());
}

void Screen::fadeOut(const std::vector<int> &colors) {
    // A step of VGA's 63 at a time (0857:2657); its colours are the high six bits here.
    for (bool black = false; !black;) {
        black = true;
        for (const int i : colors) {
            const Color c = color(i);
            const auto darker = [&](uint8_t level) {
                const int to = std::max((level >> 2) - 1, 0);
                black = black && !to;
                return to;
            };
            const int red = darker(c.r);
            const int green = darker(c.g);
            const int blue = darker(c.b);
            setColor(i, vgaColor(red, green, blue));
        }
        wait(0);
    }
}

void PictureBank::mirror(int first, int count) {
    for (int i = first; i < first + count; ++i) {
        Picture &picture = _pictures.at(size_t(i));
        for (int y = 0; y < picture.height; ++y) {
            const auto row = picture.pixels.begin() + ptrdiff_t(y) * picture.width;
            std::reverse(row, row + picture.width);
        }
    }
}

PictureBank Screen::load(DataFile file, uint16_t set, int bank) {
    std::vector<Picture> pictures;
    std::optional<Colors> colors;
    if (Error err = _data.loadSet(file, set, pictures, colors))
        throw Ending{err};
    return bankOf(std::move(pictures), colors, bank);
}

PictureBank Screen::loadOne(DataFile file, uint16_t picture, int bank) {
    std::vector<Picture> pictures(1);
    if (Error err = _data.loadPicture(file, picture, pictures[0]))
        throw Ending{err};
    return bankOf(std::move(pictures), _data.colorsOf({file, picture, ResourceKind::kPicture, 0}), bank);
}

PictureBank Screen::bankOf(std::vector<Picture> pictures, const std::optional<Colors> &colors, int bank) {
    if (!colors)
        return {*this, 0, std::move(pictures)};
    if (!bank) {
        bank = kFirstFreeBank;
        while (bank < kBanks && _banks >> bank & 1)
            ++bank;
        if (bank == kBanks)
            throw Ending{Error::fail("Too many of the game's pictures are in use at once")};
    }
    std::ranges::copy(*colors, _colors.begin() + ptrdiff_t(bank) * kColors);
    return {*this, bank, std::move(pictures)};
}

uint64_t Screen::now() const {
    return _sys.getMillis() * kClock / kMillisPerTick;
}

void Screen::waitTill(uint64_t time) {
    // At least once, as the game does (0857:2f27).
    do {
        if (idle() == Input::kCancel)
            return;
    } while (!over(time));
}

Screen::Idle Screen::setIdle(Idle idle) {
    return std::exchange(_idle, std::move(idle));
}

Input Screen::poll() {
    present();
    _controls.gather(_sys);
    const Input input = _controls.take();
    if (_controls.leaving() || input == Input::kQuit)
        throw Ending{};
    if (input == Input::kNone) {
        const uint64_t millis = _sys.getMillis();
        const uint64_t nextTick = millis * kClock / kMillisPerTick + 1;
        _sys.delayMillis(uint32_t((nextTick * kMillisPerTick + kClock - 1) / kClock - millis));
    }
    return input;
}

void Screen::type(bool on) {
    _sys.setTextInput(on);
    _controls.type(on);
}

void Screen::reveal(const Canvas &to, const Rect &area) {
    // By 0560:20b1.
    for (int pass = 0; pass < kRevealPasses; ++pass) {
        const uint64_t next = after(kRevealTicks);
        for (int y = area.top + pass; y < area.bottom; y += kRevealPasses)
            _canvas.copy(to, {area.left, y, area.right, y + 1});
        waitTill(next);
    }
}

bool Screen::showPointer(bool shown) {
    return std::exchange(_pointerShown, shown);
}

void Screen::drawPointer() {
    const Pointer &pointer = _data.program().pointer();
    const Point at = _controls.pointer();
    for (int row = 0; row < Pointer::kSize; ++row)
        for (int column = 0; column < Pointer::kSize; ++column) {
            const int x = at.x - pointer.hotX + column;
            const int y = at.y - pointer.hotY + row;
            const uint16_t bit = uint16_t(0x8000 >> column);
            const bool inside = pointer.inside[size_t(row)] & bit;
            if (kWholeScreen.contains(x, y) && (inside || !(pointer.around[size_t(row)] & bit)))
                *draw::at(_frame, x, y) = inside ? kPointerInside : kPointerAround;
        }
}

void Screen::present() {
    _frame = _canvas.surface();
    if (_pointerShown)
        drawPointer();
    if (_frame.pixels == _shown.pixels && same(_colors, _shownColors))
        return;
    _sys.setPalette(_colors.data(), 0, int(_colors.size()));
    _sys.updateScreen(_frame);
    _shown = _frame;
    _shownColors = _colors;
}

} // namespace reluva::carmen
