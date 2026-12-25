// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Cut scenes made up for tests: a film, and the pictures, colours, sounds
// and music it can have.

#include "tests/engines/jedi/fixtures.h"

#include <string>
#include <vector>

namespace reluva::test {

/** A film's command: its code, then its values. */
using FilmCommand = std::vector<int>;

/** Something in a film: a file as an .lfd lists it, and what it does. The end is added. */
struct FilmPart {
    std::string file;
    std::vector<FilmCommand> commands;
};

/** A FILM. */
inline Bytes makeFilm(int length, const std::vector<FilmPart> &parts) {
    Bytes out;
    put16(out, {4, length, int(parts.size())});
    for (const FilmPart &part : parts) {
        const size_t dot = part.file.rfind('.');
        const std::string type = part.file.substr(dot + 1);
        Bytes commands;
        for (const FilmCommand &c : part.commands) {
            put16(commands, {int(c.size()) * 2 + 2});
            for (const int v : c)
                put16(commands, {v});
        }
        put16(commands, {4, 2});
        putName(out, type, 4);
        putName(out, part.file.substr(0, dot), 8);
        put32(out, {commands.size() + 22});
        put16(out, {type == "VIEW"   ? 2
                    : type == "PLTT" ? 4
                    : type == "VOIC" ? 5
                                     : 3,
                    int(part.commands.size()) + 1, int(commands.size())});
        put(out, commands);
    }
    putName(out, "END", 4);
    putName(out, "UNTITLED", 8);
    put32(out, {18});
    put16(out, {1});
    return out;
}

/** A DELT of one colour. */
inline Bytes makeDelta(int left, int top, int w, int h, uint8_t color) {
    Bytes out;
    put16(out, {left, top, left + w - 1, top + h - 1});
    for (int y = 0; y < h; ++y) {
        put16(out, {w << 1, left, top + y});
        out.resize(out.size() + size_t(w), color);
    }
    put16(out, {0});
    return out;
}

/** An ANIM of several. */
inline Bytes makeAnimation(const std::vector<Bytes> &frames) {
    Bytes out;
    put16(out, {int(frames.size())});
    for (const Bytes &frame : frames) {
        put32(out, {frame.size()});
        put(out, frame);
    }
    return out;
}

/** A PLTT from an entry on, three bytes a colour. */
inline Bytes makeColors(int first, const Bytes &colors) {
    Bytes out = {uint8_t(first), uint8_t(first + int(colors.size() / 3) - 1)};
    put(out, colors);
    out.push_back(0);
    return out;
}

/** A VOIC of a second at 10,000 Hz, all of its samples alike. */
inline Bytes makeVoice(uint8_t sample) {
    Bytes out = bytesOf("Creative Voice File\x1a");
    put16(out, {26, 0x010a, 0x1129});
    constexpr int kSamples = 10000;
    put(out, {1, uint8_t(kSamples + 2), uint8_t((kSamples + 2) >> 8), 0, 156, 0});
    out.resize(out.size() + kSamples, sample);
    out.push_back(0);
    return out;
}

/** A .gmd, each track its messages but for the end. */
inline Bytes makeMusic(const std::vector<Bytes> &tracks) {
    const auto chunk = [](Bytes &out, const char *type, const Bytes &data) {
        put(out, bytesOf(type));
        for (int shift = 24; shift >= 0; shift -= 8)
            out.push_back(uint8_t(data.size() >> shift));
        put(out, data);
    };
    Bytes music;
    chunk(music, "MDpg", {48});
    chunk(music, "MThd", {0, 2, 0, uint8_t(tracks.size()), 480 >> 8, 480 & 255});
    for (Bytes track : tracks) {
        put(track, {0, 0xff, 0x2f, 0});
        chunk(music, "MTrk", track);
    }
    Bytes out;
    chunk(out, "MIDI", music);
    return out;
}

} // namespace reluva::test
