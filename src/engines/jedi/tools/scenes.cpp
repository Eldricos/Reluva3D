// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Jedi engine command for the cut scenes: plays them with no
// window and a clock of their own, so that they always come out the same.

#include "audio/midi_synth.h"
#include "audio/mixer.h"
#include "audio/wav.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/jedi/formats/settings.h"
#include "engines/jedi/game/cut_scenes.h"
#include "engines/jedi/pages/describe.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace jedi = reluva::jedi;

constexpr const char *kUsage =
    "usage: reluva-tool jedi scenes <install> [first] [--shots <folder> <ms>] [--wav <file>]\n"
    "                                [--music <file>] [--volumes <sounds> <music>]\n"
    "  first: a scene's number, to play it and those after it; without it, all there are\n"
    "  --shots: the screen every so many milliseconds, or with 0 each time it changes, as\n"
    "           PNGs named by the time\n"
    "  --wav: the sound; with --music, without the music\n"
    "  --music: what the music tells its synthesizer, as text: a line has the milliseconds,\n"
    "           the channel, and on <key> <velocity>, off <key>, or set <program> <volume>\n"
    "           <pan> <modulation> <semitones bent>\n"
    "  --volumes: the player's, of 127; without it, both 127\n";

/** Writes down what it's told rather than play it. */
class MusicLog : public reluva::audio::MidiSynth {
public:
    MusicLog(int rate, std::string &out) : MidiSynth(rate), _out(out) {}

    void render(float * /*out*/, size_t frames, float /*gain*/) override { _frames += frames; }

protected:
    void noteOn(int index, int key, int velocity) override { write("%d on %d %d", index, key, velocity); }
    void noteOff(int index, int key) override { write("%d off %d", index, key); }
    void channelChanged(int index) override {
        const Channel &c = channel(index);
        write("%d set %d %d %d %d %.2f", index, c.program, c.volume, c.pan, c.modulation, double(c.bend));
    }
    void releaseNotes(int index) override { write("%d release", index); }
    void cutNotes(int index) override { write("%d cut", index); }

private:
    template<typename... Args>
    void write(const char *format, Args... args) {
        char line[96];
        const int at = std::snprintf(line, sizeof line, "%.1f ", double(_frames) * 1000 / rate());
        std::snprintf(line + at, sizeof line - size_t(at), format, args...);
        _out.append(line).append("\n");
    }

    uint64_t _frames = 0;
    std::string &_out;
};

/** What was shown of a scene. */
struct Shown {
    int pictures = 0;
    uint64_t from = 0;
    uint64_t to = 0;
    jedi::Checksum sum; // of the pictures, their colours and times
};

/** The screen and the speakers. */
class RecordingSystem : public reluva::HeadlessSystem {
public:
    /** Every so many milliseconds; 0: each time the screen changes. */
    void takeShots(std::filesystem::path folder, uint64_t every) {
        _shots = std::move(folder);
        _every = every;
    }
    void listenTo(reluva::audio::Mixer *mixer) { _mixer = mixer; }
    void watch(const jedi::CutScenes *scenes) { _scenes = scenes; }

    const std::map<int, Shown> &shown() const { return _shown; }
    const std::vector<int16_t> &heard() const { return _heard; }

    void setPalette(const reluva::Color *colors, int start, int count) override {
        std::copy_n(colors, count, _palette.begin() + start);
    }
    void updateScreen(const reluva::Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        _screen = screen;
        Shown &scene = _shown[_scenes->current()];
        if (scene.pictures++ == 0)
            scene.from = getMillis();
        scene.to = getMillis();
        scene.sum.add(getMillis() - scene.from);
        scene.sum.add(screen.pixels);
        for (const reluva::Color &c : _palette)
            scene.sum.add(uint64_t(c.r) << 16 | uint64_t(c.g) << 8 | c.b);
        if (!_shots.empty() && !_every)
            shoot(getMillis());
    }

    void delayMillis(uint32_t ms) override {
        const uint64_t end = getMillis() + ms;
        for (; _every && _next <= end; _next += _every)
            shoot(_next);
        HeadlessSystem::delayMillis(ms);
        const size_t samples = size_t(getMillis() * uint64_t(audioRate()) / 1000) * 2;
        if (!_mixer || samples <= _heard.size())
            return;
        const size_t before = _heard.size();
        _heard.resize(samples);
        _mixer->mix(&_heard[before], int((samples - before) / 2));
    }

private:
    void shoot(uint64_t time) const {
        reluva::image::Image image;
        image.w = _screen.w;
        image.h = _screen.h;
        for (const uint8_t pixel : _screen.pixels) {
            const reluva::Color &c = _palette[pixel];
            image.rgba.insert(image.rgba.end(), {c.r, c.g, c.b, 255});
        }
        char name[32];
        std::snprintf(name, sizeof name, "%07" PRIu64 ".png", time);
        if (image.w && !reluva::writeFile(_shots / name, reluva::image::encodePng(image)))
            std::fprintf(stderr, "can't write %s\n", name);
    }

    std::filesystem::path _shots;
    uint64_t _every = 0;
    uint64_t _next = 0;
    reluva::audio::Mixer *_mixer = nullptr;
    const jedi::CutScenes *_scenes = nullptr;
    std::map<int, Shown> _shown;
    std::vector<int16_t> _heard;
    std::array<reluva::Color, 256> _palette{};
    reluva::Surface _screen;
};

int cmdScenes(int argc, char **argv) {
    int first = 0;
    const char *wav = nullptr;
    const char *music = nullptr;
    std::string told;
    jedi::GameSettings settings;
    RecordingSystem system;
    for (int i = 3; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--shots") && i + 2 < argc) {
            system.takeShots(argv[i + 1], std::strtoull(argv[i + 2], nullptr, 10));
            i += 2;
        } else if (!std::strcmp(argv[i], "--wav") && i + 1 < argc) {
            wav = argv[++i];
        } else if (!std::strcmp(argv[i], "--music") && i + 1 < argc) {
            music = argv[++i];
        } else if (!std::strcmp(argv[i], "--volumes") && i + 2 < argc) {
            settings.cutSceneSoundVolume = std::atoi(argv[++i]);
            settings.cutSceneMusicVolume = std::atoi(argv[++i]);
        } else if (std::atoi(argv[i]) > 0) {
            first = std::atoi(argv[i]);
        } else {
            argc = 0;
        }
    }
    if (argc < 3) {
        std::fprintf(stderr, "%s", kUsage);
        return 2;
    }
    jedi::GameFiles files;
    reluva::audio::Mixer mixer(system.audioRate());
    Error err = files.open(argv[2]);
    reluva::audio::MidiPlayer::MakeSynth makeSynth;
    if (music)
        makeSynth = [&told](int rate) { return std::make_unique<MusicLog>(rate, told); };
    jedi::CutScenes scenes(system, files, wav || music ? &mixer : nullptr, std::move(makeSynth));
    if (!err)
        err = scenes.open();
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    scenes.setVolumes(settings.cutSceneSoundVolume, settings.cutSceneMusicVolume);
    system.watch(&scenes);
    if (wav || music)
        system.listenTo(&mixer);
    std::set<int> followers;
    for (const jedi::CutScene &scene : scenes.scenes())
        followers.insert(scene.next);
    for (const jedi::CutScene &scene : scenes.scenes())
        if (first ? scene.number == first : !followers.contains(scene.number))
            scenes.play(scene.number);

    for (const jedi::CutScene &scene : scenes.scenes()) {
        const auto shown = system.shown().find(scene.number);
        if (shown == system.shown().end()) {
            if (!first)
                std::printf("%4d %-8s not played\n", scene.number, scene.film.c_str());
            continue;
        }
        const Shown &s = shown->second;
        std::printf("%4d %-8s from %7" PRIu64 " ms, %7" PRIu64 " ms, %4d pictures  %016" PRIx64 "\n", scene.number,
                    scene.film.c_str(), s.from, s.to - s.from, s.pictures, s.sum.value());
    }
    reluva::audio::Sound sound;
    sound.rate = system.audioRate();
    sound.channels = 2;
    sound.samples = system.heard();
    if (wav && !reluva::writeFile(wav, reluva::audio::encodePcmWav(sound))) {
        std::fprintf(stderr, "can't write %s\n", wav);
        return 1;
    }
    if (music && !reluva::writeFile(music, std::vector<uint8_t>(told.begin(), told.end()))) {
        std::fprintf(stderr, "can't write %s\n", music);
        return 1;
    }
    return 0;
}

const Commands kCommands("jedi", {{"scenes",
                                   "<install> [first] [--shots <folder> <ms>] [--wav <file>] [--music <file>] "
                                   "[--volumes <sounds> <music>]",
                                   "play the cut scenes and say how long each took and what it showed", cmdScenes}});

} // namespace
