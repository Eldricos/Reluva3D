// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Interplay's ACM sounds (audio/interplay_acm.h) and MVE films
// (video/interplay_mve.h), on files built here. The sums are of what Star
// Trek: Starfleet Academy's own decoders make of the same files.
//
//   reluva-tests common.unit.interplay

#include "audio/decode.h"
#include "audio/interplay_acm.h"
#include "common/bytes.h"
#include "common/stream.h"
#include "tests/support/test.h"
#include "video/interplay_mve.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using Bytes = std::vector<uint8_t>;

// Numbers that are the same everywhere.
class Numbers {
public:
    int below(int limit) {
        _state = _state * 1103515245 + 12345;
        return int((_state >> 16) % uint32_t(limit));
    }

private:
    uint32_t _state = 1997;
};

uint32_t sumOf(const void *data, size_t size) {
    const auto *p = static_cast<const uint8_t *>(data);
    uint32_t sum = 0x811c9dc5;
    for (size_t i = 0; i < size; ++i)
        sum = (sum ^ p[i]) * 0x01000193; // FNV-1a
    return sum;
}

void put16(Bytes &out, int value) {
    out.push_back(uint8_t(value));
    out.push_back(uint8_t(value >> 8));
}

// Bits as ACM has them: each byte's lowest first.
struct BitWriter {
    Bytes bytes;
    int used = 0;
    void put(int value, int count) {
        for (int i = 0; i < count; ++i, ++used) {
            if (used % 8 == 0)
                bytes.push_back(0);
            bytes.back() = uint8_t(bytes.back() | (value >> i & 1) << (used % 8));
        }
    }
};

// The largest value each coding holds; 0 for one that isn't.
int largestOf(int coding) {
    if (coding >= 3 && coding <= 16)
        return (1 << (coding - 1)) - 1;
    constexpr int kLargest[] = {1, 1, 1, 2, 2, 2, 3, 3, 0, 4, 4, 0, 5}; // from 17
    return coding >= 17 && coding <= 29 ? kLargest[coding - 17] : 0;
}

// A column of values in a coding.
void putColumn(BitWriter &out, int coding, const std::vector<int> &values) {
    out.put(coding, 5);
    if (coding == 0)
        return;
    if (coding <= 16) {
        for (const int v : values)
            out.put(v + (1 << (coding - 1)), coding);
        return;
    }
    if (coding == 19 || coding == 22 || coding == 29) {
        const size_t each = coding == 29 ? 2 : 3;
        const int most = largestOf(coding);
        for (size_t i = 0; i < values.size(); i += each) {
            int code = 0;
            for (size_t k = each; k-- > 0;)
                code = code * (2 * most + 1) + (i + k < values.size() ? values[i + k] : 0) + most;
            out.put(code, coding == 19 ? 5 : 7);
        }
        return;
    }
    const bool pairs = coding == 17 || coding == 20 || coding == 23 || coding == 26;
    const bool shortOne = coding == 23 || coding == 24;
    const int most = largestOf(coding);
    for (size_t i = 0; i < values.size(); ++i) {
        const int v = values[i];
        if (v == 0) {
            if (pairs && i + 1 < values.size() && values[i + 1] == 0)
                out.put(0, 1), ++i;
            else
                out.put(pairs ? 1 : 0, pairs ? 2 : 1);
            continue;
        }
        out.put(pairs ? 3 : 1, pairs ? 2 : 1);
        if (shortOne) {
            const bool one = v == 1 || v == -1;
            out.put(one ? 0 : 1, 1);
            if (one) {
                out.put(v > 0 ? 1 : 0, 1);
                continue;
            }
        }
        const int each = shortOne ? most - 1 : most;
        const int first = shortOne ? 2 : 1;
        out.put(v < 0 ? v + most : v - first + each, each == 1 ? 1 : each == 2 ? 2 : 3);
    }
}

Bytes acmHeader(uint32_t samples, int channels, int levels, int rows) {
    Bytes out(14);
    writeLE32(out.data(), 0x01032897);
    writeLE32(out.data() + 4, samples);
    writeLE16(out.data() + 8, uint16_t(channels));
    writeLE16(out.data() + 10, 22050);
    writeLE16(out.data() + 12, uint16_t(levels | rows << 4));
    return out;
}

// Every coding in turn, column by column, over some blocks; `sent` gets the values.
Bytes makeAcm(int levels, int rows, int blocks, int step, std::vector<int> *sent) {
    constexpr int kCodings[] = {0, 3, 17, 18, 19, 20, 21, 22, 23, 24, 26, 27, 29, 4, 5, 7, 8};
    Numbers numbers;
    BitWriter bits;
    size_t next = 0;
    for (int b = 0; b < blocks; ++b) {
        bits.put(7, 4);
        bits.put(step, 16);
        std::vector<int> block(size_t(rows) << levels);
        for (size_t column = 0; column < size_t(1) << levels; ++column) {
            const int coding = kCodings[next++ % std::size(kCodings)];
            const int most = largestOf(coding);
            std::vector<int> values;
            for (size_t row = 0; row < size_t(rows); ++row) {
                values.push_back(numbers.below(3) ? numbers.below(2 * most + 1) - most : 0);
                block[(row << levels) + column] = values.back() * step;
            }
            putColumn(bits, coding, values);
        }
        if (sent)
            sent->insert(sent->end(), block.begin(), block.end());
    }
    Bytes out = acmHeader(uint32_t(blocks * rows) << levels, levels > 6 ? 2 : 1, levels, rows);
    out.insert(out.end(), bits.bytes.begin(), bits.bytes.end());
    return out;
}

// Without levels the values are the samples: each coding on its own.
void testAcmCodings(const std::filesystem::path &) {
    std::vector<int> sent;
    const Bytes file = makeAcm(0, 25, 34, 3, &sent);
    audio::Sound sound;
    CHECK(!audio::decodeSound(file, sound)); // known by its start
    CHECK(sound.format == audio::kFormatInterplayAcm && sound.rate == 22050 && sound.channels == 1);
    CHECK(sound.samples.size() == sent.size() && std::equal(sent.begin(), sent.end(), sound.samples.begin()));
}

void testAcmLevels(const std::filesystem::path &) {
    audio::Sound sound;
    // One level by hand: rows of a low and a high value, 4 and 2, then 0 and 0.
    BitWriter bits;
    bits.put(4, 4);
    bits.put(1, 16);
    putColumn(bits, 5, {4, 0});
    putColumn(bits, 5, {2, 0});
    Bytes file = acmHeader(4, 1, 1, 2);
    file.insert(file.end(), bits.bytes.begin(), bits.bytes.end());
    CHECK(!audio::decodeInterplayAcm(file.data(), file.size(), sound));
    // 0 + 0 + 4, 8 - 0 - 2, 4 + 4 + 0, 0 - 2 - 0; a half more, halved.
    CHECK((sound.samples == std::vector<int16_t>{2, 3, 4, -1}));

    // As the game has them: 6 levels for voices, 9 for music.
    file = makeAcm(6, 16, 5, 37, nullptr);
    CHECK(!audio::decodeInterplayAcm(file.data(), file.size(), sound));
    CHECK(sound.samples.size() == 5120 && sumOf(sound.samples.data(), 10240) == 0x91feb7deu);
    file = makeAcm(9, 8, 3, 211, nullptr);
    CHECK(!audio::decodeInterplayAcm(file.data(), file.size(), sound));
    CHECK(sound.channels == 2 && sound.samples.size() == 12288 && sumOf(sound.samples.data(), 24576) == 0xa8370f96u);
}

void testAcmDamaged(const std::filesystem::path &) {
    audio::Sound sound;
    Bytes file = makeAcm(6, 16, 5, 37, nullptr);
    CHECK(audio::decodeInterplayAcm(file.data(), 13, sound));
    // Cut short, zeros follow, in codings that are all zeros.
    CHECK(!audio::decodeInterplayAcm(file.data(), file.size() - 400, sound));
    CHECK(sound.samples.size() == 5120);
    // But not for a length nothing of this size could have.
    writeLE32(file.data() + 4, 200000000);
    CHECK(audio::decodeInterplayAcm(file.data(), file.size(), sound));
    // Coding 1 isn't one.
    BitWriter bits;
    bits.put(0, 20);
    bits.put(1, 5);
    file = acmHeader(8, 1, 0, 8);
    file.insert(file.end(), bits.bytes.begin(), bits.bytes.end());
    CHECK(audio::decodeInterplayAcm(file.data(), file.size(), sound));
}

// A film, instruction by instruction; each chunk of what add() was given.
struct FilmWriter {
    Bytes file;
    Bytes chunk;
    FilmWriter() {
        const char start[] = "Interplay MVE File\x1a";
        file.assign(start, start + sizeof start);
        for (const int v : {26, 0x100, 0x1133})
            put16(file, v);
    }
    void add(int type, int version, const Bytes &data) {
        put16(chunk, int(data.size()));
        chunk.push_back(uint8_t(type));
        chunk.push_back(uint8_t(version));
        chunk.insert(chunk.end(), data.begin(), data.end());
    }
    void endChunk() {
        add(1, 0, {});
        put16(file, int(chunk.size()));
        put16(file, 3);
        file.insert(file.end(), chunk.begin(), chunk.end());
        chunk.clear();
    }
};

constexpr int kAcross = 8; // blocks
constexpr int kDown = 6;

void addPicture(FilmWriter &film, const std::vector<int> &codings, const Bytes &blocks, bool swap) {
    Bytes map((codings.size() + 1) / 2);
    for (size_t i = 0; i < codings.size(); ++i)
        map[i / 2] = uint8_t(map[i / 2] | codings[i] << (i % 2 * 4));
    film.add(15, 0, map);
    Bytes data;
    for (const int v : {0, 0, 0, 0, kAcross, kDown, swap ? 1 : 0})
        put16(data, v);
    data.insert(data.end(), blocks.begin(), blocks.end());
    film.add(17, 3, data);
    film.add(7, 1, {0, 0, 0, 0, 0, 0});
    film.endChunk();
}

FilmWriter startFilm() {
    FilmWriter film;
    film.add(2, 0, {0x95, 0x20, 0, 0, 8, 0});
    film.add(5, 2, {kAcross, 0, kDown, 0, 1, 0, 0, 0});
    film.endChunk();
    return film;
}

// Pictures of blocks in every coding, their colours in whatever order.
Bytes makeFilm() {
    Numbers numbers;
    FilmWriter film = startFilm();
    for (int picture = 0; picture < 12; ++picture) {
        std::vector<int> codings;
        Bytes blocks;
        const auto some = [&](int count) {
            for (int i = 0; i < count; ++i)
                blocks.push_back(uint8_t(numbers.below(256)));
        };
        // Two colours in the order that says which way the block goes on.
        const auto pair = [&](bool rising) {
            const int a = numbers.below(255);
            const int b = a + 1 + numbers.below(255 - a);
            blocks.push_back(uint8_t(rising ? a : b));
            blocks.push_back(uint8_t(rising ? b : a));
            return rising;
        };
        for (int i = 0; i < kAcross * kDown; ++i) {
            const int x = i % kAcross;
            const int y = i / kAcross;
            // The first picture has none to copy from, and an edge no room.
            const bool inside = x >= 3 && x < kAcross - 3 && y >= 2 && y < kDown - 2;
            int coding = picture && numbers.below(3) == 0 ? numbers.below(2) : 7 + numbers.below(9);
            if (picture && inside)
                coding = 2 + numbers.below(4);
            codings.push_back(coding);
            const bool rising = numbers.below(2) != 0;
            switch (coding) {
            case 2:
            case 3:
                some(1);
                break;
            case 4:
                some(1);
                break;
            case 5:
                blocks.push_back(uint8_t(numbers.below(33) - 16));
                blocks.push_back(uint8_t(numbers.below(33) - 16));
                break;
            case 7:
                some(pair(rising) ? 8 : 2) /* a bit a pixel, or for each 2 by 2 */;
                break;
            case 8:
                if (pair(rising)) {
                    some(2 + 3 * 4);
                } else {
                    some(4);
                    pair(numbers.below(2) != 0);
                    some(4);
                }
                break;
            case 9: {
                const bool other = numbers.below(2) != 0;
                pair(rising);
                pair(other);
                some(rising && other ? 16 : rising ? 4 : 8);
                break;
            }
            case 10:
                if (pair(rising)) {
                    some(2 + 4 + 3 * 8);
                } else {
                    some(2 + 8);
                    pair(numbers.below(2) != 0);
                    some(2 + 8);
                }
                break;
            case 11:
                some(64);
                break;
            case 12:
                some(16);
                break;
            case 13:
                some(4);
                break;
            case 14:
                some(1);
                break;
            case 15:
                some(2);
                break;
            default:
                break;
            }
        }
        addPicture(film, codings, blocks, picture % 3 != 0);
    }
    film.add(0, 0, {});
    film.endChunk();
    return film.file;
}

std::unique_ptr<SeekableReadStream> streamOf(const Bytes &file) {
    return std::make_unique<MemoryReadStream>(file);
}

void testMveBlocks(const std::filesystem::path &) {
    const Bytes file = makeFilm();
    CHECK(mve::isMve(file.data(), file.size()));
    mve::Decoder film;
    CHECK(!film.open(streamOf(file)));
    CHECK(film.width() == 64 && film.height() == 48 && film.frameMicros() == 66728 && !film.hasAudio());
    Bytes all;
    while (!film.endOfVideo()) {
        const int before = film.framesDecoded();
        CHECK(!film.decodeNextFrame());
        if (film.framesDecoded() > before)
            all.insert(all.end(), film.picture().begin(), film.picture().end());
    }
    CHECK(film.framesDecoded() == 12);
    CHECK(sumOf(all.data(), all.size()) == 0x60022f65u);
}

void testMvePalette(const std::filesystem::path &) {
    FilmWriter film = startFilm();
    film.add(12, 0, {2, 0, 1, 0, 63, 32, 0});              // colour 2
    film.add(13, 0, {0x02, 1, 2, 3, 0x01, 4, 5, 6});       // 1 and 8
    std::vector<int> codings(size_t(kAcross * kDown), 14); // one colour each
    Bytes blocks(codings.size(), 2);
    blocks[1] = 8;
    addPicture(film, codings, blocks, false);
    mve::Decoder decoder;
    CHECK(!decoder.open(streamOf(film.file)));
    CHECK(!decoder.decodeNextFrame());
    CHECK(decoder.framesDecoded() == 1);
    const uint8_t *p = decoder.palette();
    CHECK(p[3] == 4 && p[4] == 8 && p[5] == 12);
    Surface shown;
    decoder.toSurface(shown);
    CHECK(shown.row(0)[0] == 255 && shown.row(0)[1] == 130 && shown.row(0)[2] == 0 && shown.row(0)[3] == 255);
    CHECK(shown.row(0)[8 * 4] == 16 && shown.row(0)[8 * 4 + 1] == 20);
    // The film just stops: that's its end, the picture staying.
    CHECK(!decoder.decodeNextFrame());
    CHECK(decoder.endOfVideo() && decoder.framesDecoded() == 1 && decoder.picture()[0] == 2);
}

void testMveSound(const std::filesystem::path &) {
    FilmWriter film = startFilm();
    film.add(3, 1, {0, 0, 7, 0, 0x22, 0x56, 0, 0, 0, 0}); // stereo, 16-bit, packed
    // Left from 100, right from -100: 1 on, 47 on and 1 back; then right past the end of 16 bits.
    film.add(8, 0, {0, 0, 1, 0, 12, 0, 100, 0, 0x9c, 0xff, 1, 44, 255, 128});
    film.add(8, 0, {0, 0, 2, 0, 12, 0, 1, 0, 1, 0, 1, 1, 1, 1}); // another language's
    film.add(9, 0, {1, 0, 1, 0, 8, 0});
    addPicture(film, std::vector<int>(size_t(kAcross * kDown), 14), Bytes(size_t(kAcross * kDown), 1), false);
    mve::Decoder decoder;
    CHECK(!decoder.open(streamOf(film.file)));
    CHECK(decoder.hasAudio() && decoder.audioRate() == 22050 && decoder.audioStereo());
    CHECK(!decoder.decodeNextFrame());
    CHECK((decoder.takeAudio() == std::vector<int16_t>{100, -100, 101, -53, 100, -52, 0, 0, 0, 0}));
    CHECK(decoder.takeAudio().empty());
}

void testMveDamaged(const std::filesystem::path &) {
    mve::Decoder decoder;
    CHECK(decoder.open(streamOf({'n', 'o'})));
    // Of 15-bit colour.
    FilmWriter film;
    film.add(5, 2, {kAcross, 0, kDown, 0, 1, 0, 1, 0});
    film.endChunk();
    CHECK(decoder.open(streamOf(film.file)));
    // A copy from above the picture, and a picture cut short.
    for (const int coding : {5, 11}) {
        film = startFilm();
        addPicture(film, std::vector<int>(size_t(kAcross * kDown), coding), {0, 0xf0}, false);
        CHECK(!decoder.open(streamOf(film.file)));
        CHECK(decoder.decodeNextFrame());
    }
    // Any byte of a film wrong: an error or a picture, nothing worse.
    const Bytes whole = makeFilm();
    Numbers numbers;
    for (int i = 0; i < 200; ++i) {
        Bytes file = whole;
        for (int k = 0; k < 3; ++k)
            file[size_t(numbers.below(int(file.size())))] = uint8_t(numbers.below(256));
        if (decoder.open(streamOf(file)))
            continue;
        while (!decoder.endOfVideo())
            if (decoder.decodeNextFrame())
                break;
    }
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.interplay", {{"acm-codings", testAcmCodings},
                                                                  {"acm-levels", testAcmLevels},
                                                                  {"acm-damaged", testAcmDamaged},
                                                                  {"mve-blocks", testMveBlocks},
                                                                  {"mve-palette", testMvePalette},
                                                                  {"mve-sound", testMveSound},
                                                                  {"mve-damaged", testMveDamaged}});
