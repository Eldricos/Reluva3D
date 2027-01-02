// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sith/translation.h"

#include "common/content_folders.h"
#include "common/fs.h"
#include "common/text.h"
#include "engines/sith/formats/font.h"
#include "engines/sith/formats/gob.h"
#include "graphics/bitmap_letters.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>

namespace reluva::sith {

namespace {

namespace stdfs = std::filesystem;

// The tables the games read from their resources, in the order a pack's
// tables list them; Mysteries of the Sith has no cutstrings.uni.
constexpr const char *kResourceTables[] = {"ui/jkstrings.uni", "ui/cutstrings.uni", "ui/credits.uni",
                                           "misc/sithstrings.uni"};
constexpr const char *kEpisodeTable = "misc/cogstrings.uni";

// The fonts text is drawn in, by their names in ui/sft; the digit fonts
// draw only the HUD's numbers. msgfonts and msgfont16s are Mysteries of
// the Sith's alone.
constexpr const char *kTextFonts[] = {"small0",  "small1",    "med0",     "med1",       "med2",        "large0",
                                      "large1",  "large2",    "flfont0",  "flfont1",    "flfont2",     "fltitle",
                                      "msgfont", "msgfont16", "msgfonts", "msgfont16s", "subtitlefont"};
constexpr const char *kSubtitleFont = "subtitlefont";
constexpr const char *kCreditLarge = "creditlarge";
constexpr const char *kCreditSmall = "creditsmall";
// The menus', the HUD's and the levels' text is drawn in whichever of
// kTextFonts the screen uses; a letter counts where all of them have it.
constexpr const char *kAnyTextFont = "text";

std::string fontFile(std::string_view font) {
    return "ui/sft/" + std::string(font) + ".sft";
}

// A font's glyphs a byte a pixel, for its letters to be built and made:
// each of the strip's colours given an index, its transparent one 0.
struct IndexedFont {
    std::vector<uint32_t> colours;
    std::map<uint8_t, BitmapGlyph> own;
};

Error indexFont(const Font &font, IndexedFont &out) {
    out = {};
    const Bitmap::Cel &cel = font.strip.cels.at(0);
    const size_t depth = size_t(font.strip.bitsPerPixel) / 8;
    const auto valueAt = [&cel, depth](size_t at) {
        return depth == 2 ? uint32_t(cel.pixels[at * 2] | (cel.pixels[at * 2 + 1] << 8)) : cel.pixels[at];
    };
    const uint32_t clearValue = (font.strip.flags & kBitmapTransparent) ? font.strip.transparentColor : 0;
    out.colours = {clearValue};
    std::map<uint32_t, uint8_t> indexOf{{clearValue, 0}};
    const size_t pixels = size_t(cel.w) * size_t(cel.h);
    for (size_t i = 0; i < pixels; ++i)
        if (indexOf.emplace(valueAt(i), uint8_t(out.colours.size())).second) {
            if (out.colours.size() == 256)
                return Error::fail("its glyphs have more than 256 colours");
            out.colours.push_back(valueAt(i));
        }
    for (const auto &[code, g] : font.glyphs) {
        if (code > 0xFF)
            continue;
        BitmapGlyph glyph{g.width, cel.h, {}};
        for (int y = 0; y < cel.h; ++y)
            for (int x = g.x; x < g.x + g.width; ++x)
                glyph.pixels.push_back(indexOf.at(valueAt(size_t(y) * size_t(cel.w) + size_t(x))));
        out.own.emplace(uint8_t(code), std::move(glyph));
    }
    return Error::success();
}

// The letters of an indexed font, read as `lettering` says its bytes are; `font` is kept.
std::shared_ptr<const BitmapLetters> indexedLetters(const std::shared_ptr<const IndexedFont> &font,
                                                    const FontLettering &lettering) {
    return std::make_shared<BitmapLetters>(lettering.glyphs([font](uint8_t byte) -> const BitmapGlyph * {
        auto it = font->own.find(byte);
        return it == font->own.end() ? nullptr : &it->second;
    }));
}

std::string lower(std::string_view s) {
    return fs::toLower(std::string(s));
}

// A table's entry, as the game reads its line (0x4359b0): the key between
// the line's first two quotes, a word after it, then the string between the
// next two quotes; a line without its string's quotes holds an empty one.
struct Entry {
    std::string key;
    size_t lineStart = 0;
    size_t textBegin = 0;  // just after the string's opening quote
    size_t textEnd = 0;    // its closing quote
    size_t contentEnd = 0; // where the line's CR or LF starts
    bool quoted = false;
};

std::vector<Entry> entriesOf(std::string_view data) {
    std::vector<Entry> out;
    bool started = false;
    size_t at = 0;
    while (at < data.size()) {
        size_t end = data.find('\n', at);
        const size_t next = end == std::string_view::npos ? data.size() : end + 1;
        if (end == std::string_view::npos)
            end = data.size();
        size_t contentEnd = end;
        if (contentEnd > at && data[contentEnd - 1] == '\r')
            --contentEnd;
        const std::string_view line = data.substr(at, contentEnd - at);
        const size_t first = line.find_first_not_of(" \t");
        const std::string_view rest = first == std::string_view::npos ? std::string_view() : line.substr(first);
        if (rest.empty() || rest.front() == '#') {
            at = next;
            continue;
        }
        if (!started) {
            // The count's line comes first; what's before it isn't read.
            started = rest.starts_with("MSGS");
            at = next;
            continue;
        }
        if (rest.starts_with("END"))
            break;
        const size_t q1 = line.find('"');
        const size_t q2 = q1 == std::string_view::npos ? q1 : line.find('"', q1 + 1);
        if (q2 == std::string_view::npos) {
            at = next;
            continue;
        }
        const size_t word = line.find_first_not_of(" \t", q2 + 1);
        const size_t wordEnd = word == std::string_view::npos ? word : line.find_first_of(" \t", word);
        // A line that ends at its number can't be read either.
        if (wordEnd == std::string_view::npos) {
            at = next;
            continue;
        }
        Entry e;
        e.key = std::string(line.substr(q1 + 1, q2 - q1 - 1));
        e.lineStart = at;
        e.contentEnd = contentEnd;
        const size_t q3 = line.find('"', wordEnd);
        const size_t q4 = q3 == std::string_view::npos ? q3 : line.find('"', q3 + 1);
        if (q4 != std::string_view::npos) {
            e.quoted = true;
            e.textBegin = at + q3 + 1;
            e.textEnd = at + q4;
        }
        out.push_back(std::move(e));
        at = next;
    }
    return out;
}

// A key as a pack's tables name it: a key twice in a table (Mysteries of
// the Sith's GUI_JEDIONLY_HINT) is told apart by its place, so both are
// written, whichever the game shows. Keys are the game's whole and exact,
// case and all, as it looks them up (0x437d80).
std::vector<std::string> keysOf(const std::vector<Entry> &entries) {
    std::vector<std::string> out;
    std::map<std::string, int> seen;
    for (const Entry &e : entries) {
        const int n = ++seen[e.key];
        out.push_back(n == 1 ? e.key : e.key + " #" + std::to_string(n));
    }
    return out;
}

std::string_view textOf(std::string_view data, const Entry &e) {
    return data.substr(e.textBegin, e.textEnd - e.textBegin);
}

// Mysteries of the Sith's cut scenes show a COG_ line starting with '|'
// (Huttese, translated) even without full subtitles, the '|' left out
// (0x424871): a mark, not its text, so not the pack's to write.
std::string_view markOf(std::string_view data, const Entry &e) {
    const bool cog = e.key.size() >= 4 && lower(e.key.substr(0, 4)) == "cog_";
    return cog && textOf(data, e).starts_with('|') ? "|" : "";
}

// Mysteries of the Sith's cut scenes' lines, by the key their TRES number
// names (0x4247fc): COG_7, COG_8 or COG_9 and four digits, and COG_50148
// and COG_50166.
bool isMotsCutSceneLine(std::string_view key) {
    const std::string k = lower(key);
    if (k == "cog_50148" || k == "cog_50166")
        return true;
    return k.size() == 9 && k.starts_with("cog_") && (k[4] == '7' || k[4] == '8' || k[4] == '9') &&
           std::all_of(k.begin() + 5, k.end(), [](char c) { return c >= '0' && c <= '9'; });
}

// A string's English as a pack has it: its text without its mark.
std::string_view englishOf(std::string_view data, const Entry &e) {
    return textOf(data, e).substr(markOf(data, e).size());
}

// The kinds of printf conversion in a string, in order: the game fills
// some strings in with its own (ERR_CANNOT_LOAD_FILE's %s), and one it
// hasn't got reads what isn't there. "%%" is a percent sign.
std::string conversions(std::string_view s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '%')
            continue;
        size_t j = i + 1;
        while (j < s.size() && std::string_view("-+ #0123456789.lhL*").find(s[j]) != std::string_view::npos)
            ++j;
        if (j < s.size() && s[j] == '%' && j == i + 1) {
            i = j;
            continue;
        }
        out += j < s.size() ? s[j] : '?';
        i = j;
    }
    return out;
}

// A translation as the game reads it, a byte a letter: a line end or tab
// is a space, as a line can't hold one, and a quote, which would end the
// string, an apostrophe.
std::string shown(std::string_view translation, text::CodePage codePage) {
    std::string flat(translation);
    std::replace_if(flat.begin(), flat.end(), [](char c) { return c == '\n' || c == '\r' || c == '\t'; }, ' ');
    std::replace(flat.begin(), flat.end(), '"', '\'');
    return text::toCodePage(flat, codePage);
}

// A translation written in a string's place: its mark, then the text.
std::string writtenFor(std::string_view data, const Entry &e, std::string_view translation, text::CodePage codePage) {
    const std::string_view mark = markOf(data, e);
    if (!mark.empty() && translation.starts_with(mark))
        translation.remove_prefix(mark.size());
    return std::string(mark) + shown(translation, codePage);
}

// How many bytes of a string fit in its line: the line up to its closing
// quote is all the game reads of it.
size_t room(const Entry &e) {
    const size_t before = e.textBegin - e.lineStart;
    return before + 1 >= kStringLineBytes ? 0 : kStringLineBytes - before - 1;
}

std::string fontOf(std::string_view file, std::string_view key) {
    if (file == "ui/cutstrings.uni")
        return kSubtitleFont;
    // Its key's "big" picks the large font, else the small (0x421d0e).
    if (file == "ui/credits.uni")
        return key.find("big") != std::string_view::npos ? kCreditLarge : kCreditSmall;
    return kAnyTextFont;
}

std::string episodeTable(std::string_view episode) {
    return "episode/" + std::string(episode) + "/" + kEpisodeTable;
}

// Where a file the game reads is: loose, or in an archive.
struct Source {
    stdfs::path path;
    std::shared_ptr<const GobArchive> archive; // when it's a member of one
    std::string member;
};

Error readPath(const stdfs::path &path, std::vector<uint8_t> &out) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return Error::fail("Can't read " + path.string());
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return Error::success();
}

bool isFile(const std::optional<stdfs::path> &path) {
    std::error_code ec;
    return path && stdfs::is_regular_file(*path, ec);
}

// The archives in a subfolder of each folder, the top layer's first, each
// folder's by name; one that can't be read is one the game can't find a
// name in either.
std::vector<std::pair<std::string, std::shared_ptr<const GobArchive>>>
archivesIn(const stdfs::path &install, const std::vector<ContentFolderLayer> &layers, std::string_view sub) {
    std::vector<stdfs::path> folders;
    for (auto layer = layers.rbegin(); layer != layers.rend(); ++layer)
        folders.push_back(layer->folder);
    folders.push_back(install);
    std::vector<std::pair<std::string, std::shared_ptr<const GobArchive>>> out;
    for (const stdfs::path &folder : folders) {
        const auto dir = fs::findDirectory(folder, sub);
        if (!dir)
            continue;
        std::vector<stdfs::path> found;
        std::error_code ec;
        for (auto it = stdfs::directory_iterator(*dir, ec); !ec && it != stdfs::directory_iterator();
             it.increment(ec)) {
            const std::string ext = lower(it->path().extension().string());
            if (it->is_regular_file(ec) && (ext == ".gob" || ext == ".goo"))
                found.push_back(it->path());
        }
        std::sort(found.begin(), found.end());
        for (const stdfs::path &path : found) {
            auto gob = std::make_shared<GobArchive>();
            if (!gob->open(path))
                out.emplace_back(lower(path.stem().string()), std::move(gob));
        }
    }
    return out;
}

class TextFiles : public Archive {
public:
    TextFiles(const stdfs::path &install, const std::vector<ContentFolderLayer> &layers) : _install(install) {
        const auto resources = archivesIn(install, layers, "Resource");
        const auto loose = [&](std::string_view name) -> std::optional<Source> {
            const auto path = findLayeredPath(install, layers, name);
            if (isFile(path))
                return Source{*path, nullptr, {}};
            return std::nullopt;
        };
        const auto resource = [&](std::string_view name) -> std::optional<Source> {
            for (const std::string_view at : {std::string_view(), std::string_view("resource/")})
                if (auto found = loose(std::string(at) + std::string(name)))
                    return found;
            for (const auto &[stem, gob] : resources)
                if (gob->has(name))
                    return Source{{}, gob, std::string(name)};
            return std::nullopt;
        };
        for (const char *name : kResourceTables)
            if (auto found = resource(name))
                add(name, std::move(*found));
        // A loose table at the top comes before any episode's own.
        if (auto top = loose(kEpisodeTable)) {
            add(kEpisodeTable, std::move(*top));
        } else {
            std::set<std::string> episodes;
            for (const auto &[episode, gob] : archivesIn(install, layers, "Episode")) {
                if (!episodes.insert(episode).second)
                    continue;
                const std::string name = episodeTable(episode);
                if (auto found = loose(name))
                    add(name, std::move(*found));
                else if (gob->has(kEpisodeTable))
                    add(name, Source{{}, gob, kEpisodeTable});
            }
        }
        for (const char *font : kTextFonts)
            if (auto found = resource(fontFile(font)))
                add(fontFile(font), std::move(*found));
        for (const char *font : {kCreditLarge, kCreditSmall})
            if (auto found = resource(fontFile(font)))
                add(fontFile(font), std::move(*found));
    }

    std::vector<std::string> list() const override { return _names; }
    bool has(std::string_view name) const override { return _sources.count(normalizeArchiveName(name)) != 0; }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto found = _sources.find(normalizeArchiveName(name));
        if (found == _sources.end())
            return Error::fail("No " + std::string(name) + " among the game's text");
        const Source &source = found->second;
        if (source.archive)
            return source.archive->read(source.member, out);
        return readPath(source.path, out);
    }
    std::string describe() const override { return _install.string() + " (its text)"; }

private:
    void add(const std::string &name, Source source) {
        _names.push_back(name);
        _sources.emplace(name, std::move(source));
    }

    stdfs::path _install;
    std::vector<std::string> _names;
    std::map<std::string, Source> _sources;
};

bool isTable(std::string_view name) {
    return name.ends_with(".uni");
}

class Adapter : public TranslationAdapter {
public:
    std::vector<std::string> typing() const override {
        return {"New Player's name: printable ASCII and the Latin-1 letters of the game's European releases "
                "alone, the pack's others refused (Jedi Knight's 0x405980); its folder named with their bytes",
                "chat and the console: the pack's letters, as WM_CHAR in its code page, where they read it"};
    }
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        for (const std::string &name : files.list()) {
            if (!isTable(name))
                continue;
            std::vector<uint8_t> bytes;
            if (files.read(name, bytes))
                continue;
            const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            const std::vector<Entry> entries = entriesOf(data);
            const std::vector<std::string> keys = keysOf(entries);
            for (size_t i = 0; i < entries.size(); ++i) {
                // An empty string shows nothing to translate.
                if (!entries[i].quoted || englishOf(data, entries[i]).empty())
                    continue;
                out.push_back({{name, keys[i], ""},
                               text::windows1252ToUtf8(englishOf(data, entries[i])),
                               fontOf(name, entries[i].key)});
            }
        }
        return out;
    }

    std::string table(std::string_view file) const override {
        const std::string name(file);
        if (name.starts_with("episode/")) {
            const size_t slash = name.find('/', 8);
            return "cogstrings-" + name.substr(8, slash - 8) + ".tsv";
        }
        const size_t slash = name.rfind('/');
        const std::string base = name.substr(slash == std::string::npos ? 0 : slash + 1);
        return base.substr(0, base.rfind('.')) + ".tsv";
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        const std::vector<Entry> entries = entriesOf(data);
        const std::vector<std::string> keys = keysOf(entries);
        out.clear();
        size_t at = 0;
        for (size_t i = 0; i < entries.size(); ++i) {
            const Entry &e = entries[i];
            if (!e.quoted)
                continue;
            const auto found = applied.find({std::string(file), keys[i], ""});
            if (found == applied.end())
                continue;
            const std::string_view english = textOf(data, e);
            std::string written = writtenFor(data, e, found->second, codePage());
            // Its English as it is: the line too, comment and all.
            if (written == english || conversions(written) != conversions(english))
                continue;
            written.resize(std::min(written.size(), room(e)));
            // The line's comment after the string, never shown, goes to
            // leave the string room.
            out.insert(out.end(), data.begin() + std::ptrdiff_t(at), data.begin() + std::ptrdiff_t(e.textBegin));
            out.insert(out.end(), written.begin(), written.end());
            out.push_back('"');
            at = e.contentEnd;
            if (filled)
                ++*filled;
        }
        out.insert(out.end(), data.begin() + std::ptrdiff_t(at), data.end());
        return Error::success();
    }

    std::vector<std::string> packFiles(const Archive &pack, const Archive &game) const override {
        std::vector<std::string> out;
        for (const std::string &name : game.list())
            if (name.ends_with(".sft") && pack.has(name))
                out.push_back(name);
        return out;
    }

    Error letters(const Archive &files, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        std::vector<std::function<bool(uint32_t)>> text;
        for (const std::string &name : files.list()) {
            if (!name.ends_with(".sft"))
                continue;
            std::vector<uint8_t> bytes;
            Font font;
            if (Error e = files.read(name, bytes))
                return e;
            if (Error e = parseFont(bytes, font))
                return Error::fail("The font " + name + " can't be read: " + e.message);
            auto indexed = std::make_shared<IndexedFont>();
            if (Error e = indexFont(font, *indexed))
                return Error::fail("The font " + name + " can't be read: " + e.message);
            const FontLettering lettering{codePage(), fontCodePage(name), made};
            // A space moves the text on before any glyph is looked for (0x4346fb).
            auto draws = [letters = translationFontLetters(*this, indexedLetters(indexed, lettering), made)](
                             uint32_t c) { return c == ' ' || letters(c); };
            const std::string fontName = name.substr(7, name.size() - 11);
            if (fontName != kCreditLarge && fontName != kCreditSmall)
                text.push_back(draws);
            out.emplace(fontName, std::move(draws));
        }
        if (out.empty())
            return Error::fail("The game's fonts (ui/sft) aren't found");
        if (!text.empty())
            out.emplace(kAnyTextFont, [text = std::move(text)](uint32_t c) {
                return std::all_of(text.begin(), text.end(), [c](const auto &draws) { return draws(c); });
            });
        return Error::success();
    }

    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> & /*text*/,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        Font subtitles;
        std::vector<uint8_t> fontBytes;
        const bool haveSubtitles = !files.read("ui/sft/" + std::string(kSubtitleFont) + ".sft", fontBytes) &&
                                   !parseFont(fontBytes, subtitles) && !subtitles.strip.cels.empty();
        // Mysteries of the Sith has no cutstrings.uni: its cut scenes' lines are COG_ strings.
        const bool mots = !files.has("ui/cutstrings.uni");
        for (const std::string &name : files.list()) {
            if (!isTable(name))
                continue;
            std::vector<uint8_t> bytes;
            if (files.read(name, bytes))
                continue;
            const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            const std::vector<Entry> entries = entriesOf(data);
            const std::vector<std::string> keys = keysOf(entries);
            for (size_t i = 0; i < entries.size(); ++i) {
                const TranslationKey key{name, keys[i], ""};
                const auto found = applied.find(key);
                if (found == applied.end() || !entries[i].quoted)
                    continue;
                const std::string english(textOf(data, entries[i]));
                const std::string written = writtenFor(data, entries[i], found->second, codePage());
                if (conversions(written) != conversions(english)) {
                    out.push_back({key, "its % arguments (" + conversions(found->second) + ") aren't the English's (" +
                                            conversions(english) + "): shown in English"});
                    continue;
                }
                if (found->second.find('"') != std::string::npos)
                    out.push_back({key, "a \" would end the game's string: written as '"});
                if (written.size() > room(entries[i]))
                    out.push_back({key, std::to_string(written.size() - room(entries[i])) + " bytes past the " +
                                            std::to_string(kStringLineBytes) +
                                            " of its line the game reads: cut short"});
                else if (haveSubtitles) {
                    // Jedi Knight's area is 120 high; Mysteries of the Sith's
                    // lines run from row 385 to the screen's foot, its mark
                    // not drawn.
                    int height = 0;
                    std::string drawn = written;
                    if (name == "ui/cutstrings.uni") {
                        height = 120;
                    } else if (mots && isMotsCutSceneLine(entries[i].key)) {
                        height = 480 - 385;
                        drawn.erase(0, markOf(data, entries[i]).size());
                    }
                    if (height > 0)
                        if (auto detail = pastSubtitleArea(subtitles, drawn, height))
                            out.push_back({key, std::move(*detail)});
                }
            }
        }
        return out;
    }

private:
    // A cut scene's subtitle in its area below the picture, 620 wide from x
    // 10 and `height` high, broken as the game breaks it (0x4352c0): a row
    // past the area's foot is cut there (Jedi Knight's 0x434cca; Mysteries
    // of the Sith's by the screen's foot, seen), and a word wider than the
    // area, a row of its own, runs past its sides.
    static std::optional<std::string> pastSubtitleArea(const Font &font, const std::string &written, int height) {
        constexpr int kAreaWidth = 620;
        const int pitch = font.strip.cels[0].h + font.gap;
        const int rowsRoom = pitch > 0 ? height / pitch : 0;
        const std::vector<std::string> rows = subtitleLines(font, written, kAreaWidth);
        if (rowsRoom > 0 && int(rows.size()) > rowsRoom)
            return std::to_string(rows.size()) + " rows, the cut scene's area holds " + std::to_string(rowsRoom);
        for (const std::string &row : rows)
            if (const int width = fontTextWidth(font, text::trim(row)); width > kAreaWidth)
                return "a row " + std::to_string(width) + " pixels wide, past the cut scene's " +
                       std::to_string(kAreaWidth);
        return std::nullopt;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
};

} // namespace

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    static const auto kAdapter = std::make_shared<Adapter>();
    return kAdapter;
}

namespace {

// The game's text fonts written into `folder` for a pack, as fontForText,
// where that gives them letters: those of another code page, or those
// built or made that the font lacks. Not those the pack brings in its own,
// nor for a pack that changes none of the text.
Error writeFonts(const Archive &game, const TranslationLettering &lettering, const stdfs::path &folder,
                 std::vector<std::string> *log, bool &any) {
    if (!lettering.adapter || !lettering.adapter->pack() || !any)
        return Error::success();
    std::shared_ptr<ttf::Font> made;
    if (Error e = lettersFont(*lettering.adapter, made))
        return e;
    std::vector<std::string> names(std::begin(kTextFonts), std::end(kTextFonts));
    names.insert(names.end(), {kCreditLarge, kCreditSmall});
    int written = 0;
    for (const std::string &name : names) {
        const std::string file = fontFile(name);
        std::vector<uint8_t> bytes;
        Font font;
        if (lettering.adapter->pack()->has(file) || game.read(file, bytes) || parseFont(bytes, font))
            continue;
        Font forText;
        if (Error e = fontForText(font, fontLettering(lettering, made, file), forText)) {
            if (log)
                log->push_back("The font " + file + " is kept as it is: " + e.message);
            continue;
        }
        const std::vector<uint8_t> out = writeFont(forText);
        if (out == bytes)
            continue;
        std::error_code ec;
        const stdfs::path to = folder / stdfs::path(file);
        stdfs::create_directories(to.parent_path(), ec);
        std::ofstream stream(to, std::ios::binary);
        stream.write(reinterpret_cast<const char *>(out.data()), std::streamsize(out.size()));
        if (!stream)
            return Error::fail("Can't write " + to.string());
        any = true;
        ++written;
    }
    if (log && written)
        log->push_back(std::to_string(written) + " of the game's fonts written with the pack's letters");
    return Error::success();
}

} // namespace

Error fontForText(const Font &font, const FontLettering &lettering, Font &out) {
    out = font;
    const Bitmap::Cel &cel = font.strip.cels.at(0);
    const size_t depth = size_t(font.strip.bitsPerPixel) / 8;
    auto indexed = std::make_shared<IndexedFont>();
    if (Error e = indexFont(font, *indexed))
        return e;
    const std::vector<uint32_t> &colours = indexed->colours;
    const std::map<uint8_t, BitmapGlyph> &own = indexed->own;
    const TextLetters text = lettering.textLetters(indexedLetters(indexed, lettering));

    std::vector<std::pair<uint8_t, const BitmapGlyph *>> added;
    int width = cel.w;
    // Below the space are no letters; the space's glyph, a marker, is never drawn (0x4346fb).
    for (unsigned code = '!'; code <= 0xFF; ++code) {
        const auto byte = uint8_t(code);
        const BitmapGlyph *glyph = text.glyph(byte);
        auto ownGlyph = own.find(byte);
        if (glyph && ownGlyph != own.end() && *glyph == ownGlyph->second)
            continue;
        out.glyphs.erase(uint16_t(code));
        if (!glyph)
            continue;
        out.glyphs[uint16_t(code)] = {width, glyph->width};
        width += glyph->width;
        added.emplace_back(byte, glyph);
    }
    if (added.empty())
        return Error::success();
    Bitmap::Cel strip{width, cel.h, {}};
    strip.pixels.reserve(size_t(width) * size_t(cel.h) * depth);
    const auto put = [&strip, depth](uint32_t value) {
        strip.pixels.push_back(uint8_t(value));
        if (depth == 2)
            strip.pixels.push_back(uint8_t(value >> 8));
    };
    for (int y = 0; y < cel.h; ++y) {
        const auto row = cel.pixels.begin() + std::ptrdiff_t(size_t(y) * size_t(cel.w) * depth);
        strip.pixels.insert(strip.pixels.end(), row, row + std::ptrdiff_t(size_t(cel.w) * depth));
        for (const auto &[byte, glyph] : added)
            for (int x = 0; x < glyph->width; ++x)
                put(colours.at(glyph->pixels[size_t(y) * size_t(glyph->width) + size_t(x)]));
    }
    out.strip.cels.at(0) = std::move(strip);
    return Error::success();
}

std::unique_ptr<Archive> textFiles(const stdfs::path &install, const std::vector<ContentFolderLayer> &layers) {
    return std::make_unique<TextFiles>(install, layers);
}

Error translateFiles(const stdfs::path &install, const ContentSession *session, const stdfs::path &packFolder,
                     const stdfs::path &folder, std::vector<ContentFolderLayer> &layers, std::vector<std::string> *log,
                     std::optional<text::CodePage> *typed) {
    std::unique_ptr<Archive> translated = textFiles(install, layers);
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
    if (typed && lettering.adapter)
        *typed = lettering.codePage();
    // A profile with no translation: its files as they are.
    if (translated.get() == untranslated)
        return Error::success();
    std::error_code ec;
    stdfs::remove_all(folder, ec);
    stdfs::create_directories(folder, ec);
    if (ec)
        return Error::fail("Can't make " + folder.string() + ": " + ec.message());
    const std::unique_ptr<Archive> game = textFiles(install, layers);
    bool any = false;
    for (const std::string &name : game->list()) {
        std::vector<uint8_t> bytes;
        std::vector<uint8_t> original;
        if (translated->read(name, bytes))
            continue;
        if (!game->read(name, original) && original == bytes)
            continue;
        // At drive C's top, where the game looks first; an episode's in its
        // own folder, as one at the top would be every episode's.
        const stdfs::path to = folder / stdfs::path(name);
        stdfs::create_directories(to.parent_path(), ec);
        std::ofstream file(to, std::ios::binary);
        file.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        if (!file)
            return Error::fail("Can't write " + to.string());
        any = true;
    }
    if (Error e = writeFonts(*game, lettering, folder, log, any))
        return e;
    if (any)
        layers.push_back({folder, {}});
    return Error::success();
}

} // namespace reluva::sith
