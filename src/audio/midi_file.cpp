// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/midi_file.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <string>

namespace reluva::audio {

namespace {

constexpr uint32_t kDefaultTempo = 500000; // microseconds to a quarter note
constexpr uint64_t kMaxTicks = uint64_t(1) << 31;

struct TempoChange {
    uint32_t tick;
    uint32_t microseconds;
};

bool isTag(std::span<const uint8_t> d, size_t at, const char *tag) {
    return at <= d.size() && d.size() - at >= 4 && std::memcmp(d.data() + at, tag, 4) == 0;
}

// The "data" chunk of a RIFF RMID file.
std::span<const uint8_t> unwrap(std::span<const uint8_t> d) {
    if (!isTag(d, 0, "RIFF") || !isTag(d, 8, "RMID"))
        return d;
    for (size_t at = 12; at + 8 <= d.size();) {
        const size_t size = readLE32(d.data() + at + 4);
        const size_t body = at + 8;
        if (isTag(d, at, "data"))
            return d.subspan(body, std::min(size, d.size() - body));
        at = body + size + (size & 1);
    }
    return {};
}

struct TrackReader {
    std::span<const uint8_t> d;
    size_t at = 0;
    bool bad = false;

    uint8_t byte() {
        if (at >= d.size()) {
            bad = true;
            return 0;
        }
        return d[at++];
    }
    // 7 bits a byte, the highest first, at most 4 bytes.
    uint32_t number() {
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            const uint8_t b = byte();
            v = v << 7 | (b & 0x7f);
            if (!(b & 0x80))
                return v;
        }
        bad = true;
        return 0;
    }
    std::span<const uint8_t> block() {
        const uint32_t size = number();
        if (bad || size > d.size() - at) {
            bad = true;
            return {};
        }
        at += size;
        return d.subspan(at - size, size);
    }
};

Error readTrack(std::span<const uint8_t> data, uint16_t track, MidiFile &out, std::vector<TempoChange> &tempos) {
    constexpr uint8_t kExclusive = 0xf0;
    constexpr uint8_t kExclusiveMore = 0xf7; // the rest of one, or anything else to be sent as it is
    constexpr uint8_t kMeta = 0xff;
    constexpr uint8_t kMetaEnd = 0x2f;
    constexpr uint8_t kMetaTempo = 0x51;
    TrackReader r{data};
    uint64_t tick = 0;
    uint8_t running = 0;
    while (r.at < data.size()) {
        tick += r.number();
        if (tick > kMaxTicks)
            return Error::fail("The MIDI file is too long");
        uint8_t status = r.byte();
        if (status == kMeta) {
            const uint8_t type = r.byte();
            const auto body = r.block();
            if (r.bad)
                break;
            if (type == kMetaEnd)
                break;
            if (type == kMetaTempo && body.size() >= 3) {
                const uint32_t microseconds = uint32_t(body[0]) << 16 | uint32_t(body[1]) << 8 | body[2];
                if (microseconds)
                    tempos.push_back({uint32_t(tick), microseconds});
            }
            continue;
        }
        if (status == kExclusive || status == kExclusiveMore) {
            const auto body = r.block();
            if (status == kExclusive && !r.bad)
                out.exclusives.push_back({uint32_t(tick), track, {body.begin(), body.end()}});
            running = 0;
            continue;
        }
        if (status >= 0xf0)
            return Error::fail("The MIDI file has a message that can't be in one");
        MidiEvent e;
        e.tick = uint32_t(tick);
        e.track = track;
        if (status & 0x80) {
            running = status;
            e.data1 = r.byte();
        } else {
            // A byte of data: the same status as the last message.
            e.data1 = status;
            status = running;
            if (!status)
                return Error::fail("The MIDI file has data without a message");
        }
        e.status = status;
        const int kind = e.kind();
        if (kind != 0xc0 && kind != 0xd0)
            e.data2 = r.byte();
        if (r.bad)
            break;
        if ((e.data1 | e.data2) & 0x80)
            return Error::fail("The MIDI file has a message cut short by another");
        out.events.push_back(e);
    }
    if (r.bad)
        return Error::fail("The MIDI file has a track that's cut short");
    out.ticks = std::max(out.ticks, uint32_t(tick));
    return Error::success();
}

} // namespace

double MidiFile::secondsAt(double tick) const {
    if (tempos.empty())
        return 0;
    const auto after =
        std::upper_bound(tempos.begin(), tempos.end(), tick, [](double t, const Tempo &x) { return t < x.tick; });
    const Tempo &t = after == tempos.begin() ? *after : *std::prev(after);
    return t.seconds + (tick - t.tick) * t.secondsPerTick;
}

double MidiFile::tickAt(double s) const {
    if (tempos.empty())
        return 0;
    const auto after =
        std::upper_bound(tempos.begin(), tempos.end(), s, [](double v, const Tempo &x) { return v < x.seconds; });
    const Tempo &t = after == tempos.begin() ? *after : *std::prev(after);
    return t.tick + (s - t.seconds) / t.secondsPerTick;
}

Error readMidi(std::span<const uint8_t> data, MidiFile &out) {
    out = MidiFile{};
    const auto d = unwrap(data);
    if (!isTag(d, 0, "MThd") || d.size() < 14 || readBE32(d.data() + 4) < 6)
        return Error::fail("Not a MIDI file");
    const int format = readBE16(d.data() + 8);
    const uint16_t division = readBE16(d.data() + 12);
    if (format > 1)
        return Error::fail("The MIDI file is of format " + std::to_string(format) + ", which isn't read");
    if (!division)
        return Error::fail("The MIDI file has no measure of time");
    std::vector<TempoChange> tempos;
    size_t tracks = 0;
    for (size_t at = 8 + size_t(readBE32(d.data() + 4)); at < d.size() && d.size() - at >= 8;) {
        const size_t size = readBE32(d.data() + at + 4);
        const size_t body = at + 8;
        const size_t there = std::min(size, d.size() - body);
        // Chunks of other kinds are to be passed over.
        if (isTag(d, at, "MTrk")) {
            if (Error err = readTrack(d.subspan(body, there), uint16_t(tracks), out, tempos))
                return err;
            ++tracks;
        }
        at = body + there;
    }
    if (!tracks)
        return Error::fail("The MIDI file has no tracks");

    // Tracks in their order where they have messages at one time.
    std::stable_sort(out.events.begin(), out.events.end(),
                     [](const MidiEvent &a, const MidiEvent &b) { return a.tick < b.tick; });
    std::stable_sort(out.exclusives.begin(), out.exclusives.end(),
                     [](const MidiExclusive &a, const MidiExclusive &b) { return a.tick < b.tick; });
    std::stable_sort(tempos.begin(), tempos.end(),
                     [](const TempoChange &a, const TempoChange &b) { return a.tick < b.tick; });
    if (division & 0x8000) {
        // Frames a second, negative, and ticks a frame; 29 is NTSC's 29.97.
        const int frames = -int(int8_t(division >> 8));
        const int perFrame = division & 0xff;
        if (frames <= 0 || !perFrame)
            return Error::fail("The MIDI file has no measure of time");
        out.tempos.push_back({0, 0, 1 / ((frames == 29 ? 30000 / 1001.0 : frames) * perFrame)});
    } else {
        out.ticksPerQuarter = division;
        out.tempos.push_back({0, 0, kDefaultTempo / 1e6 / division});
        for (const TempoChange &t : tempos) {
            const MidiFile::Tempo next{t.tick, out.secondsAt(t.tick), t.microseconds / 1e6 / division};
            if (out.tempos.back().tick == t.tick)
                out.tempos.back() = next;
            else
                out.tempos.push_back(next);
        }
    }
    size_t tempo = 0;
    for (MidiEvent &e : out.events) {
        while (tempo + 1 < out.tempos.size() && out.tempos[tempo + 1].tick <= e.tick)
            ++tempo;
        e.seconds = out.tempos[tempo].seconds + (e.tick - out.tempos[tempo].tick) * out.tempos[tempo].secondsPerTick;
    }
    out.seconds = out.secondsAt(out.ticks);
    return Error::success();
}

bool hasTwoParts(const MidiFile &file) {
    bool extended = false;
    bool between = false;
    bool base = false;
    for (const MidiEvent &e : file.events) {
        if (e.kind() != 0x90 || !e.data2)
            continue;
        const int channel = e.channel() + 1;
        extended = extended || channel <= 10;
        between = between || channel == 11 || channel == 12;
        base = base || channel >= 13;
    }
    return extended && base && !between;
}

void keepPart(MidiFile &file, MidiPart part) {
    if (part == MidiPart::kAll)
        return;
    const bool base = part == MidiPart::kBase;
    std::erase_if(file.events, [&](const MidiEvent &e) { return base ? e.channel() < 12 : e.channel() > 9; });
    if (base)
        for (MidiEvent &e : file.events)
            if (e.channel() == 15)
                e.status = uint8_t(e.kind() | kDrumChannel);
}

} // namespace reluva::audio
