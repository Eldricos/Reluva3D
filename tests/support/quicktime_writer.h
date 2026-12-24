// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "tests/support/big_endian_writer.h"

#include <cstdint>
#include <string>
#include <vector>

// Writes QuickTime movies for the tests that read them.
namespace reluva::test {

using Bytes = std::vector<uint8_t>;

/** An atom of a movie's header. */
inline Bytes atom(const char *name, const Bytes &contents) {
    return BigEndianWriter().u32(uint32_t(contents.size() + 8)).tag(name).add(contents).data;
}

/** One after another. */
inline Bytes joined(const std::vector<Bytes> &parts) {
    BigEndianWriter w;
    for (const Bytes &p : parts)
        w.add(p);
    return w.data;
}

/** An image description; with `colors` (three bytes each) as its palette. */
inline Bytes imageDescription(const char *codec, int width, int height, int depth, const Bytes &colors = {}) {
    BigEndianWriter w;
    w.tag(codec).zeros(24).u16(width).u16(height).zeros(46).u16(depth);
    if (colors.empty()) {
        w.u16(0xffff);
    } else {
        w.u16(0).u32(0).u16(0).u16(int(colors.size() / 3) - 1);
        for (size_t i = 0; i < colors.size(); i += 3)
            w.u16(int(i / 3)).u16(colors[i] << 8).u16(colors[i + 1] << 8).u16(colors[i + 2] << 8);
    }
    return BigEndianWriter().u32(uint32_t(w.data.size() + 4)).add(w.data).data;
}

/** A track to write; it has one description, and all its samples in one piece of the file. */
struct TestTrack {
    uint32_t id = 1;
    const char *type = "vide";
    uint32_t timeScale = 100;
    Bytes description;
    std::vector<uint32_t> sizes; // of its samples, all in one chunk
    uint32_t sampleTime = 10;
    uint32_t chunk = 0; // where in the file
    Bytes edits;        // 'elst' after its version and count
    std::vector<uint32_t> keys;
    Bytes references; // 'tref'
    int width = 0;
    int height = 0;
};

inline Bytes trackAtom(const TestTrack &t) {
    const bool sound = std::string(t.type) == "soun";
    const uint32_t count = sound ? t.sizes.front() : uint32_t(t.sizes.size());
    BigEndianWriter stsz;
    stsz.u32(0).u32(sound ? 1 : 0).u32(count);
    if (!sound)
        for (const uint32_t s : t.sizes)
            stsz.u32(s);
    std::vector<Bytes> tables = {
        atom("stsd", BigEndianWriter().u32(0).u32(1).add(t.description).data),
        atom("stts", BigEndianWriter().u32(0).u32(1).u32(count).u32(sound ? 1 : t.sampleTime).data),
        atom("stsz", stsz.data),
        atom("stsc", BigEndianWriter().u32(0).u32(1).u32(1).u32(count).u32(1).data),
        atom("stco", BigEndianWriter().u32(0).u32(1).u32(t.chunk).data),
    };
    if (!t.keys.empty()) {
        BigEndianWriter stss;
        stss.u32(0).u32(uint32_t(t.keys.size()));
        for (const uint32_t k : t.keys)
            stss.u32(k);
        tables.push_back(atom("stss", stss.data));
    }
    std::vector<Bytes> parts = {
        atom("tkhd",
             BigEndianWriter().u32(1).u32(0).u32(0).u32(t.id).zeros(60).u16(t.width).u16(0).u16(t.height).u16(0).data)};
    if (!t.edits.empty())
        parts.push_back(
            atom("edts", atom("elst", BigEndianWriter().u32(0).u32(uint32_t(t.edits.size() / 12)).add(t.edits).data)));
    if (!t.references.empty())
        parts.push_back(atom("tref", t.references));
    parts.push_back(atom(
        "mdia",
        joined({atom("mdhd",
                     BigEndianWriter().u32(0).u32(0).u32(0).u32(t.timeScale).u32(count * t.sampleTime).u32(0).data),
                atom("hdlr", BigEndianWriter().u32(0).tag("mhlr").tag(t.type).zeros(12).data),
                atom("minf", joined({atom("hdlr", BigEndianWriter().u32(0).tag("dhlr").tag("alis").zeros(12).data),
                                     atom("stbl", joined(tables))}))})));
    return atom("trak", joined(parts));
}

/** A movie's header, of 200 units a second and 400 long. */
inline Bytes movieAtom(const std::vector<TestTrack> &tracks) {
    std::vector<Bytes> parts = {atom("mvhd", BigEndianWriter().u32(0).u32(0).u32(0).u32(200).u32(400).zeros(80).data)};
    for (const TestTrack &t : tracks)
        parts.push_back(trackAtom(t));
    return atom("moov", joined(parts));
}

} // namespace reluva::test
