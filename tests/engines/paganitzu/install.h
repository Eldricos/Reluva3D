// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/detection.h"
#include "engines/paganitzu/formats/files.h"

#include "tests/engines/paganitzu/files.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace reluva::test {

/** What's needed to play a part: enough messages, rooms with a way out and some of most things, and pictures. */
///@{
inline std::vector<uint8_t> makePlayedMessages() {
    constexpr int kMessages = 420;
    FileWriter file;
    for (int i = 0; i < kMessages; ++i)
        file.padTo(size_t(i) * 56).u16(4 + 2).u8(60 + i % 20 * 10).u8(10 + i % 16 * 8).text("AeAB");
    return file.data;
}

inline std::vector<uint8_t> makePlayedRooms1() {
    return makeBsave(makeRooms({{},
                                makeRoom({"Ak.O.~.G.b....", "D############~", "S.....#Z.O...~", "......#......^",
                                          "......###r####", "gg............"}),
                                makeRoom({"...A.."})}));
}

/** Rooms 1, 2, 10 with a way out before the middle scene, 11, and 15 with its lever beside Al, for his dream. */
inline std::vector<uint8_t> makePlayedRooms2() {
    std::vector<paganitzu::Room> rooms(16);
    const auto make = [](std::initializer_list<std::string_view> rows) { return makeRoom(rows, kThings2); };
    rooms[1] = make({"AkmKbgO......~", "D#T#L#######.#", "c.....#w...#.#", ".####.#.#.##.#", "......#....#.#",
                     "############.#", "J..j..........", "..............", "^..n....V.G.M.", "............h."});
    rooms[2] = make({"...A.."});
    rooms[10] = make({"kA.D"});
    rooms[11] = make({"..A..g"});
    rooms[15] = make({"", "", "", "", "", "............x", "............A"});
    return makeBsave(makeRooms(rooms));
}

/** With the pictures of the title, the story and what's told later all in one. */
inline std::vector<uint8_t> makePlayedLibrary1() {
    return makeLibrary({"P2APOEGA", "P2SOFEGA", "P2PROEGA", "P2PREEGA", "P1_BACKE", "P1_TITEG", "P2BAKTIT",
                        "P1_ROSE1", "P1_ROSE2", "P1_ROSE3", "P1_ROSE4", "P1SPARK1", "P1SPARK2", "P1SPARK3",
                        "P1ALSPIE", "CARDSE",   "AL_NORM",  "PILLAR1",  "AL_HAPPY", "PILLAR2",  "OMI1",
                        "OMI2",     "OMI3",     "AL_DUMB",  "AL_HURT",  "AL_POOR",  "AL_MAD"});
}
inline std::vector<uint8_t> makePlayedLibrary2() {
    return makeLibrary({"P2APOEGA", "P2SOFEGA", "P2PROEGA", "P2PREEGA", "P2IMAGE3", "P2ALFALE", "P2DOORE",
                        "P2TITLE",  "P2BAKTIT", "P2SHIN1",  "P2SHIN2",  "P2SHIN3",  "P2SHIN4",  "P2_DAG3E",
                        "CARDSE",   "ALTALKE",  "ALSBACKE", "BACK2",    "BLUEAL",   "BLUEOMI",  "ALDEAD",
                        "OMIDAG",   "OMIALDAG", "BLUEDIE",  "ALAWE"});
}
///@}

/** The smallest file that reads as `content`; Parts 1's and 2's can be played with. */
inline std::vector<uint8_t> makeContent(int part, paganitzu::Content content) {
    switch (content) {
    case paganitzu::Content::kProgram:
        if (part == 3)
            return FileWriter().text("MZ made up").data;
        return part == 1 ? makeProgram1() : makeProgram2();
    case paganitzu::Content::kFont:
        return makeFont();
    case paganitzu::Content::kMessages:
        if (part != 3)
            return makePlayedMessages();
        return FileWriter().u16(6).u8(0).u8(0).text("AeHI").data;
    case paganitzu::Content::kRooms: {
        if (part != 3)
            return part == 1 ? makePlayedRooms1() : makePlayedRooms2();
        paganitzu::Room room{};
        for (size_t cell = 0; cell < room.size(); ++cell)
            room[cell] = uint16_t(cell % 40);
        return makeBsave(makeRooms({{}, room}));
    }
    case paganitzu::Content::kEgaPictures:
    case paganitzu::Content::kCgaPictures: {
        FileWriter tiles;
        for (int tile = 0; tile < 100; ++tile)
            tiles.add(content == paganitzu::Content::kEgaPictures ? makeEgaTile(tile % 16) : makeCgaTile(tile % 4));
        return makeBsave(tiles.data);
    }
    case paganitzu::Content::kPictureLibrary:
        if (part == 3)
            return makeLibrary();
        return part == 1 ? makePlayedLibrary1() : makePlayedLibrary2();
    }
    return {};
}

/** Makes a folder with every file of `gameId` by name, each of which reads, none of them the game's own. */
inline void makePaganitzu(const std::filesystem::path &dir, const std::string &gameId) {
    std::filesystem::create_directories(dir);
    for (const paganitzu::Release &release : paganitzu::releases())
        if (release.variant.gameId == gameId)
            for (const FileSignature &file : release.variant.files) {
                const int part = paganitzu::findPart(gameId)->number;
                const auto content = paganitzu::contentOf(part, std::filesystem::path(file.name).extension().string());
                if (!content)
                    continue;
                const std::vector<uint8_t> data = makeContent(part, *content);
                std::ofstream(dir / file.name, std::ios::binary)
                    .write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
            }
}

} // namespace reluva::test
