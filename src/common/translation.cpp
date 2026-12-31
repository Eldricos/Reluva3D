// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/translation.h"

#include "common/archive.h"
#include "common/text.h"

#include <algorithm>
#include <iterator>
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

namespace {

std::string withoutCr(std::string_view s) {
    std::string out;
    std::copy_if(s.begin(), s.end(), std::back_inserter(out), [](char c) { return c != '\r'; });
    return out;
}

} // namespace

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

TranslationScript translationScript(std::string_view language) {
    // Those of Windows-1251's own; others written in Cyrillic (Kazakh,
    // Tatar...) have letters it lacks, which the check names.
    static constexpr std::string_view kCyrillic[] = {"ba", "be", "bg", "cv", "kk", "ky", "mk",
                                                     "mn", "ru", "sr", "tg", "tt", "uk"};
    const size_t dash = language.find('-');
    const std::string_view primary = language.substr(0, dash);
    for (size_t at = dash; at != std::string_view::npos;) {
        const size_t next = language.find('-', at + 1);
        const std::string_view subtag = language.substr(at + 1, next == std::string_view::npos ? next : next - at - 1);
        if (subtag == "latn")
            return TranslationScript::kLatin;
        if (subtag == "cyrl")
            return TranslationScript::kCyrillic;
        if (subtag == "grek")
            return TranslationScript::kGreek;
        at = next;
    }
    if (primary == "el")
        return TranslationScript::kGreek;
    for (std::string_view cyrillic : kCyrillic)
        if (primary == cyrillic)
            return TranslationScript::kCyrillic;
    return TranslationScript::kLatin;
}

text::CodePage translationCodePage(TranslationScript script) {
    switch (script) {
    case TranslationScript::kCyrillic:
        return text::CodePage::kWindows1251;
    case TranslationScript::kGreek:
        return text::CodePage::kWindows1253;
    case TranslationScript::kLatin:
        break;
    }
    return text::CodePage::kWindows1252;
}

text::CodePage translationCodePage(std::string_view language) {
    const TranslationScript script = translationScript(language);
    if (script != TranslationScript::kLatin)
        return translationCodePage(script);
    // Windows' own for each; Albanian's letters are all Windows-1252's.
    static constexpr std::string_view kCentral[] = {"bs", "cs", "dsb", "hr", "hsb", "hu", "pl", "ro", "sk", "sl", "sr"};
    const size_t dash = language.find('-');
    const std::string_view primary = language.substr(0, dash);
    if (primary == "qps")
        return dash != std::string_view::npos && language.substr(dash + 1) == "ce" ? text::CodePage::kWindows1250
                                                                                   : text::CodePage::kWindows1252;
    for (std::string_view central : kCentral)
        if (primary == central)
            return text::CodePage::kWindows1250;
    return text::CodePage::kWindows1252;
}

const char *translationLettersName(std::string_view language) {
    if (translationCodePage(language) == text::CodePage::kWindows1250)
        return "Central European Latin";
    return translationScriptName(translationScript(language));
}

const char *translationScriptName(TranslationScript script) {
    switch (script) {
    case TranslationScript::kCyrillic:
        return "Cyrillic";
    case TranslationScript::kGreek:
        return "Greek";
    case TranslationScript::kLatin:
        break;
    }
    return "Latin";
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
    std::stable_sort(names.begin(), names.end(), [](const std::string &a, const std::string &b) {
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
                                  const TranslationFonts &fonts, text::CodePage codePage) {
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
        // A table keeps no CR (escapeTableCell), so the game's are left out.
        if (line.english != withoutCr(it->second->english)) {
            check.outOfDate.push_back(line.key);
            continue;
        }
        translated.insert(line.key);
        check.applied.emplace(line.key, line.translation);
        const auto font = fonts.find(it->second->font);
        std::u32string missing;
        for (size_t i = 0; i < line.translation.size();) {
            const uint32_t c = text::nextUtf8(line.translation, i);
            // Line ends and tabs are laid out, not drawn.
            const bool drawn = text::codePageHas(codePage, c) && (font == fonts.end() || font->second(c));
            if (c >= 0x20 && !drawn && missing.find(char32_t(c)) == std::u32string::npos)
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

namespace {

// Letters in a word of the padding: about an English word's.
constexpr size_t kPaddingWord = 5;

std::string madeUpWith(std::string_view english, const char *const *smallLetters, const char *const *capitalLetters,
                       std::array<std::string_view, 2> marks);

} // namespace

std::string madeUpTranslation(std::string_view english, TranslationScript script,
                              std::array<std::string_view, 2> marks) {
    // a-z, then A-Z: Latin-1's and Latin Extended-A's, each of the kinds
    // T6 draws (the font's own, composed, Arial's) among them.
    static constexpr const char *kLatinSmall[26] = {"á", "b", "č", "ď", "ë", "f", "ğ", "h", "í", "j", "ķ", "ł", "m",
                                                    "ń", "ő", "p", "q", "ř", "ś", "ť", "ů", "v", "ŵ", "x", "ý", "ż"};
    static constexpr const char *kLatinCapital[26] = {"Å", "B", "Ç", "Ď", "Ë", "F", "Ğ", "H", "Ï", "J", "K", "Ł", "M",
                                                      "Ñ", "Ö", "P", "Q", "Ř", "Š", "Ť", "Ü", "V", "W", "X", "Ÿ", "Ž"};
    // Windows-1251's: Russian's, and Ukrainian's and Serbian's from its
    // 0x80-0xBF (ґ ј љ і ї ў, ё).
    static constexpr const char *kCyrillicSmall[26] = {"а", "б", "ц", "д", "ё", "ф", "ґ", "х", "і", "ј", "к", "л", "м",
                                                       "н", "о", "п", "љ", "р", "с", "т", "у", "в", "щ", "ж", "я", "з"};
    static constexpr const char *kCyrillicCapital[26] = {"А", "Б", "Ц", "Д", "Ё", "Ф", "Ґ", "Х", "І",
                                                         "Ј", "К", "Л", "М", "Н", "О", "П", "Љ", "Р",
                                                         "С", "Т", "Ў", "В", "Щ", "Ж", "Ї", "З"};
    // Windows-1253's: the tonos and dialytika letters among them, and the
    // final sigma.
    static constexpr const char *kGreekSmall[26] = {"ά", "β", "ς", "δ", "έ", "φ", "γ", "η", "ί", "ϊ", "κ", "λ", "μ",
                                                    "ν", "ό", "π", "θ", "ρ", "σ", "τ", "ύ", "ϋ", "ώ", "ξ", "ψ", "ζ"};
    static constexpr const char *kGreekCapital[26] = {"Ά", "Β", "Χ", "Δ", "Έ", "Φ", "Γ", "Ή", "Ί", "Ϊ", "Κ", "Λ", "Μ",
                                                      "Ν", "Ό", "Π", "Θ", "Ρ", "Σ", "Τ", "Ύ", "Ϋ", "Ώ", "Ξ", "Ψ", "Ζ"};
    const char *const *smallLetters = kLatinSmall;
    const char *const *capitalLetters = kLatinCapital;
    if (script == TranslationScript::kCyrillic) {
        smallLetters = kCyrillicSmall;
        capitalLetters = kCyrillicCapital;
    } else if (script == TranslationScript::kGreek) {
        smallLetters = kGreekSmall;
        capitalLetters = kGreekCapital;
    }
    return madeUpWith(english, smallLetters, capitalLetters, marks);
}

std::string madeUpTranslation(std::string_view english, std::string_view language,
                              std::array<std::string_view, 2> marks) {
    if (translationCodePage(language) != text::CodePage::kWindows1250)
        return madeUpTranslation(english, translationScript(language), marks);
    // Windows-1250's, most of them not Windows-1252's: those at 0x8A-0x9F
    // (Š Ť Ž ś ť ź), those no base and accent make (Ł ł đ), Hungarian's ő
    // ű, and small letters not 0x20 from their capitals (ą ł ś ť ź).
    static constexpr const char *kSmall[26] = {"ą", "b", "č", "đ", "ě", "f", "g", "h", "í", "j", "k", "ł", "m",
                                               "ň", "ő", "p", "q", "ř", "ś", "ť", "ů", "v", "w", "x", "ý", "ź"};
    static constexpr const char *kCapital[26] = {"Ă", "B", "Ć", "Ď", "Ę", "F", "G", "H", "Î", "J", "K", "Ł", "M",
                                                 "Ń", "Ô", "P", "Q", "Ŕ", "Š", "Ť", "Ű", "V", "W", "X", "Ý", "Ž"};
    return madeUpWith(english, kSmall, kCapital, marks);
}

namespace {

// The length of a help's picture or link mark at `at` (common/help_translation.h), else 0.
size_t helpMark(std::string_view text, size_t at) {
    if (text.substr(at, 7) == "{/link}")
        return 7;
    for (const std::string_view start : {std::string_view("{picture "), std::string_view("{link ")}) {
        if (text.substr(at, start.size()) != start)
            continue;
        size_t end = at + start.size();
        while (end < text.size() && text[end] >= '0' && text[end] <= '9')
            ++end;
        return end > at + start.size() && end < text.size() && text[end] == '}' ? end + 1 - at : 0;
    }
    return 0;
}

std::string madeUpWith(std::string_view english, const char *const *smallLetters, const char *const *capitalLetters,
                       std::array<std::string_view, 2> marks) {
    std::string out(marks[0]);
    size_t letters = 0;
    for (size_t i = 0; i < english.size();) {
        // A printf conversion stays as it is: a game fills its own in, and
        // one it can't read would read what isn't there. So does a help's
        // mark, which its viewer reads.
        if (const size_t kept = std::max(printfConversion(english, i), helpMark(english, i))) {
            out.append(english.substr(i, kept));
            i += kept;
            continue;
        }
        const size_t from = i;
        const uint32_t c = text::nextUtf8(english, i);
        letters++;
        if (c >= 'a' && c <= 'z')
            out += smallLetters[c - 'a'];
        else if (c >= 'A' && c <= 'Z')
            out += capitalLetters[c - 'A'];
        else
            out.append(english.substr(from, i - from));
    }
    // The padding stands in for a translation's longer words. A line of
    // words gets words, so a game that wraps at spaces wraps it as it would
    // a translation; a line of one word stays one word, as it would be
    // translated.
    const size_t padding = std::max<size_t>(1, letters / 3);
    if (english.find(' ') == std::string_view::npos) {
        out.append(padding, '~');
    } else {
        for (size_t left = padding; left > 0;) {
            const size_t word = std::min(kPaddingWord, left);
            out.append(1, ' ').append(word, '~');
            left -= word;
        }
    }
    return out.append(marks[1]);
}

} // namespace

TranslationProgress translationProgress(const TranslationCheck &check, size_t lines) {
    return {lines, check.applied.size(), check.outOfDate.size(), check.unknown.size(), check.missingLetters.size()};
}

} // namespace reluva
