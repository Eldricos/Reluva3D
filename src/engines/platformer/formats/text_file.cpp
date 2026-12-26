// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/text_file.h"

#include "common/save_replace.h"
#include "common/text.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <span>

namespace reluva::platformer {

Error splitSections(std::string_view text, std::vector<TextSection> &out, size_t maxBytes) {
    out.clear();
    if (text.size() > maxBytes)
        return Error::fail("the file is too large");
    // A byte-order mark, as some editors on Windows start UTF-8 with, isn't part of the first line.
    if (text.starts_with("\xEF\xBB\xBF"))
        text.remove_prefix(3);
    int number = 0;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos)
            end = text.size();
        const std::string line = text::trim(text.substr(at, end - at));
        at = end + 1;
        ++number;
        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;
        if (line.front() == '[') {
            if (line.back() != ']' || line.size() < 3)
                return Error::fail(text::format("line %d: a section's name is in [brackets]", number));
            out.push_back({line.substr(1, line.size() - 2), {}, {}, number});
            continue;
        }
        if (out.empty())
            return Error::fail(text::format("line %d: outside any [section]", number));
        out.back().lines.push_back(line);
        out.back().lineNumbers.push_back(number);
    }
    return Error::success();
}

void UnusedLines::addKey(const std::string &section, const std::string &line) {
    keys.push_back({section, line});
}

void UnusedLines::addSection(const TextSection &section) {
    sections.push_back({section.name, section.lines});
}

std::string UnusedLines::keysOf(const std::string &section) const {
    std::string out;
    for (const auto &[name, line] : keys)
        if (name == section)
            out += line + "\n";
    return out;
}

std::string UnusedLines::writeSections() const {
    std::string out;
    for (const auto &[name, lines] : sections) {
        out += "\n[" + name + "]\n";
        for (const std::string &line : lines)
            out += line + "\n";
    }
    return out;
}

bool keyValue(std::string_view line, std::string &key, std::string &value) {
    const size_t eq = line.find('=');
    if (eq == std::string_view::npos)
        return false;
    key = text::trim(line.substr(0, eq));
    value = text::trim(line.substr(eq + 1));
    return !key.empty();
}

bool splitWords(std::string_view line, std::vector<std::string> &out) {
    out.clear();
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
            ++i;
        if (i >= line.size())
            break;
        std::string word;
        bool quoted = false;
        while (i < line.size() && (quoted || (line[i] != ' ' && line[i] != '\t'))) {
            const char c = line[i++];
            if (c == '"') {
                quoted = !quoted;
            } else if (quoted && c == '\\' && i < line.size()) {
                const char e = line[i++];
                word += e == 'n' ? '\n' : e;
            } else {
                word += c;
            }
        }
        if (quoted)
            return false;
        out.push_back(std::move(word));
    }
    return true;
}

std::string quoteWord(std::string_view value) {
    const bool plain = !value.empty() && value.find_first_of(" \t\"\\\n=") == std::string_view::npos;
    if (plain)
        return std::string(value);
    std::string out = "\"";
    for (const char c : value) {
        if (c == '"' || c == '\\')
            out += '\\';
        if (c == '\n')
            out += "\\n";
        else
            out += c;
    }
    return out + "\"";
}

std::string nearestName(std::string_view name, const std::vector<std::string> &names, int most) {
    // Levenshtein distance, a row at a time.
    const auto distance = [](std::string_view a, std::string_view b) {
        std::vector<int> row(b.size() + 1);
        for (size_t j = 0; j <= b.size(); ++j)
            row[j] = int(j);
        for (size_t i = 1; i <= a.size(); ++i) {
            int diagonal = row[0];
            row[0] = int(i);
            for (size_t j = 1; j <= b.size(); ++j) {
                const int above = row[j];
                row[j] = std::min({row[j] + 1, row[j - 1] + 1, diagonal + (a[i - 1] == b[j - 1] ? 0 : 1)});
                diagonal = above;
            }
        }
        return row[b.size()];
    };
    std::string best;
    int bestDistance = most + 1;
    bool tied = false;
    for (const std::string &candidate : names) {
        const int d = distance(name, candidate);
        if (d < bestDistance) {
            best = candidate;
            bestDistance = d;
            tied = false;
        } else if (d == bestDistance) {
            tied = true;
        }
    }
    return tied ? std::string() : best;
}

bool parseNumber(std::string_view text, int &out, int min, int max) {
    long long value = 0;
    const char *end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, value);
    if (ec != std::errc() || ptr != end || text.empty() || value < min || value > max)
        return false;
    out = int(value);
    return true;
}

bool parseColor(std::string_view text, Color &out) {
    if (text.size() != 7 || text[0] != '#')
        return false;
    unsigned value = 0;
    const auto [ptr, ec] = std::from_chars(text.data() + 1, text.data() + 7, value, 16);
    if (ec != std::errc() || ptr != text.data() + 7)
        return false;
    out = {uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value)};
    return true;
}

std::string formatColor(Color c) {
    return text::format("#%02x%02x%02x", c.r, c.g, c.b);
}

bool readText(const std::filesystem::path &path, std::string &out, size_t maxBytes) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec || size > maxBytes)
        return false;
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    out.assign(size_t(size), '\0');
    in.read(out.data(), std::streamsize(size));
    return bool(in) || size == 0;
}

Error writeText(const std::filesystem::path &path, std::string_view text) {
    const std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t *>(text.data()), text.size());
    if (!replaceSaveFile(path, bytes))
        return Error::fail("can't write " + path.filename().string());
    return Error::success();
}

bool plainFileName(std::string_view name) {
    if (name.empty() || name.size() > 64 || name[0] == '.')
        return false;
    for (const char c : name)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
              c == '.'))
            return false;
    return name.find("..") == std::string_view::npos;
}

} // namespace reluva::platformer
