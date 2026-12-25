// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/pages/viewers.h"

namespace reluva::testdrive {

namespace {

std::string pair(Point p) {
    return std::to_string(p.x) + "," + std::to_string(p.y);
}

} // namespace

PicturePage::PicturePage(const GameData &data) : ViewerPage(data) {
    for (size_t file = 0; file < data.pictures.size(); ++file)
        for (size_t shape = 0; shape < data.pictures[file].shapes.size(); ++shape)
            _places.push_back({file, shape});
}

size_t PicturePage::handleKey(uint32_t key, size_t shown) {
    if (key != key::kUp && key != key::kDown)
        return shown;
    const size_t files = _data.pictures.size();
    const size_t wanted = (_places[shown].file + (key == key::kDown ? 1 : files - 1)) % files;
    for (size_t i = 0; i < _places.size(); ++i)
        if (_places[i].file == wanted)
            return i;
    return shown;
}

void PicturePage::draw(Surface &screen, size_t shown, uint64_t /*now*/) {
    const GameData::Pictures &file = _data.pictures[_places[shown].file];
    const Shape &shape = file.shapes[_places[shown].shape];
    const bool placed = shape.place.x != 0 || shape.place.y != 0;
    GameScreen picture;
    picture.draw(shape, placed ? shape.place : Point(160 - shape.width / 2, 100 - shape.height / 2));
    picture.show(screen, _data);
    drawHeading(screen, shown, count(),
                file.file + " " + std::to_string(_places[shown].shape + 1) + "/" + std::to_string(file.shapes.size()) +
                    "  " + shape.name + "  " + std::to_string(shape.width) + "x" + std::to_string(shape.height) +
                    "  place " + pair(shape.place) + "  hot spot " + pair(shape.hotSpot));
    drawKeys(screen, "Left/Right: picture  Up/Down: file");
}

} // namespace reluva::testdrive
