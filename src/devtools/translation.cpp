// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's translation-export and translation-check: a translator's
// pack for a game's text (T4, shared by every engine in T8), written from
// the game's own files and checked against them, its fonts and where it's
// drawn (docs/common/translation.md).

#include "common/archive.h"
#include "common/mod_directory_archive.h"
#include "common/subtitles.h"
#include "common/translation_files.h"
#include "devtools/tool.h"
#include "engines/engine.h"
#include "engines/registry.h"
#include "graphics/bitmap_letters.h"
#include "graphics/made_letters.h"
#include "graphics/subtitle_overlay.h"
#include "graphics/truetype.h"
#include "image/image.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <memory>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

// The game in `folder`, as the first engine that can show it a
// translation finds it, and its files as the release has them, with the
// folders `over` them (an add-on's files, as its official layer has them).
struct Game {
    GameTarget target;
    std::string title;
    std::unique_ptr<Archive> files;
    std::shared_ptr<const TranslationAdapter> adapter;
};

// The game in `folder`: the first that can be translated, or the one
// `gameId` names where a folder has more than one (Clue's CD, US and UK).
bool openGame(const stdfs::path &folder, const std::string &gameId, Game &out,
              const std::vector<stdfs::path> &over = {}) {
    auto found = detectGames(folder);
    if (!gameId.empty())
        std::erase_if(found, [&](const DetectedGame &g) { return g.gameId != gameId; });
    if (found.empty()) {
        std::fprintf(stderr, "No game%s in %s\n", gameId.empty() ? "" : (" " + gameId).c_str(),
                     folder.string().c_str());
        return false;
    }
    std::string refused;
    for (const DetectedGame &detected : found) {
        const MetaEngine *meta = findEngine(detected.engineId);
        if (!meta)
            continue;
        Game game;
        game.target.engineId = detected.engineId;
        game.target.gameId = detected.gameId;
        game.target.description = detected.description;
        game.target.path = folder;
        if (Error e = meta->translationFiles(game.target, over, game.files, game.adapter)) {
            if (refused.empty())
                refused = e.message;
            continue;
        }
        game.title = meta->titleInfo(detected.gameId, folder).name;
        if (game.title.empty())
            game.title = detected.description;
        std::printf("game: %s %s\n", detected.gameId.c_str(), detected.description.c_str());
        out = std::move(game);
        return true;
    }
    std::fprintf(stderr, "%s: %s\n", found[0].description.c_str(), refused.c_str());
    return false;
}

// The pack, with no lines if it has no tables yet.
bool readPack(const stdfs::path &folder, bool mustExist, TranslationPack &out) {
    out = {};
    std::error_code ec;
    if (!stdfs::is_directory(folder, ec)) {
        if (mustExist)
            std::fprintf(stderr, "No translation in %s\n", folder.string().c_str());
        return !mustExist;
    }
    ModDirectoryArchive pack;
    if (Error e = pack.open(folder)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return false;
    }
    bool tables = false;
    for (const std::string &name : pack.list())
        tables |= normalizeArchiveName(name).ends_with(kTranslationTableSuffix); // subtitles.tsv too
    if (!tables && !mustExist)
        return true;
    if (Error e = readTranslationFolder(folder, out)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return false;
    }
    return true;
}

bool writeText(const stdfs::path &path, const std::string &text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
    return bool(out.flush());
}

int cmdTranslationExport(int argc, char **argv) {
    std::string language;
    std::string gameId;
    bool madeUp = false;
    bool spokenOnly = false;
    std::vector<std::string> args;
    for (int i = 2; i < argc; i++) {
        if (std::strcmp(argv[i], "-language") == 0 && i + 1 < argc)
            language = argv[++i];
        else if (std::strcmp(argv[i], "-made-up") == 0)
            madeUp = true;
        else if (std::strcmp(argv[i], "-spoken-only") == 0)
            spokenOnly = true;
        else if (std::strcmp(argv[i], "-game") == 0 && i + 1 < argc)
            gameId = argv[++i];
        else
            args.push_back(argv[i]);
    }
    if (args.size() != 2) {
        std::fputs("usage: reluva-tool translation-export <game folder> <pack folder> [-language <tag>] [-made-up]\n"
                   "       [-spoken-only] [-game <id>]\n",
                   stderr);
        return 2;
    }
    const stdfs::path folder = args[1];
    Game game;
    if (!openGame(args[0], gameId, game))
        return 1;
    TranslationPack read;
    if (!readPack(folder, false, read))
        return 1;
    const std::vector<TranslationLine> &pack = read.lines;
    std::error_code ec;
    const bool manifest = stdfs::exists(folder / "reluva.mod.ini", ec);
    std::string lowered = language;
    for (char &c : lowered)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    if (!manifest && !validTranslationLanguage(lowered)) {
        std::fputs("A new pack needs its language: -language fr, pt-br...\n", stderr);
        return 2;
    }
    // Made-up letters in the pack's script: its manifest's language, else the one it's made for.
    const std::string packLanguage = read.language.empty() ? lowered : read.language;
    const std::vector<SubtitleLine> spoken = game.adapter->subtitles(*game.files);
    if (spokenOnly && spoken.empty()) {
        std::fprintf(stderr, "Reluva doesn't know %s's spoken lines: no subtitles to write\n", game.title.c_str());
        return 1;
    }
    // An English pack of a game's spoken lines alone needs none of its text, and a pack's
    // tables are left as they are.
    std::vector<TranslationLine> lines;
    size_t filled = 0;
    std::map<std::string, std::vector<TranslationLine>> tables;
    stdfs::create_directories(folder, ec);
    if (!spokenOnly) {
        lines = exportTranslation(*game.adapter, game.adapter->text(*game.files), pack);
        if (madeUp)
            for (TranslationLine &line : lines)
                if (line.translation.empty()) {
                    line.translation = madeUpTranslation(line.english, packLanguage, game.adapter->madeUpMarks());
                    filled++;
                }
        for (const auto &line : lines)
            tables[line.table].push_back(line);
        for (const auto &[name, rows] : tables)
            if (!writeText(folder / name, formatTranslationTable(rows))) {
                std::fprintf(stderr, "Can't write %s\n", (folder / name).string().c_str());
                return 1;
            }
    }
    // The spoken lines, where the engine knows them: a pack's own kept as they are.
    std::vector<SubtitleLine> packSpoken;
    if (!spoken.empty()) {
        if (read.files)
            if (Error e = readSubtitles(*read.files, packSpoken)) {
                std::fprintf(stderr, "%s\n", e.message.c_str());
                return 1;
            }
        std::vector<SubtitleLine> said = exportSubtitles(spoken, packSpoken);
        size_t madeUpSaid = 0;
        size_t places = 0;
        for (SubtitleLine &line : said) {
            // Where no words are on file, the sound's name stands in: never anyone's words.
            if (madeUp && line.translation.empty()) {
                line.translation = madeUpTranslation(line.english.empty() ? "Test: " + line.sound : line.english,
                                                     packLanguage, game.adapter->madeUpMarks());
                madeUpSaid++;
            }
            places += line.text().empty();
        }
        if (!writeText(folder / kSubtitleTable, formatSubtitleTable(said))) {
            std::fprintf(stderr, "Can't write %s\n", (folder / kSubtitleTable).string().c_str());
            return 1;
        }
        std::printf("subtitles: %zu spoken lines, %zu of them new\n", said.size(), said.size() - packSpoken.size());
        if (places)
            std::printf("subtitles: %zu sounds with no words on file, left for a person who listened to write\n",
                        places);
        if (madeUp)
            std::printf("made up: %zu spoken lines\n", madeUpSaid);
    }
    if (!manifest && !writeText(folder / "reluva.mod.ini", "[mod]\nschema = 1\nid = " + game.target.gameId + "-" +
                                                               lowered + "\nname = " + game.title + " (" + lowered +
                                                               ")\nversion = 1\ntype = translation\n\n[compatibility]\n"
                                                               "engine = " +
                                                               game.target.engineId + "\ngame = " + game.target.gameId +
                                                               "\n\n[translation]\nlanguage = " + lowered + "\n")) {
        std::fputs("Can't write the pack's reluva.mod.ini\n", stderr);
        return 1;
    }
    if (!spokenOnly) {
        std::printf("translation: %zu lines in %zu tables, %zu of them new\n", lines.size(), tables.size(),
                    lines.size() - pack.size());
        if (madeUp)
            std::printf("made up: %zu lines, in %s letters\n", filled, translationLettersName(packLanguage));
    }
    return 0;
}

void list(const char *what, const std::vector<std::string> &items, bool all) {
    std::printf("%s: %zu\n", what, items.size());
    const size_t shown = all ? items.size() : std::min<size_t>(items.size(), 10);
    for (size_t i = 0; i < shown; i++)
        std::printf("  %s\n", items[i].c_str());
    if (shown < items.size())
        std::printf("  ... and %zu more (-list shows them all)\n", items.size() - shown);
}

std::string describe(const TranslationKey &key) {
    return key.file + ": " + key.key + (key.column.empty() ? "" : " (" + key.column + ")");
}

std::string utf8(char32_t c) {
    std::string out;
    if (c < 0x80) {
        out += char(c);
    } else if (c < 0x800) {
        out += char(0xc0 | (c >> 6));
        out += char(0x80 | (c & 0x3f));
    } else if (c < 0x10000) {
        out += char(0xe0 | (c >> 12));
        out += char(0x80 | ((c >> 6) & 0x3f));
        out += char(0x80 | (c & 0x3f));
    } else {
        out += char(0xf0 | (c >> 18));
        out += char(0x80 | ((c >> 12) & 0x3f));
        out += char(0x80 | ((c >> 6) & 0x3f));
        out += char(0x80 | (c & 0x3f));
    }
    return out;
}

int cmdTranslationCheck(int argc, char **argv) {
    bool all = false;
    std::string gameId;
    std::vector<stdfs::path> over;
    std::vector<std::string> args;
    for (int i = 2; i < argc; i++) {
        if (std::strcmp(argv[i], "-list") == 0)
            all = true;
        else if (std::strcmp(argv[i], "-over") == 0 && i + 1 < argc)
            over.emplace_back(argv[++i]);
        else if (std::strcmp(argv[i], "-game") == 0 && i + 1 < argc)
            gameId = argv[++i];
        else
            args.push_back(argv[i]);
    }
    if (args.size() != 2) {
        std::fputs("usage: reluva-tool translation-check <game folder> <pack folder> [-over <folder>]... [-list]\n"
                   "       [-game <id>]\n",
                   stderr);
        return 2;
    }
    Game game;
    if (!openGame(args[0], gameId, game, over))
        return 1;
    TranslationPack read;
    if (!readPack(args[1], true, read))
        return 1;
    const std::vector<TranslationLine> &pack = read.lines;
    const auto adapter = game.adapter->forPack(read, *game.files);
    if (adapter->packCodePage() != text::CodePage::kWindows1252)
        std::printf("script: %s, given to the game in %s\n", translationLettersName(read.language),
                    text::codePageName(adapter->codePage()));
    for (const std::string &file : adapter->packFiles(*read.files, *game.files))
        std::printf("font: the pack's %s in place of the game's\n", file.c_str());
    const auto files = translatedFiles(std::move(game.files), adapter, {}, read.files);
    TranslationFonts fonts;
    TranslationFonts own;
    if (Error e = adapter->letters(*files, true, fonts))
        std::printf("fonts: %s; letters and lengths not checked\n", e.message.c_str());
    else
        (void)adapter->letters(*files, false, own);
    const auto text = adapter->text(*files);
    // A letter the code page hasn't got is missing whatever the font: it's shown as ?.
    const TranslationCheck check = checkTranslation(pack, text, fonts, adapter->codePage());
    // Drawn, but from another font: its letters beside the font's own may not look right.
    const TranslationCheck borrowed = checkTranslation(pack, text, own, adapter->codePage());
    const auto overflow = adapter->overlong(*files, text, check.applied);
    std::printf("translated: %zu of the game's %zu lines\n", check.applied.size(), text.size());
    std::vector<std::string> items;
    for (const auto &key : check.untranslated)
        items.push_back(describe(key));
    list("untranslated", items, all);
    items.clear();
    for (const auto &key : check.outOfDate)
        items.push_back(describe(key));
    list("out of date (the game's English changed)", items, all);
    items.clear();
    for (const auto &key : check.unknown)
        items.push_back(describe(key));
    list("not the game's text", items, all);
    items.clear();
    for (const auto &[key, letters] : check.missingLetters) {
        std::string shown;
        for (char32_t c : letters)
            shown += utf8(c);
        items.push_back(describe(key) + ": " + shown);
    }
    list("letters its font can't draw", items, all);
    items.clear();
    // The pack's font.ttf, where the code page has them. Every game makes
    // letters of it, counted above: one it has that's still missing found
    // no place in the game's fonts (Elite Force's pictures full).
    std::shared_ptr<ttf::Font> lettersFont;
    if (Error e = packLettersFont(*read.files, lettersFont))
        std::printf("%s\n", e.message.c_str());
    else if (lettersFont && !check.missingLetters.empty()) {
        size_t made = 0;
        for (const auto &[key, letters] : check.missingLetters) {
            std::string shown;
            for (char32_t c : letters)
                if (!text::codePageHas(adapter->codePage(), c) || !lettersFont->hasLetter(c))
                    shown += utf8(c);
            if (shown.empty())
                made++;
            else
                items.push_back(describe(key) + ": " + shown);
        }
        if (made > 0)
            std::printf("of those, with every letter in the pack's %s, yet not made into the game's fonts: %zu\n",
                        std::string(kPackLettersFont).c_str(), made);
        list(("letters neither its font nor the pack's " + std::string(kPackLettersFont) + " has").c_str(), items, all);
        items.clear();
    }
    std::map<TranslationKey, std::u32string> undrawn(check.missingLetters.begin(), check.missingLetters.end());
    for (const auto &[key, letters] : borrowed.missingLetters) {
        std::string shown;
        const auto it = undrawn.find(key);
        for (char32_t c : letters)
            if (it == undrawn.end() || it->second.find(c) == std::u32string::npos)
                shown += utf8(c);
        if (!shown.empty())
            items.push_back(describe(key) + ": " + shown);
    }
    if (const std::string from = game.adapter->borrowedFrom(); !from.empty())
        list(("letters drawn in " + from + ", as their font lacks them (not a problem)").c_str(), items, all);
    items.clear();
    for (const auto &line : overflow)
        items.push_back(describe(line.key) + ": " + line.detail);
    list("too long for where it's drawn", items, all);
    for (const std::string &line : game.adapter->typing())
        std::printf("typed: %s\n", line.c_str());
    // The spoken lines, shown over the game in the subtitles' font.
    size_t spokenProblems = 0;
    std::vector<SubtitleLine> packSpoken;
    if (Error e = readSubtitles(*read.files, packSpoken)) {
        std::printf("subtitles: %s\n", e.message.c_str());
        spokenProblems++;
    }
    const std::vector<SubtitleLine> spoken = game.adapter->subtitles(*files);
    if (!spoken.empty() || !packSpoken.empty()) {
        if (spoken.empty()) {
            std::printf("subtitles: %zu lines; the game's own aren't known, so not held up to them\n",
                        packSpoken.size());
        } else {
            const SubtitleCheck said = checkSubtitles(packSpoken, spoken);
            size_t onFile = 0;
            size_t notOnFile = 0;
            size_t shownByGame = 0;
            for (const SubtitleLine &line : spoken) {
                shownByGame += line.shownByGame;
                onFile += !line.shownByGame && !line.english.empty();
                notOnFile += !line.shownByGame && line.english.empty();
            }
            if (onFile) {
                std::printf("subtitles: %zu of the game's %zu spoken lines translated\n", said.translated, onFile);
                list("subtitles untranslated", said.untranslated, all);
                list("subtitles out of date (the game's English changed)", said.outOfDate, all);
                list("subtitles not the game's lines (another span of a sound it has a line for)", said.unknown, all);
            }
            if (notOnFile) {
                std::printf("subtitles: %zu of the game's %zu sounds with no words on file written\n", said.written,
                            notOnFile);
                list("subtitles not written", said.unwritten, all);
                list("subtitles in English only (as an English pack's all are)", said.englishOnly, all);
                list("subtitles from after their sound's end (never shown)", said.pastEnd, all);
            }
            if (shownByGame)
                list("subtitles for words the game shows itself (never shown)", said.shownByGame, all);
            list("subtitles for sounds not the game's lines (shown as they are, where the game plays them)", said.added,
                 all);
            spokenProblems +=
                said.outOfDate.size() + said.unknown.size() + said.pastEnd.size() + said.shownByGame.size();
        }
        std::vector<std::pair<std::string, std::u32string>> lacking;
        std::string fontName;
        const std::vector<SubtitleLine> shown = spoken.empty() ? packSpoken : shownSubtitleLines(spoken, packSpoken);
        if (Error e = subtitleLettersLacking(read.files.get(), shown, true, lacking, fontName)) {
            std::printf("subtitles' font: %s; letters not checked\n", e.message.c_str());
        } else {
            std::printf("subtitles' font: %s\n", fontName.c_str());
            items.clear();
            for (const auto &[name, letters] : lacking) {
                std::string text;
                for (char32_t c : letters)
                    text += utf8(c);
                items.push_back(name + ": " + text);
            }
            list("subtitles with letters their font can't draw", items, all);
            spokenProblems += lacking.size();
            // The overlay pages a line two rows a time, so only a word it can't break is lost.
            std::vector<std::pair<std::string, int>> wide;
            int room = 0;
            if (!subtitlesTooWide(read.files.get(), shown, true, wide, room)) {
                items.clear();
                for (const auto &[name, width] : wide)
                    items.push_back(name + ": a row " + std::to_string(width) + " pixels wide, past the " +
                                    std::to_string(room) + " the band wraps to at 640 by 480");
                list("subtitles with a word too wide for the band", items, all);
                spokenProblems += wide.size();
            }
        }
    }
    const size_t problems =
        check.outOfDate.size() + check.unknown.size() + check.missingLetters.size() + overflow.size() + spokenProblems;
    std::printf("translation check: %zu problem(s)\n", problems);
    return problems ? 1 : 0;
}

// A script's letters, capitals then small ones, for a sheet of made letters.
std::u32string alphabet(TranslationScript script, bool capitals) {
    std::u32string out;
    switch (script) {
    case TranslationScript::kCyrillic:
        for (char32_t c = 0x410; c < 0x430; c++)
            out += capitals ? c : char32_t(c + 0x20);
        out += capitals ? U"ЁЂЃЄЅІЇЈЉЊЋЌЎЏҐ" : U"ёђѓєѕіїјљњћќўџґ";
        break;
    case TranslationScript::kGreek:
        for (char32_t c = 0x391; c <= 0x3a9; c++)
            if (c != 0x3a2)
                out += capitals ? c : char32_t(c + 0x20);
        out += capitals ? U"ΆΈΉΊΌΎΏΪΫ" : U"άέήίόύώϊϋΐΰς";
        break;
    case TranslationScript::kLatin:
        // Latin Extended-A's pairs, which aren't all a capital at an even code point.
        for (char32_t c = 0x100; c < 0x180; c++)
            if (const auto small = char32_t(text::toLowerLetter(c)); small != c && small >= 0x100)
                out += capitals ? c : small;
        break;
    }
    return out;
}

// Glyphs side by side into `img` from (x, y), each pixel its value's colour.
int drawGlyphs(image::Image &img, int x, int y, const std::vector<const BitmapGlyph *> &glyphs, uint8_t clear,
               const std::vector<std::array<uint8_t, 4>> &colours) {
    for (const BitmapGlyph *g : glyphs) {
        if (!g) {
            x += 4;
            continue;
        }
        for (int r = 0; r < g->height; r++)
            for (int c = 0; c < g->width; c++) {
                const uint8_t v = g->pixels[size_t(r) * size_t(g->width) + size_t(c)];
                if (v == clear || x + c >= img.w || y + r >= img.h)
                    continue;
                uint8_t *p = img.pixel(x + c, y + r);
                // A font without colours of its own: each value a grey from
                // 96 up, so that a low one is seen.
                const auto grey = uint8_t(96 + v * 159 / 255);
                const std::array<uint8_t, 4> rgba =
                    v < colours.size() ? colours[v] : std::array<uint8_t, 4>{grey, grey, grey, 255};
                p[0] = rgba[0], p[1] = rgba[1], p[2] = rgba[2], p[3] = 255;
            }
        x += g->width;
    }
    return x;
}

int cmdTranslationFonts(int argc, char **argv) {
    std::string gameId;
    std::vector<std::string> args;
    for (int i = 2; i < argc; i++) {
        if (std::strcmp(argv[i], "-game") == 0 && i + 1 < argc)
            gameId = argv[++i];
        else
            args.push_back(argv[i]);
    }
    if (args.size() < 2 || args.size() > 3) {
        std::fputs("usage: reluva-tool translation-fonts <game folder> <pack folder> [picture folder] [-game <id>]\n",
                   stderr);
        return 2;
    }
    Game game;
    if (!openGame(args[0], gameId, game))
        return 1;
    TranslationPack read;
    if (!readPack(args[1], true, read))
        return 1;
    const auto adapter = game.adapter->forPack(read, *game.files);
    const auto files = translatedFiles(std::move(game.files), adapter, {}, read.files);
    TranslationBitmapFonts fonts;
    if (Error e = adapter->bitmapFonts(*files, fonts)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    if (fonts.empty()) {
        std::printf("%s: no bitmap fonts known to Reluva\n", game.title.c_str());
        return 0;
    }
    std::shared_ptr<ttf::Font> ttf;
    if (Error e = packLettersFont(*read.files, ttf)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    if (!ttf)
        std::printf("the pack has no %s: only the fonts' measures\n", std::string(kPackLettersFont).c_str());
    const std::u32string capitals = alphabet(adapter->script(), true);
    const std::u32string smallLetters = alphabet(adapter->script(), false);
    int failed = 0;
    for (const auto &[name, font] : fonts) {
        const auto own = [letters = font.letters](uint32_t c) { return letters->glyph(c); };
        const auto measure = measureBitmapFont(own, font.letters->clear());
        if (!measure) {
            std::printf("%s: no H to measure\n", name.c_str());
            failed++;
            continue;
        }
        std::string inks;
        for (const uint8_t v : std::set<uint8_t>(measure->ink.begin(), measure->ink.end()))
            inks += (inks.empty() ? "" : " ") + std::to_string(v);
        std::printf("%s: %d rows, capitals %d to row %d, %d clear before a letter and %d after, ink %s%s\n",
                    name.c_str(), measure->height, measure->capitals, measure->baseline, measure->left,
                    measure->spacing, inks.c_str(), measure->outlined ? ", outlined" : "");
        if (!ttf)
            continue;
        const MadeLetters made(ttf, *measure);
        std::vector<const BitmapGlyph *> ownSample;
        for (const char c : std::string_view("Test HHxx 0123"))
            ownSample.push_back(own(uint32_t(c)));
        std::vector<const BitmapGlyph *> madeCapitals;
        std::vector<const BitmapGlyph *> madeSmall;
        std::string lacking;
        for (const char32_t c : capitals) {
            madeCapitals.push_back(made.glyph(c));
            if (!madeCapitals.back())
                lacking += utf8(c);
        }
        for (const char32_t c : smallLetters) {
            madeSmall.push_back(made.glyph(c));
            if (!madeSmall.back())
                lacking += utf8(c);
        }
        std::printf("  made of the pack's %s at %.2f pixels%s%s\n", std::string(kPackLettersFont).c_str(),
                    double(made.size()), lacking.empty() ? "" : "; it can't make ", lacking.c_str());
        if (args.size() < 3)
            continue;
        image::Image img;
        img.w = 4;
        for (const auto *row : {&ownSample, &madeCapitals, &madeSmall}) {
            int w = 8;
            for (const BitmapGlyph *g : *row)
                w += g ? g->width : 4;
            img.w = std::max(img.w, w);
        }
        const int gap = 2;
        img.h = 3 * (measure->height + gap) + gap;
        img.rgba.assign(size_t(img.w) * size_t(img.h) * 4, 0);
        for (size_t p = 3; p < img.rgba.size(); p += 4)
            img.rgba[p] = 255;
        drawGlyphs(img, 4, gap, ownSample, measure->clear, font.colours);
        drawGlyphs(img, 4, gap + measure->height + gap, madeCapitals, measure->clear, font.colours);
        drawGlyphs(img, 4, gap + 2 * (measure->height + gap), madeSmall, measure->clear, font.colours);
        std::string file = name;
        for (char &c : file)
            if (!std::isalnum(uint8_t(c)) && c != '-' && c != '_')
                c = '_';
        const stdfs::path out = stdfs::path(args[2]) / (file + ".png");
        std::error_code ec;
        stdfs::create_directories(args[2], ec);
        const std::vector<uint8_t> png = image::encodePng(img);
        std::ofstream(out, std::ios::binary)
            .write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
        std::printf("  %s\n", out.string().c_str());
    }
    return failed ? 1 : 0;
}

const tool::Commands kCommands(
    "",
    {
        {"translation-export", "<game folder> <pack folder> [-language <tag>] [-made-up] [-spoken-only] [-game <id>]",
         "a translation pack's tables written from the game's text: every line with its English and no "
         "translation, or a pack brought up to the game, its lines kept and the game's new ones added; its "
         "subtitles.tsv so too, where the engine knows the game's spoken lines (a sound whose words aren't on "
         "file given a place with none, for a person who listened to write them); a new "
         "pack's reluva.mod.ini written for the language. -made-up fills each untranslated line with a "
         "made-up translation, its letters accented, or Cyrillic or Greek ones for a pack in that script "
         "(-language qps-cyrl, qps-grek), and a third longer, for trying the game with one (a sound "
         "with no words on file its name). -spoken-only writes the subtitles alone, a pack's tables left as they "
         "are, as for an English pack of words that aren't on file (-language en). -game "
         "names the game where the folder has more than one (clue-uk on Clue's CD)",
         cmdTranslationExport},
        {"translation-check", "<game folder> <pack folder> [-over <folder>]... [-list] [-game <id>]",
         "a translation pack held up to the game: how much is translated, and what is untranslated, out of "
         "date, not the game's, in letters its font lacks (those a game makes of the pack's font.ttf drawn), or too long for "
         "where it's drawn, and, for a game that doesn't make them yet, which of the missing letters font.ttf has; its subtitles so too, in the subtitles' font. -over lays a folder of files over the game's, as an add-on's official layer (a patch); -game "
         "names the game, as translation-export's does",
         cmdTranslationCheck},
        {"translation-fonts", "<game folder> <pack folder> [picture folder] [-game <id>]",
         "the game's bitmap fonts, as a pack over it has them, measured: their height, where their capitals "
         "stand, their margins and colours; and with the pack's font.ttf, the letters of the pack's script "
         "made of it to each font's measure, as the letters the fonts lack are. With a picture folder, "
         "a picture of each: its own letters, then the made capitals and small letters",
         cmdTranslationFonts},
    });

} // namespace
