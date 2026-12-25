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
inline std::vector<uint8_t> makePlayedMessages(int part) {
    const int messages = part == 3 ? 720 : 420;
    FileWriter file;
    for (int i = 0; i < messages; ++i)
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

/** Rooms 1, 2, and 13 with the way to its other world beside Al, which is 27; the next has the sleeper beside him. */
inline std::vector<uint8_t> makePlayedRooms3() {
    std::vector<paganitzu::Room> rooms(30);
    const auto make = [](std::initializer_list<std::string_view> rows) { return makeRoom(rows, kThings3); };
    rooms[1] = make({"RAg.~..O.r...g", "D#.##l########", "w.......P.....", "#####.##.##.##", "Q....l.....E..",
                     "############.#", "u.d.r.........", "..............", "O##########.##", "...^#........."});
    rooms[2] = make({"...A.."});
    rooms[13] = make({"g", "", "", "", "A."});
    rooms[13][80] = 0;
    rooms[14] = make({"AE............", "..............", ".............."});
    rooms[27] = make({"A....g", "", "", "w......"});
    return makeBsave(makeRooms(rooms));
}

/** With the pictures of the title, the story and what's told later all in one, EGA's and then CGA's. */
inline std::vector<uint8_t> makePlayedLibrary1() {
    return makeLibrary({"P2APOEGA", "P2SOFEGA", "P2PROEGA", "P2PREEGA", "P1_BACKE", "P1_TITEG", "P2BAKTIT",
                        "P1_ROSE1", "P1_ROSE2", "P1_ROSE3", "P1_ROSE4", "P1SPARK1", "P1SPARK2", "P1SPARK3",
                        "P1ALSPIE", "CARDSE",   "AL_NORM",  "PILLAR1",  "AL_HAPPY", "PILLAR2",  "OMI1",
                        "OMI2",     "OMI3",     "AL_DUMB",  "AL_HURT",  "AL_POOR",  "AL_MAD"},
                       {"P2APOCGA.PCC", "P2SOFCGA.PCC", "P2PROCGA.PCC", "P2PRECGA.PCC", "P1_BACKC.PCC", "P1_TITCG.PCC",
                        "P1ALSPIC.PCC", "CARDSC.PCC", "AL_NORM.CGA", "PILLAR1.CGA", "AL_HAPPY.CGA", "PILLAR2.CGA",
                        "OMI1.CGA", "OMI2.CGA", "OMI3.CGA", "AL_DUMB.CGA", "AL_HURT.CGA", "AL_POOR.CGA", "AL_MAD.CGA"});
}
inline std::vector<uint8_t> makePlayedLibrary2() {
    return makeLibrary({"P2APOEGA", "P2SOFEGA", "P2PROEGA", "P2PREEGA", "P2IMAGE3", "P2ALFALE", "P2DOORE",
                        "P2TITLE",  "P2BAKTIT", "P2SHIN1",  "P2SHIN2",  "P2SHIN3",  "P2SHIN4",  "P2_DAG3E",
                        "CARDSE",   "ALTALKE",  "ALSBACKE", "BACK2",    "BLUEAL",   "BLUEOMI",  "ALDEAD",
                        "OMIDAG",   "OMIALDAG", "BLUEDIE",  "ALAWE"},
                       {"P2APOCGA.PCC", "P2SOFCGA.PCC", "P2PROCGA.PCC", "P2PRECGA.PCC", "P2IMAGC3.PCC", "P2ALFALC.PCC",
                        "P2DOORC.PCC",  "P2TITLC.PCC",  "P2_DAG3C.PCC", "CARDSC.PCC",   "ALTALKC.PCC",  "ALSBACKC.PCC",
                        "BLUEALC.PCC",  "BLUEOMIC.PCC", "ALDEADC.PCC",  "OMIDAGC.PCC",  "OMIALDAC.PCC", "BLUEDIEC.PCC",
                        "ALAWEC.PCC",   "BLDAG1.PCC",   "BLDAG2.PCC",   "BLDAG3.PCC",   "BLDAG4.PCC"});
}
inline std::vector<uint8_t> makePlayedLibrary3() {
    return makeLibrary(
        {"P2APOEGA", "P2SOFEGA", "P2PROEGA", "P2PREEGA", "ALDEAD",  "GUTS1E",   "P3TITE",   "P3TITANI", "OMISKULL",
         "P2BAKTIT", "CARDSE",   "EGAALSP2", "EGASKSM",  "COSMO",   "PAGANITZ", "OMICLOSE", "EXTHUT",   "HUTINT2",
         "OMISHOW2", "NIGHT",    "ENDBL1",   "ENDBL2",   "FINALSP", "SKARENA",  "SUNSET1"},
        {"P2APOCGA.PCC", "P2SOFCGA.PCC", "P2PROCGA.PCC", "P2PRECGA.PCC", "ALDEADC.PCC", "GUTS1C.PCC", "P3TITC.PCC",
         "OMISKULC.PCC", "CARDSC.PCC", "P3CGAP1.PCC", "P3CGAP2.PCC", "P3CGAP3.PCC", "P3CGAP4.PCC", "P3CGAP5.PCC",
         "P3CGAP6.PCC", "P3CGAP7.PCC", "P3CGASHO.PCC", "P3CGANIG.PCC", "CGAEND.PCC"});
}
///@}

/** The smallest file that reads as `content`, and can be played with. */
inline std::vector<uint8_t> makeContent(int part, paganitzu::Content content) {
    switch (content) {
    case paganitzu::Content::kProgram:
        return part == 1 ? makeProgram1() : part == 2 ? makeProgram2() : makeProgram3();
    case paganitzu::Content::kFont:
        return makeFont();
    case paganitzu::Content::kMessages:
        return makePlayedMessages(part);
    case paganitzu::Content::kRooms:
        return part == 1 ? makePlayedRooms1() : part == 2 ? makePlayedRooms2() : makePlayedRooms3();
    case paganitzu::Content::kEgaPictures:
    case paganitzu::Content::kCgaPictures: {
        FileWriter tiles;
        for (int tile = 0; tile < 100; ++tile)
            tiles.add(content == paganitzu::Content::kEgaPictures ? makeEgaTile(tile % 16) : makeCgaTile(tile % 4));
        return makeBsave(tiles.data);
    }
    case paganitzu::Content::kPictureLibrary:
        return part == 1 ? makePlayedLibrary1() : part == 2 ? makePlayedLibrary2() : makePlayedLibrary3();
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
                const bool isEnding = file.name == "paga3.018";
                const std::vector<uint8_t> data = isEnding ? makeEndingProgram() : makeContent(part, *content);
                std::ofstream(dir / file.name, std::ios::binary)
                    .write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
            }
}

} // namespace reluva::test
