// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/translation.h"

#include "engines/newworlds/formats/paths.h"
#include "common/own_text.h"
#include "common/text.h"
#include "engines/newworlds/formats/bytes.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/game/briefing.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game_files.h"
#include "engines/newworlds/ui/front_end.h"
#include "engines/newworlds/ui/game_folder.h"
#include "engines/newworlds/ui/mission_ui.h"
#include "graphics/text_letters.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <system_error>
#include <utility>

namespace reluva::newworlds {

namespace stdfs = std::filesystem;

namespace {

constexpr const char *kTablesTable = "strings.tsv";
constexpr const char *kMissionsTable = "missions.tsv";
constexpr std::array kLevelLists = {"level.dat", "kapla.rse"};
// The fonts the pack's text is drawn in: the front end's (front_end.cpp),
// and the briefing pages', panels' and messages' (game_ui.cpp). fepnttle,
// the panels' titles', draws only Reluva's own English.
constexpr std::array kFonts = {"fnt/fe8pt", "fnt/fe5pt"};
constexpr const char *kExe = "stnw.exe";

std::string asText(const std::vector<uint8_t> &bytes) {
    return {bytes.begin(), bytes.end()};
}

std::vector<std::string_view> views(const std::vector<std::string> &lines) {
    return {lines.begin(), lines.end()};
}

// The script lines, made once: missionScripts() is.
const std::vector<std::string> &ownLines() {
    static const std::vector<std::string> kLines = scriptLines();
    return kLines;
}

// `text`, a mission list, with the titles of `titles` (by short name) in
// place of its own, commented-out lines' too; its line ends kept.
std::string fillLevelList(std::string_view text, const std::map<std::string, std::string> &titles, size_t *filled) {
    std::string out;
    size_t count = 0;
    while (!text.empty()) {
        const size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        const std::string_view rest = end == std::string_view::npos ? std::string_view() : text.substr(end);
        text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
        const std::string_view cr = !line.empty() && line.back() == '\r' ? "\r" : "";
        line.remove_suffix(cr.size());
        size_t from = line.find_first_not_of(" \t");
        if (from != std::string_view::npos && line.substr(from, 2) == "//")
            from = line.find_first_not_of(" \t", from + 2);
        const size_t a = from == std::string_view::npos ? from : line.find(',', from);
        const size_t b = a == std::string_view::npos ? a : line.find(',', a + 1);
        std::string name(b == std::string_view::npos ? std::string_view() : line.substr(from, a - from));
        while (!name.empty() && (name.back() == ' ' || name.back() == '\t'))
            name.pop_back();
        const auto it = std::find_if(titles.begin(), titles.end(),
                                     [&](const auto &t) { return !name.empty() && bytes::sameName(t.first, name); });
        if (it == titles.end()) {
            out.append(line);
        } else {
            out.append(line.substr(0, b + 1));
            out.append(it->second);
            ++count;
        }
        out.append(cr);
        if (!rest.empty())
            out.push_back('\n');
    }
    if (filled)
        *filled = count;
    return out;
}

// The text and fonts as the engine reads them (textFiles): names normalized.
class TextView : public Archive {
public:
    explicit TextView(GameFiles files) : _files(std::make_unique<GameFiles>(std::move(files))) {}

    Error open() {
        if (Error e = openArchives(*_files, _archives))
            return e;
        std::vector<std::string> tables;
        for (const char *list : kLevelLists) {
            const auto path = _files->find(list);
            if (!path)
                continue;
            _names.emplace_back(list);
            std::ifstream in(*path, std::ios::binary);
            const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            std::vector<Level> levels;
            std::vector<std::string> skipped;
            if (parseLevelList(text, levels, &skipped))
                continue;
            for (const Level &level : levels)
                for (const char side : {'F', 'K', 'R'})
                    if (std::string table = missionTableName(level.shortName, side);
                        !table.empty() && member(table) &&
                        std::find(tables.begin(), tables.end(), table) == tables.end())
                        tables.push_back(std::move(table));
        }
        // By name, the same whatever order the lists give them in.
        std::stable_sort(tables.begin(), tables.end());
        _names.insert(_names.end(), tables.begin(), tables.end());
        for (const char *font : kFonts)
            for (const char *ext : {".fif", ".fbp"})
                if (member(std::string(font) + ext))
                    _names.push_back(std::string(font) + ext);
        _names.emplace_back(kOwnTextFile);
        return Error::success();
    }

    std::vector<std::string> list() const override { return _names; }
    // STNW.exe too, for its dialogs' sizes, though it holds no text.
    bool has(std::string_view name) const override {
        const std::string file = normalizeArchiveName(name);
        return std::find(_names.begin(), _names.end(), file) != _names.end() || (file == kExe && _files->find(kExe));
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const std::string file = normalizeArchiveName(name);
        if (!has(file))
            return Error::fail("No " + file + " in the game's text");
        if (file == kOwnTextFile) {
            const std::string text = ownTextFile(views(ownLines()));
            out.assign(text.begin(), text.end());
            return Error::success();
        }
        if (file == kExe || std::find(kLevelLists.begin(), kLevelLists.end(), file) != kLevelLists.end()) {
            const auto path = _files->find(file);
            std::ifstream in(path ? *path : stdfs::path(), std::ios::binary);
            if (!in)
                return Error::fail("Can't read " + file);
            out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            return Error::success();
        }
        CatArchive *cat = member(file);
        return cat->read(*cat->find(file), out);
    }
    std::string describe() const override { return "the game's text"; }

private:
    // The archive the game reads a member from: the first that has it.
    CatArchive *member(const std::string &name) const {
        for (const auto &cat : _archives)
            if (const CatEntry *e = cat->find(name); e && !e->container)
                return cat.get();
        return nullptr;
    }

    std::unique_ptr<GameFiles> _files; // (the archives keep a pointer to it)
    Archives _archives;
    std::vector<std::string> _names;
};

Error readFont(const Archive &files, const std::string &name, GameFont &out) {
    std::vector<uint8_t> fif;
    std::vector<uint8_t> fbp;
    if (Error e = files.read(name + ".fif", fif))
        return e;
    if (Error e = files.read(name + ".fbp", fbp))
        return e;
    if (Error e = parseFif(fif, out))
        return Error::fail(name + ".fif: " + e.message);
    if (Error e = setFontImage(fbp, out))
        return Error::fail(name + ".fbp: " + e.message);
    out.name = name;
    return Error::success();
}

void addLetters(std::string_view text, std::set<uint32_t> &out) {
    for (size_t i = 0; i < text.size();)
        if (const uint32_t c = text::nextUtf8(text, i); c > 0x7e)
            out.insert(c);
}

// A message's fill-ins as wide as they're said (MissionRun::expand): a
// position as three digits, a site as <000:000>, {1} as `name`.
std::string asSaid(std::string_view text, std::string_view name) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        const size_t close = text[i] == '{' ? text.find('}', i) : std::string_view::npos;
        const std::string_view key = close == std::string_view::npos ? "" : text.substr(i + 1, close - i - 1);
        if (key == "a" || key == "b")
            out += "000";
        else if (key == "1")
            out += name;
        else if (key.starts_with("site:"))
            out += "<000:000>";
        else {
            out += text[i];
            continue;
        }
        i = close;
    }
    return out;
}

class Adapter : public TranslationAdapter {
public:
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        std::vector<uint8_t> bytes;
        // A mission's title once, by its short name, from the first list
        // that has it: the two lists' titles are the same.
        std::vector<std::string> titled;
        for (const char *list : kLevelLists) {
            std::vector<Level> levels;
            std::vector<std::string> skipped;
            if (files.read(list, bytes) || parseLevelList(asText(bytes), levels, &skipped))
                continue;
            for (const Level &level : levels)
                if (!level.title.empty() && std::none_of(titled.begin(), titled.end(), [&](const std::string &n) {
                        return bytes::sameName(n, level.shortName);
                    })) {
                    titled.push_back(level.shortName);
                    out.push_back({{list, level.shortName, ""}, level.title, kTextFonts});
                }
        }
        for (const std::string &name : files.list()) {
            if (!name.ends_with(".stb") || files.read(name, bytes))
                continue;
            StringTable table;
            if (table.parse(bytes))
                continue;
            for (const StringTable::String &s : table.strings())
                if (!s.text.empty())
                    out.push_back({{name, std::to_string(s.id), ""}, s.text, kTextFonts});
        }
        if (files.has(kOwnTextFile))
            for (const std::string &line : ownLines())
                out.push_back({{std::string(kOwnTextFile), line, ""}, line, kTextFonts});
        return out;
    }

    std::string table(std::string_view file) const override {
        if (file == kOwnTextFile)
            return std::string(kOwnTextTable);
        return file.ends_with(".stb") ? kTablesTable : kMissionsTable;
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        size_t count = 0;
        if (file == kOwnTextFile) {
            const std::string text = fillOwnText(views(ownLines()), applied, &count);
            out.assign(text.begin(), text.end());
        } else if (std::find(kLevelLists.begin(), kLevelLists.end(), file) != kLevelLists.end()) {
            // A title can't hold a line end: it would end its line.
            std::map<std::string, std::string> titles;
            for (const auto &[key, words] : applied)
                if (key.file == file && words.find_first_of("\r\n") == std::string::npos)
                    titles[key.key] = words;
            const std::string text = fillLevelList(asText(bytes), titles, &count);
            out.assign(text.begin(), text.end());
        } else if (file.ends_with(".stb")) {
            StringTable table;
            if (Error e = table.parse(bytes))
                return Error::fail(std::string(file) + ": " + e.message);
            for (const auto &[key, words] : applied)
                if (key.file == file && table.setText(uint32_t(std::strtoul(key.key.c_str(), nullptr, 10)), words))
                    ++count;
            out = table.write();
        } else {
            out = bytes;
        }
        if (filled)
            *filled = count;
        return Error::success();
    }

    // Each line is held against both fonts, not only the one it's drawn in
    // now: the titles are fe8pt's, the rest fe5pt's, and both are small.
    Error letters(const Archive &files, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        std::vector<std::function<bool(uint32_t)>> fonts;
        for (const char *name : kFonts) {
            GameFont font;
            if (Error e = readFont(files, name, font))
                return e;
            // Or drawn in its plain form, as GameFont::glyph draws it: the
            // game's own curly quotes are.
            fonts.push_back([has = translationFontLetters(*this, font.letters(), made)](uint32_t letter) {
                const uint32_t plain = text::toLatin1(letter);
                return has(letter) || (plain != letter && plain != '?' && has(plain));
            });
        }
        out.emplace(kTextFonts, [fonts](uint32_t letter) {
            return std::all_of(fonts.begin(), fonts.end(), [&](const auto &has) { return has(letter); });
        });
        return Error::success();
    }

    Error bitmapFonts(const Archive &files, TranslationBitmapFonts &out) const override {
        out.clear();
        for (const char *name : kFonts) {
            GameFont font;
            if (Error e = readFont(files, name, font))
                return e;
            out.emplace(name, TranslationBitmapFont{font.letters(), {}});
        }
        return Error::success();
    }

    // Each line against the room where the game cuts it, in fe5pt with the
    // pack's letters, wrapped as GameUi::wrapSmall wraps it: a briefing
    // page's heading and text, an objective's row on COMMAND, a message's
    // sender and text on COMMUNICATIONS.
    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> & /*text*/,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        GameFont font;
        if (readFont(files, "fnt/fe5pt", font))
            return out;
        TranslatedText letters{true, nullptr, {}};
        (void)lettersFont(*this, letters.made); // unreadable: measured without its letters
        for (const auto &[key, words] : applied)
            addLetters(words, letters.letters);
        addPackLetters(font, letters);
        const int lh = font.lineHeight;
        if (lh <= 0)
            return out;
        std::set<TranslationKey> told;
        auto tell = [&](const TranslationKey &key, std::string detail) {
            if (told.insert(key).second)
                out.push_back({key, std::move(detail)});
        };
        auto lines = [&](const std::string &text, int width) { return int(wrapText(&font, text, width).size()); };
        auto find = [&](const TranslationKey &key) {
            const auto it = applied.find(key);
            return it == applied.end() ? nullptr : &it->second;
        };

        // The pages a briefing shows, by its steps (briefingScript), for each
        // mission and side the lists name: a table's other strings, the
        // messages and objectives after its last heading, aren't drawn there.
        std::vector<uint8_t> bytes;
        std::map<std::string, std::set<uint32_t>> shown;
        for (const char *list : kLevelLists) {
            std::vector<Level> levels;
            std::vector<std::string> skipped;
            if (files.read(list, bytes) || parseLevelList(asText(bytes), levels, &skipped))
                continue;
            for (const Level &level : levels)
                for (const char side : missionSides(level.shortName)) {
                    const std::string name = missionTableName(level.shortName, side);
                    StringTable table;
                    if (name.empty() || files.read(name, bytes) || table.parse(bytes))
                        continue;
                    for (const BriefingStep &step : briefingScript(level.shortName, side, table, {}))
                        if (step.page)
                            shown[name].insert(step.page);
                }
        }
        for (const auto &[name, pages] : shown) {
            StringTable table;
            if (name.empty() || files.read(name, bytes) || table.parse(bytes))
                continue;
            bool changed = false;
            for (const auto &[key, words] : applied)
                if (key.file == name && table.setText(uint32_t(std::strtoul(key.key.c_str(), nullptr, 10)), words))
                    changed = true;
            if (!changed)
                continue;
            for (const BriefingPage &page : briefingPages(table)) {
                if (!pages.contains(page.id))
                    continue;
                const TranslationKey key{name, std::to_string(page.id), ""};
                if (const int w = font.textWidth(page.heading); w > kBriefingTextW)
                    tell(key, std::to_string(w) + " pixels wide in a briefing page's heading, which has " +
                                  std::to_string(kBriefingTextW));
                if (const int n = lines(page.text, kBriefingTextW); n > briefingLines(lh))
                    tell(key, "the briefing page it starts takes " + std::to_string(n) + " lines, which hold " +
                                  std::to_string(briefingLines(lh)));
            }
        }
        for (const MissionScript &script : missionScripts()) {
            const std::string table = missionTableName(script.mission, script.side);
            for (const MissionScript::Objective &o : script.objectives) {
                const TranslationKey key{table, std::to_string(o.id), ""};
                if (const std::string *words = find(key))
                    if (const int n = lines(objectiveRow(*words, false), kCommandTextW); n > commandLines(lh))
                        tell(key, std::to_string(n) + " lines in its objective's row on COMMAND, which holds " +
                                      std::to_string(commandLines(lh)));
            }
        }
        for (const ScriptMessage &m : scriptMessages()) {
            const TranslationKey sender{std::string(kOwnTextFile), m.sender, ""};
            if (const std::string *words = find(sender))
                if (const int w = font.textWidth(upperCase(*words + ":")); w > kCommsTextW)
                    tell(sender, std::to_string(w) + " pixels wide as a message's sender, which has " +
                                     std::to_string(kCommsTextW));
            const TranslationKey said{std::string(kOwnTextFile), m.text, ""};
            const std::string *words = find(said);
            if (!words)
                continue;
            // With {1} as each name its event gives it, the one taking the
            // most lines; as written where its event gives none.
            std::vector<std::string> names = fillInNames(m.event);
            if (names.empty() || words->find("{1}") == std::string::npos)
                names = {"{1}"};
            int most = 0;
            std::string longest;
            for (const std::string &name : names)
                if (const int n = lines(asSaid(*words, name), kCommsTextW); n > most) {
                    most = n;
                    longest = name;
                }
            if (most > commsLines(lh))
                tell(said, std::to_string(most) + " lines in a message on COMMUNICATIONS, which holds " +
                               std::to_string(commsLines(lh)) + (longest == "{1}" ? "" : ", with {1} as " + longest));
        }

        // A mission's title: in capitals on COMMAND, for a mission with a
        // script; in fe8pt in each of the front end's lists it's in
        // (FrontEnd::chooseRace, open), as STNW.exe's dialogs size them,
        // less the scroll bar where that list has more than it shows, every
        // mission taken as reached.
        GameFont list;
        const ListRoom room = files.read(kExe, bytes) ? ListRoom{} : missionListRoom(bytes);
        if (room.width > 0 && !readFont(files, "fnt/fe8pt", list))
            addPackLetters(list, letters);
        else
            list.lineHeight = 0;
        std::set<std::string> scripted;
        for (const MissionScript &script : missionScripts())
            scripted.insert(script.mission);
        for (const char *name : kLevelLists) {
            std::vector<Level> levels;
            std::vector<std::string> skipped;
            if (files.read(name, bytes) || parseLevelList(asText(bytes), levels, &skipped))
                continue;
            // A "//" line (C9 to C11) is left out of the lists, and can't be played.
            std::erase_if(levels, [](const Level &l) { return l.commentedOut; });
            static constexpr std::array<std::string_view, 5> kListed = {"C", "JF", "JK", "JR", "JD"};
            auto first = [](const Level &l) {
                return l.shortName.empty() ? '\0' : char(std::toupper(static_cast<unsigned char>(l.shortName[0])));
            };
            std::array<int, kListed.size()> counts{};
            for (const Level &level : levels)
                for (size_t i = 0; i < kListed.size(); ++i)
                    if (first(level) && kListed[i].find(first(level)) != std::string_view::npos)
                        ++counts[i];
            for (const Level &level : levels) {
                int width = 0;
                for (size_t i = 0; i < kListed.size(); ++i)
                    if (first(level) && kListed[i].find(first(level)) != std::string_view::npos) {
                        const int w = room.width - (counts[i] > room.rows ? room.bar : 0);
                        width = width == 0 ? w : std::min(width, w);
                    }
                const TranslationKey key{name, level.shortName, ""};
                const std::string *words = find(key);
                if (!words)
                    continue;
                if (list.lineHeight > 0 && width > 0)
                    if (const int w = list.textWidth(*words); w > width)
                        tell(key, std::to_string(w) + " pixels wide in the front end's list of missions, which has " +
                                      std::to_string(width));
                if (scripted.contains(level.shortName))
                    if (const int w = font.textWidth(upperCase(*words)); w > kCommandTitleW)
                        tell(key, std::to_string(w) + " pixels wide as the mission's title on COMMAND, which has " +
                                      std::to_string(kCommandTitleW));
            }
        }
        return out;
    }

    std::vector<std::string> typing() const override {
        return {"none: nothing Reluva plays of New Worlds takes typed text (its multiplayer isn't played)"};
    }

    // The game's text is UTF-16 and its fonts are by code point, and
    // Reluva reads both as UTF-8: any pack's letters go in as they are.
    text::CodePage gameCodePage(text::CodePage /*pack*/) const override { return text::CodePage::kUnicode; }

    // A briefing page's ~HEADING~ is read only where it opens its string
    // (Mission's pages), so a made-up line opens with nothing.
    std::array<std::string_view, 2> madeUpMarks() const override { return {"", "]"}; }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
};

// Whether a font draws each small letter a to z as its capital.
bool smallAreCapitals(const BitmapLetters &font) {
    for (uint32_t letter = 'a'; letter <= 'z'; letter++) {
        const BitmapGlyph *small = font.glyph(letter);
        const BitmapGlyph *capital = font.glyph(letter - 'a' + 'A');
        if (!small || !capital || !(*small == *capital))
            return false;
    }
    return true;
}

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

Error textFiles(const GameFiles &files, std::unique_ptr<Archive> &out) {
    auto view = std::make_unique<TextView>(files);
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
    return textFiles(GameFiles(release, std::move(layers)), out);
}

Error translateFiles(GameFiles &files, const ContentSession *session, const stdfs::path &packFolder,
                     const stdfs::path &folder, TranslatedText &out, std::vector<std::string> *log) {
    out = {};
    std::unique_ptr<Archive> translated;
    if (Error e = textFiles(files, translated))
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
    out.translated = true;
    if (lettering.adapter)
        if (Error e = lettersFont(*lettering.adapter, out.made))
            return e;
    std::error_code ec;
    stdfs::remove_all(folder, ec);
    stdfs::create_directories(folder, ec);
    if (ec)
        return Error::fail("Can't make " + folder.string() + ": " + ec.message());
    std::unique_ptr<Archive> game;
    if (Error e = textFiles(files, game))
        return e;

    // The tables and level.dat as filled, where they differ from the game's.
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> original;
    bool wrote = false;
    for (const std::string &name : game->list()) {
        if (name == kOwnTextFile || name == kLevelLists[1] || name.starts_with("fnt/"))
            continue;
        if (Error e = translated->read(name, bytes))
            return e;
        if (!game->read(name, original) && original == bytes)
            continue;
        if (Error e = writeFile(folder / newworlds::fs::fromUtf8(name), bytes))
            return e;
        wrote = true;
        if (name.ends_with(".stb")) {
            StringTable table;
            if (!table.parse(bytes))
                for (const StringTable::String &s : table.strings())
                    addLetters(s.text, out.letters);
        }
    }
    // A title is the pack's once, under the first list that has it
    // (text): kapla.rse, which the front end reads, is given those it
    // shares with level.dat as level.dat's were translated.
    std::map<std::string, std::string> titles;
    const auto levelsOf = [&](const Archive &from, const char *list) {
        std::vector<Level> levels;
        std::vector<std::string> skipped;
        std::vector<uint8_t> text;
        if (!from.has(list) || from.read(list, text) || parseLevelList(asText(text), levels, &skipped))
            levels.clear();
        return levels;
    };
    const std::vector<Level> english = levelsOf(*game, kLevelLists[0]);
    for (const Level &level : levelsOf(*translated, kLevelLists[0]))
        for (const Level &own : english)
            if (own.shortName == level.shortName && own.commentedOut == level.commentedOut && own.title != level.title)
                titles[level.shortName] = level.title;
    for (const auto &[name, title] : titles)
        addLetters(title, out.letters);
    if (game->has(kLevelLists[1]) && !game->read(kLevelLists[1], original) &&
        !translated->read(kLevelLists[1], bytes)) {
        const std::string text = fillLevelList(asText(bytes), titles, nullptr);
        for (const Level &level : levelsOf(*translated, kLevelLists[1]))
            addLetters(level.title, out.letters);
        if (text != asText(original)) {
            if (Error e = writeFile(folder / kLevelLists[1], {text.begin(), text.end()}))
                return e;
            wrote = true;
        }
    }
    if (!translated->read(kOwnTextFile, bytes)) {
        auto words = readOwnText(asText(bytes));
        for (const auto &[english, own] : words)
            addLetters(own, out.letters);
        setScriptWords(std::move(words));
    }
    if (wrote) {
        std::vector<ContentFolderLayer> layers = files.layers();
        layers.push_back({folder, {}});
        files = GameFiles(files.dir(), std::move(layers));
    }
    return Error::success();
}

void addPackLetters(GameFont &font, const TranslatedText &text) {
    if (!text.translated)
        return;
    const std::shared_ptr<const BitmapLetters> own = font.letters();
    const std::shared_ptr<const MadeLetters> made = madeLettersFor(text.made, *own);
    const bool capitalsOnly = smallAreCapitals(*own);
    std::map<uint32_t, BitmapGlyph> added;
    for (const uint32_t letter : text.letters) {
        if (own->has(letter) && !own->builds(letter))
            continue;
        // fe5pt's small letters are its capitals: one made small would sit
        // among them squeezed into five rows, too small to read.
        const uint32_t drawn = capitalsOnly ? text::toUpperLetter(letter) : letter;
        if (const BitmapGlyph *glyph = own->glyph(letter))
            added.emplace(letter, *glyph);
        else if (const BitmapGlyph *madeGlyph = made ? made->glyph(drawn) : nullptr)
            added.emplace(letter, *madeGlyph);
        else if (const BitmapGlyph *smallGlyph = made && drawn != letter ? made->glyph(letter) : nullptr)
            added.emplace(letter, *smallGlyph);
    }
    font.addLetters(added);
}

} // namespace reluva::newworlds
