// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/types.h"
#include "engines/legochess/formats/model.h"
#include "engines/legochess/formats/scene.h"
#include "image/image.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::legochess {

/** A path's folder with its '/' at the end, or "" for none; and its name without its ending. */
///@{
std::string folderOf(const std::string &path);
std::string stemOf(const std::string &path);
///@}
/** A path's ending in lower case, with its dot: ".msh"; "" for none. */
std::string endingOf(const std::string &path);

/** A model's shape and its faces' looks. */
struct Model {
    Mesh mesh;
    FaceMap map;
};

/**
 * Every file of an installed game, loose or in its archives, by the path
 * the program gives it: "western/kingvqueen/cut.cam" is in western.res,
 * "staunton/red/king.msh" loose.
 */
class GameData {
public:
    /** Lists the game's folder and opens its three archives; fails if one isn't there or is damaged. */
    Error open(const std::filesystem::path &dir);

    /** Every file's path, sorted. */
    const std::vector<std::string> &names() const { return _names; }
    /** Whether there's a file of that path, in any case, and its bytes. */
    ///@{
    bool has(const std::string &name) const { return _files.has(name); }
    Error read(const std::string &name, std::vector<uint8_t> &out) const { return _files.read(name, out); }
    ///@}

    /** Reads `path`.msh and `path`.fmp. */
    Error readModel(const std::string &path, Model &out) const;
    /**
     * The model an .ani or a .mod moves, for readModel(): the one of its
     * own name, or one of its folder's pieces that has several moves
     * ("queenbored"), or the king, all of whose files are moves.
     */
    std::string modelOf(const std::string &animation) const;
    /** A capture's sound's file: in its number's folder, else in `sounds` itself; "" if it's in neither. */
    std::string soundPath(const SoundNames::Sound &sound) const;
    /**
     * The .loc in `folder` ("western/red/") that a texture number is from,
     * and which of its pages it is; null if there's none. No number is in
     * two of a folder's lists.
     */
    const TextureList *findTexture(const std::string &folder, uint32_t texture, size_t &page) const;
    /**
     * A page of a list in `folder`, as a face with `flags` has it: its key
     * colour clear, or as solid as its alpha picture says, if they ask for
     * that and it has one.
     */
    Error readPage(const std::string &folder, const TextureList &list, size_t page, uint32_t flags,
                   image::Image &out) const;

private:
    SearchSet _files;
    std::vector<std::string> _names;
    mutable std::map<std::string, std::vector<TextureList>> _lists; // each folder's, read once
};

} // namespace reluva::legochess
