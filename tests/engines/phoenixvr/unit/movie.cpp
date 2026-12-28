// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: a movie played by the clock to its end, and
// drawn in the middle of the screen.

#include "engines/phoenixvr/game/movie.h"

#include "tests/support/test.h"

#include <algorithm>
#include <fstream>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

void put32(std::vector<uint8_t> &out, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<uint8_t>(v >> (i * 8)));
}

void chunk(std::vector<uint8_t> &out, const char *tag, const std::vector<uint8_t> &data) {
    out.insert(out.end(), tag, tag + 4);
    put32(out, static_cast<uint32_t>(data.size()));
    out.insert(out.end(), data.begin(), data.end());
    if (data.size() & 1)
        out.push_back(0);
}

std::vector<uint8_t> list(const char *kind, const std::vector<uint8_t> &body) {
    std::vector<uint8_t> data(kind, kind + 4);
    data.insert(data.end(), body.begin(), body.end());
    std::vector<uint8_t> out;
    chunk(out, "LIST", data);
    return out;
}

// A 16 x 16 movie of `frames` frames at 25 a second, no sound, its frames
// holding no picture: each keeps the one before, black.
std::vector<uint8_t> movie(int frames) {
    std::vector<uint8_t> rate;
    put32(rate, 0);
    put32(rate, 0x41c80000); // 25.0f
    std::vector<uint8_t> info;
    chunk(info, "std_", rate);
    std::vector<uint8_t> head = list("HNFO", info);
    std::vector<uint8_t> vtrk(68, 0);
    vtrk[28] = 16;
    vtrk[32] = 16;
    std::vector<uint8_t> vt;
    chunk(vt, "vtrk", vtrk);
    const std::vector<uint8_t> trk = list("TRK_", list("VTRK", vt));
    head.insert(head.end(), trk.begin(), trk.end());
    std::vector<uint8_t> movi;
    for (int f = 0; f < frames; f++) {
        const std::vector<uint8_t> fram = list("FRAM", {});
        movi.insert(movi.end(), fram.begin(), fram.end());
    }
    std::vector<uint8_t> body = {'4', 'X', 'M', 'V'};
    const std::vector<uint8_t> h = list("HEAD", head);
    const std::vector<uint8_t> m = list("MOVI", movi);
    body.insert(body.end(), h.begin(), h.end());
    body.insert(body.end(), m.begin(), m.end());
    std::vector<uint8_t> riff;
    chunk(riff, "RIFF", body);
    return riff;
}

void testPlay(const std::filesystem::path &tmp) {
    const std::vector<uint8_t> bytes = movie(5);
    std::ofstream(tmp / "m.4xm", std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    Movie m;
    CHECK(!m.open(tmp / "m.4xm"));
    CHECK(m.decoder().framesDecoded() == 1);
    m.start(nullptr);
    CHECK(m.step(0) && m.decoder().framesDecoded() == 1);
    CHECK(m.step(0.1) && m.decoder().framesDecoded() == 3); // 25 a second
    CHECK(!m.step(0.2) && m.decoder().endOfVideo());
    Surface screen;
    screen.create(40, 20, PixelFormat::kRGBA32);
    std::fill(screen.pixels.begin(), screen.pixels.end(), uint8_t(255));
    m.draw(screen);
    // Black all over; the movie's own, opaque, from (12, 2).
    CHECK(screen.pixels[0] == 0 && screen.pixels[3] == 0 && screen.row(2)[12 * 4 + 3] == 255);
    CHECK(screen.row(2)[11 * 4 + 3] == 0 && screen.row(1)[12 * 4 + 3] == 0 && screen.row(17)[27 * 4 + 3] == 255);
    CHECK(screen.row(17)[28 * 4 + 3] == 0 && screen.row(2)[12 * 4] == 0);
    Surface small;
    small.create(8, 8, PixelFormat::kRGBA32); // the movie cut to it
    m.draw(small);
    CHECK(small.pixels[3] == 255 && small.row(7)[7 * 4 + 3] == 255);
    Movie none;
    CHECK(none.open(tmp / "none.4xm"));
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.movie",
                                        {
                                            {"play", [](const std::filesystem::path &tmp) { testPlay(tmp); }},
                                        });
