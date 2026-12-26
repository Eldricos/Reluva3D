// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of the game's definitions: the object definitions,
// their includes read, and the maps, their objects placed.

#include "common/events.h"
#include "common/text.h"
#include "engines/stlegacy/formats/sol.h"
#include "engines/stlegacy/pages/pages.h"

#include <algorithm>
#include <memory>
#include <set>
#include <string>

namespace reluva::stlegacy {

namespace {

constexpr Color kBackground = {32, 34, 44};
constexpr Color kText = {220, 220, 220};
constexpr Color kDim = {150, 150, 160};
constexpr Color kHead = {255, 220, 120};
constexpr int kGap = 8;
constexpr int kLine = 12;
// The lines of text that fit above the status line.
constexpr int kRows = (kViewerH - kStatusH - 2 * kGap) / kLine;

// A value as shown on one line: its line breaks and CR as spaces.
std::string oneLine(std::string_view s) {
    std::string out(s);
    std::replace_if(out.begin(), out.end(), [](char c) { return c == '\r' || c == '\n' || c == '\t'; }, ' ');
    return out;
}

/**
 * Every object definition by name, as the program reads one: from db.pak
 * when it's used, with what it includes, the first of each key kept; P
 * reads the loose files alone. Up/Down scroll.
 */
class OdfPage : public ListPage {
public:
    explicit OdfPage(const ViewerData &data) : _data(data), _loose(data.files) {
        _loose.setUsesPak(false);
        std::set<std::string> seen;
        const auto add = [&](std::string_view name) {
            if (seen.insert(text::toLower(name)).second)
                _names.emplace_back(name);
        };
        if (const Pak *pak = data.files.pak())
            for (const PakEntry &e : pak->entries())
                if (text::hasSuffixIgnoreCase(e.name, ".odf"))
                    add(e.name);
        for (const std::string &f : data.filesEnding(".odf"))
            add(leafName(f));
        std::stable_sort(_names.begin(), _names.end(), [](const std::string &a, const std::string &b) {
            return text::toLower(a) < text::toLower(b);
        });
    }

    const char *name() const override { return "ODFs"; }
    size_t count() const override { return _names.size(); }
    const char *keys() const override { return "Left/Right, Up/Down: scroll, P: db.pak or the loose files"; }

    bool handleKey(uint32_t pressed) override {
        if (stepKey(pressed))
            return true;
        load();
        if (pressed == 'p') {
            _fromLoose = !_fromLoose;
            _loaded = false;
            _top = 0;
        } else if (pressed == key::kDown)
            _top = std::min(_top + kRows / 2, _lines.size() > size_t(kRows) ? _lines.size() - size_t(kRows) : 0);
        else if (pressed == key::kUp)
            _top = _top > size_t(kRows / 2) ? _top - size_t(kRows / 2) : 0;
        else
            return false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        std::string line = place(_names[_index]);
        load();
        if (!_error.empty())
            return finish(screen, line + "  " + _error, false);
        int y = kGap;
        for (size_t i = _top; i < _lines.size() && y + kLine <= kViewerH - kStatusH; ++i, y += kLine)
            drawLabel(screen, kGap, y, _lines[i].first, _lines[i].second);
        line += text::format("  %s, %zu records from %zu files", _object.fromPak ? "from db.pak" : "loose",
                             _object.table.records().size(), _object.files.size());
        if (!_object.missing.empty())
            line += text::format(", %zu includes not found", _object.missing.size());
        if (!_object.cycles.empty())
            line += text::format(", %zu includes passed over (cycles)", _object.cycles.size());
        if (_fromLoose)
            line += ", the loose files alone";
        finish(screen, line, true);
    }

private:
    void changed() override {
        _loaded = false;
        _top = 0;
    }

    void load() {
        if (_loaded)
            return;
        _loaded = true;
        _lines.clear();
        _object = OdfObject{};
        const GameFiles &files = _fromLoose ? _loose : _data.files;
        Error err = files.readOdf(_names[_index], _object);
        _error = err ? err.message : "";
        if (err)
            return;
        _lines.emplace_back(text::format("Read from %s, in order:", _object.fromPak ? "db.pak" : "the loose files"),
                            kHead);
        for (const std::string &f : _object.files)
            _lines.emplace_back("  " + f, kDim);
        for (const std::string &m : _object.missing)
            _lines.emplace_back("  not found: " + m, kHead);
        for (const std::string &c : _object.cycles)
            _lines.emplace_back("  passed over, already being read: " + c, kHead);
        _lines.emplace_back("Its records, the first of each key kept:", kHead);
        for (const OdfRecord &r : _object.table.records())
            _lines.emplace_back("  " + r.key + " = " + oneLine(r.value), kText);
    }

    const ViewerData &_data;
    GameFiles _loose;
    std::vector<std::string> _names;
    bool _fromLoose = false;
    bool _loaded = false;
    OdfObject _object;
    std::string _error;
    std::vector<std::pair<std::string, Color>> _lines;
    size_t _top = 0;
};

// The colours of the teams on the map; team 0, the world's own, in grey.
Color teamColor(int32_t team) {
    static const Color kTeams[] = {{140, 140, 150}, {80, 160, 255}, {255, 90, 80},  {90, 220, 110}, {255, 210, 60},
                                   {200, 110, 255}, {60, 220, 220}, {255, 150, 60}, {255, 120, 200}};
    return team >= 0 && team < int32_t(std::size(kTeams)) ? kTeams[team] : Color{255, 255, 255};
}

/**
 * Every map: its objects from above (x across, z up the screen), coloured
 * by team, and its start slots numbered; beside it, the multiplayer
 * description and the world's settings. O shows the objects' list
 * instead, Up/Down scroll it, and the object at its top is ringed.
 */
class MapPage : public ListPage {
public:
    explicit MapPage(const ViewerData &data) : _data(data), _files(data.filesEnding(".sol")) {}

    const char *name() const override { return "Maps"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right, O: objects or settings, Up/Down: scroll"; }

    bool handleKey(uint32_t pressed) override {
        if (stepKey(pressed))
            return true;
        load();
        if (pressed == 'o') {
            _objects = !_objects;
            _top = 0;
        } else if (pressed == key::kDown)
            _top = std::min(_top + kRows / 2, _map.objects.empty() ? 0 : _map.objects.size() - 1);
        else if (pressed == key::kUp)
            _top = _top > size_t(kRows / 2) ? _top - size_t(kRows / 2) : 0;
        else
            return false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        std::string line = place(_files[_index]);
        load();
        if (!_error.empty())
            return finish(screen, line + "  " + _error, false);
        drawPlot(screen);
        if (_objects)
            drawObjects(screen);
        else
            drawSettings(screen);
        line += text::format("  version %d, %s, %d players, game type %#x, %zu objects, %zu of their definitions "
                             "found",
                             _map.version, _map.type.c_str(), _map.players, unsigned(_map.gameType),
                             _map.objects.size(), _found);
        finish(screen, line, true);
    }

private:
    static constexpr int kPlot = 560;

    void changed() override {
        _loaded = false;
        _top = 0;
    }

    void load() {
        if (_loaded)
            return;
        _loaded = true;
        _map = SolMap{};
        _found = 0;
        std::vector<uint8_t> bytes;
        Error err = _data.files.read(_files[_index], bytes);
        if (!err)
            err = readSol(bytes, _map);
        _error = err ? err.message : "";
        if (err)
            return;
        for (const SolObject &o : _map.objects) {
            OdfObject def;
            _found += !_data.files.readOdf(o.odf, def);
        }
    }

    // The map's extent across x and z, from its description; its objects' own where it gives none.
    void extent(float &x0, float &z0, float &size) const {
        x0 = _map.minExtent[0];
        z0 = _map.minExtent[2];
        size = std::max(_map.size[0], _map.size[2]);
        if (size > 0)
            return;
        float x1 = 0;
        float z1 = 0;
        x0 = z0 = 1e30f;
        x1 = z1 = -1e30f;
        for (const SolObject &o : _map.objects) {
            x0 = std::min(x0, o.position[0]);
            x1 = std::max(x1, o.position[0]);
            z0 = std::min(z0, o.position[2]);
            z1 = std::max(z1, o.position[2]);
        }
        size = std::max({x1 - x0, z1 - z0, 1.0f});
    }

    void drawPlot(Surface &screen) const {
        fillRect(screen, kGap, kGap, kPlot, kPlot, {12, 12, 20});
        frameRect(screen, kGap, kGap, kPlot, kPlot, {70, 70, 90});
        float x0 = 0;
        float z0 = 0;
        float size = 1;
        extent(x0, z0, size);
        const auto at = [&](const float *p, int &sx, int &sy) {
            sx = kGap + int((p[0] - x0) / size * float(kPlot));
            sy = kGap + kPlot - 1 - int((p[2] - z0) / size * float(kPlot));
        };
        for (size_t i = 0; i < _map.objects.size(); ++i) {
            int sx = 0;
            int sy = 0;
            at(_map.objects[i].position, sx, sy);
            fillRect(screen, sx - 1, sy - 1, 3, 3, teamColor(_map.objects[i].team));
            if (_objects && i == _top)
                frameRect(screen, sx - 5, sy - 5, 11, 11, {255, 255, 255});
        }
        for (size_t s = 0; s < _map.slots.size(); ++s) {
            if (_map.slots[s].type == "empty")
                continue;
            int sx = 0;
            int sy = 0;
            at(_map.slots[s].position, sx, sy);
            frameRect(screen, sx - 6, sy - 6, 13, 13, kHead);
            drawLabel(screen, sx + 8, sy - 4, std::to_string(s), kHead);
        }
    }

    void drawSettings(Surface &screen) const {
        const int x = kGap * 2 + kPlot;
        int y = kGap;
        const auto put = [&](const std::string &s, Color c = kText) {
            if (y + kLine <= kViewerH - kStatusH)
                drawLabel(screen, x, y, s, c);
            y += kLine;
        };
        put(_map.name.empty() ? std::string("(no name)") : _map.name, kHead);
        put("type " + _map.type + ", by " + _map.creator);
        put(text::format("%d players, game type %#x, map %d", _map.players, unsigned(_map.gameType), _map.mapId));
        put(text::format("%d start locations, star date %g", _map.startLocations, double(_map.starDate)));
        put(text::format("default time %g, latinum collect %g, off limit %d", double(_map.defaultTime),
                         double(_map.latinumCollect), _map.offLimit));
        put(text::format("map units %d, locked teams %d, locked resources %d", int(_map.mapUnits),
                         int(_map.lockedTeams), int(_map.lockedResources)));
        if (!_map.scriptFile.empty() || !_map.ruleFile.empty())
            put("script " + _map.scriptFile + ", rules " + _map.ruleFile);
        if (_map.missionClass)
            put("mission " + *_map.missionClass + ": " + _map.missionScript + ", " + _map.missionRules);
        put("background " + _map.backgroundArt + text::format(" (%g)", double(_map.backgroundIntensity)));
        put("starfield " + _map.starfieldOdf + ", race " + _map.raceName);
        y += kLine / 2;
        put("Start slots:", kHead);
        for (size_t s = 0; s < _map.slots.size(); ++s) {
            const SolStartSlot &slot = _map.slots[s];
            put(text::format("%zu %s, team %d", s, slot.type.c_str(), slot.lockedTeam) +
                (slot.lockedRace.empty() ? "" : ", " + slot.lockedRace) +
                text::format(", %g/%g/%g/%g", double(slot.latinum), double(slot.metal), double(slot.crew),
                             double(slot.dilithium)));
        }
        y += kLine / 2;
        int32_t most = 0;
        for (const SolObject &o : _map.objects)
            most = std::max(most, o.team);
        put("Objects by team:", kHead);
        for (int32_t team = 0; team <= most; ++team) {
            const size_t n = size_t(std::count_if(_map.objects.begin(), _map.objects.end(),
                                                  [&](const SolObject &o) { return o.team == team; }));
            if (n)
                put(text::format("team %d: %zu", team, n), teamColor(team));
        }
        y += kLine / 2;
        put("Load bar:", kHead);
        for (const auto &[what, n] : _map.loadBar)
            put(text::format("  %s %d", what.c_str(), n));
    }

    void drawObjects(Surface &screen) const {
        const int x = kGap * 2 + kPlot;
        int y = kGap;
        for (size_t i = _top; i < _map.objects.size() && y + kLine <= kViewerH - kStatusH; ++i, y += kLine) {
            const SolObject &o = _map.objects[i];
            drawLabel(screen, x, y,
                      text::format("%s, team %d, (%.0f, %.0f, %.0f)", o.odf.c_str(), o.team, double(o.position[0]),
                                   double(o.position[1]), double(o.position[2])) +
                          (o.label.empty() ? "" : " " + o.label),
                      teamColor(o.team));
        }
    }

    const ViewerData &_data;
    std::vector<std::string> _files;
    bool _loaded = false;
    SolMap _map;
    std::string _error;
    size_t _found = 0;
    bool _objects = false;
    size_t _top = 0;
};

} // namespace

std::unique_ptr<Page> makeOdfPage(const ViewerData &data) {
    return std::make_unique<OdfPage>(data);
}

std::unique_ptr<Page> makeMapPage(const ViewerData &data) {
    return std::make_unique<MapPage>(data);
}

} // namespace reluva::stlegacy
