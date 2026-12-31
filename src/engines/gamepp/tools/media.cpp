// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Game++ commands for the cut scenes and the music.

#include "audio/imuse.h"
#include "audio/stream.h"
#include "audio/wav.h"
#include "common/md5.h"
#include "common/parallel.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/gamepp/game_files.h"
#include "image/image.h"
#include "video/sanm.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
using namespace reluva::gamepp;
using reluva::Error;
using reluva::text::format;

bool openGame(GameFiles &files, const char *folder) {
    const Error err = files.open(folder);
    if (err)
        std::fprintf(stderr, "%s: %s\n", folder, err.message.c_str());
    return !err;
}

bool saveWav(const std::filesystem::path &file, int rate, int channels, std::vector<int16_t> samples) {
    reluva::audio::Sound sound;
    sound.rate = rate;
    sound.channels = channels;
    sound.samples = std::move(samples);
    return reluva::writeFile(file, reluva::audio::encodePcmWav(sound));
}

void addSamples(reluva::Md5 &md5, const std::vector<int16_t> &samples) {
    std::vector<uint8_t> bytes;
    bytes.reserve(samples.size() * 2);
    for (const int16_t s : samples) {
        bytes.push_back(uint8_t(s));
        bytes.push_back(uint8_t(s >> 8));
    }
    md5.update(bytes.data(), bytes.size());
}

// A line on a movie, decoded to its end; false if that fails.
bool describeMovie(const GameFiles &files, const std::string &name, std::string &line) {
    std::vector<uint8_t> data;
    reluva::sanm::Decoder movie;
    Error err = files.readMovie(name, data);
    if (!err)
        err = movie.load(std::move(data));
    reluva::Md5 pictures;
    reluva::Md5 sound;
    size_t samples = 0;
    while (!err && !movie.endOfVideo()) {
        err = movie.decodeNextFrame();
        pictures.update(movie.surface().pixels.data(), movie.surface().pixels.size());
        const std::vector<int16_t> more = movie.takeAudio();
        samples += more.size();
        addSamples(sound, more);
    }
    if (err) {
        line = format("%-16s frame %d: %s", name.c_str(), movie.currentFrame(), err.message.c_str());
        return false;
    }
    const int channels = movie.audioStereo() ? 2 : 1;
    line =
        format("%-16s %dx%d, %4d frames, %6.1f s; %d Hz, %d channels, %6.1f s; %s %s", name.c_str(), movie.width(),
               movie.height(), movie.frameCount(), 1e-6 * movie.frameCount() * movie.frameMicros(), movie.audioRate(),
               movie.hasAudio() ? channels : 0, movie.hasAudio() ? double(samples) / channels / movie.audioRate() : 0.0,
               pictures.hexDigest().substr(0, 16).c_str(), sound.hexDigest().substr(0, 16).c_str());
    return true;
}

int cmdMovies(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool gamepp movies <game folder> [name]\n");
        return 2;
    }
    GameFiles files;
    if (!openGame(files, argv[2]))
        return 1;
    std::vector<std::string> names = files.movies();
    if (argc > 3)
        std::erase_if(names, [&](const std::string &name) { return name.find(argv[3]) == std::string::npos; });
    // Several at once: 18 minutes of pictures take a while.
    std::vector<std::string> lines(names.size());
    std::atomic<size_t> decoded = 0;
    reluva::parallelFor(names.size(), [&](size_t i) { decoded += describeMovie(files, names[i], lines[i]); });
    for (const std::string &line : lines)
        std::printf("%s\n", line.c_str());
    std::printf("%zu movies decoded, %zu failed\n", decoded.load(), names.size() - decoded);
    return decoded == names.size() && !names.empty() ? 0 : 1;
}

int cmdMovie(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool gamepp movie <file.znm> <out folder> <frame>...|-sound\n");
        return 2;
    }
    std::vector<uint8_t> data;
    reluva::sanm::Decoder movie;
    Error err = reluva::readFile(argv[2], data) ? movie.load(std::move(data)) : Error::fail("can't be read");
    std::vector<int> wanted;
    bool sound = false;
    for (int i = 4; i < argc; ++i)
        if (std::strcmp(argv[i], "-sound") == 0)
            sound = true;
        else
            wanted.push_back(std::atoi(argv[i]));
    const int last = sound ? movie.frameCount() - 1 : wanted.empty() ? -1 : *std::ranges::max_element(wanted);
    const std::filesystem::path out = argv[3];
    std::filesystem::create_directories(out);
    bool saved = true;
    std::vector<int16_t> samples;
    while (!err && movie.currentFrame() < last && !movie.endOfVideo()) {
        err = movie.decodeNextFrame();
        const std::vector<int16_t> more = movie.takeAudio();
        if (sound)
            samples.insert(samples.end(), more.begin(), more.end());
        if (std::ranges::find(wanted, movie.currentFrame()) == wanted.end())
            continue;
        reluva::image::Image picture;
        picture.w = movie.width();
        picture.h = movie.height();
        picture.rgba = movie.surface().pixels;
        saved = reluva::writeFile(out / ("frame" + std::to_string(movie.currentFrame()) + ".png"),
                                  reluva::image::encodePng(picture)) &&
                saved;
    }
    if (sound && !err)
        saved = saveWav(out / "sound.wav", movie.audioRate(), movie.audioStereo() ? 2 : 1, std::move(samples)) && saved;
    if (err)
        std::fprintf(stderr, "%s: frame %d: %s\n", argv[2], movie.currentFrame(), err.message.c_str());
    return err || !saved ? 1 : 0;
}

int cmdMusic(int argc, char **argv) {
    if (argc < 3 || argc == 4) {
        std::fprintf(stderr, "usage: reluva-tool gamepp music <game folder> [name out.wav [seconds]]\n");
        return 2;
    }
    GameFiles files;
    if (!openGame(files, argv[2]))
        return 1;
    size_t read = 0;
    size_t failed = 0;
    for (const std::string &name : files.music()) {
        if (argc > 3 && name.find(argv[3]) == std::string::npos)
            continue;
        ++read;
        std::vector<uint8_t> data;
        auto music = std::make_shared<reluva::audio::ImuseMusic>();
        Error err = files.readMusic(name, data);
        if (!err)
            err = music->load(std::move(data));
        // Its samples as they are, without the jumps.
        reluva::Md5 sound;
        std::vector<int16_t> samples;
        for (size_t i = 0; !err && i < music->blockCount(); ++i) {
            err = music->block(i, samples);
            addSamples(sound, samples);
        }
        if (err) {
            ++failed;
            std::printf("%s: %s\n", name.c_str(), err.message.c_str());
            continue;
        }
        std::printf("%-28s %d Hz, %d channels, %6.1f s, %zu parts; %s", name.c_str(), music->rate(), music->channels(),
                    double(music->frames()) / music->rate(), music->regions().size(),
                    sound.hexDigest().substr(0, 16).c_str());
        for (const reluva::audio::ImuseMusic::Jump &j : music->jumps())
            std::printf("; at %.2f to %.2f, %u ms", double(j.at) / music->rate(), double(j.to) / music->rate(),
                        j.fadeMillis);
        std::printf("\n");
        if (argc > 4) {
            // Played, for as long as asked.
            const double seconds = argc > 5 ? std::atof(argv[5]) : 60;
            reluva::audio::ImuseStream stream(music);
            samples.assign(size_t(std::clamp(seconds, 0.0, 3600.0) * music->rate()) * size_t(music->channels()), 0);
            samples.resize(size_t(stream.read(samples.data(), int(samples.size()))));
            return saveWav(argv[4], music->rate(), music->channels(), std::move(samples)) ? 0 : 1;
        }
    }
    std::printf("%zu pieces of music unpacked, %zu failed\n", read - failed, failed);
    return failed || !read ? 1 : 0;
}

const Commands kCommands(
    "gamepp",
    {
        {"movies", "<game folder> [name]", "decode every cut scene: its size, its lengths, and its checksums",
         cmdMovies},
        {"movie", "<file.znm> <out folder> <frame>...|-sound", "frames of a cut scene as PNGs, its sound as a WAV",
         cmdMovie},
        {"music", "<game folder> [name out.wav [seconds]]",
         "unpack all the music: its map and a checksum; or one piece as it plays, looping, as a WAV", cmdMusic},
    });

} // namespace
