// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of text: the .mgText files' lines by number, and the
// files kept as plain text (the menus' .fem, the .ini settings, the sound
// lists' .txt and the archives' .mak lists).

#include "common/events.h"
#include "common/fs.h"
#include "common/text.h"
#include "engines/surfacethunder/formats/text.h"
#include "engines/surfacethunder/pages/pages.h"
#include "graphics/font.h"

#include <algorithm>
#include <string>
#include <vector>

namespace reluva::surfacethunder {

namespace {

constexpr Color kBackground = {24, 32, 48};
constexpr Color kNumber = {150, 200, 255};
constexpr Color kText = {230, 230, 230};
constexpr int kGap = 8;
constexpr int kLineH = 12;
constexpr size_t kLines = (kViewerH - 14 - 2 * kGap) / kLineH;

/** A line as drawn: the number it's under, on the first of its rows only. */
struct Row {
    std::string number;
    std::string text;
};

// Tabs as spaces to the next multiple of eight, as the .fem files are laid
// out for.
std::string expandTabs(std::string_view s) {
    std::string out;
    for (char c : s) {
        if (c == '\t')
            out.append(8 - out.size() % 8, ' ');
        else if (c != '\r')
            out += c;
    }
    return out;
}

void addLines(std::vector<Row> &rows, std::string number, std::string_view text) {
    size_t start = 0;
    do {
        const size_t end = std::min(text.find('\n', start), text.size());
        rows.push_back({std::move(number), text::windows1252ToUtf8(expandTabs(text.substr(start, end - start)))});
        number.clear();
        start = end + 1;
    } while (start <= text.size());
}

class TextPage : public Page {
public:
    explicit TextPage(const ViewerData &data) : _files(data.filesEnding({".mgtext", ".fem", ".ini", ".txt", ".mak"})) {}

    const char *name() const override { return "Text"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right: file, Up/Down, PageUp/PageDown: scroll"; }

    bool handleKey(uint32_t pressed) override {
        if (pressed == key::kLeft || pressed == key::kRight || pressed == key::kHome || pressed == key::kEnd) {
            stepIndex(pressed, _files.size(), _index);
            _top = 0;
        } else if (pressed == key::kDown)
            ++_top;
        else if (pressed == key::kUp)
            _top = _top > 0 ? _top - 1 : 0;
        else if (pressed == key::kPageDown)
            _top += kLines;
        else if (pressed == key::kPageUp)
            _top = _top > kLines ? _top - kLines : 0;
        else
            return false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        const FileRef &file = _files[_index];
        std::string line = itemLine(_index, _files.size(), file);
        std::vector<uint8_t> bytes;
        if (Error err = file.read(bytes)) {
            drawStatus(screen, line + "  " + err.message);
            return;
        }
        std::vector<Row> rows;
        if (fs::toLower(file.entry->name).ends_with(".mgtext")) {
            TextFile text;
            if (Error err = parseText(bytes, text)) {
                drawStatus(screen, line + "  " + err.message);
                return;
            }
            for (const auto &[number, value] : text.lines)
                addLines(rows, std::to_string(number), value);
            line += "  " + std::to_string(text.lines.size()) + " lines by number,";
        } else
            addLines(rows, "", std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));

        _top = std::min(_top, rows.empty() ? 0 : rows.size() - 1);
        const bool numbered = std::any_of(rows.begin(), rows.end(), [](const Row &r) { return !r.number.empty(); });
        const int textX = kGap + (numbered ? 40 : 0);
        for (size_t i = 0; i < kLines && _top + i < rows.size(); ++i) {
            const int y = kGap + int(i) * kLineH;
            font::drawText(screen, kGap, y, rows[_top + i].number, kNumber);
            font::drawText(screen, textX, y, rows[_top + i].text, kText);
        }
        line += "  rows " + std::to_string(rows.empty() ? 0 : _top + 1) + "-" +
                std::to_string(std::min(_top + kLines, rows.size())) + " of " + std::to_string(rows.size());
        drawStatus(screen, line);
    }

private:
    std::vector<FileRef> _files;
    size_t _index = 0;
    size_t _top = 0;
};

} // namespace

std::unique_ptr<Page> makeTextPage(const ViewerData &data) {
    return std::make_unique<TextPage>(data);
}

} // namespace reluva::surfacethunder
