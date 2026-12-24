// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/verify.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/xwing/formats/fonts.h"
#include "engines/xwing/formats/mission.h"
#include "engines/xwing/formats/model.h"
#include "engines/xwing/formats/music.h"
#include "engines/xwing/formats/pictures.h"
#include "engines/xwing/formats/text.h"
#include "engines/xwing/game_files.h"
#include "image/bmp.h"
#include "video/sanm.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>

namespace reluva::xwing {

namespace {

namespace stdfs = std::filesystem;
using Bytes = std::vector<uint8_t>;

// The install's lists of files, and what comes before each name in them.
constexpr struct {
    const char *name;
    const char *folder;
} kLists[] = {
    {"FLIGHTMODELS/SPACECRAFT0.LST", ""},  {"FLIGHTMODELS/EQUIPMENT0.LST", ""}, {"RESDATA.TXT", ""},
    {"MISSIONS/MISSION.LST", "MISSIONS/"}, {"MELEE/MISSION.LST", "MELEE/"},
};

// Listed, but on neither of the retail CDs.
constexpr const char *kNeverShipped[] = {
    "flightmodels/modstrikecruiser.opt",
    "flightmodels/piratejunkyardbase.opt",
    "flightmodels/homingminea.opt",
};

template<typename Contents, Error (*Parse)(const Bytes &, Contents &)>
std::string readsWith(const stdfs::path &file) {
    Bytes data;
    if (!readFile(file, data))
        return "can't be read";
    Contents contents;
    const Error err = Parse(data, contents);
    return err ? err.message : std::string();
}

Error parseWholeMusic(const Bytes &data, Music &music) {
    return parseMusic(data, music);
}

Error parseBmp(const Bytes &data, image::Bitmap &bitmap) {
    return image::decodeBmp(data, bitmap);
}

std::string readsAsMovie(const stdfs::path &file) {
    sanm::Decoder movie;
    return movie.open(file) ? "" : "not a movie, or cut short";
}

// The CDs hold thousands of these, so only that each is as long as it says.
std::string readsAsWav(const stdfs::path &file) {
    uint8_t head[12] = {};
    std::ifstream in(file, std::ios::binary);
    if (!in.read(reinterpret_cast<char *>(head), sizeof(head)) || std::string(head, head + 4) != "RIFF" ||
        std::string(head + 8, head + 12) != "WAVE")
        return "not a sound";
    const uint32_t size =
        uint32_t(head[4]) | uint32_t(head[5]) << 8 | uint32_t(head[6]) << 16 | uint32_t(head[7]) << 24;
    std::error_code ec;
    return stdfs::file_size(file, ec) < uint64_t(size) + 8 ? "cut short" : "";
}

const struct {
    const char *extension;
    std::string (*test)(const stdfs::path &);
} kTests[] = {
    {".abp", readsWith<Font, parseAbp>},
    {".bmp", readsWith<image::Bitmap, parseBmp>},
    {".cbm", readsWith<std::vector<CbmFrame>, parseCbm>},
    {".dat", readsWith<std::vector<ResourcePicture>, parseDat>},
    {".fnt", readsWith<Font, parseFnt>},
    {".imc", readsWith<Music, parseWholeMusic>},
    {".opt", readsWith<Model, parseModel>},
    {".skm", readsWith<Skirmish, parseSkirmish>},
    {".snm", readsAsMovie},
    {".sub", readsWith<std::vector<Subtitle>, parseSubtitles>},
    {".tie", readsWith<Mission, parseMission>},
    {".wav", readsAsWav},
};

// The files `list` names, as paths in the install.
std::vector<std::string> listed(const stdfs::path &list, const std::string &folder) {
    Bytes data;
    TextFile text;
    std::vector<std::string> names;
    if (!readFile(list, data) || parseText(data, text))
        return names;
    for (const TextFile::Line &line : text.lines) {
        std::string name = line.text;
        // Some missions have a mark before them.
        if (name.starts_with("* ") || name.starts_with("& "))
            name.erase(0, 2);
        const std::string lower = fs::toLower(name);
        if (!line.name.empty() || (!lower.ends_with(".opt") && !lower.ends_with(".dat") && !lower.ends_with(".tie")))
            continue;
        std::replace(name.begin(), name.end(), '\\', '/');
        names.push_back(folder + name);
    }
    return names;
}

} // namespace

std::vector<FileCheck> contentChecks(const stdfs::path &dir) {
    std::vector<FileCheck> checks;
    for (const auto &list : kLists) {
        checks.push_back({list.name, {}});
        const auto path = fs::findFile(dir, list.name);
        if (!path)
            continue;
        for (std::string &name : listed(*path, list.folder)) {
            // The rest are tested below; these say what isn't there.
            if (std::find(std::begin(kNeverShipped), std::end(kNeverShipped), fs::toLower(name)) ==
                std::end(kNeverShipped))
                checks.push_back({std::move(name), {}});
        }
    }
    const std::vector<GameFile> files = findGameFiles(dir);
    for (const auto &[extension, test] : kTests)
        for (const GameFile &file : filesEnding(files, extension)) {
            const std::string name = file.path.lexically_relative(dir).generic_string();
            if (!name.starts_with("..")) // a CD's copy beside the install isn't part of it
                checks.push_back({name, test});
        }
    return checks;
}

} // namespace reluva::xwing
