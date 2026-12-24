// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's awe translation-export and translation-check: a
// translator's pack for an AWE game's text (T4), written from the game's
// own tables and checked against them, its fonts and its boxes
// (docs/common/translation.md).

#include "common/mod_directory_archive.h"
#include "devtools/tool.h"
#include "engines/awe/content.h"
#include "engines/awe/games.h"
#include "engines/awe/translation.h"
#include "engines/awe/ui/game_text.h"
#include "engines/registry.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>

using namespace reluva;
using namespace reluva::awe;

namespace {

namespace stdfs = std::filesystem;

// The game in `folder` and its files as the release has them, with the
// folders `over` them (an add-on's files, as its official layer has them).
bool openGame(const stdfs::path &folder, const GameInfo *&game, std::unique_ptr<Archive> &files,
              const std::vector<stdfs::path> &over = {}) {
    const MetaEngine *meta = findEngine("awe");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    game = found.empty() ? nullptr : findGame(found[0].gameId);
    if (!game) {
        std::fprintf(stderr, "No AWE game in %s\n", folder.string().c_str());
        return false;
    }
    if (!showsTranslations(game->id)) {
        std::fprintf(stderr, "%s can't show a translation yet\n", game->title);
        return false;
    }
    if (Error e = openFilesUnder(game, folder, over, files)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return false;
    }
    std::printf("game: %s %s\n", found[0].gameId.c_str(), found[0].description.c_str());
    return true;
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
        tables |= normalizeArchiveName(name).ends_with(kTranslationTableSuffix);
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
    bool madeUp = false;
    std::vector<std::string> args;
    for (int i = 2; i < argc; i++) {
        if (std::strcmp(argv[i], "-language") == 0 && i + 1 < argc)
            language = argv[++i];
        else if (std::strcmp(argv[i], "-made-up") == 0)
            madeUp = true;
        else
            args.push_back(argv[i]);
    }
    if (args.size() != 2) {
        std::fputs(
            "usage: reluva-tool awe translation-export <game folder> <pack folder> [-language <tag>] [-made-up]\n",
            stderr);
        return 2;
    }
    const stdfs::path folder = args[1];
    const GameInfo *game = nullptr;
    std::unique_ptr<Archive> files;
    if (!openGame(args[0], game, files))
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
    const auto text = translatableText(*files);
    auto lines = exportTranslation(text, pack);
    size_t filled = 0;
    if (madeUp)
        for (TranslationLine &line : lines)
            if (line.translation.empty()) {
                line.translation = madeUpTranslation(line.english);
                filled++;
            }
    std::map<std::string, std::vector<TranslationLine>> tables;
    for (const auto &line : lines)
        tables[line.table].push_back(line);
    stdfs::create_directories(folder, ec);
    for (const auto &[name, rows] : tables)
        if (!writeText(folder / name, formatTranslationTable(rows))) {
            std::fprintf(stderr, "Can't write %s\n", (folder / name).string().c_str());
            return 1;
        }
    if (!manifest &&
        !writeText(folder / "reluva.mod.ini", "[mod]\nschema = 1\nid = " + std::string(game->id) + "-" + lowered +
                                                  "\nname = " + game->title + " (" + lowered +
                                                  ")\nversion = 1\ntype = translation\n\n[compatibility]\n"
                                                  "engine = awe\ngame = " +
                                                  game->id + "\n\n[translation]\nlanguage = " + lowered + "\n")) {
        std::fputs("Can't write the pack's reluva.mod.ini\n", stderr);
        return 1;
    }
    std::printf("translation: %zu lines in %zu tables, %zu of them new\n", lines.size(), tables.size(),
                lines.size() - pack.size());
    if (madeUp)
        std::printf("made up: %zu lines\n", filled);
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
    std::vector<stdfs::path> over;
    std::vector<std::string> args;
    for (int i = 2; i < argc; i++) {
        if (std::strcmp(argv[i], "-list") == 0)
            all = true;
        else if (std::strcmp(argv[i], "-over") == 0 && i + 1 < argc)
            over.emplace_back(argv[++i]);
        else
            args.push_back(argv[i]);
    }
    if (args.size() != 2) {
        std::fputs("usage: reluva-tool awe translation-check <game folder> <pack folder> [-over <folder>]... [-list]\n",
                   stderr);
        return 2;
    }
    const GameInfo *game = nullptr;
    std::unique_ptr<Archive> files;
    if (!openGame(args[0], game, files, over))
        return 1;
    TranslationPack read;
    if (!readPack(args[1], true, read))
        return 1;
    const std::vector<TranslationLine> &pack = read.lines;
    for (const std::string &font : packFonts(*read.files, *files))
        std::printf("font: the pack's %s in place of the game's\n", font.c_str());
    files = translatedFiles(std::move(files), {}, read.files);
    GameFonts fonts;
    if (Error e = fonts.load(*files))
        std::printf("fonts: %s; letters and lengths not checked\n", e.message.c_str());
    const auto text = translatableText(*files);
    const TranslationCheck check = checkTranslation(pack, text, translationFonts(fonts));
    // Drawn, but in Arial: its letters beside the font's own may not look right.
    const TranslationCheck own = checkTranslation(pack, text, translationFonts(fonts, false));
    const auto overflow = overlongTranslations(text, check.applied, translationMeasure(fonts, game->dialogue.wrap));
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
    std::map<TranslationKey, std::u32string> undrawn(check.missingLetters.begin(), check.missingLetters.end());
    for (const auto &[key, letters] : own.missingLetters) {
        std::string shown;
        const auto it = undrawn.find(key);
        for (char32_t c : letters)
            if (it == undrawn.end() || it->second.find(c) == std::u32string::npos)
                shown += utf8(c);
        if (!shown.empty())
            items.push_back(describe(key) + ": " + shown);
    }
    list("letters drawn in Arial, as their font lacks them (not a problem)", items, all);
    items.clear();
    for (const auto &line : overflow)
        items.push_back(describe(line.key) + ": " + line.detail);
    list("too long for where it's drawn", items, all);
    const size_t problems =
        check.outOfDate.size() + check.unknown.size() + check.missingLetters.size() + overflow.size();
    std::printf("translation check: %zu problem(s)\n", problems);
    return problems ? 1 : 0;
}

const tool::Commands
    kCommands("awe",
              {
                  {"translation-export", "<game folder> <pack folder> [-language <tag>] [-made-up]",
                   "a translation pack's tables written from the game's text: every line with its English and no "
                   "translation, or a pack brought up to the game, its lines kept and the game's new ones added; a new "
                   "pack's reluva.mod.ini written for the language. -made-up fills each untranslated line with a "
                   "made-up translation, its letters accented and a third longer, for trying the game with one",
                   cmdTranslationExport},
                  {"translation-check", "<game folder> <pack folder> [-over <folder>]... [-list]",
                   "a translation pack held up to the game: how much is translated, and what is untranslated, out of "
                   "date, not the game's, in letters its font lacks, or too long for the dialogue box or an exit's "
                   "label. -over lays a folder of files over the game's, as an add-on's official layer (a patch)",
                   cmdTranslationCheck},
              });

} // namespace
