// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// QuickTime movies, their codecs and Macintosh pictures, all built here.

#include "common/bytes.h"
#include "image/image.h"
#include "video/pict.h"
#include "video/qtrle.h"
#include "video/quicktime.h"
#include "video/rpza.h"
#include "video/smc.h"
#include "video/svq1.h"
#include "video/svq1_tables.h"

#include "tests/support/big_endian_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using Writer = test::BigEndianWriter;
using Bytes = std::vector<uint8_t>;

Bytes atom(const char *name, const Bytes &contents) {
    return Writer().u32(uint32_t(contents.size() + 8)).tag(name).add(contents).data;
}

Bytes joined(const std::vector<Bytes> &parts) {
    Writer w;
    for (const Bytes &p : parts)
        w.add(p);
    return w.data;
}

/** An image description; with `colors` (three bytes each) as its palette. */
Bytes imageDescription(const char *codec, int width, int height, int depth, const Bytes &colors = {}) {
    Writer w;
    w.tag(codec).zeros(24).u16(width).u16(height).zeros(46).u16(depth);
    if (colors.empty()) {
        w.u16(0xffff);
    } else {
        w.u16(0).u32(0).u16(0).u16(int(colors.size() / 3) - 1);
        for (size_t i = 0; i < colors.size(); i += 3)
            w.u16(int(i / 3)).u16(colors[i] << 8).u16(colors[i + 1] << 8).u16(colors[i + 2] << 8);
    }
    return Writer().u32(uint32_t(w.data.size() + 4)).add(w.data).data;
}

Bytes soundDescription(const char *kind, int channels, int bits, int rate) {
    const Bytes rest = Writer().tag(kind).zeros(16).u16(channels).u16(bits).zeros(4).u16(rate).u16(0).data;
    return Writer().u32(uint32_t(rest.size() + 4)).add(rest).data;
}

struct TestTrack {
    uint32_t id = 1;
    const char *type = "vide";
    uint32_t timeScale = 100;
    Bytes description;
    std::vector<uint32_t> sizes; // of its samples, all in one chunk
    uint32_t sampleTime = 10;
    uint32_t chunk = 0; // where in the file
    Bytes edits;        // 'elst' after its version and count
    std::vector<uint32_t> keys;
    Bytes references; // 'tref'
};

Bytes trackAtom(const TestTrack &t) {
    const bool sound = std::string(t.type) == "soun";
    const uint32_t count = sound ? t.sizes.front() : uint32_t(t.sizes.size());
    Writer stsz;
    stsz.u32(0).u32(sound ? 1 : 0).u32(count);
    if (!sound)
        for (const uint32_t s : t.sizes)
            stsz.u32(s);
    std::vector<Bytes> tables = {
        atom("stsd", Writer().u32(0).u32(1).add(t.description).data),
        atom("stts", Writer().u32(0).u32(1).u32(count).u32(sound ? 1 : t.sampleTime).data),
        atom("stsz", stsz.data),
        atom("stsc", Writer().u32(0).u32(1).u32(1).u32(count).u32(1).data),
        atom("stco", Writer().u32(0).u32(1).u32(t.chunk).data),
    };
    if (!t.keys.empty()) {
        Writer stss;
        stss.u32(0).u32(uint32_t(t.keys.size()));
        for (const uint32_t k : t.keys)
            stss.u32(k);
        tables.push_back(atom("stss", stss.data));
    }
    std::vector<Bytes> parts = {atom("tkhd", Writer().u32(1).u32(0).u32(0).u32(t.id).zeros(68).data)};
    if (!t.edits.empty())
        parts.push_back(
            atom("edts", atom("elst", Writer().u32(0).u32(uint32_t(t.edits.size() / 12)).add(t.edits).data)));
    if (!t.references.empty())
        parts.push_back(atom("tref", t.references));
    parts.push_back(
        atom("mdia",
             joined({atom("mdhd", Writer().u32(0).u32(0).u32(0).u32(t.timeScale).u32(count * t.sampleTime).u32(0).data),
                     atom("hdlr", Writer().u32(0).tag("mhlr").tag(t.type).zeros(12).data),
                     atom("minf", joined({atom("hdlr", Writer().u32(0).tag("dhlr").tag("alis").zeros(12).data),
                                          atom("stbl", joined(tables))}))})));
    return atom("trak", joined(parts));
}

Bytes movieAtom(const std::vector<TestTrack> &tracks) {
    std::vector<Bytes> parts = {atom("mvhd", Writer().u32(0).u32(0).u32(0).u32(200).u32(400).zeros(80).data)};
    for (const TestTrack &t : tracks)
        parts.push_back(trackAtom(t));
    return atom("moov", joined(parts));
}

/** The header as a compressed one: in zlib's form, its data stored as it is. */
Bytes packed(const Bytes &moov) {
    Writer z;
    const int size = int(moov.size());
    z.u32(uint32_t(size)).u8(0x78).u8(0x01).u8(1).u8(size).u8(size >> 8).u8(~size).u8(~size >> 8).add(moov);
    return atom("moov", atom("cmov", joined({atom("dcom", Writer().tag("zlib").data), atom("cmvd", z.data)})));
}

void testMovie(const std::filesystem::path &tmp) {
    // Two raw pictures of 2 x 1 (6 bytes), then two stereo frames of sound.
    Writer media;
    media.add({1, 2, 3, 4, 5, 6}).add({7, 8, 9, 10, 11, 12}).u16(100).u16(-100).u16(200).u16(-200);
    const Bytes mdat = atom("mdat", media.data);
    TestTrack video;
    video.description = imageDescription("raw ", 2, 1, 24);
    video.sizes = {6, 6};
    video.chunk = 8;
    video.keys = {1};
    // A second of nothing, then the track from its second picture on, at half speed.
    video.edits = Writer().u32(200).u32(0xffffffff).u32(0x10000).u32(40).u32(10).u32(0x8000).data;
    video.references = joined({atom("imgt", Writer().u32(5).u32(2).data)});
    TestTrack sound;
    sound.id = 2;
    sound.type = "soun";
    sound.timeScale = 1000;
    sound.description = soundDescription("twos", 2, 16, 1000);
    sound.sizes = {2};
    sound.chunk = 20;

    const Bytes moov = movieAtom({video, sound});
    for (const Bytes &header : {moov, packed(moov)}) {
        test::writeFile(tmp / "a.mov", joined({mdat, header}));
        quicktime::Movie movie;
        CHECK(!movie.open(tmp / "a.mov"));
        CHECK(movie.timeScale() == 200 && movie.duration() == 400 && movie.tracks().size() == 2);
        const quicktime::Track *pictures = movie.first(tagBE('v', 'i', 'd', 'e'));
        const quicktime::Track *sounds = movie.first(tagBE('s', 'o', 'u', 'n'));
        CHECK(pictures && sounds && movie.track(2) == sounds && !movie.track(9));
        if (!pictures || !sounds)
            return;
        CHECK(pictures->samples.size() == 2 && pictures->samples[1].time == 10 && pictures->samples[1].offset == 14);
        CHECK(pictures->samples[0].key && !pictures->samples[1].key);
        CHECK(pictures->sampleAt(-1) == -1 && pictures->sampleAt(9) == 0 && pictures->sampleAt(500) == 1);
        const auto references = pictures->references.find(tagBE('i', 'm', 'g', 't'));
        CHECK(references != pictures->references.end() && references->second == std::vector<uint32_t>({5, 2}));
        // In the movie 200 units are a second, in the track 100; its second edit runs at half speed.
        CHECK(movie.trackTime(*pictures, 199) == -1 && movie.trackTime(*pictures, 200) == 10);
        CHECK(movie.trackTime(*pictures, 220) == 15 && movie.trackTime(*pictures, 240) == -1);
        quicktime::ImageDescription image;
        CHECK(image.parse(pictures->descriptions[0].data(), pictures->descriptions[0].size()));
        const auto decoder = quicktime::PictureDecoder::create(image);
        Bytes sample;
        CHECK(decoder && !movie.read(pictures->samples[1], sample) &&
              decoder->decode(sample.data(), uint32_t(sample.size())));
        CHECK(decoder && decoder->surface().pixels == Bytes({7, 8, 9, 255, 10, 11, 12, 255}));
        audio::Sound out;
        CHECK(!movie.readSound(*sounds, out));
        CHECK(out.rate == 1000 && out.channels == 2 && out.samples == std::vector<int16_t>({100, -100, 200, -200}));
    }
    // Sound as its edits lay it out: two frames of silence, then the track.
    sound.edits = Writer().u32(1).u32(0xffffffff).u32(0x10000).u32(1).u32(0).u32(0x10000).data;
    sound.description = soundDescription("twos", 2, 16, 400);
    test::writeFile(tmp / "b.mov", joined({mdat, movieAtom({sound})}));
    quicktime::Movie movie;
    audio::Sound out;
    CHECK(!movie.open(tmp / "b.mov") && !movie.readSound(movie.tracks()[0], out));
    CHECK(out.samples == std::vector<int16_t>({0, 0, 0, 0, 100, -100, 200, -200}));

    test::writeFile(tmp / "c.mov", joined({mdat, Bytes(moov.begin(), moov.end() - 40)}));
    CHECK(movie.open(tmp / "c.mov"));
    test::writeFile(tmp / "d.mov", Bytes(100));
    CHECK(movie.open(tmp / "d.mov") && movie.open(tmp / "none.mov"));
}

void testSmc() {
    smc::Decoder decoder(8, 8);
    const auto pixel = [&](int x, int y) { return int(decoder.surface().row(y)[x]); };
    // One colour; two colours; four; the pair before, by its number.
    const Bytes first = {0xe1, 0,  0,    0,                            //
                         0x60, 7,                                      //
                         0x80, 1,  2,    0x80, 0x01,                   //
                         0xa0, 10, 11,   12,   13,   0x1b, 0, 0, 0xe4, //
                         0x90, 0,  0xff, 0x00};
    CHECK(decoder.decode(first.data(), uint32_t(first.size())));
    CHECK(pixel(0, 0) == 7 && pixel(3, 3) == 7);
    CHECK(pixel(4, 0) == 2 && pixel(5, 0) == 1 && pixel(7, 3) == 2);
    CHECK(pixel(0, 4) == 10 && pixel(3, 4) == 13 && pixel(0, 7) == 13 && pixel(3, 7) == 10);
    CHECK(pixel(4, 4) == 2 && pixel(4, 7) == 1);
    // A block kept, one of sixteen colours, one of eight, and the last again.
    Bytes second = {0xe1, 0, 0, 0, 0x00, 0xe0};
    for (int i = 0; i < 16; ++i)
        second.push_back(uint8_t(20 + i));
    // Eight colours: pixels 0 to 7 the first eight, 8 to 15 the same backwards.
    const Bytes eight = {0xc0, 40, 41, 42, 43, 44, 45, 46, 47, 0x05, 0x3f, 0x97, 0x7a, 0xc6, 0x88};
    second.insert(second.end(), eight.begin(), eight.end());
    second.push_back(0x20);
    CHECK(decoder.decode(second.data(), uint32_t(second.size())));
    CHECK(pixel(0, 0) == 7 && pixel(4, 0) == 20 && pixel(7, 3) == 35);
    CHECK(pixel(0, 4) == 40 && pixel(1, 4) == 41 && pixel(3, 5) == 47);
    CHECK(pixel(4, 4) == pixel(0, 4) && pixel(7, 7) == pixel(3, 7));
    CHECK(decoder.decode(nullptr, 0) && !decoder.decode(second.data(), 12));
    // More blocks than the picture has.
    const Bytes over = {0xe1, 0, 0, 0, 0x64, 1};
    CHECK(!decoder.decode(over.data(), uint32_t(over.size())));
}

void testRpza() {
    rpza::Decoder decoder(8, 8);
    const auto is = [&](int x, int y, int r, int g, int b) {
        const uint8_t *p = decoder.surface().row(y) + x * 4;
        return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
    };
    Writer w;
    w.u32(0xe1000000);
    w.u8(0xa0).u16(0x7c00);                             // red
    w.u8(0xc0).u16(0x7fff).u16(0x0000).u32(0x1b000000); // black to white
    w.u8(0x80);                                         // kept
    for (int i = 0; i < 16; ++i)
        w.u16(i); // sixteen blues
    CHECK(decoder.decode(w.data.data(), uint32_t(w.data.size())));
    CHECK(is(0, 0, 255, 0, 0) && is(3, 3, 255, 0, 0));
    // 31 * 11 / 32 is 10, 31 * 21 / 32 is 20.
    CHECK(is(4, 0, 0, 0, 0) && is(5, 0, 82, 82, 82) && is(6, 0, 165, 165, 165) && is(7, 0, 255, 255, 255));
    CHECK(is(0, 4, 0, 0, 0) && is(5, 4, 0, 0, 8) && is(7, 7, 0, 0, 123));
    // Two colours without a code: the second's top bit says it has shades.
    const Bytes shades = Writer().u32(0xe1000000).u16(0x001f).u16(0x8000 | 0x03e0).u32(0xffffffff).data;
    CHECK(decoder.decode(shades.data(), uint32_t(shades.size())) && is(0, 0, 0, 0, 255));
    const Bytes cut = {0xe1, 0, 0, 0, 0xc0, 1};
    CHECK(!decoder.decode(cut.data(), uint32_t(cut.size())));
}

void testAnimation() {
    qtrle::Decoder decoder(4, 3, 24);
    const auto pixel = [&](int x, int y) { return int(decoder.surface().row(y)[x * 4]); };
    // Line 0 one pixel four times; 1 skips one, copies two; 2 skips two, then one more.
    const Bytes whole = {0, 0,    0, 0, 0, 0,                  //
                         1, 0xfc, 9, 9, 9, 0xff,               //
                         2, 2,    1, 1, 1, 2,    2, 2,   0xff, //
                         3, 0,    2, 1, 5, 5,    5, 0xff};
    CHECK(decoder.decode(whole.data(), uint32_t(whole.size())));
    CHECK(pixel(0, 0) == 9 && pixel(3, 0) == 9 && pixel(0, 1) == 0 && pixel(1, 1) == 1 && pixel(2, 1) == 2);
    CHECK(pixel(2, 2) == 0 && pixel(3, 2) == 5);
    // Only line 1 changes.
    const Bytes line = {0, 0, 0, 0, 0, 8, 0, 1, 0, 0, 0, 1, 0, 0, 1, 1, 8, 8, 8, 0xff};
    CHECK(decoder.decode(line.data(), uint32_t(line.size())) && pixel(0, 1) == 8 && pixel(1, 1) == 1);
    CHECK(decoder.decode(nullptr, 0));
    const Bytes wide = {0, 0, 0, 0, 0, 0, 1, 0x80, 9, 9, 9, 0xff};
    CHECK(!decoder.decode(wide.data(), uint32_t(wide.size())));
}

/** A Sorenson 1 frame, its bits written in order. */
struct Bits {
    Bytes data;
    int used = 0;

    Bits &put(uint32_t v, int n) {
        while (n-- > 0) {
            if (used++ % 8 == 0)
                data.push_back(0);
            data.back() = uint8_t(data.back() | ((v >> n) & 1) << (7 - (used - 1) % 8));
        }
        return *this;
    }
    Bits &put(const svq1::Code &c) { return put(c.bits, c.length); }
    /** A 16x16 block of one shade. */
    Bits &flat(int shade) { return put(0, 1).put(svq1::kIntraStageCodes[5][1]).put(svq1::kIntraMeanCodes[shade]); }
};

Bits intraHeader(uint32_t code, int width, int height) {
    Bits b;
    b.put(code, 22).put(0, 8).put(0, 2);
    if (code == 0x40)
        b.put(1, 8).put('x', 8); // a text of one letter
    b.put(0, 5).put(7, 3).put(uint32_t(width), 12).put(uint32_t(height), 12).put(0, 2);
    return b;
}

void testSorenson() {
    // Two blocks across: one shade; and halved five times down to 4 x 2, with two vectors.
    const auto picture = [](uint32_t code) {
        Bits b = intraHeader(code, 32, 16);
        b.flat(100);
        for (int level = 5; level > 0; --level) {
            b.put(1, 1); // this level's first part is halved again
            if (level < 5)
                b.put(0, 1).put(svq1::kIntraStageCodes[level][1]).put(svq1::kIntraMeanCodes[50]);
        }
        b.put(svq1::kIntraStageCodes[0][3]).put(svq1::kIntraMeanCodes[61]).put(4, 4).put(14, 4);
        b.put(svq1::kIntraStageCodes[0][1]).put(svq1::kIntraMeanCodes[70]);
        b.flat(128).flat(128);
        return b.data;
    };
    Bytes plain = picture(0x20);
    svq1::Decoder decoder(32, 16);
    CHECK(decoder.decode(plain.data(), uint32_t(plain.size())));
    const Bytes luma = decoder.plane(0);
    CHECK(luma.size() == 32 * 16 && luma[0] == 100 && luma[15] == 100 && luma[8 * 32 + 16] == 50);
    for (size_t i = 0; i < 8; ++i) {
        const int want = 61 + svq1::kIntraVectors0[4 * 8 + i] + svq1::kIntraVectors0[(16 + 14) * 8 + i];
        CHECK(luma[(i / 4) * 32 + 16 + i % 4] == std::clamp(want, 0, 255));
    }
    CHECK(luma[2 * 32 + 16] == 70 && decoder.plane(1).size() == 8 * 4);
    const uint8_t grey = decoder.surface().row(0)[0]; // luma 100 of 16 to 235
    CHECK(grey == 98 && decoder.surface().row(0)[1] == grey && decoder.surface().row(0)[3] == 255);

    // The same behind a text, its first words scrambled.
    Bytes scrambled = picture(0x40);
    scrambled.resize(std::max<size_t>(scrambled.size(), 40));
    for (size_t i = 0; i < 4; ++i) {
        const uint32_t v = readBE32(&scrambled[4 + i * 4]) ^ readBE32(&scrambled[4 + (7 - i) * 4]);
        writeBE32(&scrambled[4 + i * 4], v << 16 | v >> 16);
    }
    svq1::Decoder other(32, 16);
    CHECK(other.decode(scrambled.data(), uint32_t(scrambled.size())) && other.plane(0) == luma);

    // An inter frame: a block kept; one moved half a pixel left, a shade lighter.
    Bits inter;
    inter.put(0x20, 22).put(1, 8).put(1, 2).put(0, 2);
    inter.put(svq1::kBlockCodes[3]);
    inter.put(svq1::kBlockCodes[0]).put(svq1::kMotionCodes[32 - 1]).put(svq1::kMotionCodes[32]);
    inter.put(0, 1).put(svq1::kInterStageCodes[5][1]).put(svq1::kInterMeanCodes[256 + 5]);
    inter.put(svq1::kBlockCodes[3]).put(svq1::kBlockCodes[3]);
    CHECK(decoder.decode(inter.data.data(), uint32_t(inter.data.size())));
    const Bytes moved = decoder.plane(0);
    CHECK(moved[0] == 100 && moved[16] == (luma[15] + luma[16] + 1) / 2 + 5);
    CHECK(moved[31] == (luma[30] + luma[31] + 1) / 2 + 5);

    CHECK(decoder.decode(nullptr, 0) && decoder.plane(0) == moved);
    svq1::Decoder fresh(32, 16);
    CHECK(!fresh.decode(inter.data.data(), uint32_t(inter.data.size()))); // nothing to start from
    CHECK(!fresh.decode(plain.data(), 12) && !fresh.decode(Bytes(40).data(), 40));
}

void testPict() {
    // 512 bytes for the program, a size, the frame (2 high, 9 wide), the version, a header.
    const auto start = [] {
        Writer w;
        w.zeros(512).u16(0).u16(10).u16(20).u16(12).u16(29).u16(0x0011).u16(0x02ff).u16(0x0c00).zeros(24);
        w.u16(0x0001).u16(10).zeros(8);
        return w;
    };
    const auto pixelMap = [](Writer &w, int rowBytes, int packing, int bits, int parts) {
        w.u16(0x8000 | rowBytes).u16(0).u16(0).u16(2).u16(9).u16(0).u16(packing).u32(0).u32(0).u32(0).u16(0);
        w.u16(bits).u16(parts).u16(8).zeros(12);
    };
    const auto places = [](Writer &w) { w.u16(0).u16(0).u16(2).u16(9).u16(10).u16(20).u16(12).u16(29).u16(0); };
    Writer indexed = start();
    indexed.u16(0x0098);
    pixelMap(indexed, 10, 0, 8, 1);
    indexed.zeros(6).u16(1).u16(0).zeros(6).u16(5).u16(0xff00).u16(0x8000).u16(0x0100);
    places(indexed);
    indexed.add({2, 0xf7, 5}).add({6, 1, 5, 0, 0xf9, 5, 0}); // ten 5s; 5 0, then eight 5s
    indexed.u8(0).u16(0x00ff);
    image::Image out;
    CHECK(pict::isPict(indexed.data) && !pict::decode(indexed.data, out));
    CHECK(out.w == 9 && out.h == 2 && out.pixel(8, 0)[0] == 255 && out.pixel(8, 0)[1] == 128 &&
          out.pixel(8, 0)[2] == 1);
    CHECK(out.pixel(1, 1)[0] == 0 && out.pixel(2, 1)[0] == 255);

    Writer words = start();
    words.u16(0x009a).u32(255);
    pixelMap(words, 18, 3, 16, 3);
    places(words);
    words.add({3, 0xf8, 0x7c, 0x00}).add({3, 0xf8, 0x00, 0x1f}).u16(0x00ff);
    CHECK(!pict::decode(words.data, out) && out.pixel(0, 0)[0] == 255 && out.pixel(8, 1)[2] == 255 &&
          out.pixel(8, 1)[0] == 0);

    Writer planes = start();
    planes.u16(0x009a).u32(255);
    pixelMap(planes, 36, 4, 32, 3);
    places(planes);
    for (int row = 0; row < 2; ++row)
        planes.add({6, 0xf8, 1, 0xf8, 2, 0xf8, uint8_t(3 + row)});
    planes.u16(0x00ff);
    CHECK(!pict::decode(planes.data, out) && out.pixel(4, 1)[0] == 1 && out.pixel(4, 1)[1] == 2 &&
          out.pixel(4, 1)[2] == 4);

    // Four parts to a pixel: the first is alpha to one who asks for it.
    Writer alpha = start();
    alpha.u16(0x009a).u32(255);
    pixelMap(alpha, 36, 4, 32, 4);
    places(alpha);
    for (int row = 0; row < 2; ++row)
        alpha.add({8, 0xf8, uint8_t(9 + row), 0xf8, 1, 0xf8, 2, 0xf8, 3});
    alpha.u16(0x00ff);
    CHECK(!pict::decode(alpha.data, out) && out.pixel(4, 1)[0] == 1 && out.pixel(4, 1)[3] == 255);
    CHECK(!pict::decode(alpha.data, out, pict::Alpha::kKeep) && out.pixel(4, 0)[3] == 9 && out.pixel(4, 1)[3] == 10 &&
          out.pixel(4, 1)[2] == 3);

    // A picture of one of QuickTime's codecs, two pixels to the right.
    Writer quick = start();
    Writer inner;
    inner.u16(0).zeros(24).u32(22u << 16).u32(10u << 16).u32(0x40000000).u32(0).zeros(8).u16(0).zeros(8).u32(0).u32(0);
    inner.add(imageDescription("raw ", 2, 1, 24)).add({1, 2, 3, 4, 5, 6});
    quick.u16(0x8200).u32(uint32_t(inner.data.size())).add(inner.data).u16(0x0028);
    CHECK(!pict::decode(quick.data, out) && out.pixel(2, 0)[0] == 1 && out.pixel(3, 0)[2] == 6 &&
          out.pixel(4, 0)[0] == 255);

    words.data.resize(words.data.size() - 6);
    CHECK(pict::decode(words.data, out) && pict::decode(Bytes(600), out));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.quicktime",
                                        {
                                            {"movies", testMovie},
                                            {"Apple Graphics", [](const std::filesystem::path &) { testSmc(); }},
                                            {"Apple Video", [](const std::filesystem::path &) { testRpza(); }},
                                            {"Animation", [](const std::filesystem::path &) { testAnimation(); }},
                                            {"Sorenson Video 1", [](const std::filesystem::path &) { testSorenson(); }},
                                            {"Macintosh pictures", [](const std::filesystem::path &) { testPict(); }},
                                        });
