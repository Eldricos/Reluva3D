// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "graphics/gfx3d.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::legochess {

/** A .loc: a set of texture pages and the pictures packed on them (docs/engines/legochess/formats/loc.md). */
struct TextureList {
    struct Page {
        /** The colour left out where a surface asks for it (FaceSurface::kColorKey). */
        std::optional<std::array<uint8_t, 3>> key;
        uint32_t alphaPicture = 0; // the number of the picture that says how solid the page is, or 0
    };
    struct Tile {
        uint16_t page = 0;
        uint8_t x = 0;
        uint8_t y = 0;
        uint16_t width = 0; // 1 to 256, as the height
        uint16_t height = 0;
    };

    uint32_t base = 0; // the first page's number, as surfaces have it (FaceSurface::texture)
    std::string name;
    std::vector<Page> pages;
    std::vector<Tile> tiles;

    /** Reads the file. */
    Error parse(const std::vector<uint8_t> &data);
    /** The name of a picture of the set, a page's or an alpha one: "cut0003.BMP". */
    std::string pictureName(uint32_t number) const;
};

/** A .cam: where the camera is in each frame of a capture (docs/engines/legochess/formats/cut.md). */
struct CameraPath {
    struct Frame {
        float lens = 0;   // how far in front of the eye a picture 640 across would be, in its pixels
        int32_t roll = 0; // 65536 to a turn
        gfx::Vec3 eye{};
        gfx::Vec3 target{};
    };
    std::vector<Frame> frames;

    /** Reads the file. */
    Error parse(const std::vector<uint8_t> &data);
};

/** A capture's .sfx: what its sounds do in each frame (docs/engines/legochess/formats/cut.md). */
struct SoundCues {
    /** What a frame does to the sound it names. */
    enum class Action : uint8_t { kNone, kStop, kPlay, kLoop, kVolume };
    struct Cue {
        uint8_t sound = 0; // its number in the capture's SoundNames
        Action action = Action::kNone;
        uint8_t volume = 0;
    };
    std::vector<Cue> frames;

    /** Reads the file. */
    Error parse(const std::vector<uint8_t> &data);
};

/** A capture's SFX.Pal: its sounds' names, by number (docs/engines/legochess/formats/cut.md). */
struct SoundNames {
    struct Sound {
        uint32_t number = 0;
        std::string name;
        /** The folder of the game's `sounds` it's in, by its number: "Ambient/", "dw/", "hb/" or none. */
        const char *folder() const;
    };
    std::vector<Sound> sounds;

    /** Reads the file. */
    Error parse(const std::vector<uint8_t> &data);
    /** The sound of that number, or null. */
    const Sound *find(uint32_t number) const;
};

/** An .obj: the names of a scene's models, one to a line. */
std::vector<std::string> parseObjectList(const std::vector<uint8_t> &data);

} // namespace reluva::legochess
