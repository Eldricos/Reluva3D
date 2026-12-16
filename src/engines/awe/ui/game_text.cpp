// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/ui/game_text.h"

#include "common/fs.h"
#include "engines/awe/formats/tables.h"
#include "engines/awe/ui/page.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace reluva::awe {

namespace {

// The fonts fonts.txt names, and the files of Interface/Fonts that hold
// them; Times New Roman and Courier New aren't shipped (Windows has them:
// systemFontFiles).
const char *fontFile(const std::string &name) {
    const std::string n = fs::toLower(name);
    if (n == "calisto mt")
        return "interface/fonts/calist.ttf";
    if (n == "arial narrow")
        return "interface/fonts/arialn.ttf";
    return "interface/fonts/arial.ttf";
}

// Where a font the game names but doesn't ship may be on this computer:
// Windows' own file (the game takes it from Windows), the same file on
// macOS or from Linux's core fonts packages, then Liberation's, made to the
// same measurements, so text sets and wraps the same.
std::vector<std::filesystem::path> systemFontFiles(const std::string &name, bool bold) {
    const std::string n = fs::toLower(name);
    struct Names {
        const char *win;
        const char *mac;
        const char *core;
        const char *coreLower;
        const char *liberation;
    };
    Names f;
    if (n == "times new roman")
        f = bold ? Names{"timesbd.ttf", "Times New Roman Bold.ttf", "Times_New_Roman_Bold.ttf", "timesbd.ttf",
                         "LiberationSerif-Bold.ttf"}
                 : Names{"times.ttf", "Times New Roman.ttf", "Times_New_Roman.ttf", "times.ttf",
                         "LiberationSerif-Regular.ttf"};
    else if (n == "courier new")
        f = bold ? Names{"courbd.ttf", "Courier New Bold.ttf", "Courier_New_Bold.ttf", "courbd.ttf",
                         "LiberationMono-Bold.ttf"}
                 : Names{"cour.ttf", "Courier New.ttf", "Courier_New.ttf", "cour.ttf", "LiberationMono-Regular.ttf"};
    else
        return {};
    std::vector<std::filesystem::path> out;
    for (const char *var : {"WINDIR", "SystemRoot"})
        if (const char *dir = std::getenv(var))
            out.push_back(std::filesystem::path(dir) / "Fonts" / f.win);
    for (const char *dir : {"/System/Library/Fonts/Supplemental", "/Library/Fonts"})
        out.push_back(std::filesystem::path(dir) / f.mac);
    if (const char *home = std::getenv("HOME"))
        out.push_back(std::filesystem::path(home) / "Library/Fonts" / f.mac);
    for (const char *dir :
         {"/usr/share/fonts/truetype/msttcorefonts", "/usr/share/fonts/msttcore", "/usr/share/fonts/msttcorefonts"})
        out.push_back(std::filesystem::path(dir) / f.core);
    for (const char *dir : {"/usr/share/fonts/TTF", "/usr/share/fonts/truetype/msttcorefonts"})
        out.push_back(std::filesystem::path(dir) / f.coreLower);
    const bool serif = n == "times new roman";
    for (const char *dir : {"/usr/share/fonts/truetype/liberation", "/usr/share/fonts/truetype/liberation2",
                            serif ? "/usr/share/fonts/liberation-serif" : "/usr/share/fonts/liberation-mono",
                            "/usr/share/fonts/liberation", "/usr/share/fonts/TTF", "/usr/local/share/fonts"})
        out.push_back(std::filesystem::path(dir) / f.liberation);
    return out;
}

} // namespace

Error GameFonts::load(const Archive &files, const std::vector<GameFont> &fixed) {
    auto loadFont = [&](const std::string &file) -> ttf::Font * {
        auto it = _fonts.find(file);
        if (it == _fonts.end()) {
            std::vector<uint8_t> bytes;
            auto font = std::make_unique<ttf::Font>();
            if (files.read(file, bytes) || font->load(std::move(bytes)))
                font.reset();
            it = _fonts.emplace(file, std::move(font)).first;
        }
        return it->second.get();
    };
    if (!fixed.empty()) {
        for (const GameFont &f : fixed) {
            TextStyle s;
            s.use = f.use;
            s.fontName = f.file;
            s.points = f.points;
            s.bold = f.bold;
            s.font = loadFont(f.file);
            s.pixels = s.font ? s.font->sizeForPoints(s.points) : s.points;
            _styles.push_back(std::move(s));
        }
        return Error::success();
    }
    std::vector<uint8_t> data;
    if (Error e = files.read("text/fonts.txt", data))
        return e;
    // The fonts in Interface/Fonts by their family and style names, as
    // Windows has them once added: Evil Under the Sun adds every one
    // (euts.exe 0x41640a), Orient Express its three (motoe.exe 0x413883).
    struct Face {
        std::string file;
        std::string family;
        std::string style;
    };
    std::vector<Face> faces;
    for (const std::string &file : listFiles(files, {"interface/fonts/"}, {".ttf"}))
        if (const ttf::Font *f = loadFont(fs::toLower(file)))
            faces.push_back({fs::toLower(file), fs::toLower(f->familyName()), fs::toLower(f->styleName())});
    // The face of that family in the style asked for, else its first;
    // else by Orient Express's names.
    auto faceFile = [&](const std::string &name, bool bold, bool italic) {
        const std::string family = fs::toLower(name);
        const std::string style = bold && italic ? "bold italic" : bold ? "bold" : italic ? "italic" : "regular";
        const Face *found = nullptr;
        for (const Face &f : faces)
            if (f.family == family && (!found || f.style == style))
                found = &f;
        return found ? found->file : std::string(fontFile(name));
    };
    const Table t = parseTable(decodeText(data));
    // Two kinds of row under the same headings: a font (name, size, "bold"
    // or not, "shadow" or not, its use), then colours (A, R, G, B, use).
    for (const auto &row : t.rows) {
        if (row.size() < 5)
            continue;
        char *end = nullptr;
        const long first = std::strtol(row[0].c_str(), &end, 10);
        if (end && *end == 0 && !row[0].empty()) {
            const Color c{uint8_t(std::atoi(row[1].c_str())), uint8_t(std::atoi(row[2].c_str())),
                          uint8_t(std::atoi(row[3].c_str()))};
            _colours.emplace_back(fs::toLower(row[4]), c);
            _alphas.push_back(uint8_t(std::clamp<long>(first, 0, 255)));
            if (fs::toLower(row[4]) == "text shadow")
                _shadow = c;
            continue;
        }
        TextStyle s;
        s.fontName = row[0];
        s.points = float(std::atof(row[1].c_str()));
        // "bold", "italic" (Evil Under the Sun's ego dialogue): 0x4169bc.
        s.bold = fs::toLower(row[2]).find("bold") != std::string::npos;
        s.italic = fs::toLower(row[2]).find("italic") != std::string::npos;
        s.shadow = fs::toLower(row[3]) == "shadow";
        s.use = fs::toLower(row[4]);
        s.font = loadFont(faceFile(s.fontName, s.bold, s.italic));
        // Not shipped (the newspaper's Times New Roman, the fingerprint
        // cards' Courier New): this computer's, else Arial.
        if (const auto candidates = systemFontFiles(s.fontName, s.bold); !candidates.empty()) {
            s.font = nullptr;
            for (const auto &path : candidates) {
                const std::string key = path.string();
                auto it = _fonts.find(key);
                if (it == _fonts.end()) {
                    std::unique_ptr<ttf::Font> font;
                    std::ifstream in(path, std::ios::binary);
                    if (in) {
                        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                                   std::istreambuf_iterator<char>());
                        font = std::make_unique<ttf::Font>();
                        if (font->load(std::move(bytes)))
                            font.reset();
                    }
                    it = _fonts.emplace(key, std::move(font)).first;
                }
                if (it->second) {
                    s.font = it->second.get();
                    s.boldFace = s.bold;
                    break;
                }
            }
        }
        if (!s.font)
            s.font = loadFont("interface/fonts/arial.ttf");
        s.pixels = s.font ? s.font->sizeForPoints(s.points) : s.points;
        _styles.push_back(std::move(s));
    }
    return Error::success();
}

const TextStyle *GameFonts::style(std::string_view use) const {
    const std::string want = fs::toLower(use);
    for (const TextStyle &s : _styles)
        if (s.use.rfind(want, 0) == 0)
            return &s;
    return nullptr;
}

Color GameFonts::colour(std::string_view use, Color fallback) const {
    const std::string want = fs::toLower(use);
    for (const auto &[u, c] : _colours)
        if (u == want)
            return c;
    return fallback;
}

Color GameFonts::colourAt(size_t index, Color fallback) const {
    return index < _colours.size() ? _colours[index].second : fallback;
}

int TextStyle::width(std::string_view utf8) const {
    return font ? font->width(utf8, pixels, spacing()) : 0;
}

int GameFonts::draw(Surface &dst, const TextStyle &style, int x, int y, std::string_view utf8, Color colour,
                    uint8_t alpha) const {
    if (!style.font)
        return x;
    if (style.shadow)
        style.font->draw(dst, x + 1, y + 1, utf8, style.pixels, _shadow, alpha, style.spacing());
    // No bold font is shipped: drawn twice, a pixel apart, each character
    // a pixel wider (unless the font is a bold face itself). Windows' own
    // bold, as the games' text goes through GDI (euts.exe 0x443d10,
    // CreateFontIndirectW): the notebook's bold "Documents" is 90 pixels
    // of ink in the longplay, wider than its 86 of regular advances
    // (docs/engines/awe/games/euts/systems/interface.md).
    const float spacing = style.spacing();
    if (spacing > 0)
        style.font->draw(dst, x + 1, y, utf8, style.pixels, colour, alpha, spacing);
    return style.font->draw(dst, x, y, utf8, style.pixels, colour, alpha, spacing);
}

std::vector<Subtitle> parseSubtitles(std::string_view text) {
    std::vector<Subtitle> out;
    const Table t = parseTable(text);
    const int name = t.column("Name");
    const int speaker = t.column("Speaker");
    const int line = t.column("Line");
    const int duration = t.column("Duration");
    if (line < 0 || duration < 0)
        return out;
    for (size_t r = 0; r < t.rows.size(); r++) {
        Subtitle s;
        s.name = name < 0 ? std::string() : t.cell(r, name);
        s.speaker = t.cell(r, speaker);
        // The speaker cells have stray spaces ("Moinsieur Bouc ").
        while (!s.speaker.empty() && s.speaker.back() == ' ')
            s.speaker.pop_back();
        s.line = t.cell(r, line);
        const std::string &d = t.cell(r, duration);
        char *end = nullptr;
        s.start = std::strtod(d.c_str(), &end);
        if (!end || *end != ',' || s.line.empty())
            continue;
        s.end = s.start + std::strtod(end + 1, nullptr);
        out.push_back(std::move(s));
    }
    return out;
}

std::vector<Subtitle> moviesOwn(std::vector<Subtitle> all, const std::string &movie) {
    all.erase(std::remove_if(all.begin(), all.end(),
                             [&](const Subtitle &s) { return !s.name.empty() && fs::toLower(s.name) != movie; }),
              all.end());
    return all;
}

// Text's rows as the game makes them (0x43d9b0 counts a dialogue line's,
// 0x43db80 draws a line, a choice or a movie subtitle; 0x414c30 counts and
// 0x414720 draws interface text, by the same rule): its words, split at spaces, added to the row with a space
// between, two after a word ending in '.', '!' or '?'; a word that would
// take the row past `width` (the row, the word and a space, measured
// apart) starts the next.
std::vector<std::string> gameRows(ttf::Font &font, float pixels, const std::string &text, int width) {
    const int space = font.width(" ", pixels);
    auto sentenceEnd = [](const std::string &row) {
        return !row.empty() && (row.back() == '.' || row.back() == '!' || row.back() == '?');
    };
    std::vector<std::string> rows;
    std::string row;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find(' ', start);
        if (end == std::string::npos)
            end = text.size();
        const std::string word = text.substr(start, end - start);
        start = end + 1;
        if (word.empty())
            continue;
        int w = font.width(row, pixels) + font.width(word, pixels) + space;
        if (sentenceEnd(row))
            w += space;
        if (w > width) {
            rows.push_back(row);
            row = word;
            continue;
        }
        if (!row.empty())
            row += sentenceEnd(row) ? "  " : " ";
        row += word;
    }
    rows.push_back(row);
    return rows;
}

std::vector<std::string> lineRows(ttf::Font &font, float pixels, const std::string &text, int width) {
    if (font.width(text, pixels) <= width)
        return {text};
    return gameRows(font, pixels, text, width);
}

} // namespace reluva::awe
