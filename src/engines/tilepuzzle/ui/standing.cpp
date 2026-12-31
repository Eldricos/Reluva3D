// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/standing.h"

#include "engines/tilepuzzle/game/medals.h"

#include <algorithm>

namespace reluva::tilepuzzle {

std::vector<ChapterStanding> standing(const Pack &pack, const Progress &progress) {
    std::vector<ChapterStanding> chapters;
    std::vector<Needs> needs;
    const auto add = [&](const std::string &title, size_t first, size_t end, const Needs &need) {
        if (first == end)
            return;
        ChapterStanding chapter;
        chapter.title = title;
        chapter.first = first;
        chapter.end = end;
        chapters.push_back(std::move(chapter));
        needs.push_back(need);
    };
    add(pack.title, 0, pack.chapters.empty() ? pack.levels.size() : pack.chapters.front().first, {});
    for (size_t c = 0; c < pack.chapters.size(); ++c)
        add(pack.chapters[c].title, pack.chapters[c].first, pack.chapterEnd(c), pack.chapters[c].needs);

    Winnings all;
    for (ChapterStanding &chapter : chapters)
        for (size_t i = chapter.first; i < chapter.end; ++i) {
            const Progress::Best best = progress.best(pack.levels[i].file);
            if (best.ticks < 0)
                continue;
            const Medal medal = medalFor(medalMoves(pack.levels[i].level), best.moves);
            const int found = std::min(best.treasures, pack.levels[i].level.count(ThingKind::kTreasure));
            all.add(medal, found);
            chapter.treasures += found;
            ++chapter.beaten;
            chapter.medals += medal != Medal::kNone ? 1 : 0;
        }
    for (size_t c = 1; c < chapters.size(); ++c) {
        const int has = all.*needs[c].of;
        // One that was open stays open for its levels to be played again.
        chapters[c].open = has >= needs[c].count || chapters[c].beaten > 0;
        if (!chapters[c].open)
            chapters[c].missing = needsText(needs[c]) + ", you have " + (has ? std::to_string(has) : "none");
    }
    return chapters;
}

size_t chapterOf(const std::vector<ChapterStanding> &chapters, size_t level) {
    const auto at = std::find_if(chapters.begin(), chapters.end(),
                                 [level](const ChapterStanding &chapter) { return level < chapter.end; });
    return size_t(at - chapters.begin());
}

std::optional<size_t> levelAfter(const std::vector<ChapterStanding> &chapters, size_t level) {
    const size_t here = chapterOf(chapters, level);
    if (level + 1 < chapters[here].end)
        return level + 1;
    for (size_t c = here + 1; c < chapters.size(); ++c)
        if (chapters[c].open)
            return chapters[c].first;
    return std::nullopt;
}

size_t levelToPlay(const std::vector<ChapterStanding> &chapters, const Pack &pack, const Progress &progress) {
    for (const ChapterStanding &chapter : chapters)
        for (size_t i = chapter.first; chapter.open && i < chapter.end; ++i)
            if (progress.best(pack.levels[i].file).ticks < 0)
                return i;
    return 0;
}

uint8_t openedColors(const Pack &pack, const std::vector<ChapterStanding> &chapters) {
    uint8_t colors = 0;
    for (size_t c = 0; c < std::min(pack.chapters.size(), size_t(kLinkColors)); ++c) {
        const size_t first = pack.chapters[c].first;
        if (first < pack.chapterEnd(c) && chapters[chapterOf(chapters, first)].open)
            colors |= uint8_t(1 << c);
    }
    return colors;
}

bool isFinished(const std::vector<ChapterStanding> &chapters) {
    return std::all_of(chapters.begin(), chapters.end(), [](const ChapterStanding &chapter) {
        return size_t(chapter.beaten) == chapter.end - chapter.first;
    });
}

size_t levelToShow(const std::vector<ChapterStanding> &chapters, const Context &ctx) {
    const auto find = [&ctx](const std::string &file) {
        return std::find_if(ctx.pack.levels.begin(), ctx.pack.levels.end(),
                            [&file](const Pack::Entry &e) { return e.file == file; });
    };
    const auto played = find(ctx.last.file);
    if (played == ctx.pack.levels.end()) {
        const auto left = find(ctx.unfinished.last());
        if (left != ctx.pack.levels.end() && ctx.unfinished.find(left->file, left->level) != nullptr)
            if (const auto level = size_t(left - ctx.pack.levels.begin()); chapters[chapterOf(chapters, level)].open)
                return level;
        return levelToPlay(chapters, ctx.pack, ctx.progress);
    }
    const auto level = size_t(played - ctx.pack.levels.begin());
    return ctx.last.beaten ? levelAfter(chapters, level).value_or(level) : level;
}

} // namespace reluva::tilepuzzle
