// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/win16_multimedia.h"

#include "audio/wav.h"
#include "common/stream.h"
#include "emulation/x86/mci_device.h"
#include "emulation/x86/wave_playback.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr uint32_t kBadDevice = 2;
constexpr uint32_t kInvalidHandle = 5;
constexpr uint32_t kNotSupported = 8;
constexpr uint32_t kInvalidParameter = 11;
constexpr uint32_t kBadFormat = 32;
constexpr uint32_t kStillPlaying = 33;
constexpr uint32_t kUnprepared = 34;

constexpr uint16_t kMapper = 0xffff;

// Where a WAVEHDR has its fields, and those of its flags that are Windows'.
constexpr uint32_t kHeaderSize = 32;
constexpr uint32_t kHeaderFlags = 16;
constexpr uint32_t kHeaderLoops = 20;
constexpr uint32_t kDone = 1;
constexpr uint32_t kPrepared = 2;
constexpr uint32_t kInQueue = 16;

constexpr uint16_t kOpened = 0x3bb; // MM_WOM_OPEN and so on
constexpr uint16_t kClosed = 0x3bc;
constexpr uint16_t kPlayed = 0x3bd;

constexpr uint32_t kCallbackMask = 0x70000;
constexpr uint32_t kCallbackWindow = 0x10000;
constexpr uint32_t kCallbackTask = 0x20000;
constexpr uint32_t kCallbackFunction = 0x30000;

} // namespace

class Win16Multimedia::MciHost : public mci::Host {
public:
    MciHost(Win16Process &process, Win16User &user) : _process(process), _user(user), _cpu(process.cpu()) {}

    bool valid(uint32_t at, uint32_t size) const override { return std::as_const(_cpu).at(at, size); }
    uint32_t read32(uint32_t at) const override { return _cpu.read32(at); }
    void write8(uint32_t at, uint8_t v) override { _cpu.write8(at, v); }
    void write32(uint32_t at, uint32_t v) override { _cpu.write32(at, v); }
    std::string string(uint32_t at) const override { return _cpu.string(at); }
    bool writeString(uint32_t at, std::string_view text, uint32_t size) override {
        const size_t length = size ? std::min(text.size(), size_t(size) - 1) : 0;
        uint8_t *to = size ? _cpu.at(at, uint32_t(length) + 1) : nullptr;
        if (!to)
            return false;
        std::memcpy(to, text.data(), length);
        to[length] = 0;
        return true;
    }
    uint32_t allocate(uint32_t size) override { return farPointer(_process.memory().allocate(size), 0); }
    void free(uint32_t at) override { _process.memory().free(uint16_t(at >> 16)); }
    uint32_t milliseconds() const override { return _user.clock ? _user.clock() : 0; }
    void post(uint32_t window, uint32_t message, uint32_t word, uint32_t data) override {
        _user.post(uint16_t(window), uint16_t(message), uint16_t(word), data);
    }
    std::optional<std::filesystem::path> find(const std::string &file) const override {
        return _process.mapPath ? _process.mapPath(_process.fullPath(file), false) : std::nullopt;
    }
    void wait(const std::function<bool()> &until) override { _user.waitUntil(until); }

private:
    Win16Process &_process;
    Win16User &_user;
    Cpu16 &_cpu;
};

Win16Multimedia::Win16Multimedia(Win16Process &process, Win16User &user, audio::Mixer &mixer,
                                 audio::MidiPlayer::MakeSynth makeSynth)
    : _process(process), _user(user), _cpu(process.cpu()), _mixer(mixer),
      _mciHost(std::make_unique<MciHost>(process, user)),
      _mci(std::make_unique<mci::State>(*_mciHost, mci::Sound{&mixer, std::move(makeSynth)})) {
    provideWaves();
    provideMci();
    provide("sndPlaySound", {4, 2},
            [this](const Arguments &a) -> uint32_t { return playSound(a.dword(0), a.word(1)); });
    provide("mmsystemGetVersion", {}, [](const Arguments &) { return 0x030au; });
    provide("timeGetTime", {}, [this](const Arguments &) { return _user.tickCount(); });
    provide("midiOutGetNumDevs", {}, [](const Arguments &) { return 1u; });
    // midiOutGetDevCaps(device, MIDIOUTCAPS, size)
    provide("midiOutGetDevCaps", {2, 4, 2}, [this](const Arguments &a) {
        constexpr uint16_t kSize = 50;
        constexpr uint16_t kSynth = 2;
        constexpr uint16_t kVoices = 64;
        if (a.word(0) && a.word(0) != kMapper)
            return kBadDevice;
        const FarPointer out = a.dword(1);
        uint8_t *caps = a.word(2) >= kSize ? _cpu.at(out, kSize) : nullptr;
        if (!caps)
            return kInvalidParameter;
        std::fill_n(caps, kSize, uint8_t(0));
        _cpu.write16(out + 4, 0x0100);
        constexpr std::string_view kName = "Reluva MIDI synthesizer";
        std::memcpy(caps + 6, kName.data(), kName.size());
        _cpu.write16(out + 38, kSynth);
        _cpu.write16(out + 40, kVoices);
        _cpu.write16(out + 42, kVoices); // notes at once
        _cpu.write16(out + 44, 0xffff);  // every channel
        return 0u;
    });
    for (const char *name : {"waveInGetNumDevs", "midiInGetNumDevs", "auxGetNumDevs", "joyGetNumDevs"})
        provide(name, {}, [](const Arguments &) { return 0u; });
    _user.watch = [this] { return watch(); };
}

Win16Multimedia::~Win16Multimedia() {
    _user.watch = nullptr;
    stopSound();
}

// By name, and by number for those whose number a program's own calls show
// (docs/common/x86/win16-multimedia.md); the others' isn't in any source
// there is a right to use.
void Win16Multimedia::provide(std::string_view name, std::initializer_list<uint8_t> sizes,
                              std::function<uint32_t(const Arguments &a)> function) {
    static const std::map<std::string_view, uint16_t> kNumbers = {
        {"sndPlaySound", 2},        {"midiOutGetNumDevs", 201}, {"midiOutGetDevCaps", 202},
        {"waveOutGetNumDevs", 401}, {"mciSendCommand", 701},    {"mciGetErrorString", 706}};
    const auto number = kNumbers.find(name);
    _process.provide("MMSYSTEM", number == kNumbers.end() ? uint16_t(0) : number->second, name, sizes,
                     std::move(function));
}

// Tells the program what has ended, and gives how soon to look again.
int Win16Multimedia::watch() {
    // Together first: a function of the program's may open and close devices.
    struct Played {
        uint16_t handle = 0;
        Callback callback;
        std::vector<uint32_t> headers;
    };
    std::vector<Played> played;
    for (auto &[handle, wave] : _waves)
        if (wave.playback->hasFinished())
            played.push_back({handle, wave.callback, wave.playback->finished()});
    for (const Played &p : played)
        finish(p.handle, p.callback, p.headers);
    _mci->update();
    constexpr int kSoon = 10;
    const bool busy =
        _mci->isExpecting() || std::ranges::any_of(_waves, [](const auto &w) { return w.second.playback->isBusy(); });
    return busy ? kSoon : -1;
}

void Win16Multimedia::finish(uint16_t handle, const Callback &callback, const std::vector<uint32_t> &headers) {
    for (const uint32_t header : headers) {
        const uint32_t flags = header + kHeaderFlags;
        _cpu.write32(flags, (_cpu.read32(flags) & ~kInQueue) | kDone);
        tell(handle, callback, kPlayed, header);
    }
}

void Win16Multimedia::tell(uint16_t handle, const Callback &callback, uint16_t message, uint32_t parameter) {
    if (callback.type == kCallbackWindow) {
        _user.post(uint16_t(callback.target), message, handle, parameter);
    } else if (callback.type == kCallbackTask) {
        _user.post(0, message, handle, parameter);
    } else if (callback.type == kCallbackFunction) {
        const auto high = [](uint32_t v) { return uint16_t(v >> 16); };
        uint32_t ignored = 0;
        if (Error e = _cpu.call(callback.target,
                                {handle, message, high(callback.instance), uint16_t(callback.instance), high(parameter),
                                 uint16_t(parameter), 0, 0},
                                ignored))
            _cpu.abort(e.message);
    }
}

// waveOutOpen(where the handle goes, device, format, callback, instance, flags)
uint32_t Win16Multimedia::openWave(const Arguments &a) {
    constexpr uint32_t kFormatQuery = 1;
    if (a.word(1) && a.word(1) != kMapper)
        return kBadDevice;
    const FarPointer format = a.dword(2);
    const uint32_t flags = a.dword(5);
    if (!_cpu.at(format, 16))
        return kInvalidParameter;
    const WavePlayback::Format wanted = {_cpu.read16(format), _cpu.read16(format + 2), _cpu.read32(format + 4),
                                         _cpu.read16(format + 12), _cpu.read16(format + 14)};
    if (!wanted.playable())
        return kBadFormat;
    if (flags & kFormatQuery)
        return 0;
    const Callback callback = {flags & kCallbackMask, a.dword(3), a.dword(4)};
    if (!_cpu.at(a.dword(0), 2) || callback.type > kCallbackFunction || (callback.type && !callback.target))
        return kInvalidParameter;
    uint16_t handle = 1;
    while (_waves.contains(handle))
        ++handle;
    _waves[handle] = {std::make_unique<WavePlayback>(_mixer, wanted, _volume), callback};
    _cpu.write16(a.dword(0), handle);
    tell(handle, callback, kOpened, 0);
    return 0;
}

uint32_t Win16Multimedia::writeWave(Wave &wave, FarPointer header) {
    const uint32_t flags = _cpu.read32(header + kHeaderFlags);
    if (!(flags & kPrepared))
        return kUnprepared;
    if (flags & kInQueue)
        return kStillPlaying;
    const uint32_t length = _cpu.read32(header + 4);
    const uint8_t *data = _cpu.at(_cpu.read32(header), length);
    if (!data || !wave.playback->write(header, {data, length}, flags, _cpu.read32(header + kHeaderLoops)))
        return kInvalidParameter;
    _cpu.write32(header + kHeaderFlags, (flags & ~kDone) | kInQueue);
    return 0;
}

void Win16Multimedia::provideWaves() {
    provide("waveOutGetNumDevs", {}, [](const Arguments &) { return 1u; });
    provide("waveOutOpen", {4, 2, 4, 4, 4, 4}, [this](const Arguments &a) { return openWave(a); });
    // waveOutGetDevCaps(device, WAVEOUTCAPS, size)
    provide("waveOutGetDevCaps", {2, 4, 2}, [this](const Arguments &a) {
        constexpr uint16_t kSize = 48;
        if (a.word(0) && a.word(0) != kMapper)
            return kBadDevice;
        const FarPointer out = a.dword(1);
        uint8_t *caps = a.word(2) >= kSize ? _cpu.at(out, kSize) : nullptr;
        if (!caps)
            return kInvalidParameter;
        std::fill_n(caps, kSize, uint8_t(0));
        _cpu.write16(out + 4, 0x0100);
        constexpr std::string_view kName = "Reluva PCM output";
        std::memcpy(caps + 6, kName.data(), kName.size());
        _cpu.write32(out + 38, 0x0fff); // PCM at 11, 22 and 44 kHz
        _cpu.write16(out + 42, 2);
        _cpu.write32(out + 44, 0x0c); // WAVECAPS_VOLUME | WAVECAPS_LRVOLUME
        return 0u;
    });
    // The volume is one for every device, by its number or a handle.
    provide("waveOutGetVolume", {2, 4}, [this](const Arguments &a) {
        _cpu.write32(a.dword(1), _volume);
        return 0u;
    });
    provide("waveOutSetVolume", {2, 4}, [this](const Arguments &a) {
        _volume = a.dword(1);
        for (auto &[handle, wave] : _waves)
            wave.playback->setVolume(_volume);
        return 0u;
    });

    // Those for an open device, its handle first.
    const auto add = [this](const char *name, std::initializer_list<uint8_t> sizes,
                            std::function<uint32_t(Wave & wave, const Arguments &a)> function) {
        provide(name, sizes, [this, function = std::move(function)](const Arguments &a) {
            const auto found = _waves.find(a.word(0));
            return found == _waves.end() ? kInvalidHandle : function(found->second, a);
        });
    };
    // And those for a buffer: a WAVEHDR and its size.
    const auto addForBuffer = [&](const char *name, std::function<uint32_t(Wave & wave, FarPointer header)> function) {
        add(name, {2, 4, 2}, [this, function = std::move(function)](Wave &wave, const Arguments &a) {
            const bool whole = a.word(2) >= kHeaderSize && _cpu.at(a.dword(1), kHeaderSize);
            return whole ? function(wave, a.dword(1)) : kInvalidParameter;
        });
    };
    addForBuffer("waveOutPrepareHeader", [this](Wave &, FarPointer header) {
        _cpu.write32(header + kHeaderFlags, _cpu.read32(header + kHeaderFlags) | kPrepared);
        return 0u;
    });
    addForBuffer("waveOutUnprepareHeader", [this](Wave &, FarPointer header) {
        const uint32_t flags = _cpu.read32(header + kHeaderFlags);
        if (flags & kInQueue)
            return kStillPlaying;
        _cpu.write32(header + kHeaderFlags, flags & ~kPrepared);
        return 0u;
    });
    addForBuffer("waveOutWrite", [this](Wave &wave, FarPointer header) { return writeWave(wave, header); });
    add("waveOutReset", {2}, [this](Wave &wave, const Arguments &a) {
        const Callback callback = wave.callback; // the program's function may close it
        finish(a.word(0), callback, wave.playback->reset());
        return 0u;
    });
    add("waveOutClose", {2}, [this](Wave &wave, const Arguments &a) {
        if (wave.playback->isBusy())
            return kStillPlaying;
        const Callback callback = wave.callback;
        _waves.erase(a.word(0));
        tell(a.word(0), callback, kClosed, 0);
        return 0u;
    });
    add("waveOutPause", {2}, [](Wave &wave, const Arguments &) {
        wave.playback->setPaused(true);
        return 0u;
    });
    add("waveOutRestart", {2}, [](Wave &wave, const Arguments &) {
        wave.playback->setPaused(false);
        return 0u;
    });
    add("waveOutBreakLoop", {2}, [](Wave &wave, const Arguments &) {
        wave.playback->breakLoop();
        return 0u;
    });
    // waveOutGetPosition(device, MMTIME, size)
    add("waveOutGetPosition", {2, 4, 2}, [this](Wave &wave, const Arguments &a) {
        const FarPointer time = a.dword(1);
        if (a.word(2) < 6 || !_cpu.at(time, 6))
            return kInvalidParameter;
        uint32_t kind = _cpu.read16(time);
        const uint32_t position = wave.playback->position(kind);
        _cpu.write16(time, uint16_t(kind));
        _cpu.write32(time + 2, position);
        return 0u;
    });
    add("waveOutGetID", {2, 4}, [this](Wave &, const Arguments &a) {
        _cpu.write16(a.dword(1), 0);
        return 0u;
    });
    for (const char *name : {"waveOutGetPitch", "waveOutSetPitch", "waveOutGetPlaybackRate", "waveOutSetPlaybackRate"})
        add(name, {2, 4}, [](Wave &, const Arguments &) { return kNotSupported; });
}

void Win16Multimedia::provideMci() {
    // Every device at once, by the 16-bit number for it.
    const auto device = [](uint16_t id) { return id == 0xffff ? 0xffffffffu : id; };
    provide("mciSendCommand", {2, 2, 4, 4}, [this, device](const Arguments &a) {
        return _mci->command(device(a.word(0)), a.word(1), a.dword(2), a.dword(3));
    });
    // mciSendString(command, answer, its size, the window to notify)
    provide("mciSendString", {4, 4, 2, 2}, [this](const Arguments &a) {
        const uint16_t size = _cpu.at(a.dword(1), a.word(2)) ? a.word(2) : uint16_t(0);
        if (size)
            _cpu.write8(a.dword(1), 0);
        return _mci->string(a.string(0), a.dword(1), size, a.word(3));
    });
    provide("mciExecute", {4}, [this](const Arguments &a) { return _mci->string(a.string(0), 0, 0, 0) ? 0u : 1u; });
    provide("mciGetErrorString", {4, 4, 2}, [this](const Arguments &a) {
        const char *text = mci::errorText(a.dword(0) & 0xffff);
        return text && _mciHost->writeString(a.dword(1), text, a.word(2)) ? 1u : 0u;
    });
    provide("mciGetDeviceID", {4},
            [this](const Arguments &a) -> uint32_t { return uint16_t(_mci->numberOf(a.string(0))); });
}

bool Win16Multimedia::isSounding() const {
    return _soundLength && (_soundLoops || _mciHost->milliseconds() - _soundStarted < _soundLength);
}

void Win16Multimedia::stopSound() {
    _mixer.stop(_sound);
    _sound = audio::kNoSound;
    _soundLength = 0;
}

namespace {

constexpr uint16_t kAsync = 1;
constexpr uint16_t kMemory = 4;
constexpr uint16_t kLoop = 8;
constexpr uint16_t kNoStop = 0x10;

} // namespace

// The WAV file sndPlaySound names; empty if there's none.
std::vector<uint8_t> Win16Multimedia::findSound(FarPointer name, uint16_t flags) const {
    if (flags & kMemory) { // its size is the RIFF chunk's
        const uint32_t size = uint32_t(std::min<uint64_t>(uint64_t(_cpu.read32(name + 4)) + 8, 0xffffffff));
        const uint8_t *data = std::as_const(_cpu).at(name, size);
        return data ? std::vector<uint8_t>(data, data + size) : std::vector<uint8_t>();
    }
    // One of WIN.INI's: a file, a comma and what it's for.
    std::string file = _cpu.string(name);
    if (const std::string event = _process.profileString("sounds", file); !event.empty())
        file = event.substr(0, event.find(','));
    if (file.find('.', file.find_last_of("\\/:") + 1) == std::string::npos)
        file += ".wav";
    const auto path = _mciHost->find(file);
    std::vector<uint8_t> bytes;
    if (path && !readFile(*path, bytes))
        bytes.clear();
    return bytes;
}

bool Win16Multimedia::playSound(FarPointer name, uint16_t flags) {
    if (flags & kNoStop && isSounding())
        return false;
    stopSound();
    if (!name)
        return true;
    auto sound = std::make_shared<audio::Sound>();
    const std::vector<uint8_t> bytes = findSound(name, flags);
    if (bytes.empty() || audio::decodeWav(bytes, *sound) || sound->rate <= 0 || !sound->frames())
        return false;
    // The whole of it is repeated, whatever loop the file has.
    sound->loopStart = 0;
    sound->loopEnd = 0;
    _soundStarted = _mciHost->milliseconds();
    _soundLength = std::max(1u, uint32_t(sound->frames() * 1000 / size_t(sound->rate)));
    _soundLoops = flags & kLoop && flags & kAsync;
    _sound = _mixer.play(std::move(sound), audio::SoundType::kEffects, audio::kMaxVolume, 0, _soundLoops);
    if (!(flags & kAsync))
        _user.waitUntil([this] { return !isSounding(); });
    return true;
}

} // namespace reluva::x86
