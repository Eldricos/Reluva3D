// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LucasArts' VIMA sound and iMUSE music (audio/vima.h, audio/imuse.h), on
// data built here.
//
//   reluva-tests common.unit.imuse

#include "audio/imuse.h"
#include "audio/vima.h"
#include "tests/support/damage.h"
#include "tests/support/lucasarts_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <memory>
#include <vector>

using namespace reluva;

namespace {

// Codes of each size, by hand from the page's rule (docs/common/audio/vima.md).
void testVima() {
    const auto decoded = [](int index, int first, const std::vector<std::pair<uint32_t, int>> &codes, size_t frames) {
        test::BigEndianWriter w;
        w.u8(index).u16(first);
        test::BitWriter bits(w.data);
        for (const auto &[code, size] : codes)
            bits.put(code, size);
        std::vector<int16_t> out;
        int channels = 0;
        CHECK(!audio::decodeVima(w.data, frames, out, channels) && channels == 1);
        return out;
    };
    // At index 0 the step is 7: 0 is no change, 4 the step and an eighth of
    // it (0). At 1 it's 8: 5 is the step, a quarter and an eighth.
    CHECK((decoded(0, 100, {{0, 4}, {4, 4}, {5 | 8, 4}}, 3) == std::vector<int16_t>{100, 107, 96}));
    // Index 44 (step 494) is still of 4 bits, 45 (544) of 5, whose lowest is an eighth.
    CHECK((decoded(44, 0, {{4, 4}, {1, 5}}, 2) == std::vector<int16_t>{555, 555 + 68 + 34}));
    // 60 (2272) of 6 bits, 74 (8630) of 7; no further than 16 bits go.
    CHECK((decoded(60, 0, {{0x20 | 0x10, 6}}, 1) == std::vector<int16_t>{-(2272 + 71)}));
    CHECK((decoded(88, 32000, {{0x20, 7}, {0x40 | 0x3e, 7}}, 2) == std::vector<int16_t>{32767, -31227}));
    // All ones: the sample itself, whatever the sign.
    CHECK((decoded(0, 0, {{7, 4}, {0x8001, 16}, {15, 4}, {1234, 16}, {0, 4}}, 3) ==
           std::vector<int16_t>{-32767, 1234, 1234}));

    std::vector<int16_t> samples;
    for (int i = 0; i < 100; ++i)
        samples.push_back(int16_t(i * 321 - 16000));
    for (const int channels : {1, 2}) {
        const std::vector<uint8_t> data = test::makeVima(samples, channels);
        std::vector<int16_t> out{7};
        int read = 0;
        CHECK(!audio::decodeVima(data, samples.size() / size_t(channels), out, read) && read == channels);
        CHECK(out.size() == 101 && out[0] == 7 && std::equal(samples.begin(), samples.end(), out.begin() + 1));
        CHECK(audio::decodeVima({data.data(), 50}, 50, out, read));
        CHECK(audio::decodeVima({data.data(), 2}, 0, out, read));
        CHECK(audio::decodeVima(data, size_t(1) << 40, out, read));
    }
    std::vector<int16_t> out;
    int channels = 0;
    CHECK(audio::decodeVima(std::vector<uint8_t>{89, 0, 0, 0}, 1, out, channels));
}

std::shared_ptr<audio::ImuseMusic> music(const std::vector<int16_t> &samples, int channels,
                                         const std::vector<test::MadeUpJump> &jumps) {
    auto out = std::make_shared<audio::ImuseMusic>();
    CHECK(!out->load(test::makeImuse(samples, channels, jumps)));
    return out;
}

// What plays, read in pieces that don't line up with anything.
std::vector<int16_t> played(audio::ImuseStream &stream, size_t count) {
    std::vector<int16_t> out(count);
    size_t at = 0;
    while (at < count) {
        const int n = stream.read(out.data() + at, int(std::min<size_t>(62, count - at)));
        if (n <= 0)
            break;
        at += size_t(n);
    }
    out.resize(at);
    return out;
}

void testMusic() {
    std::vector<int16_t> samples;
    for (int i = 0; i < 660; ++i)
        samples.push_back(int16_t(i));
    // Stereo: 330 frames, round from 200 to 50 without a fade.
    const auto loop = music(samples, 2, {{200, 50, 0, 0}});
    CHECK(loop->rate() == 22050 && loop->channels() == 2 && loop->frames() == 330 && loop->blockCount() == 4);
    CHECK(loop->regions().size() == 1 && loop->regions()[0].start == 0 && loop->regions()[0].length == 330);
    CHECK(loop->jumps().size() == 1 && loop->jumps()[0].at == 200 && loop->jumps()[0].to == 50);
    audio::ImuseStream stream(loop);
    std::vector<int16_t> out = played(stream, 1000);
    CHECK(out.size() == 1000 && out[399] == 399 && out[400] == 100 && out[699] == 399 && out[700] == 100);
    // Told to play on, it passes the loop's end once, and ends.
    stream.setHook(audio::ImuseStream::kPlayOn);
    out = played(stream, 5000);
    CHECK(out.back() == 659 && stream.ended());

    // A fade of a quarter: what's behind the jump goes, what's after comes.
    std::vector<int16_t> levels(2000, 0);
    std::fill(levels.begin() + 1000, levels.end(), int16_t(8820));
    // 40 ms are 882 frames.
    audio::ImuseStream fading(music(levels, 1, {{1000, 0, 0, 40}}));
    out = played(fading, 1900);
    CHECK(out[999] == 0 && out[1000] == 8820 && out[1001] == 8810 && out[1441] == 4410 && out[1881] == 10);
    CHECK(out[1882] == 0 && out[1899] == 0);
    // No longer than there's music left.
    audio::ImuseStream cut(music(levels, 1, {{1990, 0, 0, 40}}));
    out = played(cut, 2010);
    CHECK(out[1990] == 8820 && out[1991] == 7938 && out[1999] == 882 && out[2000] == 0);

    // A jump with a number waits until it's asked for.
    const auto asked = music(samples, 1, {{100, 300, 5, 0}, {400, 0, 0, 0}});
    audio::ImuseStream waits(asked);
    out = played(waits, 401);
    CHECK(out[100] == 100 && out[399] == 399 && out[400] == 0);
    waits.setHook(5);
    out = played(waits, 200);
    CHECK(out[98] == 99 && out[99] == 300 && out[198] == 399 && out[199] == 0);
    waits.moveTo(650);
    CHECK(played(waits, 50).size() == 10 && waits.ended());
}

void testDamaged() {
    std::vector<int16_t> samples(500, 1000);
    const std::vector<uint8_t> file = test::makeImuse(samples, 2, {{200, 50, 0, 1}});
    audio::ImuseMusic bad;
    CHECK(bad.load({}) && bad.load({'M', 'C', 'M', 'P', 0, 1, 0, 0}));
    test::eachDamaged(file, 4000, [](const std::vector<uint8_t> &copy) {
        auto one = std::make_shared<audio::ImuseMusic>();
        if (one->load(copy))
            return;
        audio::ImuseStream stream(one);
        std::vector<int16_t> out(2000);
        stream.read(out.data(), 2000);
    });
}

} // namespace

static const test::Suite kSuite("common.unit.imuse",
                                {
                                    {"vima", [](const std::filesystem::path &) { testVima(); }},
                                    {"music", [](const std::filesystem::path &) { testMusic(); }},
                                    {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                });
