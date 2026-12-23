// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Scripts page: Mummy.mms's entries, and an entry's records.
//   Up/Down: previous/next   PageUp/PageDown: a page at a time   Home/End: first/last
//   Enter: the entry's records, or back to the entries   Backspace: back to the entries
//   C: the next entry of another class

#include "engines/scoobydoo/pages/pages.h"

#include "common/events.h"

#include <algorithm>

namespace reluva::scoobydoo {

namespace {

constexpr int kPageRows = 38;

class ScriptPage : public Page {
public:
    ScriptPage(Surface &screen, GameData &data) : _screen(screen), _data(data) {
        const ScriptFile &file = _data.scripts();
        for (size_t i = 0; i < file.entries().size(); ++i) {
            const ScriptEntry &e = file.entries()[i];
            _rows.push_back("#" + std::to_string(i) + " " + e.name + " [" + file.classOf(i).name + "] x" +
                            std::to_string(e.records));
        }
    }

    const char *name() const override { return "Scripts"; }
    size_t count() const override { return _rows.size(); }
    void activate(uint64_t) override { draw(); }

    void handleKey(uint32_t key, uint64_t) override {
        const ScriptFile &file = _data.scripts();
        int &at = _open ? _record : _entry;
        const int n = _open ? int(_records.size()) : int(_rows.size());
        switch (key) {
        case key::kDown:
            at = std::min(n - 1, at + 1);
            break;
        case key::kUp:
            at = std::max(0, at - 1);
            break;
        case key::kPageDown:
            at = std::min(n - 1, at + kPageRows);
            break;
        case key::kPageUp:
            at = std::max(0, at - kPageRows);
            break;
        case key::kHome:
            at = 0;
            break;
        case key::kEnd:
            at = std::max(0, n - 1);
            break;
        case key::kReturn:
            if (_open)
                _open = false;
            else
                open();
            break;
        case key::kBackspace:
            _open = false;
            break;
        case 'c':
            if (!_open) {
                const uint16_t cls = file.entries()[size_t(_entry)].classIndex;
                int e = _entry;
                while (e + 1 < n && file.entries()[size_t(e)].classIndex == cls)
                    ++e;
                _entry = e;
            }
            break;
        default:
            return;
        }
        draw();
    }

    std::string title() const override {
        return "Jinx at the Sphinx scripts: " + _data.scripts().entries()[size_t(_entry)].name;
    }

private:
    void open() {
        const ScriptFile &file = _data.scripts();
        const auto index = size_t(_entry);
        _records.clear();
        _record = 0;
        _error.clear();
        std::vector<uint8_t> data;
        if (Error e = file.read(index, data)) {
            _error = e.message;
        } else {
            for (uint32_t r = 0; r < file.entries()[index].records; ++r)
                _records.push_back(std::to_string(r) + ": " + file.recordText(index, data, r));
            std::vector<uint8_t> extra;
            if (!file.readExtra(index, extra) && !extra.empty())
                _records.push_back("and " + std::to_string(extra.size()) + " bytes after the records");
        }
        _open = true;
    }

    void draw() {
        const ScriptFile &file = _data.scripts();
        const ScriptEntry &e = file.entries()[size_t(_entry)];
        if (_open) {
            drawList(_screen, _records, _record);
            drawInfo(_screen, _rows[size_t(_entry)],
                     _error.empty() ? std::to_string(file.classOf(size_t(_entry)).recordSize) +
                                          " bytes a record   Enter: back to the entries"
                                    : _error);
        } else {
            drawList(_screen, _rows, _entry);
            drawInfo(_screen, std::to_string(_entry + 1) + "/" + std::to_string(_rows.size()) + " entries",
                     std::to_string(e.size) + " bytes   Enter: its records   C: the next class");
        }
    }

    Surface &_screen;
    GameData &_data;
    std::vector<std::string> _rows;
    int _entry = 0;
    bool _open = false;
    std::vector<std::string> _records;
    int _record = 0;
    std::string _error;
};

} // namespace

std::unique_ptr<Page> makeScriptPage(Surface &screen, GameData &data) {
    return std::make_unique<ScriptPage>(screen, data);
}

} // namespace reluva::scoobydoo
