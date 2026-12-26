// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's shared commands for games' media: a CD image's audio
// tracks, AVI and QuickTime movies, FLIC animations, Macintosh pictures, DDS
// textures and MIDI files (common/cue.h, video/avi.h, video/quicktime.h,
// video/flic.h, video/pict.h, image/dds.h, audio/midi.h).

#include "audio/decode.h"
#include "audio/fm_synth.h"
#include "audio/midi.h"
#include "audio/midi_file.h"
#include "audio/midi_player.h"
#include "audio/prologic.h"
#include "audio/sample_synth.h"
#include "audio/wav.h"
#include "common/bytes.h"
#include "common/cue.h"
#include "common/maths.h"
#include "image/dds.h"
#include "image/image.h"
#include "common/stream.h"
#include "video/avi.h"
#include "video/flic.h"
#include "video/pict.h"
#include "video/quicktime.h"
#include "devtools/tool.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
namespace maths = reluva::maths;

// The frames asked for, by number or as "all", from one argument on.
struct FrameChoice {
    std::set<int> numbers;
    bool all = false;

    FrameChoice(int argc, char **argv, int from) {
        for (int i = from; i < argc; ++i) {
            if (std::strcmp(argv[i], "all") == 0)
                all = true;
            else
                numbers.insert(std::atoi(argv[i]));
        }
    }
    bool has(int frame) const { return all || numbers.count(frame) > 0; }
};

void writeFrame(const std::filesystem::path &dir, int number, const reluva::Surface &s) {
    reluva::image::Image picture;
    picture.w = s.w;
    picture.h = s.h;
    picture.rgba.resize(size_t(s.w) * size_t(s.h) * 4);
    for (int y = 0; y < s.h; y++)
        std::memcpy(&picture.rgba[size_t(y) * size_t(s.w) * 4], s.row(y), size_t(s.w) * 4);
    char name[32];
    std::snprintf(name, sizeof name, "frame_%04d.tga", number);
    const std::vector<uint8_t> tga = reluva::image::encodeTga(picture);
    std::ofstream(dir / name, std::ios::binary)
        .write(reinterpret_cast<const char *>(tga.data()), std::streamsize(tga.size()));
}

// An AVI's streams, and its video decoded from start to end, timed; the
// frames asked for written as frame_NNNN.tga.
int cmdAviFrames(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool avi-frames <file.avi> [output dir] [frame number... | all]\n");
        return 2;
    }
    Bytes data;
    if (!readFile(argv[2], data))
        return 1;
    reluva::avi::Decoder movie;
    if (!movie.load(std::make_unique<reluva::MemoryReadStream>(std::move(data)))) {
        std::fprintf(stderr, "%s: not an AVI file with a video stream\n", argv[2]);
        return 1;
    }
    std::string codec;
    for (int i = 0; i < 4; i++)
        codec += char(movie.videoCodec() >> (8 * i));
    const double fps = 1e6 / movie.frameMicros();
    std::printf("video: %s %dx%d, %d frames at %.3f a second (%.2f s)%s\n", codec.c_str(), movie.width(),
                movie.height(), movie.frameCount(), fps, movie.frameCount() / fps,
                movie.canDecode() ? "" : ", in a codec not decoded here");
    if (!movie.hasAudio())
        std::printf("no sound (or in a format not read)\n");
    else
        std::printf("sound: %d Hz, %d channel(s), %d-bit, %.2f s\n", movie.audioRate(), movie.audioChannels(),
                    movie.audioBits(),
                    double(movie.audio().size()) / (movie.audioRate() * movie.audioChannels() * movie.audioBits() / 8));
    if (!movie.canDecode())
        return 0;
    const FrameChoice wanted(argc, argv, 4);
    const std::filesystem::path dir = argc > 3 ? argv[3] : "";
    if (!dir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
    }
    const auto start = std::chrono::steady_clock::now();
    int written = 0;
    while (movie.decodeNextFrame()) {
        const int f = movie.currentFrame();
        if (dir.empty() || !wanted.has(f))
            continue;
        writeFrame(dir, f, movie.surface());
        ++written;
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::printf("all %d frames decoded in %.0f ms; %d written\n", movie.frameCount(), ms, written);
    return 0;
}

std::string tagName(uint32_t tag) {
    std::string name;
    for (int shift = 24; shift >= 0; shift -= 8)
        name += char(tag >> shift);
    return name;
}

// Macintosh pictures, and what else the image reader knows, as TGAs.
int cmdPicture(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool picture <file.pct> [out.tga]\n");
        return 2;
    }
    Bytes data;
    if (!readFile(argv[2], data))
        return 1;
    reluva::image::Image image;
    const bool pict = reluva::pict::isPict(data);
    if (const reluva::Error e = pict ? reluva::pict::decode(data, image) : reluva::image::decode(data, image)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    std::printf("%dx%d%s\n", image.w, image.h, pict ? ", a Macintosh picture" : "");
    return argc > 3 && !reluva::writeFile(argv[3], reluva::image::encodeTga(image)) ? 1 : 0;
}

// A DDS file's header and pictures; one of them as a PNG, a volume's
// slices one under another.
int cmdDds(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool dds <file.dds> [out.png] [-face n] [-level n]\n");
        return 2;
    }
    const char *out = nullptr;
    uint32_t face = 0;
    uint32_t level = 0;
    for (int i = 3; i < argc; ++i) {
        const std::string arg = argv[i];
        if ((arg == "-face" || arg == "-level") && i + 1 < argc)
            (arg == "-face" ? face : level) = uint32_t(std::strtoul(argv[++i], nullptr, 10));
        else
            out = argv[i];
    }
    Bytes data;
    if (!readFile(argv[2], data))
        return 1;
    namespace dds = reluva::image::dds;
    dds::Texture t;
    if (const reluva::Error e = dds::read(data, t)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    const char *kinds[] = {"2D", "cube", "volume"};
    const dds::PixelFormat &f = t.format;
    std::string format;
    if (f.compressed()) {
        for (int shift = 0; shift < 32; shift += 8)
            format += char(f.fourCC >> shift);
    } else {
        char masks[96];
        std::snprintf(masks, sizeof masks, "%u bits, r %08x g %08x b %08x a %08x", f.bits, f.r, f.g, f.b, f.a);
        format = masks;
    }
    std::printf("%s, %u x %u x %u, %u levels, %u faces; %s; flags %08x, caps %08x %08x, pixel flags %08x\n",
                kinds[int(t.kind)], t.width, t.height, t.depth, t.levels, t.faces(), format.c_str(), t.flags, t.caps,
                t.caps2, f.flags);
    for (uint32_t l = 0; l < t.levels; ++l) {
        const dds::Level &at = t.at(0, l);
        std::printf("  level %u: %u x %u x %u, %zu bytes at %zu\n", l, at.width, at.height, at.depth, at.size,
                    at.offset);
    }
    if (!out)
        return 0;
    reluva::image::Image image;
    if (const reluva::Error e = dds::decode(data, t, face, level, image.rgba)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    const dds::Level &at = t.at(face, level);
    image.w = int(at.width);
    image.h = int(at.height * at.depth);
    return reluva::writeFile(out, reluva::image::encodePng(image)) ? 0 : 1;
}

// A QuickTime movie's tracks, its sounds decoded, and each frame of its
// pictures; with a folder, those written as TGAs and WAVs, by track.
int cmdMovFrames(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool mov-frames <file.mov> [output dir]\n");
        return 2;
    }
    using namespace reluva;
    quicktime::Movie movie;
    if (const Error e = movie.open(argv[2])) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    const std::filesystem::path dir = argc > 3 ? argv[3] : "";
    if (!dir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
    }
    const auto write = [&](const std::string &name, const std::vector<uint8_t> &data) {
        if (!dir.empty())
            reluva::writeFile(dir / name, data);
    };
    std::printf("%.2f s, %zu tracks\n", double(movie.duration()) / movie.timeScale(), movie.tracks().size());
    int bad = 0;
    for (const quicktime::Track &track : movie.tracks()) {
        std::printf("track %u: %s%s, %zu edits, %zu samples", track.id, tagName(track.type).c_str(),
                    track.enabled ? "" : " (off)", track.edits.size(), track.samples.size());
        const std::string prefix = "track" + std::to_string(track.id);
        if (track.type == tagBE('s', 'o', 'u', 'n')) {
            audio::Sound sound;
            const Error e = movie.readSound(track, sound);
            std::printf(", %d Hz, %d channel(s), %.2f s%s\n", sound.rate, sound.channels,
                        sound.rate ? double(sound.frames()) / sound.rate : 0, e ? ": not decoded" : "");
            bad += e ? 1 : 0;
            write(prefix + ".wav", audio::encodePcmWav(sound));
            continue;
        }
        quicktime::ImageDescription image;
        if (track.type != tagBE('v', 'i', 'd', 'e') || track.descriptions.empty() ||
            !image.parse(track.descriptions.front().data(), track.descriptions.front().size())) {
            std::printf("\n");
            continue;
        }
        const auto decoder = quicktime::PictureDecoder::create(image);
        int failed = 0;
        std::vector<uint8_t> data;
        for (size_t i = 0; decoder && i < track.samples.size(); ++i) {
            if (movie.read(track.samples[i], data) || !decoder->decode(data.data(), uint32_t(data.size()))) {
                ++failed;
                continue;
            }
            const Surface &s = decoder->surface();
            char name[32];
            std::snprintf(name, sizeof name, "_%04zu.tga", i);
            if (!dir.empty())
                write(prefix + name, image::encodeTga(image::Image{s.w, s.h, s.pixels}));
        }
        std::printf(", %s %dx%d%s", tagName(image.codec).c_str(), image.width, image.height,
                    decoder ? "" : ": not decoded");
        if (failed)
            std::printf(", %d not whole", failed);
        std::printf("\n");
        bad += decoder ? failed : 1;
    }
    return bad ? 1 : 0;
}

// A FLIC's header, and its frames decoded from start to end; those asked
// for written as frame_NNNN.tga, in the palette they're shown in.
int cmdFlicFrames(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool flic-frames <file.flc> [output dir] [frame number... | all]\n");
        return 2;
    }
    Bytes data;
    if (!readFile(argv[2], data))
        return 1;
    reluva::flic::Decoder flic;
    if (!flic.load(std::make_unique<reluva::MemoryReadStream>(std::move(data)))) {
        std::fprintf(stderr, "%s: not a FLIC file\n", argv[2]);
        return 1;
    }
    std::printf("%dx%d, %d frames, %.1f ms each\n", flic.width(), flic.height(), flic.frameCount(),
                flic.frameMicros() / 1000.0);
    std::set<int> wanted;
    bool all = false;
    for (int i = 4; i < argc; ++i) {
        if (std::strcmp(argv[i], "all") == 0)
            all = true;
        else
            wanted.insert(std::atoi(argv[i]));
    }
    const std::filesystem::path dir = argc > 3 ? argv[3] : "";
    if (!dir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
    }
    int written = 0;
    while (flic.decodeNextFrame()) {
        const int f = flic.currentFrame();
        if (dir.empty() || !(all || wanted.count(f)))
            continue;
        const reluva::Surface &s = flic.surface();
        reluva::image::Image picture;
        picture.w = s.w;
        picture.h = s.h;
        picture.rgba.resize(size_t(s.w) * size_t(s.h) * 4);
        for (int y = 0; y < s.h; y++)
            for (int x = 0; x < s.w; x++) {
                const uint8_t *c = flic.palette() + 3 * s.row(y)[x];
                uint8_t *p = &picture.rgba[(size_t(y) * size_t(s.w) + size_t(x)) * 4];
                p[0] = c[0];
                p[1] = c[1];
                p[2] = c[2];
                p[3] = 255;
            }
        char name[32];
        std::snprintf(name, sizeof name, "frame_%04d.tga", f);
        const std::vector<uint8_t> tga = reluva::image::encodeTga(picture);
        std::ofstream(dir / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(tga.data()), std::streamsize(tga.size()));
        ++written;
    }
    if (flic.currentFrame() + 1 < flic.frameCount()) {
        std::fprintf(stderr, "%s: frame %d doesn't decode\n", argv[2], flic.currentFrame() + 1);
        return 1;
    }
    std::printf("all %d frames decoded; %d written\n", flic.frameCount(), written);
    return 0;
}

// A CD image's tracks, and its audio tracks written as track02.wav ... in
// the output folder, the names games' CD music is looked for under.
int cmdCueRip(int argc, char **argv) {
    if (argc < 3 || argc > 4) {
        std::fprintf(stderr, "usage: reluva-tool cue-rip <file.cue> [output dir]\n");
        return 2;
    }
    std::vector<reluva::CueTrack> tracks;
    if (reluva::Error err = reluva::readCueSheet(argv[2], tracks)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    for (const reluva::CueTrack &t : tracks) {
        const uint64_t frames = t.size / uint64_t(t.sectorSize);
        std::printf("track %02d  %-10s %8llu sectors  %2llu:%05.2f  %s @ %llu\n", t.number, t.mode.c_str(),
                    static_cast<unsigned long long>(frames), static_cast<unsigned long long>(frames / 75 / 60),
                    double(frames % (75 * 60)) / 75.0, t.file.filename().string().c_str(),
                    static_cast<unsigned long long>(t.offset));
    }
    if (argc < 4)
        return 0;
    const std::filesystem::path dir = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    int written = 0;
    for (const reluva::CueTrack &t : tracks) {
        if (!t.audio)
            continue;
        char name[32];
        std::snprintf(name, sizeof name, "track%02d.wav", t.number);
        if (reluva::Error err = reluva::writeCueTrackWav(t, dir / name)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        ++written;
    }
    std::printf("%d audio track(s) written to %s\n", written, dir.generic_string().c_str());
    return 0;
}

// A stereo recording through the Pro Logic decoder model
// (audio/prologic.h): the four channels as mono WAV files
// (<prefix>-L.wav, -C, -R, -S), and the levels window by window, with a
// passive decode alongside for comparison.
int cmdProLogic(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool prologic <in.wav> <out prefix> [-passive] [-window ms] [-delay ms]\n"
                             "                            [-csv windows.csv] [-quiet]\n");
        return 2;
    }
    reluva::audio::ProLogicOptions options;
    double windowMs = 1000;
    const char *csvPath = nullptr;
    bool quiet = false;
    for (int a = 4; a < argc; ++a) {
        const std::string arg = argv[a];
        if (arg == "-passive")
            options.active = false;
        else if (arg == "-window" && a + 1 < argc)
            windowMs = std::atof(argv[++a]);
        else if (arg == "-delay" && a + 1 < argc)
            options.surroundDelayMs = std::atof(argv[++a]);
        else if (arg == "-csv" && a + 1 < argc)
            csvPath = argv[++a];
        else if (arg == "-quiet")
            quiet = true;
        else {
            std::fprintf(stderr, "unknown option %s\n", arg.c_str());
            return 2;
        }
    }
    std::vector<uint8_t> data;
    if (!readFile(argv[2], data)) {
        std::fprintf(stderr, "cannot open %s\n", argv[2]);
        return 1;
    }
    reluva::audio::Sound in;
    if (reluva::Error err = reluva::audio::decodeSound(data, in)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    if (in.channels != 2) {
        std::fprintf(stderr, "%s is not stereo\n", argv[2]);
        return 1;
    }
    using reluva::audio::ProLogicDecoder;
    reluva::audio::ProLogicOptions passiveOptions = options;
    passiveOptions.active = false;
    ProLogicDecoder dec(in.rate, options);
    ProLogicDecoder passive(in.rate, passiveOptions);
    const size_t frames = in.frames();
    std::vector<float> out(4 * frames);
    std::vector<float> outPassive(4);
    const size_t window = std::max<size_t>(1, size_t(windowMs * in.rate / 1000));
    FILE *csv = csvPath ? std::fopen(csvPath, "w") : nullptr;
    if (csvPath && !csv) {
        std::fprintf(stderr, "cannot write %s\n", csvPath);
        return 1;
    }
    if (csv)
        std::fprintf(csv, "ms,mid_db,side_db,L_db,C_db,R_db,S_db,S_passive_db,steering,direction,rear_pct\n");
    auto db = [](double e, size_t n) { return n ? 10 * maths::log10(e / double(n) + 1e-12) : -120.0; };
    // Energy over the whole file: L, C, R, S, passive S; mid, side.
    double total[7] = {};
    size_t rearFrames = 0;
    size_t steeredFrames = 0;
    size_t loudRearWindows = 0;
    size_t windows = 0;
    if (!quiet)
        std::printf("    time   mid  side |     L     C     R     S  S pass | steer   dir rear%%\n");
    for (size_t start = 0; start < frames; start += window) {
        const size_t n = std::min(window, frames - start);
        // The direction comes round again at 180 degrees, so it's averaged
        // as a vector at twice its angle, each frame's weighted by its
        // steering.
        double e[7] = {};
        double steer = 0;
        double dirX = 0;
        double dirY = 0;
        size_t rear = 0;
        for (size_t i = start; i < start + n; ++i) {
            float *o = &out[4 * i];
            dec.process(&in.samples[2 * i], o, 1);
            passive.process(&in.samples[2 * i], outPassive.data(), 1);
            for (int c = 0; c < 4; ++c)
                e[c] += double(o[c]) * o[c];
            e[4] += double(outPassive[3]) * outPassive[3];
            const double l = in.samples[2 * i] / 32768.0;
            const double r = in.samples[2 * i + 1] / 32768.0;
            e[5] += (l + r) * (l + r) / 2;
            e[6] += (l - r) * (l - r) / 2;
            steer += dec.steering();
            dirX += dec.steering() * maths::cos(dec.direction() * 3.14159265358979 / 90);
            dirY += dec.steering() * maths::sin(dec.direction() * 3.14159265358979 / 90);
            if (dec.steering() > 0.5) {
                ++steeredFrames;
                if (std::fabs(dec.direction() - 135) < 22.5) {
                    ++rear;
                    ++rearFrames;
                }
            }
        }
        for (int c = 0; c < 7; ++c)
            total[c] += e[c];
        const double front = e[0] + e[1] + e[2];
        if (e[3] * 10 > front && front > 0)
            ++loudRearWindows;
        ++windows;
        const double ms = double(start) * 1000 / in.rate;
        const double rearPct = 100.0 * double(rear) / double(n);
        double direction = maths::atan2(dirY, dirX) * 90 / 3.14159265358979;
        if (direction < 0)
            direction += 180;
        if (!quiet)
            std::printf("%8.1f %5.1f %5.1f | %5.1f %5.1f %5.1f %5.1f %6.1f | %5.2f %5.1f %5.1f\n", ms / 1000,
                        db(e[5], n), db(e[6], n), db(e[0], n), db(e[1], n), db(e[2], n), db(e[3], n), db(e[4], n),
                        steer / double(n), direction, rearPct);
        if (csv)
            std::fprintf(csv, "%.0f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.3f,%.1f,%.1f\n", ms, db(e[5], n), db(e[6], n),
                         db(e[0], n), db(e[1], n), db(e[2], n), db(e[3], n), db(e[4], n), steer / double(n), direction,
                         rearPct);
    }
    if (csv)
        std::fclose(csv);
    const double front = total[0] + total[1] + total[2];
    auto rel = [](double a, double b) { return 10 * maths::log10((a + 1e-20) / (b + 1e-20)); };
    std::printf("%s: %.1f s at %d Hz, %s decode, surround delay %.0f ms\n", argv[2], double(frames) / in.rate, in.rate,
                options.active ? "active" : "passive", options.surroundDelayMs);
    std::printf("side/mid %.1f dB; surround/front %.1f dB (passive %.1f dB); C/(L+R) %.1f dB\n",
                rel(total[6], total[5]), rel(total[3], front), rel(total[4], front),
                rel(total[1], total[0] + total[2]));
    std::printf("steered (gain > 0.5) %.1f%% of the time, to the surround (135 +- 22.5 degrees) %.2f%%;"
                " windows with the surround within 10 dB of the front: %zu of %zu\n",
                100.0 * double(steeredFrames) / double(std::max<size_t>(1, frames)),
                100.0 * double(rearFrames) / double(std::max<size_t>(1, frames)), loudRearWindows, windows);

    static const char *const kNames[4] = {"L", "C", "R", "S"};
    for (int c = 0; c < 4; ++c) {
        reluva::audio::Sound s;
        s.rate = in.rate;
        s.channels = 1;
        s.format = 1;
        s.samples.resize(frames);
        for (size_t i = 0; i < frames; ++i)
            s.samples[i] =
                static_cast<int16_t>(std::clamp<long>(std::lround(out[4 * i + c] * 32768.0), -32768L, 32767L));
        const std::string path = std::string(argv[3]) + "-" + kNames[c] + ".wav";
        const std::vector<uint8_t> bytes = reluva::audio::encodePcmWav(s);
        std::ofstream f(path, std::ios::binary);
        f.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        if (!f) {
            std::fprintf(stderr, "cannot write %s\n", path.c_str());
            return 1;
        }
    }
    std::printf("wrote %s-L.wav, -C, -R, -S\n", argv[3]);
    return 0;
}

// A MIDI file as Reluva plays it: on its own instruments, those of a file, or the FM synthesizer.
int cmdMidiRender(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool midi-render <file.mid> <out.wav> [instruments.sf2|.dls|fm]\n");
        return 2;
    }
    using namespace reluva::audio;
    Bytes data;
    if (!readFile(argv[2], data))
        return 1;
    const auto failed = [](const char *file, const reluva::Error &e) {
        std::fprintf(stderr, "%s: %s\n", file, e.message.c_str());
        return 1;
    };
    std::shared_ptr<OutputStream> player;
    double seconds = 0;
    size_t events = 0;
    bool twoParts = false;
    if (argc > 4 && std::strcmp(argv[4], "fm") == 0) {
        auto file = std::make_shared<MidiFile>();
        if (const reluva::Error e = readMidi(data, *file))
            return failed(argv[2], e);
        seconds = file->seconds;
        events = file->events.size();
        twoParts = hasTwoParts(*file);
        if (twoParts)
            keepPart(*file, MidiPart::kExtended);
        player = std::make_shared<MidiPlayer>(file, [](int rate) { return std::make_unique<FMSynth>(rate); });
    } else {
        auto sequence = std::make_shared<MidiSequence>();
        if (const reluva::Error e = readMidiFile(data, *sequence))
            return failed(argv[2], e);
        std::shared_ptr<const MidiInstruments> instruments = generalMidi();
        if (argc > 4) {
            DlsCollection collection;
            if (!readFile(argv[4], data))
                return 1;
            if (const reluva::Error e = readInstruments(data, collection))
                return failed(argv[4], e);
            instruments = dlsInstruments(std::move(collection));
        }
        seconds = sequence->lengthMs / 1000;
        events = sequence->events.size();
        twoParts = hasTwoParts(*sequence);
        if (twoParts)
            keepExtendedPart(*sequence);
        player = std::make_shared<MidiSong>(sequence, instruments, 0, sequence->lengthMs);
    }
    std::printf("%.2f s, %zu events%s\n", seconds, events, twoParts ? ", two parts: the extended one is played" : "");
    Sound sound;
    sound.rate = 44100;
    sound.channels = 2;
    constexpr double kTail = 2; // seconds for the last notes to die away
    const auto frames = size_t((seconds + kTail) * sound.rate);
    sound.samples.resize(frames * 2);
    constexpr size_t kRead = 1024;
    for (size_t at = 0; at < frames; at += kRead)
        player->read(sound.samples.data() + at * 2, int(std::min(kRead, frames - at)), sound.rate);
    const std::vector<uint8_t> bytes = encodePcmWav(sound);
    std::ofstream f(argv[3], std::ios::binary);
    f.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    if (!f) {
        std::fprintf(stderr, "can't write %s\n", argv[3]);
        return 1;
    }
    return 0;
}

const Commands kCommands(
    "", {
            {"avi-frames", "<file.avi> [output dir] [frame number... | all]",
             "an AVI's streams; decode every frame, timed, writing those asked for as TGA files", cmdAviFrames},
            {"mov-frames", "<file.mov> [output dir]",
             "a QuickTime movie's tracks; decode them all, writing the pictures as TGA files and the sounds as WAVs",
             cmdMovFrames},
            {"picture", "<file.pct> [out.tga]", "decode a Macintosh PICT, or a picture of a common kind, to a TGA",
             cmdPicture},
            {"dds", "<file.dds> [out.png] [-face n] [-level n]",
             "a DDS texture's header and levels; decode one face's level to a PNG", cmdDds},
            {"flic-frames", "<file.flc> [output dir] [frame number... | all]",
             "a FLIC's header; decode every frame, writing those asked for as TGA files", cmdFlicFrames},
            {"cue-rip", "<file.cue> [output dir]",
             "list a CD image's tracks; write each audio track as trackNN.wav (games' CD music)", cmdCueRip},
            {"midi-render", "<file.mid> <out.wav> [instruments.sf2|.dls|fm]",
             "play a MIDI file into a WAV, on Reluva's own instruments, a SoundFont's or DLS file's, or the FM "
             "synthesizer",
             cmdMidiRender},
            {"prologic", "<in.wav> <out prefix> [-passive] [-window ms] [-delay ms] [-csv file] [-quiet]",
             "a stereo recording through the Pro Logic decoder model: four mono WAVs (L, C, R, S) and levels by window",
             cmdProLogic},
        });

} // namespace
