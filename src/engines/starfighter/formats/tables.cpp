// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/formats/tables.h"

#include "common/text.h"

#include <cstdlib>

namespace reluva::starfighter {

namespace {

using namespace text;

int whole(const std::string &s) {
    return int(std::strtol(s.c_str(), nullptr, 10));
}
float number(const std::string &s) {
    return std::strtof(s.c_str(), nullptr);
}

// A line's comma-separated columns; quotes keep commas in one.
std::vector<std::string> columnsOf(const std::string &line) {
    std::vector<std::string> out(1);
    bool quoted = false;
    for (const char c : line) {
        if (c == '"')
            quoted = !quoted;
        else if (c == ',' && !quoted)
            out.emplace_back();
        else
            out.back() += c;
    }
    return out;
}

} // namespace

std::string Settings::value(std::string_view name) const {
    for (auto it = values.rbegin(); it != values.rend(); ++it)
        if (equalsIgnoreCase(it->first, name))
            return it->second;
    return {};
}

Error readSettings(std::string_view text, Settings &out) {
    out = {};
    const std::vector<std::string> lines = split(text, '\n');
    for (size_t i = 0; i < lines.size(); ++i) {
        std::string line = trim(lines[i].substr(0, lines[i].find("//")));
        if (line.empty())
            continue;
        const size_t eq = line.find('=');
        if (eq == line.npos) {
            out = {};
            return Error::fail("line " + std::to_string(i + 1) + " isn't a setting");
        }
        out.values.emplace_back(trim(line.substr(0, eq)), trim(line.substr(eq + 1)));
    }
    return Error::success();
}

Error readCatalog(std::string_view text, std::vector<CatalogItem> &out) {
    out.clear();
    constexpr size_t kColumns = 12;
    const std::vector<std::string> lines = split(text, '\n');
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string line = trim(lines[i]);
        if (line.empty())
            continue;
        const std::vector<std::string> c = columnsOf(line);
        // One of the game's (testloop.catalog) starts without the columns' names.
        if (i == 0 && c[0] == "ItemID")
            continue;
        if (c.size() != kColumns) {
            out.clear();
            return Error::fail("line " + std::to_string(i + 1) + " hasn't 12 columns");
        }
        out.push_back({c[0], c[1], c[2], whole(c[3]) != 0, whole(c[4]), whole(c[5]), whole(c[6]), whole(c[7]),
                       whole(c[8]), whole(c[9]) != 0, whole(c[10]) != 0, number(c[11])});
    }
    return Error::success();
}

Error readFont(std::string_view text, Font &out) {
    out = {};
    Settings settings;
    if (Error err = readSettings(text, settings))
        return err;
    if (settings.value("FileType") != "font")
        return Error::fail("isn't a font");
    out.height = whole(settings.value("Height"));
    for (const auto &[name, value] : settings.values) {
        if (name.starts_with("Texture")) {
            out.pictures.push_back(value);
        } else if (name.starts_with("Char")) {
            const std::vector<std::string> v = split(value, ',');
            if (v.size() != 8 || whole(v[0]) < 0) {
                out = {};
                return Error::fail(name + " isn't right");
            }
            out.letters.push_back({whole(name.substr(4)), size_t(whole(v[0])), whole(v[1]), whole(v[2]), whole(v[3]),
                                   number(v[4]), number(v[5]), number(v[6]), number(v[7])});
        }
    }
    for (const Font::Letter &letter : out.letters)
        if (letter.picture >= out.pictures.size()) {
            out = {};
            return Error::fail("a letter's picture isn't there");
        }
    return Error::success();
}

} // namespace reluva::starfighter
