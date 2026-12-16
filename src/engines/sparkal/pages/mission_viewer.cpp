// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's page for the scenarios and cars
// (docs/engines/sparkal/games/streets/formats/miff.md).

#include "common/fs.h"
#include "engines/sparkal/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace reluva::sparkal {

namespace {

constexpr int kListW = 240;
constexpr int kRowH = font::kLineHeight + 1;
constexpr int kTop = 40;
constexpr int kInfoX = kListW + 8;
constexpr int kTileSize = 2;
constexpr int kMapSize = kCityTiles * kTileSize;
constexpr int kMapX = kViewerW - kMapSize - 8;
constexpr int kMapY = kTop;
constexpr Color kBackground = {40, 40, 48};
constexpr Color kText = {230, 230, 230};
constexpr Color kDim = {150, 150, 160};
constexpr Color kSelected = {70, 90, 140};
constexpr Color kError = {255, 120, 120};
constexpr Color kBuilt = {120, 120, 125};
constexpr Color kStart = {255, 255, 255};
constexpr Color kCheckpoint = {255, 220, 60};
constexpr Color kArea = {90, 220, 255};

// Its words, a line at a time, each line at most `width` pixels; the
// game's `\n` starts a line and its `\c` (centred, it may be) is left out.
std::vector<std::string> wrap(std::string text, int width) {
    for (size_t at; (at = text.find("\\c")) != std::string::npos;)
        text.erase(at, 2);
    const size_t most = size_t(std::max(1, width / font::kAdvance));
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find("\\n", start);
        const std::string para = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        std::string line;
        size_t from = 0;
        while (from < para.size()) {
            size_t to = para.find(' ', from);
            const std::string word = para.substr(from, to == std::string::npos ? std::string::npos : to - from);
            if (!line.empty() && font::length(line) + 1 + font::length(word) > most) {
                lines.push_back(line);
                line.clear();
            }
            line += (line.empty() ? "" : " ") + word;
            from = to == std::string::npos ? para.size() : to + 1;
        }
        lines.push_back(line);
        if (end == std::string::npos)
            break;
        start = end + 2;
    }
    return lines;
}

} // namespace

MissionPage::MissionPage(Surface &screen, std::vector<std::filesystem::path> files, std::filesystem::path cities)
    : _screen(screen), _files(std::move(files)), _cities(std::move(cities)) {
}

void MissionPage::activate() {
    if (!_opened && !_files.empty())
        open(_current);
    redraw();
}

void MissionPage::open(size_t index) {
    _opened = true;
    _current = index;
    _error.clear();
    _scenario = Scenario();
    _car = CarFile();
    _city = Sc2City();
    _cityError.clear();
    MiffFile file;
    if (Error e = file.open(_files[index])) {
        _error = e.message;
        return;
    }
    _file = file;
    if (file.kind() == "STSC") {
        if (Error e = _scenario.read(std::move(file))) {
            _error = e.message;
            return;
        }
        const auto city = _cities.empty() ? std::nullopt : fs::findFile(_cities, _scenario.city());
        if (!city)
            _cityError = "its city, " + _scenario.city() + ", isn't in cities/";
        else if (Error e = _city.open(*city))
            _cityError = _scenario.city() + ": " + e.message;
    } else if (file.kind() == "SCAR") {
        if (Error e = _car.read(std::move(file)))
            _error = e.message;
    }
}

void MissionPage::handleEvent(const Event &ev) {
    if (ev.type != EventType::kKeyDown || _files.empty())
        return;
    const size_t n = _files.size();
    size_t next = _current;
    switch (ev.key) {
    case key::kUp:
        next = _current > 0 ? _current - 1 : 0;
        break;
    case key::kDown:
        next = std::min(_current + 1, n - 1);
        break;
    case key::kPageUp:
        next = _current > 10 ? _current - 10 : 0;
        break;
    case key::kPageDown:
        next = std::min(_current + 10, n - 1);
        break;
    case key::kHome:
        next = 0;
        break;
    case key::kEnd:
        next = n - 1;
        break;
    default:
        return;
    }
    if (next != _current)
        open(next);
    redraw();
}

void MissionPage::redraw() {
    fillRect(_screen, 0, 0, _screen.w, _screen.h, kBackground);
    if (_files.empty())
        return;
    font::drawText(_screen, 4, 4,
                   std::to_string(_current + 1) + "/" + std::to_string(_files.size()) +
                       " scenarios and cars (Up/Down: another, Tab: next page)",
                   kDim);
    const int rows = (_screen.h - kTop - 4) / kRowH;
    const size_t first = _current > size_t(rows / 2) ? _current - size_t(rows / 2) : 0;
    for (int i = 0; i < rows && first + size_t(i) < _files.size(); i++) {
        const int y = kTop + i * kRowH;
        const std::filesystem::path &f = _files[first + size_t(i)];
        if (first + size_t(i) == _current)
            fillRect(_screen, 0, y - 1, kListW, kRowH, kSelected);
        font::drawText(_screen, 4, y, f.parent_path().filename().string() + "/" + f.filename().string(), kText);
    }
    const int titleY = kTop - kRowH - 4;
    if (!_error.empty()) {
        font::drawText(_screen, kInfoX, titleY, _error, kError);
        return;
    }
    if (_file.kind() == "STSC")
        drawScenario();
    else if (_file.kind() == "SCAR")
        drawCar();
    else
        font::drawText(_screen, kInfoX, titleY, "a MIFF file of kind " + _file.kind(), kText);
}

void MissionPage::drawScenario() {
    const Scenario &s = _scenario;
    char buf[200];
    std::snprintf(buf, sizeof buf, "scenario \"%s\", in %s", s.name().c_str(), s.city().c_str());
    font::drawText(_screen, kInfoX, kTop - kRowH - 4, buf, kText);
    // The city, its ground and what's built on it; the areas events cover,
    // the checkpoints, and the start over it.
    if (_cityError.empty()) {
        for (int r = 0; r < kCityTiles; r++)
            for (int c = 0; c < kCityTiles; c++) {
                const int a = _city.altitude(r, c);
                Color color = {uint8_t(60 + a * 5), uint8_t(110 + a * 3), uint8_t(50 + a * 3)};
                if (_city.water(r, c))
                    color = {40, 80, 170};
                if (_city.building(r, c) != 0)
                    color = kBuilt;
                fillRect(_screen, kMapX + c * kTileSize, kMapY + r * kTileSize, kTileSize, kTileSize, color);
            }
        for (const ScenarioEvent &e : s.events())
            if (const auto area = e.area()) {
                const int x = kMapX + area->first.column * kTileSize;
                const int y = kMapY + area->first.row * kTileSize;
                const int w = (area->second.column - area->first.column + 1) * kTileSize;
                const int h = (area->second.row - area->first.row + 1) * kTileSize;
                fillRect(_screen, x, y, w, 1, kArea);
                fillRect(_screen, x, y + h - 1, w, 1, kArea);
                fillRect(_screen, x, y, 1, h, kArea);
                fillRect(_screen, x + w - 1, y, 1, h, kArea);
            }
        for (const CityTile &t : s.checkpoints())
            fillRect(_screen, kMapX + t.column * kTileSize - 2, kMapY + t.row * kTileSize - 2, 6, 6, kCheckpoint);
        fillRect(_screen, kMapX + s.start().column * kTileSize - 3, kMapY + s.start().row * kTileSize - 3, 8, 8,
                 kStart);
    } else {
        font::drawText(_screen, kMapX, kMapY, _cityError, kError);
    }
    font::drawText(_screen, kMapX, kMapY + kMapSize + 4, "white: the start, yellow: checkpoints", kDim);
    font::drawText(_screen, kMapX, kMapY + kMapSize + 4 + kRowH, "blue: events' areas", kDim);
    // Its numbers and texts beside the map, then its events below.
    int y = kTop;
    const int textW = kMapX - kInfoX - 8;
    auto line = [&](const std::string &text, Color c) {
        font::drawText(_screen, kInfoX, y, text, c);
        y += kRowH;
    };
    std::snprintf(buf, sizeof buf, "start %d,%d; %zu checkpoints; %zu events", s.start().row, s.start().column,
                  s.checkpoints().size(), s.events().size());
    line(buf, kText);
    std::string numbers;
    for (const char *tag : {"TIME", "LAPS", "CHKB", "BNUS", "PACK", "AMMO", "PRGN", "#AIS", "#PKG"})
        if (const auto v = s.file().number(tag))
            numbers += std::string(tag) + " " + std::to_string(*v) + "  ";
    for (const std::string &l : wrap(numbers, textW))
        line(l, kDim);
    for (const auto &[title, text] : {std::pair{"before:", s.intro()}, {"won:", s.won()}, {"lost:", s.lost()}}) {
        if (text.empty())
            continue;
        line(title, kDim);
        for (const std::string &l : wrap(text, textW))
            line(l, kText);
    }
    y = std::max(y, kMapY + kMapSize + 4 + 2 * kRowH) + 4;
    const int bottom = _screen.h - kRowH;
    for (const ScenarioEvent &e : s.events()) {
        if (y > bottom) {
            line("...", kDim);
            break;
        }
        std::snprintf(buf, sizeof buf, "%4d, kind %d: %s%s%s  %s", e.number, e.kind, e.label.c_str(),
                      e.label.empty() || e.message.empty() ? "" : ": ", e.message.c_str(), e.sound.c_str());
        const std::vector<std::string> lines = wrap(buf, kViewerW - kInfoX - 8);
        line(lines.empty() ? "" : lines[0] + (lines.size() > 1 ? " ..." : ""), kText);
    }
}

void MissionPage::drawCar() {
    const CarFile &c = _car;
    char buf[200];
    std::snprintf(buf, sizeof buf, "car %s%s%s", c.plate().c_str(), c.name().empty() ? "" : ", named ",
                  c.name().c_str());
    font::drawText(_screen, kInfoX, kTop - kRowH - 4, buf, kText);
    std::snprintf(buf, sizeof buf, "worth $%d; %d miles; fuel %d of %d; %d weapons", c.value(), c.mileage(), c.fuel(),
                  c.tank(), c.weapons());
    font::drawText(_screen, kInfoX, kTop, buf, kText);
    int y = kTop + 2 * kRowH;
    for (const MiffChunk &ch : c.file().chunks()) {
        std::string bytes;
        for (size_t i = 0; i < ch.data.size() && i < 28; i++) {
            char hex[4];
            std::snprintf(hex, sizeof hex, "%02x", ch.data[i]);
            bytes += hex;
        }
        std::snprintf(buf, sizeof buf, "%s %3zu  %s", ch.tag.c_str(), ch.data.size(), bytes.c_str());
        font::drawText(_screen, kInfoX, y, buf, kDim);
        y += kRowH;
    }
}

} // namespace reluva::sparkal
