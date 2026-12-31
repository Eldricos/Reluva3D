// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of the game's text, in each of its languages.

#include "common/events.h"
#include "common/text.h"
#include "engines/factor5/formats/text.h"
#include "engines/factor5/pages/pages.h"
#include "graphics/font.h"

#include <algorithm>
#include <string>

namespace reluva::factor5 {

namespace {

constexpr int kTagWidth = 200;
constexpr int kTextRows = (kViewerArea - 2 * kViewerGap) / font::kLineHeight;

/** A text file's strings with what names each; L steps through the languages. */
class TextPage : public Page {
public:
    explicit TextPage(const ViewerData &data) : _files(filesOf(data.files, {FileKind::kText})) {}

    const char *name() const override { return "Text"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right: file, Up/Down, L: language"; }

    bool handleKey(uint32_t pressed) override {
        if (pressed == key::kLeft || pressed == key::kRight) {
            _first = 0;
            return stepIndex(pressed, _files.size(), _index);
        }
        if (pressed == key::kDown)
            _first += size_t(kTextRows);
        else if (pressed == key::kUp)
            _first -= std::min(_first, size_t(kTextRows));
        else if (pressed == 'l')
            _language = (_language + 1) % kLanguages.size();
        else
            return false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kViewerBackground);
        const GameFile &file = _files[_index];
        std::string line = placeText(_index, _files.size(), file.name);
        std::vector<uint8_t> bytes;
        TextTable table;
        Error err = file.archive->read(file.name, bytes);
        if (!err)
            err = parseText(bytes, table);
        if (err || _language >= table.languages.size()) {
            drawStatus(screen, line + "  " + err.message);
            return;
        }
        const auto &strings = table.languages[_language];
        if (_first >= strings.size())
            _first = 0;
        int y = kViewerGap;
        for (size_t i = _first; i < strings.size() && i < _first + size_t(kTextRows); ++i, y += font::kLineHeight) {
            font::drawText(screen, kViewerGap, y, table.languages[0][i].tag, {150, 170, 210});
            font::drawText(screen, kViewerGap + kTagWidth, y, text::windows1252ToUtf8(strings[i].text),
                           {230, 230, 230});
        }
        line += "  " + std::string(kLanguages[_language]) + ", " + std::to_string(strings.size()) + " strings";
        drawStatus(screen, line);
    }

private:
    std::vector<GameFile> _files;
    size_t _index = 0;
    size_t _first = 0;
    size_t _language = 0;
};

} // namespace

std::unique_ptr<Page> makeTextPage(const ViewerData &data) {
    return std::make_unique<TextPage>(data);
}

} // namespace reluva::factor5
