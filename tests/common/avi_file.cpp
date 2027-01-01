// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Video for Windows' files (AVIFIL32.dll): a film's streams read, and its
// frames got decoded.
//
//   reluva-tests common.unit.avi_file

#include "emulation/x86/avi_file.h"

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "tests/common/com_program.h"
#include "tests/common/three_colour_movie.h"
#include "tests/support/test.h"
#include "video/avi.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using avi::fourcc;
using Bytes = std::vector<uint8_t>;

constexpr uint32_t kVideo = fourcc("vids");
constexpr uint32_t kSound = fourcc("auds");
constexpr uint32_t kNoData = 0x80044073u;
constexpr uint32_t kBufferTooSmall = 0x80044074u;

void put32(Bytes &b, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        b.push_back(uint8_t(v >> (8 * i)));
}
Bytes words(const std::vector<uint32_t> &values) {
    Bytes b;
    for (const uint32_t v : values)
        put32(b, v);
    return b;
}
Bytes chunk(const char *code, const Bytes &data) {
    Bytes b(code, code + 4);
    put32(b, uint32_t(data.size()));
    b.insert(b.end(), data.begin(), data.end());
    if (data.size() & 1)
        b.push_back(0);
    return b;
}
Bytes list(const char *type, const std::vector<Bytes> &parts, const char *code = "LIST") {
    Bytes b(type, type + 4);
    for (const Bytes &part : parts)
        b.insert(b.end(), part.begin(), part.end());
    return chunk(code, b);
}
Bytes text(const std::string &s) {
    return {s.begin(), s.end()};
}

// 4 by 4 in Microsoft Video 1 of 16 bits, 15 a second: red, nothing new,
// green, a dropped one, and blue, the first and third key frames; with 8
// bytes of sound in chunks of 3, 0 and 5 (samples of 2). The pictures'
// header ends with their frame, in short numbers or in long ones.
Bytes film(bool longFrame = false) {
    const uint32_t cram = fourcc("CRAM");
    std::vector<uint32_t> header{kVideo, cram, 0, 7 | 9u << 16, 1, 2, 30, 0, 5, 100, 5000, 0};
    for (const uint32_t v : longFrame ? std::vector<uint32_t>{0, 0, 4, 4} : std::vector<uint32_t>{0, 4u | 4u << 16})
        header.push_back(v);
    const Bytes picture = words(header);
    const Bytes sound = words({kSound, 0, 0, 0, 0, 1, 11025, 0, 4, 0, 0, 2, 0, 0});
    const auto entry = [](const char(&code)[5], bool key) { return words({fourcc(code), key ? 0x10u : 0u, 0, 0}); };
    Bytes index;
    for (const Bytes &each : {entry("00dc", true), entry("01wb", true), entry("00dc", false), entry("01wb", true),
                              entry("00dc", true), entry("00dc", false), entry("01wb", true), entry("00dc", false)})
        index.insert(index.end(), each.begin(), each.end());
    return list("AVI ",
                {list("hdrl", {chunk("avih", words({66667, 5000, 0, 0x910, 5, 0, 2, 200, 4, 4, 0, 0, 0, 0})),
                               list("strl", {chunk("strh", picture),
                                             chunk("strf", words({40, 4, 4, 16u << 16 | 1, cram, 0, 0, 0, 0, 0})),
                                             chunk("strd", {1, 2, 3}), chunk("strn", text("Pictures"))}),
                               list("strl", {chunk("strh", sound),
                                             chunk("strf", words({1 | 1u << 16, 11025, 22050, 2 | 16u << 16}))})}),
                 list("INFO", {chunk("INAM", text("A film"))}),
                 list("movi", {chunk("00dc", {0x00, 0xfc}), chunk("01wb", {0, 1, 2}), chunk("00dc", {0x01, 0x84}),
                               list("rec ", {chunk("01wb", {}), chunk("00dc", {0xe0, 0x83})}), chunk("00dc", {}),
                               chunk("01wb", {3, 4, 5, 6, 7}), chunk("00dc", {0x1f, 0x80})}),
                 chunk("idx1", index)},
                "RIFF");
}

struct Program : test::ComProgram {
    x86::AviFile files{process};
    std::filesystem::path folder;
    uint32_t out = memory(4);

    explicit Program(const std::filesystem::path &tmp) : folder(tmp) {
        std::filesystem::create_directories(tmp);
        process.mapPath = [tmp](const std::string &path, bool) {
            return std::optional(tmp / path.substr(path.find_last_of('\\') + 1));
        };
    }
    void save(const std::string &name, const Bytes &data) const {
        std::ofstream(folder / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
    }
    uint32_t avi(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("AVIFIL32.dll", name), args, r));
        return r;
    }
    uint32_t string(const std::string &s) {
        const uint32_t at = memory(uint32_t(s.size()) + 1);
        for (uint32_t i = 0; i < s.size(); ++i)
            cpu.write8(at + i, uint8_t(s[i]));
        return at;
    }
    uint32_t open(const std::string &name) {
        CHECK(avi("AVIFileOpenA", {out, string(name), 0x20 /* OF_SHARE_DENY_WRITE */, 0}) == 0);
        return cpu.read32(out);
    }
    uint32_t stream(uint32_t file, uint32_t type, uint32_t which = 0) {
        CHECK(avi("AVIFileGetStream", {file, out, type, which}) == 0);
        return cpu.read32(out);
    }
};

void testStreams(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.save("film.avi", film());
    p.avi("AVIFileInit", {});
    const uint32_t file = p.open("C:\\FILMS\\film.avi");
    const uint32_t info = p.memory(204);
    CHECK(p.avi("AVIFileInfoA", {file, info, 108}) == 0);
    CHECK(p.cpu.read32(info + 12) == 2 && p.cpu.read32(info + 20) == 4 && p.cpu.read32(info + 32) == 30);
    CHECK(p.cpu.read32(info + 36) == 5 && p.cpu.read8(info + 44) == 'A');

    const uint32_t video = p.stream(file, kVideo);
    const uint32_t sound = p.stream(file, 0, 1);
    CHECK(p.avi("AVIFileGetStream", {file, p.out, kVideo, 1}) == kNoData && p.cpu.read32(p.out) == 0);
    CHECK(p.avi("AVIStreamInfoW", {video, info, 204}) == 0);
    CHECK(p.cpu.read32(info) == kVideo && p.cpu.read32(info + 4) == fourcc("CRAM") && p.cpu.read16(info + 16) == 7);
    CHECK(p.cpu.read32(info + 20) == 2 && p.cpu.read32(info + 32) == 5 && p.cpu.read32(info + 60) == 4);
    CHECK(p.cpu.read16(info + 76) == 'P' && p.cpu.read16(info + 78) == 'i');
    CHECK(p.avi("AVIStreamInfoA", {sound, info, 140}) == 0 && p.cpu.read32(info) == kSound);
    CHECK(p.cpu.read32(info + 48) == 2);
    // The file may go first.
    CHECK(p.avi("AVIFileRelease", {file}) == 0);
    CHECK(p.avi("AVIStreamLength", {video}) == 5 && p.avi("AVIStreamStart", {video}) == 0);
    CHECK(p.avi("AVIStreamLength", {sound}) == 4 && int32_t(p.avi("AVIStreamLength", {0})) == -1);
    CHECK(p.avi("AVIStreamTimeToSample", {video, 66}) == 0 && p.avi("AVIStreamTimeToSample", {video, 67}) == 1);
    CHECK(p.avi("AVIStreamSampleToTime", {video, 1}) == 67 && p.avi("AVIStreamSampleToTime", {video, 3}) == 200);

    // The format, by its size first; and the header's own data.
    const uint32_t size = p.memory(4);
    CHECK(p.avi("AVIStreamReadFormat", {video, 0, 0, size}) == 0 && p.cpu.read32(size) == 40);
    CHECK(p.avi("AVIStreamReadFormat", {video, 0, info, size}) == 0 && p.cpu.read32(info + 4) == 4);
    CHECK(p.avi("AVIStreamReadData", {video, fourcc("strd"), info, size}) == 0 && p.cpu.read32(size) == 3);
    CHECK(p.cpu.read8(info + 2) == 3 && p.avi("AVIStreamReadData", {video, fourcc("abcd"), info, size}) == kNoData);

    // Samples: a frame at a time, and sound across chunks.
    const uint32_t buffer = p.memory(64);
    const uint32_t bytes = p.memory(8);
    const auto read = [&](uint32_t from, uint32_t first, uint32_t count, uint32_t to, uint32_t room) {
        return p.avi("AVIStreamRead", {from, first, count, to, room, bytes, bytes + 4});
    };
    const auto got = [&](uint32_t b, uint32_t n) { return p.cpu.read32(bytes) == b && p.cpu.read32(bytes + 4) == n; };
    CHECK(read(video, 2, 3, buffer, 64) == 0 && got(2, 1) && p.cpu.read8(buffer) == 0xe0);
    CHECK(read(video, 3, 1, buffer, 64) == 0 && got(0, 1));
    CHECK(read(video, 0, 1, buffer, 1) == kBufferTooSmall);
    CHECK(read(sound, 1, 3, 0, 0) == 0 && got(6, 3));
    CHECK(read(sound, 1, 3, buffer, 5) == 0 && got(4, 2) && p.cpu.read32(buffer) == 0x05040302);
    CHECK(read(sound, 0, uint32_t(-1), buffer, 64) == 0 && got(2, 1));
    CHECK(read(sound, 1, uint32_t(-1), buffer, 64) == 0 && got(6, 3));
    CHECK(read(sound, 4, 8, buffer, 64) == 0 && got(0, 0));
    CHECK(read(sound, 0, 1, buffer, 1) == kBufferTooSmall);

    const auto find = [&](uint32_t from, uint32_t flags) {
        return int32_t(p.avi("AVIStreamFindSample", {video, from, flags}));
    };
    CHECK(find(1, 0x11) == 2 && find(1, 0x14) == 0 && find(4, 0x14) == 2 && find(3, 0x11) == -1); // key frames
    CHECK(find(3, 0x21) == 4 && find(3, 0x24) == 2 && find(4, 0x28) == 0);                        // ones not empty

    // Nothing's written.
    CHECK(int32_t(p.avi("AVIStreamWrite", {video, 0, 1, buffer, 2, 0, 0, 0})) < 0);
    CHECK(p.avi("AVIStreamRelease", {video}) == 0 && p.avi("AVIStreamRelease", {sound}) == 0);
    p.avi("AVIFileExit", {});
}

// A stream's header of 64 bytes, its frame in long numbers, as LEGO Chess' films have.
void testLongHeaders(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.save("long.avi", film(true));
    p.avi("AVIFileInit", {});
    const uint32_t video = p.stream(p.open("C:\\long.avi"), kVideo);
    const uint32_t info = p.memory(140);
    CHECK(p.avi("AVIStreamInfoA", {video, info, 140}) == 0);
    CHECK(p.cpu.read32(info + 40) == 100 && p.cpu.read32(info + 44) == 5000); // the buffer, the quality
    for (uint32_t i = 0; i < 4; ++i)
        CHECK(p.cpu.read32(info + 52 + 4 * i) == (i < 2 ? 0u : 4u));
}

void testOpening(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.save("film.avi", film());
    p.save("not.avi", {'R', 'I', 'F', 'F', 4, 0, 0, 0, 'X', 'X', 'X', 'X'});
    p.save("sound.wav",
           list("WAVE", {chunk("fmt ", words({1 | 1u << 16, 8000, 8000, 1 | 8u << 16})), chunk("data", {9, 8, 7})},
                "RIFF"));
    p.save("three.avi", test::threeColourMovie());
    Bytes shorter = film();
    CHECK(shorter.size() > 400);
    shorter.resize(shorter.size() - 100);
    p.save("cut.avi", shorter);
    CHECK(p.avi("AVIFileOpenA", {p.out, p.string("none.avi"), 0, 0}) == 0x8004406fu && p.cpu.read32(p.out) == 0);
    CHECK(p.avi("AVIFileOpenA", {p.out, p.string("not.avi"), 0, 0}) == 0x80044066u);
    CHECK(int32_t(p.avi("AVIFileOpenA", {p.out, p.string("new.avi"), 0x1001, 0})) < 0);
    CHECK(!std::filesystem::exists(tmp / "new.avi"));

    const uint32_t wide = p.memory(32);
    for (uint32_t i = 0; i < 9; ++i)
        p.cpu.write16(wide + 2 * i, uint16_t("sound.wav"[i]));
    CHECK(p.avi("AVIStreamOpenFromFileW", {p.out, wide, kSound, 0, 0, 0}) == 0);
    const uint32_t wave = p.cpu.read32(p.out);
    CHECK(p.avi("AVIStreamLength", {wave}) == 3 && p.avi("AVIStreamSampleToTime", {wave, 8}) == 1);

    // Its rate left out of the stream's header, as this one's is.
    CHECK(p.avi("AVIStreamOpenFromFileA", {p.out, p.string("three.avi"), kVideo, 0, 0, 0}) == 0);
    const uint32_t three = p.cpu.read32(p.out);
    CHECK(p.avi("AVIStreamTimeToSample", {three, 250}) == 2);
    CHECK(p.avi("AVIFileOpenA", {p.out, p.string("cut.avi"), 0, 0}) == 0);

    // A file of streams from two.
    const uint32_t both = p.memory(8);
    p.cpu.write32(both, three);
    p.cpu.write32(both + 4, wave);
    CHECK(p.avi("AVIMakeFileFromStreams", {p.out, 2, both}) == 0);
    CHECK(p.avi("AVIStreamLength", {p.stream(p.cpu.read32(p.out), kSound)}) == 3);
    CHECK(p.interfaceOf(three) == "IAVIStream");
}

void testFrames(const std::filesystem::path &tmp) {
    Program p(tmp);
    p.save("film.avi", film());
    CHECK(p.avi("AVIStreamOpenFromFileA", {p.out, p.string("film.avi"), kVideo, 0, 0, 0}) == 0);
    const uint32_t video = p.cpu.read32(p.out);
    uint32_t get = p.avi("AVIStreamGetFrameOpen", {video, 0});
    CHECK(get != 0);
    const auto colour = [&](uint32_t frame) {
        const uint32_t dib = p.avi("AVIStreamGetFrame", {get, frame});
        return dib ? p.cpu.read32(dib + p.cpu.read32(dib)) & 0xffffff : 0xffffffffu;
    };
    CHECK(colour(1) == 0xf80000 && colour(3) == 0x00f800 && colour(4) == 0x0000f8);
    CHECK(colour(1) == 0xf80000 && colour(2) == 0x00f800 && colour(0) == 0xf80000);
    CHECK(colour(5) == 0xffffffffu && colour(uint32_t(-1)) == 0xffffffffu);
    CHECK(p.avi("AVIStreamRelease", {video}) == 0 && colour(4) == 0x0000f8); // it holds the stream
    CHECK(p.avi("AVIStreamGetFrameClose", {get}) == 0);

    // In a format asked for: the screen's, and one of its own size.
    CHECK(p.avi("AVIStreamOpenFromFileA", {p.out, p.string("film.avi"), 0, 0, 0, 0}) == 0);
    p.process.screenBits = 32;
    get = p.avi("AVIStreamGetFrameOpen", {p.cpu.read32(p.out), 1});
    CHECK(p.cpu.read16(p.avi("AVIStreamGetFrame", {get, 0}) + 14) == 32);
    const uint32_t wanted = p.memory(40);
    const uint32_t header[5] = {40, 2, 6, 16u << 16 | 1, 0};
    for (uint32_t i = 0; i < 5; ++i)
        p.cpu.write32(wanted + 4 * i, header[i]);
    get = p.avi("AVIStreamGetFrameOpen", {p.cpu.read32(p.out), wanted});
    const uint32_t dib = p.avi("AVIStreamGetFrame", {get, 0});
    CHECK(p.cpu.read32(dib + 4) == 2 && p.cpu.read32(dib + 40 + 4 * 5) == 0x7c007c00);
    p.cpu.write32(wanted + 16, fourcc("cvid"));
    CHECK(p.avi("AVIStreamGetFrameOpen", {p.cpu.read32(p.out), wanted}) == 0);
}

const test::Suite kSuite("common.unit.avi_file",
                         {{"streams", [](const std::filesystem::path &tmp) { testStreams(tmp); }},
                          {"long headers", [](const std::filesystem::path &tmp) { testLongHeaders(tmp); }},
                          {"opening", [](const std::filesystem::path &tmp) { testOpening(tmp); }},
                          {"frames", [](const std::filesystem::path &tmp) { testFrames(tmp); }}});

} // namespace
