// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/game/game_files.h"

#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/hasbroclassic/detection.h"

#include <algorithm>
#include <initializer_list>
#include <system_error>

namespace reluva::hasbroclassic {

namespace {

namespace stdfs = std::filesystem;

// The files of `folder` with one of these endings, as "<folder>/<name>".
std::vector<std::string> list(const stdfs::path &dir, const std::string &folder,
                              std::initializer_list<const char *> suffixes) {
    std::vector<std::string> names;
    const auto found = fs::findDirectory(dir, folder);
    std::error_code ec;
    if (found)
        for (const auto &entry : stdfs::directory_iterator(*found, ec)) {
            const std::string name = entry.path().filename().string();
            if (std::any_of(suffixes.begin(), suffixes.end(),
                            [&](const char *s) { return text::hasSuffixIgnoreCase(name, s); }))
                names.push_back(name);
        }
    std::stable_sort(names.begin(), names.end(), fs::windowsNameLess);
    for (std::string &name : names)
        name = folder + "/" + name;
    return names;
}

void append(std::vector<std::string> &to, const std::vector<std::string> &from) {
    to.insert(to.end(), from.begin(), from.end());
}

} // namespace

Error GameFiles::read(const std::string &path, std::vector<uint8_t> &out) const {
    const auto found = fs::findFile(_dir, path);
    if (!found)
        return Error::fail(path + " isn't there");
    if (!readFile(*found, out))
        return Error::fail(path + " can't be read");
    return Error::success();
}

Error GameFiles::readText(const std::string &path, std::string &out) const {
    std::vector<uint8_t> bytes;
    if (Error e = read(path, bytes))
        return e;
    out.assign(bytes.begin(), bytes.end());
    return Error::success();
}

Error GameFiles::openFont(const std::string &name) {
    std::string text;
    FontMap map;
    if (Error e = readText("Fonts/" + name + ".fnt", text))
        return e;
    if (Error e = readFontMap(text, map))
        return Error::fail(name + ": " + e.message);
    std::vector<uint8_t> letters;
    PictureFile file;
    if (Error e = read("Fonts/" + map.pictures, letters))
        return e;
    if (Error e = file.open(std::move(letters)))
        return Error::fail(map.pictures + ": " + e.message);
    Font font;
    if (Error e = font.open(map, file, _palette))
        return Error::fail(name + ": " + e.message);
    _fonts.push_back(std::move(font));
    return Error::success();
}

void GameFiles::listSounds(bool withCd) {
    std::vector<std::string> files = list(_dir, "Wav", {".wav"});
    if (withCd)
        append(files, list(_dir, kCdFolder + std::string("Wav"), {".wav"}));
    const auto nameOf = [](const std::string &path) { return path.substr(path.rfind('/') + 1); };
    std::vector<bool> named(files.size());
    for (size_t i = 0; i < _soundBank.sounds().size(); ++i) {
        const SoundEntry &entry = _soundBank.sounds()[i];
        GameSound sound{entry.name, int(i), {}};
        for (size_t f = 0; f < files.size(); ++f)
            if (text::equalsIgnoreCase(nameOf(files[f]), entry.name)) {
                named[f] = true;
                if (entry.separate)
                    sound.file = _dir / files[f];
            }
        _sounds.push_back(std::move(sound));
    }
    for (size_t f = 0; f < files.size(); ++f)
        if (!named[f])
            _sounds.push_back({nameOf(files[f]), -1, _dir / files[f]});
}

Error GameFiles::open(const stdfs::path &dir, bool withCd) {
    *this = {};
    _dir = dir;
    std::vector<uint8_t> bytes;
    if (Error e = read("Data/Classic.col", bytes))
        return e;
    if (Error e = readPalette(bytes, _palette))
        return e;
    std::string text;
    if (Error e = readText("Menu/ClassicCard.mnu", text))
        return e;
    const auto include = [this](const std::string &name, std::string &out) { return !readText("Menu/" + name, out); };
    if (Error e = readMenuScript(text, include, _menus))
        return e;
    for (const std::string &name : _menus.fonts)
        if (Error e = openFont(name))
            return e;
    if (Error e = read("Sounds/classic.ds", bytes))
        return e;
    if (Error e = _soundBank.open(std::move(bytes)))
        return e;
    listSounds(withCd);
    _pictureFiles = list(_dir, "Menu", {".obj"});
    append(_pictureFiles, list(_dir, "Anim", {".obj"}));
    append(_pictureFiles, list(_dir, "Fonts", {".spr"}));
    _textFiles = list(_dir, "Data", {".eng", ".dat"});
    append(_textFiles, list(_dir, "Menu", {".mnu", ".inc"}));
    append(_textFiles, list(_dir, "Fonts", {".fnt"}));
    if (withCd)
        _movies = list(_dir, kCdFolder + std::string("Ace Smacks"), {".smk"});
    return Error::success();
}

const PictureFile *GameFiles::pictures(const std::string &path, Error *error) {
    auto &file = _opened[fs::toLower(path)];
    if (file)
        return file.get();
    std::vector<uint8_t> bytes;
    auto opened = std::make_unique<PictureFile>();
    Error e = read(path, bytes);
    if (!e)
        e = opened->open(std::move(bytes));
    if (e) {
        if (error)
            *error = e;
        return nullptr;
    }
    file = std::move(opened);
    return file.get();
}

Error GameFiles::decodeSound(const GameSound &sound, audio::Sound &out) const {
    if (sound.entry >= 0 && !_soundBank.sounds()[size_t(sound.entry)].separate)
        return _soundBank.decode(size_t(sound.entry), out);
    std::vector<uint8_t> bytes;
    if (sound.file.empty())
        return Error::fail(sound.name + " isn't there");
    if (!readFile(sound.file, bytes))
        return Error::fail(sound.name + " can't be read");
    return audio::decodeWav(bytes, out);
}

} // namespace reluva::hasbroclassic
