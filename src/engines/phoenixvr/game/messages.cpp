// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/messages.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/phoenixvr/game/pointers.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace reluva::phoenixvr {

namespace {

// Where the text starts in the frame (0x40c941).
constexpr int kTextLeft = 24;
constexpr int kTextTop = 42;

Error readPicture(const std::filesystem::path &game, const std::string &file, image::Image &out, ColourDepth colour) {
    const auto path = fs::findFile(game, file);
    std::vector<uint8_t> data;
    if (!path || !readFile(*path, data))
        return Error::fail("Couldn't read " + file);
    if (Error err = decodePicture(data, out, colour))
        return Error::fail(file + ": " + err.message);
    return Error::success();
}

} // namespace

Error loadFont(const std::filesystem::path &game, Font &font, ColourDepth colour) {
    font = Font{};
    font.cellWidth = 8;
    font.cellHeight = 14;
    return readPicture(game, "data/Courier8_14.tga", font.picture, colour);
}

int drawText(image::Image &into, const Font &font, std::string_view text, uint32_t colour, int left, int top) {
    if (font.cellWidth <= 0 || font.cellHeight <= 0)
        return 0;
    const int columns = font.picture.w / font.cellWidth;
    const int cells = columns * (font.picture.h / font.cellHeight);
    const int lines = into.h / font.cellHeight;
    const int right = into.w - left;
    const uint8_t add[3] = {uint8_t(colour >> 16), uint8_t(colour >> 8), uint8_t(colour)};
    int line = top / font.cellHeight;
    int x = left;
    for (size_t i = 0; i < text.size(); i++) {
        const auto c = static_cast<uint8_t>(text[i]);
        if (c == ' ') {
            x += font.cellWidth;
            continue;
        }
        if (c == '\n') {
            line++;
            x = left;
            continue;
        }
        if (c < font.first || c > font.last)
            continue;
        // Weighed at each character, so a word too long for a line starts
        // one at each letter until the rest of it fits (0x40588c).
        const size_t space = text.find(' ', i);
        const int rest = int((space == std::string_view::npos ? text.size() : space) - i);
        if (x + rest * font.cellWidth > right || (space == std::string_view::npos && x + font.cellWidth > right)) {
            line++;
            x = left;
        }
        if (line >= lines)
            return line + 1;
        const int cell = c - font.first;
        if (cell >= cells)
            continue;
        const int cellX = cell % columns * font.cellWidth;
        const int cellY = cell / columns * font.cellHeight;
        for (int row = 0; row < font.cellHeight; row++) {
            const int y = line * font.cellHeight + row;
            for (int col = 0; col < font.cellWidth; col++) {
                if (x + col < 0 || x + col >= into.w || y < 0 || y >= into.h)
                    continue;
                // The cell's blue, which in the font is its grey and its alpha too.
                const uint8_t ink = font.picture.pixel(cellX + col, cellY + row)[2];
                if (ink == 0)
                    continue;
                uint8_t *p = into.pixel(x + col, y);
                const float weight = float(p[3]) / 255.0f;
                for (int k = 0; k < 3; k++)
                    p[k] = uint8_t(std::min(float(p[k]) * weight + float(add[k]), 255.0f));
                p[3] = ink;
            }
        }
        x += font.cellWidth;
    }
    return line + 1;
}

void reduceAsWritten(image::Image &picture, ColourDepth colour) {
    if (colour == ColourDepth::kHigh)
        reduceTga(picture);
}

uint32_t messageColour(int n) {
    switch (n) {
    case 0:
        return 0xffffff;
    case 1:
        return 0x000000;
    case 2:
        return 0x0000ff;
    case 4:
        return 0xff0000;
    case 5:
        return 0x7f7f7f;
    case 6:
        return 0x00ffff;
    case 7:
        return 0xff00ff;
    case 8:
        return 0xffff00;
    default:
        return 0x00ff00;
    }
}

Error Messages::load(const std::filesystem::path &game, ColourDepth colour) {
    _colour = colour;
    Font font;
    image::Image frame;
    if (Error err = loadFont(game, font, ColourDepth::kTrue))
        return err;
    if (Error err = readPicture(game, "data/AnimFrame/Frame0010TranspSmall.tga", frame, ColourDepth::kTrue))
        return err;
    set(std::move(font), std::move(frame));
    return Error::success();
}

void Messages::set(Font font, image::Image frame) {
    _font = std::move(font);
    _frame = std::move(frame);
    clear();
}

void Messages::show(std::string_view text, float seconds, uint32_t colour) {
    if (text.empty()) {
        clear();
        return;
    }
    image::Image picture = _frame;
    drawText(picture, _font, text, colour, kTextLeft, kTextTop);
    reduceAsWritten(picture, _colour);
    _shown = std::move(picture);
    _text = text;
    _seconds = seconds;
    _since = 0;
}

void Messages::replace(std::string_view text, uint32_t colour) {
    // The time is the message's, not its picture's: one hidden by a panel still counts. One past is 0
    // (0x40b33c), so stays.
    const float was = _seconds;
    const float since = _since;
    show(text, was, colour);
    _since = since;
}

void Messages::clear() {
    _shown.reset();
    _text.clear();
    _seconds = 0;
    _since = 0;
}

void Messages::hide() {
    _shown.reset();
    _text.clear();
}

void Messages::step(float seconds) {
    if (_seconds <= 0)
        return;
    _since += seconds;
    if (_since > _seconds)
        clear();
}

void Messages::draw(Surface &out) const {
    if (!_shown)
        return;
    // Placed by its middle, as a sprite is, its middle where the frame's is.
    const int hotX = _shown->w / 2;
    const int hotY = _shown->h / 2;
    const float sx = float(out.w) / 640.0f;
    const float sy = float(out.h) / 480.0f;
    drawPicture(out, *_shown, hotX, hotY, float(hotX + kLeft) * sx, float(hotY + kTop) * sy, _colour);
}

} // namespace reluva::phoenixvr
