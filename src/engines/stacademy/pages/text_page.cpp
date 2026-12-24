// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Text page: the scripts' instructions, the strings, the star systems,
// and everything the game keeps as text.
//   Left/Right: a page back, on

#include "common/events.h"
#include "engines/stacademy/formats/scripts.h"
#include "engines/stacademy/formats/strings.h"
#include "engines/stacademy/formats/systems.h"
#include "engines/stacademy/pages/pages.h"

#include <algorithm>
#include <cstdio>

namespace reluva::stacademy {

namespace {

constexpr size_t kLineLength = 100; // characters that fit in the view

// `text` over as many rows as it needs, broken at spaces.
void addWrapped(std::vector<std::string> &rows, std::string text, const std::string &indent) {
    while (text.size() > kLineLength) {
        size_t at = text.rfind(' ', kLineLength);
        if (at == std::string::npos || at <= indent.size())
            at = kLineLength;
        rows.push_back(text.substr(0, at));
        text = indent + text.substr(text[at] == ' ' ? at + 1 : at);
    }
    rows.push_back(std::move(text));
}

class TextPage : public Page {
public:
    TextPage(Surface &screen, const GameFiles &files)
        : Page(screen, files,
               files.namesOf({".int", ".sdb", ".sys", ".shp", ".obj", ".sdf", ".mdf", ".dbe", ".dbi", ".dmg", ".net",
                              ".cfg", ".kbf", ".txt", ".ini", ".lws"})) {}

    const char *name() const override { return "Text"; }

protected:
    Error load(const std::vector<uint8_t> &data, uint64_t nowMs) override {
        (void)nowMs;
        _rows.clear();
        _first = 0;
        _about = "text";
        const std::string name = normalizeArchiveName(file());
        const std::string extension = name.substr(name.size() - 4);
        if (isScript(data.data(), data.size())) {
            Script script;
            if (Error e = readScript(data.data(), data.size(), script))
                return e;
            for (std::string &line : disassemble(script))
                addWrapped(_rows, std::move(line), "        ");
            _about = "a script of " + std::to_string(script.procedures.size()) + " procedures and " +
                     std::to_string(script.ops.size()) + " instructions";
        } else if (extension == ".sdb") {
            std::vector<std::string> strings;
            if (Error e = readStrings(data.data(), data.size(), strings))
                return e;
            for (size_t i = 0; i < strings.size(); ++i)
                addWrapped(_rows, std::to_string(i) + ": " + strings[i], "    ");
            _about = std::to_string(strings.size()) + " strings";
        } else if (extension == ".sys") {
            StarSystem system;
            if (Error e = readSystem(data.data(), data.size(), system))
                return e;
            addSystem(system);
            _about = "a star system";
        } else {
            std::string line;
            for (const uint8_t c : data) {
                if (c == '\n') {
                    addWrapped(_rows, std::move(line), "    ");
                    line.clear();
                } else if (c == '\t') {
                    line += "    ";
                } else if (c >= ' ' && c < 127) {
                    line += char(c);
                }
            }
            if (!line.empty())
                addWrapped(_rows, std::move(line), "    ");
        }
        return Error::success();
    }

    bool pageKey(uint32_t key, uint64_t nowMs) override {
        (void)nowMs;
        if (key == key::kLeft)
            _first = _first > kRowsShown ? _first - kRowsShown : 0;
        else if (key == key::kRight && _first + kRowsShown < _rows.size())
            _first += kRowsShown;
        else
            return false;
        return true;
    }

    void drawView() override { drawRows(screen(), _rows, _first); }

    std::vector<std::string> info() const override {
        return {_about, "Row " + std::to_string(_first + 1) + " of " + std::to_string(_rows.size()) +
                            "   Left/Right: a page back, on"};
    }

private:
    void addSystem(const StarSystem &system) {
        _rows.push_back(system.name);
        std::string place = "Place:";
        for (const uint32_t value : system.place)
            place += " " + std::to_string(value);
        _rows.push_back(place);
        char line[200];
        for (const SystemBody &body : system.bodies) {
            std::snprintf(line, sizeof line, "%s%s %s, drawn as %s, at %g %g %g",
                          body.kind == SystemBody::Kind::kMoon ? "    " : "", bodyKindName(body.kind),
                          body.name.c_str(), body.object.c_str(), double(body.position[0]), double(body.position[1]),
                          double(body.position[2]));
            addWrapped(_rows, line, "        ");
        }
    }

    std::vector<std::string> _rows;
    size_t _first = 0;
    std::string _about;
};

} // namespace

std::unique_ptr<Page> makeTextPage(Surface &screen, const GameFiles &files) {
    return std::make_unique<TextPage>(screen, files);
}

} // namespace reluva::stacademy
