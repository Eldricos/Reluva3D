// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Holmes's notebook: the messages he has had, with when, a page at a time.
// See docs/engines/phoenixvr/games/shmummy/systems/notebook.md.

#include "engines/phoenixvr/formats/text.h"
#include "engines/phoenixvr/game/messages.h"
#include "image/image.h"

#include <cstddef>
#include <ctime>
#include <string>
#include <vector>

namespace reluva::phoenixvr {

/**
 * The notebook (panel 9, 0x42bd90): each message shown with text, once,
 * by its number and the time it was first shown (0x42c850); its text is
 * the level's list's when a page is drawn. The pages run newest first.
 */
class Notebook {
public:
    /** A page's size, in the font's cells of 8 x 14: 200 x 400 (0x42cbe0). */
    static constexpr int kWidth = 200;
    static constexpr int kHeight = 400;

    /** A message noted, and when. */
    struct Entry {
        int message = 0; // from 0, the list's entry
        std::tm time{};
    };

    /** Adds message `message` (from 0) as had at `time`; false if it's in already. */
    bool add(int message, const std::tm &time);

    /**
     * Empties it, as a new game and each level's end do (0x42cb60, 0x40b786);
     * the page shown and where pages start are kept.
     */
    void clear() { _entries.clear(); }

    /** The messages noted, in the order they came. */
    const std::vector<Entry> &entries() const { return _entries; }

    /** The page shown, from 0; it stays when the notebook is closed. */
    int page() const { return _page; }

    /** Where the page shown starts: how many of the newest come before it. */
    size_t start() const { return _starts[size_t(_page)]; }

    /** The page before (0x42d160), if there is one. */
    bool previous();

    /**
     * The page after (0x42d190), given where the one shown ends; there is one
     * while that's short of the last entry. A page's start, once reached, is
     * kept, though entries come in after (0x42cec0).
     */
    bool next(size_t end);

private:
    std::vector<Entry> _entries;
    std::vector<size_t> _starts{0};
    int _page = 0;
};

/** An entry as a page shows it: `[month/day/year hour:minute] text`, no zeros before (0x47f140). */
std::string notebookLine(const Notebook::Entry &entry, const std::vector<Message> &messages);

/**
 * Writes a page into `into` (made `kWidth` x `kHeight`, clear), from entry
 * `start` of the newest first, each after the last, black (0x42cc20).
 * @return The entry the next page starts at: the first that didn't end
 *         before the page's last line, drawn cut off here and again there.
 */
size_t drawNotebookPage(image::Image &into, const Font &font, const Notebook &notebook,
                        const std::vector<Message> &messages, size_t start);

} // namespace reluva::phoenixvr
