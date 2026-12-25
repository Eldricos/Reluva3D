// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Packs made-up DOS programs as LZEXE 0.91 does, for tests: the layout
// common/lzexe.h reads, with nothing where the unpacker's code would be.

#pragma once

#include "common/bytes.h"
#include "common/lzexe.h"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace reluva::test {

/** The packed data, an item at a time: the bits that say what each is, and its bytes. */
class LzexePacker {
public:
    LzexePacker() { startWord(); }

    void literal(uint8_t value) {
        bits({1});
        _data.push_back(value);
    }
    /** A copy of 2 to 5 bytes from up to 256 back. */
    void nearCopy(int back, int length) {
        bits({0, 0, (length - 2) >> 1, (length - 2) & 1});
        _data.push_back(uint8_t(0x100 - back));
    }
    /** A copy of 3 to 256 bytes from up to 8192 back. */
    void farCopy(int back, int length) {
        far(0x2000 - back, length <= 9 ? length - 2 : 0);
        if (length > 9)
            _data.push_back(uint8_t(length - 1));
    }
    /** Where the unpacker moves its segments on: no bytes of the program's. */
    void segmentMark() {
        far(0, 0);
        _data.push_back(1);
    }
    /** Ends the data, and gives it filled up to a paragraph. */
    std::vector<uint8_t> finish() {
        far(0, 0);
        _data.push_back(0);
        _data.resize((_data.size() + 15) / 16 * 16);
        return _data;
    }

private:
    void startWord() {
        _word = _data.size();
        _data.resize(_data.size() + 2);
        _used = 0;
    }
    void bits(std::initializer_list<int> values) {
        for (const int bit : values) {
            _data[_word + size_t(_used / 8)] |= uint8_t(bit << _used % 8);
            if (++_used == 16)
                startWord();
        }
    }
    void far(int place, int length) {
        bits({0, 1});
        _data.push_back(uint8_t(place));
        _data.push_back(uint8_t((place >> 8) << 3 | length));
    }

    std::vector<uint8_t> _data;
    size_t _word = 0;
    int _used = 0;
};

/**
 * A packed program: `data` from an LzexePacker, `spans` its relocations'
 * list as it's kept, and `program`'s size, entry, stack and memory.
 */
inline std::vector<uint8_t> makeLzexe(const std::vector<uint8_t> &data, const std::vector<uint8_t> &spans,
                                      const DosProgram &program) {
    constexpr size_t kHeader = 32;
    constexpr size_t kSpans = 0x158;
    const size_t unpacker = kHeader + data.size();
    std::vector<uint8_t> file(unpacker + kSpans);
    file.insert(file.end(), spans.begin(), spans.end());
    const auto put = [&](size_t at, size_t value) { writeLE16(&file[at], uint16_t(value)); };
    const auto paragraphs = [](size_t bytes) { return (bytes + 15) / 16; };
    const size_t memory = paragraphs(program.image.size()) + program.extraParagraphs;
    put(0x00, 'M' | 'Z' << 8);
    put(0x08, kHeader / 16);
    put(0x0a, memory - paragraphs(file.size() - kHeader));
    put(0x16, data.size() / 16);
    put(0x1c, 'L' | 'Z' << 8);
    put(0x1e, '9' | '1' << 8);
    size_t at = unpacker;
    for (const size_t word :
         {size_t(program.entry.offset), size_t(program.entry.segment), size_t(program.stack.offset),
          size_t(program.stack.segment), data.size() / 16, paragraphs(program.image.size()), kSpans + spans.size()}) {
        put(at, word);
        at += 2;
    }
    for (size_t i = 0; i < data.size(); ++i)
        file[kHeader + i] = data[i];
    return file;
}

/** `image` packed with every byte as it is, and no relocations: a whole program of any contents. */
inline std::vector<uint8_t> makePlainLzexe(const std::vector<uint8_t> &image) {
    LzexePacker packer;
    for (const uint8_t value : image)
        packer.literal(value);
    DosProgram program;
    program.image = image;
    program.extraParagraphs = 0x100;
    return makeLzexe(packer.finish(), {0, 1, 0}, program);
}

} // namespace reluva::test
