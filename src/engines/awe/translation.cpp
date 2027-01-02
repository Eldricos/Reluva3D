// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/translation.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/awe/formats/tables.h"
#include "image/image.h"

#include <algorithm>
#include <cstdlib>
#include <optional>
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

// And Then There Were None's text (T9). Its tables have no Translation
// columns the game reads (its dialogue's Line Translation is all "0", and
// GameInfo::dialogue.translation is off), so a pack's line is written
// over the English in the cell the game shows, as each of Reluva's
// readers reads it.
enum class AttwnFile : uint8_t { kNone, kDialogue, kItems, kJournal, kInterface };

AttwnFile attwnFile(std::string_view file) {
    if (!file.ends_with(".txt"))
        return AttwnFile::kNone;
    // dialogue/*/events/ are scripts.
    if (file.starts_with("dialogue/") && file.find("/events/") == std::string_view::npos)
        return AttwnFile::kDialogue;
    if (file == "text/itemlist.txt")
        return AttwnFile::kItems;
    for (const char *table :
         {"text/journal/general.txt", "text/journal/characters.txt", "text/journal/docs.txt", "text/journal/books.txt"})
        if (file == table)
            return AttwnFile::kJournal;
    if (file == "text/interface.txt")
        return AttwnFile::kInterface;
    return AttwnFile::kNone;
}

// How a cell's reader takes quotes off: parseTable's (a cell in quotes, ""
// for a quote; the dialogue), the journal's (the two at its ends), both
// (the inventory's, the table's then its own), or not at all
// (interface.txt).
enum class Quotes : uint8_t { kTable, kEnds, kTableEnds, kNone };

// A line of the game's, and the cells it's in: a sub-heading is in every
// row under it.
struct AttwnLine {
    TranslatableText text;
    std::vector<std::pair<size_t, size_t>> cells;
    Quotes quotes = Quotes::kTable;
};

std::string ends(std::string s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"')
        s = s.substr(1, s.size() - 2);
    return s;
}

// The key a row gets: its parts, and " #2" on for the second with them.
std::string numbered(std::map<std::string, int> &seen, const std::string &key) {
    const int n = ++seen[key];
    return n == 1 ? key : key + " #" + std::to_string(n);
}

std::vector<AttwnLine> attwnLines(const std::string &file, const std::string &text) {
    std::vector<AttwnLine> out;
    const AttwnFile kind = attwnFile(file);
    std::map<std::string, int> seen;
    if (kind == AttwnFile::kDialogue || kind == AttwnFile::kItems) {
        const auto rows = cellsOf(text);
        // By position, as DialogueBook::add and the inventory read them
        // (0x431160, 0x41b220): a dialogue line its Name, Conver., Thread
        // and Nest, in the Line column; an item its Item Name, in its
        // In-game Item Description.
        const size_t column = kind == AttwnFile::kDialogue ? 7 : 6;
        if (rows.empty() || rows[0].size() <= column)
            return out;
        for (size_t r = 1; r < rows.size(); r++) {
            const std::string &value = valueAt(rows[r], column);
            if (!isText(value) || column >= rows[r].size())
                continue;
            std::string key;
            if (kind == AttwnFile::kDialogue) {
                if (valueAt(rows[r], 0).empty())
                    continue;
                key = valueAt(rows[r], 0) + " / " + valueAt(rows[r], 2) + " / " + valueAt(rows[r], 3) + " / " +
                      valueAt(rows[r], 4);
            } else {
                key = valueAt(rows[r], 1);
            }
            AttwnLine line;
            line.text = {{file, numbered(seen, key), rows[0][column].value},
                         kind == AttwnFile::kItems ? ends(value) : value,
                         kind == AttwnFile::kDialogue ? "dialogue" : "font 6"};
            line.cells = {{rows[r][column].begin, rows[r][column].end}};
            line.quotes = kind == AttwnFile::kItems ? Quotes::kTableEnds : Quotes::kTable;
            out.push_back(std::move(line));
        }
        return out;
    }
    // Lines, read as Journal and ScenePage::interfaceText read them: the
    // journal's after its first, by tabs, those under 10 letters left out
    // (0x41c360); interface.txt's each "tag=text".
    std::map<std::string, size_t> headings;
    bool first = kind == AttwnFile::kJournal;
    for (size_t at = 0; at < text.size();) {
        const size_t lineEnd = std::min(text.find('\n', at), text.size());
        size_t end = lineEnd;
        while (end > at && (text[end - 1] == '\r' || text[end - 1] == (kind == AttwnFile::kJournal ? '\t' : ' ')))
            end--;
        const size_t begin = at;
        at = lineEnd + 1;
        if (first) {
            first = false;
            continue;
        }
        const std::string_view line(text.data() + begin, end - begin);
        if (kind == AttwnFile::kInterface) {
            const size_t eq = line.find('=');
            if (eq == std::string_view::npos || eq + 1 >= line.size())
                continue;
            AttwnLine l;
            // No font: the loading screen's two, the map bar's, and others.
            l.text = {{file, std::string(line.substr(0, eq)), ""}, std::string(line.substr(eq + 1)), ""};
            l.cells = {{begin + eq + 1, end}};
            l.quotes = Quotes::kNone;
            out.push_back(std::move(l));
            continue;
        }
        if (line.size() < 10)
            continue;
        std::vector<std::pair<size_t, size_t>> cells;
        for (size_t from = 0;;) {
            const size_t tab = line.find('\t', from);
            cells.emplace_back(begin + from, begin + (tab == std::string_view::npos ? line.size() : tab));
            if (tab == std::string_view::npos)
                break;
            from = tab + 1;
        }
        if (cells.size() < 3)
            continue;
        const auto cellText = [&](size_t i) {
            return ends(text.substr(cells[i].first, cells[i].second - cells[i].first));
        };
        const std::string heading = cellText(0);
        const std::string entry = cellText(2);
        // A heading once for all its rows: the journal lists an entry
        // under the heading it has, and leaves out one the heading before
        // it has in it (0x41c84e).
        if (!heading.empty()) {
            const auto [it, added] = headings.emplace(heading, out.size());
            if (added)
                out.push_back({{{file, heading, "Sub-Heading"}, heading, "font 5"}, {}, Quotes::kEnds});
            out[it->second].cells.push_back(cells[0]);
        }
        if (!entry.empty())
            out.push_back({{{file, numbered(seen, heading), "Entry"}, entry, "font 4"}, {cells[2]}, Quotes::kEnds});
    }
    return out;
}

// A translation as the cell's reader takes it back: no tab nor line end,
// which would end the cell or the row; a quote at its start kept.
std::string attwnCell(std::string_view translation, Quotes quotes) {
    std::string clean;
    for (char c : translation)
        clean += c == '\t' || c == '\n' || c == '\r' ? ' ' : c;
    if (clean.empty() || clean.front() != '"' || quotes == Quotes::kNone)
        return clean;
    if (quotes != Quotes::kTable)
        clean = "\"" + clean + "\"";
    if (quotes == Quotes::kEnds)
        return clean;
    std::string out = "\"";
    for (char c : clean)
        out += c == '"' ? std::string("\"\"") : std::string(1, c);
    return out + "\"";
}

std::vector<TranslatableText> attwnText(const Archive &files) {
    std::vector<TranslatableText> out;
    for (const std::string &name : files.list()) {
        const std::string file = normalizeArchiveName(name);
        if (attwnFile(file) == AttwnFile::kNone)
            continue;
        std::vector<uint8_t> data;
        if (files.read(name, data))
            continue;
        for (AttwnLine &line : attwnLines(file, decodeText(data)))
            out.push_back(std::move(line.text));
    }
    return out;
}

Error fillAttwn(std::string_view file, const std::vector<uint8_t> &bytes,
                const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out, size_t *filled) {
    const std::string text = decodeText(bytes);
    struct Edit {
        size_t begin;
        size_t end;
        std::string text;
    };
    std::vector<Edit> edits;
    size_t count = 0;
    for (const AttwnLine &line : attwnLines(std::string(file), text)) {
        const auto it = applied.find(line.text.key);
        if (it == applied.end())
            continue;
        count++;
        for (const auto &[begin, end] : line.cells)
            edits.push_back({begin, end, attwnCell(it->second, line.quotes)});
    }
    std::stable_sort(edits.begin(), edits.end(), [](const Edit &a, const Edit &b) { return a.begin < b.begin; });
    std::string result;
    size_t from = 0;
    for (const Edit &edit : edits) {
        result.append(text, from, edit.begin - from);
        result += edit.text;
        from = edit.end;
    }
    result.append(text, from, std::string::npos);
    out = utf16(result);
    if (filled)
        *filled = count;
    return Error::success();
}

std::string attwnTable(std::string_view file) {
    switch (attwnFile(file)) {
    case AttwnFile::kDialogue:
        return "dialogue.tsv";
    case AttwnFile::kItems:
        return "items.tsv";
    case AttwnFile::kJournal:
        return "journal.tsv";
    case AttwnFile::kInterface:
        return "interface.tsv";
    case AttwnFile::kNone:
        break;
    }
    return "text.tsv";
}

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
        // A clipping's fourth row is its photograph's file, which the
        // scrapbook loads by that name: translated, the picture is gone.
        const bool clippings = file == "text/scrapbook/clippings.txt";
        if (file == "text/itemlist.txt")
            for (size_t r = 1; r < rows.size(); r++)
                items.insert(fs::toLower(valueAt(rows[r], 0)));
        for (size_t r = 1; r < rows.size(); r++)
            for (size_t c : columns) {
                const std::string &value = valueAt(rows[r], c);
                if (clippings && fs::toLower(value).ends_with(".jpg"))
                    continue;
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

bool showsTranslations(std::string_view gameId) {
    return gameId == "motoe" || gameId == "attwn";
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

namespace {

class Adapter : public TranslationAdapter {
public:
    explicit Adapter(const GameInfo &game) : _game(game), _attwn(std::string_view(game.id) == "attwn") {}

    std::vector<std::string> typing() const override {
        // The game's own rule for the letters a save's name takes.
        if (_attwn)
            return {"a save's name: A to Z (as capitals), digits and space alone, not the pack's letters; its "
                    "description is kept as Windows-1252"};
        return {"a save's name: A to Z (as capitals), digits and space alone, not the pack's letters"};
    }

    std::vector<TranslatableText> text(const Archive &files) const override {
        return _attwn ? attwnText(files) : translatableText(files);
    }
    std::string table(std::string_view file) const override {
        return _attwn ? attwnTable(file) : translationTable(file);
    }
    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        return _attwn ? fillAttwn(file, bytes, applied, out, filled)
                      : fillTranslations(file, bytes, applied, out, filled);
    }
    std::vector<std::string> packFiles(const Archive &pack, const Archive &game) const override {
        return packFonts(pack, game);
    }
    Error letters(const Archive &files, bool borrowed, TranslationFonts &out) const override {
        out.clear();
        auto fonts = std::make_shared<GameFonts>();
        if (Error e = fonts->load(files, _game.fonts))
            return e;
        // Each keeps the fonts its letters are looked up in.
        for (auto &[use, has] : translationFonts(*fonts, borrowed))
            out.emplace(use, [fonts, has = std::move(has)](uint32_t c) { return has(c); });
        return Error::success();
    }
    std::string borrowedFrom() const override { return "Arial"; }
    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> &text,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        GameFonts fonts;
        if (fonts.load(files, _game.fonts))
            return {};
        std::vector<TranslationOverflow> out =
            overlongTranslations(text, applied, translationMeasure(fonts, _game.dialogue.wrap));
        const Pictures pictures = picturesIn(files);
        for (const TranslatableText &line : text)
            if (const auto found = applied.find(line.key); found != applied.end())
                if (auto detail = _attwn ? pastAttwnPlace(fonts, pictures, line, found->second)
                                         : pastExpressPlace(fonts, pictures, line, found->second))
                    out.push_back({line.key, std::move(*detail)});
        return out;
    }

private:
    // Orient Express's description bar.
    static constexpr int kBarWidth = 420;
    static constexpr int kBarHeight = 48;

    // A style by its place in the game's list, as the draw code picks it.
    static const TextStyle *styleAt(const GameFonts &fonts, size_t index) {
        return index < fonts.styles().size() && fonts.styles()[index].font ? &fonts.styles()[index] : nullptr;
    }
    static int widthIn(const TextStyle &s, const std::string &text) { return s.font->width(text, s.pixels); }
    // The rows `text` takes broken into `width`, in pixels high.
    static int heightIn(const TextStyle &s, const std::string &text, int width) {
        return int(lineRows(*s.font, s.pixels, text, width).size()) * s.font->lineHeight(s.pixels);
    }
    // Told if wider than `room`, or than the English where that's wider.
    static std::optional<std::string> pastWidth(const TextStyle *s, const TranslatableText &line,
                                                const std::string &written, int room, const char *what) {
        if (!s || room <= 0)
            return std::nullopt;
        room = std::max(room, widthIn(*s, line.english));
        if (const int w = widthIn(*s, written); w > room)
            return std::to_string(w) + " pixels wide, " + what + " holds " + std::to_string(room);
        return std::nullopt;
    }
    // Told if its rows, broken into `width`, are higher than `room`, or than the English's.
    static std::optional<std::string> pastHeight(const TextStyle *s, const TranslatableText &line,
                                                 const std::string &written, int width, int room, const char *what) {
        if (!s)
            return std::nullopt;
        room = std::max(room, heightIn(*s, line.english, width));
        if (const int h = heightIn(*s, written, width); h > room)
            return std::to_string(h) + " pixels high, " + what + " holds " + std::to_string(room);
        return std::nullopt;
    }
    // A title's second row as the journal cuts it at its last space that
    // fits `width` (journal.cpp); 0 for one row.
    static int secondRow(const TextStyle &s, const std::string &title, int width) {
        if (widthIn(s, title) <= width)
            return 0;
        for (size_t cut = title.rfind(' '); cut != std::string::npos && cut > 0; cut = title.rfind(' ', cut - 1))
            if (widthIn(s, title.substr(0, cut)) <= width)
                return widthIn(s, title.substr(cut + 1));
        return widthIn(s, title);
    }

    // The widths of the pictures text is centred on, from the game's files;
    // 0 where it hasn't one.
    struct Pictures {
        int placard = 0;    // interface/placard.tga
        int sliderBar = 0;  // the options screen's sliderbar.jpg
        int menuWindow = 0; // interface/mainmenuwin.tga
    };
    static int pictureWidth(const Archive &files, const std::string &name) {
        std::vector<uint8_t> data;
        image::Image picture;
        if (files.read(name, data) || image::decode(data, picture))
            return 0;
        return picture.w;
    }
    static Pictures picturesIn(const Archive &files) {
        Pictures out;
        out.placard = pictureWidth(files, "interface/placard.tga");
        out.menuWindow = pictureWidth(files, "interface/mainmenuwin.tga");
        // The options scene's cutout, wherever the scene keeps it.
        for (const std::string &name : files.list())
            if (const std::string file = normalizeArchiveName(name);
                file == "sliderbar.jpg" || file.ends_with("/sliderbar.jpg")) {
                out.sliderBar = pictureWidth(files, name);
                break;
            }
        return out;
    }
    // The widest row of `text` broken as lineRows breaks it into `width`.
    static int widestRow(const TextStyle &s, const std::string &text, int width) {
        int most = 0;
        for (const std::string &row : lineRows(*s.font, s.pixels, text, width))
            most = std::max(most, widthIn(s, row));
        return most;
    }

    // Orient Express: an item's descriptions, and combine's messages, in
    // the bar 420 by 48, centred both ways in font 6, its rows spilling
    // above and below (0x41cae0, 0x4183f0); a fingerprint card's in 115 by
    // 136 under its card, in font 12 from the foot up (0x41d7c0); a
    // scrapbook line wrapped and paged in font 4 on a page 410 wide
    // (0x41e860), where only a word wider than the page runs past it; a
    // clipping's parts in their boxes (0x41f8d0, 0x41fbc0). The map's names
    // in their sections of the bar, font 6 (0x417290); the placard's
    // message centred on it in the location descriptions' font (0x415511);
    // the sliders' labels centred on their bar (0x42c090). The boxes'
    // labels end 10 left of the box with nothing known to stop them, nor
    // the entries' columns, set by the other rows, nor a clipping's name in
    // the list, which is never cut: those aren't held.
    static std::optional<std::string> pastExpressPlace(const GameFonts &fonts, const Pictures &pictures,
                                                       const TranslatableText &line, const std::string &written) {
        constexpr int kPageWidth = 410;
        const std::string &file = line.key.file;
        const std::string &key = line.key.key;
        if (file == "text/itemlist.txt") {
            if (line.key.column == "In-game Item Description" && fs::toLower(key).starts_with("print"))
                return pastHeight(styleAt(fonts, 12), line, written, 115, 136, "the fingerprint card");
            return pastHeight(styleAt(fonts, 6), line, written, kBarWidth, kBarHeight, "the description bar");
        }
        if (file == "text/interface.txt" && line.key.column == "Text")
            return pastExpressInterface(fonts, pictures, line, written);
        if (file == "text/scrapbook/clippings.txt") {
            if (line.key.column == "Entry")
                return pastClipping(fonts, line, written);
        } else if (file.starts_with("text/scrapbook/")) {
            const TextStyle *s = styleAt(fonts, 4);
            if (!s)
                return std::nullopt;
            const int room = std::max(kPageWidth, widestRow(*s, line.english, kPageWidth));
            if (const int w = widestRow(*s, written, kPageWidth); w > room)
                return "a word " + std::to_string(w) + " pixels wide, past the page's " + std::to_string(room);
        }
        return std::nullopt;
    }

    static std::optional<std::string> pastExpressInterface(const GameFonts &fonts, const Pictures &pictures,
                                                           const TranslatableText &line, const std::string &written) {
        // The bar's five cars between these x (0x48d650).
        constexpr int kCars[6] = {75, 250, 422, 595, 771, 950};
        const std::string &tag = line.key.key;
        if (tag == "combine1" || tag == "combine2" || tag == "combine3")
            return pastHeight(styleAt(fonts, 6), line, written, kBarWidth, kBarHeight, "the description bar");
        if (tag.size() == 4 && tag.starts_with("map") && tag[3] >= '1' && tag[3] <= '5') {
            const int car = tag[3] - '0';
            return pastWidth(styleAt(fonts, 6), line, written, kCars[car] - kCars[car - 1], "the map's section");
        }
        // Over the car the player is in, 40 high: in the narrowest, 172.
        if (tag == "map6")
            return pastHeight(styleAt(fonts, 6), line, written, 172, 40, "the car on the map");
        if (tag == "ingamemenu2")
            return pastWidth(fonts.style("location descriptions"), line, written, pictures.placard, "the placard");
        if (tag == "options1" || tag == "options2" || tag == "options3")
            return pastWidth(fonts.style("save, load, and options screens"), line, written, pictures.sliderBar,
                             "the slider's bar");
        return std::nullopt;
    }

    // A clipping's five rows, by their place under its name: the date, the
    // headline (font 9, or 10 where that takes more than two rows), the
    // sub-headline, the photograph's file, its caption.
    static std::optional<std::string> pastClipping(const GameFonts &fonts, const TranslatableText &line,
                                                   const std::string &written) {
        const std::string &key = line.key.key;
        const size_t mark = key.rfind(" #");
        const int part = mark == std::string::npos ? 1 : std::atoi(key.c_str() + mark + 2);
        switch (part) {
        case 1:
            return pastHeight(styleAt(fonts, 11), line, written, 352, 16, "the clipping's date");
        case 2: {
            const TextStyle *large = styleAt(fonts, 9);
            const TextStyle *small = styleAt(fonts, 10);
            if (!large || !small)
                return std::nullopt;
            const auto height = [&](const std::string &text) {
                const int rows = heightIn(*large, text, 372) / large->font->lineHeight(large->pixels);
                return heightIn(rows > 2 ? *small : *large, text, 372);
            };
            const int room = std::max(56, height(line.english));
            if (const int h = height(written); h > room)
                return std::to_string(h) + " pixels high, the clipping's headline holds " + std::to_string(room);
            return std::nullopt;
        }
        case 3:
            return pastHeight(styleAt(fonts, 10), line, written, 200, 82, "the clipping's sub-headline");
        case 5:
            return pastHeight(styleAt(fonts, 11), line, written, 136, 40, "the clipping's caption");
        default:
            return std::nullopt;
        }
    }

    // And Then There Were None: an item's description one row centred in
    // 265 (0x4187a3); a journal entry wrapped and paged at 230 (0x41ccb0),
    // where a word wider runs past; a sub-heading as the page's title, cut
    // at its last space that fits 230 into two rows, the second not cut
    // again (journal.cpp); and in the contents, one row in font 4 from the
    // panel's x + 115 (0x41c720), never cut, held to the paper's edge in
    // journalborder.tga, x + 356 (seen in its pixels): past it a row runs
    // over the frame and off the screen.
    static std::optional<std::string> pastAttwnPlace(const GameFonts &fonts, const Pictures &pictures,
                                                     const TranslatableText &line, const std::string &written) {
        constexpr int kDescriptionWidth = 265;
        constexpr int kPageWidth = 230;
        constexpr int kContentsWidth = 241;
        if (line.key.file == "text/interface.txt")
            return pastAttwnInterface(fonts, pictures, line, written);
        const TextStyle *s = fonts.style(line.font);
        if (!s || !s->font)
            return std::nullopt;
        if (line.key.file == "text/itemlist.txt" && line.font == "font 6") {
            const int room = std::max(kDescriptionWidth, widthIn(*s, line.english));
            if (const int w = widthIn(*s, written); w > room)
                return std::to_string(w) + " pixels wide, the description's row holds " + std::to_string(room);
        } else if (line.font == "font 4" && line.key.column == "Entry") {
            const int room = std::max(kPageWidth, widestRow(*s, line.english, kPageWidth));
            if (const int w = widestRow(*s, written, kPageWidth); w > room)
                return "a word " + std::to_string(w) + " pixels wide, past the page's " + std::to_string(room);
        } else if (line.font == "font 5" && line.key.column == "Sub-Heading") {
            const int room = std::max(kPageWidth, secondRow(*s, line.english, kPageWidth));
            if (const int w = secondRow(*s, written, kPageWidth); w > room)
                return "a title's row " + std::to_string(w) + " pixels wide, past the page's " + std::to_string(room);
            if (const TextStyle *row = styleAt(fonts, 4)) {
                const int contents = std::max(kContentsWidth, widthIn(*row, line.english));
                if (const int w = widthIn(*row, written); w > contents)
                    return std::to_string(w) + " pixels wide, the contents' row holds " + std::to_string(contents);
            }
        }
        return std::nullopt;
    }

    // The journal's tabs' names centred in their boxes, in font 5 for the
    // tab shown and 4 for the others (0x41b544, 0x41bdc6), and as the
    // contents' title, cut as a sub-heading is; the options' sliders'
    // labels centred in 200 (0x424290); the yes/no popup's question centred
    // over its window in font 8 (0x42a9a0). The boxes' labels end at x 645
    // with nothing known to stop them: not held.
    static std::optional<std::string> pastAttwnInterface(const GameFonts &fonts, const Pictures &pictures,
                                                         const TranslatableText &line, const std::string &written) {
        constexpr int kTabs[4] = {76, 66, 64, 61};
        const std::string &tag = line.key.key;
        const TextStyle *small = styleAt(fonts, 4);
        const TextStyle *large = styleAt(fonts, 5);
        if (tag.size() == 4 && tag.starts_with("tab") && tag[3] >= '1' && tag[3] <= '4' && small && large) {
            const auto width = [&](const std::string &text) {
                return std::max(widthIn(*small, text), widthIn(*large, text));
            };
            const int box = std::max(kTabs[tag[3] - '1'], width(line.english));
            if (const int w = width(written); w > box)
                return std::to_string(w) + " pixels wide, the journal's tab holds " + std::to_string(box);
            const int room = std::max(230, secondRow(*large, line.english, 230));
            if (const int w = secondRow(*large, written, 230); w > room)
                return "a title's row " + std::to_string(w) + " pixels wide, past the page's " + std::to_string(room);
            return std::nullopt;
        }
        if (tag == "options1" || tag == "options2" || tag == "options3")
            return pastWidth(styleAt(fonts, 7), line, written, 200, "the slider's label");
        if (tag == "quit2")
            return pastWidth(styleAt(fonts, 8), line, written, pictures.menuWindow, "the popup's window");
        return std::nullopt;
    }

    const GameInfo &_game;
    bool _attwn;

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
    // Its tables are written as UTF-16 and drawn by code point.
    text::CodePage gameCodePage(text::CodePage /*pack*/) const override { return text::CodePage::kUnicode; }
};

} // namespace

std::shared_ptr<const TranslationAdapter> translationAdapter(const GameInfo &game) {
    return std::make_shared<Adapter>(game);
}

} // namespace reluva::awe
