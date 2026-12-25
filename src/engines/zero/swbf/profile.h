// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reluva::zero::swbf {

/** What the controls are set for: on foot, in a vehicle, in a flyer. */
constexpr int kControlModes = 3;
/** How many things a key can be set to do in each. */
constexpr int kControlActions = 43;
/** A key, or a button or axis of a mouse or joystick (Profile::keys). */
using ControlCode = uint16_t;
/** Codes: a keyboard's are DirectInput's; from here up, a device's number + 1 in the high byte. */
///@{
constexpr ControlCode kNoControl = 0;
constexpr ControlCode kFirstDeviceControl = 0x100;
constexpr int kMouseButtonControl = 66; ///< The first; then up to 7 more.
constexpr int kMouseWheelControl = 74;  ///< Up; then down.
///@}

/** How the picture is made, as the player set it. */
struct VideoOptions {
    int width = 1024;
    int height = 768;
    int multisampleType = 0;
    int multisampleQuality = 0;
    int textureDetail = 2; ///< Each of these, 0 to 2.
    int textureQuality = 2;
    int waterQuality = 2;
    int terrainQuality = 2;
    int particleQuality = 2;
    int shadowQuality = 2;
    int specularQuality = 2;
    bool bumpMapping = true;
    bool motionBlur = true;
    bool distortion = true;
    bool windowed = false;
    bool vsync = false;
    float brightness = 0.5f; ///< Each of these, 0 to 1.
    float contrast = 0.5f;
    float viewDistance = 0.5f;
    float lodDistance = 0.5f;
    /** Whether every option is the same. */
    bool operator==(const VideoOptions &) const = default;
};

/**
 * A player: a name, how far they've got, and every option they set, with
 * the game's own defaults (0x5672f0).
 */
struct Profile {
    std::u16string name;
    int difficulty = 2; ///< 1 to 3.
    bool autoAim = true;
    bool heroes = false;
    bool firstPerson = true;
    bool allMetagameMaps = false;
    int friendlyFire = 100;
    int toolTips = 0;                   ///< Off, on, or by themselves (on until known).
    std::array<uint8_t, 10> progress{}; ///< Of each campaign, how many missions are won.
    uint32_t unlocked = 0;              ///< A bit for each thing that can be.

    int music = 7; ///< Loudnesses, 0 to 10.
    int effects = 10;
    int voice = 8;
    int master = 10;
    int mixConfig = 1;
    bool hardwareEffects = true;
    bool bassManagement = false;

    std::array<bool, kControlModes> flipped{false, false, true};
    std::array<float, kControlModes> mouseSpeed{5, 5, 5};
    std::array<int, kControlModes> stickSpeed{5, 5, 5};
    std::array<std::array<std::array<ControlCode, 2>, kControlActions>, kControlModes> keys = defaultKeys();

    VideoOptions video;

    bool appearOffline = false; ///< What's set for playing with others.
    bool voiceMask = false;
    int televisionVolume = 0;
    int recordVolume = 6;
    int playVolume = 8;
    int connection = 0; ///< How fast it is, 0 to 5.
    int turnsPerSecond = 20;
    int icon = 1;
    std::string joinAddress = "127.0.0.1";
    std::array<std::string, 3> account; ///< Name, address and password; the last is never kept.
    int accountKept = 0;

    bool changed = true; ///< Since it was last saved.

    /** The keys the game comes with (0x6faca8). */
    static std::array<std::array<std::array<ControlCode, 2>, kControlActions>, kControlModes> defaultKeys();
    /** All but the name and what's been won, as at first. */
    ///@{
    void resetControls(int mode);
    void resetSound();
    void resetGame();
    ///@}

    /** As a file's text, and from one. */
    ///@{
    std::string write() const;
    Error read(const std::string &text);
    ///@}
};

/** One kind of file that's saved by name, in a folder. */
class SavedFiles {
public:
    /** Files in `folder`, which needn't be there, ending in `extension` (".profile"). */
    SavedFiles(std::filesystem::path folder, std::string extension)
        : _folder(std::move(folder)), _extension(std::move(extension)) {}
    /** One that's saved. */
    struct Entry {
        std::u16string name;
        int64_t modified = 0; ///< Unix seconds.
    };
    /** Every one, by name. */
    std::vector<Entry> list() const;
    /** Whether there's one of this name. */
    bool has(const std::u16string &name) const;
    /** Its text; null if there's none. */
    std::optional<std::string> load(const std::u16string &name) const;
    /** Saves one, over any of the name, and deletes one. */
    ///@{
    bool save(const std::u16string &name, const std::string &text) const;
    bool remove(const std::u16string &name) const;
    ///@}

private:
    std::filesystem::path pathOf(const std::u16string &name) const;
    std::filesystem::path _folder;
    std::string _extension;
};

/** UTF-16 as UTF-8, and back. */
///@{
std::string toUtf8(const std::u16string &text);
std::u16string toUtf16(const std::string &text);
///@}

} // namespace reluva::zero::swbf
