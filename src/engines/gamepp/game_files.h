// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/rpk.h"
#include "engines/gamepp/formats/script_listing.h"

#include "audio/sound.h"
#include "image/image.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::gamepp {

/** A game's archives, and what's found in them by more than a name. */
class GameFiles {
public:
    /** Opens an install's or an import's archives (detection.h). The one with the speech may be missing. */
    Error open(const std::filesystem::path &gameFolder);

    /** Forcecommand.rpk, with the 1.1 update's files if it's there: everything but the speech. */
    const RpkArchive &main() const { return _main; }
    /** Voice Lines.rpk; empty if it isn't there. */
    const RpkArchive &speech() const { return _speech; }

    /** The main archive's files with this extension (".rto"), in name order. */
    std::vector<std::string> withExtension(std::string_view extension) const;
    /**
     * A model or an animation a script calls by its own folder's file,
     * whose bytes are elsewhere, by the id in a small file beside it.
     * @param name As a script gives it: .rto or .rta.
     */
    Error shape(const std::string &name, std::vector<uint8_t> &out) const;
    /** A picture of the main archive's, a .bmp or a .tga. */
    Error picture(const std::string &name, image::Image &out) const;
    /** The cut scenes and the music there are, as file names; setup leaves the cut scenes on the CD. */
    ///@{
    const std::vector<std::string> &movies() const { return _movies; }
    const std::vector<std::string> &music() const { return _music; }
    ///@}
    /** Reads one of them. */
    ///@{
    Error readMovie(const std::string &name, std::vector<uint8_t> &data) const;
    Error readMusic(const std::string &name, std::vector<uint8_t> &data) const;
    ///@}
    /** A sound of one of the archives; nullptr, with a warning, if it can't be read. */
    std::shared_ptr<const audio::Sound> sound(const RpkArchive &archive, const std::string &name) const;
    /** What's said in the speech, by subtitleName, in Windows-1252; empty without the file. */
    std::map<std::string, std::string> subtitles() const;
    /** Which key does each action (formats/keyboard.h); empty without the file. */
    std::vector<int32_t> keyboard() const;
    /** The project's enumerations, which its scripts' lines give by number. */
    std::map<uint32_t, ScriptWords::Enumeration> enumerations() const;
    /** A number for the main archive's files, by their names and sizes: with others, the scripts run otherwise. */
    uint32_t number() const;

private:
    std::filesystem::path _folder;
    std::vector<std::string> _movies;
    std::vector<std::string> _music;
    RpkArchive _main;
    RpkArchive _speech;
};

/** Decodes a .bmp, packed ones too, or a .tga. */
Error decodePicture(const std::vector<uint8_t> &data, image::Image &out);

/** What the subtitles call a file of speech: its name in capitals, without its extension. */
std::string subtitleName(const std::string &file);
/** A file's name without its folders. */
std::string fileName(const std::string &path);
/** The folders it's in, without the last '/'. */
std::string folderOf(const std::string &path);

} // namespace reluva::gamepp
