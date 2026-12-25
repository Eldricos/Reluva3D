// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game_files.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace reluva::testdrive {

namespace {

// The pictures that aren't one car's.
constexpr std::array kPictures = {"ACCOLADE.PES", "SLOGO.PES",  "LLOGO.PES",  kTitlePictures,
                                  "GAS.PES",      "XROADA.PES", "XROADB.PES", "XROADC.PES"};

// As many cars as the original has room for (0x0296).
constexpr size_t kMostCars = 10;

// DOS's mark for the end of a text file.
constexpr char kEndOfText = 0x1a;

bool startsWith(std::span<const uint8_t> bytes, std::string_view start) {
    return bytes.size() >= start.size() &&
           std::ranges::equal(start, bytes.first(start.size()), [](char a, uint8_t b) { return uint8_t(a) == b; });
}

// A test of a whole file's bytes, which says what's wrong with them.
FileTest bytesTest(std::string (*test)(std::span<const uint8_t>)) {
    return [test](const std::filesystem::path &file) -> std::string {
        std::vector<uint8_t> bytes;
        return readFile(file, bytes) ? test(bytes) : "can't be read";
    };
}

std::string testProgram(std::span<const uint8_t> bytes) {
    return startsWith(bytes, "MZ") ? "" : "isn't a DOS program";
}

// docs/engines/testdrive/formats/pes.md
std::string testPictures(std::span<const uint8_t> bytes) {
    constexpr size_t kHeader = 16;
    if (bytes.size() < kHeader || !startsWith(bytes, "Pckd"))
        return "isn't one of the game's picture files";
    return bytes.size() - kHeader == readLE32(&bytes[4]) ? "" : "is cut short or damaged";
}

// docs/engines/testdrive/formats/car-bin.md
std::string testCar(std::span<const uint8_t> bytes) {
    constexpr size_t kHasNeedles = 0x16c;
    constexpr size_t kDigital = 816;
    constexpr size_t kWithNeedles = 1238;
    if (bytes.size() < kDigital)
        return "is cut short";
    return readLE16(&bytes[kHasNeedles]) == 0 || bytes.size() >= kWithNeedles ? "" : "is cut short";
}

// docs/engines/testdrive/formats/tdsnd-snd.md
std::string testTunes(std::span<const uint8_t> bytes) {
    constexpr size_t kNames = 6;
    return bytes.size() > kNames && startsWith(bytes.subspan(kNames), "sng") ? "" : "isn't the game's tunes";
}

std::string testText(std::span<const uint8_t> bytes) {
    return bytes.empty() ? "is empty" : "";
}

std::string testCarList(std::span<const uint8_t> bytes) {
    return readCarList(bytes).empty() ? "names no cars" : "";
}

} // namespace

std::vector<std::string> readCarList(std::span<const uint8_t> bytes) {
    std::string_view text(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    text = text.substr(0, text.find(kEndOfText));
    std::vector<std::string> cars;
    for (const std::string &line : text::split(text, '\n')) {
        const std::string name = text::toUpper(text::trim(line));
        // Its longest file is <name>SB.PES, in eight characters.
        const bool fits = !name.empty() && name.size() <= 6 && std::ranges::all_of(name, [](char c) {
            return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        });
        if (fits && cars.size() < kMostCars)
            cars.push_back(name);
    }
    return cars;
}

std::vector<FileCheck> neededFiles(const std::filesystem::path &dir) {
    std::vector<FileCheck> files = {
        {kProgram, bytesTest(testProgram)}, {kCarList, bytesTest(testCarList)}, {kTunes, bytesTest(testTunes)}};
    for (const char *name : kPictures)
        files.push_back({name, bytesTest(testPictures)});
    std::vector<uint8_t> list;
    if (const auto file = fs::findFile(dir, kCarList); file && readFile(*file, list))
        for (const std::string &car : readCarList(list)) {
            files.push_back({car + ".PES", bytesTest(testPictures)});
            files.push_back({car + "SB.PES", bytesTest(testPictures)});
            files.push_back({car + ".BIN", bytesTest(testCar)});
            files.push_back({car + ".SS", bytesTest(testText)});
        }
    return files;
}

} // namespace reluva::testdrive
