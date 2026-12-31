// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's pages in 3D: the models and the landscapes.

#include "engines/gamepp/pages/viewers.h"

#include "common/maths.h"
#include "common/text.h"
#include "graphics/font.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr uint64_t kFrameMs = 33; // the rate isn't in the file; 30 a second looks right *(guessed)*
constexpr int kInfoY = 3 * (font::kLineHeight + 2);
constexpr int kInfoLine = font::kLineHeight + 2;

void plot(Surface &screen, int x, int y, Color c) {
    if (x < 0 || y < 0 || x >= screen.w || y >= screen.h)
        return;
    uint8_t *p = screen.row(y) + ptrdiff_t(x) * 4;
    p[0] = c.r, p[1] = c.g, p[2] = c.b;
}

void drawLine(Surface &screen, const soft3d::ScreenVertex &a, const soft3d::ScreenVertex &b, Color c) {
    const float longest = std::max(std::abs(b.x - a.x), std::abs(b.y - a.y));
    const int steps = int(std::clamp(longest, 1.0f, 4000.0f));
    for (int i = 0; i <= steps; ++i) {
        const float t = float(i) / float(steps);
        plot(screen, int(a.x + (b.x - a.x) * t), int(a.y + (b.y - a.y) * t), c);
    }
}

// The whole number of cells across a map, `cells` over [least, most], that a place is in; -1 outside.
int cellAt(float place, float least, float most, uint32_t cells) {
    if (most <= least || place < least || place >= most)
        return -1;
    return int((place - least) / (most - least) * float(cells));
}

} // namespace

void OrbitView::reset(const Extent &extent, float yaw, float pitch) {
    _extent = extent;
    _yaw = yaw;
    _pitch = pitch;
    _distance = extent.radius * 2.6f;
}

void OrbitView::handle(const Event &ev) {
    if (ev.type == EventType::kMouseWheel) {
        _distance =
            std::clamp(_distance * maths::pow(0.9f, float(ev.wheelY)), _extent.radius * 0.1f, _extent.radius * 20);
    } else if (ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
        _dragging = ev.type == EventType::kMouseDown;
    } else if (ev.type == EventType::kMouseMove && _dragging) {
        _yaw -= float(ev.mouseX - _lastX) * 0.01f;
        _pitch = std::clamp(_pitch + float(ev.mouseY - _lastY) * 0.01f, -1.5f, 1.5f);
    }
    if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown) {
        _lastX = ev.mouseX;
        _lastY = ev.mouseY;
    }
}

soft3d::OrbitCamera OrbitView::camera() const {
    return {_extent.centre, _yaw, _pitch, _distance, kScreenW, kScreenH};
}

ModelPage::ModelPage(ViewerContext &ctx) : Page(ctx, "Model", ctx.files.withExtension(".rto")), _textures(ctx.files) {
    std::vector<uint8_t> data;
    Animation animation;
    for (const std::string &name : ctx.files.withExtension(".rta"))
        if (!read(name, data) && !readAnimation(data, animation) && !animation.frames.empty())
            _animations.emplace_back(name, animation.frames.front().size());
}

Error ModelPage::open(const std::string &name) {
    std::vector<uint8_t> data;
    if (Error err = read(name, data))
        return err;
    if (Error err = readModel(data, _model))
        return err;
    _fitting.clear();
    for (size_t i = 0; i < _animations.size(); ++i)
        if (_animations[i].second == _model.joints.size() && _model.joints.size() > 1)
            _fitting.push_back(i);
    _picked = 0;
    _animation = {};
    _view.reset(extentOf(_model, poseOf(_model, {})), 0.6f, 0.35f);
    return Error::success();
}

void ModelPage::pick(int step) {
    const size_t n = _fitting.size() + 1;
    _picked = (_picked + n + size_t(step)) % n;
    _animation = {};
    _frame = 0;
    std::vector<uint8_t> data;
    if (_picked && (read(_animations[_fitting[_picked - 1]].first, data) || readAnimation(data, _animation)))
        _picked = 0;
    // Animations have models stand elsewhere than at rest.
    const std::vector<JointPose> first =
        _animation.frames.empty() ? poseOf(_model, {}) : poseOf(_model, _animation.frames.front());
    _view.moveTo(extentOf(_model, first).centre);
}

void ModelPage::handle(const Event &ev) {
    _view.handle(ev);
    if (ev.type != EventType::kKeyDown)
        return;
    if (ev.key == 'v')
        pick(1);
    else if (ev.key == 'c')
        pick(-1);
    else if (ev.key == 'b')
        _joints = !_joints;
    else if (ev.key == ' ')
        _stopped = !_stopped;
}

std::string ModelPage::help() const {
    return std::string(_fitting.empty() ? "" : "C/V: animation   Space: stop   ") +
           "B: joints   drag, wheel: turn, zoom";
}

void ModelPage::drawJoints(const soft3d::OrbitCamera &camera, std::span<const JointPose> pose) {
    for (size_t j = 0; j < pose.size(); ++j) {
        const soft3d::ViewVertex at = camera.toView(toView(pose[j].place));
        const soft3d::ViewVertex from = camera.toView(toView(pose[_model.joints[j].parent % pose.size()].place));
        if (at.z < camera.nearZ || from.z < camera.nearZ)
            continue;
        const soft3d::ScreenVertex p = camera.project(at);
        drawLine(_ctx.screen, camera.project(from), p, {255, 220, 90});
        text(int(p.x) + 3, int(p.y) - 4, _model.joints[j].name, {255, 220, 90});
    }
}

void ModelPage::draw(uint64_t nowMs) {
    if (!_animation.frames.empty() && !_stopped && nowMs - _frameMs >= kFrameMs) {
        _frame = (_frame + 1) % _animation.frames.size();
        _frameMs = nowMs;
    }
    const std::vector<JointPose> pose =
        _animation.frames.empty() ? poseOf(_model, {}) : poseOf(_model, _animation.frames[_frame]);
    const soft3d::OrbitCamera camera = _view.camera();
    const size_t triangles = drawModel(_ctx.screen, camera, _model, pose, _textures);
    if (_joints)
        drawJoints(camera, pose);
    int y = kInfoY;
    text(8, y,
         text::format("version %u: %zu of %zu parts drawn, %zu triangles, %zu joints, %zu mounts", _model.version,
                      drawnParts(_model).size(), _model.parts.size(), triangles, _model.joints.size(),
                      _model.mounts.size()));
    if (_picked)
        text(8, y += kInfoLine,
             text::format("%zu of %zu: %s, frame %zu of %zu", _picked, _fitting.size(),
                          fileName(_animations[_fitting[_picked - 1]].first).c_str(), _frame + 1,
                          _animation.frames.size()));
    else if (!_fitting.empty())
        text(8, y += kInfoLine, text::format("%zu animations have as many joints", _fitting.size()));
}

LandscapePage::LandscapePage(ViewerContext &ctx) : Page(ctx, "Landscape", ctx.files.withExtension(".hmp")) {
}

Error LandscapePage::open(const std::string &name) {
    std::vector<uint8_t> data;
    if (Error err = read(name, data))
        return err;
    if (Error err = readHeightMap(data, _heights))
        return err;
    _notes.clear();
    _grades = {};
    _visible = {};
    _regions = {};
    // The others are beside it: named as it is, but for the passability map.
    const std::string stem = name.substr(0, name.rfind('.'));
    const auto beside = [&](const std::string &file, const char *what, auto readMap, auto &map) {
        Error err = read(file, data);
        if (!err)
            err = readMap(data, map);
        if (err) {
            map = {};
            _notes.push_back(std::string("no ") + what);
        }
    };
    beside(stem + ".gmp", "grade map", readGradeMap, _grades);
    beside(stem + ".vmp", "visible map", readVisibleMap, _visible);
    std::string regions;
    for (const RpkArchive::Entry &e : _ctx.files.main().entries())
        if (folderOf(e.name) == folderOf(name) && text::toLower(e.name).ends_with(".foc"))
            regions = e.name;
    beside(regions, "passability map", readPassabilityMap, _regions);

    _cell = {int(_visible.width / 2), int(_visible.depth / 2)};
    const soft3d::Vec low = toView(_heights.bounds.least);
    const soft3d::Vec high = toView(_heights.bounds.most);
    _view.reset({(low + high) * 0.5f, (high.x - low.x) * 0.55f}, 0.5f, 0.8f);
    colour();
    return Error::success();
}

void LandscapePage::colour() {
    _colours.assign(_heights.heights.size(), Color{120, 120, 120});
    std::vector<bool> seen(_visible.views.size());
    if (_shown == Shown::kVisible && !seen.empty()) {
        const int half = int(_visible.size / 2);
        for (const VisibleMap::Run &run : _visible.view(uint32_t(_cell[1]) * _visible.width + uint32_t(_cell[0])))
            for (int i = 0; i < run.count; ++i) {
                const int x = _cell[0] - half + run.first + i;
                const int z = _cell[1] - half + run.row;
                if (x >= 0 && z >= 0 && x < int(_visible.width) && z < int(_visible.depth))
                    seen[size_t(z) * _visible.width + size_t(x)] = true;
            }
    }
    const MapBounds &b = _heights.bounds;
    for (uint32_t z = 0; z < _heights.depth; ++z)
        for (uint32_t x = 0; x < _heights.width; ++x) {
            const size_t i = size_t(z) * _heights.width + x;
            const float atX = b.least[0] + (b.most[0] - b.least[0]) * float(x) / float(_heights.width);
            const float atZ = b.least[2] + (b.most[2] - b.least[2]) * float(z) / float(_heights.depth);
            Color &c = _colours[i];
            switch (_shown) {
            case Shown::kHeight: {
                const uint8_t h = uint8_t(_heights.heights[i] >> 8);
                c = {uint8_t(70 + h * 180 / 255), uint8_t(110 + h * 110 / 255), uint8_t(70 + h * 90 / 255)};
                break;
            }
            case Shown::kGrade:
                // Redder the steeper; the rest by which way is down.
                if (i < _grades.grades.size()) {
                    const GradeMap::Grade g = _grades.grades[i];
                    const uint8_t way = uint8_t(g.downhill >> 8);
                    c = {uint8_t(255 - std::min<int>(255, g.up / 65)), uint8_t(way < 128 ? way * 2 : 510 - way * 2),
                         uint8_t(128 + way / 2)};
                }
                break;
            case Shown::kRegions: {
                const int rx = int((atX - _regions.least[0]) / PassabilityMap::kCellSize);
                const int rz = int((atZ - _regions.least[1]) / PassabilityMap::kCellSize);
                if (rx < 0 || rz < 0 || rx >= int(PassabilityMap::kSize) || rz >= int(PassabilityMap::kSize) ||
                    _regions.cells.empty())
                    break;
                const uint16_t region = _regions.cells[size_t(rz) * PassabilityMap::kSize + size_t(rx)];
                static constexpr std::array<Color, 10> kKinds = {{{40, 40, 40},
                                                                  {200, 90, 60},
                                                                  {110, 190, 90},
                                                                  {60, 120, 220},
                                                                  {190, 90, 200},
                                                                  {230, 210, 90},
                                                                  {230, 150, 60},
                                                                  {90, 210, 210},
                                                                  {240, 240, 240},
                                                                  {150, 110, 80}}};
                c = kKinds[std::min<size_t>(_regions.regions[region].kind, kKinds.size() - 1)];
                // Neighbours told apart.
                if (region % 2)
                    c = {uint8_t(c.r * 4 / 5), uint8_t(c.g * 4 / 5), uint8_t(c.b * 4 / 5)};
                break;
            }
            case Shown::kVisible: {
                const int vx = cellAt(atX, _visible.least[0], _visible.most[0], _visible.width);
                const int vz = cellAt(atZ, _visible.least[1], _visible.most[1], _visible.depth);
                if (vx == _cell[0] && vz == _cell[1])
                    c = {255, 120, 90};
                else if (vx >= 0 && vz >= 0 && seen[size_t(vz) * _visible.width + size_t(vx)])
                    c = {240, 220, 110};
                break;
            }
            }
        }
}

void LandscapePage::handle(const Event &ev) {
    _view.handle(ev);
    if (ev.type != EventType::kKeyDown)
        return;
    if (ev.key == 'm')
        _shown = Shown((int(_shown) + 1) % 4);
    else if (ev.key == 'a' || ev.key == 'd')
        _cell[0] = std::clamp(_cell[0] + (ev.key == 'd' ? 1 : -1), 0, std::max(0, int(_visible.width) - 1));
    else if (ev.key == 'w' || ev.key == 's')
        _cell[1] = std::clamp(_cell[1] + (ev.key == 'w' ? 1 : -1), 0, std::max(0, int(_visible.depth) - 1));
    else
        return;
    colour();
}

void LandscapePage::draw(uint64_t) {
    drawGround(_ctx.screen, _view.camera(), _heights, _colours);
    static constexpr std::array<const char *, 4> kNames = {"the heights", "the grade map: steep red, by the way down",
                                                           "the passability map: by the kinds of its regions",
                                                           "the visible map: what's seen from the red cell"};
    const MapBounds &b = _heights.bounds;
    int y = kInfoY;
    text(8, y,
         text::format("%u x %u points over %.0f by %.0f, %.1f high; coloured by %s", _heights.width, _heights.depth,
                      double(b.most[0] - b.least[0]), double(b.most[2] - b.least[2]), double(b.most[1] - b.least[1]),
                      kNames[size_t(_shown)]));
    text(8, y += kInfoLine,
         text::format("%zu regions; views of %u cells from each of %u x %u", _regions.regions.size(), _visible.size,
                      _visible.width, _visible.depth));
    for (const std::string &note : _notes)
        text(8, y += kInfoLine, note, {255, 180, 120});
}

} // namespace reluva::gamepp
