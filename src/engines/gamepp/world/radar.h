// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/scene/scene.h"
#include "engines/gamepp/snapshot.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reluva::gamepp {

class UnitRegister;
struct HeightMap;

/**
 * A mission's radar: a picture of the landscape, darkened where the player
 * hasn't been, with the units on it and what the camera sees
 * (docs/engines/gamepp/systems/radar.md).
 */
class Radar {
public:
    using Place = std::array<float, 3>;
    /** Left, top, right and bottom, in the stage's units. */
    using Rect = std::array<int32_t, 4>;

    struct Settings {
        SceneColour chosen{}; ///< Of the units that are selected.
        Rect frame{};
        Rect whole{};
        std::array<float, 2> units{1, 1}; ///< Of the landscape to one of the stage's, across and down.
        float dotSize = 0;                ///< Of a dot whose own size is 1.
        int32_t stage = 0;
        void keep(Snapshot &s) { s(chosen, frame, whole, units, dotSize, stage); }
    };
    struct Dot {
        Place place{};
        SceneColour colour{};
        float size = 0;
        bool shown = false;
        bool chosen = false;
        bool flashes = false; ///< In the pointer's colour, for now.
        void keep(Snapshot &s) { s(place, colour, size, shown, chosen, flashes); }
    };
    /** Where the radar looks. */
    struct View {
        Place centre{};
        float depth = 0;
        float scale = 1; ///< Larger shows more.
        bool shown = false;
        void keep(Snapshot &s) { s(centre, depth, scale, shown); }
    };

    /** @param units Outlives this. */
    explicit Radar(UnitRegister &units) : _units(units) {}

    void start(const Settings &settings);
    void add(const Dot &dot);
    /** Puts the dots in their places; those added from now on are the next ones. */
    void process(const View &view);

    /** Where a place is, from the top left of the frame, with the radar over `centre`; and the other way. */
    ///@{
    std::array<int32_t, 2> pointOf(const Place &place, const Place &centre, float scale) const;
    Place placeOf(const std::array<int32_t, 2> &point, const Place &centre, float scale) const;
    ///@}
    /** What part of the landscape's picture is shown from now on: left, top, right, bottom. */
    std::array<float, 4> look(const Place &centre, float scale);

    void setPicture(std::string texture) { _picture = std::move(texture); }
    void setRect(const Rect &rect) { _rect = rect; }
    void show(bool is) { _shown = is; }
    void showUnknown(bool is) { _fog = is; }
    void showCamera(bool is) { _camera = is; }
    /** All but the picture of what's unknown, which is made again. */
    void keep(Snapshot &s) {
        s(_settings, _started, _processed, _view, _rect, _part, _picture, _cameraPicture, _cameraStage, _shown, _fog,
          _camera, _dots, _placed);
    }
    void setCamera(int32_t stage, std::string texture) {
        _cameraStage = stage;
        _cameraPicture = std::move(texture);
    }

    /** Puts it on its stage. @param ground nullptr for none. */
    void draw(Scene &scene, const HeightMap *ground);

private:
    struct Placed {
        float x = 0;
        float y = 0;
        float size = 0;
        SceneColour colour{};
        void keep(Snapshot &s) { s(x, y, size, colour); }
    };

    Place middleOf(const Place &centre, float scale) const;
    SceneBatch square(const std::array<float, 4> &rect, const std::array<float, 4> &part, float depth) const;
    SceneBatch unknown();
    SceneBatch seen(const Scene &scene, const HeightMap *ground) const;

    UnitRegister &_units;
    Settings _settings;
    bool _started = false;
    bool _processed = true;
    View _view;
    Rect _rect{};
    std::array<float, 4> _part{0, 0, 1, 1};
    std::string _picture;
    std::string _cameraPicture;
    int32_t _cameraStage = 0;
    bool _shown = false;
    bool _fog = false;
    bool _camera = false;
    std::vector<Dot> _dots;
    std::vector<Placed> _placed;
    std::vector<uint8_t> _known; ///< What `_fogPicture` was made of.
    std::shared_ptr<const image::Image> _fogPicture;
};

} // namespace reluva::gamepp
