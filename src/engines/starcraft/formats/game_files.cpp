// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/formats/game_files.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/starcraft/formats/scenario.h"
#include "engines/starcraft/formats/tileset.h"

#include <algorithm>
#include <set>

namespace reluva::starcraft {

bool isPlayersOwn(std::string_view name) {
    const std::string key = normalizeArchiveName(name);
    return key == "font/font.ccd" || key == "font/font.clh" || key == "font/font.gid";
}

std::vector<std::string> namesIn(std::span<const uint8_t> data) {
    std::vector<std::string> out;
    std::string text;
    const auto end = [&] {
        const size_t dot = text.rfind('.');
        if (dot != std::string::npos && dot > 0 && text.size() - dot >= 3 && text.size() - dot <= 5)
            out.push_back(text);
        text.clear();
    };
    for (const uint8_t c : data) {
        // The longest name in the archives' own lists is well under this.
        if (c >= ' ' && c < 0x7f && c != '"' && text.size() < 260)
            text.push_back(char(c));
        else
            end();
    }
    end();
    return out;
}

Error GameFiles::open(const std::filesystem::path &folder, const std::filesystem::path &disc) {
    _archives.clear();
    std::vector<std::filesystem::path> paths;
    // The first is there only if the game was patched, the second with Brood War.
    for (const char *name : {"patch_rt.mpq", "BrooDat.mpq", "StarDat.mpq"})
        if (const auto path = fs::findFile(folder, name))
            paths.push_back(*path);
    if (!fs::findFile(folder, "StarDat.mpq"))
        return Error::fail("StarDat.mpq isn't in " + folder.string());
    if (!disc.empty())
        paths.push_back(disc);
    for (const std::filesystem::path &path : paths)
        if (Error err = _archives.emplace_back().open(path)) {
            _archives.clear();
            return err;
        }
    addNames(folder);
    return Error::success();
}

Error GameFiles::read(const std::string &name, std::vector<uint8_t> &out) const {
    for (const MpqArchive &archive : _archives)
        if (archive.has(name))
            return archive.read(name, out);
    return Error::fail(name + " isn't in the game's archives");
}

void GameFiles::addNames(const std::filesystem::path &folder) {
    std::vector<std::string> names;
    // What the tables of files name, from the folder the game looks for each in.
    const auto addTable = [&](const MpqArchive &archive, const std::string &table, const auto &add) {
        names.push_back(table);
        std::vector<uint8_t> data;
        std::vector<std::string> texts;
        if (!archive.has(table) || archive.read(table, data) || readStrings(data, texts))
            return;
        for (const std::string &text : texts)
            if (!text.empty())
                add(text);
    };
    for (const MpqArchive &archive : _archives) {
        addTable(archive, "arr/images.tbl", [&](const std::string &s) { names.push_back("unit/" + s); });
        addTable(archive, "arr/sfxdata.tbl", [&](const std::string &s) { names.push_back("sound/" + s); });
        addTable(archive, "arr/portdata.tbl", [&](const std::string &s) {
            for (const char *number : {"0", "1", "2", "3"})
                names.push_back("portrait/" + s + number + ".smk");
        });
        addTable(archive, "arr/mapdata.tbl",
                 [&](const std::string &s) { names.push_back(s + "/staredit/scenario.chk"); });
    }
    for (unsigned number = 0; !Tileset::nameOf(number).empty(); ++number) {
        const std::string tileset = "tileset/" + Tileset::nameOf(number);
        for (const char *extension : {"cv5", "vx4", "vf4", "vr4", "wpe"})
            for (const char *kind : {".", "-nc."})
                names.push_back(tileset + kind + extension);
        for (const char *name : {"dark", "shift", "trans50", "ofire", "gfire", "bfire", "bexpl", "red", "green"})
            names.push_back(tileset + "/" + name + ".pcx");
    }
    // Named nowhere whole: found by trying names like others.
    names.insert(names.end(), {"Templates/templates.lst", "scripts/iscriptx.bin", "unit/thingy/LowM/disrupt.grp"});

    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(folder, ec)) {
        const std::string extension = fs::toLower(entry.path().extension().string());
        std::vector<uint8_t> data;
        if ((extension == ".exe" || extension == ".dll" || extension == ".snp") && readFile(entry.path(), data))
            std::ranges::copy(namesIn(data), std::back_inserter(names));
    }
    // The files so found name others: dialogs their pictures, programs all they use.
    std::set<std::string> looked;
    for (bool more = true; more;) {
        for (MpqArchive &archive : _archives)
            archive.addNames(names);
        names.clear();
        more = false;
        for (const MpqArchive &archive : _archives)
            for (const std::string &name : archive.list()) {
                const std::string extension = fs::toLower(std::filesystem::path(name).extension().string());
                const bool may = extension == ".bin" || extension == ".tbl" || extension == ".exe" ||
                                 extension == ".dll" || extension == ".snp" || extension == ".txt" ||
                                 extension == ".lst";
                std::vector<uint8_t> data;
                if (!may || !looked.insert(archive.describe() + "/" + normalizeArchiveName(name)).second ||
                    archive.read(name, data))
                    continue;
                for (const std::string &found : namesIn(data)) {
                    names.push_back(found);
                    if (extension == ".lst")
                        names.push_back("Templates/" + found);
                }
                more = true;
            }
    }
}

std::string archiveFault(const std::filesystem::path &file) {
    MpqArchive alone;
    if (Error err = alone.open(file))
        return err.message;
    GameFiles game;
    MpqArchive archive = alone;
    if (!game.open(file.parent_path()))
        for (const MpqArchive &each : game.archives())
            if (each.describe() == alone.describe())
                archive = each;
    std::vector<uint8_t> data;
    // In each language: the patch's own list of files is there only in Portuguese.
    for (const std::string &name : archive.list())
        for (const uint16_t language : archive.languages(name)) {
            archive.setLanguage(language);
            if (Error err = archive.read(name, data))
                return err.message;
        }
    return {};
}

std::string mapFault(const std::filesystem::path &file) {
    MpqArchive archive;
    if (Error err = archive.open(file))
        return err.message;
    std::vector<uint8_t> data;
    for (const std::string &name : archive.list())
        if (Error err = archive.read(name, data))
            return err.message;
    if (Error err = archive.read("staredit/scenario.chk", data))
        return err.message;
    Scenario map;
    return map.open(data).message;
}

} // namespace reluva::starcraft
