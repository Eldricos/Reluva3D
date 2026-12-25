// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/translation.h"

#include "common/archive.h"
#include "common/text.h"

#include <algorithm>
#include <set>

namespace reluva {

namespace {

constexpr const char *kHeadings[] = {"file", "key", "column", "english", "translation"};

bool lowerAlnum(char c, bool digits) {
    return (c >= 'a' && c <= 'z') || (digits && c >= '0' && c <= '9');
}

std::string lower(std::string_view s) {
    std::string out(s);
    for (char &c : out)
        if (c >= 'A' && c <= 'Z')
            c = char(c - 'A' + 'a');
    return out;
}

std::vector<std::string_view> split(std::string_view line) {
    std::vector<std::string_view> cells;
    for (;;) {
        const auto tab = line.find('\t');
        cells.push_back(line.substr(0, tab));
        if (tab == std::string_view::npos)
            return cells;
        line.remove_prefix(tab + 1);
    }
}

std::string place(std::string_view name, size_t line) {
    return std::string(name) + ", line " + std::to_string(line);
}

std::string where(std::string_view name, size_t line) {
    return place(name, line) + ": ";
}

std::string describe(const TranslationKey &key) {
    return key.file + " " + key.key + (key.column.empty() ? "" : " (" + key.column + ")");
}

} // namespace

Error unescapeTableCell(std::string_view cell, std::string &out) {
    out.clear();
    for (size_t i = 0; i < cell.size(); i++) {
        if (cell[i] != '\\') {
            out += cell[i];
            continue;
        }
        if (++i == cell.size())
            return Error::fail("a cell ends in a backslash");
        switch (cell[i]) {
        case 't':
            out += '\t';
            break;
        case 'n':
            out += '\n';
            break;
        case '\\':
            out += '\\';
            break;
        default:
            return Error::fail(std::string("unknown escape \\") + cell[i]);
        }
    }
    return Error::success();
}

std::string escapeTableCell(std::string_view s) {
    std::string out;
    for (char c : s) {
        if (c == '\t')
            out += "\\t";
        else if (c == '\n')
            out += "\\n";
        else if (c == '\\')
            out += "\\\\";
        else if (c != '\r') // a line's CR goes with its LF
            out += c;
    }
    return out;
}

bool validTranslationLanguage(std::string_view tag) {
    size_t part = 0;
    size_t length = 0;
    for (size_t i = 0; i <= tag.size(); i++) {
        if (i == tag.size() || tag[i] == '-') {
            if (part == 0 ? (length < 2 || length > 3) : (length < 2 || length > 8))
                return false;
            if (++part > 4)
                return false;
            length = 0;
            continue;
        }
        if (!lowerAlnum(tag[i], part > 0))
            return false;
        length++;
    }
    return true;
}

Error parseTranslationTable(std::string_view text, std::string_view name, std::vector<TranslationLine> &out) {
    if (text.size() > kTranslationTableBytes)
        return Error::fail(std::string(name) + ": larger than a table may be");
    if (text.starts_with("\xef\xbb\xbf"))
        text.remove_prefix(3);
    if (!text::validUtf8(text))
        return Error::fail(std::string(name) + ": not UTF-8");
    if (text.find('\0') != std::string_view::npos)
        return Error::fail(std::string(name) + ": holds a NUL");
    std::vector<TranslationLine> lines;
    bool headings = false;
    size_t number = 0;
    while (!text.empty()) {
        const auto end = text.find('\n');
        auto line = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        number++;
        if (line.ends_with('\r'))
            line.remove_suffix(1);
        if (line.find('\r') != std::string_view::npos)
            return Error::fail(where(name, number) + "a CR inside a line");
        if (line.empty() || line.front() == '#')
            continue;
        const auto cells = split(line);
        if (cells.size() != std::size(kHeadings))
            return Error::fail(where(name, number) + std::to_string(cells.size()) + " cells, not 5");
        if (!headings) {
            for (size_t i = 0; i < cells.size(); i++)
                if (lower(cells[i]) != kHeadings[i])
                    return Error::fail(where(name, number) + "the headings aren't file, key, column, english, "
                                                             "translation");
            headings = true;
            continue;
        }
        TranslationLine next;
        // Taken as it is: a name can't hold a tab or a line end, and may be
        // written with the game's backslashes.
        next.key.file = normalizeArchiveName(cells[0]);
        if (Error e = unescapeTableCell(cells[1], next.key.key))
            return Error::fail(where(name, number) + e.message);
        if (Error e = unescapeTableCell(cells[2], next.key.column))
            return Error::fail(where(name, number) + e.message);
        if (Error e = unescapeTableCell(cells[3], next.english))
            return Error::fail(where(name, number) + e.message);
        if (Error e = unescapeTableCell(cells[4], next.translation))
            return Error::fail(where(name, number) + e.message);
        if (next.key.file.empty() || next.key.key.empty())
            return Error::fail(where(name, number) + "no file or key");
        if (lines.size() == kTranslationLines)
            return Error::fail(std::string(name) + ": more lines than a pack may hold");
        next.table = std::string(name);
        next.line = number;
        lines.push_back(std::move(next));
    }
    if (!headings)
        return Error::fail(std::string(name) + ": no headings");
    out = std::move(lines);
    return Error::success();
}

std::string formatTranslationTable(const std::vector<TranslationLine> &lines) {
    std::string out = "file\tkey\tcolumn\tenglish\ttranslation\n";
    for (const auto &line : lines)
        out += line.key.file + '\t' + escapeTableCell(line.key.key) + '\t' + escapeTableCell(line.key.column) + '\t' +
               escapeTableCell(line.english) + '\t' + escapeTableCell(line.translation) + '\n';
    return out;
}

Error readTranslationPack(const Archive &pack, std::vector<TranslationLine> &out) {
    std::vector<std::string> names;
    for (const auto &name : pack.list())
        if (const std::string file = normalizeArchiveName(name);
            file.ends_with(kTranslationTableSuffix) && file != kSubtitleTable)
            names.push_back(name);
    std::sort(names.begin(), names.end(), [](const std::string &a, const std::string &b) {
        return normalizeArchiveName(a) < normalizeArchiveName(b);
    });
    if (names.empty() && !pack.has(kSubtitleTable))
        return Error::fail("The translation has no tables (" + std::string(kTranslationTableSuffix) + " files)");
    std::vector<TranslationLine> all;
    std::map<TranslationKey, const TranslationLine *> seen;
    for (const auto &name : names) {
        std::vector<uint8_t> bytes;
        std::unique_ptr<ContentReader> reader;
        if (!pack.openReader(name, {kTranslationTableBytes + 1, kTranslationTableBytes + 1}, reader)) {
            if (reader->size() > kTranslationTableBytes)
                return Error::fail(name + ": larger than a table may be");
            if (Error e = reader->read(reader->size(), bytes))
                return Error::fail(name + ": " + e.message);
        } else if (Error e = pack.read(name, bytes)) {
            return Error::fail(name + ": " + e.message);
        }
        std::vector<TranslationLine> lines;
        if (Error e = parseTranslationTable({reinterpret_cast<const char *>(bytes.data()), bytes.size()}, name, lines))
            return e;
        if (all.size() + lines.size() > kTranslationLines)
            return Error::fail("The translation has more lines than a pack may hold");
        all.insert(all.end(), std::make_move_iterator(lines.begin()), std::make_move_iterator(lines.end()));
    }
    for (const auto &line : all)
        if (const auto [it, added] = seen.emplace(line.key, &line); !added)
            return Error::fail(where(line.table, line.line) + describe(line.key) + " is also at " +
                               place(it->second->table, it->second->line));
    out = std::move(all);
    return Error::success();
}

TranslationCheck checkTranslation(const std::vector<TranslationLine> &pack, const std::vector<TranslatableText> &game,
                                  const TranslationFonts &fonts) {
    TranslationCheck check;
    std::map<TranslationKey, const TranslatableText *> byKey;
    for (const auto &text : game)
        byKey.emplace(text.key, &text);
    std::set<TranslationKey> translated;
    for (const auto &line : pack) {
        const auto it = byKey.find(line.key);
        if (it == byKey.end()) {
            check.unknown.push_back(line.key);
            continue;
        }
        if (line.translation.empty())
            continue;
        if (line.english != it->second->english) {
            check.outOfDate.push_back(line.key);
            continue;
        }
        translated.insert(line.key);
        check.applied.emplace(line.key, line.translation);
        const auto font = fonts.find(it->second->font);
        if (font == fonts.end())
            continue;
        std::u32string missing;
        for (size_t i = 0; i < line.translation.size();) {
            const uint32_t c = text::nextUtf8(line.translation, i);
            // Line ends and tabs are laid out, not drawn.
            if (c >= 0x20 && !font->second(c) && missing.find(char32_t(c)) == std::u32string::npos)
                missing += char32_t(c);
        }
        if (!missing.empty())
            check.missingLetters.emplace_back(line.key, std::move(missing));
    }
    for (const auto &text : game)
        if (!translated.count(text.key))
            check.untranslated.push_back(text.key);
    return check;
}

namespace {

// How long the printf conversion at `at` is ("%s", "%-3d", "%%"); 0 where
// there's none. %S and %C are Windows' for wide text.
size_t printfConversion(std::string_view s, size_t at) {
    if (s[at] != '%' || at + 1 >= s.size())
        return 0;
    if (s[at + 1] == '%')
        return 2;
    size_t i = at + 1;
    while (i < s.size() && std::string_view("-+ #0123456789.lh").find(s[i]) != std::string_view::npos)
        ++i;
    return i < s.size() && std::string_view("diouxXcsfeEgGpSC").find(s[i]) != std::string_view::npos ? i - at + 1 : 0;
}

} // namespace

std::string madeUpTranslation(std::string_view english) {
    // a-z, then A-Z: Latin-1's and Latin Extended-A's, each of the kinds
    // T6 draws (the font's own, composed, Arial's) among them.
    static constexpr const char *kSmall[26] = {"á", "b", "č", "ď", "ë", "f", "ğ", "h", "í", "j", "ķ", "ł", "m",
                                               "ń", "ő", "p", "q", "ř", "ś", "ť", "ů", "v", "ŵ", "x", "ý", "ż"};
    static constexpr const char *kCapital[26] = {"Å", "B", "Ç", "Ď", "Ë", "F", "Ğ", "H", "Ï", "J", "K", "Ł", "M",
                                                 "Ñ", "Ö", "P", "Q", "Ř", "Š", "Ť", "Ü", "V", "W", "X", "Ÿ", "Ž"};
    std::string out = "[";
    size_t letters = 0;
    for (size_t i = 0; i < english.size();) {
        // A printf conversion stays as it is: a game fills its own in, and
        // one it can't read would read what isn't there.
        if (const size_t kept = printfConversion(english, i)) {
            out.append(english.substr(i, kept));
            i += kept;
            continue;
        }
        const size_t from = i;
        const uint32_t c = text::nextUtf8(english, i);
        letters++;
        if (c >= 'a' && c <= 'z')
            out += kSmall[c - 'a'];
        else if (c >= 'A' && c <= 'Z')
            out += kCapital[c - 'A'];
        else
            out.append(english.substr(from, i - from));
    }
    out.append(std::max<size_t>(1, letters / 3), '~');
    return out + "]";
}

TranslationProgress translationProgress(const TranslationCheck &check, size_t lines) {
    return {lines, check.applied.size(), check.outOfDate.size(), check.unknown.size(), check.missingLetters.size()};
}

} // namespace reluva
