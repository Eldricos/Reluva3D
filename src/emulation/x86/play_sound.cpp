// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/play_sound.h"

#include "audio/decode.h"
#include "audio/mixer.h"
#include "audio/wav.h"
#include "emulation/x86/avi_movie.h"
#include "emulation/x86/sound_lines.h"
#include "emulation/x86/win32.h"

#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

// playsoundapi.h's flags.
constexpr uint32_t kAsync = 0x1;
constexpr uint32_t kMemory = 0x4;
constexpr uint32_t kLoop = 0x8;
constexpr uint32_t kNoStop = 0x10;
constexpr uint32_t kAlias = 0x10000;
constexpr uint32_t kFileName = 0x20000;
constexpr uint32_t kResource = 0x40004; // kMemory with it

} // namespace

struct PlaySound::State {
    Win32Process &process;
    audio::Mixer *mixer;
    std::shared_ptr<SoundLines> lines;
    bool mp3 = false; // whether WAVE files of MP3 play
    audio::SoundHandle sound = audio::kNoSound;
    bool on = false; // one is playing, heard or not, until `endsAt`
    bool loops = false;
    uint32_t endsAt = 0;  // on the process's clock
    uint32_t started = 0; // how many have been

    uint32_t now() const { return process.milliseconds ? uint32_t(process.milliseconds()) : 0; }
    bool playing() const { return on && (loops || int32_t(endsAt - now()) > 0); }

    void applyVolume() const {
        if (sound != audio::kNoSound)
            lines->apply(*mixer, sound, SoundLines::kWave);
    }

    void stop() {
        if (sound != audio::kNoSound)
            mixer->stop(sound);
        sound = audio::kNoSound;
        on = false;
    }

    uint32_t call(Cpu &c, const char *name, const std::vector<uint32_t> &arguments) const {
        uint32_t result = 0;
        if (Error error = c.call(process.provided("KERNEL32.dll", name), arguments, result))
            c.abort(error.message);
        return result;
    }

    // A "WAVE" resource's bytes, by its name or number; empty if there's none.
    std::vector<uint8_t> resource(Cpu &c, uint32_t module, uint32_t name) const {
        const uint32_t type = process.memory().alloc(8);
        c.writeString(type, "WAVE", 8);
        const uint32_t found = call(c, "FindResourceA", {module, name, type});
        process.memory().free(type);
        if (!found)
            return {};
        const uint32_t size = call(c, "SizeofResource", {module, found});
        const uint32_t at = call(c, "LockResource", {call(c, "LoadResource", {module, found})});
        return bytes(c, at, size);
    }

    static std::vector<uint8_t> bytes(Cpu &c, uint32_t at, uint32_t size) {
        if (!at || !c.valid(at, size))
            return {};
        const uint8_t *from = c.memory().data() + at;
        return {from, from + size};
    }

    // PlaySoundA(name, module, flags): whether it played.
    bool play(Cpu &c, uint32_t name, uint32_t module, uint32_t flags) {
        if (name && flags & kNoStop && playing())
            return false;
        stop();
        if (!name)
            return true; // only to stop what played
        std::vector<uint8_t> file;
        if ((flags & kResource) == kResource) {
            file = resource(c, module, name);
        } else if (flags & kMemory) {
            // The RIFF header says how long it is.
            if (c.valid(name, 8))
                file = bytes(c, name, c.read32(name + 4) + 8);
        } else if (!(flags & kAlias) || (flags & kFileName)) {
            // Names with an extension left out are .wav's.
            const std::string path = c.string(name);
            if (!readProgramFile(process, path, file))
                readProgramFile(process, path + ".wav", file);
        }
        auto wave = std::make_shared<audio::Sound>();
        // Not even Windows's default sound is here to play instead.
        if (file.empty() || (!mp3 && audio::wavFormatTag(file) == audio::kWaveMpegLayer3) ||
            audio::decodeSound(file, *wave) || wave->rate <= 0 || !wave->frames())
            return false;
        // The whole of it is repeated, whatever loop the file has.
        wave->loopStart = 0;
        wave->loopEnd = 0;
        loops = (flags & kLoop) && (flags & kAsync);
        endsAt = now() + uint32_t(wave->frames() * 1000 / size_t(wave->rate));
        on = true;
        ++started;
        if (mixer)
            sound = mixer->play(std::move(wave), audio::SoundType::kEffects, audio::kMaxVolume, 0, loops);
        applyVolume();
        if (!(flags & kAsync) && process.currentThread()) {
            const uint32_t mine = started;
            if (!process.wait([this, mine] { return started != mine || !playing(); }, 0xffffffff))
                c.abort("ended while PlaySound played");
        }
        return true;
    }
};

PlaySound::PlaySound(Win32Process &process, audio::Mixer *mixer, std::shared_ptr<SoundLines> lines, bool mp3)
    : _s(std::make_unique<State>(State{process, mixer, orOwnLines(std::move(lines)), mp3})) {
    State *s = _s.get();
    s->lines->onChange([s](SoundLines::Line, bool) { s->applyVolume(); });
    for (const char *name : {"PlaySoundA", "PlaySound"})
        process.provideStdcall("WINMM.dll", name, 3,
                               [s](Cpu &c) { return uint32_t(s->play(c, c.arg(0), c.arg(1), c.arg(2))); });
    process.provideStdcall("WINMM.dll", "sndPlaySoundA", 2,
                           [s](Cpu &c) { return uint32_t(s->play(c, c.arg(0), 0, c.arg(1) & 0xffff)); });
}

PlaySound::~PlaySound() {
    _s->stop();
}

} // namespace reluva::x86
