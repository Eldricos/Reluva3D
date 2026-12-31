// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/unreal/translation.h"

#include "common/fs.h"
#include "common/mod_directory_archive.h"
#include "common/text.h"
#include "engines/unreal/formats/font.h"
#include "engines/unreal/formats/package_set.h"
#include "graphics/text_letters.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <set>

namespace reluva::unreal {

namespace {

namespace stdfs = std::filesystem;

// The HUD's fonts for words, as the check names them, in every size its
// scripts pick for a screen (DS9_Hud.ScaleFont, ResizeFont: a smaller one
// below 800 pixels across, smaller again below 480). The blue ones draw
// the subtitles (DS9_Hud.DrawSubtitle's light and dark fonts), messages,
// reports and the tricorder; the documents' colours (HudDrawString's) the
// documents and objectives. The large ones, capitals and figures only,
// draw titles, and the others figures.
constexpr const char *kBlueFonts = "the HUD's blue fonts";
constexpr const char *kDocumentFonts = "the documents' fonts";
const std::vector<std::pair<const char *, std::vector<const char *>>> kHudFonts = {
    {kBlueFonts,
     {"Hud_Font_Tiny_Light_Blue", "Hud_Font_Tiny_Dark_Blue", "Hud_Font_Small_Light_Blue", "Hud_Font_Small_Dark_Blue",
      "Hud_Font_Med_Light_Blue", "Hud_Font_Med_Dark_Blue"}},
    {kDocumentFonts,
     {"Hud_Font_Tiny_Orange1", "Hud_Font_Tiny_Orange2", "Hud_Font_Tiny_Gold1", "Hud_Font_Tiny_Gold2",
      "Hud_Font_Tiny_Purple1", "Hud_Font_Tiny_Purple2", "Hud_Font_Small_Orange1", "Hud_Font_Small_Orange2",
      "Hud_Font_Small_Gold1", "Hud_Font_Small_Gold2", "Hud_Font_Small_Purple1", "Hud_Font_Small_Purple2",
      "Hud_Font_Med_Orange1", "Hud_Font_Med_Orange2", "Hud_Font_Med_Gold1", "Hud_Font_Med_Gold2",
      "Hud_Font_Med_Purple1", "Hud_Font_Med_Purple2"}},
};

// The fonts a line is drawn in: the documents' for a document and an
// objective's title and lines (CTVE_Document), the blue ones for the rest
// of the int folder's; which draw System's (menus, the console) isn't known.
std::string fontOf(std::string_view file, std::string_view key) {
    if (!file.starts_with("int/"))
        return {};
    const std::string k = fs::toLower(std::string(key));
    if (file == "int/document.int" || (k.starts_with("objective_") && (k.find(" / text") != std::string::npos ||
                                                                       k.find(" / title") != std::string::npos)))
        return kDocumentFonts;
    return kBlueFonts;
}

const std::string kFontPackageFile = normalizeArchiveName(std::string("Textures/") + kTranslationFontPackage + ".utx");
const std::string kEngineFile = "system/engine.u";

enum class Kind {
    kNone,
    kInt,      // an .int file: [Section] and Key=Value lines
    kDialogue, // a dialogue table: tab-separated rows
};

Kind kindOf(std::string_view file) {
    if (file.ends_with(".int"))
        return Kind::kInt;
    if (file.starts_with("int/") && file.ends_with("_dialogue.txt"))
        return Kind::kDialogue;
    return Kind::kNone;
}

std::string lower(std::string_view s) {
    return fs::toLower(std::string(s));
}

std::string trimmed(std::string_view s) {
    size_t from = 0;
    size_t to = s.size();
    while (from < to && (s[from] == ' ' || s[from] == '\t'))
        ++from;
    while (to > from && (s[to - 1] == ' ' || s[to - 1] == '\t' || s[to - 1] == '\r'))
        --to;
    return std::string(s.substr(from, to - from));
}

bool inQuotes(std::string_view s) {
    return s.size() >= 2 && s.front() == '"' && s.back() == '"';
}

// What a line shows, in the code page its file is written in (UTF-8 for
// kUnicode): no line breaks or tabs, which would end its line or its column.
std::string shown(std::string_view utf8, text::CodePage codePage) {
    std::string s(utf8);
    for (char &c : s)
        if (c == '\n' || c == '\r' || c == '\t')
            c = ' ';
    return text::toCodePage(s, codePage);
}

// Keys whose words set how a document or objective looks, not what it
// says: its colour and pictures (CTVE_Document.LocalizeDocument, SetColor).
bool settingKey(std::string_view key) {
    static const std::set<std::string> kSettings{"color", "image", "badimage"};
    return kSettings.contains(lower(key));
}

// A value that's a number or a truth, not words: the rest of the settings
// (bActive, bCritical, MissionLevel).
bool notWords(std::string_view value) {
    const std::string v = lower(value);
    if (v == "true" || v == "false")
        return true;
    return !v.empty() && v.find_first_not_of("0123456789.-+") == std::string::npos;
}

// An .int file's lines with text, each with where its value is in the
// file, so it can be written over in place.
struct IntValue {
    TranslationKey key;
    std::string english; // UTF-8, its quotes taken off
    size_t at = 0;       // the value's bytes in the file, its quotes too
    size_t size = 0;
    bool quotes = false;
};

std::vector<IntValue> intValues(std::string_view file, std::string_view data) {
    std::vector<IntValue> out;
    std::string section;
    // Each section's keys so far, lower case, by its first spelling: a
    // section written twice is one (ScriptLevel::intSection), its keys
    // counted on.
    std::map<std::string, std::map<std::string, int>> seen;
    std::map<std::string, std::string> spelt; // sections' names, by lower case
    size_t at = 0;
    while (at < data.size()) {
        size_t end = data.find('\n', at);
        if (end == std::string_view::npos)
            end = data.size();
        const std::string_view line = data.substr(at, end - at);
        const size_t lineAt = at;
        at = end + 1;
        const std::string t = trimmed(line);
        if (t.size() >= 2 && t.front() == '[' && t.back() == ']') {
            // Spelt as it first is, so a section's keys read alike.
            const std::string name = t.substr(1, t.size() - 2);
            section = spelt.emplace(lower(name), name).first->second;
            continue;
        }
        const size_t eq = line.find('=');
        if (section.empty() || eq == std::string_view::npos || lower(section) == "public")
            continue;
        const std::string key = trimmed(line.substr(0, eq));
        if (key.empty())
            continue;
        const int n = ++seen[section][lower(key)];
        // The value, as the game reads it: from past the '=' and its spaces
        // to the line's end, less spaces and CR.
        size_t from = eq + 1;
        while (from < line.size() && (line[from] == ' ' || line[from] == '\t'))
            ++from;
        size_t to = line.size();
        while (to > from && (line[to - 1] == ' ' || line[to - 1] == '\t' || line[to - 1] == '\r'))
            --to;
        const std::string_view value = line.substr(from, to - from);
        const bool quotes = inQuotes(value);
        const std::string_view words = quotes ? value.substr(1, value.size() - 2) : value;
        if (words.empty() || settingKey(key) || notWords(words))
            continue;
        IntValue v;
        v.key = {std::string(file), section + " / " + key + (n > 1 ? " #" + std::to_string(n) : ""), ""};
        v.english = text::windows1252ToUtf8(words);
        v.at = lineAt + from;
        v.size = value.size();
        v.quotes = quotes;
        out.push_back(std::move(v));
    }
    return out;
}

// A dialogue table's spoken lines, each with where its LINE column is.
struct DialogueValue {
    TranslationKey key;
    std::string english;
    size_t at = 0; // the column's bytes in the file
    size_t size = 0;
    bool quotes = false;
};

// A spreadsheet's quoting: a field in quotes, its own quotes doubled.
std::string unquoted(std::string_view field) {
    std::string s = trimmed(field);
    if (!inQuotes(s))
        return s;
    s = s.substr(1, s.size() - 2);
    for (size_t at = s.find("\"\""); at != std::string::npos; at = s.find("\"\"", at + 1))
        s.erase(at, 1);
    return s;
}

// Rows as parseDialogTable takes them: those with a record (its speaker
// code and number), not the header and lists before the lines.
std::vector<DialogueValue> dialogueValues(std::string_view file, std::string_view data) {
    std::vector<DialogueValue> out;
    std::map<std::string, int> seen;
    size_t at = 0;
    while (at < data.size()) {
        size_t end = data.find('\n', at);
        if (end == std::string_view::npos)
            end = data.size();
        const std::string_view row = data.substr(at, end - at);
        const size_t rowAt = at;
        at = end + 1;
        std::vector<std::pair<size_t, size_t>> columns; // place and size in the row
        for (size_t from = 0;;) {
            const size_t tab = row.find('\t', from);
            const size_t to = tab == std::string_view::npos ? row.size() : tab;
            columns.emplace_back(from, to - from);
            if (tab == std::string_view::npos)
                break;
            from = tab + 1;
        }
        auto column = [&](size_t i) { return unquoted(row.substr(columns[i].first, columns[i].second)); };
        if (columns.size() < 8)
            continue;
        const std::string speaker = column(0);
        const std::string number = column(1);
        if (speaker.empty() || number.empty() || speaker == "REC ID" || speaker == "Missions" ||
            speaker == "Speakers" || speaker == "Types" || speaker == "Faces")
            continue;
        const std::string english = column(7);
        // A line in brackets is a note of what's heard ([SCREAMS IN AGONY]),
        // which the game doesn't show (ScriptLevel's dialogue).
        if (english.empty() || english.front() == '[')
            continue;
        const int n = ++seen[speaker + number];
        DialogueValue v;
        v.key = {std::string(file), speaker + number + (n > 1 ? " #" + std::to_string(n) : ""), ""};
        v.english = text::windows1252ToUtf8(english);
        size_t from = columns[7].first;
        size_t size = columns[7].second;
        while (size > 0 && (row[from + size - 1] == '\r' || row[from + size - 1] == ' '))
            --size;
        while (size > 0 && row[from] == ' ')
            ++from, --size;
        v.at = rowAt + from;
        v.size = size;
        v.quotes = inQuotes(row.substr(from, size));
        out.push_back(std::move(v));
    }
    return out;
}

std::string_view asText(const std::vector<uint8_t> &bytes) {
    return {reinterpret_cast<const char *>(bytes.data()), bytes.size()};
}

// A translation as its file has it: quoted as its English was (its quotes
// doubled, in a dialogue table), or where reading it back would take off
// quotes it begins and ends with.
std::string written(std::string_view translation, bool quotes, bool doubled, text::CodePage codePage) {
    std::string s = shown(translation, codePage);
    if (!quotes && !inQuotes(s))
        return s;
    if (doubled)
        for (size_t at = s.find('"'); at != std::string::npos; at = s.find('"', at + 2))
            s.insert(at, 1, '"');
    return "\"" + s + "\"";
}

// The files a translation reads, from GameFiles: those in textFiles' list.
class TextFiles : public Archive {
public:
    explicit TextFiles(const GameFiles &files) : _describe(files.game().string()) {
        auto add = [&](const stdfs::path &found, const std::string &name) {
            _files.emplace(normalizeArchiveName(name), found);
        };
        for (const stdfs::path &f : files.list("int", ".int"))
            add(f, "int/" + f.filename().string());
        for (const stdfs::path &f : files.list("int", ".txt"))
            if (kindOf(normalizeArchiveName("int/" + f.filename().string())) == Kind::kDialogue)
                add(f, "int/" + f.filename().string());
        // A script package's text (its classes' localized defaults); not
        // UnrealEd's, which the game doesn't show.
        for (const stdfs::path &f : files.list("System", ".int")) {
            const std::string stem = f.stem().string();
            if (lower(stem) != "editor" && files.find("System/" + stem + ".u"))
                add(f, "System/" + f.filename().string());
        }
        for (const std::string name :
             {std::string("System/Engine.u"), std::string("Textures/") + kTranslationFontPackage + ".utx"})
            if (const auto found = files.find(name))
                add(*found, name);
    }

    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, path] : _files)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return _files.contains(normalizeArchiveName(name)); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto it = _files.find(normalizeArchiveName(name));
        if (it == _files.end())
            return Error::fail("No " + std::string(name));
        std::ifstream in(it->second, std::ios::binary);
        out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        return in.bad() ? Error::fail("Can't read " + it->second.string()) : Error::success();
    }
    std::string describe() const override { return _describe; }

private:
    std::map<std::string, stdfs::path> _files; // by normalized name
    std::string _describe;
};

class Adapter : public TranslationAdapter {
public:
    std::vector<std::string> typing() const override {
        return {"nowhere: the console takes keys, not letters, and saves are named for the level"};
    }
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        std::vector<std::string> names = files.list();
        std::sort(names.begin(), names.end());
        for (const std::string &name : names) {
            const std::string file = normalizeArchiveName(name);
            const Kind kind = kindOf(file);
            if (kind == Kind::kNone)
                continue;
            std::vector<uint8_t> bytes;
            if (files.read(name, bytes))
                continue;
            if (kind == Kind::kInt)
                for (IntValue &v : intValues(file, asText(bytes))) {
                    std::string font = fontOf(file, v.key.key);
                    out.push_back({std::move(v.key), std::move(v.english), std::move(font)});
                }
            else
                for (DialogueValue &v : dialogueValues(file, asText(bytes)))
                    out.push_back({std::move(v.key), std::move(v.english), kBlueFonts});
        }
        return out;
    }

    std::string table(std::string_view file) const override {
        if (kindOf(file) == Kind::kDialogue)
            return "dialogue.tsv";
        if (file == "int/document.int")
            return "documents.tsv";
        if (file == "int/classes.int")
            return "items.tsv";
        if (file.starts_with("int/"))
            return "maps.tsv";
        return "interface.tsv";
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        const Kind kind = kindOf(file);
        std::vector<std::tuple<size_t, size_t, std::string>> changes; // at, size, what
        auto take = [&](const TranslationKey &key, size_t at, size_t size, bool quotes, bool doubled) {
            const auto found = applied.find(key);
            if (found != applied.end())
                changes.emplace_back(at, size, written(found->second, quotes, doubled, codePage()));
        };
        if (kind == Kind::kInt)
            for (const IntValue &v : intValues(file, asText(bytes)))
                take(v.key, v.at, v.size, v.quotes, false);
        else if (kind == Kind::kDialogue)
            for (const DialogueValue &v : dialogueValues(file, asText(bytes)))
                take(v.key, v.at, v.size, v.quotes, true);
        if (filled)
            *filled = changes.size();
        // A pack in another script: the whole file in UTF-8, marked so
        // (gameFileText), the game's own text in it as well.
        const bool utf8 = codePage() == text::CodePage::kUnicode && !changes.empty() && !utf8File(asText(bytes));
        std::stable_sort(changes.begin(), changes.end(),
                         [](const auto &a, const auto &b) { return std::get<0>(a) < std::get<0>(b); });
        std::string written = utf8 ? "\xEF\xBB\xBF" : "";
        auto keep = [&](size_t from, size_t to) {
            const std::string_view kept = asText(bytes).substr(from, to - from);
            written += utf8 ? text::windows1252ToUtf8(kept) : std::string(kept);
        };
        size_t done = 0;
        for (const auto &[at, size, what] : changes) {
            keep(done, at);
            written += what;
            done = at + size;
        }
        keep(done, bytes.size());
        out.assign(written.begin(), written.end());
        return Error::success();
    }

    // A pack's font package, which the game hasn't got.
    std::vector<std::string> packFiles(const Archive &pack, const Archive & /*game*/) const override {
        if (pack.has(kFontPackageFile))
            return {kFontPackageFile};
        return {};
    }

    Error letters(const Archive &files, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        PackageSet packages;
        for (const auto &[file, name] : {std::pair{kFontPackageFile, std::string(kTranslationFontPackage)},
                                         std::pair{kEngineFile, std::string("Engine")}}) {
            std::vector<uint8_t> bytes;
            if (!files.read(file, bytes))
                packages.addMemory(name, file.substr(file.rfind('.')), std::move(bytes));
        }
        const Package *engine = packages.get("Engine");
        if (!engine)
            return Error::fail("No fonts: System/Engine.u doesn't open");
        const Package *own = packages.get(kTranslationFontPackage);
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        for (const auto &[group, names] : kHudFonts) {
            std::vector<std::function<bool(uint32_t)>> fonts;
            for (const char *name : names) {
                const std::string exportName = std::string(name) + "_Import";
                const Package *package = engine;
                int index = -1;
                if (own)
                    index = own->findExport(exportName, "Font");
                if (index >= 0)
                    package = own;
                else
                    index = engine->findExport(exportName, "Font");
                Font font;
                if (index < 0 || readFont(packages, *package, index, font))
                    return Error::fail("No font " + exportName + " in " + (own ? "the pack or " : "") + "Engine.u");
                const FontLetters letters = fontLetters(packages, font);
                if (!letters.letters)
                    return Error::fail("The font " + exportName + " doesn't read");
                fonts.push_back(translationFontLetters(*this, letters.letters, made));
            }
            out[group] = drawnBy(std::move(fonts));
        }
        return Error::success();
    }

    // The HUD draws its text in capitals (Caps): a letter counts as its
    // capital, as the scripts get it, which each of the fonts has to draw.
    std::function<bool(uint32_t)> drawnBy(std::vector<std::function<bool(uint32_t)>> fonts) const {
        return [fonts = std::move(fonts), codePage = codePage()](uint32_t c) {
            if (c == ' ')
                return true;
            // As the scripts get it (a dash as '-'), then in capitals.
            const std::string written = text::toCodePage(text::utf8Of(c), codePage);
            const std::string drawn = text::toUpperLettersUtf8(
                codePage == text::CodePage::kUnicode ? gameTextUtf8(written) : gameText(written));
            for (size_t i = 0; i < drawn.size();) {
                const uint32_t letter = text::nextUtf8(drawn, i);
                if (!std::all_of(fonts.begin(), fonts.end(), [&](const auto &f) { return f(letter); }))
                    return false;
            }
            return !drawn.empty();
        };
    }

    // Opening with nothing: a spoken line opening with '[' would be hidden
    // as a note (overlong).
    std::array<std::string_view, 2> madeUpMarks() const override { return {"", "]"}; }

    // A spoken line that begins with '[' is a note the game doesn't show.
    std::vector<TranslationOverflow> overlong(const Archive & /*files*/, const std::vector<TranslatableText> &text,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        for (const TranslatableText &line : text) {
            if (kindOf(line.key.file) != Kind::kDialogue)
                continue;
            const auto found = applied.find(line.key);
            if (found != applied.end() && found->second.starts_with('['))
                out.push_back({line.key, "begins with '[': a note, which the game doesn't show"});
        }
        return out;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
    // Its .int files and tables are Windows-1252, as the game's are; a
    // pack's in any other code page are written as UTF-8 (T24), which
    // Reluva reads by their mark (gameFileText).
    text::CodePage gameCodePage(text::CodePage pack) const override {
        return pack == text::CodePage::kWindows1252 ? pack : text::CodePage::kUnicode;
    }
};

} // namespace

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    static const auto kAdapter = std::make_shared<Adapter>();
    return kAdapter;
}

std::unique_ptr<Archive> textFiles(const GameFiles &files) {
    return std::make_unique<TextFiles>(files);
}

Error releaseFiles(const stdfs::path &gameDir, const std::vector<stdfs::path> &over, std::unique_ptr<Archive> &out) {
    std::vector<ContentFolderLayer> layers;
    for (const stdfs::path &folder : over) {
        std::error_code ec;
        if (!stdfs::is_directory(folder, ec))
            return Error::fail("No folder " + folder.string());
        layers.push_back({folder, {}});
    }
    out = textFiles(GameFiles(gameDir, std::move(layers)));
    return Error::success();
}

Error translateFiles(const GameFiles &files, const ContentSession *session, const stdfs::path &packFolder,
                     const stdfs::path &folder, std::vector<ContentFolderLayer> &layers,
                     std::vector<std::string> *log) {
    std::unique_ptr<Archive> translated = textFiles(files);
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
    // A profile with no translation: its files as they are.
    if (translated.get() == untranslated)
        return Error::success();
    std::error_code ec;
    stdfs::remove_all(folder, ec);
    stdfs::create_directories(folder, ec);
    if (ec)
        return Error::fail("Can't make " + folder.string() + ": " + ec.message());
    const std::unique_ptr<Archive> game = textFiles(files);
    std::vector<std::string> names = game->list();
    if (!game->has(kFontPackageFile))
        names.push_back(kFontPackageFile);
    bool any = false;
    for (const std::string &name : names) {
        if (kindOf(name) == Kind::kNone && name != kFontPackageFile)
            continue;
        std::vector<uint8_t> bytes;
        std::vector<uint8_t> original;
        if (translated->read(name, bytes))
            continue;
        if (!game->read(name, original) && original == bytes)
            continue;
        // In the folder the game reads it from, its own spelling.
        std::string place = name;
        if (place.starts_with("system/"))
            place.replace(0, 6, "System");
        else if (place.starts_with("textures/"))
            place.replace(0, 8, "Textures");
        const stdfs::path to = folder / stdfs::path(place);
        stdfs::create_directories(to.parent_path(), ec);
        std::ofstream file(to, std::ios::binary);
        file.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        if (!file)
            return Error::fail("Can't write " + to.string());
        any = true;
    }
    // The pack's TrueType font, which the canvas makes the letters the
    // game's fonts lack of (ScriptLevel::builtLetter); checked as a font first.
    std::shared_ptr<ttf::Font> made;
    if (lettering.adapter)
        if (Error e = lettersFont(*lettering.adapter, made))
            return e;
    if (made) {
        std::vector<uint8_t> bytes;
        if (Error e = lettering.adapter->pack()->read(std::string(kPackLettersFont), bytes))
            return e;
        const stdfs::path to = folder / kLettersFontFile;
        stdfs::create_directories(to.parent_path(), ec);
        std::ofstream file(to, std::ios::binary);
        file.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        if (!file)
            return Error::fail("Can't write " + to.string());
        any = true;
    }
    if (any)
        layers.push_back({folder, {}});
    return Error::success();
}

} // namespace reluva::unreal
