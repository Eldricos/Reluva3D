// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::factor5 {

/** What a file of the game's is, told by its name: the files have no magic number that all share. */
enum class FileKind {
    kText,
    kPicture, // on its own: the fonts, and some backdrops
    kImage,   // a JPEG, TGA or GIF
    kSprites,
    kBitmap, // the front end's .BM
    kPalette,
    kMaterials,
    kModels,
    kLandscape,
    kTextureList, // the landscape's
    kLandscapeTextures,
    kSampleList,
    kSamples,
    kSong,
    kFrontEndSound,
    kSpeech,
    kRecording,
    kLevelObjects,
    kMissionScript,
    kMotion,
    kMovie,
    // Not read: docs/engines/factor5/games/rogue/formats/other-files.md says why.
    kSoundLibrary,
    kCutScene,
    kSettings,
    kLayout, // a front end's screen
    kFrontEndScript,
    kUnknown,
};

/** A kind's name, as the tools and the data viewer give it. */
const char *kindName(FileKind kind);

/** A file in one of the game's archives. */
struct GameFile {
    const Archive *archive = nullptr;
    std::string name;
    FileKind kind = FileKind::kUnknown;
};

/** The game's files, whichever archive they're in. */
class GameFiles {
public:
    /**
     * Opens an install's data and its bundles, with those on the CD when
     * it's found (by `settings`' cdpath, as the game does). A bundle that
     * only lists files is left out.
     */
    Error open(const std::filesystem::path &install, const std::map<std::string, std::string> &settings = {});

    /** Every file, in the archives' order. */
    const std::vector<GameFile> &files() const { return _files; }
    /** The files of one kind. */
    std::vector<GameFile> ofKind(FileKind kind) const;
    /** The file of that name, or nullptr. */
    const GameFile *find(std::string_view name) const;
    /** Reads a file by its name. */
    Error read(std::string_view name, std::vector<uint8_t> &out) const;

private:
    std::vector<std::unique_ptr<Archive>> _archives;
    std::vector<GameFile> _files;
};

/** The kind of a file of that name, in the archives' spelling. */
FileKind kindOf(std::string_view name);

} // namespace reluva::factor5
