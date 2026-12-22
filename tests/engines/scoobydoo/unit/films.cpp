// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: a film's frames and sound, from a film of
// two pixels built here.
//
//   reluva-tests scoobydoo.unit.films

#include "engines/scoobydoo/formats/films.h"

#include "tests/support/test.h"

#include <string>

using namespace reluva;
using namespace reluva::scoobydoo;

namespace {

namespace stdfs = std::filesystem;

struct Writer {
    std::vector<uint8_t> out;

    void u16(uint32_t v) {
        out.push_back(uint8_t(v >> 8));
        out.push_back(uint8_t(v));
    }
    void u32(uint32_t v) {
        u16(v >> 16);
        u16(v & 0xffff);
    }
    void add(const std::vector<uint8_t> &b) { out.insert(out.end(), b.begin(), b.end()); }
    // A chunk: its mark, kind and size, then its bytes.
    void chunk(uint16_t kind, const std::vector<uint8_t> &b) {
        u16(0xf789);
        u16(kind);
        u32(uint32_t(b.size()));
        add(b);
    }
};

// Bytes packed as the pictures are, all of them literals.
std::vector<uint8_t> packed(const std::vector<uint8_t> &b) {
    std::vector<uint8_t> out = {uint8_t(17 + b.size())};
    out.insert(out.end(), b.begin(), b.end());
    out.insert(out.end(), {0x11, 0, 0});
    return out;
}

// A frame's chunk: its packed size and size, `skip` bytes, its packed
// bytes, and padding to 4.
std::vector<uint8_t> frame(const std::vector<uint8_t> &unpacked, size_t skip) {
    const std::vector<uint8_t> p = packed(unpacked);
    Writer w;
    w.u32(uint32_t(p.size()));
    w.u32(uint32_t(unpacked.size()));
    w.out.resize(w.out.size() + skip);
    w.add(p);
    w.out.resize((w.out.size() + 3) & ~size_t(3));
    return w.out;
}

std::vector<uint8_t> u32s(std::initializer_list<uint32_t> values) {
    Writer w;
    for (uint32_t v : values)
        w.u32(v);
    return w.out;
}

FilmInfo twoPixels() {
    FilmInfo info;
    info.bottom = 1;
    info.right = 2;
    info.tracks = {kFilmTrackUsed | kFilmTrack16Bit | 1, 0, 0, 0};
    return info;
}

// The whole frame, red and green; a second of sound from frame 1; the
// time 100 shown; the second pixel changed to blue; a time alone; 200
// shown; the end.
std::vector<uint8_t> twoPixelFilm() {
    Writer w;
    w.chunk(10, frame({0, 255, 0, 0, 0, 0, 255, 0}, 0));
    std::vector<uint8_t> sound = u32s({4, 0, 1});
    sound.insert(sound.end(), {0x12, 0x34, 0xff, 0xfe});
    w.chunk(2, sound);
    w.chunk(6, u32s({100}));
    // Skip the first pixel, then the second as one colour.
    w.chunk(11, frame({0, 4, 0xff, 0xfc, 0, 0, 0, 255}, 80));
    w.chunk(3, u32s({0}));
    w.chunk(8, u32s({150}));
    w.chunk(6, u32s({200}));
    w.chunk(7, {});
    return w.out;
}

void testFrames(const stdfs::path &) {
    FilmDecoder film;
    CHECK(!film.open(twoPixels(), twoPixelFilm()));
    bool shown = false;
    image::Image picture;
    CHECK(!film.next(shown) && shown && film.time() == 100);
    film.picture(picture);
    CHECK(picture.w == 2 && picture.h == 1);
    CHECK(picture.rgba == std::vector<uint8_t>({255, 0, 0, 255, 0, 255, 0, 255}));
    CHECK(!film.next(shown) && shown && film.time() == 200);
    film.picture(picture);
    CHECK(picture.rgba == std::vector<uint8_t>({255, 0, 0, 255, 0, 0, 255, 255}));
    CHECK(!film.next(shown) && !shown);

    // A chunk of a kind not known, and changes past the frame.
    Writer w;
    w.chunk(5, {});
    CHECK(!film.open(twoPixels(), w.out));
    CHECK(film.next(shown));
    w = {};
    w.chunk(11, frame({0, 8, 0xff, 0xfc, 0, 0, 0, 255}, 80));
    CHECK(!film.open(twoPixels(), w.out));
    CHECK(film.next(shown));
}

void testSound(const stdfs::path &) {
    SoundBytesTable table{};
    audio::Sound sound;
    CHECK(!decodeFilmSound(twoPixels(), twoPixelFilm(), table, sound));
    // Its two samples, big-endian, from frame 1's time: 100 ms in.
    CHECK(sound.rate == 22050 && sound.channels == 2 && sound.frames() == 2205 + 2);
    if (sound.frames() == 2207) {
        CHECK(sound.samples[0] == 0 && sound.samples[2 * 2205 - 1] == 0);
        CHECK(sound.samples[2 * 2205] == 0x1234 && sound.samples[2 * 2205 + 1] == 0x1234);
        CHECK(sound.samples[2 * 2206] == -2);
    }
    // Each track at its own share: track 0, the only one, at half and at none.
    CHECK(!decodeFilmSound(twoPixels(), twoPixelFilm(), table, sound, {0.5, 1.0, 1.0, 1.0}));
    if (sound.frames() == 2207)
        CHECK(sound.samples[2 * 2205] == 0x091a && sound.samples[2 * 2206] == -1);
    CHECK(!decodeFilmSound(twoPixels(), twoPixelFilm(), table, sound, {0.0, 1.0, 1.0, 1.0}));
    if (sound.frames() == 2207)
        CHECK(sound.samples[2 * 2205] == 0 && sound.samples[2 * 2206] == 0);
    // A track's first chunk must say where it starts.
    Writer w;
    w.chunk(2, u32s({0, 0, 0xffffffff}));
    w.chunk(7, {});
    CHECK(decodeFilmSound(twoPixels(), w.out, table, sound));
    FilmInfo eightBit = twoPixels();
    eightBit.tracks[0] = kFilmTrackUsed | 1;
    CHECK(decodeFilmSound(eightBit, twoPixelFilm(), table, sound));
}

} // namespace

static const reluva::test::Suite kSuite("scoobydoo.unit.films",
                                        {
                                            {"frames", [](const stdfs::path &tmp) { testFrames(tmp); }},
                                            {"sound", [](const stdfs::path &tmp) { testSound(tmp); }},
                                        });
