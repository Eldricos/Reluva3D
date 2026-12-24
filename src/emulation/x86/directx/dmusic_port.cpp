// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectMusic's lower half: its master clock, buffers of timed MIDI
// messages, and the port that plays them.

#include "emulation/x86/directx/dmusic_state.h"
#include "emulation/x86/sound_lines.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace reluva::x86::dmusic {

namespace {

// The one master clock, under an identifier of Reluva's own: the headers
// don't give Windows', which programs only pass back.
constexpr const char *kSystemClock = "{ee59f7cc-1e65-4081-9c8c-5ba2f2545ae8}";
constexpr const char *kMidiFormat = "{1d262760-e957-11cf-a5d6-28db04c10000}"; // KSDATAFORMAT_SUBTYPE_MIDI
constexpr int kChannelsInGroup = 16;
constexpr double kUnitsInSecond = 1e7;

// DMUS_EVENTHEADER: the event's bytes, its channel group, its time after
// the buffer's start, and flags.
constexpr uint32_t kHeaderSize = 20;
uint32_t paddedSize(uint32_t bytes) {
    return (kHeaderSize + bytes + 7) & ~7u;
}

} // namespace

// --- the master clock ---

std::optional<uint32_t> Clock::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "GetTime") {
        if (!c.valid(c.arg(1), 8))
            return kEPointer;
        put64(c, c.arg(1), _s->now() + ahead);
        return kSOk;
    }
    if (m == "AdviseTime") { // (base, time after it, event, cookie)
        const auto wide = [&](int n) { return int64_t(uint64_t(c.arg(n)) | uint64_t(c.arg(n + 1)) << 32); };
        const int64_t at = wide(1) + wide(3);
        const uint32_t cookie = ++_lastAdvice;
        _advised.insert(cookie);
        _s->process.signalEventWhen(c.arg(5), [weak = std::weak_ptr<Clock>(self<Clock>()), cookie, at] {
            const auto clock = weak.lock();
            return clock && clock->_advised.count(cookie) && clock->_s->now() + clock->ahead >= at;
        });
        put32(c, c.arg(6), cookie);
        return kSOk;
    }
    if (m == "Unadvise")
        return _advised.erase(c.arg(1)) ? kSOk : kSFalse;
    return kENotImpl; // AdvisePeriodic
}

// --- buffers ---

MusicBuffer::~MusicBuffer() {
    _s->process.memory().free(bytes);
}

std::optional<MusicBuffer::Event> MusicBuffer::event(uint32_t &at) const {
    const Cpu &c = _s->cpu;
    if (at + kHeaderSize > used)
        return std::nullopt;
    const uint32_t from = bytes + at;
    Event e{};
    e.length = c.read32(from);
    if (e.length > used - at - kHeaderSize)
        return std::nullopt;
    e.group = c.read32(from + 4);
    e.time = start.value_or(0) + int64_t(uint64_t(c.read32(from + 8)) | uint64_t(c.read32(from + 12)) << 32);
    e.data = from + kHeaderSize;
    at += paddedSize(e.length);
    return e;
}

uint32_t MusicBuffer::pack(int64_t time, uint32_t group, const std::vector<uint8_t> &data) {
    Cpu &c = _s->cpu;
    const uint32_t total = paddedSize(uint32_t(data.size()));
    if (total > size - used)
        return kBufferFull;
    if (!start)
        start = time;
    const uint32_t to = bytes + used;
    c.write32(to, uint32_t(data.size()));
    c.write32(to + 4, group);
    put64(c, to + 8, time - *start);
    c.write32(to + 16, 1); // DMUS_EVENT_STRUCTURED
    std::copy(data.begin(), data.end(), c.memory().data() + to + kHeaderSize);
    used += total;
    return kSOk;
}

std::optional<uint32_t> MusicBuffer::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    const auto wide = [&](int n) { return int64_t(uint64_t(c.arg(n)) | uint64_t(c.arg(n + 1)) << 32); };
    const auto got = [&](uint32_t value) {
        if (!c.valid(c.arg(1), 4))
            return kEPointer;
        c.write32(c.arg(1), value);
        return kSOk;
    };
    if (m == "Flush") {
        used = next = 0;
        start.reset();
        return kSOk;
    }
    if (m == "TotalTime") {
        if (!c.valid(c.arg(1), 8))
            return kEPointer;
        int64_t last = 0;
        uint32_t at = 0;
        while (const auto e = event(at))
            last = std::max(last, e->time - start.value_or(0));
        put64(c, c.arg(1), last);
        return kSOk;
    }
    if (m == "PackStructured") { // (time, group, message)
        const uint32_t message = c.arg(4);
        const uint32_t status = message & 0xff;
        if (status < 0x80 || status >= 0xf0)
            return kInvalidEvent;
        std::vector<uint8_t> data = {uint8_t(message), uint8_t(message >> 8), uint8_t(message >> 16)};
        if ((status & 0xe0) == 0xc0)
            data.pop_back();
        return pack(wide(1), c.arg(3), data);
    }
    if (m == "PackUnstructured") { // (time, group, bytes, data)
        const uint32_t length = c.arg(4);
        if (!length || !c.valid(c.arg(5), length))
            return kEPointer;
        const uint8_t *from = c.memory().data() + c.arg(5);
        const uint32_t result = pack(wide(1), c.arg(3), std::vector<uint8_t>(from, from + length));
        if (result == kSOk)
            c.write32(bytes + used - paddedSize(length) + 16, 0);
        return result;
    }
    if (m == "ResetReadPtr") {
        next = 0;
        return kSOk;
    }
    if (m == "GetNextEvent") {
        const auto e = event(next);
        if (!e)
            return kSFalse;
        put64(c, c.arg(1), e->time);
        put32(c, c.arg(2), e->group);
        put32(c, c.arg(3), e->length);
        put32(c, c.arg(4), e->data);
        return kSOk;
    }
    if (m == "GetRawBufferPtr")
        return got(bytes);
    if (m == "GetUsedBytes")
        return got(used);
    if (m == "GetMaxBytes")
        return got(size);
    if (m == "GetStartTime") {
        if (!c.valid(c.arg(1), 8))
            return kEPointer;
        if (!start)
            return kBufferEmpty;
        put64(c, c.arg(1), *start);
        return kSOk;
    }
    if (m == "GetBufferFormat") {
        ComHost::writeGuid(c, c.arg(1), format);
        return kSOk;
    }
    if (m == "SetStartTime") {
        start = wide(1);
        return kSOk;
    }
    if (m == "SetUsedBytes") {
        if (c.arg(1) > size)
            return kBufferFull;
        used = c.arg(1);
        return kSOk;
    }
    return std::nullopt;
}

// --- what's heard ---

Output::Output(DirectMusic::State *shared)
    : state(shared), player(std::make_shared<audio::DmPerformance>(state->mixer.outputRate(), nullptr)) {
    player->setInstruments(state->instruments);
    // As a General MIDI synthesizer starts: every channel a piano, but the drums'.
    for (int channel = 0; channel < audio::DmPerformance::kChannels; ++channel)
        player->addMessage(0, channel, 0xc0, 0, 0);
    handle = state->mixer.playOutput(player, audio::SoundType::kMusic);
    state->outputs.insert(this);
    applyVolume();
}

Output::~Output() {
    state->outputs.erase(this);
    state->mixer.stop(handle);
}

void Output::applyVolume() const {
    state->lines->apply(state->mixer, handle, SoundLines::kWave);
    player->setVolume(volume);
}

// --- the port ---

uint32_t Port::writeCaps(Cpu &c, uint32_t at) {
    constexpr uint32_t kSize = 308;
    constexpr uint32_t kDls = 0x1;
    constexpr uint32_t kSoftware = 0x4;
    constexpr uint32_t kDirectSound = 0x80;
    constexpr uint32_t kShareable = 0x100;
    if (!c.valid(at, kSize))
        return kEPointer;
    std::memset(c.memory().data() + at + 4, 0, kSize - 4);
    c.write32(at + 4, kDls | kSoftware | kDirectSound | kShareable);
    ComHost::writeGuid(c, at + 8, kClsidSynth);
    c.write32(at + 24, 1);          // DMUS_PC_OUTPUTCLASS
    c.write32(at + 28, 1);          // DMUS_PORT_USER_MODE_SYNTH
    c.write32(at + 32, 0x7fffffff); // DMUS_PC_SYSTEMMEMORY
    c.write32(at + 36, kMostGroups);
    c.write32(at + 40, 1000); // voices: there's no limit
    c.write32(at + 44, 2);
    writeWide(c, at + 52, "Microsoft Synthesizer", 128);
    return kSOk;
}

void Port::attach(std::shared_ptr<Output> output, SlotOf slotOf) {
    _output = std::move(output);
    _slotOf = std::move(slotOf);
    for (const auto &[patch, p] : _patches)
        _output->player->setPatch(patch, p.collection, p.instrument);
}

void Port::detach(const Output *output) {
    if (_output.get() != output)
        return;
    _output.reset();
    _slotOf = nullptr;
}

std::shared_ptr<DownloadedInstrument> Port::download(const Instrument &instrument) {
    Patch &p = _patches[instrument.patch];
    p.collection = instrument.collection;
    p.instrument = instrument.data;
    ++p.times;
    if (_output)
        _output->player->setPatch(instrument.patch, p.collection, p.instrument);
    auto made = std::make_shared<DownloadedInstrument>(_s);
    made->patch = instrument.patch;
    return made;
}

uint32_t Port::unload(DownloadedInstrument *instrument) {
    if (!instrument)
        return kEPointer;
    const auto it = _patches.find(instrument->patch);
    if (it == _patches.end())
        return kNotDownloaded;
    if (--it->second.times > 0)
        return kSOk;
    _patches.erase(it);
    if (_output)
        _output->player->setPatch(instrument->patch, nullptr, nullptr);
    return kSOk;
}

uint32_t Port::play(const MusicBuffer &buffer) {
    if (!active)
        return kSOk; // as if it had been played to nobody
    if (!_output)
        attach(std::make_shared<Output>(_s), [](uint32_t group) { return int(group) - 1; });
    audio::DmPerformance &player = *_output->player;
    const Cpu &c = _s->cpu;
    const int64_t now = _s->now();
    uint32_t at = 0;
    while (const auto e = buffer.event(at)) {
        const uint32_t status = e->length ? c.read8(e->data) : 0;
        const bool isPlayed = status >= 0x80 && status < 0xf0 && e->length <= 3 && e->group && e->group <= groups;
        const int slot = isPlayed ? _slotOf(e->group) : -1;
        if (slot < 0)
            continue;
        player.addMessage(player.tickIn(double(e->time - now) / kUnitsInSecond),
                          slot * kChannelsInGroup + int(status & 15), int(status & 0xf0),
                          e->length > 1 ? c.read8(e->data + 1) : 0, e->length > 2 ? c.read8(e->data + 2) : 0);
    }
    return kSOk;
}

std::optional<uint32_t> Port::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "PlayBuffer") {
        const auto *buffer = _s->com.as<MusicBuffer>(c.arg(1));
        return buffer ? play(*buffer) : kEPointer;
    }
    if (m == "SetReadNotificationHandle" || m == "Read")
        return kNotCapture;
    if (m == "DownloadInstrument") { // (instrument, downloaded, note ranges, their count)
        const auto *instrument = _s->com.as<Instrument>(c.arg(1));
        return instrument ? _s->give(c.arg(2), download(*instrument), _s->in.downloaded) : kEPointer;
    }
    if (m == "UnloadInstrument")
        return unload(_s->com.as<DownloadedInstrument>(c.arg(1)));
    if (m == "GetLatencyClock") {
        auto clock = std::make_shared<Clock>(_s);
        clock->ahead = kLatency;
        return _s->give(c.arg(1), clock, _s->in.clock);
    }
    if (m == "GetRunningStats") {
        const uint32_t to = c.arg(1);
        if (!c.valid(to, 32))
            return kEPointer;
        std::memset(c.memory().data() + to + 4, 0, 28);
        c.write32(to + 4, 0x20 | 0x8); // notes lost, none, and free memory
        c.write32(to + 24, 0x7fffffff);
        return kSOk;
    }
    if (m == "Compact" || m == "SetDirectSound")
        return kSOk;
    if (m == "GetCaps")
        return writeCaps(c, c.arg(1));
    if (m == "DeviceIoControl")
        return kENotImpl;
    if (m == "SetNumChannelGroups") {
        if (!c.arg(1) || c.arg(1) > kMostGroups)
            return kEInvalidArg;
        groups = c.arg(1);
        return kSOk;
    }
    if (m == "GetNumChannelGroups") {
        if (!c.valid(c.arg(1), 4))
            return kEPointer;
        c.write32(c.arg(1), groups);
        return kSOk;
    }
    if (m == "Activate") {
        active = c.arg(1) != 0;
        return kSOk;
    }
    if (m == "SetChannelPriority" || m == "GetChannelPriority") { // (group, channel, priority)
        if (!c.arg(1) || c.arg(1) > groups || c.arg(2) >= uint32_t(kChannelsInGroup))
            return kEInvalidArg;
        // Kept only to be asked for: no voices are ever taken from a channel.
        const std::pair<uint32_t, uint32_t> channel(c.arg(1), c.arg(2));
        if (m == "SetChannelPriority") {
            _priorities[channel] = c.arg(3);
            return kSOk;
        }
        if (!c.valid(c.arg(3), 4))
            return kEPointer;
        const auto set = _priorities.find(channel);
        c.write32(c.arg(3), set == _priorities.end() ? 0 : set->second);
        return kSOk;
    }
    if (m == "GetFormat") { // (WAVEFORMATEX, its size, the buffer's size)
        constexpr uint32_t kFormatSize = 18;
        const uint32_t rate = uint32_t(_s->mixer.outputRate());
        const uint32_t to = c.arg(1);
        const uint32_t asked = c.arg(2);
        if (!c.valid(asked, 4))
            return kEPointer;
        const uint32_t room = c.read32(asked);
        c.write32(asked, kFormatSize);
        put32(c, c.arg(3), rate * 4); // a second
        if (!to)
            return kSOk;
        if (room < 16 || !c.valid(to, std::min(room, kFormatSize)))
            return kEPointer;
        c.write16(to, 1);
        c.write16(to + 2, 2);
        c.write32(to + 4, rate);
        c.write32(to + 8, rate * 4);
        c.write16(to + 12, 4);
        c.write16(to + 14, 16);
        if (room >= kFormatSize)
            c.write16(to + 16, 0);
        return kSOk;
    }
    return std::nullopt;
}

// --- IDirectMusic ---

std::shared_ptr<Port> Music::makePort() {
    auto port = std::make_shared<Port>(_s);
    ports.erase(std::remove_if(ports.begin(), ports.end(), [](const auto &p) { return p.expired(); }), ports.end());
    ports.push_back(port);
    return port;
}

std::optional<uint32_t> Music::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "EnumPort")
        return c.arg(1) ? kSFalse : Port::writeCaps(c, c.arg(2));
    if (m == "CreateMusicBuffer") {
        const uint32_t description = c.arg(1);
        if (!c.valid(description, 28))
            return kEPointer;
        auto buffer = std::make_shared<MusicBuffer>(_s);
        buffer->size = (c.read32(description + 24) + 3) & ~3u;
        buffer->bytes = buffer->size ? _s->process.memory().alloc(buffer->size) : 0;
        if (!buffer->bytes)
            return buffer->size ? kEOutOfMemory : kEInvalidArg;
        buffer->format = ComHost::guid(c, description + 8);
        if (buffer->format == kNullGuid)
            buffer->format = kMidiFormat;
        return _s->give(c.arg(2), buffer, _s->in.buffer);
    }
    if (m == "CreatePort") { // (which, DMUS_PORTPARAMS, out, outer)
        const std::string which = ComHost::guid(c, c.arg(1));
        if (c.arg(1) && which != kNullGuid && which != kClsidSynth)
            return kEInvalidArg;
        const uint32_t p = c.arg(2);
        const auto port = makePort();
        bool changed = false;
        if (c.valid(p, 32)) {
            const uint32_t valid = c.read32(p + 4);
            const auto asked = [&](uint32_t flag, uint32_t at, uint32_t least, uint32_t most) {
                const uint32_t value = c.read32(p + at);
                if (!(valid & flag))
                    return least;
                if (value < least || value > most) {
                    c.write32(p + at, std::clamp(value, least, most));
                    changed = true;
                }
                return std::clamp(value, least, most);
            };
            asked(0x1, 8, 1, 1000); // voices
            port->groups = asked(0x2, 12, 1, Port::kMostGroups);
            asked(0x4, 16, 1, 2); // audio channels
            asked(0x8, 20, 11025, 44100);
        }
        const uint32_t result = _s->give(c.arg(3), port, _s->in.port);
        return result == kSOk && changed ? kSFalse : result;
    }
    if (m == "EnumMasterClock") {
        constexpr uint32_t kSize = 24 + 256;
        const uint32_t to = c.arg(2);
        if (c.arg(1))
            return kSFalse;
        if (!c.valid(to, kSize))
            return kEPointer;
        c.write32(to + 4, 0); // DMUS_CLOCK_SYSTEM
        ComHost::writeGuid(c, to + 8, kSystemClock);
        writeWide(c, to + 24, "System Clock", 128);
        return kSOk;
    }
    if (m == "GetMasterClock") {
        if (c.arg(1))
            ComHost::writeGuid(c, c.arg(1), kSystemClock);
        return c.arg(2) ? _s->give(c.arg(2), std::make_shared<Clock>(_s), _s->in.clock) : kSOk;
    }
    if (m == "SetMasterClock")
        return ComHost::guid(c, c.arg(1)) == kSystemClock ? kSOk : kEInvalidArg;
    if (m == "Activate") {
        for (const auto &each : ports)
            if (const auto port = each.lock())
                port->active = c.arg(1) != 0;
        return kSOk;
    }
    if (m == "GetDefaultPort") {
        ComHost::writeGuid(c, c.arg(1), kClsidSynth);
        return kSOk;
    }
    if (m == "SetDirectSound")
        return kSOk;
    return std::nullopt;
}

} // namespace reluva::x86::dmusic
