// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game_files.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/stlegacy/formats/config.h"

#include <algorithm>
#include <system_error>
#include <utility>

namespace reluva::stlegacy {

namespace {

// The item cache's own folders (0x751a48), and the voice folders before
// them in its table (0x751a20), which are searched only under the voice-over
// folder.
const char *const kOwnFolders[] = {".",
                                   "addon",
                                   "odf/ships",
                                   "odf/commands",
                                   "odf/explosions",
                                   "odf/other",
                                   "odf/chunkgen",
                                   "odf/stations",
                                   "odf/special_weapons",
                                   "odf/weapons/phasers",
                                   "odf/weapons/photons",
                                   "odf/weapons/pulse",
                                   "odf/default fleets",
                                   "misc",
                                   "sol",
                                   "animations",
                                   "sounds/effects",
                                   "sounds/music",
                                   "objectives",
                                   "timelines"};
const char *const kVoiceFolders[] = {"cineractive",
                                     "ingame",
                                     "captains",
                                     "captains/Borg",
                                     "captains/Federation",
                                     "captains/Federation/ENT",
                                     "captains/Federation/TOS",
                                     "captains/Federation/TNG",
                                     "captains/Klingon",
                                     "captains/Romulan"};

std::string baseName(std::string_view path) {
    const size_t slash = path.rfind('/');
    return std::string(slash == std::string_view::npos ? path : path.substr(slash + 1));
}

// A folder's files, then its folders', as the program's scan has them.
void scan(const std::filesystem::path &dir, const std::string &prefix, std::vector<std::string> &out, int depth) {
    std::vector<std::pair<std::string, bool>> names; // name, is a folder
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec)) {
        const std::string name = entry.path().filename().string();
        std::error_code typeError;
        if (entry.is_directory(typeError)) {
            if (name[0] != '.' && depth < 32)
                names.emplace_back(name, true);
        } else if (entry.is_regular_file(typeError)) {
            names.emplace_back(name, false);
        }
    }
    std::stable_sort(names.begin(), names.end(),
                     [](const auto &a, const auto &b) { return fs::windowsNameLess(a.first, b.first); });
    for (const auto &[name, folder] : names)
        if (!folder)
            out.push_back(prefix + name);
    for (const auto &[name, folder] : names)
        if (folder)
            scan(dir / name, prefix + name + "/", out, depth + 1);
}

std::string folderOf(std::string_view path) {
    const size_t slash = path.rfind('/');
    return slash == std::string_view::npos ? "." : std::string(path.substr(0, slash));
}

} // namespace

const std::vector<std::string> &itemFolders() {
    static const std::vector<std::string> kFolders = [] {
        std::vector<std::string> out(std::begin(kOwnFolders), std::end(kOwnFolders));
        for (const char *voice : kVoiceFolders)
            out.push_back(std::string("sounds/voiceover/") + voice);
        for (const char *own : kOwnFolders)
            out.push_back(std::string(own) == "." ? "sounds/voiceover" : std::string("sounds/voiceover/") + own);
        return out;
    }();
    return kFolders;
}

Error GameFiles::open(const std::filesystem::path &install) {
    std::error_code ec;
    if (!std::filesystem::is_directory(install, ec))
        return Error::fail(install.string() + ": not a folder");
    _install = install;
    _files.clear();
    _byPath.clear();
    _byName.clear();
    _items.clear();
    _pak.reset();
    _usesPak = true;
    scan(install, "", _files, 0);
    for (size_t i = 0; i < _files.size(); ++i) {
        _byPath.emplace(fs::toLower(_files[i]), i);
        _byName.emplace(fs::toLower(baseName(_files[i])), i);
    }
    // A name in two of the cache's folders is the first's: each file is
    // put at its bucket's end (0x628400), and the lookup takes the first.
    std::unordered_map<std::string, int> folderRank;
    const std::vector<std::string> &folders = itemFolders();
    for (size_t f = 0; f < folders.size(); ++f)
        folderRank.emplace(fs::toLower(folders[f]), int(f));
    std::vector<std::pair<int, size_t>> items; // folder's place, file
    for (size_t i = 0; i < _files.size(); ++i) {
        const auto rank = folderRank.find(fs::toLower(folderOf(_files[i])));
        if (rank != folderRank.end())
            items.emplace_back(rank->second, i);
    }
    std::stable_sort(items.begin(), items.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &[rank, i] : items)
        _items[fs::toLower(baseName(_files[i]))].push_back(i);

    if (const std::optional<std::string> pakPath = findByName("db.pak")) {
        std::vector<uint8_t> data;
        if (Error err = read(*pakPath, data))
            return err;
        Pak pak;
        if (Error err = pak.read(std::move(data)))
            return Error::fail(*pakPath + ": " + err.message);
        _pak = std::move(pak);
    }
    for (const char *name : {"config.cfg", "myconfig.cfg"}) {
        const std::optional<std::string> path = findByName(name);
        std::vector<uint8_t> data;
        if (!path || read(*path, data))
            continue;
        const ConfigFile config =
            parseConfig(std::string_view(reinterpret_cast<const char *>(data.data()), data.size()));
        if (const ConfigStatement *s = config.find("g_bUsePackFile"); s && s->number)
            _usesPak = odfInteger(s->value) != 0;
    }
    return Error::success();
}

std::optional<std::string> GameFiles::find(std::string_view relative) const {
    std::string key = fs::toLower(relative);
    std::replace(key.begin(), key.end(), '\\', '/');
    const auto it = _byPath.find(key);
    return it == _byPath.end() ? std::nullopt : std::optional<std::string>(_files[it->second]);
}

std::optional<std::string> GameFiles::findByName(std::string_view name) const {
    const auto it = _byName.find(fs::toLower(name));
    return it == _byName.end() ? std::nullopt : std::optional<std::string>(_files[it->second]);
}

std::optional<std::string> GameFiles::findItem(std::string_view name) const {
    const auto it = _items.find(fs::toLower(name));
    return it == _items.end() ? std::nullopt : std::optional<std::string>(_files[it->second.front()]);
}

std::vector<std::string> GameFiles::findItems(std::string_view name) const {
    std::vector<std::string> out;
    const auto it = _items.find(fs::toLower(name));
    if (it != _items.end())
        for (const size_t i : it->second)
            out.push_back(_files[i]);
    return out;
}

std::optional<std::string> GameFiles::findTexture(std::string_view name) const {
    for (const char *extension : {".dds", ".mip", ".tga", ".bmp", ".jpg", ".png", ".dib"})
        if (std::optional<std::string> path = findByName(std::string(name) + extension))
            return path;
    return std::nullopt;
}

std::optional<std::string> GameFiles::findModel(std::string_view name) const {
    return findByName(name.find('.') == std::string_view::npos ? std::string(name) + ".M3D" : std::string(name));
}

Error GameFiles::read(std::string_view relative, std::vector<uint8_t> &out) const {
    const std::optional<std::string> path = find(relative);
    if (!path)
        return Error::fail(std::string(relative) + ": not in the install");
    if (!readFile(_install / *path, out))
        return Error::fail(*path + ": can't be read");
    return Error::success();
}

void GameFiles::addPakEntry(uint32_t index, std::vector<uint32_t> &chain, OdfObject &out) const {
    const PakEntry &entry = _pak->entries()[index];
    out.files.push_back(entry.name);
    for (const PakRecord &rec : entry.records)
        out.table.add(_pak->key(rec), _pak->value(rec));
    chain.push_back(index);
    for (const uint32_t inc : entry.includes) {
        if (std::find(chain.begin(), chain.end(), inc) != chain.end())
            out.cycles.push_back(_pak->entries()[inc].name);
        else
            addPakEntry(inc, chain, out);
    }
    chain.pop_back();
}

Error GameFiles::addLoose(const std::string &path, std::vector<std::string> &chain, OdfObject &out) const {
    std::vector<uint8_t> data;
    if (Error err = read(path, data))
        return err;
    OdfFile file;
    if (Error err = parseOdf(std::string_view(reinterpret_cast<const char *>(data.data()), data.size()), file))
        return Error::fail(path + ": " + err.message);
    out.files.push_back(path);
    for (const OdfRecord &rec : file.records)
        out.table.add(rec.key, rec.value);
    chain.push_back(path);
    for (const std::string &inc : file.includes) {
        const std::optional<std::string> found = findItem(inc);
        if (!found) {
            out.missing.push_back(inc);
        } else if (std::find(chain.begin(), chain.end(), *found) != chain.end()) {
            out.cycles.push_back(inc);
        } else if (Error err = addLoose(*found, chain, out)) {
            chain.pop_back();
            return err;
        }
    }
    chain.pop_back();
    return Error::success();
}

Error GameFiles::readOdf(std::string_view asked, OdfObject &out) const {
    out = OdfObject();
    // A name without a '.' is given ".odf" (0x6286c0).
    std::string name(asked);
    if (name.find('.') == std::string::npos)
        name += ".odf";
    if (usesPak() && text::hasSuffixIgnoreCase(name, "odf")) {
        const int index = _pak->find(name);
        if (index >= 0) {
            out.fromPak = true;
            std::vector<uint32_t> chain;
            addPakEntry(uint32_t(index), chain, out);
            return Error::success();
        }
    }
    const std::optional<std::string> path = findItem(name);
    if (!path)
        return Error::fail(name + ": no such object definition");
    std::vector<std::string> chain;
    return addLoose(*path, chain, out);
}

} // namespace reluva::stlegacy
