// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Test Drive's files: pictures, cars, tunes and scores, on ones made here
// (tests/engines/testdrive/install.h), whole and damaged.

#include "common/bytes.h"
#include "engines/testdrive/formats/car.h"
#include "engines/testdrive/formats/pictures.h"
#include "engines/testdrive/formats/scores.h"
#include "engines/testdrive/formats/tunes.h"
#include "tests/engines/testdrive/install.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;
using namespace reluva::testdrive;
using test::TdBytes;

namespace {

TdBytes bytesOf(std::string_view text) {
    return {text.begin(), text.end()};
}

void testPictures() {
    // All four planes stored; one drawn to three with the fourth all 0; one
    // drawn to three with the fourth all 1; and nothing stored.
    const TdBytes file = test::makeParts({
        {"four", test::makeShape(1, 2, {1, 2, 4, 8}, {0x80, 0, 0xc0, 0, 0xe0, 1, 0xf0, 0})},
        {"0m", test::makeShape(2, 1, {0x2d}, {0x81, 0x01})},
        {"1m", test::makeShape(1, 1, {0x07, 0x80}, {0x0f})},
        {"none", test::makeShape(1, 1, {0x70, 0x80}, {})},
    });
    std::vector<Shape> shapes;
    for (const int method : {4, 8}) {
        CHECK(!readPictures(test::makePacked(file, method), shapes) && shapes.size() == 4);
        if (shapes.size() != 4)
            return;
        const Shape &four = shapes[0];
        CHECK(four.name == "four" && four.width == 8 && four.height == 2);
        CHECK(four.hotSpot == Point(-2, 3) && four.place == Point(40, 50));
        CHECK(four.pixels == TdBytes({15, 14, 12, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4}));
        CHECK(shapes[1].pixels[0] == 13 && shapes[1].pixels[1] == 0);
        CHECK(shapes[1].pixels[7] == 13 && shapes[1].pixels[15] == 13);
        CHECK(shapes[2].pixels == TdBytes({8, 8, 8, 8, 15, 15, 15, 15}));
        CHECK(shapes[3].pixels == TdBytes(8, 8));
    }
    CHECK(findShape(shapes, "0m") == &shapes[1] && !findShape(shapes, "five"));
    // A name ends at a 0, whatever's after it.
    CHECK(!readPictures(test::makePictures({std::string("7\0rr", 4)}), shapes) && shapes[0].name == "7");
}

void testPicturesDamaged() {
    std::vector<Shape> shapes;
    const TdBytes good = test::makePictures();
    CHECK(!readPictures(good, shapes));
    // By its checksum, its size, its method, and its first bytes.
    for (const size_t at : {size_t(14), size_t(8), size_t(4), size_t(12)}) {
        TdBytes copy = good;
        copy[at] ^= 1;
        CHECK(readPictures(copy, shapes).message == "cut short or damaged");
    }
    CHECK(readPictures(std::span(good).first(good.size() - 1), shapes).message == "cut short or damaged");
    CHECK(readPictures(bytesOf("not a picture file, but long enough"), shapes).message ==
          "not one of the game's picture files");
    // Whole by its checksum, but with what's inside wrong: a shape past the
    // end, one with less stored than its size says, more names than room.
    const TdBytes inside = test::makeParts({{"one", test::makeShape(2, 2, {1, 2}, TdBytes(8))}});
    CHECK(!readPictures(test::makePacked(inside), shapes));
    for (const auto &[at, value] : {std::pair(size_t(10), 0xff), std::pair(size_t(14), 3), std::pair(size_t(4), 4)}) {
        TdBytes copy = inside;
        copy[at] = uint8_t(value);
        CHECK(readPictures(test::makePacked(copy), shapes).message == "damaged");
    }
    CHECK(readPictures(test::makePacked({1, 0}), shapes).message == "damaged");
    test::eachDamaged(inside, 300, [&](const TdBytes &copy) {
        if (!copy.empty() && !readPictures(test::makePacked(copy), shapes))
            for (const Shape &shape : shapes)
                CHECK(shape.pixels.size() == size_t(shape.width) * size_t(shape.height));
    });
}

void testCarList() {
    const auto read = [](std::string_view text) { return readCarList(bytesOf(text)); };
    using Names = std::vector<std::string>;
    CHECK(read("").empty());
    CHECK(read("counta\r\nVette\r\n\x1a") == Names({"COUNTA", "VETTE"}));
    // No end to the last line; an empty line; what follows the text's end.
    CHECK(read("a\n\nb") == Names({"A", "B"}));
    CHECK(read("a\r\n\x1a\r\nb\r\n") == Names({"A"}));
    // Not names a file could start with.
    CHECK(read("../a\r\nc:a\r\na\\b\r\na b\r\ntoolong\r\nd\r\n") == Names({"D"}));
    CHECK(read("a\nb\nc\nd\ne\nf\ng\nh\ni\nj\nk\nl\n").size() == 10);
}

void testCar() {
    CarFigures car;
    const TdBytes needles = test::makeCar(5, true);
    CHECK(!readCar(needles, car));
    CHECK(car.gears == 5 && car.redLine == 8000 && car.grip == 5000 && car.slide == 20);
    CHECK(car.steeringMark == Point(128, 200));
    CHECK(car.ratios[0] == 0 && car.ratios[1] == 50000 && car.ratios[5] == 10000 && car.ratios[6] == 0);
    CHECK(car.leverInGear[2] == Point(288, 160) && car.gearAt[3] == 3 && car.gearAt[6] == 0);
    CHECK(car.leverMoves[0][4] == 0 && car.leverMoves[1][4] == 3);
    CHECK(car.torque[0] == 100 && car.torque[79] == 100);
    CHECK(car.hasNeedles && car.speedometer.pivot == Point(80, 150) && car.tachometer.pivot == Point(170, 151));
    CHECK(car.speedometer.end[214] == Point(214, 0) && car.tachometer.end[214] == Point(41, 0));

    const TdBytes digits = test::makeCar(4, false);
    CHECK(!readCar(digits, car) && !car.hasNeedles && car.gears == 4);
    CHECK(readCar(std::span(needles).first(1237), car).message == "cut short");
    CHECK(readCar(std::span(digits).first(377), car).message == "cut short");
    // No gears, more than there's room for, a gear it hasn't, and a place
    // the lever hasn't.
    for (const auto &[at, value] :
         {std::pair(size_t(0), 0), std::pair(size_t(0), 7), std::pair(size_t(270), 5), std::pair(size_t(130), 16)}) {
        TdBytes copy = digits;
        copy[at] = uint8_t(value);
        CHECK(readCar(copy, car).message == "not a car's figures, or damaged");
    }
}

void testPageAnimation() {
    PageAnimation page;
    const std::string text = "3 1\r\nfrmAfrmBfrmC\r\nrrmArrmBrrmC\r\nwndAwndBwndC\r\n";
    CHECK(!readPageAnimation(bytesOf(text + "\x1a rest"), page));
    CHECK(page.windowSteps == 3 && page.leavesAfter == 1 && page.window.size() == 3 && page.window[1] == "wndB");
    CHECK(page.frontWheel.size() == 3 && page.frontWheel[0] == "frmA" && page.rearWheel[2] == "rrmC");
    CHECK(readPageAnimation(bytesOf("3 1\r\nfrmA\r\n"), page).message == "cut short");
    for (const char *wrong :
         {"4 1\r\naaaabbbbcccc\r\naaaabbbbcccc\r\naaaabbbbcccc", // fewer than it says
          "x\r\naaaabbbbcccc\r\naaaabbbbcccc\r\naaaabbbbcccc", "3 1\r\naaaa\r\nbbbb\r\naaaabbbbcccc"})
        CHECK(readPageAnimation(bytesOf(wrong), page).message == "not a car's animation, or damaged");
}

void testTunes() {
    using Kind = TuneStep::Kind;
    std::vector<Tune> tunes;
    const TdBytes file = test::makeTunes();
    CHECK(!readTunes(file, tunes) && tunes.size() == 2);
    if (tunes.size() != 2)
        return;
    const std::vector<TuneStep> &steps = tunes[0].steps;
    CHECK(tunes[0].name == "sng1" && steps.size() == 6 && tunes[1].name == "sng2" && tunes[1].steps.size() == 1);
    CHECK(steps[0].kind == Kind::kGap && steps[0].shift == 2);
    CHECK(steps[1].kind == Kind::kRepeat && steps[1].level == 0 && steps[1].times == 2);
    CHECK(steps[2].kind == Kind::kNote && steps[2].note == 20 && steps[2].ticks == 100);
    CHECK(steps[3].kind == Kind::kLeave && steps[3].level == 0);
    CHECK(steps[4].kind == Kind::kNote && steps[4].note == 0 && steps[4].ticks == 50);
    CHECK(steps[5].kind == Kind::kRepeatEnd && steps[5].level == 0);
    // Each repeat's own commands.
    CHECK(!readTunes(test::makeParts({{"sng1", {0xfb, 1, 0, 0xfc, 2, 1, 0xf5, 0xf8, 0xf9, 0xff}}}), tunes));
    CHECK(tunes[0].steps[0].level == 2 && tunes[0].steps[1].level == 1 && tunes[0].steps[1].times == 0x102);
    CHECK(tunes[0].steps[2].kind == Kind::kLeave && tunes[0].steps[2].level == 2);
    CHECK(tunes[0].steps[4].kind == Kind::kRepeatEnd && tunes[0].steps[4].level == 1);
}

void testTunesDamaged() {
    std::vector<Tune> tunes;
    TdBytes file = test::makeTunes();
    // What follows its size isn't its own; a size it hasn't is damage.
    file.push_back(0x80);
    CHECK(!readTunes(file, tunes));
    CHECK(bool(readTunes(std::span(file).first(file.size() - 2), tunes)));
    // A command there isn't, one without its number, and no end.
    for (const TdBytes &steps : {TdBytes{0xf4, 0xff}, TdBytes{0xfe}, TdBytes{0xfd, 1}, TdBytes{5, 1}, TdBytes{5, 1, 0}})
        CHECK(bool(readTunes(test::makeParts({{"sng1", steps}}), tunes)));
    CHECK(bool(readTunes(test::makeParts({}), tunes)) && bool(readTunes({}, tunes)));
    test::eachDamaged(test::makeTunes(), 500, [&](const TdBytes &copy) { (void)readTunes(copy, tunes); });
}

std::string scoreLines(const std::string &driver, const std::string &car, int points, size_t place) {
    const auto padded = [](std::string text) { return text.append(20 - text.size(), ' '); };
    const std::string line = padded(driver) + padded(car) + std::to_string(points);
    constexpr const char *kDigits = "0123456789abcdef";
    const uint8_t sum = scoreChecksum(line, place);
    return line + "\r\n" + (sum > 15 ? std::string(1, kDigits[sum >> 4]) : "") + kDigits[sum & 15] + "\r\n";
}

void testScores() {
    const std::string first = scoreLines("A DRIVER", "alpha", 27000, 0);
    const std::vector<Score> scores = readScores(bytesOf(first + scoreLines("", "beta", 5, 1) + "\x1a"));
    CHECK(scores.size() == 2 && scores[0].driver == "A DRIVER" && scores[0].car == "alpha");
    CHECK(scores[0].points == 27000 && scores[1].driver.empty() && scores[1].points == 5);
    // One changed by hand is passed over, and the next has its place.
    std::string changed = first;
    changed[42] = '9';
    CHECK(readScores(bytesOf(changed + first)).size() == 1);
    CHECK(readScores(bytesOf(first + first)).size() == 1);
    CHECK(readScores({}).empty() && readScores(bytesOf(first.substr(0, 46))).empty());
    std::string nine;
    for (size_t i = 0; i < 9; ++i)
        nine += scoreLines("X", "alpha", 100, i);
    CHECK(readScores(bytesOf(nine)).size() == 8);

    // Written as they're read, filled up to 8.
    const std::vector<uint8_t> written = writeScores(scores);
    CHECK(std::string(written.begin(), written.end()).starts_with(first));
    const std::vector<Score> again = readScores(written);
    CHECK(again.size() == kMostScores && again[0].driver == "A DRIVER" && again[1].points == 5);
    CHECK(again[7].driver.empty() && again[7].car.empty() && again[7].points == 0);
}

void testBestScores() {
    std::vector<Score> scores;
    CHECK(isBestScore(scores, 1) && !isBestScore(scores, 0));
    for (const char *driver : {"a", "b", "c", "d", "e", "f", "g", "h"})
        addScore(scores, {driver, "alpha", 100});
    CHECK(scores.size() == kMostScores && !isBestScore(scores, 100) && isBestScore(scores, 101));
    addScore(scores, {"i", "beta", 200});
    addScore(scores, {"j", "beta", 100});
    CHECK(scores.size() == kMostScores && scores[0].driver == "i" && scores[7].driver == "g");
    addScore(scores, {"k", "beta", 150});
    CHECK(scores[1].driver == "k" && scores[2].driver == "a" && scores[7].driver == "f");
}

test::Case plain(const std::string &name, void (*run)()) {
    return {name, [run](const std::filesystem::path &) { run(); }};
}

} // namespace

static const test::Suite kSuite("testdrive.unit.formats",
                                {plain("pictures", testPictures), plain("pictures, damaged", testPicturesDamaged),
                                 plain("list of cars", testCarList), plain("car", testCar),
                                 plain("car's page", testPageAnimation), plain("tunes", testTunes),
                                 plain("tunes, damaged", testTunesDamaged), plain("scores", testScores),
                                 plain("best scores", testBestScores)});
