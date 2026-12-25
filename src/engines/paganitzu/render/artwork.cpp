// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/render/artwork.h"

#include "common/log.h"
#include "engines/paganitzu/formats/pictures.h"

#include <cstdint>
#include <string>
#include <utility>

namespace reluva::paganitzu {

Error Artwork::load(const Part &part, const std::filesystem::path &dir) {
    const auto read = [&](const std::string &extension, const auto &reader) {
        std::vector<uint8_t> file;
        Error err = readPartFile(part, dir, extension, file) ? reader(file) : Error::fail("can't be read");
        return err ? Error::fail(part.prefix + extension + " " + err.message) : err;
    };
    const auto pictures = [](std::vector<Surface> &out, size_t needed) {
        return [&out, needed](const std::vector<uint8_t> &file) {
            Error err = readPictures(file, Display::kEga, out);
            return !err && out.size() < needed ? Error::fail("holds too few pictures") : err;
        };
    };
    const auto library = [](PictureLibrary &out) {
        return [&out](std::vector<uint8_t> &file) { return out.open(std::move(file)); };
    };
    this->part = part.number;
    // As many as play draws.
    constexpr size_t kTiles = 100;
    constexpr size_t kDigits = 10;
    constexpr size_t kMenuTiles = 78;
    constexpr size_t kInscriptionTiles = 96;
    constexpr size_t kMouthTiles = 99;
    constexpr size_t kSceneTiles = 8;
    const bool isPart2 = part.number == 2;
    for (const Error &err : {read(".007", [&](const std::vector<uint8_t> &file) { return rooms.read(file); }),
                             read(".012", pictures(tiles, kTiles)), read(".014", pictures(digits, kDigits)),
                             read(".010", pictures(menuTiles, kMenuTiles)),
                             read(".016", part.number == 1 ? pictures(inscriptionTiles, kInscriptionTiles)
                                                           : pictures(isPart2 ? faceTiles : otherTiles, kTiles)),
                             read(".003", [&](const std::vector<uint8_t> &file) { return font.read(file); }),
                             read(".005", [&](const std::vector<uint8_t> &file) { return messages.read(file); }),
                             read(".004", library(opening)), read(".006", library(title)),
                             read(part.number == 1 ? ".009" : ".008", library(ending))})
        if (err)
            return err;
    if (isPart2)
        for (const Error &err :
             {read(".018", pictures(mouthTiles, kMouthTiles)), read(".020", pictures(dreamTiles, kTiles)),
              read(".009", pictures(sceneTiles, kSceneTiles))})
            if (err)
                return err;
    for (const Error &err :
         {read(".002", [&](const std::vector<uint8_t> &file) { return program.read(part.number, file); }),
          read(".001", [&](const std::vector<uint8_t> &file) { return titleTexts.read(part.number, file); })})
        if (err)
            log::warning("paganitzu: %s; its texts are left out", err.message.c_str());
    if (part.number == 3)
        if (const Error err = read(".018", [&](const std::vector<uint8_t> &file) { return endingTexts.read(file); }))
            log::warning("paganitzu: %s; its texts are left out", err.message.c_str());
    return Error::success();
}

} // namespace reluva::paganitzu
