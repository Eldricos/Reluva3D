// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/game_list.h"

#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/game/medals.h"

#include <algorithm>
#include <iterator>

namespace reluva::tilepuzzle {

namespace {

using Kind = GameRow::Kind;

// The chapters from `from` on start so many levels later.
void shiftChapters(Pack &pack, size_t from, int by) {
    for (size_t c = from; c < pack.chapters.size(); ++c)
        pack.chapters[c].first = size_t(int(pack.chapters[c].first) + by);
}

// The place in the list of the chapter after the level's.
size_t nextChapter(const Pack &pack, size_t level) {
    const std::optional<size_t> chapter = pack.chapterOf(level);
    return chapter ? *chapter + 1 : 0;
}

// Two chapters side by side change places, each with its levels.
void swapWithNext(Pack &pack, size_t c) {
    Pack::Chapter &a = pack.chapters[c];
    Pack::Chapter &b = pack.chapters[c + 1];
    const auto at = [&pack](size_t level) { return pack.levels.begin() + std::ptrdiff_t(level); };
    const size_t end = pack.chapterEnd(c + 1);
    std::rotate(at(a.first), at(b.first), at(end));
    const size_t middle = a.first + (end - b.first);
    b.first = a.first;
    a.first = middle;
    std::swap(a, b);
}

// The most a player can have won with every chapter opened that can be, and which those are.
Winnings mostWinnings(const Pack &pack, std::vector<bool> &open) {
    Winnings all;
    const auto win = [&](size_t first, size_t end) {
        for (size_t i = first; i < end; ++i)
            all.add(medalMoves(pack.levels[i].level).gold > 0 ? Medal::kGold : Medal::kNone,
                    pack.levels[i].level.count(ThingKind::kTreasure));
    };
    win(0, pack.chapters.empty() ? pack.levels.size() : pack.chapters.front().first);
    open.assign(pack.chapters.size(), false);
    for (bool more = true; more;) {
        more = false;
        for (size_t c = 0; c < pack.chapters.size(); ++c) {
            const Pack::Chapter &chapter = pack.chapters[c];
            if (open[c] || (chapter.first > 0 && all.*chapter.needs.of < chapter.needs.count))
                continue;
            open[c] = more = true;
            win(chapter.first, pack.chapterEnd(c));
        }
    }
    return all;
}

} // namespace

std::vector<GameRow> gameRows(const Pack &pack) {
    std::vector<GameRow> rows{{Kind::kGame, 0}, {Kind::kHub, 0}};
    size_t chapter = 0;
    for (size_t i = 0; i <= pack.levels.size(); ++i) {
        for (; chapter < pack.chapters.size() && pack.chapters[chapter].first == i; ++chapter)
            rows.push_back({Kind::kChapter, chapter});
        if (i < pack.levels.size())
            rows.push_back({Kind::kLevel, i});
    }
    rows.push_back({Kind::kEnding, 0});
    return rows;
}

GameRow addLevel(Pack &pack, GameRow after, Pack::Entry level) {
    size_t at = pack.levels.size();
    if (after.kind == Kind::kLevel) {
        at = after.index + 1;
        shiftChapters(pack, nextChapter(pack, after.index), 1);
    } else if (after.kind == Kind::kChapter) {
        at = pack.chapters[after.index].first;
        shiftChapters(pack, after.index + 1, 1);
    }
    pack.levels.insert(pack.levels.begin() + std::ptrdiff_t(at), std::move(level));
    return {Kind::kLevel, at};
}

GameRow addChapter(Pack &pack, GameRow here, const std::string &title) {
    Pack::Chapter chapter;
    chapter.title = title;
    size_t at = 0;
    if (here.kind == Kind::kLevel) {
        at = nextChapter(pack, here.index);
        chapter.first = here.index;
    } else if (here.kind == Kind::kChapter) {
        at = here.index + 1;
        chapter.first = pack.chapterEnd(here.index);
    } else if (here.kind == Kind::kEnding) {
        at = pack.chapters.size();
        chapter.first = pack.levels.size();
    }
    pack.chapters.insert(pack.chapters.begin() + std::ptrdiff_t(at), std::move(chapter));
    return {Kind::kChapter, at};
}

bool moveRow(Pack &pack, GameRow &row, bool up) {
    if (row.kind == Kind::kChapter) {
        if (up ? row.index == 0 : row.index + 1 == pack.chapters.size())
            return false;
        row.index -= up ? 1 : 0;
        swapWithNext(pack, row.index);
        row.index += up ? 0 : 1;
        return true;
    }
    if (row.kind != Kind::kLevel)
        return false;
    const size_t next = nextChapter(pack, row.index); // the heading below it; the one above comes before that
    const size_t start = next > 0 ? pack.chapters[next - 1].first : 0;
    const size_t end = next < pack.chapters.size() ? pack.chapters[next].first : pack.levels.size();
    if (up && row.index == start) {
        if (next == 0)
            return false;
        ++pack.chapters[next - 1].first;
    } else if (!up && row.index + 1 == end) {
        if (next == pack.chapters.size())
            return false;
        --pack.chapters[next].first;
    } else {
        const size_t to = up ? row.index - 1 : row.index + 1;
        std::swap(pack.levels[row.index], pack.levels[to]);
        row.index = to;
    }
    return true;
}

void removeRow(Pack &pack, GameRow row) {
    if (row.kind == Kind::kChapter) {
        pack.chapters.erase(pack.chapters.begin() + std::ptrdiff_t(row.index));
    } else if (row.kind == Kind::kLevel) {
        shiftChapters(pack, nextChapter(pack, row.index), -1);
        pack.levels.erase(pack.levels.begin() + std::ptrdiff_t(row.index));
    } else if (row.kind == Kind::kEnding) {
        pack.ending = {};
    } else if (row.kind == Kind::kHub) {
        pack.hub = {};
    }
}

Level startingHub(const Pack &pack) {
    // Which levels go in each room, and the chapter that opens it.
    struct Room {
        size_t first = 0;
        size_t end = 0;
        std::optional<size_t> chapter{};
    };
    std::vector<Room> rooms;
    const auto add = [&rooms](const Room &room) {
        if (room.first < room.end)
            rooms.push_back(room);
    };
    add({0, pack.chapters.empty() ? pack.levels.size() : pack.chapters.front().first});
    for (size_t c = 0; c < pack.chapters.size(); ++c)
        add({pack.chapters[c].first, pack.chapterEnd(c), c});

    // A door to every third column and second row, with room to walk around each; wider for more of them.
    const auto rowsOf = [](const Room &room, int columns) {
        return int((room.end - room.first + size_t(columns) - 1) / size_t(columns));
    };
    const auto heightFor = [&](int columns) {
        int height = 1;
        for (const Room &room : rooms)
            height += rowsOf(room, columns) * 2 + 2;
        return height;
    };
    size_t most = 0;
    for (const Room &room : rooms)
        most = std::max(most, room.end - room.first);
    int columns = int(std::clamp(most, size_t(2), size_t(8)));
    while (heightFor(columns) > kMaxLevelSize && columns * 3 + 6 <= kMaxLevelSize)
        ++columns;
    Level hub(columns * 3 + 3, std::min(heightFor(columns), kMaxLevelSize));
    hub.title = pack.title;
    const int middle = hub.width() / 2;
    int top = 0; // the wall over the room
    for (const Room &room : rooms) {
        const int bottom = top + rowsOf(room, columns) * 2 + 2;
        if (bottom >= hub.height())
            break;
        const Pack::Chapter *chapter = room.chapter ? &pack.chapters[*room.chapter] : nullptr;
        if (top > 0) {
            for (int x = 1; x + 1 < hub.width(); ++x)
                hub.setGround(x, top, Ground::kWall);
            const bool gate = chapter != nullptr && chapter->needs.count > 0 && *room.chapter < size_t(kLinkColors);
            hub.setGround(middle, top, gate ? Ground::kGateShut : Ground::kFloor, gate ? int(*room.chapter) : 0);
            if (chapter != nullptr) {
                const std::string needs = chapter->needs.count > 0 ? ": " + needsText(chapter->needs) : "";
                hub.setGround(middle + 1, top - 1, Ground::kSign);
                hub.setMessage(middle + 1, top - 1, chapter->title + needs);
            }
        }
        for (size_t i = room.first; i < room.end; ++i) {
            const int at = int(i - room.first);
            const int x = 2 + at % columns * 3;
            const int y = top + 2 + at / columns * 2;
            hub.setGround(x, y, Ground::kLevelDoor);
            hub.setDoor(x, y, pack.levels[i].file);
        }
        top = bottom;
    }
    hub.setThing(1, 1, defaultThing(ThingKind::kPlayer));
    return hub;
}

std::vector<GameProblem> checkChapters(const Pack &pack) {
    std::vector<GameProblem> problems;
    std::vector<bool> open;
    const Winnings most = mostWinnings(pack, open);
    for (size_t c = 0; c < pack.chapters.size(); ++c) {
        const Pack::Chapter &chapter = pack.chapters[c];
        const GameRow row{Kind::kChapter, c};
        if (chapter.first == pack.chapterEnd(c))
            problems.push_back({row, "It has no levels, so players don't see it."});
        else if (!open[c])
            problems.push_back({row, "It can't be opened: it needs " + needsText(chapter.needs) + ", and " +
                                         std::to_string(most.*chapter.needs.of) + " can be had without it."});
        else if (chapter.first == 0 && chapter.needs.count > 0)
            problems.push_back({row, "It's the first, so it's open whatever it needs."});
    }
    return problems;
}

std::vector<Problem> hubProblems(const Pack &pack) {
    std::vector<std::string> files;
    files.reserve(pack.levels.size());
    for (const Pack::Entry &e : pack.levels)
        files.push_back(e.file);
    return checkHub(pack.hub.level, files, pack.chapters.size());
}

std::vector<GameProblem> checkGame(const Pack &pack) {
    std::vector<GameProblem> problems;
    const auto tune = [&](GameRow row, const std::string &file, const char *whose = "Its") {
        if (!file.empty() && file != kNoMusic && !isThere(pack.folder, file))
            problems.push_back({row, std::string(whose) + " music, " + file + ", isn't in the game's folder."});
    };
    const auto story = [&](GameRow row, const Tale &tale) {
        if (!tale.problem.empty())
            problems.push_back({row, "The story in " + tale.file + " can't be told: " + tale.problem + "."});
        tune(row, tale.story.music, "Its story's");
        for (const StoryPage &page : tale.story.pages)
            if (!page.picture.empty() && !isThere(pack.folder, page.picture))
                problems.push_back({row, "Its story's picture, " + page.picture + ", isn't in the game's folder."});
    };
    const std::vector<GameProblem> chapters = checkChapters(pack);
    for (const GameRow &row : gameRows(pack)) {
        if (row.kind == Kind::kGame) {
            tune(row, pack.music);
        } else if (row.kind == Kind::kHub) {
            if (!pack.hasHub())
                continue;
            tune(row, pack.hub.music);
            for (const Problem &problem : hubProblems(pack))
                problems.push_back({row, problem.text});
        } else if (row.kind == Kind::kLevel) {
            tune(row, pack.levels[row.index].music);
            story(row, pack.levels[row.index].before);
            story(row, pack.levels[row.index].after);
        } else if (row.kind == Kind::kEnding) {
            story(row, pack.ending);
        } else {
            tune(row, pack.chapters[row.index].music);
            std::copy_if(chapters.begin(), chapters.end(), std::back_inserter(problems),
                         [&row](const GameProblem &problem) { return problem.row == row; });
        }
    }
    return problems;
}

bool isSaved(const Pack &saved, const Pack &pack, GameRow row) {
    if (row.kind == Kind::kEnding)
        return pack.ending == saved.ending;
    if (row.kind == Kind::kHub)
        return pack.hub.file == saved.hub.file && pack.hub.level == saved.hub.level;
    const Pack::Entry &e = pack.levels[row.index];
    return std::any_of(saved.levels.begin(), saved.levels.end(), [&e](const Pack::Entry &s) {
        return s.file == e.file && s.level == e.level && s.before == e.before && s.after == e.after;
    });
}

} // namespace reluva::tilepuzzle
