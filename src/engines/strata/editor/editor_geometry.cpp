// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The editor's joining of what's dropped to what it touches, its
// copying and pasting of sectors with their walls and things, and its
// prefabs (docs/engines/strata/systems/editor.md).

#include "engines/strata/editor/editor.h"

#include "common/fs.h"
#include "engines/strata/editor/project_ops.h"

#include "engines/strata/formats/map_file.h"

#include <cmath>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace reluva::strata {

namespace {

std::string joinedText(const edit::Joined &j) {
    std::string out;
    const auto part = [&out](int n, const char *one, const char *many) {
        if (n == 0)
            return;
        out += out.empty() ? "" : ", ";
        out += n == 1 ? std::string(one) : std::to_string(n) + " " + many;
    };
    part(j.vertices, "a vertex merged", "vertices merged");
    part(j.splits, "a wall split", "walls split");
    part(j.openings, "an opening made", "openings made");
    part(j.removed, "a wall removed", "walls removed");
    part(int(j.goneSectors.size()), "a sector of no area removed", "sectors of no area removed");
    return out;
}

std::string count(size_t n, const char *one, const char *many) {
    return std::to_string(n) + " " + (n == 1 ? one : many);
}

} // namespace

void Editor::joinDropped(const std::vector<int> &vertices) {
    const edit::Joined joined = edit::joinMoved(_level, vertices);
    if (!joined.any())
        return;
    // Vertex and wall numbers have changed; sector numbers only if one went.
    if (_mode != Mode::kSectors || !joined.goneSectors.empty())
        _selection.clear();
    status("Joined: " + joinedText(joined) + ".");
}

bool Editor::geometryKey(uint32_t k) {
    switch (k) {
    case 'c':
        copyGeometry();
        return true;
    case 'v':
        pasteGeometry();
        return true;
    case 'p':
        openPrefabs();
        return true;
    default:
        return false;
    }
}

void Editor::copyGeometry() {
    if (_mode != Mode::kSectors || _selection.empty()) {
        status("Select sectors, in Sectors mode, to copy them with their walls and things.");
        return;
    }
    _geometry =
        edit::copySectors(_level, std::vector<int>(_selection.begin(), _selection.end()), _content.things, _style.wall);
    _geometryName = count(_geometry.sectors.size(), "sector", "sectors") + " of " + _mapName;
    status("Copied " + count(_geometry.sectors.size(), "sector", "sectors") + " and " +
           count(_geometry.things.size(), "thing", "things") +
           ": Ctrl+Shift+V pastes them at the mouse, Ctrl+Shift+P saves them as a prefab.");
}

void Editor::pasteGeometry() {
    if (_geometry.sectors.empty()) {
        status("Copy sectors first: select them and press Ctrl+Shift+C.");
        return;
    }
    // Off the map view, the mouse is over the panel or the bars: its point of the map is out of sight.
    pasteGeometryAt(inMapView(int(_mouseX), int(_mouseY)) ? _cursor : _centre);
}

bool Editor::pasteGeometryAt(Vec2 at) {
    Box box;
    for (const Vec2 &v : _geometry.vertices)
        box.add(v);
    for (const Thing &t : _geometry.things)
        box.add(t.pos);
    // By whole grid steps, so what was on the grid stays on it.
    const auto grid = [this](Vec2 p) {
        const float g = _snap ? float(_grid) : 1.0f;
        return Vec2{std::round(p.x / g) * g, std::round(p.y / g) * g};
    };
    const Vec2 offset = clampMove(box, grid(at) - grid((box.min + box.max) * 0.5f));
    std::string error;
    edit::Joined joined;
    // Pasted on a copy, so that one refused leaves the undo and redo steps as they were.
    Level next = _level;
    const std::vector<int> made = edit::pasteSectors(next, _geometry, offset, _content.things, error, &joined);
    if (made.empty()) {
        status("Can't paste there: " + error);
        return false;
    }
    change();
    _level = std::move(next);
    setMode(Mode::kSectors);
    changed();
    _selection = std::set<int>(made.begin(), made.end());
    status("Pasted " + count(made.size(), "sector", "sectors") +
           (joined.any() ? "; joined: " + joinedText(joined) + "." : "."));
    return true;
}

void Editor::openPrefabs() {
    _popup = Popup::kPrefabs;
    _filter.clear();
    _scroll = 0;
    _sys.setTextInput(true);
}

void Editor::savePrefab(const std::string &name) {
    if (_geometry.sectors.empty()) {
        status("Copy sectors first (Ctrl+Shift+C) to save them as a prefab.");
        return;
    }
    if (!validMapName(name)) {
        status("A prefab's name is letters, digits, _ and -.");
        return;
    }
    const auto write = [this, name] {
        _popup = Popup::kPrefabs; // again, after asking
        std::error_code ec;
        std::filesystem::create_directories(_content.project.folder(kPrefabsFolder), ec);
        Level prefab = _geometry;
        prefab.info.title = name;
        if (Error e = saveMap(_content.project.prefabFile(name), prefab, _content.textures)) {
            status("The prefab isn't saved: " + e.message);
            return;
        }
        _geometryName = "the prefab " + name;
        status("Saved the prefab " + name + ".");
    };
    std::error_code ec;
    if (std::filesystem::exists(_content.project.prefabFile(name), ec))
        confirm("Replace the prefab " + name + "?", write, {});
    else
        write();
}

void Editor::renameMap(const std::string &from, const std::string &to) {
    const auto same = [](const std::string &a, const std::string &b) { return fs::toLower(a) == fs::toLower(b); };
    const bool open = same(from, _mapName);
    const std::filesystem::path oldFile = _content.project.mapFile(from);
    std::vector<std::string> rewritten;
    const Error e = edit::renameMap(_content.project, _content.textures, from, to, _mapName, &rewritten);
    std::error_code ec;
    const bool renamed = same(from, to) ? !e : !std::filesystem::exists(oldFile, ec);
    if (!renamed) {
        status("Not renamed: " + e.message);
        return;
    }
    if (open) {
        if (_scriptFor == _mapName)
            _scriptFor = to;
        _mapName = to;
    }
    // The open map's copy is the editor's: written again only if it had no changes of its own.
    if (!open && (same(_level.info.next, from) || same(_level.info.secretNext, from))) {
        const bool wasDirty = _dirty;
        change();
        if (same(_level.info.next, from))
            _level.info.next = to;
        if (same(_level.info.secretNext, from))
            _level.info.secretNext = to;
        changed();
        if (!wasDirty)
            save();
        rewritten.push_back(_mapName);
    }
    std::string text =
        e ? "Renamed " + from + " to " + to + ", but " + e.message : "Renamed " + from + " to " + to + ".";
    if (!rewritten.empty()) {
        text += " Its name changed in";
        for (size_t i = 0; i < rewritten.size(); ++i)
            text += (i == 0 ? " " : i + 1 == rewritten.size() ? " and " : ", ") + rewritten[i];
        text += ".";
    }
    status(text);
}

void Editor::insertPrefab(const std::string &name) {
    Level prefab;
    if (Error e = loadPrefab(_content.project.prefabFile(name), _content.textures, prefab)) {
        status("Can't insert " + name + ": " + e.message);
        return;
    }
    // Refused on an empty map, it would be refused anywhere: not kept to paste at the mouse.
    std::string error;
    Level empty;
    if (edit::pasteSectors(empty, prefab, {}, _content.things, error).empty()) {
        status("Can't insert " + name + ", which can't be pasted anywhere: " + error);
        return;
    }
    _geometry = std::move(prefab);
    _geometryName = "the prefab " + name;
    _popup = Popup::kNone;
    // A name being typed for a prefab is dropped: with the popup closed, the next click would save this one by it.
    _typing.reset();
    _sys.setTextInput(false);
    // At the middle of the view, selected, to be dragged where it goes.
    if (!pasteGeometryAt(_centre))
        status(_status + " Ctrl+Shift+V pastes the prefab at the mouse.");
}

} // namespace reluva::strata
