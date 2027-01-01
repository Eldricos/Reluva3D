// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Director commands for what is in a movie or a cast: its
// chunks, its members, and one member taken out.

#include "common/bytes.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/director/formats/bitmap.h"
#include "engines/director/formats/cast.h"
#include "engines/director/formats/field.h"
#include "engines/director/formats/score.h"
#include "engines/director/formats/sound.h"
#include "image/image.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::director;

int failed(const std::string &what, const Error &err) {
    std::fprintf(stderr, "%s %s\n", what.c_str(), err.message.c_str());
    return 1;
}

int cmdChunks(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool director chunks <file.dxr|file.cxt>\n");
        return 2;
    }
    MovieFile file;
    if (Error err = file.open(argv[2]))
        return failed(argv[2], err);
    for (size_t i = 0; i < file.chunks().size(); ++i) {
        const MovieFile::Chunk &chunk = file.chunks()[i];
        if (!chunk.name.empty())
            std::printf("%5zu  %s  %9u bytes at 0x%x\n", i, chunk.name.c_str(), chunk.size, chunk.offset);
    }
    return 0;
}

/** What a member's own part and its media say of it. */
Error describe(const Cast &cast, const Member &member, std::string &out) {
    char text[160] = "";
    if (member.kind == MemberKind::kBitmap) {
        Bitmap bitmap;
        if (Error err = readBitmapDetails(member.details, bitmap))
            return err;
        std::snprintf(text, sizeof text, "%dx%d, %d bits, registered at %d,%d", bitmap.width, bitmap.height,
                      bitmap.depth, bitmap.registrationX, bitmap.registrationY);
    } else if (member.kind == MemberKind::kFilmLoop) {
        Score loop;
        LoopArea area;
        if (Error err = loop.read(cast.media(member, "SCVW")))
            return err;
        if (Error err = readLoopArea(member.details, area))
            return err;
        std::snprintf(text, sizeof text, "%zu frames, %dx%d at %d,%d", loop.frames().size(), area.width, area.height,
                      area.left, area.top);
    } else if (member.kind == MemberKind::kField) {
        Field field;
        if (Error err = readField(cast.media(member, "STXT"), field))
            return err;
        out = "\"" + text::windows1252ToUtf8(field.text) + "\"";
        return Error::success();
    } else if (member.kind == MemberKind::kSound) {
        audio::Sound sound;
        if (Error err = readSound(cast.media(member, "sndH"), cast.media(member, "sndS"), sound))
            return err;
        std::snprintf(text, sizeof text, "%d Hz, %d bits, %d channels, %.2f s", sound.rate, sound.sourceBits,
                      sound.channels, double(sound.frames()) / sound.rate);
    } else if (member.kind == MemberKind::kDigitalVideo) {
        out = member.outside;
        return Error::success();
    }
    out = text;
    return Error::success();
}

int cmdMembers(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool director members <file.dxr|file.cxt>\n");
        return 2;
    }
    Cast cast;
    if (Error err = cast.open(argv[2]))
        return failed(argv[2], err);
    int bad = 0;
    for (const Member &member : cast.members()) {
        std::string details;
        const Error err = describe(cast, member, details);
        bad += err ? 1 : 0;
        std::printf("%5d  %-13s  %-24s  %s%s%s\n", member.number, kindName(member.kind).c_str(),
                    text::windows1252ToUtf8(member.name).c_str(), err ? "! " : "",
                    (err ? err.message : details).c_str(),
                    member.script ? (", script " + std::to_string(member.script)).c_str() : "");
    }
    return bad ? 1 : 0;
}

std::vector<uint8_t> wavFile(const audio::Sound &sound) {
    constexpr uint32_t kHeader = 44;
    const uint32_t size = uint32_t(sound.samples.size()) * 2;
    std::vector<uint8_t> out(kHeader + size);
    uint8_t *p = out.data();
    writeBE32(p, tagBE('R', 'I', 'F', 'F'));
    writeLE32(p + 4, kHeader - 8 + size);
    writeBE32(p + 8, tagBE('W', 'A', 'V', 'E'));
    writeBE32(p + 12, tagBE('f', 'm', 't', ' '));
    writeLE32(p + 16, 16);
    writeLE16(p + 20, 1);
    writeLE16(p + 22, uint16_t(sound.channels));
    writeLE32(p + 24, uint32_t(sound.rate));
    writeLE32(p + 28, uint32_t(sound.rate * sound.channels * 2));
    writeLE16(p + 32, uint16_t(sound.channels * 2));
    writeLE16(p + 34, 16);
    writeBE32(p + 36, tagBE('d', 'a', 't', 'a'));
    writeLE32(p + 40, size);
    for (size_t i = 0; i < sound.samples.size(); ++i)
        writeLE16(p + kHeader + i * 2, uint16_t(sound.samples[i]));
    return out;
}

int cmdExtract(int argc, char **argv) {
    if (argc != 5) {
        std::fprintf(stderr, "usage: reluva-tool director extract <file.dxr|file.cxt> <member> <out>\n");
        return 2;
    }
    Cast cast;
    if (Error err = cast.open(argv[2]))
        return failed(argv[2], err);
    const Member *member = cast.find(std::atoi(argv[3]));
    if (!member) {
        std::fprintf(stderr, "%s has no member %s\n", argv[2], argv[3]);
        return 1;
    }
    std::vector<uint8_t> out;
    if (member->kind == MemberKind::kBitmap) {
        Bitmap bitmap;
        Surface picture;
        if (Error err = readBitmap(member->details, cast.media(*member, "BITD"), bitmap))
            return failed("the bitmap", err);
        if (bitmap.pixels.pixels.empty() || !toFullColor(bitmap, picture))
            return failed("the bitmap", Error::fail("has no pixels, or a palette that isn't known"));
        out = image::encodePng({picture.w, picture.h, picture.pixels});
    } else if (member->kind == MemberKind::kSound) {
        audio::Sound sound;
        if (Error err = readSound(cast.media(*member, "sndH"), cast.media(*member, "sndS"), sound))
            return failed("the sound", err);
        out = wavFile(sound);
    } else if (member->kind == MemberKind::kField) {
        Field field;
        if (Error err = readField(cast.media(*member, "STXT"), field))
            return failed("the field", err);
        const std::string text = text::windows1252ToUtf8(field.text);
        out.assign(text.begin(), text.end());
    } else {
        return failed("a " + kindName(member->kind), Error::fail("can't be taken out: see members, score and scripts"));
    }
    if (!writeFile(argv[4], out)) {
        std::fprintf(stderr, "%s can't be written\n", argv[4]);
        return 1;
    }
    return 0;
}

const tool::Commands
    kCommands("director",
              {
                  {"chunks", "<file.dxr|file.cxt>", "list the chunks of a movie's or a cast's file", cmdChunks},
                  {"members", "<file.dxr|file.cxt>", "list the cast members in a file, with what each is", cmdMembers},
                  {"extract", "<file.dxr|file.cxt> <member> <out>",
                   "write a bitmap as a PNG file, a sound as a WAV file or a field as a text file", cmdExtract},
              });

} // namespace
