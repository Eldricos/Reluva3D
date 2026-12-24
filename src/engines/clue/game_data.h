// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_folder_layer.h"
#include "engines/clue/formats/level.h"
#include "engines/clue/formats/resources.h"

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::clue {

/**
 * Which of the CD's languages to use. An install has only the one it was
 * installed with, in Data/Classic.
 */
enum class Language { kUS, kUK };

/**
 * What each release calls the game, its full title and its mansion: the
 * UK's is Cluedo (its own files say "exit Cluedo?"; Clue.exe names itself
 * "Clue / Cluedo"), sold as Cluedo: Murder at Blackwell Grange.
 */
///@{
inline const char *gameName(Language l) {
    return l == Language::kUK ? "Cluedo" : "Clue";
}
inline const char *gameTitle(Language l) {
    return l == Language::kUK ? "Cluedo: Murder at Blackwell Grange" : "Clue: Murder at Boddy Mansion";
}
inline const char *mansionName(Language l) {
    return l == Language::kUK ? "Blackwell Grange" : "Boddy Mansion";
}
///@}

/**
 * The game's files, wherever they are: an install (Data/Classic/...) or the
 * CD (Data/LangIndepend, Data/ClueSpecific and Data/US or Data/UK). Files in
 * the game folder itself come first, as the original's dialogInfo.res does
 * and as the 2.2 patch's files do when copied there.
 *
 * What it reads is kept, and stays good while it lives; it isn't for
 * several threads at once.
 */
class GameData {
public:
    /**
     * Lists the files; fails if the folder holds neither an install nor the
     * CD. A mod profile's `layers` (lowest first) are above it, the higher
     * first: each searched as the game folder is, its top, then its
     * install's or CD's folders, whichever it has; a file a layer hides, or
     * its manifest, isn't its.
     */
    Error open(const std::filesystem::path &gameDir, Language language,
               const std::vector<ContentFolderLayer> &layers = {});
    /**
     * Over an archive's files, by name, for their pictures and fonts: a
     * translation's check of where its text is drawn. find()'s paths are
     * then the archive's names, which no file reader opens.
     */
    Error open(std::shared_ptr<const Archive> files, Language language);
    /**
     * A line of Reluva's own (ownText), as the translation read with the
     * game's files has it (reluva.txt), its %1 to %9 then replaced by `args`.
     */
    std::string say(std::string_view english, const std::vector<std::string> &args = {}) const;
    /**
     * A line to show that may be one of Reluva's own made elsewhere (by a
     * network game's host): translated if it is, else as it is.
     */
    std::string sayLine(std::string_view line) const;
    /** The language it was opened with. */
    Language language() const { return _language; }

    /** Every file, by lower-case name, and the folders searched in order. */
    ///@{
    const std::map<std::string, std::filesystem::path> &files() const { return _files; }
    const std::vector<std::filesystem::path> &folders() const { return _folders; }
    ///@}
    /** A file by name, ignoring case; nullptr if there's none. */
    const std::filesystem::path *find(std::string_view fileName) const;
    /** Files with an extension (".res", ".wav", ...), in name order. */
    std::vector<std::filesystem::path> withExtension(std::string_view ext) const;

    /**
     * The resource drive named (c_scarlet), opening its .res for images, .a
     * for animations or .o for objects (`kind` 'I', 'A' or 'O'); nullptr if
     * there's none or it's damaged.
     */
    const DataDrive *drive(std::string_view driveName, char kind) const;
    /**
     * An image, animation or object by its full name ("c_scarlet:Imsidlee_01",
     * "ballroom:Oblcouch_ad"), decoded once and kept; nullptr if missing or
     * damaged.
     */
    ///@{
    const Image *image(std::string_view fullName) const;
    const Animation *animation(std::string_view fullName) const;
    const ObjectDef *object(std::string_view fullName) const;
    ///@}
    /** Why the last of those failed. */
    const std::string &lastError() const { return _lastError; }

private:
    void readOwnText();

    Language _language = Language::kUS;
    std::shared_ptr<const Archive> _archive;
    std::map<std::string, std::string> _own; // a translation's lines of Reluva's own, by their English
    std::vector<std::filesystem::path> _folders;
    std::map<std::string, std::filesystem::path> _files;
    mutable std::map<std::string, std::unique_ptr<DataDrive>> _drives; // by file name; null if it failed
    mutable std::map<std::string, std::unique_ptr<Image>> _images;
    mutable std::map<std::string, std::unique_ptr<Animation>> _animations;
    mutable std::map<std::string, std::unique_ptr<ObjectDef>> _objects;
    mutable std::string _lastError;
};

} // namespace reluva::clue
