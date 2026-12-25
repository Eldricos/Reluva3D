// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/familyfeud/formats/pictures.h"
#include "engines/familyfeud/formats/program.h"
#include "engines/familyfeud/formats/questions.h"
#include "graphics/esi_font.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::familyfeud {

/** A picture and what it's of, for the viewer and the tools. */
struct NamedPicture {
    std::string file; // the one it starts in, its spec's offset being from there
    std::string name;
    PictureSpec spec;
    Surface picture;
};

/**
 * The game's files, read from its folder and checked: all but the question
 * files, which are read as they're asked for, and those play writes.
 */
class GameData {
public:
    /** Reads them; fails, naming the file, if one is missing or isn't as it should be. */
    Error open(const std::filesystem::path &folder);

    /** What menu.exe has: tables, tunes and words. */
    const Program &program() const { return _program; }
    /** The fonts: micprint.esi's small letters, and mono.esi's. */
    ///@{
    const EsiFont &smallFont() const { return _smallFont; }
    const EsiFont &largeFont() const { return _largeFont; }
    ///@}

    /** Pictures, decoded: one of the fixed ones, a frame of one of the ten people, and a face-off's piece. */
    ///@{
    Surface picture(PictureId id) const;
    Surface person(int person, int frame) const;
    Surface faceOff(const FaceOffMember &member, const PictureSpec &spec) const;
    ///@}
    /** Every picture there is, file by file. */
    std::vector<NamedPicture> allPictures() const;

    /** Reads a question file; `number` is from 1. */
    Error questions(bool fastMoney, int number, QuestionFile &out) const;

private:
    Error read(const std::string &name, std::vector<uint8_t> &out) const;
    Surface decode(const std::string &file, const PictureSpec &spec) const;

    std::filesystem::path _folder;
    Program _program;
    EsiFont _smallFont;
    EsiFont _largeFont;
    std::map<std::string, std::vector<uint8_t>> _pictures; // by file; f1.cut has f2.cut's after its own
    size_t _firstPeopleSize = 0;                           // of f1.cut alone
};

} // namespace reluva::familyfeud
