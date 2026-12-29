// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/eliteforce/translation.h"

#include "common/text.h"
#include "common/letters.h"
#include "graphics/bitmap_letters.h"
#include "image/image.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <tuple>

namespace reluva::idtech3::eliteforce {

namespace {

// How a table's strings are found: the order its reader takes them in, or
// the word before them.
enum class Kind {
    kList,   // every string in order, the game's text numbered from 1
    kPairs,  // in twos: a button, then its description (ui.qvm 9000)
    kKeyed,  // a key, then its string
    kRows,   // a key, then strings, the first `texts` of them words shown
    kTagged, // keys, of which `heads` begin a group, and `tags` hold text
    kBlocks, // { } blocks, the string after `tag` named by the word after `head`
};

// A key that names a string, with its number ("TEXT3") when `numbered`.
struct Tag {
    std::string_view word;
    bool numbered = false;
};

struct Table {
    std::string_view name;
    Kind kind;
    // The size its reader refuses a file at, the measured, or 0 where none
    // was found; mp_normaltext's is a fatal error.
    size_t limit = 0;
    int texts = 1;
    std::vector<Tag> heads;
    std::vector<Tag> tags;
};

// Each release's readers were measured; where they differ, the smaller.
const std::vector<Table> &tables() {
    static const std::vector<Table> kTables = {
        {"ext_data/mp_normaltext.dat", Kind::kList, 15000, 1, {}, {}},  // ui.qvm 8953
        {"ext_data/mp_buttontext.dat", Kind::kPairs, 15000, 1, {}, {}}, // ui.qvm 9236
        {"ext_data/mp_ingametext.dat", Kind::kList, 5000, 1, {}, {}},   // cgame.qvm 5121
        {"ext_data/mp_itemnames.dat", Kind::kKeyed, 5000, 1, {}, {}},   // qagame.qvm 7687
        {"ext_data/sp_normaltext.dat", Kind::kList, 55000, 1, {}, {}},  // efuix86.dll 0x40006942
        // 14,000 in the Expansion's efuix86.dll.
        {"ext_data/sp_buttontext.dat", Kind::kPairs, 11000, 1, {}, {}}, // efuix86.dll 0x40006793
        {"ext_data/sp_ingametext.dat", Kind::kList, 4000, 1, {}, {}},   // efgamex86.dll 0x2002a2c8
        {"ext_data/objectives.dat", Kind::kKeyed, 0, 1, {}, {}},
        {"ext_data/tactical.dat", Kind::kKeyed, 0, 1, {}, {}},
        {"ext_data/items.dat", Kind::kBlocks, 0, 1, {{"itemname"}}, {{"pickupname"}}},
        {"ext_data/infostrings.dat", Kind::kBlocks, 0, 1, {{"infoitem"}}, {{"infostring"}}},
        // The Expansion's: its holodeck's, turbolift's and transporter's
        // menus, the crew's logs and PADDs, the library and astrometrics.
        // A row's later strings are commands and sounds.
        {"ext_data/sp_holodeck.dat", Kind::kRows, 5000, 2, {}, {}},
        {"ext_data/sp_turbolift.dat", Kind::kRows, 10000, 2, {}, {}},
        {"ext_data/sp_transporter.dat", Kind::kRows, 5000, 1, {}, {}},
        {"ext_data/sp_logs.dat",
         Kind::kTagged,
         110000,
         1,
         {{"LOG", true}},
         {{"NAME"}, {"BUTTON", true}, {"HEADING", true}, {"TEXT", true}}},
        // The 25,000 at SP_PADDS.DAT's message isn't its reader's: its
        // English is 60,007 bytes.
        {"ext_data/sp_padd2s.dat",
         Kind::kTagged,
         0,
         1,
         {{"PADD", true}},
         {{"NAME"}, {"STARDATE"}, {"BUTTON", true}, {"HEADING", true}, {"TEXT", true}}},
        {"ext_data/sp_library.dat",
         Kind::kTagged,
         50000,
         1,
         {{"MAINTOPIC", true}, {"SUBTOPIC", true}},
         {{"MAINDESC"}, {"SUBDESC"}, {"TEXT"}}},
        {"ext_data/sp_astrometrics.dat",
         Kind::kTagged,
         50000,
         1,
         {{"MAINTOPIC", true}, {"SUBTOPIC", true}},
         {{"MAINDESC"}, {"SUBDESC"}, {"TEXT"}}},
    };
    return kTables;
}

constexpr std::string_view kFonts = "ext_data/fonts.dat";
// The pictures fonts.dat places its letters in, a pack's own read in
// their place with its fonts.dat.
constexpr std::string_view kFontPictures[] = {"gfx/2d/chars_tiny.tga", "gfx/2d/chars_medium.tga",
                                              "gfx/2d/chars_big.tga"};
constexpr const char *kFontNames[] = {"tiny", "medium", "big"};
// The menus' fields' letters: one cell of 16 by 16 a byte, the left 8
// columns drawn (ui.qvm 5171: s2 = s + 1/32; efuix86.dll the same).
constexpr std::string_view kCharsGrid = "gfx/2d/charsgrid_med.tga";
constexpr int kGridCell = 16;
constexpr int kGridDrawn = 8;
// Holomatch's ui.qvm reads a field's byte as signed (5133-5137), so a
// byte past 0x7F is a row above the picture, which the original's
// GL_CLAMP (stvoyHM.exe 0x465dde) and Reluva's implicit 2D shader draw as
// the top row's empty edge. Repeated in t, the row is the byte's own: the
// owner's choice (T38), given only with a translation's grid.
constexpr std::string_view kGridShader = "scripts/reluva_translation.shader";
constexpr std::string_view kGridShaderText = "gfx/2d/charsgrid_med\n"
                                             "{\n"
                                             "\tnomipmaps\n"
                                             "\t{\n"
                                             "\t\tmap gfx/2d/charsgrid_med\n"
                                             "\t\tblendfunc gl_src_alpha gl_one_minus_src_alpha\n"
                                             "\t\trgbgen vertex\n"
                                             "\t\talphagen vertex\n"
                                             "\t}\n"
                                             "}\n";
// A string is drawn in whichever of the three its screen uses; a letter
// counts where all of them have it.
constexpr const char *kAnyTextFont = "text";

const Table *tableOf(std::string_view file) {
    for (const Table &t : tables())
        if (t.name == file)
            return &t;
    return nullptr;
}

// A word or quoted string as the game's parser takes it (ui.qvm 114564):
// blanks and // and /* */ comments between them; a quoted string runs to
// its closing quote, line ends and all.
struct Token {
    size_t begin = 0; // a quoted one's just after its opening quote
    size_t end = 0;   // its closing quote, where it has one
    bool quoted = false;
};

std::vector<Token> tokensOf(std::string_view data) {
    std::vector<Token> out;
    size_t at = 0;
    const auto blank = [&](size_t i) { return static_cast<unsigned char>(data[i]) <= ' '; };
    while (at < data.size() && data[at] != 0) {
        if (blank(at)) {
            ++at;
            continue;
        }
        if (data.substr(at, 2) == "//") {
            at = data.find('\n', at);
            continue;
        }
        if (data.substr(at, 2) == "/*") {
            const size_t close = data.find("*/", at + 2);
            at = close == std::string_view::npos ? data.size() : close + 2;
            continue;
        }
        Token t;
        if (data[at] == '"') {
            t.quoted = true;
            t.begin = at + 1;
            t.end = std::min(data.find('"', t.begin), data.find('\0', t.begin));
            if (t.end == std::string_view::npos)
                t.end = data.size();
            at = t.end + 1;
        } else {
            t.begin = at;
            while (at < data.size() && static_cast<unsigned char>(data[at]) > ' ')
                ++at;
            t.end = at;
        }
        out.push_back(t);
    }
    return out;
}

// A string the game shows, and its key in the pack's table.
struct Entry {
    std::string key;
    Token token;
};

bool matches(const Tag &tag, std::string_view word) {
    if (!tag.numbered)
        return word == tag.word;
    return word.size() > tag.word.size() && word.starts_with(tag.word) &&
           std::all_of(word.begin() + std::ptrdiff_t(tag.word.size()), word.end(),
                       [](char c) { return c >= '0' && c <= '9'; });
}

bool anyMatches(const std::vector<Tag> &tags, std::string_view word) {
    return std::any_of(tags.begin(), tags.end(), [&](const Tag &t) { return matches(t, word); });
}

// The strings of `data` the game shows, by their keys. A key twice in a
// table is told apart by its place ("NAME #2"). "/" alone is a place kept
// empty (ui.qvm 9049), and an empty string shows nothing to translate.
std::vector<Entry> entriesOf(const Table &table, std::string_view data) {
    const std::vector<Token> tokens = tokensOf(data);
    const auto word = [&](const Token &t) { return data.substr(t.begin, t.end - t.begin); };
    std::vector<Entry> out;
    const auto add = [&](std::string key, const Token &t) {
        const std::string_view text = word(t);
        if (t.quoted && !text.empty() && text != "/")
            out.push_back({std::move(key), t});
    };
    switch (table.kind) {
    case Kind::kList:
        for (size_t i = 0; i < tokens.size(); ++i)
            add(std::to_string(i + 1), tokens[i]);
        break;
    case Kind::kPairs:
        for (size_t i = 0; i < tokens.size(); ++i)
            add(std::to_string(i / 2 + 1) + (i % 2 ? " description" : ""), tokens[i]);
        break;
    case Kind::kKeyed:
    case Kind::kRows:
        for (size_t i = 0; i < tokens.size(); ++i) {
            if (tokens[i].quoted)
                continue;
            const std::string key(word(tokens[i]));
            for (int n = 1; n <= table.texts && i + size_t(n) < tokens.size() && tokens[i + size_t(n)].quoted; ++n)
                add(n == 1 ? key : key + " " + std::to_string(n), tokens[i + size_t(n)]);
        }
        break;
    case Kind::kTagged: {
        std::vector<std::string> group; // the heads it's under, outermost first
        for (size_t i = 0; i + 1 < tokens.size(); ++i) {
            if (tokens[i].quoted || !tokens[i + 1].quoted)
                continue;
            const std::string key(word(tokens[i]));
            const auto head =
                std::find_if(table.heads.begin(), table.heads.end(), [&](const Tag &t) { return matches(t, key); });
            if (head != table.heads.end()) {
                group.resize(std::min(group.size(), size_t(head - table.heads.begin())));
                group.push_back(key);
                std::string name;
                for (const std::string &g : group)
                    name += (name.empty() ? "" : " ") + g;
                add(name, tokens[i + 1]);
            } else if (anyMatches(table.tags, key)) {
                std::string name;
                for (const std::string &g : group)
                    name += g + " ";
                add(name + key, tokens[i + 1]);
            }
        }
        break;
    }
    case Kind::kBlocks: {
        std::string name;
        for (size_t i = 0; i + 1 < tokens.size(); ++i) {
            const std::string_view w = word(tokens[i]);
            if (tokens[i].quoted)
                continue;
            if (w == "{")
                name.clear();
            else if (anyMatches(table.heads, w) && !tokens[i + 1].quoted)
                name = word(tokens[i + 1]);
            else if (anyMatches(table.tags, w) && !name.empty())
                add(name, tokens[i + 1]);
        }
        break;
    }
    }
    std::map<std::string, int> seen;
    for (Entry &e : out)
        if (const int n = ++seen[e.key]; n > 1)
            e.key += " #" + std::to_string(n);
    return out;
}

std::string_view textOf(std::string_view data, const Entry &e) {
    return data.substr(e.token.begin, e.token.end - e.token.begin);
}

// The kinds of printf conversion in a string, in order: the game fills
// some strings in with its own (sp_ingametext's %02d), and one it hasn't
// got reads what isn't there. "%%" is a percent sign, and so is one
// before what no conversion is (the PADDs' "75%/n", "100% accurate").
std::string conversions(std::string_view s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '%')
            continue;
        size_t j = i + 1;
        if (j < s.size() && s[j] == '%') {
            i = j;
            continue;
        }
        while (j < s.size() && std::string_view("-+ #0123456789.lhL*").find(s[j]) != std::string_view::npos)
            ++j;
        if (j < s.size() && std::string_view("diouxXcsfeEgGpSC").find(s[j]) != std::string_view::npos) {
            out += s[j];
            i = j;
        }
    }
    return out;
}

// A translation as the game reads it, a byte a letter: a line end or tab
// is a space, as no English string has one, and a quote, which would end
// the string, an apostrophe.
std::string shown(std::string_view translation, text::CodePage codePage) {
    std::string flat(translation);
    std::replace_if(flat.begin(), flat.end(), [](char c) { return c == '\n' || c == '\r' || c == '\t'; }, ' ');
    std::replace(flat.begin(), flat.end(), '"', '\'');
    return text::toCodePage(flat, codePage);
}

std::string_view asText(const std::vector<uint8_t> &bytes) {
    return {reinterpret_cast<const char *>(bytes.data()), bytes.size()};
}

// `data` with the first `most` strings of `applied` it has written in.
std::string filledText(const Table &table, std::string_view file, std::string_view data,
                       const std::map<TranslationKey, std::string> &applied, size_t most, text::CodePage codePage) {
    std::string out;
    size_t at = 0;
    size_t filled = 0;
    for (const Entry &e : entriesOf(table, data)) {
        if (filled == most)
            break;
        const auto found = applied.find({std::string(file), e.key, ""});
        if (found == applied.end())
            continue;
        const std::string_view english = textOf(data, e);
        std::string written = shown(found->second, codePage);
        if (written == english || conversions(written) != conversions(english))
            continue;
        written.resize(std::min(written.size(), kStringBytes));
        out.append(data.substr(at, e.token.begin - at));
        out += written;
        at = e.token.end;
        ++filled;
    }
    out.append(data.substr(at));
    return out;
}

// The strings of `applied` filledText writes into `data`, in its order.
std::vector<std::string> writtenKeys(const Table &table, std::string_view file, std::string_view data,
                                     const std::map<TranslationKey, std::string> &applied, text::CodePage codePage) {
    std::vector<std::string> out;
    for (const Entry &e : entriesOf(table, data)) {
        const auto found = applied.find({std::string(file), e.key, ""});
        if (found == applied.end())
            continue;
        const std::string written = shown(found->second, codePage);
        if (written != textOf(data, e) && conversions(written) == conversions(textOf(data, e)))
            out.push_back(e.key);
    }
    return out;
}

// `data` without its comments, which the game skips: what was between two
// tokens a line end if it held one, else a space.
std::string compacted(std::string_view data) {
    std::string out;
    size_t at = 0;
    for (const Token &t : tokensOf(data)) {
        const size_t begin = t.quoted ? t.begin - 1 : t.begin;
        const size_t end = t.quoted ? std::min(t.end + 1, data.size()) : t.end;
        if (!out.empty())
            out += data.substr(at, begin - at).find('\n') != std::string_view::npos ? '\n' : ' ';
        out.append(data.substr(begin, end - begin));
        at = end;
    }
    out += '\n';
    return out;
}

// A table with its translations written in, under its reader's limit: its
// comments dropped if it would be over, then its last translations left
// in English until it isn't.
struct Filled {
    std::string bytes;
    size_t filled = 0; // translations written
    size_t left = 0;   // and left in English, for room
    std::optional<std::string> firstLeft;
    size_t over = 0; // the size it would be with all of them
};

Filled filledFile(const Table &table, std::string_view file, std::string_view data,
                  const std::map<TranslationKey, std::string> &applied, text::CodePage codePage) {
    const std::vector<std::string> keys = writtenKeys(table, file, data, applied, codePage);
    Filled out;
    out.filled = keys.size();
    out.bytes = filledText(table, file, data, applied, keys.size(), codePage);
    const auto fits = [&](const std::string &bytes) { return !table.limit || bytes.size() < table.limit; };
    if (fits(out.bytes))
        return out;
    out.over = out.bytes.size();
    out.bytes = compacted(out.bytes);
    if (fits(out.bytes))
        return out;
    // The most that fit, found by halves: fewer never take more room.
    size_t low = 0;
    size_t high = keys.size();
    while (low < high) {
        const size_t mid = (low + high + 1) / 2;
        if (fits(compacted(filledText(table, file, data, applied, mid, codePage))))
            low = mid;
        else
            high = mid - 1;
    }
    out.filled = low;
    out.left = keys.size() - low;
    out.firstLeft = keys[low];
    out.bytes = compacted(filledText(table, file, data, applied, low, codePage));
    return out;
}

// fonts.dat: per font a { } of 256 { x, y, length } letters, a length of
// -1 where it has none.
Error parseFontEntries(std::string_view data, std::vector<std::vector<FontEntry>> &out) {
    out.clear();
    int depth = 0;
    std::vector<FontEntry> font;
    int letter = 0;
    std::vector<long> numbers;
    for (const Token &t : tokensOf(data)) {
        const std::string_view w = data.substr(t.begin, t.end - t.begin);
        if (w == "{") {
            ++depth;
            if (depth == 1) {
                font.assign(256, FontEntry{});
                letter = 0;
            }
            numbers.clear();
        } else if (w == "}") {
            if (depth == 2) {
                if (numbers.size() != 3)
                    return Error::fail("letter " + std::to_string(letter) + " hasn't three numbers");
                if (letter < 256)
                    font[size_t(letter)] = {int(numbers[0]), int(numbers[1]), int(numbers[2])};
                ++letter;
            } else if (depth == 1) {
                out.push_back(font);
            }
            --depth;
        } else if (depth == 2) {
            std::string number(w);
            if (!number.empty() && number.back() == ',')
                number.pop_back();
            if (!number.empty())
                numbers.push_back(std::strtol(number.c_str(), nullptr, 10));
        }
    }
    if (out.size() != std::size(kFontNames))
        return Error::fail("it has " + std::to_string(out.size()) + " fonts, not 3");
    return Error::success();
}

// fonts.dat as the game's parser reads it, a font a block.
std::string writeFontEntries(const std::vector<std::vector<FontEntry>> &fonts) {
    std::string out;
    for (const std::vector<FontEntry> &font : fonts) {
        out += "{\n";
        for (const FontEntry &e : font)
            out += "{ " + std::to_string(e.x) + ", " + std::to_string(e.y) + ", " + std::to_string(e.length) + ", }\n";
        out += "}\n";
    }
    return out;
}

class TextFiles : public Archive {
public:
    explicit TextFiles(std::shared_ptr<const SearchSet> set) : _set(std::move(set)) {
        for (const Table &t : tables())
            if (_set->has(t.name))
                _names.emplace_back(t.name);
        if (_set->has(kFonts))
            _names.emplace_back(kFonts);
        for (const std::string_view name : kFontPictures)
            if (_set->has(name))
                _names.emplace_back(name);
        if (_set->has(kCharsGrid))
            _names.emplace_back(kCharsGrid);
    }

    std::vector<std::string> list() const override { return _names; }
    bool has(std::string_view name) const override {
        const std::string normal = normalizeArchiveName(name);
        return std::find(_names.begin(), _names.end(), normal) != _names.end();
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        if (!has(name))
            return Error::fail("No " + std::string(name) + " among the game's text");
        return _set->read(name, out);
    }
    std::string describe() const override { return "Elite Force's text"; }

private:
    std::shared_ptr<const SearchSet> _set;
    std::vector<std::string> _names;
};

// A translation's files, as they are written.
class WrittenFiles : public Archive {
public:
    void add(std::string name, std::vector<uint8_t> bytes) { _files.emplace(std::move(name), std::move(bytes)); }
    bool empty() const { return _files.empty(); }

    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, bytes] : _files)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return _files.count(normalizeArchiveName(name)) != 0; }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto found = _files.find(normalizeArchiveName(name));
        if (found == _files.end())
            return Error::fail("No " + std::string(name) + " in the translation");
        out = found->second;
        return Error::success();
    }
    std::string describe() const override { return "the translation"; }

private:
    std::map<std::string, std::vector<uint8_t>> _files;
};

class Adapter : public TranslationAdapter {
public:
    std::vector<std::string> typing() const override {
        return {
            "the menus' fields, the console and chat: the pack's letters, in its code page; a name goes to other players as those bytes"};
    }
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        for (const std::string &name : files.list()) {
            const Table *table = tableOf(name);
            std::vector<uint8_t> bytes;
            if (!table || files.read(name, bytes))
                continue;
            const std::string_view data = asText(bytes);
            for (const Entry &e : entriesOf(*table, data))
                out.push_back({{name, e.key, ""}, text::windows1252ToUtf8(textOf(data, e)), kAnyTextFont});
        }
        return out;
    }

    std::string table(std::string_view file) const override {
        const size_t slash = file.rfind('/');
        const std::string_view base = file.substr(slash == std::string_view::npos ? 0 : slash + 1);
        return std::string(base.substr(0, base.rfind('.'))) + ".tsv";
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        const Table *table = tableOf(file);
        if (!table) {
            out = bytes;
            return Error::success();
        }
        const Filled written = filledFile(*table, file, asText(bytes), applied, codePage());
        out.assign(written.bytes.begin(), written.bytes.end());
        if (filled)
            *filled += written.filled;
        return Error::success();
    }

    std::vector<std::string> packFiles(const Archive &pack, const Archive &game) const override {
        std::vector<std::string> out;
        if (!pack.has(kFonts))
            return out;
        for (const std::string &name : game.list())
            if (!tableOf(name) && pack.has(name))
                out.push_back(name);
        return out;
    }

    Error letters(const Archive &files, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        // The fonts as the game is given them: a pack's own as they are,
        // the game's made for the pack's text (fontsForText).
        std::vector<std::vector<FontEntry>> entries;
        if (pack() && pack()->has(std::string(kFonts))) {
            std::vector<uint8_t> bytes;
            if (Error e = files.read(kFonts, bytes))
                return Error::fail("The pack's fonts (" + std::string(kFonts) + ") can't be read");
            if (Error e = parseFontEntries(asText(bytes), entries))
                return Error::fail(std::string(kFonts) + " can't be read: " + e.message);
        } else {
            std::shared_ptr<ttf::Font> made;
            if (Error e = lettersFont(*this, made))
                return e;
            FontsForText forText;
            if (Error e = fontsForText(files, {codePage(), text::CodePage::kWindows1252, made}, forText))
                return e;
            entries = std::move(forText.entries);
        }
        std::vector<std::set<uint8_t>> fonts;
        for (const std::vector<FontEntry> &font : entries) {
            std::set<uint8_t> codes;
            for (size_t b = 0; b < font.size(); ++b)
                if (font[b].length != -1)
                    codes.insert(uint8_t(b));
            fonts.push_back(std::move(codes));
        }
        // The fonts' bytes are the text's code page's letters.
        const auto draws = [given = codePage()](std::set<uint8_t> codes) {
            return [codes = std::move(codes), given](uint32_t c) {
                return text::codePageHas(given, c) && codes.count(text::codePageByte(given, c));
            };
        };
        std::set<uint8_t> all = fonts.front();
        for (size_t i = 0; i < fonts.size(); ++i) {
            out.emplace(kFontNames[i], draws(fonts[i]));
            std::set<uint8_t> both;
            std::set_intersection(all.begin(), all.end(), fonts[i].begin(), fonts[i].end(),
                                  std::inserter(both, both.begin()));
            all = std::move(both);
        }
        out.emplace(kAnyTextFont, draws(std::move(all)));
        return Error::success();
    }

    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> & /*text*/,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        for (const std::string &name : files.list()) {
            const Table *table = tableOf(name);
            std::vector<uint8_t> bytes;
            if (!table || files.read(name, bytes))
                continue;
            const std::string_view data = asText(bytes);
            for (const Entry &e : entriesOf(*table, data)) {
                const TranslationKey key{name, e.key, ""};
                const auto found = applied.find(key);
                if (found == applied.end())
                    continue;
                const std::string_view english = textOf(data, e);
                const std::string written = shown(found->second, codePage());
                if (conversions(written) != conversions(english)) {
                    out.push_back({key, "its % arguments (" + conversions(found->second) + ") aren't the English's (" +
                                            conversions(english) + "): shown in English"});
                    continue;
                }
                if (found->second.find('"') != std::string::npos)
                    out.push_back({key, "a \" would end the game's string: written as '"});
                if (written.size() > kStringBytes)
                    out.push_back({key, std::to_string(written.size() - kStringBytes) + " bytes past the " +
                                            std::to_string(kStringBytes) + " the game reads of a string: cut short"});
            }
            const Filled written = filledFile(*table, name, data, applied, codePage());
            if (written.firstLeft)
                out.push_back({{name, *written.firstLeft, ""},
                               name + " would be " + std::to_string(written.over) + " bytes, and its reader takes " +
                                   std::to_string(table->limit - 1) + ": this and the " +
                                   std::to_string(written.left - 1) + " translations after it shown in English"});
        }
        return out;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
};

} // namespace

namespace {

// Where a byte's letter is drawn other than the font's rows from its top:
// so many rows more, so many pixels lower (negative: higher). The same
// tables are in every program of the three releases that draws the fonts
// (ui.qvm's data at 1512, 3560 and 5608; cgame.qvm, efuix86.dll and
// efgamex86.dll); ui.qvm 3774-3872 draws by them. They're Windows-1252's
// accented letters, given room above.
struct Raise {
    uint8_t first;
    uint8_t last;
    int extra;
    int lower;
};
constexpr Raise kTinyRaises[] = {{0x9f, 0x9f, 2, -3}, {0xbf, 0xbf, 0, -1}, {0xc0, 0xc5, 2, -3}, {0xc7, 0xc7, 2, 0},
                                 {0xc8, 0xcf, 2, -3}, {0xd0, 0xd0, 0, -1}, {0xd1, 0xd3, 2, -3}, {0xd4, 0xd4, 3, -3},
                                 {0xd5, 0xd6, 2, -3}, {0xd8, 0xd8, 0, -1}, {0xd9, 0xdd, 2, -3}, {0xde, 0xdf, 0, -1},
                                 {0xe0, 0xe5, 2, -3}, {0xe7, 0xe7, 2, 0},  {0xe8, 0xef, 2, -3}, {0xf1, 0xf6, 2, -3},
                                 {0xf8, 0xf8, 0, -1}, {0xf9, 0xfd, 2, -3}, {0xfe, 0xfe, 0, -1}, {0xff, 0xff, 2, -3}};
constexpr Raise kMediumRaises[] = {
    {0xbf, 0xc5, 2, -2}, {0xc7, 0xc7, 1, 1}, {0xc8, 0xcf, 2, -2}, {0xd1, 0xd6, 2, -2}, {0xd9, 0xdd, 2, -2}};
constexpr Raise kBigRaises[] = {{0xbf, 0xc5, 3, -3}, {0xc7, 0xc7, 3, 1},  {0xc8, 0xcf, 3, -3}, {0xd1, 0xd6, 3, -3},
                                {0xd9, 0xdd, 3, -3}, {0xe0, 0xe5, 3, -3}, {0xe7, 0xe7, 3, 1},  {0xe8, 0xef, 3, -3},
                                {0xf1, 0xf6, 3, -3}, {0xf9, 0xfd, 3, -3}, {0xff, 0xff, 3, -3}};

// A byte's rows: `rows` of its place, drawn from `lower` below the font's top.
struct Rows {
    int rows;
    int lower;
    bool operator==(const Rows &) const = default;
};

Rows rowsOf(size_t font, uint8_t byte) {
    const auto find = [byte](const auto &raises) -> std::optional<Raise> {
        for (const Raise &r : raises)
            if (byte >= r.first && byte <= r.last)
                return r;
        return std::nullopt;
    };
    const std::optional<Raise> r = font == 0 ? find(kTinyRaises) : font == 1 ? find(kMediumRaises) : find(kBigRaises);
    const int height = kFontHeights[font];
    return r ? Rows{height + r->extra, r->lower} : Rows{height, 0};
}

// A glyph's cell: the font's rows, and `top` more above them, as high as
// any letter is drawn. Not below them: letters made to fit the cell would
// put what goes below the line (Д's feet) in rows most bytes don't draw.
struct Cell {
    int top = 0;
    int height = 0;
};

Cell cellOf(size_t font) {
    int top = 0;
    for (unsigned b = 0; b < 256; ++b)
        top = std::max(top, -rowsOf(font, uint8_t(b)).lower);
    return {top, top + kFontHeights[font]};
}

} // namespace

Error fontsForText(const Archive &files, const FontLettering &lettering, FontsForText &out) {
    out = {};
    std::vector<uint8_t> bytes;
    if (Error e = files.read(kFonts, bytes))
        return Error::fail("The game's fonts (" + std::string(kFonts) + ") aren't found");
    std::vector<std::vector<FontEntry>> fonts;
    if (Error e = parseFontEntries(asText(bytes), fonts))
        return Error::fail(std::string(kFonts) + " can't be read: " + e.message);
    out.entries = fonts;
    out.unplaced.assign(fonts.size(), 0);
    out.cut.assign(fonts.size(), 0);
    for (size_t i = 0; i < fonts.size(); ++i) {
        const std::string picture(kFontPictures[i]);
        std::vector<uint8_t> file;
        image::Image img;
        if (Error e = files.read(picture, file))
            return Error::fail("The font's picture " + picture + " isn't found");
        if (Error e = image::decode(file, img))
            return Error::fail(picture + " can't be read: " + e.message);
        // fonts.dat's places are in pixels of a picture 256 square.
        if (img.w != 256 || img.h != 256)
            return Error::fail(picture + " isn't 256 by 256");
        out.pictures.push_back(file);
        const Cell cell = cellOf(i);
        const auto inPicture = [i](uint8_t byte, const FontEntry &e) {
            return e.length > 0 && e.x >= 0 && e.y >= 0 && e.x + e.length <= 256 && e.y + rowsOf(i, byte).rows <= 256;
        };
        const auto alpha = [&img](int x, int y) -> uint8_t & {
            return img.rgba[(size_t(y) * 256 + size_t(x)) * 4 + 3];
        };
        // A letter's glyph is its place's coverage, the picture's alpha,
        // in its cell's rows as the game draws it.
        std::map<uint8_t, BitmapGlyph> own;
        for (size_t b = 0; b < 256; ++b) {
            const FontEntry &e = fonts[i][b];
            if (!inPicture(uint8_t(b), e))
                continue;
            const Rows r = rowsOf(i, uint8_t(b));
            BitmapGlyph g{e.length, cell.height, std::vector<uint8_t>(size_t(e.length) * size_t(cell.height), 0)};
            // Ç's cedilla, below the cell, isn't kept: only built letters would use it.
            for (int k = 0; k < r.rows && k + r.lower + cell.top < cell.height; ++k)
                for (int x = 0; x < e.length; ++x)
                    g.pixels[size_t(k + r.lower + cell.top) * size_t(e.length) + size_t(x)] = alpha(e.x + x, e.y + k);
            own.emplace(uint8_t(b), std::move(g));
        }
        auto letters = std::make_shared<BitmapLetters>(lettering.glyphs([&own](uint8_t byte) -> const BitmapGlyph * {
            auto it = own.find(byte);
            return it == own.end() ? nullptr : &it->second;
        }));
        const TextLetters text = lettering.textLetters(letters);

        std::vector<FontEntry> &entries = out.entries[i];
        std::vector<std::pair<uint8_t, const BitmapGlyph *>> added;
        // The big and tiny fonts draw a small letter as its capital, a to z
        // at A to Z's places: so too the pack's.
        bool capitalsOnly = true;
        for (unsigned c = 'a'; c <= 'z'; ++c)
            capitalsOnly = capitalsOnly && fonts[i][c] == fonts[i][c - 32];
        std::map<uint8_t, uint8_t> asCapital;
        // Below the space are no letters.
        for (unsigned code = '!'; code <= 0xFF; ++code) {
            const auto byte = uint8_t(code);
            const uint32_t letter = text.letter(byte);
            const uint32_t capital = text::toUpperLetter(letter);
            if (capitalsOnly && capital != letter && text::codePageHas(text.codePage(), capital)) {
                asCapital.emplace(byte, text::codePageByte(text.codePage(), capital));
                entries[byte] = FontEntry{};
                continue;
            }
            const BitmapGlyph *glyph = text.glyph(byte);
            auto ownGlyph = own.find(byte);
            if (glyph && ownGlyph != own.end() && *glyph == ownGlyph->second)
                continue;
            entries[byte] = FontEntry{};
            if (glyph)
                added.emplace_back(byte, glyph);
        }
        // A small letter shares its capital's place where both are drawn
        // in the same rows, else has the capital's glyph placed for it.
        for (const auto &[byte, capital] : asCapital)
            if (rowsOf(i, byte) != rowsOf(i, capital))
                if (const BitmapGlyph *glyph = text.glyph(capital))
                    added.emplace_back(byte, glyph);
        if (!added.empty()) {
            // The picture packed again, from the top left: the game's own
            // layout leaves gaps and rows too few for an alphabet more. A
            // letter kept is copied, its place's pixels as they are; one
            // place each for the bytes that share it.
            struct Item {
                std::vector<uint8_t> bytes;
                const BitmapGlyph *glyph = nullptr; // null: kept, copied from `from`
                FontEntry from;
                Rows rows{};
                int order = 0; // kept, then the alphabet from 0xC0, then the rest
            };
            std::vector<Item> items;
            std::map<std::tuple<int, int, int, int, int>, size_t> keptAt; // place and rows → item
            std::map<std::tuple<const BitmapGlyph *, int, int>, size_t> madeAs;
            for (unsigned b = '!'; b <= 0xFF; ++b) {
                const auto byte = uint8_t(b);
                const FontEntry &e = entries[byte];
                if (!inPicture(byte, e))
                    continue;
                const Rows r = rowsOf(i, byte);
                const auto key = std::tuple{e.x, e.y, e.length, r.rows, r.lower};
                if (auto it = keptAt.find(key); it != keptAt.end()) {
                    items[it->second].bytes.push_back(byte);
                    continue;
                }
                keptAt.emplace(key, items.size());
                items.push_back({{byte}, nullptr, e, r, 0});
            }
            for (const auto &[byte, glyph] : added) {
                const Rows r = rowsOf(i, byte);
                const auto key = std::tuple{glyph, r.rows, r.lower};
                if (auto it = madeAs.find(key); it != madeAs.end()) {
                    items[it->second].bytes.push_back(byte);
                    continue;
                }
                madeAs.emplace(key, items.size());
                items.push_back({{byte}, glyph, {}, r, byte >= 0xC0 ? 1 : 2});
            }
            // Within each, the tallest first, for a shelf's rows to be its first letter's.
            std::stable_sort(items.begin(), items.end(), [](const Item &a, const Item &b) {
                return a.order != b.order ? a.order < b.order : a.rows.rows > b.rows.rows;
            });
            image::Image packed = img;
            std::fill(packed.rgba.begin(), packed.rgba.end(), uint8_t(0));
            // Shelves a row apart, letters a column apart, for the
            // picture's filtering not to take in a neighbour's.
            int x = 0;
            int shelf = 0;
            int shelfRows = 0;
            for (const Item &item : items) {
                const int w = item.glyph ? item.glyph->width : item.from.length;
                if (x + w > 256) {
                    shelf += shelfRows + 1;
                    x = 0;
                    shelfRows = 0;
                }
                // A shelf is as tall as its tallest; nothing is below it yet.
                if (w > 256 || shelf + item.rows.rows > 256) {
                    for (const uint8_t byte : item.bytes)
                        entries[byte] = FontEntry{};
                    out.unplaced[i] += int(item.bytes.size());
                    continue;
                }
                const FontEntry at{x, shelf, w};
                bool cut = false;
                for (int k = 0; k < item.rows.rows; ++k)
                    for (int c = 0; c < w; ++c) {
                        uint8_t *p = packed.pixel(at.x + c, at.y + k);
                        if (!item.glyph) {
                            const uint8_t *q = img.pixel(item.from.x + c, item.from.y + k);
                            std::copy(q, q + 4, p);
                            continue;
                        }
                        // The cell's row the game draws here.
                        const int row = k + item.rows.lower + cell.top;
                        p[0] = p[1] = p[2] = 255;
                        p[3] =
                            row >= 0 && row < cell.height ? item.glyph->pixels[size_t(row) * size_t(w) + size_t(c)] : 0;
                    }
                // Ink in rows of the cell the game doesn't draw of this byte is lost.
                if (item.glyph)
                    for (int row = 0; row < cell.height; ++row) {
                        const int k = row - cell.top - item.rows.lower;
                        if (k >= 0 && k < item.rows.rows)
                            continue;
                        for (int c = 0; c < w; ++c)
                            cut = cut || item.glyph->pixels[size_t(row) * size_t(w) + size_t(c)] != 0;
                    }
                out.cut[i] += cut ? int(item.bytes.size()) : 0;
                for (const uint8_t byte : item.bytes)
                    entries[byte] = at;
                x += w + 1;
                shelfRows = std::max(shelfRows, item.rows.rows);
            }
            img = std::move(packed);
        }
        for (const auto &[byte, capital] : asCapital)
            if (rowsOf(i, byte) == rowsOf(i, capital))
                entries[byte] = entries[capital];
        if (entries != fonts[i]) {
            out.changed = true;
            out.pictures.back() = image::encodeTga(img, true);
        }
    }
    // At most 768 lines of "{ 255, 255, 256, }": 14,604 bytes, within the
    // 20,000 the game reads fonts.dat into (syscalls.md).
    out.fonts = writeFontEntries(out.entries);
    return Error::success();
}

Error charsGridForText(const Archive &files, const FontLettering &lettering, CharsGridForText &out) {
    out = {};
    const std::string picture(kCharsGrid);
    std::vector<uint8_t> file;
    image::Image img;
    if (Error e = files.read(picture, file))
        return Error::fail("The fields' letters " + picture + " aren't found");
    if (Error e = image::decode(file, img))
        return Error::fail(picture + " can't be read: " + e.message);
    if (img.w != 16 * kGridCell || img.h != 16 * kGridCell)
        return Error::fail(picture + " isn't 256 by 256");
    // A cell's ink starts a row below its top, so a capital has a row or
    // two above it: letters are built in a cell taller by kGridRoom, and
    // one reaching above the cell is squeezed down into it, as the game's
    // own À and the like are drawn shorter than A.
    constexpr int kGridRoom = 6;
    constexpr int kTall = kGridCell + kGridRoom;
    const auto cellOf = [&img](unsigned b) {
        std::vector<uint8_t> cell(size_t(kGridDrawn) * kGridCell);
        for (int y = 0; y < kGridCell; ++y)
            for (int x = 0; x < kGridDrawn; ++x)
                cell[size_t(y) * kGridDrawn + size_t(x)] =
                    img.pixel(int(b % 16) * kGridCell + x, int(b / 16) * kGridCell + y)[3];
        return cell;
    };
    std::map<uint8_t, BitmapGlyph> own;
    for (unsigned b = 0; b < 256; ++b) {
        const std::vector<uint8_t> cell = cellOf(b);
        if (std::all_of(cell.begin(), cell.end(), [](uint8_t a) { return a == 0; }))
            continue;
        BitmapGlyph g{kGridDrawn, kTall, std::vector<uint8_t>(size_t(kGridDrawn) * kTall, 0)};
        std::copy(cell.begin(), cell.end(), g.pixels.begin() + ptrdiff_t(kGridRoom) * kGridDrawn);
        own.emplace(uint8_t(b), std::move(g));
    }
    auto letters = std::make_shared<BitmapLetters>(lettering.glyphs([&own](uint8_t byte) -> const BitmapGlyph * {
        auto it = own.find(byte);
        return it == own.end() ? nullptr : &it->second;
    }));
    const TextLetters text = lettering.textLetters(letters);
    // A glyph of the tall cell as the cell's drawn columns.
    const auto fitted = [](const BitmapGlyph &glyph) {
        std::vector<uint8_t> cell(size_t(kGridDrawn) * kGridCell, 0);
        // A made letter wider than the drawn columns keeps its middle.
        const int skip = std::max(0, (glyph.width - kGridDrawn) / 2);
        const int at = std::max(0, (kGridDrawn - glyph.width) / 2);
        const auto alpha = [&](int y, int x) {
            return y >= 0 && y < glyph.height && x + skip < glyph.width
                       ? glyph.pixels[size_t(y) * size_t(glyph.width) + size_t(x + skip)]
                       : uint8_t(0);
        };
        int top = glyph.height;
        int bottom = -1;
        for (int y = 0; y < glyph.height; ++y)
            for (int x = 0; x + skip < glyph.width; ++x)
                if (alpha(y, x)) {
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
        if (bottom < 0)
            return cell;
        bottom = std::min(bottom, kTall - 1);
        // Rows [top, bottom] of the tall cell to [first, last] of the cell.
        const int first = std::max(1, top - kGridRoom);
        const int last = bottom - kGridRoom;
        if (last < first)
            return cell;
        const int span = bottom - top + 1;
        const int rows = last - first + 1;
        for (int y = first; y <= last; ++y)
            for (int x = 0; x + at < kGridDrawn; ++x) {
                // Each row of the cell the mean of the tall rows it covers.
                int sum = 0;
                int count = 0;
                for (int k = top + (y - first) * span / rows; k < top + (y - first + 1) * span / rows || count == 0;
                     ++k) {
                    sum += alpha(k, x);
                    ++count;
                }
                cell[size_t(y) * kGridDrawn + size_t(x + at)] = uint8_t(sum / count);
            }
        return cell;
    };
    // The grid's capitals start in the cell's first rows, where the
    // builder puts a capital's accent on its top. One built over a capital
    // has its small letter's accent instead, a row above it, to be
    // squeezed down with it.
    const auto inkTop = [](const BitmapGlyph &g) {
        for (int y = 0; y < g.height; ++y)
            for (int x = 0; x < g.width; ++x)
                if (g.pixels[size_t(y) * size_t(g.width) + size_t(x)])
                    return y;
        return g.height;
    };
    // The capital `base` with `small`'s accent over it, or none.
    const auto withAccentOf = [&](const BitmapGlyph &base, uint32_t small) -> std::optional<BitmapGlyph> {
        const LetterParts *smallParts = letterParts(small);
        const BitmapGlyph *smallGlyph = letters->glyph(small);
        const BitmapGlyph *smallBase = smallParts ? letters->glyph(smallParts->base) : nullptr;
        if (!smallGlyph || !smallBase || base.width != smallGlyph->width || base.height != smallGlyph->height)
            return std::nullopt;
        // The accent: the small letter's rows above its base's top.
        const int accentEnd = inkTop(*smallBase);
        int accentTop = accentEnd;
        int accentBottom = -1;
        for (int y = 0; y < accentEnd; ++y)
            for (int x = 0; x < smallGlyph->width; ++x)
                if (smallGlyph->pixels[size_t(y) * size_t(smallGlyph->width) + size_t(x)]) {
                    accentTop = std::min(accentTop, y);
                    accentBottom = std::max(accentBottom, y);
                }
        const int shift = inkTop(base) - 2 - accentBottom;
        if (accentBottom < 0 || accentTop + shift < 0)
            return std::nullopt;
        BitmapGlyph made = base;
        for (int y = accentTop; y <= accentBottom; ++y)
            for (int x = 0; x < made.width; ++x) {
                uint8_t &p = made.pixels[size_t(y + shift) * size_t(made.width) + size_t(x)];
                p = std::max(p, smallGlyph->pixels[size_t(y) * size_t(made.width) + size_t(x)]);
            }
        return made;
    };
    std::map<uint8_t, BitmapGlyph> capitals;
    const auto capitalOf = [&](uint8_t byte) -> const BitmapGlyph * {
        const uint32_t letter = text.letter(byte);
        const LetterParts *parts = letterParts(letter);
        // Not the font's own: built, or made of the pack's font.
        if (text::toLowerLetter(letter) == letter || !parts || (letters->has(letter) && !letters->builds(letter)) ||
            (parts->place != AccentPlace::kAbove && parts->place != AccentPlace::kBar))
            return nullptr;
        const BitmapGlyph *base = letters->glyph(parts->base);
        if (!base)
            return nullptr;
        // Its own small letter's accent, else another's with it over the
        // letter: ť and ď have the caron after them, and ĺ's acute is over
        // an ascender, too high to be a row over a capital.
        std::vector<uint32_t> donors{text::toLowerLetter(letter)};
        for (uint32_t c = 0xE0; c < 0x180; ++c)
            if (const LetterParts *p = letterParts(c);
                p && p->accent == parts->accent && p->place == parts->place && text::toUpperLetter(c) != c)
                donors.push_back(c);
        for (const uint32_t small : donors) {
            const LetterParts *p = letterParts(small);
            if (!p || p->place != parts->place)
                continue;
            if (std::optional<BitmapGlyph> made = withAccentOf(*base, small))
                return &capitals.emplace(byte, std::move(*made)).first->second;
        }
        return nullptr;
    };
    const image::Image game = img;
    // Below the space are no letters.
    for (unsigned code = '!'; code <= 0xFF; ++code) {
        const auto byte = uint8_t(code);
        // The game's own letter at its own byte: its cell as it is, which
        // fitting could move.
        if (!text.made(byte) && text.letter(byte) == text::codePageCodePoint(lettering.font, byte) &&
            letters->has(text.letter(byte)) && !letters->builds(text.letter(byte)))
            continue;
        const BitmapGlyph *glyph = capitalOf(byte);
        if (!glyph)
            glyph = text.glyph(byte);
        if (!glyph && text::codePageHas(text.codePage(), text.letter(byte)))
            ++out.missing;
        const std::vector<uint8_t> cell = glyph ? fitted(*glyph) : std::vector<uint8_t>(size_t(kGridDrawn) * kGridCell);
        if (cell == cellOf(code))
            continue;
        for (int y = 0; y < kGridCell; ++y)
            for (int x = 0; x < kGridDrawn; ++x) {
                uint8_t *p = img.pixel(int(code % 16) * kGridCell + x, int(code / 16) * kGridCell + y);
                p[0] = p[1] = p[2] = 255;
                p[3] = cell[size_t(y) * kGridDrawn + size_t(x)];
            }
    }
    out.changed = img.rgba != game.rgba;
    out.picture = out.changed ? image::encodeTga(img, true) : file;
    return Error::success();
}

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    static const auto kAdapter = std::make_shared<Adapter>();
    return kAdapter;
}

std::unique_ptr<Archive> textFiles(std::shared_ptr<const SearchSet> set) {
    return std::make_unique<TextFiles>(std::move(set));
}

Error translateMounted(SearchSet &set, const ContentSession *session, const std::filesystem::path &packFolder,
                       std::vector<std::string> *log, std::optional<text::CodePage> *typed) {
    // `set` is the caller's, and outlives what reads it here.
    const std::shared_ptr<const SearchSet> mounted(std::shared_ptr<const SearchSet>(), &set);
    std::unique_ptr<Archive> translated = textFiles(mounted);
    const Archive *untranslated = translated.get();
    TranslationLettering lettering;
    if (session) {
        if (Error e = applyTranslation(translationAdapter(), *session, translated, log, &lettering))
            return e;
    } else if (!packFolder.empty()) {
        if (Error e = applyTranslationFolder(translationAdapter(), packFolder, packFolder.filename().string(),
                                             translated, log, &lettering))
            return e;
    }
    if (typed)
        *typed = lettering.adapter ? std::optional(lettering.codePage()) : std::nullopt;
    if (translated.get() == untranslated)
        return Error::success();
    const std::unique_ptr<Archive> game = textFiles(mounted);
    auto written = std::make_unique<WrittenFiles>();
    for (const std::string &name : game->list()) {
        std::vector<uint8_t> bytes;
        std::vector<uint8_t> original;
        if (translated->read(name, bytes) || (!game->read(name, original) && original == bytes))
            continue;
        written->add(name, std::move(bytes));
    }
    // The game's fonts made for the pack's text, where it changes some
    // text and brings no fonts of its own.
    if (!written->empty() && lettering.adapter && lettering.adapter->pack() &&
        !lettering.adapter->pack()->has(std::string(kFonts))) {
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*lettering.adapter, made))
            return e;
        FontsForText fonts;
        if (Error e = fontsForText(*game, fontLettering(lettering, made, kFonts), fonts)) {
            if (log)
                log->push_back("The game's fonts are kept as they are: " + e.message);
        } else if (fonts.changed) {
            written->add(std::string(kFonts), std::vector<uint8_t>(fonts.fonts.begin(), fonts.fonts.end()));
            for (size_t i = 0; i < fonts.pictures.size(); ++i)
                written->add(std::string(kFontPictures[i]), std::move(fonts.pictures[i]));
            if (log) {
                log->push_back("The game's fonts written with the pack's letters");
                for (size_t i = 0; i < fonts.unplaced.size(); ++i) {
                    if (fonts.unplaced[i])
                        log->push_back(std::to_string(fonts.unplaced[i]) + " of the " + kFontNames[i] +
                                       " font's letters have no room in its picture: drawn as nothing");
                    if (fonts.cut[i])
                        log->push_back(std::to_string(fonts.cut[i]) + " of the " + kFontNames[i] +
                                       " font's letters reach past the rows the game draws of their byte: cut");
                }
            }
        }
        CharsGridForText grid;
        if (Error e = charsGridForText(*game, fontLettering(lettering, made, kCharsGrid), grid)) {
            if (log)
                log->push_back("The fields' letters are kept as they are: " + e.message);
        } else if (grid.changed) {
            written->add(std::string(kCharsGrid), std::move(grid.picture));
            if (log) {
                log->push_back("The fields' letters written with the pack's");
                if (grid.missing)
                    log->push_back(std::to_string(grid.missing) +
                                   " of the pack's letters have no glyph for the fields: drawn as nothing");
            }
        }
    }
    // The translation's fields' letters, made or the pack's own, drawn past 0x7F.
    if (written->has(kCharsGrid))
        written->add(std::string(kGridShader), std::vector<uint8_t>(kGridShaderText.begin(), kGridShaderText.end()));
    if (!written->empty())
        set.add(std::move(written), kTranslationPriority);
    return Error::success();
}

} // namespace reluva::idtech3::eliteforce
