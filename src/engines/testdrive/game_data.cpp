// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game_data.h"

#include "engines/testdrive/game_files.h"

#include <algorithm>
#include <cstdint>
#include <span>

namespace reluva::testdrive {

namespace {

template<class Contents>
Error load(const std::filesystem::path &dir, const std::string &name,
           Error (*read)(std::span<const uint8_t>, Contents &), Contents &out) {
    std::vector<uint8_t> bytes;
    if (Error err = readGameFile(dir, name, bytes))
        return err;
    const Error err = read(bytes, out);
    return err ? Error::fail(name + ": " + err.message) : err;
}

} // namespace

Error GameData::open(const std::filesystem::path &dir) {
    *this = {};
    if (Error err = load(dir, kProgram, readProgram, program))
        return err;
    if (Error err = load(dir, kTunes, readTunes, tunes))
        return err;
    std::vector<uint8_t> bytes;
    if (Error err = readGameFile(dir, kCarList, bytes))
        return err;
    const std::vector<std::string> names = readCarList(bytes);
    if (names.empty())
        return Error::fail(std::string(kCarList) + " names no cars");
    for (const std::string &name : names) {
        Car car{name, {}, {}};
        if (Error err = load(dir, name + ".BIN", readCar, car.figures))
            return err;
        if (Error err = load(dir, name + ".SS", readPageAnimation, car.page))
            return err;
        cars.push_back(std::move(car));
    }
    for (const std::string &name : pictureFiles(names)) {
        Pictures file{name, {}};
        if (Error err = load(dir, name, readPictures, file.shapes))
            return err;
        pictures.push_back(std::move(file));
    }
    if (!readGameFile(dir, kScores, bytes))
        scores = readScores(bytes);
    return Error::success();
}

const Shape *GameData::shape(std::string_view file, std::string_view name) const {
    const auto found = std::ranges::find(pictures, file, &Pictures::file);
    return found == pictures.end() ? nullptr : findShape(found->shapes, name);
}

} // namespace reluva::testdrive
