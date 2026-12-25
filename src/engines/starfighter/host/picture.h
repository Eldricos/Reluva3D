// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva {
struct GameOption;
}

namespace reluva::x86 {
class Cpu;
class DirectX;
class Win32Process;
} // namespace reluva::x86

namespace reluva::starfighter {

/** A picture's size in pixels. */
struct DisplaySize {
    int width = 640;
    int height = 480;
    bool operator==(const DisplaySize &) const = default;
};

/**
 * The size of the game's picture, and what has to change in the game for it
 * (docs/engines/starfighter/systems/graphics.md): the display modes it's
 * offered, menus and movies as large, the world across a screen wider than
 * 4:3, and more pixels drawn than shown, to smooth it.
 */
struct Picture {
    DisplaySize shown;
    int samples = 1; // drawn for each pixel shown, both across and down

    /** As the player has set it (options()); as the game's own, where they haven't. */
    static Picture chosen(const std::map<std::string, std::string> &settings);
    /** Its settings in the launcher. */
    static std::vector<GameOption> options();

    /** The size missions are drawn at. */
    DisplaySize drawn() const { return {shown.width * samples, shown.height * samples}; }
    /** The size of the menus and movies: 4:3, as tall as what's shown. */
    DisplaySize menus() const;
    /** Whether it's wider than 4:3. */
    bool wide() const { return shown.width > menus().width; }

    /** Has DirectX list these sizes, and fill the sides of a wide one. */
    void offer(x86::DirectX &directX) const;
    /**
     * Changes a library of the game's, if it's one that has a part in this;
     * for each library once it's loaded, before it runs.
     * @return False if it isn't the release's: it's left as it is, or for a part.
     */
    bool adapt(x86::Win32Process &process, const std::string &name, uint32_t base) const;
    /**
     * A frame the game drew, 0xAARRGGBB, made the size shown, if it's
     * missions': each pixel the average of its samples.
     */
    void average(std::vector<uint32_t> &pixels, int &width, int &height) const;

private:
    bool resizeMenus(x86::Win32Process &process, uint32_t base) const;
    bool widenWorld(x86::Win32Process &process, uint32_t base) const;
    bool placeViews(x86::Win32Process &process, uint32_t base) const;
};

} // namespace reluva::starfighter
