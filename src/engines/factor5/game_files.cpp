// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/game_files.h"

#include "common/fs.h"
#include "engines/factor5/detection.h"
#include "engines/factor5/formats/bundle.h"
#include "engines/factor5/formats/data_archive.h"

#include <utility>

namespace reluva::factor5 {

namespace {

struct NameRule {
    const char *text;
    FileKind kind;
};

// Tried in turn: the end of a name in either archive, then a folder in it.
constexpr NameRule kEndings[] = {
    {"_txt", FileKind::kText},           {"_hmt", FileKind::kMaterials},       {"_hob", FileKind::kModels},
    {"_sng", FileKind::kSong},           {"_dem", FileKind::kRecording},       {"_text", FileKind::kLandscapeTextures},
    {"_tex", FileKind::kTextureList},    {"_pal", FileKind::kPalette},         {"/hmp", FileKind::kLandscape},
    {"/dat", FileKind::kLevelObjects},   {"/gvm", FileKind::kMissionScript},   {"/sdir_snd", FileKind::kSampleList},
    {"/samp_snd", FileKind::kSamples},   {"_snd", FileKind::kSoundLibrary},    {"/speech", FileKind::kSpeech},
    {"/dbg_font", FileKind::kPicture},   {"/medal_info", FileKind::kSettings}, {"/weapon_info", FileKind::kSettings},
    {"/start_cfg", FileKind::kSettings}, {"/gamesave", FileKind::kSettings},   {"/cutsave", FileKind::kSettings},
    {"_start", FileKind::kMotion},       {"_stop", FileKind::kMotion},         {"_walk", FileKind::kMotion},
    {"_die", FileKind::kMotion},         {".tga", FileKind::kImage},           {".gif", FileKind::kImage},
    {".bm", FileKind::kBitmap},          {".sad", FileKind::kFrontEndSound},   {".slb", FileKind::kLayout},
    {".s", FileKind::kFrontEndScript},   {".snm", FileKind::kMovie},
};
constexpr NameRule kFolders[] = {
    {"/backdrop/", FileKind::kPicture},
    {"/fonts/", FileKind::kPicture},
    {"/cuts/", FileKind::kCutScene},
};
// Named as a picture, and holding noise: 11 MB of it.
constexpr const char *kNoise = "/zscrnwipepageflip.tga";

} // namespace

const char *kindName(FileKind kind) {
    switch (kind) {
    case FileKind::kText:
        return "text";
    case FileKind::kPicture:
        return "picture";
    case FileKind::kImage:
        return "image";
    case FileKind::kSprites:
        return "sprites";
    case FileKind::kBitmap:
        return "bitmap";
    case FileKind::kPalette:
        return "palette";
    case FileKind::kMaterials:
        return "materials";
    case FileKind::kModels:
        return "models";
    case FileKind::kLandscape:
        return "landscape";
    case FileKind::kTextureList:
        return "texture list";
    case FileKind::kLandscapeTextures:
        return "landscape textures";
    case FileKind::kSampleList:
        return "sample list";
    case FileKind::kSamples:
        return "samples";
    case FileKind::kSong:
        return "song";
    case FileKind::kFrontEndSound:
        return "front end sound";
    case FileKind::kSpeech:
        return "speech";
    case FileKind::kRecording:
        return "recorded flight";
    case FileKind::kSoundLibrary:
        return "sound library";
    case FileKind::kLevelObjects:
        return "level objects";
    case FileKind::kMissionScript:
        return "mission script";
    case FileKind::kCutScene:
        return "cut scene";
    case FileKind::kMotion:
        return "motion";
    case FileKind::kSettings:
        return "settings";
    case FileKind::kLayout:
        return "screen layout";
    case FileKind::kFrontEndScript:
        return "front end script";
    case FileKind::kMovie:
        return "movie";
    case FileKind::kUnknown:
        break;
    }
    return "unknown";
}

FileKind kindOf(std::string_view name) {
    const std::string path = normalizeArchiveName(name);
    if (path.ends_with(kNoise))
        return FileKind::kUnknown;
    for (const NameRule &rule : kEndings)
        if (path.ends_with(rule.text))
            return rule.kind;
    for (const NameRule &rule : kFolders)
        if (path.find(rule.text) != std::string::npos)
            return rule.kind;
    // The game's own data names its sprites in too many ways to list.
    return path.starts_with("data/") ? FileKind::kSprites : FileKind::kUnknown;
}

Error GameFiles::open(const std::filesystem::path &install, const std::map<std::string, std::string> &settings) {
    _archives.clear();
    _files.clear();
    const auto add = [this](std::unique_ptr<Archive> archive, const std::vector<ArchiveEntry> &entries) {
        for (const ArchiveEntry &entry : entries)
            _files.push_back({archive.get(), entry.name, kindOf(entry.name)});
        _archives.push_back(std::move(archive));
    };
    const auto list = fs::findFile(install, "DATA/OUT/DATA.HDR");
    const auto data = fs::findFile(install, "DATA/OUT/DATA.DAT");
    if (!list || !data)
        return Error::fail("No DATA/OUT/DATA.HDR and DATA.DAT in " + install.string());
    auto archive = std::make_unique<DataArchive>();
    if (Error err = archive->open(*list, *data))
        return err;
    const std::vector<ArchiveEntry> &entries = archive->entries();
    add(std::move(archive), entries);

    std::vector<std::filesystem::path> folders = {install};
    if (const auto cd = findCdData(install, settings); !cd.empty())
        folders.push_back(cd);
    for (const auto &folder : folders)
        for (const char *name : {"BUNDLE.000", "BUNDLE.001", "BUNDLE.002"}) {
            const auto path = fs::findFile(folder, name);
            if (!path)
                continue;
            auto bundle = std::make_unique<BundleArchive>();
            if (Error err = bundle->open(*path))
                return err;
            if (!bundle->holdsFiles())
                continue;
            const std::vector<ArchiveEntry> &listed = bundle->entries();
            add(std::move(bundle), listed);
        }
    return Error::success();
}

std::vector<GameFile> GameFiles::ofKind(FileKind kind) const {
    std::vector<GameFile> out;
    for (const GameFile &file : _files)
        if (file.kind == kind)
            out.push_back(file);
    return out;
}

const GameFile *GameFiles::find(std::string_view name) const {
    const std::string want = normalizeArchiveName(name);
    for (const GameFile &file : _files)
        if (normalizeArchiveName(file.name) == want)
            return &file;
    return nullptr;
}

Error GameFiles::read(std::string_view name, std::vector<uint8_t> &out) const {
    const GameFile *file = find(name);
    if (!file)
        return Error::fail("The game has no " + std::string(name));
    return file->archive->read(file->name, out);
}

} // namespace reluva::factor5
