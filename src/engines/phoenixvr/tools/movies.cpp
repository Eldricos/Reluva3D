// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Phoenix VR commands for the movies (.4xm).

#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/phoenixvr/tools/checklist.h"
#include "image/image.h"
#include "video/fourxm.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

namespace {

using namespace reluva;
using namespace reluva::tool;

bool openMovie(const std::filesystem::path &file, fourxm::Decoder &movie) {
    std::vector<uint8_t> data;
    if (!readFile(file, data)) {
        std::fprintf(stderr, "%s: can't be read\n", file.generic_string().c_str());
        return false;
    }
    if (Error err = movie.open(std::move(data))) {
        std::fprintf(stderr, "%s: %s\n", file.generic_string().c_str(), err.message.c_str());
        return false;
    }
    return true;
}

// What a movie is: its size, frames and sound.
int cmdInfo(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr 4xm-info <file.4xm>\n");
        return 2;
    }
    fourxm::Decoder movie;
    if (!openMovie(argv[2], movie))
        return 1;
    std::printf("%dx%d, %d frames at %g a second\n", movie.width(), movie.height(), movie.frameCount(),
                double(movie.frameRate()));
    if (movie.hasAudio())
        std::printf("sound: %d Hz, %s\n", movie.audioRate(), movie.audioStereo() ? "stereo" : "mono");
    else
        std::printf("no sound\n");
    return 0;
}

// A movie's frames as PNG files, every `step`th; or, with a file ending in
// .raw, every frame's 5-6-5 pixels one after another, to compare.
int cmdDecode(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr 4xm-decode <file.4xm> <output dir or .raw> [step]\n");
        return 2;
    }
    fourxm::Decoder movie;
    if (!openMovie(argv[2], movie))
        return 1;
    const std::filesystem::path out = argv[3];
    const int step = argc > 4 ? std::max(1, std::atoi(argv[4])) : 1;
    const bool raw = out.extension() == ".raw";
    std::vector<uint8_t> frames;
    std::error_code ec;
    if (!raw)
        std::filesystem::create_directories(out, ec);
    const std::string stem = std::filesystem::path(argv[2]).stem().string();
    while (!movie.endOfVideo()) {
        const int index = movie.framesDecoded();
        if (Error err = movie.decodeNextFrame()) {
            std::fprintf(stderr, "%s: frame %d: %s\n", argv[2], index, err.message.c_str());
            return 1;
        }
        if (raw) {
            for (uint16_t p : movie.picture()) {
                frames.push_back(static_cast<uint8_t>(p));
                frames.push_back(static_cast<uint8_t>(p >> 8));
            }
            continue;
        }
        if (index % step)
            continue;
        Surface surface;
        movie.toSurface(surface);
        image::Image img;
        img.w = surface.w;
        img.h = surface.h;
        img.rgba.assign(surface.pixels.begin(), surface.pixels.end());
        char name[32];
        std::snprintf(name, sizeof(name), "_%04d.png", index);
        if (!writeFile(out / (stem + name), image::encodePng(img))) {
            std::fprintf(stderr, "%s: can't be written\n", (out / (stem + name)).generic_string().c_str());
            return 1;
        }
    }
    if (raw && !writeFile(out, frames)) {
        std::fprintf(stderr, "%s: can't be written\n", out.generic_string().c_str());
        return 1;
    }
    return 0;
}

// A movie's sound as a 16-bit WAV file.
int cmdSound(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr 4xm-sound <file.4xm> <out.wav>\n");
        return 2;
    }
    fourxm::Decoder movie;
    if (!openMovie(argv[2], movie))
        return 1;
    if (!movie.hasAudio()) {
        std::fprintf(stderr, "%s: no sound\n", argv[2]);
        return 1;
    }
    audio::Sound sound;
    sound.rate = movie.audioRate();
    sound.channels = movie.audioStereo() ? 2 : 1;
    sound.format = 1;
    while (!movie.endOfVideo()) {
        const int index = movie.framesDecoded();
        if (Error err = movie.decodeNextFrame()) {
            std::fprintf(stderr, "%s: frame %d: %s\n", argv[2], index, err.message.c_str());
            return 1;
        }
        const std::vector<int16_t> part = movie.takeAudio();
        sound.samples.insert(sound.samples.end(), part.begin(), part.end());
    }
    if (!writeFile(argv[3], audio::encodePcmWav(sound))) {
        std::fprintf(stderr, "%s: can't be written\n", argv[3]);
        return 1;
    }
    return 0;
}

// Every movie under a folder decoded, picture and sound; with -v, each one's path and a checksum of
// its frames and its sound.
int cmdCheck(int argc, char **argv) {
    const bool listed = argc > 3 && std::string(argv[3]) == "-v";
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr 4xm-check <game folder> [-v]\n");
        return 2;
    }
    std::error_code ec;
    int files = 0;
    int failed = 0;
    long frames = 0;
    size_t samples = 0;
    for (const auto &[name, path] : phoenixvr::checks::gameFiles(argv[2], {".4xm"}, ec)) {
        files++;
        fourxm::Decoder movie;
        if (!openMovie(path, movie)) {
            failed++;
            continue;
        }
        phoenixvr::checks::Checksum pictures;
        phoenixvr::checks::Checksum sound;
        bool ok = true;
        while (!movie.endOfVideo()) {
            const int index = movie.framesDecoded();
            if (Error err = movie.decodeNextFrame()) {
                std::printf("%s: frame %d: %s\n", name.c_str(), index, err.message.c_str());
                failed++;
                ok = false;
                break;
            }
            frames++;
            pictures.values(movie.picture());
            const std::vector<int16_t> heard = movie.takeAudio();
            sound.values(heard);
            samples += heard.size();
        }
        if (ok && listed)
            std::printf("%s: %d frames %s, sound %s\n", name.c_str(), movie.framesDecoded(), pictures.hex().c_str(),
                        sound.hex().c_str());
    }
    std::printf("%d movies, %ld frames, %zu samples; %d failed\n", files, frames, samples, failed);
    return failed ? 1 : 0;
}

const Commands kCommands("phoenixvr",
                         {
                             {"4xm-info", "<file.4xm>", "say what a movie is: size, frames, sound", cmdInfo},
                             {"4xm-decode", "<file.4xm> <output dir or .raw> [step]",
                              "write a movie's frames as PNG (every step'th), or all as 5-6-5 pixels", cmdDecode},
                             {"4xm-sound", "<file.4xm> <out.wav>", "write a movie's sound as a WAV file", cmdSound},
                             {"4xm-check", "<game folder> [-v]",
                              "decode every movie in a folder; -v lists each with a checksum", cmdCheck},
                         });

} // namespace
