// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of the game's text, each table under its name.
//   Up/Down: a line   PageUp/PageDown: a screen   Home/End: first/last

#include "common/events.h"
#include "engines/cluemd/pages/pages.h"
#include "graphics/font.h"

#include <algorithm>
#include <string>
#include <utility>

namespace reluva::cluemd {

namespace {

constexpr int kRowH = 12;
constexpr int kRows = kPictureH / kRowH;

class TextPage : public Page {
public:
    TextPage(Surface &screen, const ViewerData &data) : _screen(screen) {
        const GameText &text = data.text;
        const std::pair<const char *, const std::vector<std::string> &> tables[] = {
            {"Suspects", text.suspects}, {"Introductions", text.introductions},
            {"Rooms", text.rooms},       {"Weapons", text.weapons},
            {"Players", text.players},   {"Prompts", text.prompts},
            {"Remarks", text.remarks},   {"About CLUE", text.about},
            {"Messages", text.messages}};
        for (const auto &[name, strings] : tables)
            add(name, strings);
        for (const Menu &menu : text.menus)
            add("Menu:" + menu.title, menu.items);
    }
    const char *name() const override { return "Text"; }

    void draw() override {
        beginPage(_screen, "EGACLUE.EXE's text", "Up/Down, PageUp/PageDown, Home/End: scroll   Tab: next page");
        for (int i = 0; i < kRows && _first + i < int(_rows.size()); ++i) {
            const Row &row = _rows[size_t(_first + i)];
            font::drawText(_screen, row.heading ? 4 : 20, i * kRowH + 2, row.text,
                           row.heading ? Color{255, 255, 85} : Color{230, 230, 230});
        }
    }

    void handleKey(uint32_t key) override {
        const int last = std::max(0, int(_rows.size()) - kRows);
        const std::pair<uint32_t, int> moves[] = {{key::kUp, -1},          {key::kDown, 1},     {key::kPageUp, -kRows},
                                                  {key::kPageDown, kRows}, {key::kHome, -last}, {key::kEnd, last}};
        for (const auto &[k, move] : moves)
            if (key == k)
                _first = std::clamp(_first + move, 0, last);
    }

private:
    struct Row {
        std::string text;
        bool heading;
    };

    void add(const std::string &heading, const std::vector<std::string> &strings) {
        _rows.push_back({heading, true});
        for (size_t i = 0; i < strings.size(); ++i) {
            std::string line = std::to_string(i) + "  ";
            for (const char c : strings[i])
                line += c == '\r' || c == '\n' ? ' ' : c;
            _rows.push_back({line, false});
        }
    }

    Surface &_screen;
    std::vector<Row> _rows;
    int _first = 0;
};

} // namespace

std::unique_ptr<Page> makeTextPage(Surface &screen, const ViewerData &data) {
    return std::make_unique<TextPage>(screen, data);
}

} // namespace reluva::cluemd
