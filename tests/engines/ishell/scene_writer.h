// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "tests/support/quicktime_writer.h"

#include <bit>
#include <filesystem>
#include <fstream>

// Writes a small QuickTime VR scene.
namespace reluva::ishell::test {

using reluva::test::atom;
using reluva::test::BigEndianWriter;
using reluva::test::Bytes;
using reluva::test::joined;
using reluva::test::TestTrack;

/** An atom of one of QuickTime's containers, with atoms or data in it. */
inline Bytes vrAtom(const char *type, uint32_t id, const Bytes &contents, int children = 0) {
    return BigEndianWriter()
        .u32(uint32_t(contents.size() + 20))
        .tag(type)
        .u32(id)
        .u16(0)
        .u16(children)
        .u32(0)
        .add(contents)
        .data;
}

inline Bytes container(const std::vector<Bytes> &atoms) {
    return BigEndianWriter().zeros(12).add(vrAtom("sean", 1, joined(atoms), int(atoms.size()))).data;
}

/** A hot spot's name, and the node it links to unless 0, with a pan of 90 to have there. */
inline Bytes hotSpotAtom(uint32_t id, const std::string &name, uint32_t link) {
    std::vector<Bytes> atoms = {
        vrAtom("vrsg", 1, BigEndianWriter().u16(1).u16(int(name.size())).add(Bytes(name.begin(), name.end())).data)};
    if (link)
        atoms.push_back(vrAtom("link", 1,
                               BigEndianWriter()
                                   .u16(2)
                                   .u16(0)
                                   .u32(link)
                                   .zeros(24)
                                   .u32(1)
                                   .u32(std::bit_cast<uint32_t>(90.0F))
                                   .zeros(16)
                                   .data));
    return vrAtom("hots", id, joined(atoms), int(atoms.size()));
}

/**
 * A scene of 16 x 8 with two nodes. 10 is all around, red from 45 to 135
 * degrees and with hot spot 7 ("there", a link to 20) there; 20 is a still
 * picture, all green, and hot spot 8 ("back") all over it.
 */
inline void writeScene(const std::filesystem::path &file) {
    constexpr int kWidth = 16;
    constexpr int kHeight = 8;
    const auto node = [](const char *kind, uint32_t id, const Bytes &hotSpot) {
        return container({vrAtom("ndhd", 1, BigEndianWriter().u16(2).u16(0).tag(kind).u32(id).zeros(12).data),
                          vrAtom("hspa", 1, hotSpot, 1)});
    };
    const Bytes first = node("pano", 10, hotSpotAtom(7, "there", 20));
    const Bytes second = node("obje", 20, hotSpotAtom(8, "back", 0));

    BigEndianWriter limits;
    limits.u16(2).u16(0).u32(1).u32(1);
    for (const float angle : {0.0F, 360.0F, -38.0F, 38.0F, 10.0F, 60.0F, 0.0F, 0.0F, 40.0F})
        limits.u32(std::bit_cast<uint32_t>(angle));
    const Bytes around = container({vrAtom("pdat", 1, limits.zeros(40).data)});
    const Bytes still = container({vrAtom("imtr", 1, BigEndianWriter().tag("imgt").u16(1).u32(1).data),
                                   vrAtom("hstr", 1, BigEndianWriter().tag("hott").u16(1).u32(1).data)});

    // Around it from the bottom up: rows 10 to 13 of 16 are 45 to 135 degrees.
    Bytes strip;
    for (int row = 0; row < 16; row++)
        for (int x = 0; x < 4; x++)
            strip.insert(strip.end(), {uint8_t(row >= 2 && row < 6 ? 255 : 0), 0, uint8_t(row)});
    Bytes green;
    for (int n = 0; n < kWidth * kHeight; n++)
        green.insert(green.end(), {0, 255, 0});
    // Graphics blocks of one colour each, 4 x 4: 0x60 and the count less one, then the colour.
    const Bytes stripSpots = BigEndianWriter().u32(0xe100000a).u8(0x60).u8(7).u8(0x61).u8(0).u8(0x60).u8(7).data;
    const Bytes stillSpots = BigEndianWriter().u32(0xe1000006).u8(0x67).u8(8).data;

    const std::vector<Bytes> samples = {first, second, around, still, strip, green, stripSpots, stillSpots};
    std::vector<uint32_t> places;
    uint32_t at = 8;
    for (const Bytes &sample : samples) {
        places.push_back(at);
        at += uint32_t(sample.size());
    }
    // Nodes follow each other every 10 hundredths of a second; what's of the second begins with an empty edit.
    const Bytes late = BigEndianWriter().u32(20).u32(0xffffffff).u32(0x10000).u32(20).u32(0).u32(0x10000).data;
    const auto track = [&](uint32_t id, const char *type, const Bytes &description, size_t sample, bool second20) {
        TestTrack t;
        t.id = id;
        t.type = type;
        t.description = description;
        t.sizes = {uint32_t(samples[sample].size())};
        t.chunk = places[sample];
        if (second20)
            t.edits = late;
        return t;
    };
    const auto plain = [](const char *type, const Bytes &data) {
        return BigEndianWriter().u32(uint32_t(16 + data.size())).tag(type).zeros(6).u16(1).add(data).data;
    };
    const Bytes colors(size_t(9) * 3, 0);
    const auto references = [](uint32_t pictures, uint32_t hotSpots) {
        return joined(
            {atom("imgt", BigEndianWriter().u32(pictures).data), atom("hott", BigEndianWriter().u32(hotSpots).data)});
    };
    const Bytes world = container({vrAtom("vrsc", 1, BigEndianWriter().u16(2).u16(0).u32(0).u32(10).zeros(12).data)});
    TestTrack nodes = track(1, "qtvr", plain("qtvr", world), 0, false);
    nodes.sizes = {uint32_t(first.size()), uint32_t(second.size())};
    nodes.width = kWidth;
    nodes.height = kHeight;
    TestTrack pano = track(2, "pano", plain("pano", {}), 2, false);
    pano.references = references(4, 6);
    TestTrack object = track(3, "obje", plain("obje", {}), 3, true);
    object.references = references(5, 7);
    using reluva::test::imageDescription;
    const Bytes header = reluva::test::movieAtom({
        nodes,
        pano,
        object,
        track(4, "vide", imageDescription("raw ", 4, 16, 24), 4, false),
        track(5, "vide", imageDescription("raw ", kWidth, kHeight, 24), 5, true),
        track(6, "vide", imageDescription("smc ", 4, 16, 8, colors), 6, false),
        track(7, "vide", imageDescription("smc ", kWidth, kHeight, 8, colors), 7, true),
    });
    const Bytes media = atom("mdat", joined(samples));
    std::filesystem::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char *>(media.data()), std::streamsize(media.size()));
    out.write(reinterpret_cast<const char *>(header.data()), std::streamsize(header.size()));
}

} // namespace reluva::ishell::test
