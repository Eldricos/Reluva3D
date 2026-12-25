// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/formats/car.h"

#include "common/bytes.h"
#include "common/text.h"
#include "engines/testdrive/formats/text_file.h"

#include <algorithm>
#include <cstddef>
#include <sstream>

namespace reluva::testdrive {

namespace {

// As many cars as the original has room for (0x0296).
constexpr size_t kMostCars = 10;

// Two words, or two bytes, across and down.
///@{
Point wordPoint(const uint8_t *p) {
    return {readLE16(p), readLE16(p + 2)};
}
Point bytePoint(const uint8_t *p) {
    return {p[0], p[1]};
}
///@}

std::vector<std::string> shapeNames(const std::string &line) {
    constexpr size_t kName = 4;
    std::vector<std::string> names;
    for (size_t at = 0; at + kName <= line.size(); at += kName)
        names.push_back(line.substr(at, kName));
    return names;
}

} // namespace

std::vector<std::string> readCarList(std::span<const uint8_t> bytes) {
    std::vector<std::string> cars;
    for (const std::string &line : textLines(bytes)) {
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

Error readCar(std::span<const uint8_t> file, CarFigures &out) {
    constexpr size_t kRatios = 18;
    constexpr size_t kLeverInGear = 32;
    constexpr size_t kLeverAt = 60;
    constexpr size_t kLeverMoves = 124;
    constexpr size_t kGearAt = 268;
    constexpr size_t kTorque = 284;
    constexpr size_t kHasNeedles = 364;
    constexpr size_t kPivots = 366;
    constexpr size_t kNeedles = 378;
    constexpr size_t kNeedle = Needle::kPositions * 2;
    out = {};
    if (file.size() < kNeedles)
        return Error::fail("cut short");
    const auto word = [&](size_t at) { return int(readLE16(&file[at])); };
    out.gears = word(0);
    out.redLine = word(4);
    out.grip = word(8);
    out.slide = file[10];
    out.steeringMark = wordPoint(&file[12]);
    for (size_t gear = 0; gear < out.ratios.size(); ++gear) {
        out.ratios[gear] = word(kRatios + gear * 2);
        out.leverInGear[gear] = wordPoint(&file[kLeverInGear + gear * 4]);
    }
    for (size_t place = 0; place < CarFigures::kLeverPlaces; ++place) {
        out.leverAt[place] = wordPoint(&file[kLeverAt + place * 4]);
        out.gearAt[place] = file[kGearAt + place];
        for (size_t direction = 0; direction < CarFigures::kDirections; ++direction)
            out.leverMoves[direction][place] = file[kLeverMoves + direction * CarFigures::kLeverPlaces + place];
    }
    std::copy_n(&file[kTorque], out.torque.size(), out.torque.begin());
    out.hasNeedles = word(kHasNeedles) != 0;

    const auto tooFar = [](const auto &places, size_t most) {
        return std::ranges::any_of(places, [most](uint8_t value) { return value >= most; });
    };
    if (out.gears < 1 || out.gears > int(CarFigures::kMostGears) || out.redLine == 0 ||
        tooFar(out.gearAt, size_t(out.gears) + 1) ||
        std::ranges::any_of(out.leverMoves, [&](const auto &m) { return tooFar(m, CarFigures::kLeverPlaces); }))
        return Error::fail("not a car's figures, or damaged");
    if (!out.hasNeedles)
        return Error::success();
    if (file.size() < kNeedles + kNeedle * 2)
        return Error::fail("cut short");
    out.speedometer.pivot = bytePoint(&file[kPivots]);
    out.tachometer.pivot = bytePoint(&file[kPivots + 2]);
    for (size_t i = 0; i < Needle::kPositions; ++i) {
        out.speedometer.end[i] = bytePoint(&file[kNeedles + i * 2]);
        out.tachometer.end[i] = bytePoint(&file[kNeedles + kNeedle + i * 2]);
    }
    return Error::success();
}

Error readPageAnimation(std::span<const uint8_t> file, PageAnimation &out) {
    out = {};
    const std::vector<std::string> lines = textLines(file);
    if (lines.size() < 4)
        return Error::fail("cut short");
    std::istringstream numbers(lines[0]);
    numbers >> out.windowSteps >> out.leavesAfter;
    out.frontWheel = shapeNames(lines[1]);
    out.rearWheel = shapeNames(lines[2]);
    out.window = shapeNames(lines[3]);
    // The original turns each wheel through three pictures (0x0ed8).
    constexpr size_t kWheelSteps = 3;
    if (!numbers || out.windowSteps < 1 || size_t(out.windowSteps) > out.window.size() || out.leavesAfter < 0 ||
        out.frontWheel.size() < kWheelSteps || out.rearWheel.size() < kWheelSteps)
        return Error::fail("not a car's animation, or damaged");
    return Error::success();
}

} // namespace reluva::testdrive
