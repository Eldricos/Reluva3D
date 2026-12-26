// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/mission_words.h"

#include "engines/jedi/enlarged.h"
#include "engines/jedi/game/read_file.h"

#include <algorithm>
#include <string>
#include <utility>

namespace reluva::jedi {

namespace {

// Where the words are, and how long they stay by whether they matter (0x1b874).
constexpr int kWordsLeft = 4;
constexpr int kWordsTop = 10;
constexpr int kMostImportant = 1;
constexpr uint32_t kLongWords = 0x48d;
constexpr uint32_t kShortWords = 0x1b4;

} // namespace

Error MissionWords::open(const GameFiles &files) {
    if (Error err = readFile(files, "TEXT.MSG", parseMessages, _messages))
        return err;
    return readFile(files, "GLOWING.FNT", parseFont, _font);
}

// 0x1b874
void MissionWords::show(int number, uint32_t clock) {
    const auto message = std::ranges::find(_messages, number, &Message::number);
    if (message == _messages.end() || message->text.empty() ||
        message->priority > (_shown ? _shown->priority : kLeastPriority))
        return;
    _shown = *message;
    _until = clock + (message->priority <= kMostImportant ? kLongWords : kShortWords);
}

void MissionWords::show(std::string words, uint32_t clock) {
    constexpr int kLeast = 15;
    _shown = Message{-1, kLeast, std::move(words)};
    _until = clock + kShortWords;
}

void MissionWords::draw(Surface &screen, int scale, uint32_t clock) {
    if (!_shown)
        return;
    write(screen, scale, kWordsLeft, kWordsTop, _shown->text);
    if (clock > _until)
        _shown.reset();
}

// 0x4dc53
void MissionWords::write(Surface &screen, int scale, int left, int y, std::string_view words) const {
    int x = left;
    for (const char c : words) {
        if (c == '\n') {
            x = left;
            y += _font.height + _font.lineGap;
        } else if (c == ' ') {
            x += _font.blankWidth;
        } else if (const Font::Glyph *glyph = _font.find(c)) {
            for (int row = 0; row < _font.height; ++row)
                for (int column = 0; column < glyph->w; ++column)
                    if (const uint8_t pixel = glyph->pixels[size_t(row) * size_t(glyph->w) + size_t(column)])
                        putPixel(screen, scale, x + column, y + row, pixel);
            x += glyph->w + _font.gap;
        }
    }
}

} // namespace reluva::jedi
