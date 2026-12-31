// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/song.h"

#include "common/bytes.h"
#include "engines/factor5/formats/read.h"

#include <utility>

namespace reluva::factor5 {

namespace {

constexpr size_t kHeader = 24;
constexpr size_t kRegionSize = 12;
constexpr size_t kPatternHeader = 12;
constexpr size_t kEventSize = 8;
constexpr uint32_t kTempoEnd = 0xffffffff;
constexpr uint8_t kKeep = 0xff; // a region's program or volume
constexpr int kTrackEnds = -1;  // a region's pattern
constexpr int kTrackLoops = -2;

bool readTrack(std::span<const uint8_t> data, size_t at, size_t patterns, Song::Track &out) {
    for (;; at += kRegionSize) {
        if (!inside(data, at, kRegionSize))
            return false;
        const uint8_t *p = &data[at];
        const int pattern = readSigned16(p + 8);
        if (pattern == kTrackEnds || pattern == kTrackLoops) {
            out.end = readLE32(p);
            out.loops = pattern == kTrackLoops;
            return true;
        }
        if (pattern < 0 || size_t(pattern) >= patterns)
            return false;
        out.regions.push_back({readLE32(p), p[4] == kKeep ? -1 : p[4], p[5] == kKeep ? -1 : p[5], pattern});
    }
}

bool readPattern(std::span<const uint8_t> data, size_t at, std::vector<Song::Event> &out) {
    for (at += kPatternHeader; inside(data, at, kEventSize); at += kEventSize) {
        const uint8_t *p = &data[at];
        Song::Event event{readLE32(p), Song::Event::Kind::kNote, readLE16(p + 4), p[6], p[7]};
        if (event.number == 0xff && event.value == 0xff)
            return true;
        if (event.number >= 0x80 && event.value >= 0x80) {
            event.kind = Song::Event::Kind::kControl;
            event.number = p[7] & 0x7f;
            event.value = p[6] & 0x7f;
        } else if (event.number >= 0x80 || event.value >= 0x80) {
            event.kind = Song::Event::Kind::kOther;
        }
        out.push_back(event);
    }
    return false;
}

} // namespace

Error parseSong(std::span<const uint8_t> data, Song &out) {
    out = {};
    const Error damaged = Error::fail("The song is damaged");
    if (data.size() < kHeader)
        return damaged;
    const size_t tracks = readLE32(data.data());
    const size_t patterns = readLE32(&data[4]);
    const size_t channels = readLE32(&data[8]);
    const size_t tempos = readLE32(&data[12]);
    if (!inside(data, tracks, kSongTracks * 4) || !inside(data, channels, kSongTracks) || patterns > tempos ||
        tempos > data.size())
        return damaged;
    const size_t patternCount = (tempos - patterns) / 4;

    for (size_t i = 0; i < patternCount; ++i) {
        std::vector<Song::Event> pattern;
        if (!readPattern(data, readLE32(&data[patterns + i * 4]), pattern))
            return damaged;
        out.patterns.push_back(std::move(pattern));
    }
    for (size_t i = 0; i < kSongTracks; ++i) {
        const size_t at = readLE32(&data[tracks + i * 4]);
        if (at == 0)
            continue;
        Song::Track track;
        track.number = int(i);
        track.channel = data[channels + i];
        if (!readTrack(data, at, patternCount, track))
            return damaged;
        out.tracks.push_back(std::move(track));
    }
    out.tempos.push_back({0, readLE32(&data[16])});
    for (size_t at = tempos; inside(data, at, 4); at += 8) {
        const uint32_t tick = readLE32(&data[at]);
        if (tick == kTempoEnd)
            return Error::success();
        if (!inside(data, at, 8))
            break;
        out.tempos.push_back({tick, readLE32(&data[at + 4])});
    }
    return damaged;
}

} // namespace reluva::factor5
