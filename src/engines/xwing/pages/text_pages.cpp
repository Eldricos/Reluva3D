// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of words: the text and lists, and the missions, with
// a map of where everyone starts.

#include "common/events.h"
#include "common/fs.h"
#include "common/stream.h"
#include "engines/xwing/formats/mission.h"
#include "engines/xwing/formats/mission_words.h"
#include "engines/xwing/formats/text.h"
#include "engines/xwing/pages/pages.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <string>

namespace reluva::xwing {

namespace {

constexpr Color kText = {230, 230, 230};
constexpr Color kDim = {150, 200, 255};
constexpr int kRow = 11;
constexpr int kRows = (kViewerH - 24) / kRow;
constexpr size_t kColumns = 130;

struct Row {
    std::string text;
    Color colour;
};

// A window on rows, moved a row or a page at a time.
struct Scroll {
    size_t top = 0;

    bool handleKey(uint32_t pressed, size_t rows) {
        const size_t last = rows > size_t(kRows) ? rows - size_t(kRows) : 0;
        if (pressed == key::kDown)
            top = std::min(top + 1, last);
        else if (pressed == key::kUp)
            top -= top > 0;
        else if (pressed == '.')
            top = std::min(top + size_t(kRows) - 1, last);
        else if (pressed == ',')
            top -= std::min(top, size_t(kRows) - 1);
        else
            return false;
        return true;
    }
    void draw(Surface &screen, const std::vector<Row> &rows, int x) const {
        for (size_t i = 0; i < size_t(kRows) && top + i < rows.size(); ++i)
            font::drawText(screen, x, 6 + int(i) * kRow, rows[top + i].text, rows[top + i].colour);
    }
};

/** The text and lists: names in blue, what they name in white. */
class TextPage : public FilePage {
public:
    explicit TextPage(const ViewerData &data) : FilePage(data, {".txt", ".lst", ".sub"}) {}
    const char *name() const override { return "Texts"; }
    const char *keys() const override { return "Up/Down, comma and full stop: a page"; }

protected:
    Error load(const GameFile &file) override {
        _rows.clear();
        _scroll = {};
        std::vector<uint8_t> data;
        if (!readFile(file.path, data))
            return Error::fail("can't be read");
        if (fs::toLower(file.name).ends_with(".sub")) {
            std::vector<Subtitle> subtitles;
            if (Error err = parseSubtitles(data, subtitles))
                return err;
            for (const Subtitle &s : subtitles)
                _rows.push_back({std::to_string(s.first) + "-" + std::to_string(s.last) + "  " + s.text, s.colour});
            return Error::success();
        }
        TextFile text;
        if (Error err = parseText(data, text))
            return err;
        for (const TextFile::Line &line : text.lines) {
            if (!line.name.empty())
                _rows.push_back({line.name, kDim});
            for (const std::string &part : wrapText(line.text, kColumns - 2))
                _rows.push_back({line.name.empty() ? part : "  " + part, kText});
        }
        return Error::success();
    }

    bool handleOther(uint32_t pressed) override { return _scroll.handleKey(pressed, _rows.size()); }

    std::string drawFile(Surface &screen) override {
        _scroll.draw(screen, _rows, 6);
        return "row " + std::to_string(_scroll.top + 1) + "/" + std::to_string(_rows.size());
    }

private:
    std::vector<Row> _rows;
    Scroll _scroll;
};

// The sides' colours on the map, by number.
constexpr std::array<Color, 6> kSides = {
    {{230, 80, 70}, {90, 200, 90}, {110, 150, 255}, {220, 200, 70}, {190, 120, 230}, {240, 150, 60}}};

/** The missions: a map of a region from above, then the words; R steps through regions, T turns to the words. */
class MissionPage : public FilePage {
public:
    explicit MissionPage(const ViewerData &data) : FilePage(data, {".tie", ".skm"}), _data(data) {}
    const char *name() const override { return "Missions"; }
    const char *keys() const override { return "R: region, T: its words, Up/Down"; }

protected:
    Error load(const GameFile &file) override {
        _rows.clear();
        _scroll = {};
        _region = 0;
        _mission = {};
        std::vector<uint8_t> data;
        if (!readFile(file.path, data))
            return Error::fail("can't be read");
        _hasMap = fs::toLower(file.name).ends_with(".tie");
        if (!_hasMap) {
            Skirmish skirmish;
            if (Error err = parseSkirmish(data, skirmish))
                return err;
            _rows.push_back({skirmish.name, kText});
            for (const Skirmish::Slot &slot : skirmish.slots)
                if (slot.craft)
                    _rows.push_back({"  " + slot.name + ": " + craftName(slot.craft), kText});
            return Error::success();
        }
        if (Error err = parseMission(data, _mission))
            return err;
        words();
        return Error::success();
    }

    bool handleOther(uint32_t pressed) override {
        if (pressed == 't' && _hasMap) {
            _showWords = !_showWords;
            return true;
        }
        if (pressed == 'r' && _hasMap) {
            _region = (_region + 1) % kRegions;
            return true;
        }
        return (_showWords || !_hasMap) && _scroll.handleKey(pressed, _rows.size());
    }

    std::string drawFile(Surface &screen) override {
        if (_showWords || !_hasMap) {
            _scroll.draw(screen, _rows, 6);
            return "row " + std::to_string(_scroll.top + 1) + "/" + std::to_string(_rows.size());
        }
        const int shown = drawMap(screen);
        return "region " + std::to_string(_region + 1) + ": " + _mission.regions[_region] + ", " +
               std::to_string(shown) + " of " + std::to_string(_mission.groups.size()) + " groups start here";
    }

private:
    std::string craftName(int craft) const {
        const auto it = _data.craft.find(craft);
        return it == _data.craft.end() ? "craft " + std::to_string(craft) : it->second;
    }

    std::string title(const Mission::Group &g) const {
        std::string line = std::to_string(g.count) + " " + craftName(g.craft) + " " + g.name;
        if (!g.cargo.empty())
            line += " (" + g.cargo + ")";
        return line;
    }

    void heading(const std::string &text) { _rows.push_back({text, kDim}); }

    void words(const std::string &title, const std::string &text) {
        if (text.empty())
            return;
        heading(title);
        for (const std::string &line : wrapText(text, kColumns - 2))
            _rows.push_back({"  " + line, kText});
    }

    void words() {
        words("Description", _mission.description);
        words("Hints", _mission.hints);
        words("Debriefing", _mission.debriefing);
        for (const Mission::Briefing &b : _mission.briefings)
            for (const std::string &text : b.texts)
                words("Briefing", text);
        teamGoals();
        heading("Messages");
        for (const Mission::Message &m : _mission.messages) {
            _rows.push_back({"  " + std::to_string(m.number) + ": " + m.text, kText});
            detail("once", describe(_mission, m.when, m.either, _data.craft), m.delay);
        }
        heading("Groups");
        for (const Mission::Group &g : _mission.groups) {
            _rows.push_back({"  " + title(g), sideColour(g.side)});
            detail("comes once", describe(_mission, g.arrival, g.eitherArrival, _data.craft), g.arrivalDelay);
            if (const std::string leaves = describe(_mission, g.departure, _data.craft); leaves != "never")
                detail("leaves once", leaves, g.departureDelay);
            for (size_t r = 0; r < kRegions; ++r)
                for (const Mission::Order &order : g.orders[r])
                    if (order.command)
                        _rows.push_back(
                            {"    region " + std::to_string(r + 1) + ": " + describe(_mission, order, _data.craft),
                             kText});
            for (const Mission::Group::Goal &goal : g.goals)
                _rows.push_back({"    " + describe(goal), kDim});
            for (const std::string &goal : g.goalTexts)
                _rows.push_back({"    " + goal, kText});
        }
    }

    void teamGoals() {
        constexpr std::array<const char *, 3> kKinds = {"must have", "mustn't have", "bonus"};
        heading("Teams' goals");
        for (size_t t = 0; t < _mission.teamGoals.size(); ++t)
            for (const Mission::TeamGoal &goal : _mission.teamGoals[t])
                _rows.push_back({"  team " + std::to_string(t) + " " + kKinds[size_t(goal.kind)] + ": " +
                                     describe(_mission, goal.when, goal.either, _data.craft),
                                 kText});
    }

    // What something waits for, where it waits.
    void detail(const char *what, std::string condition, int delay) {
        if (delay)
            condition += (condition.empty() ? "" : ", ") + std::to_string(delay) + " s";
        if (!condition.empty())
            _rows.push_back({"    " + (what + (" " + condition)), kText});
    }

    static Color sideColour(int side) { return side >= 0 && side < int(kSides.size()) ? kSides[size_t(side)] : kText; }

    // The region from above, everyone that starts in it by side, their
    // names, and the first order's path. Backdrops, which have no place in
    // space, are left out.
    int drawMap(Surface &screen) {
        constexpr int kBackdrop = 183; // SHIPLIST.TXT's SPECIES_183
        constexpr int kSize = kViewerH - 40;
        constexpr int kMiddleX = kViewerW / 2;
        constexpr int kMiddleY = kSize / 2 + 12;
        int reach = 160;
        std::vector<const Mission::Group *> here;
        for (const Mission::Group &g : _mission.groups) {
            if (!g.starts[0].used || g.startRegions[0] != int(_region) || g.craft == kBackdrop)
                continue;
            here.push_back(&g);
            reach = std::max({reach, std::abs(g.starts[0].x), std::abs(g.starts[0].y)});
        }
        auto x = [&](const Mission::Point &p) { return kMiddleX + p.x * (kSize / 2) / reach; };
        auto y = [&](const Mission::Point &p) { return kMiddleY - p.y * (kSize / 2) / reach; };
        // A line every 160 units, or 1600.
        const int step = reach > 160 * 20 ? 1600 : 160;
        for (int at = -reach / step * step; at <= reach; at += step) {
            fillRect(screen, x({at, 0, 0, true}), 12, 1, kSize, {52, 52, 62});
            fillRect(screen, kMiddleX - kSize / 2, y({0, at, 0, true}), kSize, 1, {52, 52, 62});
        }
        for (const Mission::Group *g : here) {
            const Color colour = sideColour(g->side);
            const int px = x(g->starts[0]);
            const int py = y(g->starts[0]);
            for (const Mission::Point &p : g->orders[_region][0].path)
                if (p.used)
                    fillRect(screen, x(p) - 1, y(p) - 1, 2, 2, colour);
            fillRect(screen, px - 2, py - 2, 5, 5, colour);
            font::drawText(screen, px + 5, py - 3, g->name.empty() ? craftName(g->craft) : g->name, colour);
        }
        return int(here.size());
    }

    const ViewerData &_data;
    Mission _mission;
    std::vector<Row> _rows;
    Scroll _scroll;
    size_t _region = 0;
    bool _hasMap = false;
    bool _showWords = false;
};

} // namespace

std::unique_ptr<Page> makeTextPage(const ViewerData &data) {
    return std::make_unique<TextPage>(data);
}

std::unique_ptr<Page> makeMissionPage(const ViewerData &data) {
    return std::make_unique<MissionPage>(data);
}

} // namespace reluva::xwing
