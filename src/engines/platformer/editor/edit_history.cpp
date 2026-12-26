// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/editor/edit_history.h"

#include <algorithm>
#include <string>
#include <utility>

namespace reluva::platformer {

namespace {

// All of a level but its tiles and objects: its own settings, and its size. The level's tiles and objects are
// set aside while it's copied, not copied, and put back.
Level settingsOf(Level &level) {
    std::array<std::vector<uint16_t>, kPlanes> planes = std::move(level.planes);
    std::vector<LevelObject> objects = std::move(level.objects);
    Level settings = level;
    settings.planes = {};
    settings.objects.clear();
    level.planes = std::move(planes);
    level.objects = std::move(objects);
    return settings;
}

// Gives a level the settings settingsOf took, keeping its tiles and objects.
void putSettings(Level &level, const Level &settings) {
    std::array<std::vector<uint16_t>, kPlanes> planes = std::move(level.planes);
    std::vector<LevelObject> objects = std::move(level.objects);
    level = settings;
    level.planes = std::move(planes);
    level.objects = std::move(objects);
}

size_t sizeOf(const UnusedLines &unused) {
    size_t n = 0;
    for (const auto &[section, line] : unused.keys)
        n += sizeof(section) + sizeof(line) + section.size() + line.size();
    for (const auto &[name, lines] : unused.sections) {
        n += sizeof(name) + sizeof(lines) + name.size();
        for (const std::string &line : lines)
            n += sizeof(line) + line.size();
    }
    return n;
}

size_t sizeOf(const LevelObject &o) {
    size_t n = sizeof(o) + o.type.size();
    // A map's node holds its pair and about four pointers more.
    for (const auto &[key, value] : o.props)
        n += sizeof(key) + sizeof(value) + 4 * sizeof(void *) + key.size() + value.size();
    return n;
}

size_t sizeOf(const Level &settings) {
    size_t backdrops = 0;
    for (const Backdrop &b : settings.backdrops)
        backdrops += sizeof(b) + b.file.size();
    return sizeof(settings) + settings.name.size() + settings.music.size() + backdrops + settings.next.size() +
           sizeOf(settings.unused);
}

size_t sizeOf(const std::vector<TileGroup> &groups) {
    size_t n = 0;
    for (const TileGroup &g : groups) {
        n += sizeof(g) + g.name.size() + g.joins.size() * sizeof(uint16_t);
        for (const TileRule &r : g.rules)
            n += sizeof(r) + r.tiles.size() * sizeof(uint16_t);
    }
    return n;
}

size_t sizeOf(const Project &game) {
    return sizeof(game) + game.title.size() + game.author.size() + game.start.size() + game.goalName.size() +
           game.titleMusic.size() + game.mapMusic.size() + sizeOf(game.unused);
}

} // namespace

void EditHistory::reset(const Level &level, const TileSet &tiles, const Project &game) {
    _level = level;
    _tiles = tiles.info;
    _groups = tiles.groups;
    _game = game;
    _changing = false;
    _undo.clear();
    _redo.clear();
    _bytes = 0;
    // A point of its own, so that no mark from before is found in it.
    _baseId = ++_lastId;
    _savedAt.fill(0);
}

void EditHistory::begin(Level &level, TileSet &tiles, Project &game) {
    take(level, tiles, game);
    _changing = true;
}

void EditHistory::take(Level &level, TileSet &tiles, Project &game) {
    if (!_changing)
        return;
    _changing = false;
    Step step;
    size_t runBytes = 0;
    const bool resized = level.width != _level.width || level.height != _level.height;
    if (!resized) {
        for (int p = 0; p < kPlanes; ++p) {
            const std::vector<uint16_t> &was = _level.planes[size_t(p)];
            const std::vector<uint16_t> &is = level.planes[size_t(p)];
            for (size_t i = 0; i < was.size();) {
                if (was[i] == is[i]) {
                    ++i;
                    continue;
                }
                TileRun run = {uint32_t(i), 0, was[i], is[i]};
                for (; i < was.size() && was[i] == run.before && is[i] == run.after; ++i)
                    ++run.count;
                step.runs[size_t(p)].push_back(run);
            }
            runBytes += step.runs[size_t(p)].size() * sizeof(TileRun);
        }
    }
    // Whole, the planes as they were and as they are: tiles of two bytes, two planes each.
    const size_t wholeBytes = 2 * sizeof(uint16_t) * (_level.planes[0].size() + level.planes[0].size());
    if (resized || runBytes > wholeBytes) {
        step.whole = true;
        step.runs = {};
        step.planesBefore = _level.planes;
        step.planesAfter = level.planes;
    }
    Level before = settingsOf(_level);
    Level after = settingsOf(level);
    if (before != after) {
        step.settingsBefore = std::move(before);
        step.settingsAfter = std::move(after);
    }
    // The objects between the first that differs and the last, as most changes are to one or a few.
    const std::vector<LevelObject> &was = _level.objects;
    const std::vector<LevelObject> &is = level.objects;
    size_t head = 0;
    while (head < was.size() && head < is.size() && was[head] == is[head])
        ++head;
    size_t tail = 0;
    while (tail < was.size() - head && tail < is.size() - head &&
           was[was.size() - 1 - tail] == is[is.size() - 1 - tail])
        ++tail;
    step.objectsAt = head;
    step.objectsBefore.assign(was.begin() + std::ptrdiff_t(head), was.end() - std::ptrdiff_t(tail));
    step.objectsAfter.assign(is.begin() + std::ptrdiff_t(head), is.end() - std::ptrdiff_t(tail));
    for (size_t t = 0; t < std::min(_tiles.size(), tiles.info.size()); ++t)
        if (_tiles[t] != tiles.info[t])
            step.tiles.push_back({int(t), _tiles[t], tiles.info[t]});
    if (_groups != tiles.groups) {
        step.groupsBefore = _groups;
        step.groupsAfter = tiles.groups;
    }
    if (_game != game) {
        step.gameBefore = _game;
        step.gameAfter = game;
    }
    const bool levelChanged = step.whole || step.settingsBefore || !step.objectsBefore.empty() ||
                              !step.objectsAfter.empty() ||
                              std::any_of(step.runs.begin(), step.runs.end(), [](const auto &r) { return !r.empty(); });
    step.changes = Parts((levelChanged ? partBit(Part::kLevel) : 0) |
                         (!step.tiles.empty() || step.groupsBefore ? partBit(Part::kTiles) : 0) |
                         (step.gameBefore ? partBit(Part::kGame) : 0));
    if (step.changes == 0)
        return;
    step.bytes = bytesOf(step);
    apply(step, true, _level, _tiles, _groups, _game);
    for (const Step &undone : _redo)
        _bytes -= undone.bytes;
    _redo.clear();
    step.id = ++_lastId;
    _bytes += step.bytes;
    _undo.push_back(std::move(step));
    trim();
}

Parts EditHistory::undo(Level &level, TileSet &tiles, Project &game) {
    take(level, tiles, game);
    if (_undo.empty())
        return 0;
    Step step = std::move(_undo.back());
    _undo.pop_back();
    apply(step, false, level, tiles.info, tiles.groups, game);
    apply(step, false, _level, _tiles, _groups, _game);
    const Parts changes = step.changes;
    _redo.push_back(std::move(step));
    return changes;
}

Parts EditHistory::redo(Level &level, TileSet &tiles, Project &game) {
    take(level, tiles, game);
    if (_redo.empty())
        return 0;
    Step step = std::move(_redo.back());
    _redo.pop_back();
    apply(step, true, level, tiles.info, tiles.groups, game);
    apply(step, true, _level, _tiles, _groups, _game);
    const Parts changes = step.changes;
    _undo.push_back(std::move(step));
    return changes;
}

void EditHistory::saved(Part part) {
    _savedAt[size_t(part)] = now();
}

bool EditHistory::isSaved(Part part) const {
    const uint64_t mark = _savedAt[size_t(part)];
    const size_t here = _undo.size();
    const size_t all = here + _redo.size();
    // The steps in the order they were done: those to undo, then those undone, the last undone last.
    const auto stepAt = [&](size_t i) -> const Step & { return i < here ? _undo[i] : _redo[all - 1 - i]; };
    for (size_t at = 0; at <= all; ++at) {
        if ((at == 0 ? _baseId : stepAt(at - 1).id) != mark)
            continue;
        for (size_t i = std::min(at, here); i < std::max(at, here); ++i)
            if (stepAt(i).changes & partBit(part))
                return false;
        return true;
    }
    return false;
}

bool EditHistory::hasTileFrom(int first) const {
    const auto from = [&](uint16_t t) { return int(t) >= first; };
    const auto has = [&](const Step &step) {
        for (int p = 0; p < kPlanes; ++p) {
            for (const TileRun &run : step.runs[size_t(p)])
                if (from(run.before) || from(run.after))
                    return true;
            if (step.whole &&
                (std::any_of(step.planesBefore[size_t(p)].begin(), step.planesBefore[size_t(p)].end(), from) ||
                 std::any_of(step.planesAfter[size_t(p)].begin(), step.planesAfter[size_t(p)].end(), from)))
                return true;
        }
        return false;
    };
    return std::any_of(_undo.begin(), _undo.end(), has) || std::any_of(_redo.begin(), _redo.end(), has);
}

void EditHistory::retile(const TileSet &tiles) {
    _tiles = tiles.info;
    _groups = tiles.groups;
}

void EditHistory::apply(const Step &step, bool forward, Level &level, std::vector<TileInfo> &tiles,
                        std::vector<TileGroup> &groups, Project &game) {
    if (step.settingsBefore)
        putSettings(level, forward ? *step.settingsAfter : *step.settingsBefore);
    if (step.whole)
        level.planes = forward ? step.planesAfter : step.planesBefore;
    for (int p = 0; p < kPlanes; ++p)
        for (const TileRun &run : step.runs[size_t(p)])
            std::fill_n(level.planes[size_t(p)].begin() + std::ptrdiff_t(run.at), run.count,
                        forward ? run.after : run.before);
    // Those there now go, and those it changes them back or on into take their place.
    const std::vector<LevelObject> &there = forward ? step.objectsBefore : step.objectsAfter;
    const std::vector<LevelObject> &put = forward ? step.objectsAfter : step.objectsBefore;
    const auto at = level.objects.begin() + std::ptrdiff_t(step.objectsAt);
    level.objects.insert(level.objects.erase(at, at + std::ptrdiff_t(there.size())), put.begin(), put.end());
    // A tile the picture no longer has, made smaller since, is left out.
    for (const TileChange &change : step.tiles)
        if (size_t(change.tile) < tiles.size())
            tiles[size_t(change.tile)] = forward ? change.after : change.before;
    if (step.groupsBefore)
        groups = forward ? *step.groupsAfter : *step.groupsBefore;
    if (step.gameBefore)
        game = forward ? *step.gameAfter : *step.gameBefore;
}

size_t EditHistory::bytesOf(const Step &step) {
    size_t n = sizeof(step) + step.tiles.size() * sizeof(TileChange);
    for (int p = 0; p < kPlanes; ++p)
        n += step.runs[size_t(p)].size() * sizeof(TileRun) +
             sizeof(uint16_t) * (step.planesBefore[size_t(p)].size() + step.planesAfter[size_t(p)].size());
    if (step.settingsBefore)
        n += sizeOf(*step.settingsBefore) + sizeOf(*step.settingsAfter);
    for (const std::vector<LevelObject> *objects : {&step.objectsBefore, &step.objectsAfter})
        for (const LevelObject &o : *objects)
            n += sizeOf(o);
    for (const auto *groups : {&step.groupsBefore, &step.groupsAfter})
        if (*groups)
            n += sizeOf(**groups);
    if (step.gameBefore)
        n += sizeOf(*step.gameBefore) + sizeOf(*step.gameAfter);
    return n;
}

void EditHistory::trim() {
    while (_undo.size() > 1 && (_undo.size() + _redo.size() > kMaxSteps || _bytes > kMaxBytes)) {
        const Step &oldest = _undo.front();
        // A part saved before it, and not changed by it, is as saved after it too.
        for (int part = 0; part < kParts; ++part)
            if (_savedAt[size_t(part)] == _baseId && (oldest.changes & partBit(Part(part))) == 0)
                _savedAt[size_t(part)] = oldest.id;
        _bytes -= oldest.bytes;
        _baseId = oldest.id;
        _undo.pop_front();
    }
}

} // namespace reluva::platformer
