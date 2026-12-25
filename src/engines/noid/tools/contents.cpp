// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's commands for what's in Avoid the Noid's files: everything
// checked, or saved in formats other programs read.

#include "common/bytes.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/noid/game_data.h"
#include "image/image.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>

namespace {

using namespace reluva;
using namespace reluva::noid;
using Bytes = std::vector<uint8_t>;

constexpr int kRate = 44100;

bool load(const char *folder, GameData &data) {
    const Error e = loadGameData(folder, data);
    if (e)
        std::fprintf(stderr, "%s\n", e.message.c_str());
    return !e;
}

template<typename T>
uint32_t crcOf(const std::vector<T> &values, uint32_t crc = 0) {
    Bytes bytes;
    bytes.reserve(values.size() * 2);
    for (const T &v : values) {
        bytes.push_back(uint8_t(v));
        bytes.push_back(uint8_t(v >> 8));
    }
    return crc32(bytes.data(), bytes.size(), crc);
}

// How many of an animation's pictures there are no sprites for.
int missing(const std::array<Animation, kAnimations> &animations, const std::vector<Sprite> &sprites) {
    int n = 0;
    for (const Animation &animation : animations)
        for (const int picture : animation)
            n += picture < 0 || size_t(picture) >= sprites.size();
    return n;
}

int used(const std::array<Animation, kAnimations> &animations) {
    int n = 0;
    for (const Animation &animation : animations)
        n += !animation.empty();
    return n;
}

int cmdCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool noid check <game folder>\n");
        return 2;
    }
    GameData data;
    if (!load(argv[2], data))
        return 1;
    size_t pictures = 0;
    for (const PictureFile &file : data.pictures) {
        uint32_t crc = 0;
        for (const Picture &p : file.pictures)
            crc = crcOf(p.pixels, crc);
        std::printf("%-12s %3zu pictures (%08x)\n", file.name.c_str(), file.pictures.size(), crc);
        pictures += file.pictures.size();
    }
    for (const auto &[name, sprites] : {std::pair{"MAN.XXZ", &data.player}, std::pair{"NOID.XXZ", &data.noids}}) {
        uint32_t crc = 0;
        size_t strays = 0; // coloured where they're clear, which would be lost
        for (const Sprite &s : *sprites) {
            crc = crcOf(s.clear, crcOf(s.picture.pixels, crc));
            for (size_t i = 0; i < s.clear.size(); ++i)
                strays += s.clear[i] && s.picture.pixels[i];
        }
        std::printf("%-12s %3zu sprites (%08x), %zu stray pixels\n", name, sprites->size(), crc, strays);
    }
    for (size_t i = 0; i < data.songs.size(); ++i) {
        audio::AdLibSequencer sequencer(data.songs[i], data.instruments);
        std::vector<audio::AdLibSequencer::Write> writes;
        while (!sequencer.timesPlayed())
            sequencer.step(writes);
        Bytes bytes;
        for (const auto &w : writes)
            bytes.insert(bytes.end(), {w.reg, w.value});
        std::printf("song %-2zu      %5u ticks, %6.1f s, %5zu writes (%08x)\n", i + 1, data.songs[i].ticks,
                    audio::adLibSongSeconds(data.songs[i]), writes.size(), crc32(bytes.data(), bytes.size()));
    }
    for (size_t i = 0; i < data.tables.tunes.size(); ++i) {
        std::vector<uint16_t> values;
        int ticks = 0;
        for (const audio::SpeakerNote &n : data.tables.tunes[i]) {
            values.insert(values.end(), {n.divisor, n.ticks});
            ticks += n.ticks;
        }
        std::printf("tune %-2zu      %5d ticks, %5zu notes (%08x)\n", i + 1, ticks, data.tables.tunes[i].size(),
                    crcOf(values));
    }
    std::printf("%zu instruments, %zu effects, %zu laughs\n", data.instruments.size(), data.effects.size(),
                data.laughs.size());
    const ProgramTables &t = data.tables;
    const int lost = missing(t.player, data.player) + missing(t.noids, data.noids);
    std::printf("%d animations of the player's, %d of the Noids', %d pictures missing\n", used(t.player), used(t.noids),
                lost);
    for (int i = 0; i < kFloors; ++i) {
        const Floor &f = t.floors[size_t(i)];
        int doors = 0;
        for (size_t s = 0; s < size_t(kStoreys); ++s)
            doors += f.doors.shutLeft[s] + f.doors.shutRight[s];
        std::printf("floor %-2d     %2zu waves, %d shut doors, %zu phones, %zu keys, %zu trap doors, %zu furniture "
                    "(%08x)\n",
                    i, f.waves.size(), doors, f.phones.size(), f.keys.size(), f.trapDoors.size(), f.furniture.size(),
                    crcOf(drawFloor(data, i).pixels));
    }
    std::printf("%zu pictures in all, %zu with the sprites and their masks\n", pictures,
                pictures + 2 * (data.player.size() + data.noids.size()));
    return lost ? 1 : 0;
}

bool save(const std::filesystem::path &to, const Bytes &bytes) {
    if (writeFile(to, bytes))
        return true;
    std::fprintf(stderr, "%s: can't be written\n", to.string().c_str());
    return false;
}

Bytes toPng(const Picture &picture, const std::vector<uint8_t> *clear = nullptr) {
    image::Image image;
    image.w = picture.w;
    image.h = picture.h;
    for (size_t i = 0; i < picture.pixels.size(); ++i) {
        const Color c = kColors[picture.pixels[i] & 15];
        image.rgba.insert(image.rgba.end(), {c.r, c.g, c.b, uint8_t(clear && (*clear)[i] ? 0 : 255)});
    }
    return image::encodePng(image);
}

int cmdPictures(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool noid pictures <game folder> <output folder>\n");
        return 2;
    }
    GameData data;
    if (!load(argv[2], data))
        return 1;
    const std::filesystem::path out = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(out, ec);
    bool ok = true;
    const auto numbered = [&](const std::string &name, size_t i) {
        return out / text::format("%s.%03zu.png", name.c_str(), i);
    };
    for (const PictureFile &file : data.pictures)
        for (size_t i = 0; i < file.pictures.size(); ++i)
            ok &= save(numbered(file.name, i), toPng(file.pictures[i]));
    for (const auto &[name, sprites] : {std::pair{"MAN.XXZ", &data.player}, std::pair{"NOID.XXZ", &data.noids}})
        for (size_t i = 0; i < sprites->size(); ++i)
            ok &= save(numbered(name, i), toPng((*sprites)[i].picture, &(*sprites)[i].clear));
    for (int i = 0; i < kFloors; ++i)
        ok &= save(numbered("floor", size_t(i)), toPng(drawFloor(data, i)));
    return ok ? 0 : 1;
}

// A mono 16-bit WAV file.
Bytes toWav(const std::vector<int16_t> &samples) {
    MemoryWriteStream out;
    const uint32_t size = uint32_t(samples.size() * 2);
    out.writeUint32LE(tagLE('R', 'I', 'F', 'F'));
    out.writeUint32LE(36 + size);
    out.writeUint32LE(tagLE('W', 'A', 'V', 'E'));
    out.writeUint32LE(tagLE('f', 'm', 't', ' '));
    out.writeUint32LE(16);
    out.writeUint16LE(1); // PCM
    out.writeUint16LE(1);
    out.writeUint32LE(kRate);
    out.writeUint32LE(kRate * 2);
    out.writeUint16LE(2);
    out.writeUint16LE(16);
    out.writeUint32LE(tagLE('d', 'a', 't', 'a'));
    out.writeUint32LE(size);
    for (const int16_t s : samples)
        out.writeUint16LE(uint16_t(s));
    return out.data();
}

std::vector<int16_t> render(audio::Stream &stream) {
    std::vector<int16_t> samples;
    while (!stream.ended()) {
        int16_t part[4096];
        const int n = stream.read(part, int(std::size(part)));
        samples.insert(samples.end(), part, part + n);
    }
    return samples;
}

int cmdSounds(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool noid sounds <game folder> <output folder>\n");
        return 2;
    }
    GameData data;
    if (!load(argv[2], data))
        return 1;
    const std::filesystem::path out = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(out, ec);
    bool ok = true;
    const auto numbered = [&](const char *name, size_t i) { return out / text::format("%s%02zu.wav", name, i + 1); };
    for (size_t i = 0; i < data.songs.size(); ++i) {
        audio::AdLibPlayer player(data.songs[i], data.instruments, kRate);
        ok &= save(numbered("song", i), toWav(render(player)));
    }
    for (size_t i = 0; i < data.tables.tunes.size(); ++i) {
        audio::SpeakerTune tune(data.tables.tunes[i], kRate);
        ok &= save(numbered("tune", i), toWav(render(tune)));
    }
    for (const auto &[name, sounds] : {std::pair{"effect", &data.effects}, std::pair{"laugh", &data.laughs}})
        for (size_t i = 0; i < sounds->size(); ++i)
            ok &= save(numbered(name, i), toWav(audio::speakerSample((*sounds)[i], kSpeakerBitRate, kRate).samples));
    return ok ? 0 : 1;
}

const tool::Commands kCommands(
    "noid",
    {
        {"check", "<game folder>", "read everything in the files, and list it with checksums", cmdCheck},
        {"pictures", "<game folder> <output folder>", "save every picture, sprite and floor as a PNG", cmdPictures},
        {"sounds", "<game folder> <output folder>", "save every song, tune and speaker sound as a WAV", cmdSounds},
    });

} // namespace
