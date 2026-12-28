// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/game/game_data.h"

#include "common/fs.h"
#include "engines/scoobydoo/detection.h"

#include <cstdlib>

namespace reluva::scoobydoo {

namespace {

// A file of the folder opened as `File` and added to `out`, if it's there, as `found` says.
template<class File>
Error openFile(const std::filesystem::path &folder, const std::string &name, std::vector<GameFile<File>> &out,
               bool &found) {
    const auto path = fs::findFile(folder, name);
    found = bool(path);
    if (!path)
        return {};
    GameFile<File> opened{name, {}};
    if (Error e = opened.file.open(*path))
        return Error::fail(name + ": " + e.message);
    out.push_back(std::move(opened));
    return {};
}

} // namespace

Error GameData::open(const std::filesystem::path &folder) {
    const std::string cd = kCdFolder;
    const auto scripts = fs::findFile(folder, "Mummy.mms");
    if (!scripts)
        return Error::fail(folder.string() + " has no Mummy.mms");
    if (Error e = _scripts.open(*scripts))
        return e;
    for (const std::string &name : {std::string("HD.MMP"), cd + "Mummy.MMP"}) {
        bool found = false;
        if (Error e = openFile(folder, name, _pictures, found))
            return e;
        if (!found)
            return Error::fail(folder.string() + " has no " + name);
    }

    for (const std::string &name : {std::string("HD.MMA"), cd + "Mummy.MMA"}) {
        bool found = false;
        if (Error e = openFile(folder, name, _sounds, found))
            return e;
        if (!found && !_soundsError)
            _soundsError = Error::fail(folder.string() + " has no " + name);
    }
    if (_sounds.size() < 2)
        _sounds.clear();
    const auto exe = fs::findFile(folder, "Scooby.exe");
    if (!exe) {
        if (!_soundsError)
            _soundsError = Error::fail(folder.string() + " has no Scooby.exe, whose tables decode the sounds");
    } else if (Error e = readSoundTables(*exe, _soundTables)) {
        if (!_soundsError)
            _soundsError = e;
    } else {
        _soundTablesRead = true;
    }

    for (const std::string &name :
         {std::string("Mummy_HD.MMF"), cd + "Mummy.MMF", cd + "Mummy_01.MMF", cd + "Mummy_02.MMF"}) {
        bool found = false;
        if (Error e = openFile(folder, name, _films, found))
            return e;
    }
    return {};
}

int GameData::entry(const std::string &nameOrNumber) const {
    const int byName = _scripts.find(nameOrNumber);
    if (byName >= 0)
        return byName;
    char *end = nullptr;
    const unsigned long n = std::strtoul(nameOrNumber.c_str(), &end, 10);
    if (nameOrNumber.empty() || *end || n >= _scripts.entries().size())
        return -1;
    return int(n);
}

const image::Image *GameData::picture(const ResourceRef &ref, Error *why) {
    const auto key = std::make_pair(ref.file, ref.index);
    if (auto it = _pictureCache.find(key); it != _pictureCache.end())
        return &it->second;
    for (const GameFile<PictureFile> &f : _pictures) {
        if (f.file.fileNumber() != ref.file)
            continue;
        image::Image img;
        if (Error e = f.file.read(ref.index, img)) {
            if (why)
                *why = e;
            return nullptr;
        }
        return &(_pictureCache[key] = std::move(img));
    }
    if (why)
        *why = Error::fail("No pictures file " + std::to_string(ref.file));
    return nullptr;
}

Error GameData::drawScene(const ResourceRef &background, const std::vector<ScenePiece> &pieces, image::Image &out) {
    Error why;
    const image::Image *back = picture(background, &why);
    if (!back)
        return why;
    return drawOver(*back, pieces, out);
}

Error GameData::drawOver(const image::Image &back, const std::vector<ScenePiece> &pieces, image::Image &out) {
    Error why;
    Surface screen;
    screen.create(back.w, back.h, PixelFormat::kRGBA32);
    image::blit(screen, back, 0, 0);
    for (const ScenePiece &p : pieces) {
        const image::Image *img = picture(p.picture, &why);
        if (!img)
            return why;
        image::blit(screen, *img, p.x, p.y);
    }
    out.w = screen.w;
    out.h = screen.h;
    out.rgba = std::move(screen.pixels);
    return {};
}

const SoundFile *GameData::soundFile(uint16_t number) const {
    if (_sounds.empty())
        return nullptr;
    return number == _sounds[0].file.fileNumber() ? &_sounds[0].file : &_sounds[1].file;
}

ScenePlayer::LineSound GameData::lineSound(const ResourceRef &line) const {
    const SoundFile *file = soundFile(line.file);
    if (!file || line.index >= file->sounds().size())
        return {};
    SoundEntry entry;
    if (file->readEntry(line.index, entry))
        return {};
    return {file->sounds()[line.index].milliseconds(), std::move(entry.lips)};
}

Error GameData::decodeSound(const ResourceRef &sound, audio::Sound &out) const {
    if (_soundsError)
        return _soundsError;
    return soundFile(sound.file)->decode(sound.index, _soundTables, out);
}

Error GameData::readFilm(const ResourceRef &film, const FilmInfo *&info, std::vector<uint8_t> &bytes) const {
    for (const GameFile<FilmFile> &f : _films)
        if (f.file.fileNumber() == film.file && film.index < f.file.films().size()) {
            info = &f.file.films()[film.index];
            return f.file.resources().read(film.index, bytes);
        }
    return Error::fail("No film " + std::to_string(film.index) + " in file " + std::to_string(film.file));
}

uint32_t GameData::filmLength(const ResourceRef &film) {
    const auto key = std::make_pair(film.file, film.index);
    if (auto it = _filmLengths.find(key); it != _filmLengths.end())
        return it->second;
    const FilmInfo *info = nullptr;
    std::vector<uint8_t> bytes;
    uint32_t ms = 0;
    if (!readFilm(film, info, bytes) && readFilmLength(bytes, ms))
        ms = 0;
    return _filmLengths[key] = ms;
}

Error GameData::decodeFilmSound(const ResourceRef &film, audio::Sound &out, const FilmTrackGains &gains) const {
    if (!_soundTablesRead)
        return _soundsError;
    const FilmInfo *info = nullptr;
    std::vector<uint8_t> bytes;
    if (Error e = readFilm(film, info, bytes))
        return e;
    return scoobydoo::decodeFilmSound(*info, bytes, _soundTables.bytes, out, gains);
}

} // namespace reluva::scoobydoo
