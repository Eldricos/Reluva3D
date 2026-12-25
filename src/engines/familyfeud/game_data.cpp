// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/game_data.h"

#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>
#include <array>

namespace reluva::familyfeud {

namespace {

constexpr const char *kPeopleFile = "f1.cut";
constexpr const char *kMorePeopleFile = "f2.cut";
constexpr std::array<const char *, kPeoplePerFamily> kPersonNames = {"Dad", "Mom", "Brother", "Sister", "Boy"};

} // namespace

Error GameData::read(const std::string &name, std::vector<uint8_t> &out) const {
    const auto path = fs::findFile(_folder, name);
    if (!path)
        return Error::fail(name + " is missing");
    return readFile(*path, out) ? Error::success() : Error::fail(name + " can't be read");
}

Error GameData::open(const std::filesystem::path &folder) {
    *this = {};
    _folder = folder;
    std::vector<uint8_t> bytes;
    if (Error err = read("menu.exe", bytes))
        return err;
    if (const Error err = _program.load(bytes))
        return Error::fail("menu.exe: " + err.message);
    for (const auto &[name, font] : {std::pair("micprint.esi", &_smallFont), std::pair("mono.esi", &_largeFont)}) {
        if (Error err = read(name, bytes))
            return err;
        if (const Error err = font->load(bytes))
            return Error::fail(std::string(name) + ": " + err.message);
    }

    // What each picture file has to hold: up to its last picture's end.
    std::map<std::string, size_t> sizes;
    for (size_t i = 0; i < size_t(PictureId::kCount); ++i) {
        const FixedPicture &fixed = fixedPicture(PictureId(i));
        size_t &size = sizes[fixed.file];
        size = std::max(size, fixed.spec.offset + fixed.spec.size());
    }
    for (const FaceOffMember &member : _program.faceOffMembers())
        sizes[member.file] = member.fileSize;
    sizes[kPeopleFile] = _program.peopleSize();
    for (const auto &[name, size] : sizes) {
        std::vector<uint8_t> &file = _pictures[name];
        if (Error err = read(name, file))
            return err;
        if (name == kPeopleFile) {
            if (Error err = read(kMorePeopleFile, bytes))
                return err;
            _firstPeopleSize = file.size();
            file.insert(file.end(), bytes.begin(), bytes.end());
        }
        if (file.size() < size)
            return Error::fail(name + (name == kPeopleFile ? std::string(" or ") + kMorePeopleFile : "") +
                               " is cut short");
    }
    return Error::success();
}

// open() has checked that every picture is in its file.
Surface GameData::decode(const std::string &file, const PictureSpec &spec) const {
    Surface picture;
    (void)readPicture(_pictures.at(file), spec, picture);
    return picture;
}

Surface GameData::picture(PictureId id) const {
    const FixedPicture &fixed = fixedPicture(id);
    return decode(fixed.file, fixed.spec);
}

Surface GameData::person(int person, int frame) const {
    return decode(kPeopleFile, _program.people()[size_t(person)].frame(frame));
}

Surface GameData::faceOff(const FaceOffMember &member, const PictureSpec &spec) const {
    return decode(member.file, spec);
}

std::vector<NamedPicture> GameData::allPictures() const {
    std::vector<NamedPicture> all;
    const auto add = [&](const std::string &file, const std::string &name, const PictureSpec &spec) {
        all.push_back({file, name, spec, decode(file, spec)});
    };
    for (size_t i = 0; i < size_t(PictureId::kCount); ++i) {
        const FixedPicture &fixed = fixedPicture(PictureId(i));
        add(fixed.file, fixed.name, fixed.spec);
    }
    const auto familyOf = [](size_t family) { return "Family " + std::to_string(family + 1); };
    for (size_t i = 0; i < size_t(kPeople); ++i)
        for (int frame = 0; frame < _program.people()[i].frames; ++frame) {
            add(kPeopleFile,
                familyOf(i / kPeoplePerFamily) + "'s " + kPersonNames[i % kPeoplePerFamily] + ", Frame " +
                    std::to_string(frame + 1),
                _program.people()[i].frame(frame));
            if (NamedPicture &added = all.back(); added.spec.offset >= _firstPeopleSize) {
                added.file = kMorePeopleFile;
                added.spec.offset -= _firstPeopleSize;
            }
        }
    for (size_t i = 0; i < size_t(kFaceOffMembers); ++i) {
        const FaceOffMember &member = _program.faceOffMembers()[i];
        for (size_t family = 0; family < size_t(kFamilies); ++family) {
            for (size_t j = 0; j < member.standing[family].size(); ++j)
                add(member.file,
                    familyOf(family) + "'s " + kPersonNames[i] + " Facing Off, Part " + std::to_string(j + 1),
                    member.standing[family][j]);
            for (size_t j = 0; j < member.moves[family].size(); ++j)
                add(member.file,
                    std::string(kPersonNames[i]) + "s Facing Off, " + familyOf(family) + " Rings In, " +
                        std::to_string(j + 1),
                    member.moves[family][j]);
        }
    }
    return all;
}

Error GameData::questions(bool fastMoney, int number, QuestionFile &out) const {
    const std::string name = questionFileName(fastMoney, number);
    std::vector<uint8_t> bytes;
    if (Error err = read(name, bytes))
        return err;
    if (const Error err = readQuestions(bytes, out))
        return Error::fail(name + ": " + err.message);
    return Error::success();
}

} // namespace reluva::familyfeud
