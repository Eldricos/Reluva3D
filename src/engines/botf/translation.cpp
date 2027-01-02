// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/translation.h"

#include "common/fs.h"
#include "common/text.h"
#include "common/zip.h"
#include "engines/botf/formats/font.h"
#include "engines/botf/formats/lexicon.h"
#include "engines/botf/formats/window_layout.h"
#include "engines/botf/game_files.h"
#include "engines/botf/ui/load_save_screen.h"
#include "graphics/text_letters.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <fstream>
#include <set>
#include <system_error>

namespace reluva::botf {

namespace stdfs = std::filesystem;

namespace {

constexpr const char *kLexiconFile = "lexicon.dic";
constexpr const char *kLexiconTable = "lexicon.tsv";
// The layouts of the screens Reluva plays (src/engines/botf/ui), and the
// main menu's version line's font.
constexpr std::array kScreenLayouts = {"opening.wdf",  "emppick.wdf",  "fame.wdf",    "fameitem.wdf",
                                       "gmesetup.wdf", "loadsave.wdf", "mpsetup.wdf", "mpcmod.wdf",
                                       "mpcnet.wdf",   "mpconn.wdf",   "mpcser.wdf",  "options.wdf"};
constexpr const char *kVersionFont = "human15.fnt";
// Options' title, the one line drawn in it, is its only use; its small
// letters' cells are blank.
constexpr const char *kTitleFont = "human28.fnt";
// The first slot's description field on loadsave.wdf (LoadSaveScreen's).
constexpr int32_t kSaveDescriptionBox = 9530;
constexpr size_t kSaveDescriptionLetters = LoadSaveScreen::kMaxDescription;

// Where the screens Reluva plays draw a lexicon entry (src/engines/botf/ui),
// in the text box of a layout's widget, in its first font. A level is
// drawn after its number ("1 BEGINNING"); setup's timers' None in capitals.
struct TextPlace {
    const char *layout;
    int32_t box;
    std::vector<int> entries;
    std::string before; // drawn ahead of the entry
    bool capitals = false;
    int lineGap = -1; // wrapped, with this gap between lines; else one line
};

TextPlace at(const char *layout, int32_t box, std::vector<int> entries, std::string before = {}, bool capitals = false,
             int lineGap = -1) {
    return {layout, box, std::move(entries), std::move(before), capitals, lineGap};
}

const std::vector<TextPlace> &textPlaces() {
    static const std::vector<TextPlace> kPlaces = [] {
        const std::vector<int> levels = {lex::kBeginning, lex::kEarly, lex::kDeveloped, lex::kExpanded, lex::kAdvanced};
        const std::vector<int> yesNo = {lex::kYes, lex::kNo};
        const std::vector<int> combat = {lex::kManual, lex::kAutomatic};
        std::vector<TextPlace> out = {
            // options_screen.cpp
            at("options.wdf", 8122, {lex::kVolumeControl}),
            at("options.wdf", 8123, {lex::kVoice}),
            at("options.wdf", 8124, {lex::kVideo}),
            at("options.wdf", 8125, {lex::kMusic}),
            at("options.wdf", 8126, {lex::kSoundEffects}),
            at("options.wdf", 8116, {lex::kStrategicTimer}),
            at("options.wdf", 8120, {lex::kTacticalTimer}),
            at("options.wdf", 8160, yesNo),
            at("options.wdf", 8162, yesNo),
            at("options.wdf", 8163, yesNo),
            at("options.wdf", 8161, combat),
            at("options.wdf", 8117, {lex::kNone}),
            at("options.wdf", 8121, {lex::kNone}),
            // setup_screen.cpp
            at("gmesetup.wdf", 9208, {lex::kNone, lex::kFew, lex::kSome, lex::kMany}),
            at("gmesetup.wdf", 9210, {lex::kSimple, lex::kEasy, lex::kNormal, lex::kHard, lex::kImpossible}),
            at("gmesetup.wdf", 9218, {lex::kOn, lex::kOff}),
            at("gmesetup.wdf", 9220, combat),
            at("gmesetup.wdf", 9222, {lex::kDomination, lex::kVendetta}),
            at("gmesetup.wdf", 9206, {lex::kIrregular, lex::kElliptical, lex::kRing, lex::kSpiral}),
            at("gmesetup.wdf", 9205, {lex::kSmall, lex::kMedium, lex::kLarge}),
            at("gmesetup.wdf", 9213, {lex::kNone}, "", true),
            at("gmesetup.wdf", 9216, {lex::kNone}, "", true),
            // empire_screen.cpp: the description wraps, 2 pixels between lines.
            at("emppick.wdf", 9112, {270, 271, 272, 273, 274}, "", false, 2),
        };
        // Each level's box shows any level, after its number.
        for (size_t level = 0; level < levels.size(); ++level) {
            const std::string number = std::to_string(level + 1) + " ";
            for (const int32_t box : {9224, 9226, 9228, 9230, 9232})
                out.push_back(at("gmesetup.wdf", box, {levels[level]}, number));
            for (const int32_t box : {9114, 9115, 9116, 9117, 9118})
                out.push_back(at("emppick.wdf", box, {levels[level]}, number));
        }
        return out;
    }();
    return kPlaces;
}

uint32_t u32(const uint8_t *p) {
    return uint32_t(p[0] | p[1] << 8 | p[2] << 16) | uint32_t(p[3]) << 24;
}

void putU32(std::vector<uint8_t> &out, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(uint8_t(v >> (8 * i)));
}

// lexicon.dic's entries' bytes, to their zero (docs/engines/botf/formats/lexicon.md),
// and the u32 before the count, which isn't known and is kept.
struct RawLexicon {
    uint32_t unknown = 0;
    std::vector<std::string> entries;
};

Error readLexicon(const std::vector<uint8_t> &data, RawLexicon &out) {
    out = {};
    if (data.size() < 4)
        return Error::fail("lexicon.dic is too small");
    const size_t table = u32(data.data());
    if (table + 6 > data.size())
        return Error::fail("lexicon.dic's table is past its end");
    out.unknown = u32(data.data() + table);
    const size_t count = size_t(data[table + 4] | data[table + 5] << 8);
    if (table + 6 + count * 8 > data.size())
        return Error::fail("lexicon.dic's entries don't fit");
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *e = data.data() + table + 6 + i * 8;
        const size_t off = u32(e);
        const size_t len = u32(e + 4);
        if (off > data.size() || len > data.size() - off)
            return Error::fail("lexicon.dic's entry " + std::to_string(i) + " is past its end");
        const char *s = reinterpret_cast<const char *>(data.data() + off);
        out.entries.emplace_back(s, strnlen(s, len));
    }
    return Error::success();
}

// The strings in the entries' order, then the table, as the release lays
// them out; each entry's length counts its zero.
std::vector<uint8_t> writeLexicon(const RawLexicon &lexicon) {
    std::vector<uint8_t> out(4);
    std::vector<std::pair<uint32_t, uint32_t>> places;
    for (const std::string &entry : lexicon.entries) {
        places.emplace_back(uint32_t(out.size()), uint32_t(entry.size() + 1));
        out.insert(out.end(), entry.begin(), entry.end());
        out.push_back(0);
    }
    const uint32_t table = uint32_t(out.size());
    for (int i = 0; i < 4; ++i)
        out[size_t(i)] = uint8_t(table >> (8 * i));
    putU32(out, lexicon.unknown);
    out.push_back(uint8_t(lexicon.entries.size()));
    out.push_back(uint8_t(lexicon.entries.size() >> 8));
    for (const auto &[offset, length] : places) {
        putU32(out, offset);
        putU32(out, length);
    }
    return out;
}

// lexicon.dic, the fonts and the layouts that name them, as the engine
// reads them from stbof.res.
class TextView : public Archive {
public:
    TextView(const stdfs::path &release, std::vector<ContentFolderLayer> layers)
        : _files(std::make_unique<GameFiles>(release, std::move(layers))) {}

    Error open() {
        const auto stbof = _files->find("stbof.res");
        if (!stbof)
            return Error::fail("No stbof.res in " + _files->gameDir().string());
        if (Error e = _zip.open(*stbof))
            return e;
        _archive = std::make_unique<StbofArchive>(_zip, *_files);
        for (const std::string &name : _archive->list()) {
            const std::string n = normalizeArchiveName(name);
            if (n == kLexiconFile || n.ends_with(".fnt") || n.ends_with(".wdf"))
                _names.push_back(n);
        }
        // By name, the same whatever order the layers list theirs in.
        std::stable_sort(_names.begin(), _names.end());
        return Error::success();
    }

    std::vector<std::string> list() const override { return _names; }
    bool has(std::string_view name) const override {
        return std::find(_names.begin(), _names.end(), normalizeArchiveName(name)) != _names.end();
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        if (!has(name))
            return Error::fail("No " + std::string(name) + " in the game's text");
        return _archive->read(normalizeArchiveName(name), out);
    }
    std::string describe() const override { return "the game's text"; }

private:
    std::unique_ptr<GameFiles> _files;
    ZipArchive _zip;
    std::unique_ptr<StbofArchive> _archive;
    std::vector<std::string> _names; // normalized
};

class Adapter : public TranslationAdapter {
    Error fontLetters(const Archive &files, const std::string &name, const std::shared_ptr<ttf::Font> &made,
                      std::function<bool(uint32_t)> &out) const {
        std::vector<uint8_t> bytes;
        Font font;
        if (Error e = files.read(name, bytes))
            return e;
        if (Error e = font.load(bytes))
            return Error::fail(name + ": " + e.message);
        out = translationFontLetters(*this, font.letters(), made);
        return Error::success();
    }

    // The fonts the screens Reluva plays draw with: their layouts' widgets'
    // and the version line's.
    static Error fontNames(const Archive &files, std::set<std::string> &out) {
        out = {kVersionFont};
        for (const char *layout : kScreenLayouts) {
            std::vector<uint8_t> bytes;
            WindowLayout tree;
            if (Error e = files.read(layout, bytes))
                return e;
            if (Error e = tree.load(bytes))
                return Error::fail(std::string(layout) + ": " + e.message);
            for (const WindowLayout::Placed &placed : tree.placed())
                for (const WidgetFont &font : placed.widget->fonts)
                    if (!font.file.empty())
                        out.insert(normalizeArchiveName(font.file));
        }
        return Error::success();
    }

public:
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        std::vector<uint8_t> bytes;
        RawLexicon lexicon;
        if (files.read(kLexiconFile, bytes) || readLexicon(bytes, lexicon))
            return out;
        for (size_t i = 0; i < lexicon.entries.size(); ++i)
            if (!lexicon.entries[i].empty())
                out.push_back({{kLexiconFile, std::to_string(i), ""},
                               text::windows1252ToUtf8(lexicon.entries[i]),
                               i == size_t(lex::kVolumeControl) ? kOptionsTitleFont : kScreensFont});
        return out;
    }

    std::string table(std::string_view file) const override {
        return file == kLexiconFile ? kLexiconTable : "other.tsv";
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        size_t count = 0;
        if (file != kLexiconFile) {
            out = bytes;
        } else {
            RawLexicon lexicon;
            if (Error e = readLexicon(bytes, lexicon))
                return e;
            for (size_t i = 0; i < lexicon.entries.size(); ++i)
                if (const auto found = applied.find({kLexiconFile, std::to_string(i), ""}); found != applied.end()) {
                    lexicon.entries[i] = text::toCodePage(found->second, codePage());
                    ++count;
                }
            out = writeLexicon(lexicon);
        }
        if (filled)
            *filled = count;
        return Error::success();
    }

    // Every font but the title's must draw a letter, as an entry may be
    // shown in any of them.
    Error letters(const Archive &files, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        std::set<std::string> names;
        if (Error e = fontNames(files, names))
            return e;
        std::vector<std::function<bool(uint32_t)>> fonts;
        for (const std::string &name : names) {
            std::function<bool(uint32_t)> has;
            if (Error e = fontLetters(files, name, made, has))
                return e;
            if (name == kTitleFont)
                out.emplace(kOptionsTitleFont, has);
            else
                fonts.push_back(has);
        }
        out.emplace(kScreensFont, [fonts](uint32_t letter) {
            return std::all_of(fonts.begin(), fonts.end(), [&](const auto &has) { return has(letter); });
        });
        return Error::success();
    }

    Error bitmapFonts(const Archive &files, TranslationBitmapFonts &out) const override {
        out.clear();
        std::set<std::string> names;
        if (Error e = fontNames(files, names))
            return e;
        for (const std::string &name : names) {
            std::vector<uint8_t> bytes;
            Font font;
            if (Error e = files.read(name, bytes))
                return e;
            if (Error e = font.load(bytes))
                return Error::fail(name + ": " + e.message);
            out.emplace(name, TranslationBitmapFont{font.letters(), {}});
        }
        return Error::success();
    }

    // Each entry against the box each screen draws it in, in the box's font,
    // as LayoutScreen::drawTextAt draws it: one line, or wrapped to the box's
    // width and cut at its height.
    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> &text,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        std::map<std::string, WindowLayout> layouts;
        std::map<std::string, Font> fonts;
        std::set<TranslationKey> told;
        // Measured with the letters the game will be given, as played.
        TranslatedLetters letters{codePage(), true, nullptr};
        (void)lettersFont(*this, letters.made); // unreadable: measured without its letters
        // As fill gives it to the game: a letter its code page hasn't got is a '?'.
        auto given = [this](const std::string &utf8) {
            return text::codePageToUtf8(text::toCodePage(utf8, codePage()), codePage());
        };

        // A layout's box and its first font, with the pack's letters; none
        // where the game's files lack either.
        auto boxIn = [&](const char *name, int32_t id) -> std::pair<const Widget *, const Font *> {
            auto [layout, added] = layouts.try_emplace(name);
            std::vector<uint8_t> bytes;
            if (added && (files.read(name, bytes) || layout->second.load(bytes)))
                return {};
            const Widget *box = nullptr;
            for (const WindowLayout::Placed &p : layout->second.placed())
                if (p.widget->id == id)
                    box = p.widget;
            if (!box || box->fonts.empty())
                return {};
            const std::string fontName = normalizeArchiveName(box->fonts[0].file);
            auto [font, newFont] = fonts.try_emplace(fontName);
            if (newFont && (files.read(fontName, bytes) || font->second.load(bytes))) {
                fonts.erase(font);
                return {};
            }
            if (newFont)
                addPackLetters(font->second, letters);
            return {box, &font->second};
        };

        for (const TextPlace &place : textPlaces()) {
            const auto [box, boxFont] = boxIn(place.layout, place.box);
            if (!box)
                continue;
            const Widget &w = *box;
            for (const int entry : place.entries) {
                const TranslationKey key{kLexiconFile, std::to_string(entry), ""};
                const auto found = applied.find(key);
                if (found == applied.end() || told.contains(key))
                    continue;
                std::string shown = place.before + given(found->second);
                if (place.capitals)
                    for (char &c : shown)
                        if (c >= 'a' && c <= 'z')
                            c = char(c - 'a' + 'A');
                const Font &f = *boxFont;
                const std::string where = std::string(place.layout) + "'s box " + std::to_string(place.box);
                if (place.lineGap < 0) {
                    if (const int width = f.measure(shown); width > w.textW) {
                        out.push_back({key, std::to_string(width) + " pixels wide in " + where + ", which has " +
                                                std::to_string(w.textW)});
                        told.insert(key);
                    }
                    continue;
                }
                const std::vector<std::string> lines = f.wrap(shown, w.textW);
                // Rows start a pixel down, each a glyph's height and then the gap.
                const int below = w.textH - 1 - f.glyphHeight();
                const int rows = below < 0 ? 0 : below / (f.lineHeight() + place.lineGap) + 1;
                const bool wide = std::any_of(lines.begin(), lines.end(),
                                              [&](const std::string &l) { return f.measure(l) > w.textW; });
                if (int(lines.size()) > rows || wide) {
                    out.push_back({key, std::to_string(lines.size()) + " lines in " + where + ", which holds " +
                                            std::to_string(rows) + (wide ? ", a word wider than it" : "")});
                    told.insert(key);
                }
            }
        }

        // Save Game's description of a game, as saveDescription puts it
        // together at the first turn, in a slot's description field: one
        // line, and the save's 50 letters. At its widest, each entry of it
        // the pack changes told. (Save Game is dimmed until a game can be
        // played, so no step shows it yet.)
        const auto [field, fieldFont] = boxIn("loadsave.wdf", kSaveDescriptionBox);
        std::map<int, std::string> english;
        for (const TranslatableText &t : text)
            if (t.key.file == kLexiconFile)
                if (int entry = 0;
                    std::from_chars(t.key.key.data(), t.key.key.data() + t.key.key.size(), entry).ec == std::errc())
                    english[entry] = t.english;
        auto word = [&](int entry) -> std::pair<std::string, bool> {
            const auto found = applied.find({kLexiconFile, std::to_string(entry), ""});
            if (found != applied.end())
                return {given(found->second), true};
            return {english[entry], false};
        };
        static constexpr std::array kEmpires = {lex::kCardassians, lex::kFederation, lex::kFerengi, lex::kKlingons,
                                                lex::kRomulans};
        static constexpr std::array kSizes = {lex::kSmall, lex::kMedium, lex::kLarge};
        static constexpr std::array kShapes = {lex::kIrregular, lex::kElliptical, lex::kRing, lex::kSpiral};
        auto letterCount = [](std::string_view shown) {
            size_t n = 0;
            for (size_t i = 0; i < shown.size(); ++n)
                text::nextUtf8(shown, i);
            return n;
        };
        struct Widest {
            int size = -1;
            std::string shown;
            std::array<int, 4> entries{};
        };
        Widest pixels;
        Widest count;
        for (const int e : kEmpires)
            for (const int s : kSizes)
                for (const int sh : kShapes) {
                    const std::string shown =
                        word(e).first + " 0 " + word(s).first + " " + word(sh).first + " " + word(lex::kGalaxy).first;
                    const std::array<int, 4> entries = {e, s, sh, lex::kGalaxy};
                    if (const int w = fieldFont ? fieldFont->measure(shown) : 0; w > pixels.size)
                        pixels = {w, shown, entries};
                    if (const int n = int(letterCount(shown)); n > count.size)
                        count = {n, shown, entries};
                }
        auto tellEach = [&](const Widest &at, const std::string &detail) {
            for (const int entry : at.entries) {
                const TranslationKey key{kLexiconFile, std::to_string(entry), ""};
                if (!word(entry).second || told.contains(key))
                    continue;
                out.push_back({key, detail + ", as \"" + at.shown + "\""});
                told.insert(key);
            }
        };
        if (field && pixels.size > field->textW)
            tellEach(pixels, std::to_string(pixels.size) + " pixels wide in a saved game's description, which has " +
                                 std::to_string(field->textW));
        if (count.size > int(kSaveDescriptionLetters))
            tellEach(count, std::to_string(count.size) + " letters in a saved game's description, which keeps " +
                                std::to_string(kSaveDescriptionLetters));
        return out;
    }

    std::vector<std::string> typing() const override {
        return {"Multiplayer Setup's names and password, and Save Game's description: a typed letter is kept where "
                "the field's font draws it, the pack's letters among them; no game is saved yet, so none is "
                "written"};
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
};

Error writeFile(const stdfs::path &to, const std::vector<uint8_t> &bytes) {
    std::error_code ec;
    stdfs::create_directories(to.parent_path(), ec);
    std::ofstream file(to, std::ios::binary);
    file.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    if (!file)
        return Error::fail("Can't write " + to.string());
    return Error::success();
}

} // namespace

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    static const auto kAdapter = std::make_shared<Adapter>();
    return kAdapter;
}

Error textFiles(const stdfs::path &release, const std::vector<ContentFolderLayer> &layers,
                std::unique_ptr<Archive> &out) {
    auto view = std::make_unique<TextView>(release, layers);
    if (Error e = view->open())
        return e;
    out = std::move(view);
    return Error::success();
}

Error releaseFiles(const stdfs::path &release, const std::vector<stdfs::path> &over, std::unique_ptr<Archive> &out) {
    std::vector<ContentFolderLayer> layers;
    for (const stdfs::path &folder : over) {
        std::error_code ec;
        if (!stdfs::is_directory(folder, ec))
            return Error::fail("No folder " + folder.string());
        layers.push_back({folder, {}});
    }
    return textFiles(release, layers, out);
}

Error translateFiles(const stdfs::path &release, std::vector<ContentFolderLayer> &layers, const ContentSession *session,
                     const stdfs::path &packFolder, const stdfs::path &folder, TranslatedLetters &letters,
                     std::vector<std::string> *log) {
    letters = {};
    std::unique_ptr<Archive> translated;
    if (Error e = textFiles(release, layers, translated))
        return e;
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
    // A profile with no translation: the files as they are.
    if (translated.get() == untranslated)
        return Error::success();
    letters.translated = true;
    letters.codePage = lettering.codePage();
    if (lettering.adapter)
        if (Error e = lettersFont(*lettering.adapter, letters.made))
            return e;
    std::error_code ec;
    stdfs::remove_all(folder, ec);
    stdfs::create_directories(folder, ec);
    if (ec)
        return Error::fail("Can't make " + folder.string() + ": " + ec.message());
    std::unique_ptr<Archive> game;
    if (Error e = textFiles(release, layers, game))
        return e;
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> original;
    if (translated->read(kLexiconFile, bytes) || (!game->read(kLexiconFile, original) && original == bytes))
        return Error::success();
    if (Error e = writeFile(folder / kLexiconFile, bytes))
        return e;
    layers.push_back({folder, {}});
    return Error::success();
}

void addPackLetters(Font &font, const TranslatedLetters &letters) {
    if (!letters.translated)
        return;
    const std::shared_ptr<const BitmapLetters> own = font.letters();
    const TextLetters text(own, letters.codePage, madeLettersFor(letters.made, *own));
    std::map<char32_t, BitmapGlyph> added;
    for (int byte = 0x80; byte <= 0xff; ++byte) {
        const uint32_t letter = text.letter(uint8_t(byte));
        if (letter && !font.glyph(char32_t(letter)))
            if (const BitmapGlyph *glyph = text.glyph(uint8_t(byte)))
                added.emplace(char32_t(letter), *glyph);
    }
    font.addLetters(added);
}

} // namespace reluva::botf
