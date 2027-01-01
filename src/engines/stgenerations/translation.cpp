// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stgenerations/translation.h"

#include <algorithm>
#include <cctype>
#include <set>

#include "common/archive.h"
#include "common/mod_directory_archive.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/stgenerations/formats/combatdata.h"
#include "engines/stgenerations/formats/credits.h"
#include "engines/stgenerations/formats/font.h"
#include "engines/stgenerations/formats/resources.h"
#include "engines/stgenerations/game/bridge.h"
#include "engines/stgenerations/game/combat.h"
#include "engines/stgenerations/game/hudscreen.h"

namespace reluva::stgenerations {

namespace {

constexpr std::string_view kUniverse = "stellar.dat/design/universe.ini";
constexpr std::string_view kStates = "stellar.dat/design/states.ini";
constexpr std::string_view kCredits = "sgens.exe";
constexpr std::string_view kSubtitleKey = "subtitle";
// The scans' keys (Bridge's scan text), as written in the pack.
constexpr const char *kScanKeys[] = {"ShortScan", "LongScan", "SoranScan", "DeadScanText"};

// The fonts each text is drawn in, by the name the check gives them.
constexpr const char *kActionFont = "ACTION.FNT";
constexpr const char *kStellarFont = "STELLAR.FNT";
// The scanner's text is STELLAR.FNT's, `~` its paragraph break, never drawn
// (Bridge::scan's text::split).
constexpr const char *kScanFont = "STELLAR.FNT, scans";
constexpr const char *kCreditsFont = "CREDITS.FNT";
constexpr const char *kCombatFont = "FONTSCAN.MET";
constexpr std::string_view kCombatStrip = "combat.dat/scanner.ras";
// The ending texts and the credits roll a centred line across the screen.
constexpr int kScreenWidth = 640;

std::string fontFile(std::string_view font) {
    const std::string name = normalizeArchiveName(font);
    if (name == "action.fnt")
        return "common.dat/fonts/action.fnt";
    if (name == "stellar.fnt" || font == kScanFont)
        return "stellar.dat/fonts/stellar.fnt";
    if (name == "fontscan.met")
        return "combat.dat/fontscan.met";
    // The ending texts name theirs, in OPTIONS.DAT.
    return "options.dat/" + name;
}

std::string lower(std::string_view s) {
    std::string out(s);
    for (char &c : out)
        c = (char)std::tolower((unsigned char)c);
    return out;
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r'))
        s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
        s.remove_suffix(1);
    return s;
}

// An ending text: OPTIONS.DAT's TEXTn.TXT.
bool isScreen(std::string_view file) {
    if (!file.starts_with("options.dat/text") || !file.ends_with(".txt"))
        return false;
    const std::string_view number = file.substr(16, file.size() - 20);
    return !number.empty() &&
           std::all_of(number.begin(), number.end(), [](char c) { return std::isdigit((unsigned char)c); });
}

// A subtitle is drawn where its sound is played: the bridge's speech in
// STELLAR.DAT, a space combat's in COMBAT.DAT, the rest an away mission's.
std::string subtitleFont(std::string_view file) {
    if (file.starts_with("stellar.dat/"))
        return kStellarFont;
    if (file.starts_with("combat.dat/"))
        return kCombatFont;
    return kActionFont;
}

// "Key", or "Key #n" for its nth time.
std::string numbered(std::map<std::string, int> &seen, const std::string &key) {
    const int n = ++seen[key];
    return n == 1 ? key : key + " #" + std::to_string(n);
}

// A line of text a pack replaces, where it is in its file.
struct Place {
    TranslatableText text;
    size_t start = 0; // the English's bytes in the file
    size_t end = 0;
    size_t lead = 0; // an ending text's line: the spaces it's centred by
};

// Each line of `data` without its ending: [start, end).
std::vector<std::pair<size_t, size_t>> linesOf(std::string_view data) {
    std::vector<std::pair<size_t, size_t>> lines;
    size_t start = 0;
    while (start < data.size()) {
        size_t nl = data.find('\n', start);
        size_t end = nl == std::string_view::npos ? data.size() : nl;
        size_t content = end;
        if (content > start && data[content - 1] == '\r')
            content--;
        lines.emplace_back(start, content);
        start = nl == std::string_view::npos ? data.size() : nl + 1;
    }
    return lines;
}

// Where `part`, a piece of `data`, starts in it.
size_t at(std::string_view data, std::string_view part) {
    return (size_t)(part.data() - data.data());
}

std::string utf8(std::string_view cp1252) {
    return text::windows1252ToUtf8(cp1252);
}

// The scans of UNIVERSE.INI, by section and key: the first of a key in a
// section, as the bridge reads them (IniFile).
std::vector<Place> universePlaces(const std::string &file, std::string_view data) {
    std::vector<Place> out;
    std::set<std::pair<std::string, std::string>> seen;
    std::string section;
    for (const auto &[start, end] : linesOf(data)) {
        const std::string_view line = trim(data.substr(start, end - start));
        if (line.starts_with('[')) {
            const size_t close = line.find(']');
            section = std::string(trim(line.substr(1, close == std::string_view::npos ? close : close - 1)));
            continue;
        }
        const size_t eq = line.find('=');
        if (section.empty() || eq == std::string_view::npos)
            continue;
        const std::string key = lower(trim(line.substr(0, eq)));
        const auto scan =
            std::find_if(std::begin(kScanKeys), std::end(kScanKeys), [&](const char *k) { return lower(k) == key; });
        if (scan == std::end(kScanKeys) || !seen.emplace(lower(section), key).second)
            continue;
        const std::string_view value = trim(line.substr(eq + 1));
        const size_t valueAt = at(data, value);
        out.push_back({{{file, section, *scan}, utf8(value), kScanFont}, valueAt, valueAt + value.size(), 0});
    }
    return out;
}

// The story's SetText commands (STATES.INI): their text, after the scan's
// kind and object, which with the command stay as they are.
std::vector<Place> statesPlaces(const std::string &file, std::string_view data) {
    std::vector<Place> out;
    std::map<std::string, int> seen;
    for (const auto &[start, end] : linesOf(data)) {
        std::string_view rest = trim(data.substr(start, end - start));
        std::string_view words[3];
        for (std::string_view &word : words) {
            const size_t space = rest.find_first_of(" \t");
            word = rest.substr(0, space);
            rest = space == std::string_view::npos ? std::string_view() : trim(rest.substr(space));
        }
        if (lower(words[0]) != "settext" || words[2].empty() || rest.empty())
            continue;
        const std::string key = numbered(seen, "SetText " + std::string(words[1]) + " " + std::string(words[2]));
        const size_t textAt = at(data, rest);
        out.push_back({{{file, key, ""}, utf8(rest), kScanFont}, textAt, textAt + rest.size(), 0});
    }
    return out;
}

// An ending text's lines but its first three (its picture, music and
// font), each by its line: their spaces centre them.
std::vector<Place> screenPlaces(const std::string &file, std::string_view data) {
    std::vector<Place> out;
    const auto lines = linesOf(data);
    if (lines.size() < 3)
        return out;
    const std::string font =
        text::toUpper(std::string(trim(data.substr(lines[2].first, lines[2].second - lines[2].first))));
    for (size_t i = 3; i < lines.size(); i++) {
        const std::string_view line = data.substr(lines[i].first, lines[i].second - lines[i].first);
        const std::string_view words = trim(line);
        if (words.empty())
            continue;
        const size_t wordsAt = at(data, words);
        out.push_back({{{file, "line " + std::to_string(i + 1), ""}, utf8(words), font},
                       lines[i].first,
                       lines[i].second,
                       wordsAt - lines[i].first});
    }
    return out;
}

// A subtitle: its lines, joined as the game shows them
// (ResourceManager::loadSubtitle).
Place subtitlePlace(const std::string &file, std::string_view data) {
    std::string joined;
    for (const auto &[start, end] : linesOf(data)) {
        const std::string_view line = trim(data.substr(start, end - start));
        if (!line.empty())
            joined += (joined.empty() ? "" : " ") + std::string(line);
    }
    return {{{file, std::string(kSubtitleKey), ""}, utf8(joined), subtitleFont(file)}, 0, data.size(), 0};
}

std::vector<Place> placesIn(const std::string &file, std::string_view data) {
    if (file == kUniverse)
        return universePlaces(file, data);
    if (file == kStates)
        return statesPlaces(file, data);
    if (isScreen(file))
        return screenPlaces(file, data);
    return {subtitlePlace(file, data)};
}

std::string creditKey(size_t record) {
    return "record " + std::to_string(record + 1);
}

const char *creditColumn(CreditField field) {
    return field == CreditField::kHeading ? "heading" : "name";
}

std::vector<TranslatableText> creditsText(const std::string &file, const std::vector<uint8_t> &exe) {
    std::vector<TranslatableText> out;
    std::vector<CreditRecord> records;
    if (!readCredits(exe, records))
        return out;
    for (size_t i = 0; i < records.size(); i++) {
        if (records[i].style == 0)
            continue;
        if (!records[i].heading.empty())
            out.push_back(
                {{file, creditKey(i), creditColumn(CreditField::kHeading)}, utf8(records[i].heading), kCreditsFont});
        if (!records[i].name.empty())
            out.push_back(
                {{file, creditKey(i), creditColumn(CreditField::kName)}, utf8(records[i].name), kCreditsFont});
    }
    return out;
}

// A translation as the game draws it: a line, a byte a letter.
std::string shown(std::string_view translation, text::CodePage codePage) {
    std::string flat(translation);
    std::replace_if(flat.begin(), flat.end(), [](char c) { return c == '\n' || c == '\r' || c == '\t'; }, ' ');
    return text::toCodePage(flat, codePage);
}

// An ending text's line as written: centred by its letters, as the
// English was by its spaces.
std::string centred(const Place &place, const std::string &written) {
    const std::string english = text::toCodePage(place.text.english, text::CodePage::kWindows1252);
    const long lead = (long)place.lead + ((long)english.size() - (long)written.size()) / 2;
    return std::string((size_t)std::max(0L, lead), ' ') + written;
}

bool isSubtitle(const Archive &files, const std::string &file) {
    return file.ends_with(".txt") && files.has(file.substr(0, file.size() - 4) + ".wav");
}

Error readFile(const Archive &files, std::string_view name, std::vector<uint8_t> &out) {
    if (Error e = files.read(name, out))
        return Error::fail(std::string(name) + " can't be read: " + e.message);
    return Error::success();
}

// `made` the pack's font.ttf, for letters made of it; null for the font's own.
Error loadFont(const TranslationAdapter &adapter, const Archive &files, const std::string &name, Font &out,
               std::shared_ptr<ttf::Font> made = nullptr) {
    std::vector<uint8_t> bytes;
    if (Error e = readFile(files, fontFile(name), bytes))
        return e;
    MemoryReadStream stream(std::move(bytes));
    if (!out.load(stream, {adapter.codePage(), adapter.fontCodePage(fontFile(name)), std::move(made)}))
        return Error::fail(name + " isn't a font the game reads");
    return Error::success();
}

Error loadCombatLetters(const Archive &files, MetLetters &out) {
    std::vector<uint8_t> font;
    std::vector<uint8_t> strip;
    if (Error e = readFile(files, fontFile(kCombatFont), font))
        return e;
    if (Error e = readFile(files, kCombatStrip, strip))
        return e;
    MetFont met;
    MemoryReadStream fontStream(std::move(font));
    CombatImage image;
    MemoryReadStream stripStream(std::move(strip));
    if (!met.load(fontStream) || !image.loadRas(stripStream))
        return Error::fail(std::string(kCombatFont) + " or its strip isn't one the game reads");
    out = metLetters(met, image);
    return Error::success();
}

// The fonts `text` is drawn in.
std::set<std::string> fontsOf(const std::vector<TranslatableText> &text) {
    std::set<std::string> fonts;
    for (const TranslatableText &line : text)
        if (!line.font.empty())
            fonts.insert(line.font);
    return fonts;
}

class Adapter : public TranslationAdapter {
public:
    std::vector<std::string> typing() const override {
        return {"a save's name: the pack's letters, kept in the save as its code page's bytes"};
    }
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        for (const std::string &name : files.list()) {
            const std::string file = normalizeArchiveName(name);
            const bool wanted =
                file == kUniverse || file == kStates || file == kCredits || isScreen(file) || isSubtitle(files, file);
            if (!wanted)
                continue;
            std::vector<uint8_t> bytes;
            if (files.read(name, bytes))
                continue;
            if (file == kCredits) {
                for (TranslatableText &line : creditsText(file, bytes))
                    out.push_back(std::move(line));
                continue;
            }
            const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            for (Place &place : placesIn(file, data))
                if (!place.text.english.empty())
                    out.push_back(std::move(place.text));
        }
        return out;
    }

    std::string table(std::string_view file) const override {
        if (file == kUniverse || file == kStates)
            return "scans.tsv";
        if (file == kCredits)
            return "credits.tsv";
        if (isScreen(file))
            return "screens.tsv";
        // A subtitle's, by its archive: "subtitles-stellar.tsv".
        const std::string_view archive = file.substr(0, file.find('/'));
        return "subtitles-" + std::string(archive.substr(0, archive.find('.'))) + ".tsv";
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        const std::string name(file);
        size_t count = 0;
        if (name == kCredits) {
            std::map<std::pair<size_t, CreditField>, std::string> strings;
            std::vector<CreditRecord> records;
            if (readCredits(bytes, records)) {
                for (size_t i = 0; i < records.size(); i++) {
                    for (CreditField field : {CreditField::kHeading, CreditField::kName}) {
                        const auto found = applied.find({name, creditKey(i), creditColumn(field)});
                        if (found != applied.end())
                            strings[{i, field}] = shown(found->second, codePage());
                    }
                }
            }
            if (Error e = writeCredits(bytes, strings, out))
                return e;
            count = strings.size();
        } else {
            const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            std::string result;
            size_t from = 0;
            for (const Place &place : placesIn(name, data)) {
                const auto found = applied.find(place.text.key);
                if (found == applied.end())
                    continue;
                std::string written = shown(found->second, codePage());
                if (isScreen(name))
                    written = centred(place, written);
                else if (place.start == 0 && place.end == data.size()) {
                    written += "\r\n";
                }
                result.append(data.substr(from, place.start - from));
                result += written;
                from = place.end;
                count++;
            }
            result.append(data.substr(std::min(from, data.size())));
            out.assign(result.begin(), result.end());
        }
        if (filled)
            *filled = count;
        return Error::success();
    }

    std::vector<std::string> packFiles(const Archive &pack, const Archive &game) const override {
        std::vector<std::string> out;
        for (const std::string &name : pack.list()) {
            std::string file = normalizeArchiveName(name);
            const bool font = file.ends_with(".fnt") || file.ends_with(".met") || file == kCombatStrip;
            if (font && game.has(file))
                out.push_back(std::move(file));
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    Error letters(const Archive &files, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        TranslationFonts fonts;
        for (const std::string &name : fontsOf(text(files))) {
            if (name == kCombatFont) {
                MetLetters combat;
                if (Error e = loadCombatLetters(files, combat))
                    return e;
                fonts.emplace(name, translationFontLetters(*this, combat.letters, made));
                continue;
            }
            Font font;
            if (Error e = loadFont(*this, files, name, font))
                return e;
            auto letters = translationFontLetters(*this, font.letters(), made);
            if (name == kScanFont)
                letters = [letters](uint32_t c) { return c == '~' || letters(c); };
            fonts.emplace(name, std::move(letters));
        }
        out = std::move(fonts);
        return Error::success();
    }

    Error bitmapFonts(const Archive &files, TranslationBitmapFonts &out) const override {
        out.clear();
        for (const std::string &name : fontsOf(text(files))) {
            if (name == kCombatFont) {
                MetLetters combat;
                if (Error e = loadCombatLetters(files, combat))
                    return e;
                out.emplace(name, TranslationBitmapFont{combat.letters, {}});
                continue;
            }
            Font font;
            if (Error e = loadFont(*this, files, name, font))
                return e;
            out.emplace(name, TranslationBitmapFont{font.letters(), {}});
        }
        return Error::success();
    }

    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> &text,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        std::map<std::string, Font> fonts;
        std::map<TranslationKey, Place> screens;
        std::shared_ptr<ttf::Font> made;
        (void)lettersFont(*this, made); // unreadable, it's measured without: the check says so
        for (const TranslatableText &line : text) {
            const auto found = applied.find(line.key);
            if (found == applied.end() || line.font.empty())
                continue;
            std::string written = shown(found->second, codePage());
            if (isScreen(line.key.file)) {
                if (!screens.count(line.key)) {
                    std::vector<uint8_t> bytes;
                    if (!files.read(line.key.file, bytes))
                        for (Place &place :
                             screenPlaces(line.key.file, {reinterpret_cast<const char *>(bytes.data()), bytes.size()}))
                            screens.emplace(place.text.key, std::move(place));
                }
                const auto place = screens.find(line.key);
                if (place != screens.end())
                    written = centred(place->second, written);
            }
            const bool subtitle = line.key.key == kSubtitleKey;
            if (line.font == kCombatFont) {
                if (written.size() > SpaceCombat::kMessageLetters)
                    out.push_back({line.key, std::to_string(written.size()) + " letters, the line holds " +
                                                 std::to_string(SpaceCombat::kMessageLetters)});
                continue;
            }
            auto font = fonts.find(line.font);
            if (font == fonts.end()) {
                Font loaded;
                if (loadFont(*this, files, line.font, loaded, made))
                    continue;
                font = fonts.emplace(line.font, std::move(loaded)).first;
            }
            // The scanner's text is wrapped and scrolled, so only a word wider
            // than its box is lost, cut at its edge (Bridge::finishScan).
            if (line.font == kScanFont) {
                int widest = 0;
                for (const std::string &paragraph : text::split(written, '~'))
                    for (const std::string &row : font->second.wordWrap(text::trim(paragraph), Bridge::kScanTextWidth))
                        widest = std::max(widest, font->second.getStringWidth(row));
                if (widest > Bridge::kScanTextWidth)
                    out.push_back({line.key, "a row " + std::to_string(widest) +
                                                 " pixels wide, cut at the scanner's box, which is " +
                                                 std::to_string(Bridge::kScanTextWidth)});
                continue;
            }
            const int room = !subtitle                   ? kScreenWidth
                             : line.font == kStellarFont ? Bridge::kSubtitleWidth
                                                         : HudScreen::kTextLine.width();
            const int width = font->second.getStringWidth(written);
            if (width > room)
                out.push_back(
                    {line.key, std::to_string(width) + " pixels wide, the line holds " + std::to_string(room)});
        }
        return out;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
};

} // namespace

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    return std::make_shared<Adapter>();
}

Error releaseFiles(const std::filesystem::path &gameDir, const std::filesystem::path &cd1,
                   const std::filesystem::path &cd2, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out) {
    ResourceManager resources;
    resources.addSearchPaths(gameDir, cd1, cd2);
    resources.openArchives();
    std::unique_ptr<Archive> files = resources.takeFiles();
    if (!over.empty()) {
        SearchSet set;
        set.add(std::move(files), 0);
        for (size_t i = 0; i < over.size(); i++) {
            auto folder = std::make_unique<ModDirectoryArchive>();
            if (Error e = folder->open(over[i]))
                return e;
            set.add(std::move(folder), (int)i + 1);
        }
        files = filesOf(std::move(set));
    }
    out = std::move(files);
    return Error::success();
}

} // namespace reluva::stgenerations
