// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Places page: each place with its picture, its object and its texts.
//   Left/Right: previous/next place   Home/End: first/last
//   Up/Down, Page Up/Page Down: the texts

#include "engines/carmen/formats/place.h"
#include "engines/carmen/pages/pages.h"

#include <array>

namespace reluva::carmen {

namespace {

constexpr int kScale = 2;
constexpr int kMargin = 8;
constexpr int kTextLeft = 292;
constexpr int kObjectTop = 322;
constexpr std::array<const char *, 4> kEras = {"400 to 1299", "1300 to 1699", "1700 to 1899", "from 1900"};

class PlacePage : public Page {
public:
    explicit PlacePage(const GameData &data) : _data(data) { select(); }

    const char *name() const override { return "Places"; }

    void handleKey(uint32_t key) override {
        if (stepThrough(key, kPlaces, _current))
            select();
        else
            _texts.handleKey(key);
    }

    void draw(Surface &screen) override {
        fillRect(screen, {0, 0, kPageW, kViewH}, {24, 24, 32});
        if (_error) {
            drawInfo(screen, "Place " + std::to_string(placeId(_current)), _error.message);
            return;
        }
        drawImage(screen, toImage(_place.picture, _place.colors, false), kMargin, kMargin, kScale);
        const Resource object{DataFile::kPlaces, uint16_t(placeId(_current) + 3), ResourceKind::kPicture, 0};
        drawImage(screen, toImage(_place.shown.picture, _data.colorsOf(object), true), kMargin, kObjectTop, kScale);
        _texts.draw(screen);
        drawInfo(screen,
                 _place.country + ", " + kEras[size_t(_place.era)] + "   " + std::to_string(_current + 1) + "/" +
                     std::to_string(kPlaces) + ", from " + std::to_string(placeId(_current)),
                 "Left/Right: place   Up/Down: texts   Tab: next page");
    }

private:
    void select() {
        _error = readPlace(_data.file(DataFile::kPlaces), _current, _place);
        if (_error)
            return;
        std::vector<std::string> lines;
        const auto add = [&](const std::string &text) {
            for (std::string &line : wrapText(_data.writeOut(text, nameMarks()), _texts.columns() - 2))
                lines.push_back("  " + std::move(line));
        };
        const auto addDated = [&](const char *title, const std::vector<Dated> &list) {
            lines.emplace_back();
            lines.emplace_back(title);
            for (const Dated &dated : list)
                add(std::to_string(dated.year) + ": " + dated.words);
        };
        lines.emplace_back("Descriptions");
        for (const std::string &text : _place.descriptions.strings)
            add(text);
        addDated("Treasures", _place.treasures);
        addDated("Clues, First Set", _place.clues[0]);
        addDated("Clues, Second Set", _place.clues[1]);
        addDated("Objects", _place.objects);
        lines.emplace_back();
        lines.emplace_back("Object Shown");
        add(std::to_string(_place.shown.year) + ": " + _place.shown.name);
        add(_place.shown.where);
        add(_place.shown.when);
        _texts.show(std::move(lines));
    }

    const GameData &_data;
    TextPanel _texts{{kTextLeft, kMargin, kPageW - kMargin, kViewH - 4}};
    int _current = 0;
    Place _place;
    Error _error;
};

} // namespace

std::unique_ptr<Page> makePlacePage(const GameData &data) {
    return std::make_unique<PlacePage>(data);
}

} // namespace reluva::carmen
