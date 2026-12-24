// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectMusic's performance: segments started and stopped, messages, its
// times, and its notifications.

#include "common/maths.h"
#include "emulation/x86/directx/dmusic_state.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace reluva::x86::dmusic {

using audio::DmNotice;
using audio::DmPerformance;

namespace {

constexpr double kUnitsInSecond = 1e7;
constexpr int kChannelsInGroup = 16;
constexpr uint32_t kEveryChannel = 0xffffffff; // DMUS_PCHANNEL_BROADCAST_PERFORMANCE

constexpr const char *kSegmentNotice = "{d2ac2899-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kMeasureNotice = "{d2ac289a-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kChordNotice = "{d2ac289b-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kCommandNotice = "{d2ac289c-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kPerformanceNotice = "{81f75bc5-4e5d-11d2-bcc7-00a0c922e6eb}";

constexpr const char *kMasterTempo = "{d2ac28b0-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kMasterVolume = "{d2ac28b1-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kMasterGroove = "{d2ac28b2-b39b-11d1-8704-00600893b1bd}";

// DMUS_PMSG's fields, and where a kind's own begin.
constexpr uint32_t kAtTime = 8;
constexpr uint32_t kAtMusicTime = 16;
constexpr uint32_t kAtFlags = 20;
constexpr uint32_t kAtChannel = 24;
constexpr uint32_t kAtTool = 32;
constexpr uint32_t kAtGraph = 36;
constexpr uint32_t kAtType = 40;
constexpr uint32_t kAtUser = 52;
constexpr uint32_t kMessageSize = 56;
constexpr uint32_t kFlagReferenceTime = 0x1;
constexpr uint32_t kFlagMusicTime = 0x2;
constexpr uint32_t kNotificationType = 3;

const char *typeOf(DmNotice::Kind kind) {
    switch (kind) {
    case DmNotice::Kind::kSegment:
        return kSegmentNotice;
    case DmNotice::Kind::kPerformance:
        return kPerformanceNotice;
    case DmNotice::Kind::kMeasureBeat:
        return kMeasureNotice;
    case DmNotice::Kind::kCommand:
        return kCommandNotice;
    case DmNotice::Kind::kChord:
        break;
    }
    return kChordNotice;
}

// The chord of a DMUS_CHORD_KEY that has a level: the first with it, or
// else the first.
std::optional<audio::DmChord> readChord(const Cpu &c, uint32_t at, uint32_t level) {
    constexpr uint32_t kSize = 204;
    constexpr uint32_t kSubChordSize = 20;
    if (!c.valid(at, kSize))
        return std::nullopt;
    const uint32_t count = std::min<uint32_t>(8, c.read8(at + 35));
    if (!count)
        return std::nullopt;
    uint32_t from = at + 36;
    for (uint32_t i = 0; i < count; ++i)
        if (c.read32(at + 36 + i * kSubChordSize + 12) >> (level & 31) & 1) {
            from = at + 36 + i * kSubChordSize;
            break;
        }
    audio::DmChord chord;
    chord.chordPattern = c.read32(from);
    chord.scalePattern = c.read32(from + 4);
    if (!chord.scalePattern)
        chord.scalePattern = c.read32(at + 196);
    chord.chordRoot = c.read8(from + 16);
    chord.scaleRoot = c.read8(from + 17);
    return chord;
}

} // namespace

DmPerformance::Boundary boundaryOf(uint32_t flags, const audio::DmSegment *segment) {
    if ((flags & kDefault) && segment)
        flags = segment->resolution;
    if (flags & kMeasure)
        return DmPerformance::Boundary::kMeasure;
    if (flags & kBeat)
        return DmPerformance::Boundary::kBeat;
    return flags & kGrid ? DmPerformance::Boundary::kGrid : DmPerformance::Boundary::kNow;
}

// --- set-up ---

Performance::~Performance() {
    closeDown();
    for (const auto &[message, size] : _messages)
        _s->process.memory().free(message);
}

uint32_t Performance::initialise(uint32_t musicOut) {
    if (output)
        return kAlreadyInited;
    Cpu &c = _s->cpu;
    if (musicOut && !c.valid(musicOut, 4))
        return kEPointer;
    if (const uint32_t given = musicOut ? c.read32(musicOut) : 0) {
        _music = _s->com.shared<Music>(given);
        if (!_music)
            return kEPointer;
    } else {
        _music = std::make_shared<Music>(_s);
        if (musicOut)
            _s->give(musicOut, _music, _s->in.music);
    }
    output = std::make_shared<Output>(_s);
    // A channel is silent until a port's is assigned to it.
    for (uint32_t channel = 0; channel < uint32_t(DmPerformance::kChannels); ++channel)
        output->player->mapChannel(channel, -1);
    output->player->keepNotices(true, _prepareMs / 1000.0);
    for (const auto &[type, data] : _globals)
        setGlobal(type, data);
    return kSOk;
}

void Performance::closeDown() {
    if (output)
        output->player->stop();
    for (const auto &each : _ports)
        each->port->detach(output.get());
    _ports.clear();
    _channels.clear();
    states.clear();
    _notices.clear();
    _graph.reset();
    output.reset();
    _music.reset();
    _nextSlot = 0;
}

std::optional<uint32_t> Performance::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (&iface == &_s->in.graph) {
        if (!_graph)
            _graph = std::make_shared<Graph>(_s);
        return _graph->invoke(iface, index, c);
    }
    if (m == "Init")
        return initialise(c.arg(1));
    if (m == "CloseDown") {
        closeDown();
        return kSOk;
    }
    if (m == "GetGraph")
        return _graph ? _s->give(c.arg(1), _graph, _s->in.graph) : kNotFound;
    if (m == "SetGraph") {
        _graph = _s->com.shared<Graph>(c.arg(1));
        return kSOk;
    }
    for (const auto part : {&Performance::messages, &Performance::parameters, &Performance::times,
                            &Performance::portsAndChannels, &Performance::playback})
        if (const auto result = (this->*part)(m, c))
            return result;
    return std::nullopt;
}

// --- ports and channels ---

Performance::Attached *Performance::attached(const Port *port) const {
    for (const auto &each : _ports)
        if (each->port.get() == port)
            return each.get();
    return nullptr;
}

int Performance::slotOf(Attached &attached, uint32_t group) {
    const auto found = attached.slots.find(group);
    if (found != attached.slots.end())
        return found->second;
    if (!group || group > attached.port->groups || (_nextSlot + 1) * kChannelsInGroup > DmPerformance::kChannels)
        return -1;
    return attached.slots[group] = _nextSlot++;
}

uint32_t Performance::addPort(uint32_t pointer) {
    if (!output)
        return kNotInit;
    std::shared_ptr<Port> port = _s->com.shared<Port>(pointer);
    if (pointer && !port)
        return kEPointer;
    if (!port) {
        port = _music->makePort();
        port->active = true;
    }
    if (attached(port.get()))
        return kSOk;
    _ports.push_back(std::make_unique<Attached>());
    Attached *made = _ports.back().get();
    made->port = port;
    port->attach(output, [this, made](uint32_t group) { return slotOf(*made, group); });
    if (!pointer)
        for (uint32_t channel = 0; channel < uint32_t(kChannelsInGroup); ++channel) {
            const Channel to{port, 1, channel, slotOf(*made, 1) * kChannelsInGroup + int(channel)};
            _channels[channel] = to;
            output->player->mapChannel(channel, to.to);
        }
    return kSOk;
}

void Performance::removePort(const Attached *gone) {
    for (auto it = _channels.begin(); it != _channels.end();) {
        if (it->second.port != gone->port) {
            ++it;
            continue;
        }
        output->player->mapChannel(it->first, -1);
        it = _channels.erase(it);
    }
    gone->port->detach(output.get());
    _ports.erase(std::find_if(_ports.begin(), _ports.end(), [&](const auto &each) { return each.get() == gone; }));
}

uint32_t Performance::assign(uint32_t channel, uint32_t port, uint32_t group, uint32_t midiChannel) {
    Attached *to = attached(_s->com.as<Port>(port));
    if (!port || !to || midiChannel >= uint32_t(kChannelsInGroup) || channel >= kEveryChannel - 4)
        return kEInvalidArg;
    const int slot = slotOf(*to, group);
    const Channel made{to->port, group, midiChannel, slot < 0 ? -1 : slot * kChannelsInGroup + int(midiChannel)};
    _channels[channel] = made;
    output->player->mapChannel(channel, made.to);
    return slot < 0 ? kSFalse : kSOk;
}

std::vector<int> Performance::channelsOf(uint32_t number) const {
    std::vector<int> out;
    for (const auto &[each, channel] : _channels)
        if ((each == number || number == kEveryChannel) && channel.to >= 0)
            out.push_back(channel.to);
    return out;
}

std::optional<uint32_t> Performance::portsAndChannels(std::string_view m, Cpu &c) {
    if (m == "AddPort")
        return addPort(c.arg(1));
    if (m == "RemovePort") {
        const auto *port = _s->com.as<Port>(c.arg(1));
        const Attached *gone = port ? attached(port) : nullptr;
        if (!gone)
            return port ? kEInvalidArg : kEPointer;
        removePort(gone);
        return kSOk;
    }
    if (m == "AssignPChannel") // (channel, port, group, MIDI channel)
        return assign(c.arg(1), c.arg(2), c.arg(3), c.arg(4));
    if (m == "AssignPChannelBlock") { // (block, port, group)
        uint32_t result = kSOk;
        for (uint32_t channel = 0; channel < uint32_t(kChannelsInGroup); ++channel)
            result =
                std::max(result, assign(c.arg(1) * uint32_t(kChannelsInGroup) + channel, c.arg(2), c.arg(3), channel));
        return result;
    }
    if (m == "PChannelInfo") { // (channel, port, group, MIDI channel)
        const auto found = _channels.find(c.arg(1));
        if (found == _channels.end())
            return kEInvalidArg;
        put32(c, c.arg(3), found->second.group);
        put32(c, c.arg(4), found->second.channel);
        return c.arg(2) ? _s->give(c.arg(2), found->second.port, _s->in.port) : kSOk;
    }
    if (m == "DownloadInstrument") { // (instrument, channel, downloaded, ranges, count, port, group, MIDI channel)
        const auto *instrument = _s->com.as<Instrument>(c.arg(1));
        const auto found = _channels.find(c.arg(2));
        if (!instrument)
            return kEPointer;
        if (found == _channels.end())
            return kEInvalidArg;
        put32(c, c.arg(7), found->second.group);
        put32(c, c.arg(8), found->second.channel);
        if (c.arg(6))
            _s->give(c.arg(6), found->second.port, _s->in.port);
        return _s->give(c.arg(3), found->second.port->download(*instrument), _s->in.downloaded);
    }
    return std::nullopt;
}

// --- playing ---

double Performance::startTick(int64_t time, uint32_t flags) const {
    const DmPerformance &player = *output->player;
    // A primary or controlling segment's messages may be queued already up
    // to the queue time; a secondary one's need only be ahead of what the
    // port has taken.
    const bool isAheadOnly = (flags & kSecondary) && !(flags & kControl);
    double seconds = double(Port::kLatency) / kUnitsInSecond + (isAheadOnly ? 0 : _bumperMs / 1000.0);
    if (flags & kAfterPrepareTime)
        seconds = std::max(seconds, _prepareMs / 1000.0);
    const double earliest = player.tickIn(seconds);
    if (!time)
        return earliest;
    const double asked =
        flags & kReferenceTime ? player.tickIn(double(time - _s->now()) / kUnitsInSecond) : double(int32_t(time));
    return std::max(asked, earliest);
}

std::shared_ptr<SegmentState> Performance::play(const std::shared_ptr<Segment> &segment, uint32_t flags, int64_t time) {
    auto state = std::make_shared<SegmentState>(_s);
    state->segment = segment;
    state->data = segment->data;
    state->performance = self<Performance>();
    state->secondary = (flags & kSecondary) != 0;
    state->control = (flags & kControl) != 0;
    DmPerformance::Start how;
    how.tick = startTick(time, flags);
    how.boundary = boundaryOf(flags, segment->data.get());
    how.secondary = state->secondary;
    how.control = state->control;
    how.queued = (flags & kQueue) && !state->secondary;
    state->beginning = how.tick;
    state->playing = output->player->start(state->data, how);
    states.push_back(state);
    auto &theirs = segment->states;
    theirs.erase(std::remove_if(theirs.begin(), theirs.end(), [](const auto &w) { return w.expired(); }), theirs.end());
    theirs.push_back(state);
    return state;
}

std::shared_ptr<SegmentState> Performance::primary() const {
    const uint32_t playing = output ? output->player->primary() : 0;
    for (const auto &state : states)
        if (playing && state->playing == playing)
            return state;
    return nullptr;
}

std::shared_ptr<SegmentState> Performance::controlling() const {
    std::shared_ptr<SegmentState> found = primary();
    for (const auto &state : states) {
        const auto position = output->player->position(state->playing);
        if (state->secondary && state->control && position && !position->waiting)
            found = state;
    }
    return found;
}

uint32_t Performance::stop(uint32_t segment, uint32_t state, int time, uint32_t flags) {
    const auto ofSegment = _s->com.shared<Segment>(segment);
    const auto one = _s->com.shared<SegmentState>(state);
    if ((segment && !ofSegment) || (state && !one))
        return kEPointer;
    if (!output)
        return kSOk;
    if (!ofSegment && !one) {
        output->player->stop(0, time, boundaryOf(flags & ~kDefault, nullptr));
        return kSOk;
    }
    const auto from = ofSegment ? ofSegment->data : one->data;
    for (const auto &each : states)
        if (each == one || (ofSegment && each->segment == ofSegment))
            output->player->stop(each->playing, time, boundaryOf(flags, from.get()));
    return kSOk;
}

std::optional<uint32_t> Performance::playback(std::string_view m, Cpu &c) {
    if (m == "PlaySegment") { // (segment, flags, time, out)
        const auto segment = _s->com.shared<Segment>(c.arg(1));
        if (!segment)
            return kEPointer;
        if (!output)
            return kNoMasterClock;
        const auto state = play(segment, c.arg(2), int64_t(uint64_t(c.arg(3)) | uint64_t(c.arg(4)) << 32));
        return c.arg(5) ? _s->give(c.arg(5), state, _s->in.segmentState) : kSOk;
    }
    if (m == "Stop")
        return stop(c.arg(1), c.arg(2), int(c.arg(3)), c.arg(4));
    if (m == "GetSegmentState") {
        if (!c.valid(c.arg(1), 4))
            return kEPointer;
        c.write32(c.arg(1), 0);
        const auto found = primary();
        return found ? _s->give(c.arg(1), found, _s->in.segmentState) : kNotFound;
    }
    if (m == "IsPlaying") {
        if (!c.arg(1) && !c.arg(2))
            return kEPointer;
        if (!output)
            return kNoMasterClock;
        const auto segment = _s->com.shared<Segment>(c.arg(1));
        const auto one = _s->com.shared<SegmentState>(c.arg(2));
        for (const auto &state : states) {
            const auto position = output->player->position(state->playing);
            if (position && !position->waiting && ((segment && state->segment == segment) || state == one))
                return kSOk;
        }
        return kSFalse;
    }
    if (m == "Invalidate") // the music is composed as it plays, so nothing is out of date
        return output ? kSOk : kNoMasterClock;
    return std::nullopt;
}

// --- times ---

std::optional<uint32_t> Performance::times(std::string_view m, Cpu &c) {
    const auto got = [&](uint32_t value) {
        if (!c.valid(c.arg(1), 4))
            return kEPointer;
        c.write32(c.arg(1), value);
        return kSOk;
    };
    if (m == "SetPrepareTime") {
        _prepareMs = c.arg(1);
        if (output)
            output->player->keepNotices(true, _prepareMs / 1000.0);
        return kSOk;
    }
    if (m == "GetPrepareTime")
        return got(_prepareMs);
    if (m == "SetBumperLength") {
        _bumperMs = c.arg(1);
        return kSOk;
    }
    if (m == "GetBumperLength")
        return got(_bumperMs);
    if (m == "AdjustTime") {
        // By what clocks drift: Reluva's music time is the sound's own.
        const int64_t by = int64_t(uint64_t(c.arg(1)) | uint64_t(c.arg(2)) << 32);
        return std::llabs(by) <= int64_t(kUnitsInSecond) ? kSOk : kEInvalidArg;
    }
    if (m == "RhythmToTime") { // (measure, beat, grid, offset, time signature, out)
        const uint32_t from = c.arg(5);
        if (!c.valid(from, 8) || !c.valid(c.arg(6), 4))
            return kEPointer;
        audio::DmTimeSig sig;
        sig.beatsPerMeasure = c.read8(from + 4);
        sig.beat = c.read8(from + 5);
        sig.gridsPerBeat = std::max<int>(1, c.read16(from + 6));
        c.write32(c.arg(6), uint32_t(int(c.read32(from)) + int(c.arg(1) & 0xffff) * sig.measureTicks() +
                                     int(c.arg(2) & 0xff) * sig.beatTicks() + sig.gridTicks(int(c.arg(3) & 0xff)) +
                                     int16_t(c.arg(4))));
        return kSOk;
    }
    const bool isTime = m == "GetTime" || m == "MusicToReferenceTime" || m == "ReferenceToMusicTime" ||
                        m == "GetLatencyTime" || m == "GetQueueTime" || m == "GetResolvedTime" || m == "TimeToRhythm";
    if (!isTime)
        return std::nullopt;
    if (!output)
        return kNoMasterClock;
    const DmPerformance &player = *output->player;
    const int64_t now = _s->now();
    const auto referenceAt = [&](double tick) {
        return now + int64_t(std::llround(player.secondsTo(tick) * kUnitsInSecond));
    };
    const auto tickAt = [&](int64_t time) { return player.tickIn(double(time - now) / kUnitsInSecond); };
    const auto toTicks = [](double tick) { return uint32_t(int32_t(std::lround(tick))); };
    if (m == "GetTime") {
        put64(c, c.arg(1), now);
        put32(c, c.arg(2), toTicks(player.tick()));
        return kSOk;
    }
    if (m == "GetLatencyTime" || m == "GetQueueTime") {
        if (!c.valid(c.arg(1), 8))
            return kEPointer;
        put64(c, c.arg(1), now + Port::kLatency + (m == "GetQueueTime" ? int64_t(_bumperMs) * 10000 : 0));
        return kSOk;
    }
    if (m == "MusicToReferenceTime") {
        if (!c.valid(c.arg(2), 8))
            return kEPointer;
        put64(c, c.arg(2), referenceAt(int(c.arg(1))));
        return kSOk;
    }
    if (m == "ReferenceToMusicTime" || m == "GetResolvedTime") {
        const int64_t time = int64_t(uint64_t(c.arg(1)) | uint64_t(c.arg(2)) << 32);
        const bool isMusic = m == "ReferenceToMusicTime";
        if (!c.valid(c.arg(3), isMusic ? 4 : 8))
            return kEPointer;
        if (isMusic)
            c.write32(c.arg(3), toTicks(tickAt(time)));
        else
            put64(c, c.arg(3), referenceAt(player.resolve(tickAt(time), boundaryOf(c.arg(4), nullptr))));
        return kSOk;
    }
    // TimeToRhythm: (time, time signature, measure, beat, grid, offset).
    audio::DmTimeSig sig;
    int within = int(c.arg(1));
    int measure = 0;
    const auto state = controlling();
    if (const auto position = state ? player.position(state->playing) : std::nullopt) {
        within -= int(std::lround(position->beginning));
        const auto [start, number] = state->data->measureAt(within);
        sig = state->data->timeSigAt(within);
        measure = number;
        within -= start;
    } else {
        measure = within / sig.measureTicks();
        within %= sig.measureTicks();
    }
    within = std::max(0, within);
    const uint32_t to = c.arg(2);
    if (c.valid(to, 8)) {
        c.write32(to, uint32_t(int(c.arg(1)) - within - measure * sig.measureTicks()));
        c.write8(to + 4, uint8_t(sig.beatsPerMeasure));
        c.write8(to + 5, uint8_t(sig.beat));
        c.write16(to + 6, uint16_t(sig.gridsPerBeat));
    }
    const int beat = within / sig.beatTicks();
    within -= beat * sig.beatTicks();
    const int gridTicks = std::max(1, sig.beatTicks() / std::max(1, sig.gridsPerBeat));
    if (c.valid(c.arg(3), 2))
        c.write16(c.arg(3), uint16_t(measure));
    if (c.valid(c.arg(4), 1))
        c.write8(c.arg(4), uint8_t(beat));
    if (c.valid(c.arg(5), 1))
        c.write8(c.arg(5), uint8_t(within / gridTicks));
    if (c.valid(c.arg(6), 2))
        c.write16(c.arg(6), uint16_t(within % gridTicks));
    return kSOk;
}

// --- parameters ---

void Performance::setGlobal(const std::string &type, const std::vector<uint8_t> &data) {
    if (!output)
        return;
    if (type == kMasterTempo && data.size() >= 4) {
        float factor;
        std::memcpy(&factor, data.data(), 4);
        if (factor > 0)
            output->player->setMasterTempo(std::clamp(factor, 0.01f, 100.0f));
    } else if (type == kMasterVolume && data.size() >= 4) {
        int32_t hundredths; // of a decibel
        std::memcpy(&hundredths, data.data(), 4);
        output->volume = float(maths::pow(10.0, std::clamp(hundredths, -20000, 2000) / 2000.0));
        output->applyVolume();
    } else if (type == kMasterGroove && !data.empty()) {
        output->player->setMasterGroove(int8_t(data[0]));
    }
}

std::optional<uint32_t> Performance::parameters(std::string_view m, Cpu &c) {
    if (m == "GetParam" || m == "SetParam") { // (type, groups, index, time, [next,] data)
        if (!output)
            return kNoMasterClock;
        const auto state = controlling();
        if (!state)
            return kTrackNotFound;
        const auto position = output->player->position(state->playing);
        const int time = int(c.arg(4)) - int(std::lround(position ? position->beginning : 0));
        const std::string type = ComHost::guid(c, c.arg(1));
        return m == "GetParam" ? state->segment->getParameter("", type, time, c.arg(5), c.arg(6), c)
                               : state->segment->setParameter("", type, time, c.arg(5), c);
    }
    if (m == "SetGlobalParam") { // (type, data, size)
        const uint32_t size = c.arg(3);
        if (!c.arg(2) || !c.valid(c.arg(2), size))
            return kEPointer;
        const uint8_t *from = c.memory().data() + c.arg(2);
        std::vector<uint8_t> &data = _globals[ComHost::guid(c, c.arg(1))];
        data.assign(from, from + size);
        setGlobal(ComHost::guid(c, c.arg(1)), data);
        return kSOk;
    }
    if (m == "GetGlobalParam") {
        const auto found = _globals.find(ComHost::guid(c, c.arg(1)));
        if (found == _globals.end())
            return kEInvalidArg;
        const uint32_t size = std::min(c.arg(3), uint32_t(found->second.size()));
        if (!c.arg(2) || !c.valid(c.arg(2), size))
            return kEPointer;
        std::copy_n(found->second.begin(), size, c.memory().data() + c.arg(2));
        return kSOk;
    }
    return std::nullopt;
}

// --- messages ---

uint32_t Performance::allocate(uint32_t size) {
    const uint32_t message = _s->process.memory().alloc(size, 8);
    if (!message)
        return 0;
    std::memset(_s->cpu.memory().data() + message, 0, size);
    _s->cpu.write32(message, size);
    _messages[message] = size;
    return message;
}

uint32_t Performance::freeMessage(uint32_t message) {
    if (!message)
        return kEPointer;
    if (!_messages.erase(message))
        return kCannotFree;
    for (const uint32_t at : {kAtTool, kAtGraph, kAtUser})
        if (const uint32_t held = _s->cpu.read32(message + at))
            _s->callMethod(held, 2, {});
    _s->process.memory().free(message);
    return kSOk;
}

uint32_t Performance::send(uint32_t message, Cpu &c) {
    enum Type : uint32_t {
        kMidi = 0,
        kNote = 1,
        kTempo = 4,
        kCurve = 5,
        kPatch = 7,
        kTranspose = 8,
        kStop = 10,
    };
    const auto known = _messages.find(message);
    if (!message || known == _messages.end())
        return message ? kAlreadySent : kEPointer;
    if (!output)
        return kNoMasterClock;
    DmPerformance &player = *output->player;
    const uint32_t flags = c.read32(message + kAtFlags);
    double tick = int(c.read32(message + kAtMusicTime));
    if (!(flags & kFlagMusicTime) && (flags & kFlagReferenceTime))
        tick = player.tickIn(double(get64(c, message + kAtTime) - _s->now()) / kUnitsInSecond);
    const uint32_t type = c.read32(message + kAtType);
    const uint32_t from = message + kMessageSize;
    // As much as the largest of these.
    std::vector<uint8_t> room(32);
    std::copy_n(c.memory().data() + from, std::min<size_t>(room.size(), known->second - kMessageSize), room.begin());
    const auto byte = [&](size_t at) { return int(room[at]); };
    const auto word = [&](size_t at) { return int(int16_t(room[at] | room[at + 1] << 8)); };
    const auto dword = [&](size_t at) {
        return int(uint32_t(room[at]) | uint32_t(room[at + 1]) << 8 | uint32_t(room[at + 2]) << 16 |
                   uint32_t(room[at + 3]) << 24);
    };
    const std::vector<int> channels = channelsOf(c.read32(message + kAtChannel));
    if (type == kNotificationType) {
        Notice n;
        n.message = message;
        n.type = ComHost::guid(c, from);
        n.time = _s->now();
        // Its own to hand back, once the program asks.
        if (_notifications.count(n.type)) {
            _notices.push_back(std::move(n));
            if (_event)
                _s->process.setEvent(_event);
            return kSOk;
        }
    } else if (type == kTempo) {
        double tempo;
        std::memcpy(&tempo, room.data(), 8);
        player.addTempo(tick, std::clamp(tempo, 1.0, 1000.0));
    } else if (type == kStop) {
        if (const uint32_t user = c.read32(message + kAtUser)) {
            for (const auto &state : states)
                if (state == _s->com.shared<SegmentState>(user) || state->segment == _s->com.shared<Segment>(user))
                    player.stop(state->playing, tick);
        } else {
            player.stop(0, tick);
        }
    } else {
        for (const int channel : channels) {
            if (type == kMidi) {
                player.addMessage(tick, channel, byte(0) & 0xf0, byte(1) & 0x7f, byte(2) & 0x7f);
            } else if (type == kNote) {
                constexpr int kNoteOn = 1;
                const double at = tick + word(8); // its offset from the grid
                const int key = byte(19) & 0x7f;
                if (!(byte(13) & kNoteOn))
                    player.addMessage(at, channel, 0x80, key, 0);
                else
                    player.addNote(at, channel, key, byte(12) & 0x7f, std::max(1, dword(0)));
            } else if (type == kPatch) {
                player.addMessage(tick, channel, 0xb0, 0, byte(1) & 0x7f);
                player.addMessage(tick, channel, 0xb0, 32, byte(2) & 0x7f);
                player.addMessage(tick, channel, 0xc0, byte(0) & 0x7f, 0);
            } else if (type == kTranspose) {
                player.addTranspose(tick, channel, word(0));
            } else if (type == kCurve) {
                audio::DmCurve curve;
                curve.duration = dword(0);
                curve.startValue = word(12);
                curve.endValue = word(14);
                curve.type = byte(24);
                curve.shape = byte(25);
                curve.cc = byte(26);
                player.addCurve(tick + word(20), channel, curve);
            }
        }
    }
    freeMessage(message);
    return kSOk;
}

void Performance::takeNotices() {
    if (!output)
        return;
    bool any = false;
    for (const DmNotice &from : output->player->takeNotices()) {
        Notice n;
        n.type = typeOf(from.kind);
        n.option = uint32_t(from.option);
        n.beat = uint32_t(from.beat);
        n.tick = from.tick;
        n.time = _s->now() + int64_t(std::llround(output->player->secondsTo(from.tick) * kUnitsInSecond));
        const auto it = std::find_if(states.begin(), states.end(),
                                     [&](const auto &state) { return state->playing == from.playing; });
        const bool isOver = from.kind == DmNotice::Kind::kSegment &&
                            (from.option == DmNotice::kEnded || from.option == DmNotice::kAborted);
        if (it != states.end()) {
            n.state = *it;
            if (isOver)
                states.erase(it);
            else if (from.kind == DmNotice::Kind::kSegment && from.option == DmNotice::kStarted)
                (*it)->beginning = from.tick - (*it)->data->playStart;
        }
        if (!_notifications.count(n.type))
            continue;
        any = true;
        _notices.push_back(std::move(n));
    }
    while (!_notices.empty() && _s->now() - _notices.front().time > _noticeHold) {
        const uint32_t message = _notices.front().message;
        _notices.pop_front();
        if (message)
            freeMessage(message);
    }
    if (any && _event)
        _s->process.setEvent(_event);
}

uint32_t Performance::nextNotice(uint32_t out) {
    constexpr uint32_t kSize = 88;
    constexpr uint32_t kGroupNone = 0xffffffff;
    Cpu &c = _s->cpu;
    if (!c.valid(out, 4))
        return kEPointer;
    c.write32(out, 0);
    takeNotices();
    if (_notices.empty())
        return kSFalse;
    const Notice n = std::move(_notices.front());
    _notices.pop_front();
    if (n.message) {
        c.write32(out, n.message);
        return kSOk;
    }
    const uint32_t message = allocate(kSize);
    if (!message)
        return kEOutOfMemory;
    put64(c, message + kAtTime, n.time);
    c.write32(message + kAtMusicTime, uint32_t(int32_t(std::lround(n.tick))));
    c.write32(message + kAtFlags, kFlagReferenceTime | kFlagMusicTime);
    c.write32(message + kAtType, kNotificationType);
    c.write32(message + 48, kGroupNone);
    if (n.state)
        c.write32(message + kAtUser, _s->give(n.state, _s->in.segmentState));
    ComHost::writeGuid(c, message + kMessageSize, n.type);
    c.write32(message + kMessageSize + 16, n.option);
    c.write32(message + kMessageSize + 20, n.beat);
    c.write32(out, message);
    return kSOk;
}

std::optional<uint32_t> Performance::messages(std::string_view m, Cpu &c) {
    if (m == "AllocPMsg") {
        if (!c.valid(c.arg(2), 4))
            return kEPointer;
        c.write32(c.arg(2), 0);
        if (c.arg(1) < kMessageSize)
            return kEInvalidArg;
        c.write32(c.arg(2), allocate(c.arg(1)));
        return c.read32(c.arg(2)) ? kSOk : kEOutOfMemory;
    }
    if (m == "FreePMsg")
        return freeMessage(c.arg(1));
    if (m == "SendPMsg")
        return send(c.arg(1), c);
    if (m == "SetNotificationHandle") { // (event, how long notices are held)
        _event = c.arg(1);
        if (const int64_t hold = int64_t(uint64_t(c.arg(2)) | uint64_t(c.arg(3)) << 32))
            _noticeHold = hold;
        if (_event)
            _s->process.trackEvent(_event);
        return kSOk;
    }
    if (m == "GetNotificationPMsg")
        return nextNotice(c.arg(1));
    if (m == "AddNotificationType") {
        if (!c.valid(c.arg(1), 16))
            return kEPointer;
        return _notifications.insert(ComHost::guid(c, c.arg(1))).second ? kSOk : kSFalse;
    }
    if (m == "RemoveNotificationType") {
        const std::string type = ComHost::guid(c, c.arg(1));
        if (type != kNullGuid)
            return _notifications.erase(type) ? kSOk : kSFalse;
        _notifications.clear();
        return kSOk;
    }
    if (m == "MusicToMIDI") { // (value, chord, play mode, level, out)
        const auto chord = readChord(c, c.arg(2), c.arg(4) & 0xff);
        if (!chord || !c.valid(c.arg(5), 1))
            return kEInvalidArg;
        const int key = audio::dmMusicToMidi(uint16_t(c.arg(1)), int(c.arg(3) & 0xff), *chord);
        if (key < 0 || key > 127)
            return kCannotConvert;
        c.write8(c.arg(5), uint8_t(key));
        return kSOk;
    }
    if (m == "MIDIToMusic") { // (key, chord, play mode, level, out)
        const auto chord = readChord(c, c.arg(2), c.arg(4) & 0xff);
        const int key = int(c.arg(1) & 0xff);
        const int mode = int(c.arg(3) & 0xff);
        if (!chord || key > 127 || !c.valid(c.arg(5), 2))
            return kEInvalidArg;
        constexpr int kIntervals = 4 | 8; // a scale's, a chord's
        if (!(mode & kIntervals)) {
            for (int value = 0; value < 128; ++value)
                if (audio::dmMusicToMidi(uint16_t(value), mode, *chord) == key) {
                    c.write16(c.arg(5), uint16_t(value));
                    return kSOk;
                }
            return kCannotConvert;
        }
        // The value that's nearest the chord: without an accidental, and
        // then without steps of the scale, if there's one.
        for (const int accidental : {0, 1, 15, 2, 14})
            for (int step = 0; step < 8; ++step)
                for (int tone = 0; tone < (mode & 8 ? 8 : 1); ++tone)
                    for (int octave = 0; octave < 12; ++octave) {
                        const uint16_t value = uint16_t(octave << 12 | tone << 8 | step << 4 | accidental);
                        if (audio::dmMusicToMidi(value, mode, *chord) == key) {
                            c.write16(c.arg(5), value);
                            return kSOk;
                        }
                    }
        return kCannotConvert;
    }
    return std::nullopt;
}

} // namespace reluva::x86::dmusic
