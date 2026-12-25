// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/render/artwork.h"

#include "common/log.h"
#include "engines/paganitzu/formats/pictures.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace reluva::paganitzu {

namespace {

/** The opening's, the title's and the ending's pictures for EGA, and theirs for CGA; Part 1's ending has a rule. */
constexpr std::array<std::pair<std::string_view, std::string_view>, 27> kCgaNames{{
    {"P2APOEGA.PCC", "P2APOCGA.PCC"}, {"P2SOFEGA.PCC", "P2SOFCGA.PCC"}, {"P2PROEGA.PCC", "P2PROCGA.PCC"},
    {"P2PREEGA.PCC", "P2PRECGA.PCC"}, {"P1_BACKE.PCC", "P1_BACKC.PCC"}, {"P2IMAGE3.PCC", "P2IMAGC3.PCC"},
    {"P2ALFALE.PCC", "P2ALFALC.PCC"}, {"P2DOORE.PCC", "P2DOORC.PCC"},   {"SKULLE.PCC", "SKULLC.PCC"},
    {"OMIALDAG.PCX", "OMIALDAC.PCX"}, {"ALDEAD.PCC", "ALDEADC.PCC"},    {"GUTS1E.PCC", "GUTS1C.PCC"},
    {"P1_TITEG.PCC", "P1_TITCG.PCC"}, {"P1ALSPIE.PCC", "P1ALSPIC.PCC"}, {"CARDSE.PCC", "CARDSC.PCC"},
    {"P2TITLE.PCC", "P2TITLC.PCC"},   {"P2_DAG3E.PCC", "P2_DAG3C.PCC"}, {"P3TITE.PCC", "P3TITC.PCC"},
    {"OMISKULL.PCC", "OMISKULC.PCC"}, {"ALTALKE.PCC", "ALTALKC.PCC"},   {"ALSBACKE.PCC", "ALSBACKC.PCC"},
    {"BLUEAL.PCC", "BLUEALC.PCC"},    {"OMIDAG.PCC", "OMIDAGC.PCC"},    {"OMIALDAG.PCC", "OMIALDAC.PCC"},
    {"BLUEOMI.PCC", "BLUEOMIC.PCC"},  {"ALAWE.PCC", "ALAWEC.PCC"},      {"BLUEDIE.PCC", "BLUEDIEC.PCC"},
}};

} // namespace

const PictureLibrary::Entry *Artwork::find(const PictureLibrary &library, std::string_view name) const {
    if (display == Display::kEga)
        return library.find(name);
    if (&library == &ending && part == 1)
        return library.find(std::string(name.substr(0, name.find('.'))) + ".CGA");
    const auto *const named = std::ranges::find(kCgaNames, name, &decltype(kCgaNames)::value_type::first);
    return library.find(named == kCgaNames.end() ? name : named->second);
}

Error Artwork::load(const Part &part, const std::filesystem::path &dir, Display display) {
    const auto read = [&](const std::string &extension, const auto &reader) {
        std::vector<uint8_t> file;
        Error err = readPartFile(part, dir, extension, file) ? reader(file) : Error::fail("can't be read");
        return err ? Error::fail(part.prefix + extension + " " + err.message) : err;
    };
    const auto pictures = [display](std::vector<Surface> &out, size_t needed) {
        return [&out, needed, display](const std::vector<uint8_t> &file) {
            Error err = readPictures(file, display, out);
            return !err && out.size() < needed ? Error::fail("holds too few pictures") : err;
        };
    };
    const auto library = [](PictureLibrary &out) {
        return [&out](std::vector<uint8_t> &file) { return out.open(std::move(file)); };
    };
    this->part = part.number;
    this->display = display;
    // As many as play draws.
    constexpr size_t kTiles = 100;
    constexpr size_t kDigits = 10;
    constexpr size_t kMenuTiles = 78;
    constexpr size_t kInscriptionTiles = 96;
    constexpr size_t kMouthTiles = 99;
    constexpr size_t kSceneTiles = 8;
    const bool isPart2 = part.number == 2;
    const auto pictureFile = [&](const char *ega, const char *cga) { return display == Display::kCga ? cga : ega; };
    for (const Error &err :
         {read(".007", [&](const std::vector<uint8_t> &file) { return rooms.read(file); }),
          read(pictureFile(".012", ".013"), pictures(tiles, kTiles)),
          read(pictureFile(".014", ".015"), pictures(digits, kDigits)),
          read(pictureFile(".010", ".011"), pictures(menuTiles, kMenuTiles)),
          read(pictureFile(".016", part.number == 1 ? ".008" : ".017"),
               part.number == 1 ? pictures(inscriptionTiles, kInscriptionTiles)
                                : pictures(isPart2 ? faceTiles : otherTiles, kTiles)),
          read(".003", [&](const std::vector<uint8_t> &file) { return font.read(file); }),
          read(".005", [&](const std::vector<uint8_t> &file) { return messages.read(file); }),
          read(".004", library(opening)), read(".006", library(title)),
          read(part.number == 1 || (part.number == 3 && display == Display::kCga) ? ".009" : ".008", library(ending))})
        if (err)
            return err;
    if (isPart2)
        for (const Error &err :
             {read(pictureFile(".018", ".019"), pictures(mouthTiles, kMouthTiles)),
              read(pictureFile(".020", ".021"), pictures(dreamTiles, kTiles)),
              display == Display::kCga ? Error::success() : read(".009", pictures(sceneTiles, kSceneTiles))})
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
