// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Texts page: the program's texts, and the menus' and fonts' scripts.
//   Left/Right: previous/next file   Up/Down: a line   PageUp/PageDown: a page   Home/End: first/last line

#include "engines/hasbroclassic/pages/pages.h"

#include "common/events.h"
#include "common/text.h"
#include "engines/hasbroclassic/formats/texts.h"

#include <algorithm>

namespace reluva::hasbroclassic {

namespace {

constexpr int kPageRows = 40;

class TextPage : public Page {
public:
    TextPage(Surface &screen, GameFiles &files) : _screen(screen), _files(files) {}

    const char *name() const override { return "Texts"; }
    size_t count() const override { return _files.textFiles().size(); }

    void activate(uint64_t) override {
        load();
        draw();
    }

    void handleKey(uint32_t key, uint64_t) override {
        const int files = int(count());
        if (key == key::kLeft || key == key::kRight) {
            _file = (_file + (key == key::kRight ? 1 : files - 1)) % files;
            load();
        } else if (!moveBy(key, key::kUp, key::kDown, kPageRows, int(_lines.size()), _line)) {
            return;
        }
        draw();
    }

    std::string title() const override { return "Classic Card Games texts: " + path(); }

private:
    const std::string &path() const { return _files.textFiles()[size_t(_file)]; }

    void load() {
        _line = 0;
        _error.clear();
        _lines.clear();
        std::string text;
        if (Error e = _files.readText(path(), text)) {
            _error = e.message;
            return;
        }
        _lines = readTextLines(text);
        for (std::string &line : _lines) {
            std::replace(line.begin(), line.end(), '\t', ' ');
            line = text::windows1252ToUtf8(line);
        }
    }

    void draw() {
        drawList(_screen, _lines, _line);
        drawInfo(_screen,
                 path() + "   " + std::to_string(_file + 1) + "/" + std::to_string(count()) + ", line " +
                     std::to_string(_line + 1) + "/" + std::to_string(_lines.size()),
                 _error);
    }

    Surface &_screen;
    GameFiles &_files;
    int _file = 0;
    int _line = 0;
    std::vector<std::string> _lines;
    std::string _error;
};

} // namespace

std::unique_ptr<Page> makeTextPage(Surface &screen, GameFiles &files) {
    return std::make_unique<TextPage>(screen, files);
}

} // namespace reluva::hasbroclassic
