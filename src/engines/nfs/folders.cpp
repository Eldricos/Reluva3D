// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/folders.h"

#include "common/content_search.h"
#include "common/fs.h"

#include <algorithm>

namespace reluva::nfs {

void startSettingsFrom(const std::filesystem::path &own, const std::filesystem::path &shared) {
    if (own.empty() || shared.empty())
        return;
    const std::filesystem::path settings = std::filesystem::path("game") / "FeData" / "config" / "config.dat";
    std::error_code ec;
    if (!std::filesystem::is_regular_file(shared / settings, ec))
        return;
    // Failing leaves the profile without settings, as a first run.
    std::filesystem::create_directories((own / settings).parent_path(), ec);
    std::filesystem::copy_file(shared / settings, own / settings, ec);
}

Error contentLayers(const ContentSession &session, const std::filesystem::path &install,
                    std::vector<ContentFolderLayer> &out, std::vector<std::string> *unmet) {
    auto search = contentSearchLayers(session);
    for (const ContentSearchLayer &layer : search)
        if (!layer.mod ||
            (layer.kind != ContentKind::kCommunityOverlay && layer.kind != ContentKind::kCompatibilityPatch))
            return Error::fail("Need for Speed can't play " + layer.id + ": only mods that add or replace files");
    auto notes = applyResourceChoices(session, search, [&](const ContentSearchLayer *layer, std::string_view name) {
        // As the program finds it: whatever the case, and never a layer's
        // own manifest, which a choice can't name.
        return fs::findFile(layer ? layer->folder : install, name).has_value();
    });
    std::vector<ContentFolderLayer> layers;
    for (ContentSearchLayer &layer : search)
        layers.push_back({layer.folder, std::move(layer.hidden)});
    out = std::move(layers);
    if (unmet)
        unmet->insert(unmet->end(), notes.begin(), notes.end());
    return Error::success();
}

namespace {

namespace stdfs = std::filesystem;

// The names of a folder's entries that are folders (or not), sorted.
std::vector<std::string> entries(const stdfs::path &dir, bool folders) {
    std::vector<std::string> names;
    std::error_code ec;
    for (const auto &e : stdfs::directory_iterator(dir, ec))
        if (e.is_directory(ec) == folders)
            names.push_back(e.path().filename().string());
    std::sort(names.begin(), names.end());
    return names;
}

} // namespace

bool hasCdFiles(const stdfs::path &dir) {
    return !filesWithExtension(dir, "GameData/Audio/pc", ".mus").empty();
}

GameFolders findFolders(const stdfs::path &install, const std::map<std::string, std::string> &settings,
                        const char *executable) {
    GameFolders out;
    out.install = install;

    auto setting = settings.find("cdpath");
    if (setting != settings.end() && !setting->second.empty()) {
        stdfs::path cd = setting->second;
        if (cd.is_relative())
            cd = install / cd;
        if (hasCdFiles(cd)) {
            out.cd = cd;
            out.cdSource = "cdpath setting";
        }
        // A cdpath without the CD's files isn't used, but neither is a
        // folder found otherwise: the user asked for that one.
        return out;
    }

    if (hasCdFiles(install)) {
        out.cd = install;
        out.cdSource = "install folder";
        return out;
    }

    // The parent as the install's own path names it: a relative install
    // gives a relative CD folder, beside it. Only "." and ".." go through
    // absolute(), which (unlike canonical forms) doesn't ask the file system,
    // so Windows can't hand back other spellings (long names for the temp
    // folder's short ones) and the CD stays under the install's prefix.
    std::error_code ec;
    auto tidy = [](stdfs::path p) {
        p = p.lexically_normal();
        return p.has_filename() ? p : p.parent_path();
    };
    stdfs::path self = tidy(install);
    if (self.empty() || self == "." || self.filename() == "..")
        self = tidy(stdfs::absolute(self.empty() ? stdfs::path(".") : self, ec));
    const stdfs::path parent = self.parent_path();
    for (const std::string &name : entries(parent.empty() ? stdfs::path(".") : parent, true)) {
        const stdfs::path dir = parent / name;
        if (stdfs::equivalent(dir, install, ec))
            continue;
        if (fs::findFile(dir, executable) && hasCdFiles(dir)) {
            out.cd = dir;
            out.cdSource = "folder beside the install";
            return out;
        }
    }
    return out;
}

std::vector<std::string> trackFolders(const stdfs::path &install) {
    std::vector<std::string> out;
    if (auto dir = fs::findDirectory(install, "GameData/Tracks"))
        for (const std::string &name : entries(*dir, true)) {
            const std::string lower = fs::toLower(name);
            if (lower.size() == 6 && lower.compare(0, 3, "trk") == 0 &&
                std::all_of(lower.begin() + 3, lower.end(), [](char c) { return c >= '0' && c <= '9'; }))
                out.push_back(name);
        }
    return out;
}

std::vector<std::string> carFolders(const stdfs::path &install) {
    std::vector<std::string> out;
    if (auto dir = fs::findDirectory(install, "GameData/CarModel"))
        for (const std::string &name : entries(*dir, true))
            if (fs::toLower(name) != "traffic" && fs::findFile(*dir / name, "car.viv"))
                out.push_back(name);
    return out;
}

std::vector<std::string> filesWithExtension(const stdfs::path &dir, const char *relative, const char *extension) {
    std::vector<std::string> out;
    if (dir.empty())
        return out;
    if (auto folder = fs::findDirectory(dir, relative))
        for (const std::string &name : entries(*folder, false))
            if (fs::toLower(stdfs::path(name).extension().string()) == extension)
                out.push_back(name);
    return out;
}

Error startContent(const GameTarget &target, std::vector<ContentFolderLayer> &layers, std::vector<std::string> *unmet) {
    layers.clear();
    if (!target.content)
        return Error::success();
    if (Error err = contentLayers(*target.content, target.path, layers, unmet))
        return err;
    startSettingsFrom(target.savePath, target.gameSavePath);
    return Error::success();
}

} // namespace reluva::nfs
