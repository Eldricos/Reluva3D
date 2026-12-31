// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/hasbroclassic/formats/fonts.h"
#include "engines/hasbroclassic/formats/menus.h"
#include "engines/hasbroclassic/formats/pictures.h"
#include "engines/hasbroclassic/formats/sounds.h"

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::hasbroclassic {

/** A sound to be heard: one of classic.ds's, or a file. */
struct GameSound {
    std::string name;
    int entry = -1;             // in classic.ds, from 0; -1 if it isn't named there
    std::filesystem::path file; // for one that's a file of its own; empty if that isn't there
};

/** What an install or an import of the card games holds, read as it's asked for. */
class GameFiles {
public:
    /**
     * Reads what the rest needs: the palette, the menus, the fonts and the
     * sounds' entries.
     * @param withCd Whether the movies and music from the CD, if an import kept them, are listed.
     */
    Error open(const std::filesystem::path &dir, bool withCd = true);

    const Palette &palette() const { return _palette; }
    const MenuScript &menus() const { return _menus; }
    const SoundBank &soundBank() const { return _soundBank; }
    /** The menus' fonts, in their order: a part's number counts them from 1. */
    const std::vector<Font> &fonts() const { return _fonts; }

    /** Files by kind, each by its path in the game's folder ("Menu/login.obj"), in a set order. */
    ///@{
    const std::vector<std::string> &pictureFiles() const { return _pictureFiles; }
    const std::vector<std::string> &textFiles() const { return _textFiles; }
    const std::vector<std::string> &movies() const { return _movies; }
    ///@}
    /** Every sound: classic.ds's, then the files it doesn't name. */
    const std::vector<GameSound> &sounds() const { return _sounds; }

    /** One of pictureFiles(), read once and kept; null, with why in `error`, if it doesn't read. */
    const PictureFile *pictures(const std::string &path, Error *error = nullptr);
    Error decodeSound(const GameSound &sound, audio::Sound &out) const;
    /** A file by its path in the game's folder, whatever its case. */
    ///@{
    Error read(const std::string &path, std::vector<uint8_t> &out) const;
    Error readText(const std::string &path, std::string &out) const;
    ///@}

private:
    Error openFont(const std::string &name);
    void listSounds(bool withCd);

    std::filesystem::path _dir;
    Palette _palette{};
    MenuScript _menus;
    std::vector<Font> _fonts;
    SoundBank _soundBank;
    std::vector<std::string> _pictureFiles;
    std::vector<std::string> _textFiles;
    std::vector<std::string> _movies;
    std::vector<GameSound> _sounds;
    std::map<std::string, std::unique_ptr<PictureFile>> _opened;
};

} // namespace reluva::hasbroclassic
