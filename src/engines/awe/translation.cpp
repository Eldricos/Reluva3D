// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/translation.h"

#include "common/fs.h"
#include "common/mod_directory_archive.h"
#include "common/text.h"
#include "engines/awe/formats/tables.h"

#include <algorithm>
#include <mutex>
#include <set>
#include <utility>

namespace reluva::awe {

namespace {

bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && isSpace(s.front()))
        s.remove_prefix(1);
    while (!s.empty() && isSpace(s.back()))
        s.remove_suffix(1);
    return s;
}

// A cell as parseTable reads it, and where its text is in the table's.
struct Cell {
    size_t begin = 0;
    size_t end = 0;
    std::string value;
};

// The table's rows as parseTable gives them (blank ones left out, the
// headings first), with where each cell is; the same reading, so a row
// here is the row the game reads.
std::vector<std::vector<Cell>> cellsOf(std::string_view text) {
    std::vector<std::vector<Cell>> rows;
    std::vector<Cell> row;
    std::string cell;
    size_t begin = 0;
    bool quoted = false;
    bool rowHasText = false;
    bool first = true;
    const auto endCell = [&](size_t end) {
        // A row's CR stays with its line end.
        if (end > begin && end <= text.size() && text[end - 1] == '\r')
            end--;
        rowHasText |= !trim(cell).empty();
        row.push_back({begin, end, std::string(trim(cell))});
        cell.clear();
        begin = end;
    };
    const auto endRow = [&](size_t end) {
        endCell(end);
        if (first || rowHasText)
            rows.push_back(std::move(row));
        first = false;
        row.clear();
        rowHasText = false;
    };
    for (size_t i = 0; i < text.size(); i++) {
        const char c = text[i];
        if (quoted) {
            if (c == '"' && i + 1 < text.size() && text[i + 1] == '"')
                cell += '"', i++;
            else if (c == '"')
                quoted = false;
            else
                cell += c;
        } else if (c == '"' && trim(cell).empty()) {
            cell.clear();
            quoted = true;
        } else if (c == '\t') {
            endCell(i);
            begin = i + 1;
        } else if (c == '\n') {
            endRow(i);
            begin = i + 1;
        } else if (c != '\r') {
            cell += c;
        }
    }
    if (!cell.empty() || !row.empty())
        endRow(text.size());
    return rows;
}

std::string lower(std::string_view s) {
    return fs::toLower(std::string(s));
}

// The columns of text: each followed by its Translation ("Translation",
// "Line Translation"), not itself one, nor marked not to be.
std::vector<size_t> textColumns(const std::vector<Cell> &headings) {
    std::vector<size_t> columns;
    for (size_t i = 0; i + 1 < headings.size(); i++) {
        const std::string heading = lower(headings[i].value);
        if (lower(headings[i + 1].value).find("translation") != std::string::npos && !heading.empty() &&
            heading.find("translat") == std::string::npos)
            columns.push_back(i);
    }
    return columns;
}

// Which columns name a row: a line's Name, Conver., Thread and Nest, else
// the first.
std::vector<size_t> keyColumns(const std::vector<Cell> &headings) {
    std::map<std::string, size_t> at;
    for (size_t i = 0; i < headings.size(); i++)
        at.emplace(lower(headings[i].value), i);
    if (at.count("line") && at.count("name") && at.count("conver.") && at.count("thread") && at.count("nest"))
        return {at["name"], at["conver."], at["thread"], at["nest"]};
    return {0};
}

const std::string &valueAt(const std::vector<Cell> &row, size_t column) {
    static const std::string kNone;
    return column < row.size() ? row[column].value : kNone;
}

// Each row's key, as translatableText gives it; rows past the headings.
std::vector<std::string> rowKeys(const std::vector<std::vector<Cell>> &rows) {
    std::vector<std::string> keys;
    if (rows.empty())
        return keys;
    const auto columns = keyColumns(rows[0]);
    std::map<std::string, int> seen;
    for (size_t r = 1; r < rows.size(); r++) {
        std::string key;
        for (size_t c : columns)
            key += (key.empty() && c == columns.front() ? "" : " / ") + valueAt(rows[r], c);
        const int n = ++seen[key];
        keys.push_back(n == 1 ? key : key + " #" + std::to_string(n));
    }
    return keys;
}

bool isText(const std::string &value) {
    return !value.empty() && value != "0";
}

// The font the game draws a table's text in, by its use in Text\fonts.txt.
std::string fontOf(std::string_view file) {
    if (file.starts_with("text/dialogue/") || file.starts_with("text/movies/"))
        return "dialogue";
    if (file == "text/itemlist.txt")
        return "inventory item descriptions";
    if (file.starts_with("text/scrapbook/"))
        return "journal text";
    if (file == "text/navigation.txt")
        return "location descriptions";
    return {};
}

bool isTable(std::string_view file) {
    return file.starts_with("text/") && file.ends_with(".txt");
}

// A cell as the table's own are written: in quotes where a tab, a line
// end, a quote or a comma (a script's separator) is in it.
std::string cellText(std::string_view value) {
    std::string clean;
    for (char c : value)
        if (c != '\r')
            clean += c;
    if (clean.find_first_of("\t\n\",") == std::string::npos && trim(clean) == clean)
        return clean;
    std::string out = "\"";
    for (char c : clean)
        out += c == '"' ? std::string("\"\"") : std::string(1, c);
    return out + "\"";
}

std::vector<uint8_t> utf16(std::string_view utf8) {
    std::vector<uint8_t> out = {0xff, 0xfe};
    const auto unit = [&](uint32_t u) {
        out.push_back(uint8_t(u & 0xff));
        out.push_back(uint8_t(u >> 8));
    };
    for (size_t i = 0; i < utf8.size();) {
        const uint32_t c = text::nextUtf8(utf8, i);
        if (c >= 0x10000) {
            unit(0xd800 + ((c - 0x10000) >> 10));
            unit(0xdc00 + ((c - 0x10000) & 0x3ff));
        } else {
            unit(c);
        }
    }
    return out;
}

class TranslatedFiles : public Archive {
public:
    TranslatedFiles(std::unique_ptr<Archive> files, std::map<TranslationKey, std::string> applied,
                    std::shared_ptr<const Archive> pack)
        : _files(std::move(files)), _applied(std::move(applied)), _pack(std::move(pack)) {
        for (const auto &[key, text] : _applied)
            _tables.insert(key.file);
        if (_pack)
            for (std::string &font : packFonts(*_pack, *_files))
                _fonts.insert(std::move(font));
    }

    std::vector<std::string> list() const override { return _files->list(); }
    bool has(std::string_view name) const override { return _files->has(name); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const std::string file = normalizeArchiveName(name);
        if (_fonts.count(file))
            return _pack->read(file, out);
        if (!_tables.count(file))
            return _files->read(name, out);
        std::lock_guard lock(_mutex);
        const auto kept = _filled.find(file);
        if (kept != _filled.end()) {
            out = kept->second;
            return Error::success();
        }
        std::vector<uint8_t> table;
        if (Error e = _files->read(name, table))
            return e;
        std::vector<uint8_t> filled;
        if (Error e = fillTranslations(file, table, _applied, filled))
            return e;
        out = _filled.emplace(file, std::move(filled)).first->second;
        return Error::success();
    }
    std::string describe() const override { return _files->describe() + ", translated"; }
    const Archive &underlying() const override { return _files->underlying(); }

private:
    std::unique_ptr<Archive> _files;
    std::map<TranslationKey, std::string> _applied;
    std::set<std::string> _tables;
    std::shared_ptr<const Archive> _pack;
    std::set<std::string> _fonts;
    // Filled once each: the game reads some tables again at each act.
    mutable std::mutex _mutex;
    mutable std::map<std::string, std::vector<uint8_t>> _filled;
};

} // namespace

std::vector<TranslatableText> translatableText(const Archive &files) {
    std::vector<TranslatableText> out;
    for (const std::string &name : files.list()) {
        const std::string file = normalizeArchiveName(name);
        if (!isTable(file))
            continue;
        std::vector<uint8_t> data;
        if (files.read(name, data))
            continue;
        const auto rows = cellsOf(decodeText(data));
        if (rows.empty())
            continue;
        const auto columns = textColumns(rows[0]);
        if (columns.empty())
            continue;
        const auto keys = rowKeys(rows);
        // An item's name as itemlist.txt's Flipped Description isn't text:
        // a print card's names the card it matches (printsill's is
        // printfoscarelli), which the magnifier compares. Translated, the
        // match fails in Reluva, and likely in the original, whose reader
        // takes the Translation (0x420c6e). A name as a description
        // ("Gun" for gun) is shown.
        std::set<std::string> items;
        if (file == "text/itemlist.txt")
            for (size_t r = 1; r < rows.size(); r++)
                items.insert(fs::toLower(valueAt(rows[r], 0)));
        for (size_t r = 1; r < rows.size(); r++)
            for (size_t c : columns) {
                const std::string &value = valueAt(rows[r], c);
                if (isText(value) && !(rows[0][c].value == "Flipped Description" && items.count(fs::toLower(value))))
                    out.push_back({{file, keys[r - 1], rows[0][c].value}, value, fontOf(file)});
            }
    }
    return out;
}

Error fillTranslations(std::string_view file, const std::vector<uint8_t> &table,
                       const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
                       size_t *filled) {
    const std::string text = decodeText(table);
    const auto rows = cellsOf(text);
    if (rows.empty())
        return Error::fail(std::string(file) + ": no headings");
    const auto columns = textColumns(rows[0]);
    const auto keys = rowKeys(rows);
    // Each cell's text, in the table's order: over its Translation cell, or
    // after a row that stops short of one.
    struct Edit {
        size_t begin;
        size_t end;
        bool tab;
        const std::string *text;
    };
    std::vector<Edit> edits;
    for (size_t r = 1; r < rows.size(); r++)
        for (size_t c : columns) {
            const auto it = applied.find({std::string(file), keys[r - 1], rows[0][c].value});
            if (it == applied.end() || !isText(valueAt(rows[r], c)))
                continue;
            if (c + 1 < rows[r].size())
                edits.push_back({rows[r][c + 1].begin, rows[r][c + 1].end, false, &it->second});
            else
                edits.push_back({rows[r].back().end, rows[r].back().end, true, &it->second});
        }
    std::string result;
    size_t from = 0;
    for (const Edit &edit : edits) {
        result.append(text, from, edit.begin - from);
        if (edit.tab)
            result += '\t';
        result += cellText(*edit.text);
        from = edit.end;
    }
    result.append(text, from, std::string::npos);
    const size_t count = edits.size();
    out = utf16(result);
    if (filled)
        *filled = count;
    return Error::success();
}

Error translationProgress(const GameInfo &game, const std::filesystem::path &gameFolder,
                          const std::filesystem::path &packFolder, TranslationProgress &out) {
    std::unique_ptr<Archive> files;
    if (Error e = openGameFiles(&game, gameFolder, files))
        return e;
    TranslationPack pack;
    if (Error e = readTranslationFolder(packFolder, pack))
        return e;
    files = translatedFiles(std::move(files), {}, pack.files);
    // If fonts.txt can't be read, no letters are checked.
    GameFonts fonts;
    (void)fonts.load(*files);
    const auto text = translatableText(*files);
    out = translationProgress(checkTranslation(pack.lines, text, translationFonts(fonts)), text.size());
    return Error::success();
}

bool showsTranslations(std::string_view gameId) {
    return gameId == "motoe";
}

std::string translationTable(std::string_view file) {
    if (file.starts_with("text/dialogue/"))
        return "dialogue.tsv";
    if (file.starts_with("text/movies/"))
        return "movies.tsv";
    if (file.starts_with("text/scrapbook/"))
        return "journal.tsv";
    if (file == "text/itemlist.txt")
        return "items.tsv";
    if (file == "text/interface.txt")
        return "interface.tsv";
    if (file == "text/navigation.txt")
        return "exits.tsv";
    return "text.tsv";
}

std::vector<TranslationLine> exportTranslation(const std::vector<TranslatableText> &game,
                                               const std::vector<TranslationLine> &pack) {
    std::vector<TranslationLine> out = pack;
    std::set<TranslationKey> have;
    for (const auto &line : pack)
        have.insert(line.key);
    for (const auto &text : game)
        if (have.insert(text.key).second)
            out.push_back({text.key, text.english, {}, translationTable(text.key.file), 0});
    return out;
}

TranslationFonts translationFonts(const GameFonts &fonts, bool fallback) {
    TranslationFonts out;
    for (const TextStyle &style : fonts.styles())
        if (style.font && !out.count(style.use)) {
            const ttf::Font *font = style.font;
            out.emplace(style.use, [font, fallback](uint32_t c) {
                return font->hasLetter(c) || font->composes(c) || (fallback && font->fromFallback(c));
            });
        }
    return out;
}

TranslationMeasure translationMeasure(const GameFonts &fonts, int wrap) {
    TranslationMeasure out;
    const TextStyle *dialogue = fonts.style("dialogue");
    const TextStyle *exits = fonts.style("location descriptions");
    if (dialogue && dialogue->font)
        out.dialogueRows = [dialogue, wrap](const std::string &text) {
            return int(lineRows(*dialogue->font, dialogue->pixels, text, wrap).size());
        };
    if (exits && exits->font)
        out.exitWidth = [exits](const std::string &text) { return exits->font->width(text, exits->pixels); };
    return out;
}

std::vector<TranslationOverflow> overlongTranslations(const std::vector<TranslatableText> &game,
                                                      const std::map<TranslationKey, std::string> &applied,
                                                      const TranslationMeasure &measure) {
    const auto &rows = measure.dialogueRows;
    const auto &width = measure.exitWidth;
    int mostRows = 0;
    int widest = 0;
    for (const auto &text : game) {
        if (text.font == "dialogue" && rows)
            mostRows = std::max(mostRows, rows(text.english));
        else if (text.font == "location descriptions" && width)
            widest = std::max(widest, width(text.english));
    }
    std::vector<TranslationOverflow> out;
    for (const auto &text : game) {
        const auto it = applied.find(text.key);
        if (it == applied.end())
            continue;
        if (text.font == "dialogue" && rows) {
            if (const int n = rows(it->second); n > mostRows)
                out.push_back(
                    {text.key, std::to_string(n) + " rows; the game's lines take at most " + std::to_string(mostRows)});
        } else if (text.font == "location descriptions" && width) {
            if (const int w = width(it->second); w > widest)
                out.push_back({text.key, std::to_string(w) + " pixels wide; the game's labels at most " +
                                             std::to_string(widest)});
        }
    }
    return out;
}

std::unique_ptr<Archive> translatedFiles(std::unique_ptr<Archive> files, std::map<TranslationKey, std::string> applied,
                                         std::shared_ptr<const Archive> pack) {
    return std::make_unique<TranslatedFiles>(std::move(files), std::move(applied), std::move(pack));
}

std::vector<std::string> packFonts(const Archive &pack, const Archive &game) {
    std::set<std::string> theirs;
    for (const std::string &name : game.list())
        theirs.insert(normalizeArchiveName(name));
    std::vector<std::string> out;
    for (const std::string &name : pack.list()) {
        std::string file = normalizeArchiveName(name);
        if (file.starts_with("interface/fonts/") && theirs.count(file))
            out.push_back(std::move(file));
    }
    std::sort(out.begin(), out.end());
    return out;
}

Error readTranslationFolder(const std::filesystem::path &folder, TranslationPack &out) {
    auto files = std::make_shared<ModDirectoryArchive>();
    if (Error e = files->open(folder))
        return e;
    TranslationPack pack;
    if (Error e = readTranslationPack(*files, pack.lines))
        return e;
    pack.files = std::move(files);
    out = std::move(pack);
    return Error::success();
}

Error applyTranslation(const ContentSession &session, std::unique_ptr<Archive> &files, std::vector<std::string> *log) {
    const ContentTranslation *translation = session.translation();
    if (!translation)
        return Error::success();
    const std::string name = translation->info.name.empty() ? translation->info.id : translation->info.name;
    return applyTranslationFolder(translation->folder, name + " (" + translation->info.translationLanguage + ")", files,
                                  log);
}

Error applyTranslationFolder(const std::filesystem::path &folder, const std::string &name,
                             std::unique_ptr<Archive> &files, std::vector<std::string> *log) {
    TranslationPack pack;
    if (Error e = readTranslationFolder(folder, pack))
        return Error::fail("The translation " + name + " can't be read: " + e.message);
    const auto game = translatableText(*files);
    TranslationCheck check = checkTranslation(pack.lines, game);
    const auto fonts = packFonts(*pack.files, *files);
    if (log) {
        log->push_back("Translation: " + name + ", " + std::to_string(check.applied.size()) + " of the game's " +
                       std::to_string(game.size()) + " lines shown");
        if (!check.outOfDate.empty())
            log->push_back("Translation: " + std::to_string(check.outOfDate.size()) +
                           " lines out of date, shown in English (the game's text changed since)");
        if (!check.unknown.empty())
            log->push_back("Translation: " + std::to_string(check.unknown.size()) +
                           " lines for text the game doesn't have, left out");
        for (const std::string &font : fonts)
            log->push_back("Translation: its " + font + " in place of the game's");
    }
    files = translatedFiles(std::move(files), std::move(check.applied), pack.files);
    return Error::success();
}

} // namespace reluva::awe
