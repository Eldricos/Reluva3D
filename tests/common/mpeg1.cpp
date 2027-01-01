// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MPEG-1 films (video/mpeg1_film.h), on streams written here: pictures of
// each type, the inverse DCT against the sum it stands for, a program
// stream taken apart, and damaged files.
//
//   reluva-tests common.unit.mpeg1

#include "common/maths.h"
#include "tests/common/mpeg1_writer.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"
#include "video/mpeg1.h"
#include "video/mpeg1_film.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <numbers>
#include <string_view>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

using test::Mpeg1Writer;

mpeg1::Film opened(std::vector<uint8_t> file) {
    mpeg1::Film film;
    CHECK(!film.open(std::move(file)));
    return film;
}

int luma(const mpeg1::Film &film, int x, int y) {
    const mpeg1::Planes &p = film.planes();
    return p.samples[0][size_t(y) * size_t(p.width) + size_t(x)];
}

int chroma(const mpeg1::Film &film, size_t plane, int x, int y) {
    const mpeg1::Planes &p = film.planes();
    return p.samples[plane][size_t(y) * size_t(p.width / 2) + size_t(x)];
}

void testIntra() {
    // 40 by 20 is three macroblocks by two, each a colour of its own.
    Mpeg1Writer w;
    w.sequence(40, 20, 5);
    w.group();
    w.flat(3, 2, 0,
           [](int column, int row) { return std::array{20 + 30 * column + 100 * row, 90 + column, 200 - row}; });
    mpeg1::Film film = opened(w.bytes);
    CHECK(film.width() == 40 && film.height() == 20 && film.frames() == 1 && !film.sound());
    CHECK(std::abs(film.frameMs() - 1000.0 / 30) < 1e-9);
    CHECK(film.decode(0) && !film.decode(1) && !film.decode(-1));
    CHECK(film.planes().width == 48 && film.planes().height == 32);
    CHECK(luma(film, 0, 0) == 20 && luma(film, 15, 15) == 20 && luma(film, 16, 0) == 50 && luma(film, 47, 31) == 180);
    CHECK(chroma(film, 1, 7, 7) == 90 && chroma(film, 1, 8, 0) == 91);
    CHECK(chroma(film, 2, 0, 7) == 200 && chroma(film, 2, 0, 8) == 199);

    Surface picture;
    mpeg1::toSurface(film.planes(), film.width(), film.height(), picture);
    CHECK(picture.w == 40 && picture.h == 20);
    // Y 20, Cb 90, Cr 200: 1.164 * 4 and 1.596 * 72, - 0.392 * -38 - 0.813 * 72, 2.017 * -38.
    const uint8_t *p = picture.row(0);
    CHECK(p[0] == 120 && p[1] == 0 && p[2] == 0 && p[3] == 255);
}

// Blocks of a few coefficients each, against the inverse DCT as it's defined.
void testTransform() {
    constexpr int kBlocks = 24; // four to a macroblock's luma
    constexpr int kQuantiser = 4;
    uint32_t seed = 1;
    const auto next = [&seed](int below) {
        seed = seed * 1103515245 + 12345;
        return int(seed >> 16) % below;
    };
    Mpeg1Writer w;
    w.sequence(16 * kBlocks / 4, 16);
    w.picture(1, 0);
    w.slice(0, kQuantiser);
    std::array<std::array<double, 64>, kBlocks> blocks{};
    for (int b = 0; b < kBlocks; ++b) {
        if (b % 4 == 0)
            w.code("1 1");
        std::array<double, 64> &f = blocks[size_t(b)];
        f[0] = 128 * 8;
        w.dc(true, 0);
        int last = 0;
        for (int at = 1 + next(6); at < 64; at += 1 + next(12)) {
            const int run = at - 1 - std::exchange(last, at);
            const int level = (next(2) ? 1 : -1) * (1 + next(b % 3 == 0 ? 200 : 9));
            w.coefficient(run, level);
            const size_t place = mpeg1::zigzag()[size_t(at)];
            int value = 2 * std::abs(level) * kQuantiser * mpeg1::kIntraMatrix[place] / 16;
            value -= value && value % 2 == 0;
            f[place] = std::clamp(level < 0 ? -value : value, -2048, 2047);
        }
        w.endBlock();
        if (b % 4 == 3)
            for (int plane = 0; plane < 2; ++plane) {
                w.dc(false, 0);
                w.endBlock();
            }
    }
    mpeg1::Film film = opened(w.bytes);
    CHECK(film.decode(0));
    int worst = 0;
    int off = 0;
    for (int b = 0; b < kBlocks; ++b)
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                double sum = 0;
                for (int v = 0; v < 8; ++v)
                    for (int u = 0; u < 8; ++u)
                        sum += blocks[size_t(b)][size_t(8 * v + u)] * (u ? 1 : std::sqrt(0.5)) *
                               (v ? 1 : std::sqrt(0.5)) * maths::cos((2 * x + 1) * u * std::numbers::pi / 16) *
                               maths::cos((2 * y + 1) * v * std::numbers::pi / 16) / 4;
                const int wanted = std::clamp(int(std::lround(sum)), 0, 255);
                const int got = luma(film, b / 4 * 16 + (b & 1) * 8 + x, (b >> 1 & 1) * 8 + y);
                worst = std::max(worst, std::abs(got - wanted));
                off += got != wanted;
            }
    CHECK(worst <= 1 && off < kBlocks * 64 / 50);
}

// Three macroblocks across, of 50, 90 and 130, and pictures made from them.
void testMotion() {
    Mpeg1Writer w;
    w.sequence(48, 16);
    w.group();
    w.flat(3, 1, 0, [](int column, int) { return std::array{50 + 40 * column, 128, 128}; });

    // P: the first taken from 16 to the right, 32 half samples (7 * 4 + 3
    // and 1 more); the second left out, so as it was; the third as it was,
    // with 23 / 8 added to its first block: a level of 1 at a quantiser of
    // 8 is (2 + 1) * 8, made odd.
    w.picture(2, 3, 3);
    w.slice(0, 8);
    w.code("1 001 0000 0101 10 11 1");
    w.code("011 01 1010 1 0 10");

    // B: each half of both, as it is.
    w.picture(3, 1, 3);
    w.slice(0, 8);
    w.code("1 10 1 1 1 1");
    w.code("011"); // the second as the first, left out
    w.code("11 1 1 1 1 1010 1 1 10");

    // B: from the later alone, half a sample to the right, and -0.5 down
    // out of the picture, which is brought back into it.
    w.picture(3, 2, 3);
    w.slice(0, 8);
    w.code("1 010 010 00 011 00");
    w.code("1 00011"); // intra, which starts the vectors again
    for (int i = 0; i < 6; ++i) {
        w.dc(i < 4, i == 0 ? 72 : 0);
        w.endBlock();
    }
    w.code("1 0010 1 1"); // the third from the earlier
    w.start(0xb7);

    mpeg1::Film film = opened(w.bytes);
    CHECK(film.frames() == 4 && film.decode(0));
    CHECK(luma(film, 0, 0) == 50 && luma(film, 47, 15) == 130);
    CHECK(film.decode(3));
    CHECK(luma(film, 0, 0) == 90 && luma(film, 15, 15) == 90 && luma(film, 16, 0) == 90 && luma(film, 31, 15) == 90);
    CHECK(luma(film, 32, 0) == 133 && luma(film, 39, 7) == 133 && luma(film, 40, 0) == 130 && luma(film, 32, 8) == 130);
    CHECK(film.decode(1));
    CHECK(luma(film, 0, 0) == 70 && luma(film, 15, 15) == 70 && luma(film, 16, 0) == 90);
    CHECK(luma(film, 32, 0) == 129 && luma(film, 40, 0) == 130); // (130 + 133 + 1) / 2, less 3
    CHECK(film.decode(2));
    CHECK(luma(film, 0, 0) == 90 && luma(film, 15, 0) == 90 && luma(film, 16, 0) == 200 && luma(film, 32, 0) == 130);
}

// Any picture is the same whichever was decoded before it.
void testSeeking() {
    Mpeg1Writer w;
    w.sequence(32, 16);
    int level = 40;
    for (int group = 0; group < 3; ++group) {
        w.group(group == 0);
        for (const char type : std::string_view(group ? "IBBPBB" : "IPBBPBB")) {
            if (type == 'I') {
                w.flat(2, 1, 0, [&](int column, int) { return std::array{level += 20 + column, 128, 128}; });
                continue;
            }
            w.picture(type == 'P' ? 2 : 3, 0);
            w.slice(0, 2 + group);
            // Something added to the macroblock before or behind it, then to the next, left alone.
            w.code(type == 'P' ? "1 1 1 1 1010 1 0 10" : "1 11 1 1 1 1 1010 1 1 10");
            w.code(type == 'P' ? "1 001 1 1" : "1 10 1 1 1 1");
        }
    }
    mpeg1::Film film = opened(w.bytes);
    CHECK(film.frames() == 19);
    std::vector<mpeg1::Planes> all;
    for (int i = 0; i < film.frames(); ++i) {
        CHECK(film.decode(i));
        all.push_back(film.planes());
    }
    CHECK(all[1].samples != all[2].samples || all[2].samples != all[3].samples);
    for (int from = 0; from < film.frames(); ++from)
        for (int to = 0; to < film.frames(); ++to) {
            CHECK(film.decode(from) && film.decode(to));
            CHECK(film.planes().samples == all[size_t(to)].samples);
        }
}

void testStreams() {
    Mpeg1Writer w;
    w.sequence(16, 16);
    for (int i = 0; i < 3; ++i)
        w.flat(1, 1, i, [i](int, int) { return std::array{100 + i, 128, 128}; });
    w.start(0xb7);
    std::vector<uint8_t> sound(300);
    for (size_t i = 0; i < sound.size(); ++i)
        sound[i] = uint8_t(i * 7);
    // Packets that end inside start codes and headers.
    for (const size_t size : {1, 7, 64, 1000}) {
        const std::vector<uint8_t> file = test::mpeg1Program(w.bytes, sound, size);
        CHECK(mpeg1::Film::matches(file));
        mpeg1::Film film = opened(file);
        CHECK(film.frames() == 3 && film.sound() && *film.sound() == sound);
        for (int i = 0; i < film.frames(); ++i)
            CHECK(film.decode(i) && luma(film, 3, 3) == 100 + i);
    }

    mpeg1::Film film;
    CHECK(!mpeg1::Film::matches(sound) && film.open(sound));
    std::vector<uint8_t> newer = test::mpeg1Program(w.bytes, sound, 64);
    newer[4] = 0x44; // MPEG-2's pack
    CHECK(film.open(newer) && film.frames() == 0);
    Mpeg1Writer extended;
    extended.sequence(16, 16);
    extended.start(0xb5); // sequence_extension
    extended.bytes.insert(extended.bytes.end(), w.bytes.begin(), w.bytes.end());
    CHECK(film.open(extended.bytes));
    CHECK(film.open({0, 0, 1, 0xba}) && film.open({0, 0, 1, 0xba, 0x21}) && film.open({0, 0, 1, 0xb3, 1, 0}));
}

void testDamage() {
    test::eachDamaged(test::threeColourFilm(), 2000, [](const std::vector<uint8_t> &file) {
        mpeg1::Film film;
        if (film.open(file))
            return;
        for (const int i : {0, film.frames() - 1, 0, 7})
            (void)film.decode(i);
    });
}

const test::Suite kSuite("common.unit.mpeg1", {
                                                  {"intra", [](const std::filesystem::path &) { testIntra(); }},
                                                  {"transform", [](const std::filesystem::path &) { testTransform(); }},
                                                  {"motion", [](const std::filesystem::path &) { testMotion(); }},
                                                  {"seeking", [](const std::filesystem::path &) { testSeeking(); }},
                                                  {"streams", [](const std::filesystem::path &) { testStreams(); }},
                                                  {"damage", [](const std::filesystem::path &) { testDamage(); }},
                                              });

} // namespace
