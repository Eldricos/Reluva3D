// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/play_sound.h"

#include "audio/wav.h"
#include "common/stream.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <string>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr uint32_t kAsync = 0x1;
constexpr uint32_t kMemory = 0x4;
constexpr uint32_t kLoop = 0x8;
constexpr uint32_t kNoStop = 0x10;
constexpr uint32_t kAlias = 0x10000;
constexpr uint32_t kResource = 0x40000; // with kMemory

} // namespace

SoundPlayer::SoundPlayer(Win32Process &process, audio::Mixer *mixer) : _process(process), _mixer(mixer) {
    // sndPlaySoundA(name, flags), PlaySoundA(name, module, flags)
    process.provideStdcall("WINMM.dll", "sndPlaySoundA", 2,
                           [this](Cpu &c) { return play(c, c.arg(0), 0, c.arg(1) & 0xffff); });
    for (const char *name : {"PlaySoundA", "PlaySound"})
        process.provideStdcall("WINMM.dll", name, 3, [this](Cpu &c) { return play(c, c.arg(0), c.arg(1), c.arg(2)); });
}

SoundPlayer::~SoundPlayer() {
    stop();
}

bool SoundPlayer::playing() const {
    return _length && (_loops || _process.milliseconds() - _started < _length);
}

void SoundPlayer::stop() {
    if (_sound != audio::kNoSound)
        _mixer->stop(_sound);
    _sound = audio::kNoSound;
    _length = 0;
}

std::vector<uint8_t> SoundPlayer::find(Cpu &c, uint32_t name, uint32_t module, uint32_t flags) {
    const auto copied = [&](uint32_t at, uint32_t size) {
        if (!at || !size || !c.valid(at, size))
            return std::vector<uint8_t>();
        const uint8_t *p = c.memory().data() + at;
        return std::vector<uint8_t>(p, p + size);
    };
    if (flags & kResource) {
        const auto call = [&](const char *function, const std::vector<uint32_t> &arguments) {
            uint32_t result = 0;
            if (Error e = c.call(_process.standIn("KERNEL32.dll", function), arguments, result))
                c.abort(e.message);
            return result;
        };
        const uint32_t type = _process.memory().alloc(8);
        c.writeString(type, "WAVE", 8);
        const uint32_t resource = call("FindResourceA", {module, name, type});
        _process.memory().free(type);
        if (!resource)
            return {};
        return copied(call("LockResource", {call("LoadResource", {module, resource})}),
                      call("SizeofResource", {module, resource}));
    }
    if (flags & kMemory) // its size is the RIFF chunk's
        return c.valid(name, 8) ? copied(name, uint32_t(std::min<uint64_t>(uint64_t(c.read32(name + 4)) + 8, 1u << 30)))
                                : std::vector<uint8_t>();
    if (flags & kAlias)
        return {};
    std::string file = c.string(name);
    if (file.find('.', file.find_last_of("\\/:") + 1) == std::string::npos)
        file += ".wav";
    const auto path = _process.mapPath ? _process.mapPath(_process.fullPath(file), false) : std::nullopt;
    std::vector<uint8_t> bytes;
    if (path && !readFile(*path, bytes))
        bytes.clear();
    return bytes;
}

uint32_t SoundPlayer::play(Cpu &c, uint32_t name, uint32_t module, uint32_t flags) {
    if (flags & kNoStop && playing())
        return 0;
    stop();
    if (!name)
        return 1;
    auto sound = std::make_shared<audio::Sound>();
    const std::vector<uint8_t> bytes = find(c, name, module, flags);
    if (bytes.empty() || audio::decodeWav(bytes, *sound) || sound->rate <= 0 || !sound->frames())
        return 0;
    // The whole of it is repeated, whatever loop the file has.
    sound->loopStart = 0;
    sound->loopEnd = 0;
    _started = _process.milliseconds();
    _length = std::max(1u, uint32_t(sound->frames() * 1000 / size_t(sound->rate)));
    _loops = flags & kLoop && flags & kAsync;
    if (_mixer)
        _sound = _mixer->play(std::move(sound), audio::SoundType::kEffects, audio::kMaxVolume, 0, _loops);
    if (!(flags & kAsync)) {
        // Until it ends, or another call takes its place.
        const uint32_t started = _started;
        _process.wait([this, started] { return !playing() || _started != started; }, _length + 1000);
    }
    return 1;
}

} // namespace reluva::x86
