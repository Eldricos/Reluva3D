// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"
#include "engines/scoobydoo/formats/films.h"
#include "engines/scoobydoo/formats/pictures.h"
#include "engines/scoobydoo/formats/scenes.h"
#include "engines/scoobydoo/formats/scripts.h"
#include "engines/scoobydoo/formats/sounds.h"
#include "engines/scoobydoo/game/scene_player.h"
#include "image/image.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::scoobydoo {

/** One of a game folder's resource files, opened, with the name it has there. */
template<class File>
struct GameFile {
    std::string name; // from the game folder, as "cd/Mummy.MMP"
    File file;
};

/**
 * A game folder's resource files opened together, as a scene needs them:
 * the scripts, the pictures, the sounds with Scooby.exe's tables to
 * decode them, and the films. The pictures read are kept.
 */
class GameData {
public:
    /**
     * Opens the scripts and both pictures files, which everything needs;
     * then the sounds, the tables and the films' files that are there, an
     * import may lack `Mummy_01.MMF`. What's missing of those is kept
     * for soundsError().
     */
    Error open(const std::filesystem::path &folder);

    const ScriptFile &scripts() const { return _scripts; }
    /** `HD.MMP`, then the CD's `Mummy.MMP`. */
    const std::vector<GameFile<PictureFile>> &pictureFiles() const { return _pictures; }
    /** `HD.MMA`, then the CD's `Mummy.MMA`, if both opened. */
    const std::vector<GameFile<SoundFile>> &soundFiles() const { return _sounds; }
    /** The films' files there are, in the game's order: `Mummy_HD.MMF`, then the CD's. */
    const std::vector<GameFile<FilmFile>> &filmFiles() const { return _films; }
    const SoundTables &soundTables() const { return _soundTables; }
    /** Why the sounds can't be decoded, or success: a file or Scooby.exe missing. */
    const Error &soundsError() const { return _soundsError; }

    /** An entry by name, or by its number written out. */
    int entry(const std::string &nameOrNumber) const;

    /** A picture, read the first time it's asked for; null if it can't be, with why in `why`. */
    const image::Image *picture(const ResourceRef &ref, Error *why = nullptr);
    /** The background with the pieces over it, in their order. */
    Error drawScene(const ResourceRef &background, const std::vector<ScenePiece> &pieces, image::Image &out);
    /** As drawScene(), over a picture already had. */
    Error drawOver(const image::Image &background, const std::vector<ScenePiece> &pieces, image::Image &out);

    /** How long a line lasts, and its lips; nothing if it can't be read. */
    ScenePlayer::LineSound lineSound(const ResourceRef &line) const;
    /** A sound decoded, by its number and its file's. */
    Error decodeSound(const ResourceRef &sound, audio::Sound &out) const;

    /** A film's table entry and bytes. */
    Error readFilm(const ResourceRef &film, const FilmInfo *&info, std::vector<uint8_t> &bytes) const;
    /** How long a film lasts, in milliseconds, read the first time it's asked for; 0 if it can't be. */
    uint32_t filmLength(const ResourceRef &film);
    /** A film's sound, its tracks mixed, each at its share of `gains`. */
    Error decodeFilmSound(const ResourceRef &film, audio::Sound &out,
                          const FilmTrackGains &gains = {1.0, 1.0, 1.0, 1.0}) const;

private:
    const SoundFile *soundFile(uint16_t number) const;

    ScriptFile _scripts;
    std::vector<GameFile<PictureFile>> _pictures;
    std::vector<GameFile<SoundFile>> _sounds;
    std::vector<GameFile<FilmFile>> _films;
    SoundTables _soundTables;
    bool _soundTablesRead = false; // the films' sound needs them, not the sounds' files
    Error _soundsError;
    std::map<std::pair<uint16_t, uint16_t>, image::Image> _pictureCache; // by file, then picture
    std::map<std::pair<uint16_t, uint16_t>, uint32_t> _filmLengths;
};

} // namespace reluva::scoobydoo
