// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages seen from above: the levels' maps, and the paths of
// the .vue files.

#include "common/events.h"
#include "engines/jedi/formats/level.h"
#include "engines/jedi/formats/model.h"
#include "engines/jedi/formats/objects.h"
#include "engines/jedi/pages/pages.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::jedi {

namespace {

constexpr Color kSolid = {130, 220, 130};
constexpr Color kOpen = {90, 110, 90};
constexpr Color kElsewhere = {58, 58, 68}; // on another layer
constexpr Color kEnds = {255, 255, 255};

/** Fits what is at places in the game's units into the page, north up. */
class MapView {
public:
    void add(double x, double z) {
        _left = std::min(_left, x);
        _right = std::max(_right, x);
        _low = std::min(_low, z);
        _high = std::max(_high, z);
    }

    double x(double at) const { return kViewerW / 2.0 + (at - (_left + _right) / 2) * scale(); }
    double y(double at) const { return (kViewerH - 14) / 2.0 - (at - (_low + _high) / 2) * scale(); }

private:
    double scale() const {
        constexpr double kMargin = 16;
        return std::min((kViewerW - kMargin) / std::max(_right - _left, 1.0),
                        (kViewerH - 14 - kMargin) / std::max(_high - _low, 1.0));
    }

    double _left = 1e9;
    double _right = -1e9;
    double _low = 1e9;
    double _high = -1e9;
};

// Each kind of object's colour on the map.
Color objectColor(const std::string &kind) {
    static const std::map<std::string, Color> kColors = {
        {"SPRITE", {255, 120, 90}}, {"FRAME", {120, 170, 255}},  {"3D", {255, 220, 90}},
        {"SOUND", {120, 230, 230}}, {"SPIRIT", {255, 130, 255}}, {"SAFE", {255, 255, 255}},
    };
    const auto it = kColors.find(kind);
    return it == kColors.end() ? Color{160, 160, 160} : it->second;
}

/** The .lev files, with what their .o places in them: all of it, or a layer at a time. */
class LevelPage : public FilePage {
public:
    explicit LevelPage(const ViewerData &data) : FilePage(data, data.filesOf({"lev"})) {}

    const char *name() const override { return "Levels"; }
    const char *keys() const override { return "Left/Right, Up/Down: layer, O: objects"; }

protected:
    Error load(const std::vector<uint8_t> &bytes) override {
        _layer = 0;
        _objects = {};
        if (Error err = parseLevel(bytes, _level))
            return err;
        std::set<int> layers;
        for (const Level::Sector &s : _level.sectors)
            layers.insert(s.layer);
        _layers.assign(layers.begin(), layers.end());
        std::vector<uint8_t> objects;
        if (Error err = data().files.read(file().name.substr(0, file().name.rfind('.')) + ".O", objects))
            return err;
        return parseObjects(objects, _objects);
    }

    bool handleOther(uint32_t pressed) override {
        // 0 is all of them.
        if (pressed == key::kUp || pressed == key::kDown)
            step(_layer, _layers.size() + 1, pressed == key::kUp);
        else if (pressed == 'o')
            _showObjects = !_showObjects;
        else
            return false;
        return true;
    }

    void drawFile(Surface &screen) override {
        MapView view;
        for (const Level::Sector &s : _level.sectors)
            for (const Level::Vertex &v : s.vertices)
                view.add(toDouble(v.x), toDouble(v.z));
        // What is on the layer goes over the rest.
        for (const bool onLayer : {false, true})
            for (const Level::Sector &s : _level.sectors) {
                if ((_layer == 0 || s.layer == _layers[_layer - 1]) != onLayer)
                    continue;
                for (const Level::Wall &wall : s.walls) {
                    const Level::Vertex &a = s.vertices[size_t(wall.left)];
                    const Level::Vertex &b = s.vertices[size_t(wall.right)];
                    drawLine(screen, view.x(toDouble(a.x)), view.y(toDouble(a.z)), view.x(toDouble(b.x)),
                             view.y(toDouble(b.z)),
                             !onLayer            ? kElsewhere
                             : wall.adjoin == -1 ? kSolid
                                                 : kOpen);
                }
            }
        if (_showObjects)
            for (const LevelObjects::Object &o : _objects.objects)
                fillRect(screen, int(view.x(toDouble(o.x))) - 1, int(view.y(toDouble(o.z))) - 1, 3, 3,
                         objectColor(o.kind));
    }

    std::string more() const override {
        return ", " + std::to_string(_objects.objects.size()) + " objects, " +
               (_layer == 0 ? "all " + std::to_string(_layers.size()) + " layers"
                            : "layer " + std::to_string(_layers[_layer - 1]));
    }

private:
    Level _level;
    LevelObjects _objects;
    std::vector<int> _layers;
    size_t _layer = 0; // 1 more than its place in _layers; 0 for all
    bool _showObjects = true;
};

/** The .vue files: the way each thing in them goes, its end marked. */
class PathPage : public FilePage {
public:
    explicit PathPage(const ViewerData &data) : FilePage(data, data.filesOf({"vue"})) {}

    const char *name() const override { return "Paths"; }
    const char *keys() const override { return "Left/Right"; }

protected:
    Error load(const std::vector<uint8_t> &bytes) override { return parseVue(bytes, _vue); }

    void drawFile(Surface &screen) override {
        static const Color kColors[] = {{255, 170, 90},  {120, 200, 255}, {150, 230, 130},
                                        {240, 140, 240}, {240, 240, 120}, {160, 160, 255}};
        MapView view;
        std::map<std::string, std::vector<const Vue::Transform *>> paths;
        for (const Vue::Transform &t : _vue.transforms) {
            paths[t.name].push_back(&t);
            view.add(toDouble(t.place[0]), toDouble(t.place[1]));
        }
        size_t color = 0;
        for (const auto &[name, path] : paths) {
            for (size_t i = 1; i < path.size(); ++i)
                drawLine(screen, view.x(toDouble(path[i - 1]->place[0])), view.y(toDouble(path[i - 1]->place[1])),
                         view.x(toDouble(path[i]->place[0])), view.y(toDouble(path[i]->place[1])),
                         kColors[color % std::size(kColors)]);
            const Vue::Transform &last = *path.back();
            fillRect(screen, int(view.x(toDouble(last.place[0]))) - 2, int(view.y(toDouble(last.place[1]))) - 2, 5, 5,
                     kEnds);
            ++color;
        }
    }

private:
    Vue _vue;
};

} // namespace

std::unique_ptr<Page> makeLevelPage(const ViewerData &data) {
    return std::make_unique<LevelPage>(data);
}
std::unique_ptr<Page> makePathPage(const ViewerData &data) {
    return std::make_unique<PathPage>(data);
}

} // namespace reluva::jedi
