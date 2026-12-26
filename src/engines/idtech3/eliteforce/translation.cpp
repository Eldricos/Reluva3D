// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/eliteforce/translation.h"

#include "common/text.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <map>
#include <optional>
#include <set>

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
Error parseFonts(std::string_view data, std::vector<std::set<uint8_t>> &out) {
    out.clear();
    int depth = 0;
    std::set<uint8_t> font;
    int letter = 0;
    std::vector<long> numbers;
    for (const Token &t : tokensOf(data)) {
        const std::string_view w = data.substr(t.begin, t.end - t.begin);
        if (w == "{") {
            ++depth;
            if (depth == 1) {
                font.clear();
                letter = 0;
            }
            numbers.clear();
        } else if (w == "}") {
            if (depth == 2) {
                if (numbers.size() != 3)
                    return Error::fail("letter " + std::to_string(letter) + " hasn't three numbers");
                if (numbers[2] != -1 && letter < 256)
                    font.insert(uint8_t(letter));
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
        std::vector<uint8_t> bytes;
        if (Error e = files.read(kFonts, bytes))
            return Error::fail("The game's fonts (" + std::string(kFonts) + ") aren't found");
        std::vector<std::set<uint8_t>> fonts;
        if (Error e = parseFonts(asText(bytes), fonts))
            return Error::fail(std::string(kFonts) + " can't be read: " + e.message);
        // The game's fonts are Windows-1252's: a byte of another code page
        // is drawn as that code page's letter only where both have it.
        const auto draws = [given = codePage()](std::set<uint8_t> codes) {
            return [codes = std::move(codes), given](uint32_t c) {
                return text::codePageShows(given, text::CodePage::kWindows1252, c) &&
                       codes.count(text::codePageByte(given, c));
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

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    static const auto kAdapter = std::make_shared<Adapter>();
    return kAdapter;
}

std::unique_ptr<Archive> textFiles(std::shared_ptr<const SearchSet> set) {
    return std::make_unique<TextFiles>(std::move(set));
}

Error translateMounted(SearchSet &set, const ContentSession *session, const std::filesystem::path &packFolder,
                       std::vector<std::string> *log) {
    // `set` is the caller's, and outlives what reads it here.
    const std::shared_ptr<const SearchSet> mounted(std::shared_ptr<const SearchSet>(), &set);
    std::unique_ptr<Archive> translated = textFiles(mounted);
    const Archive *untranslated = translated.get();
    if (session) {
        if (Error e = applyTranslation(translationAdapter(), *session, translated, log))
            return e;
    } else if (!packFolder.empty()) {
        if (Error e = applyTranslationFolder(translationAdapter(), packFolder, packFolder.filename().string(),
                                             translated, log))
            return e;
    }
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
    if (!written->empty())
        set.add(std::move(written), kTranslationPriority);
    return Error::success();
}

} // namespace reluva::idtech3::eliteforce
