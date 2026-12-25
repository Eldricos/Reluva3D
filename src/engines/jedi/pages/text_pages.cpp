// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of the text files.

#include "common/events.h"
#include "common/text.h"
#include "engines/jedi/pages/pages.h"
#include "graphics/font.h"

#include <algorithm>
#include <string>
#include <vector>

namespace reluva::jedi {

namespace {

constexpr int kGap = 8;
constexpr size_t kRows = size_t(kViewerH - 14 - kGap) / size_t(font::kLineHeight);

/** The files as they are written, with their comments; the bottom line says what was read. */
class TextPage : public FilePage {
public:
    explicit TextPage(const ViewerData &data)
        : FilePage(data, data.filesOf({"o", "inf", "gol", "msg", "lst", "lvl", "txt"})) {}

    const char *name() const override { return "Texts"; }
    const char *keys() const override { return "Left/Right, Up/Down: scroll"; }

protected:
    Error load(const std::vector<uint8_t> &bytes) override {
        _top = 0;
        _lines.assign(1, {});
        for (const uint8_t c : bytes) {
            if (c == '\n')
                _lines.emplace_back();
            else if (c == '\t')
                _lines.back().append(4 - _lines.back().size() % 4, ' ');
            else if (c >= ' ')
                _lines.back().push_back(char(c));
        }
        return Error::success();
    }

    bool handleOther(uint32_t pressed) override {
        constexpr size_t kStep = 10;
        if (pressed == key::kDown)
            _top = std::min(_top + kStep, _lines.size() - 1);
        else if (pressed == key::kUp)
            _top -= std::min(_top, kStep);
        else
            return false;
        return true;
    }

    void drawFile(Surface &screen) override {
        for (size_t i = 0; i < kRows && _top + i < _lines.size(); ++i)
            font::drawText(screen, kGap, kGap + int(i) * font::kLineHeight, text::windows1252ToUtf8(_lines[_top + i]),
                           {220, 220, 220});
    }

    std::string more() const override {
        return ", from line " + std::to_string(_top + 1) + " of " + std::to_string(_lines.size());
    }

private:
    std::vector<std::string> _lines;
    size_t _top = 0;
};

} // namespace

std::unique_ptr<Page> makeTextPage(const ViewerData &data) {
    return std::make_unique<TextPage>(data);
}

} // namespace reluva::jedi
