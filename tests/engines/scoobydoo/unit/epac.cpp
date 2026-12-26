// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: EPAC blocks built here, with tables made up in
// the game's shapes, against the transform written out the long way.
//
//   reluva-tests scoobydoo.unit.epac

#include "engines/scoobydoo/formats/epac.h"

#include "common/maths.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>

using namespace reluva;
using namespace reluva::scoobydoo;

namespace {

namespace stdfs = std::filesystem;

struct BitWriter {
    std::vector<uint8_t> out;
    int used = 8;

    void put(uint32_t v, int bits) {
        for (int i = bits - 1; i >= 0; --i) {
            if (used == 8) {
                out.push_back(0);
                used = 0;
            }
            if (i < 32) // before the value: zeros
                out.back() |= uint8_t(((v >> i) & 1) << (7 - used));
            ++used;
        }
    }
};

// Sine windows, the long and short band ends of the game's layout, and
// trees with no bits: book 1 always codes (1, 0, 0, 0), book 9 (-2, 3),
// and the scale factors never change.
EpacTables tables() {
    EpacTables t;
    const double pi = std::numbers::pi;
    for (size_t i = 0; i < t.longWindow.size(); ++i)
        t.longWindow[i] = float(maths::sin(pi * (double(i) + 0.5) / 2048));
    for (size_t i = 0; i < t.shortWindow.size(); ++i)
        t.shortWindow[i] = float(maths::sin(pi * (double(i) + 0.5) / 256));
    for (size_t i = 0; i < t.longBands.size(); ++i)
        t.longBands[i] = int16_t(i + 1 < t.longBands.size() ? 4 * (i + 1) : 1024);
    for (size_t i = 0; i < t.shortBands.size(); ++i)
        t.shortBands[i] = int16_t(i + 1 < t.shortBands.size() ? 4 * (i + 1) : 128);
    for (auto &tree : t.trees)
        tree = {0};
    t.trees[0] = {0x1000};
    t.trees[8] = {uint32_t(0x7e << 8 | 3)};
    t.trees[15] = {60};
    return t;
}

// A long block: band 0 by `book`, the other 48 silent, scale factor 20
// (a gain of 50).
std::vector<uint8_t> longBlock(int book) {
    BitWriter w;
    w.put(0, 1);
    w.put(0, 3); // a long block
    w.put(0, 1); // no mid and side
    w.put(uint32_t(book), 4);
    w.put(1, 5);
    w.put(0, 4);
    w.put(31, 5);
    w.put(17, 5);
    w.put(20, 7);
    return w.out;
}

double dct4(const std::vector<double> &x, int k) {
    double s = 0;
    for (size_t n = 0; n < x.size(); ++n)
        s += x[n] * maths::cos(std::numbers::pi / double(x.size()) * (double(n) + 0.5) * (k + 0.5));
    return s;
}

bool near(int16_t got, double want) {
    return std::abs(got - std::clamp(want, -32768.0, 32767.0)) <= 1.0;
}

void testLong() {
    const EpacTables t = tables();
    EpacDecoder decoder(t, 1);
    const std::vector<uint8_t> block = longBlock(1);
    std::vector<int16_t> out(1024);
    CHECK(!decoder.decode(block.data(), block.size(), out.data()));

    std::vector<double> coefs(1024, 0.0);
    coefs[0] = 50;
    std::vector<double> x(1024);
    for (int k = 0; k < 1024; ++k)
        x[size_t(k)] = dct4(coefs, k);
    const double s = -std::numbers::sqrt2 / 1024;
    // The first block joins to silence; the next to the first's first half.
    bool ok = true;
    for (size_t i = 0; i < 512; ++i) {
        ok &= near(out[i], -x[512 + i] * t.longWindow[i] * s);
        ok &= near(out[1023 - i], x[512 + i] * t.longWindow[1023 - i] * s);
    }
    CHECK(ok);
    CHECK(!decoder.decode(block.data(), block.size(), out.data()));
    ok = true;
    for (size_t i = 0; i < 512; ++i) {
        const double p = x[511 - i];
        ok &= near(out[i], (p * t.longWindow[1023 - i] - x[512 + i] * t.longWindow[i]) * s);
        ok &= near(out[1023 - i], (x[512 + i] * t.longWindow[1023 - i] + p * t.longWindow[i]) * s);
    }
    CHECK(ok);

    // An empty block is silence.
    CHECK(!decoder.decode(nullptr, 0, out.data()) && out == std::vector<int16_t>(1024, 0));
}

// Book 9 codes pairs; mid and side swap a band's sum and difference.
void testStereo() {
    const EpacTables t = tables();
    BitWriter w;
    w.put(0, 4);
    w.put(1, 1); // mid and side, for band 0 only
    w.put(1, 1);
    w.put(0, 48);
    for (int c = 0; c < 2; ++c) {
        w.put(c ? 1 : 9, 4);
        w.put(1, 5);
        w.put(0, 4);
        w.put(31, 5);
        w.put(17, 5);
        w.put(20, 7);
    }
    EpacDecoder decoder(t, 2);
    std::vector<int16_t> out(2048);
    CHECK(!decoder.decode(w.out.data(), w.out.size(), out.data()));
    // Channel 0 had (-2, 3, -2, 3) times 50, to the power of 1.5; channel 1 (1, 0, 0, 0).
    std::vector<double> c0(1024, 0.0);
    std::vector<double> c1(1024, 0.0);
    const double a = maths::pow(2.0, 1.5) * 50;
    const double b = maths::pow(3.0, 1.5) * 50;
    const std::vector<double> left = {-a, b, -a, b};
    const std::vector<double> right = {50, 0, 0, 0};
    for (size_t k = 0; k < 4; ++k) {
        c1[k] = left[k] + right[k];
        c0[k] = right[k] - left[k];
    }
    const double s = -std::numbers::sqrt2 / 1024;
    bool ok = true;
    for (size_t i = 0; i < 512; i += 37) {
        ok &= near(out[2 * i], -dct4(c0, int(512 + i)) * t.longWindow[i] * s);
        ok &= near(out[2 * i + 1], -dct4(c1, int(512 + i)) * t.longWindow[i] * s);
    }
    CHECK(ok);
}

void testBroken(const stdfs::path &tmp) {
    const EpacTables t = tables();
    EpacDecoder decoder(t, 1);
    std::vector<int16_t> out(1024);
    // Type 4, which the game's sounds don't use.
    const std::vector<uint8_t> type4 = {0x40};
    CHECK(decoder.decode(type4.data(), type4.size(), out.data()));
    // Sections past the 49 bands.
    BitWriter w;
    w.put(0, 5);
    w.put(1, 4);
    w.put(31, 5);
    w.put(19, 5);
    CHECK(decoder.decode(w.out.data(), w.out.size(), out.data()));
    // Tables never read.
    EpacTables none;
    EpacDecoder empty(none, 1);
    const std::vector<uint8_t> block = longBlock(1);
    CHECK(empty.decode(block.data(), block.size(), out.data()));
    EpacTables read;
    CHECK(readEpacTables(tmp / "none.exe", read));
}

} // namespace

static const reluva::test::Suite kSuite("scoobydoo.unit.epac",
                                        {
                                            {"long blocks", [](const stdfs::path &) { testLong(); }},
                                            {"stereo", [](const stdfs::path &) { testStereo(); }},
                                            {"broken", [](const stdfs::path &tmp) { testBroken(tmp); }},
                                        });
