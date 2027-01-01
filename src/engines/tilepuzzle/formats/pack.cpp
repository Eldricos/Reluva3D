// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/formats/pack.h"

#include "common/fs.h"
#include "common/text.h"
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
                                {&Winnings::gold, "gold", " gold medal", " gold medals"},
                                {&Winnings::treasures, "treasures", " treasure", " treasures"}};

const NeedsWord &wordFor(const Needs &needs) {
    return *std::find_if(std::begin(kNeeds), std::end(kNeeds), [&](const NeedsWord &w) { return w.of == needs.of; });
}

Error withFile(const std::string &file, const Error &err) {
    return Error::fail(file + ": " + err.message);
}

// Whether the list names a file already, whatever the case.
bool isListed(const Pack &pack, std::string_view file) {
    const std::string name = fs::toLower(file);
    const auto same = [&name](const std::string &other) { return fs::toLower(other) == name; };
    const std::vector<const Tale *> tales = pack.tales();
    return name == kPackFile || same(pack.hub.file) ||
           std::any_of(pack.levels.begin(), pack.levels.end(), [&](const Pack::Entry &e) { return same(e.file); }) ||
           std::any_of(tales.begin(), tales.end(), [&](const Tale *tale) { return same(tale->file); });
}

// The list alone, its levels and stories not read yet.
Error parseList(std::string_view text, Pack &out) {
    // The files named, whatever the case: two of its lines can't both write one.
    std::set<std::string> listed{kPackFile};
    bool underHub = false; // the hub is the last thing that can have a tune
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
        } else if (key == "lives") {
            if (!parseNumber(value, out.lives) || out.lives < 1 || out.lives > kMostLives)
                return in.fail("a game's lives are 1 to " + std::to_string(kMostLives));
        } else if (key == "level") {
            if (!staysInFolder(value))
                return in.fail("a level's file has to be in the game's folder");
            if (!listed.insert(fs::toLower(value)).second)
                return in.fail(std::string(value) + " is listed twice");
            out.levels.push_back({std::string(value), Level(), {}});
            underHub = false;
        } else if (key == "hub") {
            if (!staysInFolder(value))
                return in.fail("the hub's file has to be in the game's folder");
            if (!listed.insert(fs::toLower(value)).second)
                return in.fail(std::string(value) + " is listed twice");
            if (out.hasHub())
                return in.fail("a game has one hub");
            out.hub.file = value;
            underHub = true;
        } else if (key == "music") {
            if (!value.empty() && value != kNoMusic && !staysInFolder(value))
                return in.fail("a tune has to be in the game's folder");
            // Of what's above it.
            const bool heading = !out.chapters.empty() && out.chapters.back().first == out.levels.size();
            (underHub             ? out.hub.music
             : heading            ? out.chapters.back().music
             : out.levels.empty() ? out.music
                                  : out.levels.back().music) = value;
        } else if (key == "chapter") {
            Pack::Chapter chapter;
            chapter.title = value.empty() ? "Untitled" : value;
            chapter.first = out.levels.size();
            out.chapters.push_back(std::move(chapter));
            underHub = false;
        } else if (key == "before" || key == "after" || key == "ending") {
            const bool ending = key == "ending";
            if (!ending &&
                (out.levels.empty() || (!out.chapters.empty() && out.chapters.back().first == out.levels.size())))
                return in.fail("a story before or after a level goes under it");
            if (!staysInFolder(value))
                return in.fail("a story's file has to be in the game's folder");
            if (!listed.insert(fs::toLower(value)).second)
                return in.fail(std::string(value) + " is listed twice");
            (ending ? out.ending : key == "before" ? out.levels.back().before : out.levels.back().after).file = value;
        } else if (key == "needs") {
            if (out.chapters.empty() || out.chapters.back().first != out.levels.size())
                return in.fail("what a chapter needs goes under its title, before its levels");
            if (!parseNeeds(value, out.chapters.back().needs))
                return in.fail("a chapter needs a number of levels, medals, silver, gold or treasures");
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

// Its file missing or broken, a story is left out, not the game.
void readTale(const std::filesystem::path &folder, Tale &tale) {
    if (tale.file.empty())
        return;
    std::string text;
    if (!isThere(folder, tale.file))
        tale.problem = "it isn't there";
    else if (Error err = readTextFile(pathOf(folder, tale.file), text))
        tale.problem = err.message;
    else if (Error wrong = parseStory(text, tale.story))
        tale.problem = wrong.message;
}

// The first of those that says which tune; the last for silence, too.
std::string firstTune(std::initializer_list<std::string> tunes) {
    for (const std::string &tune : tunes)
        if (!tune.empty())
            return tune == kNoMusic ? std::string() : tune;
    return {};
}

} // namespace

void Winnings::add(Medal medal, int found) {
    ++levels;
    treasures += found;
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

Error Pack::loadList(const std::filesystem::path &folder, Pack &out) {
    Pack pack;
    pack.folder = folder;
    std::string text;
    if (Error err = readTextFile(folder / kPackFile, text))
        return withFile(kPackFile, err);
    if (Error err = parseList(text, pack))
        return withFile(kPackFile, err);
    out = std::move(pack);
    return Error::success();
}

Error Pack::load(const std::filesystem::path &folder, Pack &out) {
    Pack pack;
    if (Error err = loadList(folder, pack))
        return err;
    std::string text;
    const auto readLevel = [&](Entry &e) {
        if (Error err = readTextFile(pathOf(folder, e.file), text))
            return withFile(e.file, err);
        if (Error err = parseLevel(text, e.level))
            return withFile(e.file, err);
        return Error::success();
    };
    for (Entry &e : pack.levels) {
        if (Error err = readLevel(e))
            return err;
        readTale(folder, e.before);
        readTale(folder, e.after);
    }
    if (pack.hasHub())
        if (Error err = readLevel(pack.hub))
            return err;
    readTale(folder, pack.ending);
    out = std::move(pack);
    return Error::success();
}

std::string Pack::readTitle(const std::filesystem::path &folder) {
    Pack pack;
    return loadList(folder, pack) ? std::string() : pack.title;
}

std::vector<std::string> Pack::missingFiles(const std::filesystem::path &folder) {
    Pack pack;
    if (loadList(folder, pack))
        return {};
    std::vector<std::string> missing;
    std::set<std::string> seen{"", kNoMusic};
    const auto need = [&](const std::string &file) {
        if (missing.size() < kMostMissing && seen.size() < kMostLookedFor && seen.insert(file).second &&
            !isThere(folder, file))
            missing.push_back(file);
    };
    need(pack.music);
    need(pack.hub.music);
    for (const Chapter &c : pack.chapters)
        need(c.music);
    for (const Entry &e : pack.levels)
        need(e.music);
    for (const Tale *tale : pack.tales())
        need(tale->file);
    return missing;
}

void Pack::rereadTales() {
    const auto reread = [this](Tale &tale) {
        if (tale.problem.empty())
            return;
        tale.problem.clear();
        readTale(folder, tale);
    };
    for (Entry &e : levels) {
        reread(e.before);
        reread(e.after);
    }
    reread(ending);
}

std::vector<const Tale *> Pack::tales() const {
    std::vector<const Tale *> all;
    for (const Entry &e : levels)
        for (const Tale *tale : {&e.before, &e.after})
            if (!tale->file.empty())
                all.push_back(tale);
    if (!ending.file.empty())
        all.push_back(&ending);
    return all;
}

std::optional<size_t> Pack::levelIn(const std::string &file) const {
    const auto at = std::find_if(levels.begin(), levels.end(),
                                 [&file](const Entry &e) { return text::equalsIgnoreCase(e.file, file); });
    return at == levels.end() ? std::nullopt : std::optional(size_t(at - levels.begin()));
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
    if (index == kHub)
        return firstTune({hub.music, music});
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
    if (lives > 0)
        add("lives", std::to_string(lives));
    addMusic(music);
    const auto addTale = [&add](const char *name, const Tale &tale) {
        if (!tale.file.empty())
            add(name, tale.file);
    };
    addTale("ending", ending);
    if (hasHub()) {
        add("hub", hub.file);
        addMusic(hub.music);
    }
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
            addTale("before", levels[i].before);
            addTale("after", levels[i].after);
        }
    }
    text += "\n";
    // A list that can't be read would shut the game, and its editor with it.
    Pack read;
    if (Error err = parseList(text, read))
        return withFile(kPackFile, err);
    const auto same = [](const Entry &a, const Entry &b) {
        return a.file == b.file && a.music == b.music && a.before.file == b.before.file && a.after.file == b.after.file;
    };
    const auto alike = [](const Chapter &a, const Chapter &b) {
        return a.first == b.first && a.music == b.music && a.needs == b.needs;
    };
    if (read.music != music || read.hub.file != hub.file || (hasHub() && read.hub.music != hub.music) ||
        read.ending.file != ending.file ||
        !std::equal(levels.begin(), levels.end(), read.levels.begin(), read.levels.end(), same) ||
        !std::equal(chapters.begin(), chapters.end(), read.chapters.begin(), read.chapters.end(), alike))
        return Error::fail("a file has a name that a game's list can't hold");
    return writeTextFile(folder / kPackFile, text);
}

Error Pack::saveLevel(size_t index) const {
    return writeTextFile(pathOf(folder, entry(index).file), writeLevel(entry(index).level));
}

Error Pack::saveTale(const Tale &tale) const {
    return writeTextFile(pathOf(folder, tale.file), writeStory(tale.story));
}

std::string Pack::freeFileName() const {
    for (int n = int(levels.size()) + 1;; ++n) {
        char name[40];
        std::snprintf(name, sizeof name, "levels/level-%02d.txt", n);
        if (!isListed(*this, name) && !isThere(folder, name))
            return name;
    }
}

std::string Pack::freeName(const std::string &name) const {
    for (int n = 1;; ++n) {
        std::string file = name + (n > 1 ? "-" + std::to_string(n) : "") + ".txt";
        if (!isListed(*this, file) && !isThere(folder, file))
            return file;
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
