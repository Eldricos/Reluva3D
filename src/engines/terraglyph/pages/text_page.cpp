// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Text page: object.ini's objects with their keys, then the
// language file's messages.
//   Up/Down: a line   PageUp/PageDown: 20 lines   Home/End: first/last
//   Left/Right: the other file

#include "engines/terraglyph/pages/pages.h"

#include "common/events.h"
#include "common/text.h"

#include <algorithm>

namespace reluva::terraglyph {

namespace {

class TextPage : public Page {
public:
    TextPage(Surface &screen, GameData &data) : _screen(screen), _data(data) {
        for (const ObjectIni::Section &s : _data.objects().sections()) {
            _lines[0].push_back(std::string(objectKindName(_data.objects().kind(s.name))) + "  [" + s.name + "]");
            for (const auto &[key, value] : s.keys)
                if (!text::equalsIgnoreCase(key, "ID"))
                    _lines[0].push_back("        " + key + " = " + value);
        }
        for (const auto &[number, message] : _data.messages()) {
            _lines[1].push_back("[" + std::to_string(number) + "]");
            for (const std::string &line : text::split(message, '\n'))
                _lines[1].push_back("    " + line);
        }
    }

    const char *name() const override { return "Text"; }
    size_t count() const override { return _data.objects().sections().size() + _data.messages().size(); }

    void activate(uint64_t) override {
        if (_lines[size_t(_file)].empty())
            _file = 1 - _file;
        draw();
    }

    void handleKey(uint32_t key, uint64_t) override {
        const int n = int(_lines[size_t(_file)].size());
        switch (key) {
        case key::kDown:
            _line = std::min(n - 1, _line + 1);
            break;
        case key::kUp:
            _line = std::max(0, _line - 1);
            break;
        case key::kPageDown:
            _line = std::min(n - 1, _line + 20);
            break;
        case key::kPageUp:
            _line = std::max(0, _line - 20);
            break;
        case key::kHome:
            _line = 0;
            break;
        case key::kEnd:
            _line = n - 1;
            break;
        case key::kLeft:
        case key::kRight:
            if (!_lines[size_t(1 - _file)].empty()) {
                _file = 1 - _file;
                _line = 0;
            }
            break;
        default:
            return;
        }
        draw();
    }

    std::string title() const override { return _title; }

private:
    void draw() {
        drawList(_screen, _lines[size_t(_file)], _line);
        const char *file = _file == 0 ? "object.ini" : "SCOOBY.ENG";
        _title = std::string("Phantom of the Knight text: ") + file;
        const std::string what = _file == 0 ? std::to_string(_data.objects().sections().size()) + " objects"
                                            : std::to_string(_data.messages().size()) +
                                                  " messages, which the game doesn't take: it reads 4 bytes";
        drawInfo(_screen,
                 std::string(file) + ", line " + std::to_string(_line + 1) + "/" +
                     std::to_string(_lines[size_t(_file)].size()),
                 what);
    }

    Surface &_screen;
    GameData &_data;
    std::vector<std::string> _lines[2];
    int _file = 0;
    int _line = 0;
    std::string _title;
};

} // namespace

std::unique_ptr<Page> makeTextPage(Surface &screen, GameData &data) {
    return std::make_unique<TextPage>(screen, data);
}

} // namespace reluva::terraglyph
