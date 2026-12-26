// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/settings.h"

#include "common/bytes.h"

#include <algorithm>
#include <string>

namespace reluva::jedi {

namespace {

// Before the first part of the file: what it is, and how long each of its four parts is.
constexpr size_t kHeaderSize = 20;
constexpr std::array<uint8_t, 4> kType = {'C', 'F', 'G', 100};
constexpr std::array<uint32_t, 4> kPartSizes = {60, 37, 84, 57};

// Where the settings are in the file.
constexpr size_t kHeadMoves = 21;
constexpr size_t kStatusDisplay = 25;
constexpr size_t kGraphicDetail = 29;
constexpr size_t kShipDetail = 33;
constexpr size_t kScreenSize = 37;
constexpr size_t kMouse = 42;
constexpr size_t kJoystick = 43;
constexpr size_t kSoundVolume = 44;
constexpr size_t kMusicVolume = 48;
constexpr size_t kMouseSensitivity = 52;
constexpr size_t kGamma = 56;
constexpr size_t kSuperShield = 60;
constexpr size_t kMountsWeapons = 68;
constexpr size_t kCutSceneSoundVolume = 72;
constexpr size_t kCutSceneMusicVolume = 76;

// What the program has where there is no file: the parts that aren't zeros.
struct Default {
    size_t at;
    std::vector<uint8_t> bytes;
};

const std::vector<Default> &defaults() {
    static const std::vector<Default> kDefaults = {
        {20, {0xcf, 0xff, 0xff, 0xff, 0xff}}, // the second, the view moving with each step
        {41, {0xff}},
        {64, {8}},    // sounds at once
        {80, {0xdb}}, // the second part, which the program writes but doesn't read back
        {81, std::vector<uint8_t>(24, 0xff)},
        {117, {1}}, // a joystick there
        {201, {0x4d, 0x4b, 0x48, 0x50, 0x2a, 0x3a, 0x1d, 0x2c, 0x34, 0x33, 0x4d, 0x4b, 0x2e,
               0x39, 0x2d, 0x4c, 0x38, 0x00, 0x00, 0x50, 0x48, 0x51, 0x49, 0x4b, 0x4d}}, // the keyboard's keys
        {226, {1, 2, 1, 15, 10, 4, 14, 0, 4, 0, 3, 5, 0, 0, 16, 0}},                     // the joystick's
        {242, {1, 4, 6, 0, 3, 0, 0, 0, 0, 7, 0, 5, 0, 0, 0, 0}},                         // the mouse's
    };
    return kDefaults;
}

} // namespace

std::array<uint8_t, GameSettings::kFileSize> GameSettings::defaultFile() {
    std::array<uint8_t, kFileSize> out{};
    std::ranges::copy(kType, out.begin());
    for (size_t i = 0; i < kPartSizes.size(); ++i)
        writeLE32(&out[kType.size() + i * 4], kPartSizes[i]);
    for (const Default &d : defaults())
        std::ranges::copy(d.bytes, out.begin() + std::ptrdiff_t(d.at));
    return out;
}

// 0x12dd0
std::vector<uint8_t> GameSettings::encode() const {
    std::vector<uint8_t> out(file.begin(), file.end());
    const auto put = [&out](size_t at, int value) { writeLE32(&out[at], uint32_t(value)); };
    put(kScreenSize, screenSize);
    put(kGraphicDetail, graphicDetail);
    put(kShipDetail, shipDetail);
    put(kGamma, gamma);
    put(kMouseSensitivity, mouseSensitivity);
    put(kSoundVolume, soundVolume);
    put(kMusicVolume, musicVolume);
    put(kCutSceneSoundVolume, cutSceneSoundVolume);
    put(kCutSceneMusicVolume, cutSceneMusicVolume);
    // Yes is all bits in some of them and 1 in others.
    put(kHeadMoves, headMoves ? -1 : 0);
    put(kStatusDisplay, statusDisplay ? -1 : 0);
    put(kMountsWeapons, mountsWeapons ? -1 : 0);
    put(kSuperShield, superShield ? 1 : 0);
    out[kJoystick] = joystick ? 0xff : 0;
    out[kMouse] = mouseSensitivity > 0 ? 0xff : 0;
    return out;
}

// 0x12efe
Error parseSettings(const std::vector<uint8_t> &data, GameSettings &out) {
    if (data.size() < GameSettings::kFileSize)
        return Error::fail(std::to_string(data.size()) + " bytes, not 258");
    if (!std::equal(kType.begin(), kType.end(), data.begin()))
        return Error::fail("not a file of settings");
    for (size_t i = 0; i < kPartSizes.size(); ++i)
        if (readLE32(&data[kType.size() + i * 4]) != kPartSizes[i])
            return Error::fail("the settings of another version of the game");

    std::copy_n(data.begin(), out.file.size(), out.file.begin());
    const auto number = [&data](size_t at, int most) { return std::clamp(int(readLE32(&data[at])), 0, most); };
    out.screenSize = number(kScreenSize, GameSettings::kMaxScreenSize);
    out.graphicDetail = number(kGraphicDetail, GameSettings::kMaxGraphicDetail);
    out.shipDetail = number(kShipDetail, GameSettings::kMaxShipDetail);
    out.gamma = number(kGamma, GameSettings::kMaxGamma);
    out.mouseSensitivity = number(kMouseSensitivity, GameSettings::kMaxMouseSensitivity);
    out.soundVolume = number(kSoundVolume, GameSettings::kMaxVolume);
    out.musicVolume = number(kMusicVolume, GameSettings::kMaxVolume);
    out.cutSceneSoundVolume = number(kCutSceneSoundVolume, GameSettings::kMaxVolume);
    out.cutSceneMusicVolume = number(kCutSceneMusicVolume, GameSettings::kMaxVolume);
    out.headMoves = readLE32(&data[kHeadMoves]) != 0;
    out.statusDisplay = readLE32(&data[kStatusDisplay]) != 0;
    out.mountsWeapons = readLE32(&data[kMountsWeapons]) != 0;
    out.superShield = readLE32(&data[kSuperShield]) != 0;
    out.joystick = data[kJoystick] != 0;
    return Error::success();
}

} // namespace reluva::jedi
