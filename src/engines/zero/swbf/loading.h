// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/zero/formats/catalog.h"
#include "engines/zero/formats/config.h"
#include "engines/zero/interface/objects.h"
#include "engines/zero/interface/painter.h"
#include "engines/zero/media/sound_player.h"

#include <array>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace reluva::zero::swbf {

/** What the loading screen's settings, a "load" chunk, say (docs/engines/zero/games/swbf/systems/loading.md). */
struct LoadingSettings {
    /** A picture on the way from the galaxy to the map, and where in it the next one is, in its pixels. */
    struct Level {
        std::string texture;
        InterfaceRect next;
    };
    float still = 2;     ///< Seconds a picture's shown while the frame finds the next.
    float growing = 0.5; ///< Seconds the next one takes to fill the screen.
    std::array<float, 3> ambient{};
    std::array<float, 3> sun{1, 1, 1};
    std::array<float, 3> sunWay{};    ///< Which way its light goes.
    std::array<std::string, 3> frame; ///< Its lines across, those down, and its corners.
    std::string disk;
    std::vector<std::string> marks; ///< What the ring around the disk is made of.
    std::string trackDown;          ///< Sounds, by name.
    std::string trackAcross;
    std::string zoom;
    std::string arrive;
    std::string planetName; ///< Its text's key.
    std::string planet;     ///< Its model.
    std::vector<Level> levels;
};

/** Reads the settings for a map, "nab1"; without its own there are no levels. */
LoadingSettings readLoading(const ConfigItem &settings, const std::string &map);

/** Where the frame is as it finds the next picture, and how far that's grown. */
class LoadingZoom {
public:
    /** What's to be heard of a step. */
    enum class Sound : uint8_t { kNone, kDown, kAcross, kZoom, kArrive };

    LoadingZoom() = default;
    /** Where the next picture is on each, as parts of the screen, 0 to 1. */
    LoadingZoom(std::vector<InterfaceRect> places, float still, float growing);

    /** One step of the original's, 0.05 seconds or so. */
    Sound step(float seconds);

    /** The number of the picture behind, from 0. */
    size_t level() const { return _level; }
    /** Where the frame is, as parts of the screen. */
    const InterfaceRect &frame() const { return _frame; }
    /** How much of the next picture shows, 0 to 1. */
    float grown() const { return _grown; }
    /** Whether it's growing to the last one. */
    bool isEnding() const { return _ending; }
    /** Whether the last picture is all that's shown. */
    bool isOver() const { return _over; }

private:
    std::vector<InterfaceRect> _places;
    float _still = 0;
    float _growing = 0;
    size_t _level = 0;
    float _time = 0;
    InterfaceRect _frame{0, 0, 1, 1};
    float _grown = 0;
    bool _zoomed = false;
    bool _ending = false;
    bool _over = true;
};

/**
 * The screen while a map loads: from the galaxy to the map, a frame finding
 * the next picture in each and that growing to fill the screen, with the
 * planet turning in a corner.
 */
class LoadingScreen {
public:
    /** All must outlive it; `map` is "nab1". */
    LoadingScreen(gfx::Renderer3D &renderer, SoundPlayer &sounds, const Catalog &catalog, const std::string &map,
                  const std::function<std::u16string(const std::string &)> &localize);

    /** Moves it on, some 20 times a second however often it's called. */
    void update(float seconds);
    /** Goes straight to all it has shown at the end, in silence. */
    void arrive();
    /** Draws a frame. */
    Error draw();
    /** Whether it has shown all it has: a map that has loaded sooner waits for it. */
    bool isOver() const { return _zoom.isOver(); }

private:
    // A part of the ring: it lights as the turn comes to it, and fades.
    struct Mark {
        InterfaceImage *image = nullptr;
        float light = 0;
    };
    void addCorner(const std::function<std::u16string(const std::string &)> &localize);
    InterfaceImage &addImage(const std::string &texture, float scale);
    std::array<float, 2> sizeOf(const std::string &texture) const;
    void step(float seconds);
    void turnRing(float seconds);
    void drawFrame(const InterfaceRect &rect, float alpha);

    gfx::Renderer3D &_renderer;
    SoundPlayer &_sounds;
    const Catalog &_catalog;
    size_t _file;
    LoadingSettings _settings;
    LoadingZoom _zoom;
    Assets _assets;
    InterfaceFonts _fonts;
    InterfacePainter _painter;
    InterfaceAnchor _corner;
    InterfaceAnchor _heading;
    std::array<InterfaceImage *, 2> _disks{};
    InterfaceModel *_planet = nullptr;
    std::vector<Mark> _marks;
    size_t _mark = 0;
    float _turn = 0; // to the next mark, 0 to 1
    float _waiting = 0;
    std::mt19937 _random;
};

} // namespace reluva::zero::swbf
