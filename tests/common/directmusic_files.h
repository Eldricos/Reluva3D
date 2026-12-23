// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectMusic's files, made up: a collection of one instrument, a style and
// a segment.

#pragma once

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

namespace reluva::test {

// A RIFF chunk: id, little-endian size, bytes, padded to even.
inline std::vector<uint8_t> riffChunk(const std::string &id, const std::vector<uint8_t> &body) {
    std::vector<uint8_t> out(id.begin(), id.end());
    for (int i = 0; i < 4; ++i)
        out.push_back(uint8_t(body.size() >> (8 * i)));
    out.insert(out.end(), body.begin(), body.end());
    if (body.size() & 1)
        out.push_back(0);
    return out;
}
inline std::vector<uint8_t> riffList(const std::string &id, const std::string &type,
                                     const std::vector<std::vector<uint8_t>> &children) {
    std::vector<uint8_t> body(type.begin(), type.end());
    for (const auto &c : children)
        body.insert(body.end(), c.begin(), c.end());
    return riffChunk(id, body);
}
inline std::vector<uint8_t> le(std::initializer_list<uint32_t> words, int width = 4) {
    std::vector<uint8_t> out;
    for (uint32_t w : words)
        for (int i = 0; i < width; ++i)
            out.push_back(uint8_t(w >> (8 * i)));
    return out;
}
inline std::vector<uint8_t> cat(std::initializer_list<std::vector<uint8_t>> parts) {
    std::vector<uint8_t> out;
    for (const auto &p : parts)
        out.insert(out.end(), p.begin(), p.end());
    return out;
}

// A DLS collection: one instrument (bank 1, program 5) whose one region
// (keys 40-80) plays a looped 100 Hz square wave recorded at key 57,
// with a release of `release` time cents.
inline std::vector<uint8_t> buildTestDls(int32_t release = -1200 * 65536) {
    std::vector<uint8_t> samples;
    for (int i = 0; i < 4410; ++i) {
        const int16_t v = (i / 110) % 2 ? 8000 : -8000;
        samples.push_back(uint8_t(v));
        samples.push_back(uint8_t(uint16_t(v) >> 8));
    }
    const std::vector<uint8_t> wsmp = cat({le({20}), le({57, 0}, 2), le({0, 0, 1}), le({16, 0, 0, 4400})});
    const std::vector<uint8_t> wave =
        riffList("LIST", "wave",
                 {riffChunk("fmt ", cat({le({1, 1}, 2), le({22050, 44100}), le({2, 16}, 2)})), riffChunk("wsmp", wsmp),
                  riffChunk("data", samples)});
    const std::vector<uint8_t> region =
        riffList("LIST", "rgn ",
                 {riffChunk("rgnh", le({40, 80, 0, 0, 0, 0}, 2)), riffChunk("wlnk", cat({le({0, 0}, 2), le({1, 0})}))});
    const std::vector<uint8_t> art = riffList(
        "LIST", "lart", {riffChunk("art1", cat({le({8, 1}), le({0, 0, 0x209, 0}, 2), le({uint32_t(release)})}))});
    const std::vector<uint8_t> ins =
        riffList("LIST", "ins ", {riffChunk("insh", le({1, 1, 5})), riffList("LIST", "lrgn", {region}), art});
    return riffList("RIFF", "DLS ",
                    {riffChunk("colh", le({1})), riffList("LIST", "lins", {ins}), riffChunk("ptbl", le({8, 1, 0})),
                     riffList("LIST", "wvpl", {wave})});
}

inline std::vector<uint8_t> utf16(const std::string &text) {
    std::vector<uint8_t> out;
    for (char c : text) {
        out.push_back(uint8_t(c));
        out.push_back(0);
    }
    out.push_back(0);
    out.push_back(0);
    return out;
}

// A style of one pattern and a motif, the segment that plays it for four
// measures, and the collection both name.
struct Music {
    std::vector<uint8_t> style;
    std::vector<uint8_t> segment;
    std::vector<uint8_t> dls = buildTestDls(-5000 * 65536); // a quick release
    Music();
    bool read(const std::string &name, std::vector<uint8_t> &out) const {
        const std::map<std::string, const std::vector<uint8_t> *> files = {
            {"test.sgt", &segment}, {"test.sty", &style}, {"test.dls", &dls}};
        const auto it = files.find(name);
        if (it == files.end())
            return false;
        out = *it->second;
        return true;
    }
};

inline Music::Music() {
    // A style: one part of four notes, one on each beat, in one pattern;
    // its band plays them on the test DLS's instrument (bank 1, 5).
    std::vector<uint8_t> prth = {4, 4, 4, 0};
    for (int v = 0; v < 32; ++v) {
        const auto w = le({v == 0 ? 0x3fffffffu : 0x20000000u});
        prth.insert(prth.end(), w.begin(), w.end());
    }
    for (int i = 0; i < 16; ++i)
        prth.push_back(uint8_t(i + 1));
    prth = cat({prth, le({1}, 2), {0, 0, 0, 0}});
    std::vector<uint8_t> notes = le({22});
    for (int beat = 0; beat < 4; ++beat)
        notes = cat({notes, le({uint32_t(beat * 4), 1, 96}), le({0, 60}, 2), {127, 0, 0, 0, 0, 16}});
    std::vector<uint8_t> prfc(prth.begin() + 132, prth.begin() + 148);
    prfc = cat({prfc, le({0}, 2), {0, 0, 0, 1}});
    const std::vector<uint8_t> bins = cat({le({0x105, 0, 0, 0, 0, 0, 0, 0xe3}), {64, 127}, le({0}, 2), le({0})});
    const std::vector<uint8_t> band = riffList(
        "RIFF", "DMBD",
        {riffList(
            "LIST", "lbil",
            {riffList("LIST", "lbin",
                      {riffChunk("bins", bins), riffList("LIST", "DMRF", {riffChunk("file", utf16("test.dls"))})})})});
    double tempo = 120;
    std::vector<uint8_t> tempoBytes(8);
    std::memcpy(tempoBytes.data(), &tempo, 8);
    style = riffList(
        "RIFF", "DMST",
        {riffChunk("styh", cat({{4, 4, 4, 0}, tempoBytes})),
         riffList("LIST", "part", {riffChunk("prth", prth), riffChunk("note", notes)}),
         riffList("LIST", "pttn",
                  {riffChunk("ptnh", cat({{4, 4, 4, 0, 1, 100}, le({0, 1}, 2)})),
                   riffList("LIST", "pref", {riffChunk("prfc", prfc)})}),
         riffList("LIST", "pttn",
                  {riffChunk("ptnh", cat({{4, 4, 4, 0, 1, 100}, le({16, 1}, 2)})),
                   riffList("LIST", "UNFO", {riffChunk("UNAM", utf16("Hit"))}), riffChunk("mtfs", le({5, 0, 0, 0, 0})),
                   riffList("LIST", "pref", {riffChunk("prfc", prfc)})}),
         band});
    const std::vector<uint8_t> trkh(32, 0);
    segment = riffList(
        "RIFF", "DMSG",
        {riffChunk("segh", le({0, 4 * 3072, 0, 0, 0, 0})),
         riffList(
             "LIST", "trkl",
             {riffList(
                  "RIFF", "DMTK",
                  {riffChunk("trkh", trkh), riffChunk("cmnd", cat({le({12, 0}), le({0}, 2), {0, 0, 50, 0, 0, 0}}))}),
              riffList("RIFF", "DMTK", {riffChunk("trkh", trkh), riffChunk("tetr", cat({le({16, 0, 0}), tempoBytes}))}),
              riffList("RIFF", "DMTK",
                       {riffChunk("trkh", trkh),
                        riffList("LIST", "sttr",
                                 {riffList("LIST", "strf",
                                           {riffChunk("stmp", le({0})),
                                            riffList("LIST", "DMRF", {riffChunk("file", utf16("test.sty"))})})})})})});
}

} // namespace reluva::test
