// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's iShell command that reads every film, picture, sound and
// scene of a title.

#include "audio/aiff.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/ishell/formats/scene.h"
#include "image/image.h"
#include "video/pict.h"
#include "video/quicktime.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::ishell;
using namespace reluva::tool;

constexpr uint32_t kFilm = 0x76696465;  // 'vide'
constexpr uint32_t kSound = 0x736f756e; // 'soun'

/** What a file reads as: how much, and a checksum of it (FNV-1a, 64 bits). */
struct Contents {
    size_t frames = 0;
    size_t samples = 0;
    uint64_t sum = 0xcbf29ce484222325ull;

    void add(const uint8_t *data, size_t size) {
        for (size_t n = 0; n < size; n++)
            sum = (sum ^ data[n]) * 0x100000001b3ull;
    }
    void add(const Surface &surface) {
        for (int y = 0; y < surface.h; y++)
            add(surface.row(y), size_t(surface.w) * size_t(bytesPerPixel(surface.format)));
        frames++;
    }
    void add(const audio::Sound &sound) {
        // A byte at a time, so that every machine gives the same.
        for (const int16_t sample : sound.samples) {
            const uint8_t bytes[] = {uint8_t(sample), uint8_t(uint16_t(sample) >> 8)};
            add(bytes, sizeof bytes);
        }
        samples += sound.frames();
    }
};

std::string readFilm(const std::filesystem::path &file, Contents &out) {
    quicktime::Movie movie;
    if (Error err = movie.open(file))
        return err.message;
    for (const quicktime::Track &track : movie.tracks()) {
        if (track.type == kSound) {
            audio::Sound sound;
            if (Error err = movie.readSound(track, sound))
                return err.message;
            out.add(sound);
        }
        if (track.type != kFilm)
            continue;
        std::vector<std::unique_ptr<quicktime::PictureDecoder>> decoders;
        for (const std::vector<uint8_t> &description : track.descriptions) {
            quicktime::ImageDescription image;
            if (!image.parse(description.data(), description.size()))
                return "a picture's description is cut short";
            decoders.push_back(quicktime::PictureDecoder::create(image));
        }
        std::vector<uint8_t> data;
        for (size_t n = 0; n < track.samples.size(); n++) {
            const quicktime::Sample &sample = track.samples[n];
            if (size_t(sample.description) >= decoders.size() || !decoders[size_t(sample.description)])
                return "a codec that isn't read";
            quicktime::PictureDecoder &decoder = *decoders[size_t(sample.description)];
            if (movie.read(sample, data) || !decoder.decode(data.data(), uint32_t(data.size())))
                return "frame " + std::to_string(n) + " can't be decoded";
            out.add(decoder.surface());
        }
    }
    return {};
}

std::string readPicture(const std::filesystem::path &file, Contents &out) {
    std::vector<uint8_t> data;
    image::Image picture;
    if (!reluva::readFile(file, data))
        return "can't be read";
    if (Error err = pict::isPict(data) ? pict::decode(data, picture) : image::decode(data, picture))
        return err.message;
    out.add(picture.rgba.data(), picture.rgba.size());
    out.frames++;
    return {};
}

// One of The Crystal Key's sounds is a movie, named as an AIFF file.
std::string readSoundFile(const std::filesystem::path &file, Contents &out) {
    std::vector<uint8_t> data;
    audio::Sound sound;
    if (!reluva::readFile(file, data))
        return "can't be read";
    if (!audio::isAiff(data))
        return readFilm(file, out);
    if (Error err = audio::decodeAiff(data, sound))
        return err.message;
    out.add(sound);
    return {};
}

std::string readScene(const std::filesystem::path &file, Contents &out) {
    Scene scene;
    if (Error err = scene.open(file))
        return err.message;
    for (const SceneNode &node : scene.nodes()) {
        Surface picture;
        Surface hotSpots;
        if (Error err = scene.readPictures(node, picture, hotSpots))
            return "node " + std::to_string(node.id) + ": " + err.message;
        out.add(picture);
        out.add(hotSpots);
    }
    return {};
}

int cmdMedia(int argc, char **argv) {
    if (argc < 3 || argc > 4) {
        std::fprintf(stderr, "usage: reluva-tool ishell media <game folder> [-v]\n");
        return 2;
    }
    using Reader = std::string (*)(const std::filesystem::path &, Contents &);
    const std::map<std::string, Reader> readers = {
        {".mov", readFilm},      {".smov", readFilm},      {".pct", readPicture},
        {".pict", readPicture},  {".pic", readPicture},    {".jpg", readPicture},
        {".aif", readSoundFile}, {".aiff", readSoundFile}, {".scene", readScene}};
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    const std::filesystem::path folder(argv[2]);
    for (const auto &entry : std::filesystem::recursive_directory_iterator(folder, ec))
        if (entry.is_regular_file(ec) && readers.count(fs::toLower(entry.path().extension().string())))
            files.push_back(entry.path().lexically_relative(folder));
    std::sort(files.begin(), files.end());

    Contents all;
    int failed = 0;
    for (const std::filesystem::path &file : files) {
        Contents contents;
        const std::string why = readers.at(fs::toLower(file.extension().string()))(folder / file, contents);
        failed += why.empty() ? 0 : 1;
        all.frames += contents.frames;
        all.samples += contents.samples;
        if (!why.empty())
            std::printf("! %s: %s\n", file.generic_string().c_str(), why.c_str());
        else if (argc == 4)
            std::printf("%016llx %s: %zu pictures, %zu samples\n", static_cast<unsigned long long>(contents.sum),
                        file.generic_string().c_str(), contents.frames, contents.samples);
    }
    std::printf("%zu files read, %d not: %zu pictures, %zu samples\n", files.size() - size_t(failed), failed,
                all.frames, all.samples);
    return files.empty() ? 1 : 0;
}

const Commands kCommands("ishell",
                         {{"media", "<game folder> [-v]",
                           "read every film, picture, sound and scene; -v lists each with a checksum", cmdMedia}});

} // namespace
