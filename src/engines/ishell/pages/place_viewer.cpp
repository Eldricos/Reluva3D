// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/pages/viewers.h"

#include "common/fs.h"

#include <algorithm>
#include <system_error>

namespace reluva::ishell {

PlacePage::PlacePage(const std::filesystem::path &content) {
    std::error_code ec;
    std::vector<std::filesystem::path> scenes;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(content, ec))
        if (fs::toLower(entry.path().extension().string()) == ".scene")
            scenes.push_back(entry.path());
    std::sort(scenes.begin(), scenes.end());
    for (const std::filesystem::path &file : scenes) {
        Scene scene;
        if (scene.open(file))
            continue;
        for (const SceneNode &node : scene.nodes())
            _places.push_back({file, node.id});
    }
}

void PlacePage::select(size_t index) {
    _current = index;
    _error.clear();
    const Place &place = _places[index];
    Error err;
    if (_open != place.scene || !_panorama) {
        _panorama = std::make_unique<Panorama>();
        _open = place.scene;
        err = _panorama->open(place.scene, place.node);
    } else {
        err = _panorama->goToNode(place.node);
    }
    if (err) {
        _error = err.message;
        _panorama.reset();
    }
}

void PlacePage::handleKey(uint32_t key) {
    constexpr double kTurn = 10;
    constexpr double kZoom = 5;
    enum Angle { kPan, kTilt, kFieldOfView };
    if (key == 'h')
        _hotSpots = !_hotSpots;
    if (!_panorama)
        return;
    if (key == 'a' || key == 'd')
        _panorama->setAngle(kPan, key == 'a' ? kTurn : -kTurn, true);
    else if (key == 'w' || key == 's')
        _panorama->setAngle(kTilt, key == 'w' ? kTurn : -kTurn, true);
    else if (key == '-' || key == '+' || key == '=')
        _panorama->setAngle(kFieldOfView, key == '-' ? kZoom : -kZoom, true);
}

void PlacePage::draw(Surface &screen, uint64_t /*now*/) {
    const Place &place = _places[_current];
    std::string heading = std::to_string(_current + 1) + "/" + std::to_string(count()) + "  " +
                          place.scene.filename().string() + " node " + std::to_string(place.node);
    const Surface *view = _panorama ? _panorama->picture() : nullptr;
    if (!view) {
        drawHeading(screen, heading + ": " + (_error.empty() ? "no picture" : _error));
        return;
    }
    Surface shown = *view;
    if (_hotSpots)
        for (int y = 0; y < shown.h; y++)
            for (int x = 0; x < shown.w; x++)
                if (const int spot = _panorama->hotSpotAt(x, y)) {
                    // A colour for each number, over half of the picture's own.
                    uint8_t *pixel = shown.row(y) + ptrdiff_t(x) * 4;
                    pixel[0] = uint8_t((pixel[0] + (spot * 83) % 256) / 2);
                    pixel[1] = uint8_t((pixel[1] + (spot * 151) % 256) / 2);
                    pixel[2] = uint8_t((pixel[2] + (spot * 211) % 256) / 2);
                }
    drawPicture(screen, shown);
    heading += "  hot spots";
    for (const SceneHotSpot &spot : _panorama->hotSpots())
        heading += " " + std::to_string(spot.id);
    drawHeading(screen, heading);
    drawKeys(screen, "Left/Right: node  A/D/W/S: turn  +/-: zoom  H: hot spots");
}

} // namespace reluva::ishell
