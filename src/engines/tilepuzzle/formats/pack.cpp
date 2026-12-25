// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/formats/pack.h"

#include "common/fs.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/formats/text_file.h"

#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <iterator>
#include <set>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

constexpr std::string_view kFirstLine = "tilepuzzle pack 1";
// Looking for a file takes a moment, and a list may name very many.
constexpr size_t kMostLookedFor = 1000;
constexpr size_t kMostMissing = 100;

// The words for what a chapter needs, and what's said of one and of several.
struct NeedsWord {
    int Winnings::*of;
    std::string_view word;
    const char *one;
    const char *more;
};
constexpr NeedsWord kNeeds[] = {{&Winnings::levels, "levels", " level beaten", " levels beaten"},
                                {&Winnings::medals, "medals", " medal", " medals"},
                                {&Winnings::silver, "silver", " silver medal", " silver medals"},
                                {&Winnings::gold, "gold", " gold medal", " gold medals"}};

const NeedsWord &wordFor(const Needs &needs) {
    return *std::find_if(std::begin(kNeeds), std::end(kNeeds), [&](const NeedsWord &w) { return w.of == needs.of; });
}

// The list alone, its levels not read yet.
Error parseList(std::string_view text, Pack &out) {
    // The levels' files, whatever the case: two of its lines can't both write one.
    std::set<std::string> listed;
    LineReader in(text);
    if (!in.next() || in.line() != kFirstLine)
        return in.fail("a game's list starts with \"" + std::string(kFirstLine) + "\"");
    while (in.next()) {
        std::string_view key;
        std::string_view value;
        if (!splitKey(in.line(), key, value))
            return in.fail("expected \"<name>: <value>\"");
        if (key == "title") {
            out.title = value;
        } else if (key == "author") {
            out.author = value;
        } else if (key == "level") {
            if (!staysInFolder(value))
                return in.fail("a level's file has to be in the game's folder");
            if (!listed.insert(fs::toLower(value)).second)
                return in.fail(std::string(value) + " is listed twice");
            out.levels.push_back({std::string(value), Level(), {}});
        } else if (key == "music") {
            if (!value.empty() && value != kNoMusic && !staysInFolder(value))
                return in.fail("a tune has to be in the game's folder");
            // Of what's above it.
            const bool heading = !out.chapters.empty() && out.chapters.back().first == out.levels.size();
            (heading ? out.chapters.back().music : out.levels.empty() ? out.music : out.levels.back().music) = value;
        } else if (key == "chapter") {
            Pack::Chapter chapter;
            chapter.title = value.empty() ? "Untitled" : value;
            chapter.first = out.levels.size();
            out.chapters.push_back(std::move(chapter));
        } else if (key == "needs") {
            if (out.chapters.empty() || out.chapters.back().first != out.levels.size())
                return in.fail("what a chapter needs goes under its title, before its levels");
            if (!parseNeeds(value, out.chapters.back().needs))
                return in.fail("a chapter needs a number of levels, medals, silver or gold");
        } else {
            return in.fail("unknown name \"" + std::string(key) + "\"");
        }
    }
    if (out.levels.empty())
        return in.fail("the game has no levels");
    if (out.title.empty())
        out.title = "Untitled";
    return Error::success();
}

Error withFile(const std::string &file, const Error &err) {
    return Error::fail(file + ": " + err.message);
}

// The first of those that says which tune; the last for silence, too.
std::string firstTune(std::initializer_list<std::string> tunes) {
    for (const std::string &tune : tunes)
        if (!tune.empty())
            return tune == kNoMusic ? std::string() : tune;
    return {};
}

} // namespace

void Winnings::add(Medal medal) {
    ++levels;
    medals += medal >= Medal::kBronze ? 1 : 0;
    silver += medal >= Medal::kSilver ? 1 : 0;
    gold += medal == Medal::kGold ? 1 : 0;
}

bool parseNeeds(std::string_view text, Needs &out) {
    const std::vector<std::string_view> words = splitWords(text);
    Needs needs;
    if (!words.empty()) {
        if (words.size() != 2 || !parseNumber(words[0], needs.count))
            return false;
        const auto *const word = std::find_if(std::begin(kNeeds), std::end(kNeeds), [&](const NeedsWord &w) {
            return w.word == words[1] || w.word == std::string(words[1]) + "s"; // "1 level"
        });
        if (word == std::end(kNeeds))
            return false;
        needs.of = word->of;
    }
    // One way to write nothing.
    out = needs.count > 0 ? needs : Needs();
    return true;
}

std::string writeNeeds(const Needs &needs) {
    return needs.count == 0 ? "" : std::to_string(needs.count) + " " + std::string(wordFor(needs).word);
}

std::string needsText(const Needs &needs) {
    return std::to_string(needs.count) + (needs.count == 1 ? wordFor(needs).one : wordFor(needs).more);
}

Error Pack::load(const std::filesystem::path &folder, Pack &out) {
    Pack pack;
    pack.folder = folder;
    std::string text;
    if (Error err = readTextFile(folder / kPackFile, text))
        return withFile(kPackFile, err);
    if (Error err = parseList(text, pack))
        return withFile(kPackFile, err);
    for (Entry &e : pack.levels) {
        if (Error err = readTextFile(pathOf(folder, e.file), text))
            return withFile(e.file, err);
        if (Error err = parseLevel(text, e.level))
            return withFile(e.file, err);
    }
    out = std::move(pack);
    return Error::success();
}

std::string Pack::readTitle(const std::filesystem::path &folder) {
    Pack pack;
    std::string text;
    if (readTextFile(folder / kPackFile, text) || parseList(text, pack))
        return {};
    return pack.title;
}

std::vector<std::string> Pack::missingFiles(const std::filesystem::path &folder) {
    Pack pack;
    std::string text;
    if (readTextFile(folder / kPackFile, text) || parseList(text, pack))
        return {};
    std::vector<std::string> missing;
    std::set<std::string> seen{"", kNoMusic};
    const auto need = [&](const std::string &file) {
        if (missing.size() < kMostMissing && seen.size() < kMostLookedFor && seen.insert(file).second &&
            !isThere(folder, file))
            missing.push_back(file);
    };
    need(pack.music);
    for (const Chapter &c : pack.chapters)
        need(c.music);
    for (const Entry &e : pack.levels)
        need(e.music);
    return missing;
}

std::optional<size_t> Pack::chapterOf(size_t level) const {
    // The last that starts there or before: those that start at the same level but for it have none.
    const auto after = std::upper_bound(chapters.begin(), chapters.end(), level,
                                        [](size_t at, const Chapter &chapter) { return at < chapter.first; });
    if (after == chapters.begin())
        return std::nullopt;
    return size_t(after - chapters.begin()) - 1;
}

size_t Pack::chapterEnd(size_t chapter) const {
    return chapter + 1 < chapters.size() ? chapters[chapter + 1].first : levels.size();
}

std::string Pack::titleTune() const {
    return firstTune({music});
}

std::string Pack::chapterTune(std::optional<size_t> chapter) const {
    return firstTune({chapter ? chapters[*chapter].music : "", music});
}

std::string Pack::levelTune(size_t index) const {
    const std::optional<size_t> chapter = chapterOf(index);
    return firstTune({levels[index].music, chapter ? chapters[*chapter].music : "", music});
}

Error Pack::saveList() const {
    std::string text(kFirstLine);
    const auto add = [&text](const char *name, const std::string &value) {
        text += "\n" + std::string(name) + ": " + value;
    };
    const auto addMusic = [&add](const std::string &file) {
        if (!file.empty())
            add("music", file);
    };
    add("title", title);
    add("author", author);
    addMusic(music);
    size_t chapter = 0;
    for (size_t i = 0; i <= levels.size(); ++i) {
        for (; chapter < chapters.size() && chapters[chapter].first == i; ++chapter) {
            add("chapter", chapters[chapter].title);
            if (chapters[chapter].needs.count > 0)
                add("needs", writeNeeds(chapters[chapter].needs));
            addMusic(chapters[chapter].music);
        }
        if (i < levels.size()) {
            add("level", levels[i].file);
            addMusic(levels[i].music);
        }
    }
    text += "\n";
    // A list that can't be read would shut the game, and its editor with it.
    Pack read;
    if (Error err = parseList(text, read))
        return withFile(kPackFile, err);
    const auto same = [](const Entry &a, const Entry &b) { return a.file == b.file && a.music == b.music; };
    const auto alike = [](const Chapter &a, const Chapter &b) {
        return a.first == b.first && a.music == b.music && a.needs == b.needs;
    };
    if (read.music != music ||
        !std::equal(levels.begin(), levels.end(), read.levels.begin(), read.levels.end(), same) ||
        !std::equal(chapters.begin(), chapters.end(), read.chapters.begin(), read.chapters.end(), alike))
        return Error::fail("a file has a name that a game's list can't hold");
    return writeTextFile(folder / kPackFile, text);
}

Error Pack::saveLevel(size_t index) const {
    return writeTextFile(pathOf(folder, levels[index].file), writeLevel(levels[index].level));
}

std::string Pack::freeFileName() const {
    for (int n = int(levels.size()) + 1;; ++n) {
        char name[40];
        std::snprintf(name, sizeof name, "levels/level-%02d.txt", n);
        std::error_code ec;
        const bool listed =
            std::any_of(levels.begin(), levels.end(), [&name](const Entry &e) { return e.file == name; });
        if (!listed && !std::filesystem::exists(folder / name, ec))
            return name;
    }
}

Level startingLevel() {
    Level level;
    level.setThing(2, 2, defaultThing(ThingKind::kPlayer));
    level.setGround(level.width() - 3, level.height() - 3, Ground::kExit);
    return level;
}

Error createPack(const std::filesystem::path &folder, const std::string &title) {
    std::error_code ec;
    if (std::filesystem::exists(folder / kPackFile, ec))
        return Error::fail("the folder holds a game already");
    Pack pack;
    pack.folder = folder;
    pack.title = title;
    pack.levels.push_back({pack.freeFileName(), startingLevel(), {}});
    if (Error err = pack.saveLevel(0))
        return err;
    return pack.saveList();
}

} // namespace reluva::tilepuzzle
