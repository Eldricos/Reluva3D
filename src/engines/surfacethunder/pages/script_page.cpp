// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of scripts: a .gle listed node by node, or a .slg
// drawn as its editor laid it out.

#include "common/events.h"
#include "common/text.h"
#include "engines/surfacethunder/formats/script.h"
#include "engines/surfacethunder/pages/pages.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>

namespace reluva::surfacethunder {

namespace {

constexpr Color kBackground{16, 16, 24};
constexpr Color kText{220, 220, 220};
constexpr Color kDim{140, 140, 150};
constexpr Color kOn1{90, 200, 90};
constexpr Color kOn2{220, 90, 80};
constexpr Color kBox{60, 60, 80};
constexpr int kRowH = 12;
constexpr int kTop = 6;
constexpr int kMaxBoxW = 110;
constexpr int kBoxH = 24;

void plot(Surface &s, int x, int y, Color c) {
    if (x < 0 || y < 0 || x >= s.w || y >= s.h - 14)
        return;
    uint8_t *p = s.row(y) + x * 4;
    p[0] = c.r;
    p[1] = c.g;
    p[2] = c.b;
    p[3] = 255;
}

void line(Surface &s, int x0, int y0, int x1, int y1, Color c) {
    const int steps = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
    for (int i = 0; i <= steps; ++i)
        plot(s, x0 + (steps ? (x1 - x0) * i / steps : 0), y0 + (steps ? (y1 - y0) * i / steps : 0), c);
}

/** One node as a line of text: its number, command, numbers and where it goes. */
std::string describe(size_t i, const Script::Node &n) {
    char buf[128];
    std::snprintf(buf, sizeof(buf), "%3zu  %-14s %6d %3d   1: %3d  2: %3d", i, n.command.c_str(), n.argument, n.second,
                  n.next[0], n.next[1]);
    return buf;
}

/** The .gle and .slg scripts: Up/Down scroll a long list. */
class ScriptPage : public Page {
public:
    explicit ScriptPage(const ViewerData &data) : _files(data.filesEnding({".gle", ".slg"})) {}

    const char *name() const override { return "Scripts"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right, Up/Down: scroll"; }

    bool handleKey(uint32_t pressed) override {
        if (stepIndex(pressed, _files.size(), _index)) {
            _loaded = false;
            _top = 0;
            return true;
        }
        if (pressed == key::kDown)
            _top += 10;
        else if (pressed == key::kUp)
            _top = std::max(0, _top - 10);
        else
            return false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        const FileRef &file = _files[_index];
        std::string status = itemLine(_index, _files.size(), file);
        load(file);
        if (!_error.empty()) {
            drawStatus(screen, status + "  " + _error);
            return;
        }
        status += "  " + std::to_string(_script.nodes.size()) + " nodes";
        if (!_script.labels.empty())
            status += ", " + std::to_string(_script.labels.size()) + " labels";
        if (!_script.note.empty())
            status += ", note \"" + _script.note + "\"";
        if (!_script.nodes.empty() && _script.nodes[0].place)
            drawGraph(screen);
        else
            drawList(screen);
        drawStatus(screen, status);
    }

private:
    void load(const FileRef &file) {
        if (_loaded)
            return;
        _loaded = true;
        std::vector<uint8_t> bytes;
        Error err = file.read(bytes);
        const bool layout = text::toLower(file.entry->name).ends_with(".slg");
        if (!err)
            err = layout ? parseScriptLayout(bytes, _script) : parseScript(bytes, _script);
        _error = err ? err.message : "";
    }

    void drawList(Surface &s) {
        const int rows = (s.h - 14 - 2 * kTop) / kRowH;
        _top = std::min(_top, std::max(0, int(_script.nodes.size()) - rows));
        for (int r = 0; r < rows && size_t(_top + r) < _script.nodes.size(); ++r) {
            const size_t i = size_t(_top + r);
            font::drawText(s, 8, kTop + r * kRowH, describe(i, _script.nodes[i]), kText);
        }
        int y = kTop;
        for (size_t l = 0; l < _script.labels.size(); ++l, y += kRowH)
            font::drawText(s, 560, y, "LABEL " + std::to_string(l) + ": node " + std::to_string(_script.labels[l]),
                           kDim);
    }

    // The editor's places scaled to fit, each node a box, a line to where it goes on 1 and on 2.
    void drawGraph(Surface &s) {
        uint32_t x0 = UINT32_MAX;
        uint32_t y0 = UINT32_MAX;
        uint32_t x1 = 0;
        uint32_t y1 = 0;
        for (const Script::Node &n : _script.nodes) {
            x0 = std::min(x0, (*n.place)[0]);
            y0 = std::min(y0, (*n.place)[1]);
            x1 = std::max(x1, (*n.place)[0]);
            y1 = std::max(y1, (*n.place)[1]);
        }
        const float sx = float(s.w - kMaxBoxW - 20) / float(std::max(1u, x1 - x0));
        const float sy = float(s.h - 14 - kBoxH - 20) / float(std::max(1u, y1 - y0));
        const float scale = std::min({sx, sy, 2.0f});
        // The editor puts nodes on a grid of 0x40, side by side two steps apart.
        const int boxW = std::clamp(int(128 * scale) - 6, 40, kMaxBoxW);
        auto at = [&](const Script::Node &n) {
            return std::pair<int, int>{10 + int(float((*n.place)[0] - x0) * scale),
                                       10 + int(float((*n.place)[1] - y0) * scale)};
        };
        for (const Script::Node &n : _script.nodes)
            for (size_t k = 0; k < 2; ++k)
                if (n.next[k] >= 0 && size_t(n.next[k]) < _script.nodes.size()) {
                    const auto [ax, ay] = at(n);
                    const auto [bx, by] = at(_script.nodes[size_t(n.next[k])]);
                    line(s, ax + boxW / 2, ay + kBoxH, bx + boxW / 2, by, k == 0 ? kOn1 : kOn2);
                }
        for (size_t i = 0; i < _script.nodes.size(); ++i) {
            const Script::Node &n = _script.nodes[i];
            const auto [x, y] = at(n);
            fillRect(s, x, y, boxW, kBoxH, kBox);
            font::drawText(s, x + 3, y + 2, n.command, kText);
            font::drawText(s, x + 3, y + 13,
                           "#" + std::to_string(i) + "  " + std::to_string(n.argument) +
                               (n.second ? ", " + std::to_string(n.second) : ""),
                           kDim);
        }
    }

    std::vector<FileRef> _files;
    size_t _index = 0;
    bool _loaded = false;
    Script _script;
    std::string _error;
    int _top = 0;
};

} // namespace

std::unique_ptr<Page> makeScriptPage(const ViewerData &data) {
    return std::make_unique<ScriptPage>(data);
}

} // namespace reluva::surfacethunder
