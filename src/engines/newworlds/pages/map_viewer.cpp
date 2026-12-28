// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/formats/paths.h"
#include "common/maths.h"
#include "engines/newworlds/pages/viewers.h"

#include <algorithm>
#include <cmath>

namespace reluva::newworlds {

namespace {

constexpr float kTileSize = 8192; // ground models span -4096..4096 in x and y
constexpr float kPi = 3.14159265f;
constexpr float kMaxPitch = 89.0f * kPi / 180.0f;
constexpr float kKeyTurn = 10.0f * kPi / 180.0f;

// How the ground is coloured (WorldView::colouring()): with the models' own
// textures, with the colour of each cell's terrain code (from the tile's
// layers), or textured and tinted where the grid marks a resource deposit.
constexpr int kColourings = 3;
constexpr const char *kColouringNames[kColourings] = {"models' own textures", "terrain codes", "resource deposits"};

} // namespace

MapViewer::MapViewer(System &sys, Surface &screen, const Archives &archives)
    : _sys(sys), _archives(archives), _own(std::make_unique<WorldView>(sys, screen, archives)), _view(*_own) {
}

MapViewer::MapViewer(System &sys, WorldView &view, const Archives &archives)
    : _sys(sys), _archives(archives), _view(view), _shown(true) {
}

void MapViewer::activate() {
    if (!_shown) {
        _shown = true;
        show(0);
        return;
    }
    _view.redraw();
    forgetTitle();
    updateTitle();
}

void MapViewer::show(int index) {
    _view.show(index);
    updateTitle();
}

void MapViewer::handleEvent(const Event &ev) {
    switch (ev.type) {
    case EventType::kMouseDown:
        if (ev.button == MouseButton::kLeft) {
            _dragging = true;
            _dragX = ev.mouseX;
            _dragY = ev.mouseY;
        }
        return;
    case EventType::kMouseUp:
        if (ev.button == MouseButton::kLeft)
            _dragging = false;
        return;
    case EventType::kMouseMove:
        if (_dragging) {
            float tx = 0;
            float ty = 0;
            _view.cameraTarget(tx, ty);
            _view.setFreeCamera(tx, ty, _view.yaw() + float(ev.mouseX - _dragX) * 0.01f,
                                std::clamp(_view.pitch() + float(ev.mouseY - _dragY) * 0.01f, 0.05f, kMaxPitch),
                                _view.distance());
            _dragX = ev.mouseX;
            _dragY = ev.mouseY;
        }
        return;
    case EventType::kMouseWheel:
        _view.wheelZoom(ev.wheelY);
        return;
    case EventType::kKeyDown:
        break;
    default:
        return;
    }

    const int n = int(_view.mapCount());
    float tx = 0;
    float ty = 0;
    _view.cameraTarget(tx, ty);
    float yaw = _view.yaw();
    float distance = _view.distance();
    // Moving: a tenth of the view distance, relative to the way the camera faces.
    const float step = distance * 0.1f;
    const float fx = -maths::sin(yaw);
    const float fy = maths::cos(yaw); // forward along the ground
    switch (ev.key) {
    case 'w':
        tx += fx * step, ty += fy * step;
        break;
    case 's':
        tx -= fx * step, ty -= fy * step;
        break;
    case 'a':
        tx -= fy * step, ty += fx * step;
        break;
    case 'd':
        tx += fy * step, ty -= fx * step;
        break;
    case 'q':
        yaw -= kKeyTurn;
        break;
    case 'e':
        yaw += kKeyTurn;
        break;
    case '=':
    case '+':
        distance = std::max(distance * 0.8f, kTileSize * 0.5f);
        break;
    case '-':
        distance = std::min(distance * 1.25f, 1e8f);
        break;
    case 'r':
        _view.resetCamera();
        return;
    case 't':
        _view.setTextured(!_view.textured());
        return;
    case 'g':
        _view.setColouring((_view.colouring() + 1) % kColourings);
        return;
    case 'l':
        _view.setOutlines(!_view.outlines());
        return;
    case 'o':
        _view.setScenery(!_view.scenery());
        return;
    case 'h':
        _view.setSmooth(!_view.smooth());
        return;
    case key::kRight:
        show((_view.shownMap() + 1) % n);
        return;
    case key::kLeft:
        show((_view.shownMap() + n - 1) % n);
        return;
    default:
        return;
    }
    _view.setFreeCamera(tx, ty, yaw, _view.pitch(), distance);
}

void MapViewer::update(uint64_t nowMs) {
    const unsigned drawn = _view.drawCount();
    _view.update(nowMs);
    if (_view.drawCount() != drawn)
        updateTitle();
}

void MapViewer::setTitle(const std::string &title) {
    if (title == _shownTitle)
        return;
    _shownTitle = title;
    _sys.setWindowTitle(title);
}

std::string MapViewer::title() const {
    if (_view.mapCount() == 0)
        return {};
    const int current = _view.shownMap();
    const EntryRef &ref = _view.mapEntry(size_t(current));
    std::string title = "New Worlds Maps " + std::to_string(current + 1) + "/" + std::to_string(_view.mapCount()) +
                        ": " + _archives[ref.archive]->entries()[ref.entry].name;
    if (const Level *level = levelForMap(_view.levels(), _archives[ref.archive]->entries()[ref.entry].name))
        title += " [" + level->shortName + " \"" + level->title + "\", " + std::to_string(level->maxPlayers) +
                 (level->maxPlayers == 1 ? " player" : " players") + (level->commentedOut ? ", not listed" : "") + "]";
    title += " (" + fs::toUtf8(_archives[ref.archive]->path().filename());
    if (!_view.status().empty())
        return title + "; " + _view.status() + ")";
    const GmfMap &map = _view.map();
    title += "; " + std::to_string(map.width) + " x " + std::to_string(map.height) + " blocks, " +
             std::to_string(map.tiles.size()) + " tiles, " + std::to_string(map.blocks.size()) + " blocks; drew " +
             std::to_string(_view.drawnTiles()) + " tiles, " + std::to_string(_view.drawnObjects()) + " objects, " +
             std::to_string(_view.drawnFaces()) + " faces)";
    if (!_view.scenery())
        title += " [no objects]";
    if (!_view.smooth())
        title += " [flat shading]";
    if (!_view.textured())
        title += " [untextured]";
    else
        title += std::string(" [") + kColouringNames[_view.colouring()] + "]";
    return title;
}

void MapViewer::updateTitle() {
    if (_view.mapCount() > 0)
        setTitle(title());
}

} // namespace reluva::newworlds
