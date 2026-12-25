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

/** The smallest file that reads as `content`. */
inline std::vector<uint8_t> makeContent(paganitzu::Content content) {
    switch (content) {
    case paganitzu::Content::kProgram:
        return FileWriter().text("MZ made up").data;
    case paganitzu::Content::kFont:
        return makeFont();
    case paganitzu::Content::kMessages:
        return FileWriter().u16(6).u8(0).u8(0).text("AeHI").data;
    case paganitzu::Content::kRooms: {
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
        return makeLibrary();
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
                const std::vector<uint8_t> data = makeContent(*content);
                std::ofstream(dir / file.name, std::ios::binary)
                    .write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
            }
}

} // namespace reluva::test
