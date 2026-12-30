// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/strata/content/palette.h"

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::strata {

/**
 * A picture for walls, floors, ceilings or the sky, in palette indices,
 * column by column (pixel (x, y) is at x * height + y). Its sides are
 * powers of two, so the renderer can wrap them with masks.
 */
struct Texture {
    std::string name; // upper case
    int width = 0;
    int height = 0;
    int heightShift = 0;                      // log2(height)
    std::vector<std::vector<uint8_t>> frames; // more than one for an animated texture
    int frameTicks = 8;                       // game ticks (1/60 s) each frame of an animation shows
    bool masked = false;                      // has kTransparent pixels: a grate or a window
    bool missing = false;                     // a name no texture has, shown as a warning pattern
    bool builtIn = true;                      // Strata's own, not the project's

    /** The pixels shown at game tick `tick`. */
    const uint8_t *pixels(uint32_t tick) const {
        return frames.size() == 1 ? frames[0].data() : frames[(tick / uint32_t(frameTicks)) % frames.size()].data();
    }
};

/** The name of the texture that makes a ceiling the sky, whatever the map's sky is. */
constexpr const char *kSkyTexture = "SKY";
/** A project's file of textures painted by Strata, and its textures' settings. */
constexpr const char *kTexturesFile = "textures.ini";
/** The most frames an animated texture has. */
constexpr int kMaxTextureFrames = 64;

/** What a texture is mostly for, for sorting them in the editor. */
enum class TextureUse { kWall, kFlat, kSky };

/**
 * Every texture a project's maps can use, by name and by index: Strata's
 * built-in ones, replaced or added to by pictures in the project's
 * textures/ folder.
 */
class TextureSet {
public:
    /** The built-in textures, painted for `palette`. */
    explicit TextureSet(const Palette &palette);

    /**
     * Adds (or replaces built-in textures with) every PNG, TGA or BMP in
     * `dir`, each named after its file, its colours brought to the
     * palette; NAME_1, NAME_2 and on are the frames of one texture,
     * NAME. A picture whose sides aren't powers of two is resized to
     * the nearest that are. Pictures that can't be read are left out,
     * each with a line in `warnings`.
     */
    void loadFolder(const std::filesystem::path &dir, std::vector<std::string> &warnings);
    /**
     * Reads a project's textures.ini: textures painted as Strata paints
     * its own, by settings, and the speed and use of those there are.
     * What it can't use gets a line in `warnings`, naming its line.
     */
    void loadSettings(const std::filesystem::path &file, std::vector<std::string> &warnings);

    /** The index of a texture by name, in any case; kNone if there's none. */
    int find(std::string_view name) const;
    /**
     * find(), but a name no texture has gets one of its own, drawn as a
     * warning pattern, so a map with it still plays and is saved with it.
     * "-" and an empty name are kNone.
     */
    int findOrAdd(std::string_view name);
    /** The texture at an index found. */
    const Texture &operator[](int index) const { return _textures[size_t(index)]; }
    /** How many textures there are. */
    int size() const { return int(_textures.size()); }
    /** A texture's name, or "-" for kNone. */
    const std::string &name(int index) const;
    /** What a texture is mostly for. */
    TextureUse use(int index) const;
    /** The index of the sky marker texture. */
    int sky() const { return _sky; }

private:
    void add(Texture t, TextureUse use);

    const Palette &_palette;
    std::vector<Texture> _textures;
    std::vector<TextureUse> _uses;
    std::map<std::string, int> _byName;
    int _sky = -1;
};

} // namespace reluva::strata
