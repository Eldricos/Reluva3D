// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectMusic's segments: their tracks, what plays of them, and those the
// composer makes.

#include "emulation/x86/directx/dmusic_state.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace reluva::x86::dmusic {

namespace {

constexpr const char *kTempoTrack = "{d2ac2885-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kSequenceTrack = "{d2ac2886-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kExclusiveTrack = "{d2ac2887-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kTimeSigTrack = "{d2ac2888-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kChordTrack = "{d2ac288b-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kCommandTrack = "{d2ac288c-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kStyleTrack = "{d2ac288d-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kMotifTrack = "{d2ac288e-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kSignPostTrack = "{f17e8672-c3b4-11d1-870b-00600893b1bd}";
constexpr const char *kBandTrack = "{d2ac2894-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kChordMapTrack = "{d2ac2896-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kMuteTrack = "{d2ac2898-b39b-11d1-8704-00600893b1bd}";

constexpr const char *kCommandParam = "{d2ac289d-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kChordParam = "{d2ac289e-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kRhythmParam = "{d2ac289f-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kStyleParam = "{d2ac28a1-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kTimeSignature = "{d2ac28a4-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kTempoParam = "{d2ac28a5-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kDownload = "{d2ac28a7-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kUnload = "{d2ac28a8-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kEnableAutoDownload = "{d2ac28a9-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kDisableAutoDownload = "{d2ac28aa-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kClearAllBands = "{d2ac28ab-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kBandParam = "{d2ac28ac-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kChordMapParam = "{d2ac28ad-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kMuteParam = "{d2ac28af-b39b-11d1-8704-00600893b1bd}";
constexpr const char *kConnectToCollection = "{1db1ae6b-e92e-11d1-a8c5-00c04fa3726e}";
constexpr const char *kStandardMidiFile = "{06621075-e92e-11d1-a8c5-00c04fa3726e}";
constexpr const char *kDisableTimeSig = "{45fc707b-1db4-11d2-bcac-00a0c922e6eb}";
constexpr const char *kEnableTimeSig = "{45fc707c-1db4-11d2-bcac-00a0c922e6eb}";
constexpr const char *kDisableTempo = "{45fc707d-1db4-11d2-bcac-00a0c922e6eb}";
constexpr const char *kEnableTempo = "{45fc707e-1db4-11d2-bcac-00a0c922e6eb}";
constexpr const char *kSeedVariations = "{65b76fa5-ff37-11d2-814e-00c04fa36e58}";

struct Parameter {
    const char *type;
    bool got;
    bool set;
    std::vector<const char *> tracks;
};
// "Track Parameter Types" in the manual.
const std::vector<Parameter> &parameters() {
    static const std::vector<Parameter> kAll = {
        {kCommandParam, true, true, {kCommandTrack}},
        {kChordParam, true, true, {kChordTrack}},
        {kRhythmParam, true, false, {kChordTrack}},
        {kStyleParam, true, true, {kStyleTrack}},
        {kTimeSignature, true, true, {kTimeSigTrack, kStyleTrack}},
        {kTempoParam, true, true, {kTempoTrack}},
        {kDownload, false, true, {kBandTrack}},
        {kUnload, false, true, {kBandTrack}},
        {kEnableAutoDownload, false, true, {kBandTrack}},
        {kDisableAutoDownload, false, true, {kBandTrack}},
        {kClearAllBands, false, true, {kBandTrack}},
        {kBandParam, false, true, {kBandTrack}},
        {kChordMapParam, true, true, {kChordMapTrack}},
        {kMuteParam, true, true, {kMuteTrack}},
        {kConnectToCollection, false, true, {kBandTrack}},
        {kStandardMidiFile, false, true, {kBandTrack}},
        {kDisableTimeSig, false, true, {kTimeSigTrack, kStyleTrack, kMotifTrack}},
        {kEnableTimeSig, false, true, {kTimeSigTrack, kStyleTrack, kMotifTrack}},
        {kDisableTempo, false, true, {kTempoTrack}},
        {kEnableTempo, false, true, {kTempoTrack}},
        {kSeedVariations, false, true, {kStyleTrack, kMotifTrack}},
    };
    return kAll;
}

// The last entry at or before a time, and when the next one is after it.
template<class List, class TimeOf>
auto entryAt(const List &list, int time, const TimeOf &timeOf, int &next) {
    auto found = list.end();
    next = 0;
    for (auto it = list.begin(); it != list.end(); ++it) {
        if (timeOf(*it) <= time)
            found = it;
        else if (!next || timeOf(*it) - time < next)
            next = timeOf(*it) - time;
    }
    return found;
}

// Puts an entry in its place by time, instead of any there.
template<class List, class TimeOf>
void place(List &list, typename List::value_type entry, const TimeOf &timeOf) {
    const int time = timeOf(entry);
    list.erase(std::remove_if(list.begin(), list.end(), [&](const auto &e) { return timeOf(e) == time; }), list.end());
    list.insert(std::find_if(list.begin(), list.end(), [&](const auto &e) { return timeOf(e) > time; }),
                std::move(entry));
}

const auto kTimeOf = [](const auto &e) { return e.time; };
const auto kFirst = [](const auto &e) { return e.first; };

// DMUS_CHORD_KEY, of one subchord.
constexpr uint32_t kChordSize = 204;
constexpr uint32_t kAtSubChords = 36;
void writeChord(Cpu &c, uint32_t at, const audio::DmSegment &segment, const audio::DmChord &chord) {
    std::memset(c.memory().data() + at, 0, kChordSize);
    c.write16(at + 32, uint16_t(segment.measureAt(chord.time).second));
    c.write8(at + 35, 1);
    c.write32(at + kAtSubChords, chord.chordPattern);
    c.write32(at + kAtSubChords + 4, chord.scalePattern);
    c.write32(at + kAtSubChords + 12, 0xffffffff); // for every level
    c.write8(at + kAtSubChords + 16, uint8_t(chord.chordRoot));
    c.write8(at + kAtSubChords + 17, uint8_t(chord.scaleRoot));
    c.write32(at + 196, chord.scalePattern);
}

template<class List>
void moveAll(List &from, List &to) {
    to.insert(to.end(), std::make_move_iterator(from.begin()), std::make_move_iterator(from.end()));
    from.clear();
}

int commandGroove(uint32_t shape, int part, int parts) {
    // How a shape's groove levels go from its first four measures to its
    // last: the manual names the shapes, and leaves their levels out.
    const double along = parts > 1 ? double(part) / (parts - 1) : 0;
    switch (shape) {
    case 0: // falling
        return int(std::lround(80 - 60 * along));
    case 3: // loud
        return 75;
    case 4: // quiet
        return 25;
    case 5: // peaking
        return int(std::lround(20 + 60 * (1 - std::fabs(2 * along - 1))));
    case 6: // random
        return 20 + part * 37 % 61;
    case 7: // rising
        return int(std::lround(20 + 60 * along));
    case 8: { // song
        static constexpr std::array<int, 4> kSong = {40, 60, 50, 75};
        return kSong[size_t(part) % kSong.size()];
    }
    default: // level, loopable
        return 50;
    }
}

} // namespace

bool isTrack(const std::string &clsid) {
    static const std::set<std::string> kTracks = {kTempoTrack,    kSequenceTrack, kExclusiveTrack, kTimeSigTrack,
                                                  kChordTrack,    kCommandTrack,  kStyleTrack,     kMotifTrack,
                                                  kSignPostTrack, kBandTrack,     kChordMapTrack,  kMuteTrack};
    return kTracks.count(clsid) != 0;
}

std::vector<const char *> tracksWith(const std::string &parameter, bool toSet) {
    for (const Parameter &p : parameters())
        if (p.type == parameter && (toSet ? p.set : p.got))
            return p.tracks;
    return {};
}

void moveTrack(const std::string &clsid, audio::DmSegment &from, audio::DmSegment &to) {
    if (clsid == kTempoTrack) {
        moveAll(from.tempos, to.tempos);
    } else if (clsid == kSequenceTrack) {
        moveAll(from.sequence, to.sequence);
        moveAll(from.sequenceCurves, to.sequenceCurves);
    } else if (clsid == kTimeSigTrack) {
        moveAll(from.timeSigs, to.timeSigs);
    } else if (clsid == kChordTrack) {
        moveAll(from.chords, to.chords);
    } else if (clsid == kCommandTrack) {
        moveAll(from.commands, to.commands);
    } else if (clsid == kBandTrack) {
        moveAll(from.bands, to.bands);
    } else if (clsid == kMuteTrack) {
        moveAll(from.mutes, to.mutes);
    } else if (clsid == kStyleTrack || clsid == kMotifTrack) {
        if (from.loadedStyle)
            to.loadedStyle = std::exchange(from.loadedStyle, nullptr);
        if (clsid == kMotifTrack)
            to.motif = std::exchange(from.motif, "");
    }
}

// --- the segment ---

Segment::~Segment() {
    for (Entry &t : tracks)
        release(t);
}

void Segment::release(Entry &entry) {
    if (entry.foreign)
        _s->callMethod(std::exchange(entry.foreign, 0), 2, {});
}

void Segment::set(audio::DmSegment made) {
    const std::vector<std::pair<const char *, bool>> kinds = {
        {kStyleTrack, made.loadedStyle && made.motif.empty()},
        {kMotifTrack, !made.motif.empty()},
        {kBandTrack, !made.bands.empty()},
        {kTempoTrack, !made.tempos.empty()},
        {kTimeSigTrack, !made.timeSigs.empty()},
        {kCommandTrack, !made.commands.empty()},
        {kChordTrack, !made.chords.empty()},
        {kSequenceTrack, !made.sequence.empty() || !made.sequenceCurves.empty()},
        {kMuteTrack, !made.mutes.empty()},
        {kChordMapTrack, chordMap != nullptr},
    };
    data = std::make_shared<const audio::DmSegment>(std::move(made));
    for (const auto &[clsid, has] : kinds) {
        if (!has || track(clsid))
            continue;
        auto t = std::make_shared<Track>(_s, clsid);
        t->owner = self<Segment>();
        tracks.push_back({t, 0, 1});
    }
}

void Segment::change(const std::function<void(audio::DmSegment &)> &how, bool playing) {
    auto changed = std::make_shared<audio::DmSegment>(*data);
    how(*changed);
    data = std::move(changed);
    if (!playing)
        return;
    for (const auto &each : states) {
        const auto state = each.lock();
        const auto performance = state ? state->performance.lock() : nullptr;
        if (!performance || !performance->output)
            continue;
        auto theirs = std::make_shared<audio::DmSegment>(*state->data);
        how(*theirs);
        performance->output->player->replace(state->data, theirs);
        state->data = std::move(theirs);
    }
}

std::shared_ptr<Track> Segment::track(const std::string &clsid) const {
    for (const Entry &t : tracks)
        if (t.track && t.track->clsid == clsid)
            return t.track;
    return nullptr;
}

uint32_t Segment::getParameter(const std::string &clsid, const std::string &type, int time, uint32_t next, uint32_t to,
                               Cpu &c) {
    const std::vector<const char *> kinds = tracksWith(type, false);
    if (kinds.empty())
        return kGetUnsupported;
    std::string from;
    for (const char *kind : kinds)
        if (from.empty() && track(kind) && (clsid.empty() || clsid == kind))
            from = kind;
    if (from.empty())
        return clsid.empty() ? kTrackNotFound : kGetUnsupported;
    const audio::DmSegment &d = *data;
    int until = 0;
    const auto done = [&] {
        put32(c, next, uint32_t(until));
        return kSOk;
    };
    const auto room = [&](uint32_t size) { return to && c.valid(to, size); };
    if (type == kTempoParam) {
        if (!room(16))
            return kEPointer;
        const auto it = entryAt(d.tempos, time, kFirst, until);
        if (it == d.tempos.end())
            return kNotFound;
        c.write32(to, uint32_t(it->first - time));
        putDouble(c, to + 8, it->second);
        return done();
    }
    if (type == kTimeSignature) {
        if (!room(8))
            return kEPointer;
        const auto it = entryAt(d.timeSigs, time, kFirst, until);
        const audio::DmTimeSig sig = d.timeSigAt(time);
        c.write32(to, uint32_t((it == d.timeSigs.end() ? 0 : it->first) - time));
        c.write8(to + 4, uint8_t(sig.beatsPerMeasure));
        c.write8(to + 5, uint8_t(sig.beat));
        c.write16(to + 6, uint16_t(sig.gridsPerBeat));
        return done();
    }
    if (type == kChordParam) {
        if (!room(kChordSize))
            return kEPointer;
        const auto it = entryAt(d.chords, time, kTimeOf, until);
        writeChord(c, to, d, it == d.chords.end() ? audio::DmChord{} : *it);
        return done();
    }
    if (type == kRhythmParam) {
        if (!room(12))
            return kEPointer;
        // A bit for each beat of the measure a chord falls on.
        const auto [from1, count] = d.measureAt(time);
        const audio::DmTimeSig sig = d.timeSigAt(time);
        uint32_t beats = 0;
        for (const audio::DmChord &chord : d.chords)
            if (chord.time >= from1 && chord.time < from1 + sig.measureTicks() && sig.beatTicks() > 0)
                beats |= 1u << std::min(31, (chord.time - from1) / sig.beatTicks());
        c.write32(to + 8, beats);
        until = from1 + sig.measureTicks() - time;
        return done();
    }
    if (type == kCommandParam) {
        if (!room(4))
            return kEPointer;
        const auto it = entryAt(d.commands, time, kTimeOf, until);
        if (it == d.commands.end())
            return kNotFound;
        c.write8(to, uint8_t(it->command));
        c.write8(to + 1, uint8_t(it->groove));
        c.write8(to + 2, uint8_t(it->grooveRange));
        c.write8(to + 3, 0);
        return done();
    }
    if (type == kMuteParam) {
        if (!room(12))
            return kEPointer;
        const uint32_t channel = c.read32(to);
        std::vector<audio::DmMute> of;
        std::copy_if(d.mutes.begin(), d.mutes.end(), std::back_inserter(of),
                     [&](const audio::DmMute &m) { return uint32_t(m.channel) == channel; });
        const auto it = entryAt(of, time, kTimeOf, until);
        const uint32_t mapped = it == of.end() ? channel : uint32_t(it->mapped);
        c.write32(to + 4, mapped);
        c.write32(to + 8, mapped == 0xffffffff);
        return done();
    }
    // The style, or the chordmap.
    if (!room(4))
        return kEPointer;
    const std::shared_ptr<Loadable> object =
        type == kStyleParam ? std::shared_ptr<Loadable>(style) : std::shared_ptr<Loadable>(chordMap);
    if (!object)
        return kNotFound;
    _s->give(to, object, object->own());
    return done();
}

uint32_t Segment::setParameter(const std::string &clsid, const std::string &type, int time, uint32_t from, Cpu &c) {
    const std::vector<const char *> kinds = tracksWith(type, true);
    if (kinds.empty() ||
        (!clsid.empty() && std::none_of(kinds.begin(), kinds.end(), [&](const char *kind) { return clsid == kind; })))
        return kSetUnsupported;
    if (clsid.empty() && std::none_of(kinds.begin(), kinds.end(), [this](const char *k) { return track(k); }))
        return kTrackNotFound;
    const auto room = [&](uint32_t size) { return from && c.valid(from, size); };
    if (type == kTempoParam) {
        if (!room(16))
            return kEPointer;
        const double tempo = std::clamp(getDouble(c, from + 8), 1.0, 1000.0);
        change([&](audio::DmSegment &d) { place(d.tempos, {time, tempo}, kFirst); }, true);
    } else if (type == kTimeSignature) {
        if (!room(8))
            return kEPointer;
        if (!track(kTimeSigTrack))
            return kSetUnsupported; // a style's is its own
        audio::DmTimeSig sig;
        sig.beatsPerMeasure = std::max<int>(1, c.read8(from + 4));
        sig.beat = c.read8(from + 5);
        sig.gridsPerBeat = std::max<int>(1, c.read16(from + 6));
        change([&](audio::DmSegment &d) { place(d.timeSigs, {time, sig}, kFirst); }, true);
    } else if (type == kChordParam) {
        if (!room(kChordSize) || !c.read8(from + 35))
            return kEPointer;
        audio::DmChord chord;
        chord.time = time;
        chord.chordPattern = c.read32(from + kAtSubChords);
        chord.scalePattern = c.read32(from + kAtSubChords + 4);
        chord.chordRoot = c.read8(from + kAtSubChords + 16);
        chord.scaleRoot = c.read8(from + kAtSubChords + 17);
        change([&](audio::DmSegment &d) { place(d.chords, chord, kTimeOf); }, true);
    } else if (type == kCommandParam) {
        if (!room(4))
            return kEPointer;
        audio::DmCommand command;
        command.time = time;
        command.measure = data->measureAt(time).second;
        command.command = c.read8(from);
        command.groove = c.read8(from + 1);
        command.grooveRange = c.read8(from + 2);
        change([&](audio::DmSegment &d) { place(d.commands, command, kTimeOf); }, true);
    } else if (type == kMuteParam) {
        if (!room(12))
            return kEPointer;
        const audio::DmMute mute{time, int(c.read32(from)), c.read32(from + 8) ? -1 : int(c.read32(from + 4))};
        change(
            [&](audio::DmSegment &d) {
                d.mutes.erase(std::remove_if(d.mutes.begin(), d.mutes.end(),
                                             [&](const audio::DmMute &m) {
                                                 return m.time == mute.time && m.channel == mute.channel;
                                             }),
                              d.mutes.end());
                d.mutes.insert(std::find_if(d.mutes.begin(), d.mutes.end(),
                                            [&](const audio::DmMute &m) { return m.time > mute.time; }),
                               mute);
            },
            true);
    } else if (type == kStyleParam) {
        const auto wanted = _s->com.shared<Style>(from);
        if (!wanted)
            return kEPointer;
        style = wanted;
        change([&](audio::DmSegment &d) { d.loadedStyle = wanted->data; }, true);
    } else if (type == kChordMapParam) {
        const auto wanted = _s->com.shared<ChordMap>(from);
        if (!wanted)
            return kEPointer;
        chordMap = wanted;
    } else if (type == kBandParam) {
        const auto wanted = _s->com.shared<Band>(from);
        if (!wanted)
            return kEPointer;
        audio::DmBand band = wanted->data;
        band.time = time;
        change([&](audio::DmSegment &d) { place(d.bands, band, kTimeOf); }, true);
    } else if (type == kClearAllBands) {
        change([](audio::DmSegment &d) { d.bands.clear(); }, true);
    } else if (type == kConnectToCollection) {
        const auto wanted = _s->com.shared<Collection>(from);
        if (!wanted)
            return kEPointer;
        change(
            [&](audio::DmSegment &d) {
                for (audio::DmBand &band : d.bands)
                    for (audio::DmInstrument &i : band.instruments)
                        i.collection = wanted->data;
            },
            true);
    } else if (type == kEnableTempo || type == kDisableTempo) {
        change([&](audio::DmSegment &d) { d.setsTempo = type == kEnableTempo; }, true);
    }
    // The rest change nothing heard: every instrument is always at hand.
    return kSOk;
}

uint32_t Segment::insert(uint32_t pointer, uint32_t groups) {
    if (!pointer)
        return kEPointer;
    if (!groups)
        return kEInvalidArg;
    const auto t = _s->com.shared<Track>(pointer);
    if (!t) {
        _s->callMethod(pointer, 1, {});
        tracks.push_back({nullptr, pointer, groups});
        return kSOk;
    }
    if (t->owner.lock())
        return kEFail;
    if (t->alone) {
        audio::DmSegment from = *t->alone->data;
        change([&](audio::DmSegment &d) { moveTrack(t->clsid, from, d); });
        if (t->alone->style)
            style = t->alone->style;
        if (t->alone->chordMap)
            chordMap = t->alone->chordMap;
        t->alone.reset();
    }
    t->owner = self<Segment>();
    tracks.push_back({t, 0, groups});
    return kSOk;
}

uint32_t Segment::remove(uint32_t pointer) {
    const auto t = _s->com.shared<Track>(pointer);
    const auto it = std::find_if(tracks.begin(), tracks.end(),
                                 [&](const Entry &e) { return e.foreign ? e.foreign == pointer : t && e.track == t; });
    if (it == tracks.end())
        return kSFalse;
    release(*it);
    tracks.erase(it);
    if (!t)
        return kSOk;
    t->owner.reset();
    audio::DmSegment gone;
    change([&](audio::DmSegment &d) { moveTrack(t->clsid, d, gone); });
    const auto alone = t->segment();
    if (t->clsid == kStyleTrack || t->clsid == kMotifTrack)
        alone->style = std::exchange(style, nullptr);
    if (t->clsid == kChordMapTrack)
        alone->chordMap = std::exchange(chordMap, nullptr);
    alone->change([&](audio::DmSegment &d) { d = gone; });
    return kSOk;
}

std::optional<uint32_t> Segment::invoke(const ComInterface &iface, int index, Cpu &c) {
    if (&iface != &_s->in.graph)
        return Loadable::invoke(iface, index, c);
    if (!graph)
        graph = std::make_shared<Graph>(_s);
    return graph->invoke(iface, index, c);
}

std::optional<uint32_t> Segment::method(std::string_view m, Cpu &c) {
    const auto got = [&](uint32_t value) {
        if (!c.valid(c.arg(1), 4))
            return kEPointer;
        c.write32(c.arg(1), value);
        return kSOk;
    };
    if (m == "GetLength")
        return got(uint32_t(data->length));
    if (m == "GetRepeats")
        return got(uint32_t(data->repeats));
    if (m == "GetDefaultResolution")
        return got(data->resolution);
    if (m == "GetStartPoint")
        return got(uint32_t(data->playStart));
    if (m == "GetLoopPoints") {
        put32(c, c.arg(1), uint32_t(data->loopStart));
        put32(c, c.arg(2), uint32_t(data->loopEnd));
        return kSOk;
    }
    const int first = int(c.arg(1));
    if (m == "SetLength") {
        if (first <= 0)
            return kOutOfRange;
        change([&](audio::DmSegment &d) { d.length = first; });
        return kSOk;
    }
    if (m == "SetRepeats") {
        change([&](audio::DmSegment &d) { d.repeats = first; });
        return kSOk;
    }
    if (m == "SetDefaultResolution") {
        change([&](audio::DmSegment &d) { d.resolution = uint32_t(first); });
        return kSOk;
    }
    if (m == "SetStartPoint") {
        if (first >= data->length)
            return kOutOfRange;
        change([&](audio::DmSegment &d) { d.playStart = std::max(0, first); });
        return kSOk;
    }
    if (m == "SetLoopPoints") {
        const int second = int(c.arg(2));
        const bool whole = !first && !second;
        if (!whole && (first < 0 || first >= data->length || second > data->length || second <= first))
            return kOutOfRange;
        change([&](audio::DmSegment &d) {
            d.loopStart = first;
            d.loopEnd = second;
        });
        return kSOk;
    }
    if (m == "GetTrack") {
        const std::string clsid = ComHost::guid(c, c.arg(1));
        const uint32_t out = c.arg(4);
        if (!c.valid(out, 4))
            return kEPointer;
        c.write32(out, 0);
        uint32_t left = c.arg(3);
        for (const Entry &t : tracks) {
            const bool fits = (t.groups & c.arg(2)) && (clsid == kNullGuid || (t.track && t.track->clsid == clsid));
            if (!fits || left--)
                continue;
            if (t.track)
                return _s->give(out, t.track, _s->in.track);
            _s->callMethod(t.foreign, 1, {});
            c.write32(out, t.foreign);
            return kSOk;
        }
        return kNotFound;
    }
    if (m == "GetTrackGroup") {
        const auto t = _s->com.shared<Track>(c.arg(1));
        for (const Entry &e : tracks)
            if (e.foreign ? e.foreign == c.arg(1) : t && e.track == t) {
                put32(c, c.arg(2), e.groups);
                return kSOk;
            }
        return kTrackNotFound;
    }
    if (m == "InsertTrack")
        return insert(c.arg(1), c.arg(2));
    if (m == "RemoveTrack")
        return remove(c.arg(1));
    if (m == "InitPlay") {
        auto state = std::make_shared<SegmentState>(_s);
        state->segment = self<Segment>();
        state->data = data;
        return _s->give(c.arg(1), state, _s->in.segmentState);
    }
    if (m == "GetGraph") {
        if (!graph)
            return kEFail;
        return _s->give(c.arg(1), graph, _s->in.graph);
    }
    if (m == "SetGraph") {
        graph = _s->com.shared<Graph>(c.arg(1));
        return kSOk;
    }
    if (m == "GetParam") // (type, groups, index, time, next, to)
        return getParameter("", ComHost::guid(c, c.arg(1)), int(c.arg(4)), c.arg(5), c.arg(6), c);
    if (m == "SetParam") // (type, groups, index, time, from)
        return setParameter("", ComHost::guid(c, c.arg(1)), int(c.arg(4)), c.arg(5), c);
    if (m == "Clone") {
        const int start = first < 0 || first > data->length ? 0 : first;
        const int asked = int(c.arg(2));
        const int end = asked <= start || asked > data->length ? data->length : asked;
        auto made = std::make_shared<Segment>(_s);
        made->style = style;
        made->chordMap = chordMap;
        made->graph = graph;
        made->description = description;
        made->set(cut(*data, start, end));
        return _s->give(c.arg(3), made, _s->in.segment);
    }
    if (m == "AddNotificationType" || m == "RemoveNotificationType" || m == "SetPChannelsUsed")
        return kSOk;
    return std::nullopt;
}

audio::DmSegment cut(const audio::DmSegment &from, int start, int end) {
    audio::DmSegment out = from;
    out.length = end - start;
    if (!start && end == from.length)
        return out;
    out.playStart = out.loopStart = out.loopEnd = 0;
    // Events in the part stay; of settings, also the last before it.
    const auto events = [&](auto &list, const auto &timeOf) {
        list.erase(
            std::remove_if(list.begin(), list.end(), [&](auto &e) { return timeOf(e) < start || timeOf(e) >= end; }),
            list.end());
        for (auto &e : list)
            timeOf(e) -= start;
    };
    const auto settings = [&](auto &list, const auto &timeOf) {
        size_t last = list.size();
        for (size_t i = 0; i < list.size(); ++i)
            if (timeOf(list[i]) <= start)
                last = i;
        if (last < list.size())
            timeOf(list[last]) = start;
        events(list, timeOf);
    };
    const auto time = [](auto &e) -> int & { return e.time; };
    const auto pairTime = [](auto &e) -> int & { return e.first; };
    settings(out.tempos, pairTime);
    settings(out.timeSigs, pairTime);
    settings(out.chords, time);
    settings(out.commands, time);
    settings(out.bands, time);
    events(out.sequence, time);
    events(out.sequenceCurves, [](audio::DmCurve &e) -> int & { return e.grid; });
    events(out.mutes, time);
    const int measures = from.measureAt(start).second;
    for (audio::DmCommand &command : out.commands)
        command.measure = std::max(0, command.measure - measures);
    return out;
}

// --- a track ---

std::shared_ptr<Segment> Track::segment() const {
    if (auto in = owner.lock())
        return in;
    // Its own segment holds a track of its kind, so that it takes what
    // this one does.
    Track *me = const_cast<Track *>(this);
    if (!alone) {
        me->alone = std::make_shared<Segment>(_s);
        auto t = std::make_shared<Track>(_s, clsid);
        t->owner = alone;
        alone->tracks.push_back({t, 0, 1});
    }
    return alone;
}

std::optional<uint32_t> Track::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "GetParam") // (type, time, next, to)
        return segment()->getParameter(clsid, ComHost::guid(c, c.arg(1)), int(c.arg(2)), c.arg(3), c.arg(4), c);
    if (m == "SetParam") // (type, time, from)
        return segment()->setParameter(clsid, ComHost::guid(c, c.arg(1)), int(c.arg(2)), c.arg(3), c);
    if (m == "IsParamSupported") {
        const std::string type = ComHost::guid(c, c.arg(1));
        for (const bool toSet : {false, true})
            for (const char *kind : tracksWith(type, toSet))
                if (clsid == kind)
                    return kSOk;
        return kTypeUnsupported;
    }
    if (m == "Clone") {
        const auto in = segment();
        const int length = std::max(1, in->data->length);
        const int start = std::clamp(int(c.arg(1)), 0, length);
        const int end = int(c.arg(2)) > start ? int(c.arg(2)) : length;
        audio::DmSegment part = cut(*in->data, start, end);
        auto made = std::make_shared<Track>(_s, clsid);
        const auto alone1 = made->segment();
        alone1->style = in->style;
        alone1->chordMap = in->chordMap;
        alone1->change([&](audio::DmSegment &d) { moveTrack(clsid, part, d); });
        return _s->give(c.arg(3), made, _s->in.track);
    }
    // What a performance calls on a track; Reluva's plays the segment's
    // data itself.
    if (m == "Init" || m == "InitPlay" || m == "EndPlay" || m == "Play")
        return kSOk;
    if (m == "AddNotificationType" || m == "RemoveNotificationType")
        return kSFalse;
    return std::nullopt;
}

// --- what plays of a segment ---

std::optional<uint32_t> SegmentState::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    const uint32_t out = c.arg(1);
    if (!c.valid(out, 4))
        return kEPointer;
    if (m == "GetSegment") {
        c.write32(out, 0);
        return segment ? _s->give(out, segment, _s->in.segment) : kNotFound;
    }
    const auto in = performance.lock();
    const auto position = in && in->output ? in->output->player->position(playing) : std::nullopt;
    uint32_t value = 0;
    if (m == "GetRepeats")
        value = data ? uint32_t(data->repeats) : 0;
    else if (m == "GetStartPoint")
        value = data ? uint32_t(data->playStart) : 0;
    else if (m == "GetStartTime")
        value = uint32_t(int(std::lround(position ? position->beginning : beginning)));
    else if (m == "GetSeek")
        value = position ? uint32_t(int(std::lround(position->segmentTick))) : 0;
    c.write32(out, value);
    return kSOk;
}

// --- a tool graph ---

Graph::~Graph() {
    for (const uint32_t tool : tools)
        _s->callMethod(tool, 2, {});
}

std::optional<uint32_t> Graph::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "StampPMsg") {
        const uint32_t message = c.arg(1);
        if (!c.valid(message, 56))
            return kEPointer;
        c.write32(message + 32, 0); // no tool is next, so it's the performance's to play
        c.write32(message + 36, 0);
        return kLastTool;
    }
    if (m == "InsertTool") { // (tool, channels, count, index)
        if (!c.arg(1))
            return kEPointer;
        _s->callMethod(c.arg(1), 1, {});
        const int64_t at = int32_t(c.arg(4)) < 0 ? int64_t(tools.size()) + int32_t(c.arg(4)) : c.arg(4);
        tools.insert(tools.begin() + std::clamp<int64_t>(at, 0, int64_t(tools.size())), c.arg(1));
        return kSOk;
    }
    if (m == "GetTool") {
        if (c.arg(1) >= tools.size())
            return kNotFound;
        if (!c.valid(c.arg(2), 4))
            return kEPointer;
        _s->callMethod(tools[c.arg(1)], 1, {});
        c.write32(c.arg(2), tools[c.arg(1)]);
        return kSOk;
    }
    if (m == "RemoveTool") {
        const auto it = std::find(tools.begin(), tools.end(), c.arg(1));
        if (it == tools.end())
            return kNotFound;
        tools.erase(it);
        _s->callMethod(c.arg(1), 2, {});
        return kSOk;
    }
    return std::nullopt;
}

// --- the composer ---

namespace {

constexpr uint32_t kCommandIntro = 2;
constexpr uint32_t kCommandEnd = 4;
constexpr uint32_t kCommandEndAndIntro = 5;

int lengthOf(const Style *style, int bits) {
    int most = 0;
    if (style)
        for (const audio::DmPattern &p : style->data->patterns)
            if (p.embellishment & bits)
                most = std::max(most, p.measures);
    return std::max(1, most);
}

} // namespace

std::shared_ptr<Segment> Composer::fromShape(const std::shared_ptr<Style> &style, int measures, uint32_t shape,
                                             bool intro, bool end, int endLength) {
    constexpr int kPhrase = 4; // measures between changes of groove
    audio::DmSegment made;
    if (style)
        made.loadedStyle = style->data;
    const int measureTicks = made.timeSigAt(0).measureTicks();
    made.length = std::max(1, measures) * measureTicks;
    const auto command = [&](int measure, uint32_t what, int groove) {
        if (measure < 0 || measure >= std::max(1, measures))
            return;
        made.commands.push_back({measure * measureTicks, measure, 0, int(what), groove, 0});
    };
    const int introLength = intro ? lengthOf(style.get(), audio::kDmIntro) : 0;
    const int body = std::max(1, measures - introLength - (end ? endLength : 0));
    const int parts = (body + kPhrase - 1) / kPhrase;
    if (intro)
        command(0, kCommandIntro, commandGroove(shape, 0, parts));
    for (int part = 0; part < parts; ++part)
        command(introLength + part * kPhrase, 0, commandGroove(shape, part, parts));
    if (end)
        command(measures - endLength, kCommandEnd, commandGroove(shape, parts - 1, parts));
    auto segment = std::make_shared<Segment>(_s);
    segment->style = style;
    segment->set(std::move(made));
    return segment;
}

std::shared_ptr<Segment> Composer::transition(const Segment *from, const Segment *to, double at, uint32_t command,
                                              bool isLong) {
    // An intro is the style's it leads into; the rest, the one's it leaves.
    const Segment *of = command == kCommandIntro ? to : from;
    std::shared_ptr<Style> style = of ? of->style : nullptr;
    if (!style)
        return nullptr;
    static const std::map<uint32_t, int> kBits = {
        {1, audio::kDmFill}, {2, audio::kDmIntro}, {3, audio::kDmBreak}, {4, audio::kDmEnd}, {5, audio::kDmEnd}};
    const auto bits = kBits.find(command);
    int measures = 1;
    if (bits != kBits.end() && (isLong || command == kCommandEnd || command == kCommandEndAndIntro))
        measures = lengthOf(style.get(), bits->second);
    audio::DmSegment made;
    made.loadedStyle = style->data;
    const int measureTicks = made.timeSigAt(0).measureTicks();
    int groove = 50;
    if (of == from && from) {
        for (const audio::DmCommand &c : from->data->commands)
            if (c.time <= at && c.groove > 0)
                groove = c.groove;
        if (!from->data->chords.empty()) {
            made.chords.push_back(from->data->chordAt(at));
            made.chords.front().time = 0;
        }
    }
    made.commands.push_back({0, 0, 0, int(command == kCommandEndAndIntro ? kCommandEnd : command), groove, 0});
    if (command == kCommandEndAndIntro && to && to->style == style) {
        made.commands.push_back({measures * measureTicks, measures, 0, int(kCommandIntro), groove, 0});
        measures += lengthOf(style.get(), audio::kDmIntro);
    }
    for (const Segment *each : {from, to})
        if (each && made.tempos.empty() && !each->data->tempos.empty())
            if (const auto tempo = each->data->tempoAt(each == from ? at : 0))
                made.tempos.emplace_back(0, *tempo);
    made.length = measures * measureTicks;
    auto segment = std::make_shared<Segment>(_s);
    segment->style = style;
    segment->set(std::move(made));
    return segment;
}

std::optional<uint32_t> Composer::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    const auto word = [&](int n) { return c.arg(n) & 0xffff; };
    if (m == "ComposeSegmentFromTemplate") { // (style, template, activity, chordmap, out)
        const auto from = _s->com.shared<Segment>(c.arg(2));
        if (!from)
            return kEPointer;
        auto style = _s->com.shared<Style>(c.arg(1));
        if (!style)
            style = from->style;
        auto chordMap = _s->com.shared<ChordMap>(c.arg(4));
        if (!chordMap)
            chordMap = from->chordMap;
        if (!style || !chordMap)
            return kEInvalidArg;
        auto made = std::make_shared<Segment>(_s);
        made->style = style;
        made->chordMap = chordMap;
        audio::DmSegment data = *from->data;
        data.loadedStyle = style->data;
        made->set(std::move(data));
        return _s->give(c.arg(5), made, _s->in.segment);
    }
    if (m == "ComposeSegmentFromShape") { // (style, measures, shape, activity, intro, end, chordmap, out)
        const auto style = _s->com.shared<Style>(c.arg(1));
        const auto chordMap = _s->com.shared<ChordMap>(c.arg(7));
        if (!style || !chordMap)
            return kEPointer;
        const bool end = c.arg(6) != 0;
        const auto made =
            fromShape(style, int(word(2)), word(3), c.arg(5) != 0, end, end ? lengthOf(style.get(), audio::kDmEnd) : 0);
        made->chordMap = chordMap;
        return _s->give(c.arg(8), made, _s->in.segment);
    }
    if (m == "ComposeTemplateFromShape") { // (measures, shape, intro, end, end's length, out)
        if (!word(1) || (c.arg(4) && !word(5)))
            return kEInvalidArg;
        const auto made = fromShape(nullptr, int(word(1)), word(2), c.arg(3) != 0, c.arg(4) != 0, int(word(5)));
        return _s->give(c.arg(6), made, _s->in.segment);
    }
    // DMUS_COMPOSEF_*.
    constexpr uint32_t kImmediate = 0x4;
    constexpr uint32_t kComposeGrid = 0x8;
    constexpr uint32_t kComposeBeat = 0x10;
    constexpr uint32_t kComposeAfterPrepare = 0x40;
    constexpr uint32_t kLong = 0x2000;
    if (m == "ComposeTransition") { // (from, to, time, command, flags, chordmap, out)
        const auto from = _s->com.shared<Segment>(c.arg(1));
        const auto to = _s->com.shared<Segment>(c.arg(2));
        if (!from)
            return kEPointer;
        const auto made = transition(from.get(), to.get(), int(c.arg(3)), word(4), (c.arg(5) & kLong) != 0);
        if (!made)
            return kEInvalidArg;
        return _s->give(c.arg(7), made, _s->in.segment);
    }
    if (m == "AutoTransition") { // (performance, to, command, flags, chordmap, transition, to's state, its state)
        const auto performance = _s->com.shared<Performance>(c.arg(1));
        if (!performance || !performance->output)
            return performance ? kNotInit : kEPointer;
        const auto to = _s->com.shared<Segment>(c.arg(2));
        const uint32_t flags = c.arg(4);
        const auto playing = performance->primary();
        double at = 0;
        if (playing)
            if (const auto position = performance->output->player->position(playing->playing))
                at = position->segmentTick;
        for (const int out : {6, 7, 8})
            put32(c, c.arg(out), 0);
        uint32_t when = flags & kImmediate ? 0 : flags & kComposeGrid ? kGrid : flags & kComposeBeat ? kBeat : kMeasure;
        if (flags & kComposeAfterPrepare)
            when |= kAfterPrepareTime;
        const auto made =
            transition(playing ? playing->segment.get() : nullptr, to.get(), at, word(3), (flags & kLong) != 0);
        if (made) {
            const auto state = performance->play(made, when, 0);
            if (c.arg(6))
                _s->give(c.arg(6), made, _s->in.segment);
            if (c.arg(8))
                _s->give(c.arg(8), state, _s->in.segmentState);
            when = kQueue;
        }
        if (to) {
            const auto state = performance->play(to, when, 0);
            if (c.arg(7))
                _s->give(c.arg(7), state, _s->in.segmentState);
        }
        return kSOk;
    }
    if (m == "ChangeChordMap") { // (segment, track scale, chordmap)
        const auto segment = _s->com.shared<Segment>(c.arg(1));
        const auto chordMap = _s->com.shared<ChordMap>(c.arg(3));
        if (!segment || !chordMap)
            return kEPointer;
        segment->chordMap = chordMap;
        return kSOk;
    }
    return std::nullopt;
}

} // namespace reluva::x86::dmusic
