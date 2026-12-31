// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legochess/formats/game_data.h"

#include "common/fs.h"
#include "engines/legochess/formats/res_archive.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

namespace reluva::legochess {

std::string folderOf(const std::string &path) {
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? "" : path.substr(0, slash + 1);
}

std::string stemOf(const std::string &path) {
    return path.substr(0, path.size() - endingOf(path).size());
}

std::string endingOf(const std::string &path) {
    const size_t dot = path.rfind('.');
    const size_t slash = path.rfind('/');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
        return "";
    return fs::toLower(path.substr(dot));
}

Error GameData::open(const std::filesystem::path &dir) {
    _files.clear();
    _names.clear();
    _lists.clear();
    auto loose = std::make_unique<DirectoryArchive>();
    if (Error e = loose->open(dir))
        return e;
    for (const char *name : {"pirates.res", "western.res", "tutorial.res"}) {
        const std::optional<std::filesystem::path> path = fs::findFile(dir, name);
        if (!path)
            return Error::fail(std::string(name) + " isn't in " + dir.string());
        auto archive = std::make_unique<ResArchive>();
        if (Error e = archive->open(*path))
            return e;
        _files.add(std::move(archive), 0);
    }
    _files.add(std::move(loose), 0);
    _names = _files.list();
    return {};
}

Error GameData::readModel(const std::string &path, Model &out) const {
    std::vector<uint8_t> data;
    if (Error e = read(path + ".msh", data))
        return e;
    if (Error e = out.mesh.parse(data))
        return e;
    if (Error e = read(path + ".fmp", data))
        return e;
    return out.map.parse(data, out.mesh.faces.size());
}

std::string GameData::modelOf(const std::string &animation) const {
    const std::string own = stemOf(animation);
    if (has(own + ".msh"))
        return own;
    const std::string folder = folderOf(animation);
    const std::string name = fs::toLower(own.substr(folder.size()));
    constexpr std::string_view kBored = "bored";
    if (name.ends_with(kBored))
        return folder + name.substr(0, name.size() - kBored.size());
    if (name == "promote")
        return folder + "pawn";
    // The pirates' rook is what moves when castling; the western king.
    if (name == "castle" && fs::toLower(folder).starts_with("pirates/"))
        return folder + "rook";
    return folder + "king";
}

std::string GameData::soundPath(const SoundNames::Sound &sound) const {
    for (const std::string &folder : {std::string("sounds/") + sound.folder(), std::string("sounds/")})
        for (const char *ending : {"", ".wav"})
            if (has(folder + sound.name + ending))
                return folder + sound.name + ending;
    return "";
}

const TextureList *GameData::findTexture(const std::string &folder, uint32_t texture, size_t &page) const {
    const std::string key = normalizeArchiveName(folder);
    auto found = _lists.find(key);
    if (found == _lists.end()) {
        found = _lists.emplace(key, std::vector<TextureList>{}).first;
        for (const std::string &name : _names) {
            if (endingOf(name) != ".loc" || normalizeArchiveName(folderOf(name)) != key)
                continue;
            std::vector<uint8_t> data;
            TextureList list;
            if (!read(name, data) && !list.parse(data))
                found->second.push_back(std::move(list));
        }
    }
    for (const TextureList &list : found->second)
        if (texture >= list.base && texture - list.base < list.pages.size()) {
            page = texture - list.base;
            return &list;
        }
    return nullptr;
}

Error GameData::readPage(const std::string &folder, const TextureList &list, size_t page, uint32_t flags,
                         image::Image &out) const {
    std::vector<uint8_t> data;
    if (Error e = read(folder + list.pictureName(uint32_t(page)), data))
        return e;
    if (Error e = image::decode(data, out))
        return e;
    const TextureList::Page &info = list.pages[page];
    if ((flags & FaceSurface::kColorKey) && info.key)
        for (size_t i = 0; i < out.rgba.size(); i += 4)
            if (std::equal(info.key->begin(), info.key->end(), out.rgba.begin() + std::ptrdiff_t(i)))
                out.rgba[i + 3] = 0;
    if ((flags & FaceSurface::kBlended) && info.alphaPicture) {
        image::Image alpha;
        if (Error e = read(folder + list.pictureName(info.alphaPicture), data))
            return e;
        if (Error e = image::decode(data, alpha))
            return e;
        if (alpha.w != out.w || alpha.h != out.h)
            return Error::fail(list.pictureName(info.alphaPicture) + " isn't the size of the page it's for");
        // Its first byte, the blue (0x44a0e6).
        for (size_t i = 0; i < out.rgba.size(); i += 4)
            out.rgba[i + 3] = alpha.rgba[i + 2];
    }
    return {};
}

} // namespace reluva::legochess
