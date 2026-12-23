// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/letterboard.h"

#include "common/bytes.h"
#include "common/pe.h"

namespace reluva::phoenixvr {

namespace {

// Addresses in game.exe's image.
constexpr uint32_t kBoxTable = 0x48004c;
constexpr uint32_t kAnswerTable = 0x480038; // a sentence's address for each language, English first

int64_t offsetOf(const PeImage &pe, uint32_t address) {
    if (address < pe.imageBase)
        return -1;
    return pe.fileOffset(uint32_t(address - pe.imageBase));
}

// Four bytes at an address of the image, or false.
bool word(const std::vector<uint8_t> &exe, const PeImage &pe, uint32_t address, int32_t &out) {
    const int64_t at = offsetOf(pe, address);
    if (at < 0 || size_t(at) + 4 > exe.size())
        return false;
    out = int32_t(readLE32(exe.data() + at));
    return true;
}

} // namespace

Error LetterBoard::read(const std::vector<uint8_t> &exe) {
    PeImage pe;
    if (Error err = parsePe(exe, pe))
        return err;
    std::array<Box, kBoxes> boxes{};
    for (int n = 0; n < kBoxes; n++) {
        std::array<int32_t, 4> sides{};
        for (int s = 0; s < 4; s++)
            if (!word(exe, pe, kBoxTable + uint32_t(16 * n + 4 * s), sides[size_t(s)]))
                return Error::fail("no letters' boxes in game.exe");
        Box &b = boxes[size_t(n)];
        b = {sides[0], sides[1], sides[2], sides[3]};
        // Another release would have something else there.
        if (b.left < 0 || b.top < 0 || b.right >= 640 || b.bottom >= 480 || b.left >= b.right || b.top >= b.bottom)
            return Error::fail("game.exe's letters' box " + std::to_string(n) + " isn't one");
    }
    int32_t sentence = 0;
    if (!word(exe, pe, kAnswerTable, sentence))
        return Error::fail("no letters' sentence in game.exe");
    std::array<int, kBoxes> answer{};
    for (int n = 0; n < kBoxes; n++) {
        int32_t letter = 0;
        if (!word(exe, pe, uint32_t(sentence) + uint32_t(4 * n), letter))
            return Error::fail("game.exe's letters' sentence is outside it");
        if (letter < -1 || letter >= kLetters)
            return Error::fail("game.exe's letters' sentence isn't one");
        answer[size_t(n)] = letter;
    }
    _boxes = boxes;
    _answer = answer;
    _read = true;
    return Error::success();
}

int LetterBoard::boxAt(int x, int y) const {
    if (!_read)
        return -1;
    for (int n = 0; n < kBoxes; n++) {
        const Box &b = _boxes[size_t(n)];
        if (x >= b.left && x <= b.right && y >= b.top && y <= b.bottom)
            return n;
    }
    return -1;
}

void LetterBoard::set(int box, int letter) {
    if (box >= 0 && box < kBoxes)
        _cells[size_t(box)] = letter;
}

} // namespace reluva::phoenixvr
