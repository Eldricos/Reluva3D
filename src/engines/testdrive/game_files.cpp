// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game_files.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/testdrive/formats/car.h"
#include "engines/testdrive/formats/pictures.h"
#include "engines/testdrive/formats/program.h"
#include "engines/testdrive/formats/tunes.h"

#include <span>

namespace reluva::testdrive {

namespace {

// A test that a file reads whole, by the reader the game uses for it.
template<class Contents>
FileTest readsTest(Error (*read)(std::span<const uint8_t>, Contents &)) {
    return [read](const std::filesystem::path &file) -> std::string {
        std::vector<uint8_t> bytes;
        Contents contents;
        return readFile(file, bytes) ? read(bytes, contents).message : "can't be read";
    };
}

Error readSomeCars(std::span<const uint8_t> file, std::vector<std::string> &out) {
    out = readCarList(file);
    return out.empty() ? Error::fail("names no cars") : Error::success();
}

} // namespace

std::vector<std::string> pictureFiles(const std::vector<std::string> &cars) {
    std::vector<std::string> files = {"ACCOLADE.PES", kTitlePictures, "SLOGO.PES",  "LLOGO.PES",
                                      "GAS.PES",      "XROADA.PES",   "XROADB.PES", "XROADC.PES"};
    for (const std::string &car : cars) {
        files.push_back(car + ".PES");
        files.push_back(car + "SB.PES");
    }
    return files;
}

Error readGameFile(const std::filesystem::path &dir, const std::string &name, std::vector<uint8_t> &out) {
    const auto file = fs::findFile(dir, name);
    if (!file)
        return Error::fail(name + " is missing");
    return readFile(*file, out) ? Error::success() : Error::fail(name + " can't be read");
}

std::vector<FileCheck> neededFiles(const std::filesystem::path &dir) {
    std::vector<FileCheck> files = {
        {kProgram, readsTest(readProgram)}, {kCarList, readsTest(readSomeCars)}, {kTunes, readsTest(readTunes)}};
    std::vector<uint8_t> list;
    std::vector<std::string> cars;
    if (!readGameFile(dir, kCarList, list))
        cars = readCarList(list);
    for (const std::string &name : pictureFiles(cars))
        files.push_back({name, readsTest(readPictures)});
    for (const std::string &car : cars) {
        files.push_back({car + ".BIN", readsTest(readCar)});
        files.push_back({car + ".SS", readsTest(readPageAnimation)});
    }
    return files;
}

} // namespace reluva::testdrive
