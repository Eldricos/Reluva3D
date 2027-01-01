// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/subtitles.h"
#include "common/types.h"
#include "graphics/truetype.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Subtitles drawn over a game's picture (T16), in the pack's font or the
// system's. See docs/common/translation.md.

namespace reluva {

class Archive;
class ContentSession;
class System;

/** A pack's own font for its subtitles, at its root: TrueType. */
inline constexpr std::string_view kSubtitleFont = "subtitles.ttf";

/**
 * Where a system font is looked for, in order: Arial on Windows,
 * Helvetica on macOS, DejaVu Sans or Noto Sans on Linux and the BSDs,
 * each in the folders fonts are installed to.
 */
std::vector<std::filesystem::path> systemFontPaths();

/**
 * The first of `paths` that is a TrueType font, read.
 * @param found Where it was, where not null.
 */
Error findSystemFont(const std::vector<std::filesystem::path> &paths, std::vector<uint8_t> &out,
                     std::filesystem::path *found = nullptr);

/**
 * The font a pack's subtitles are drawn in: its own (kSubtitleFont),
 * else the system's.
 * @param name Says which, for messages.
 */
Error subtitleFont(const Archive *pack, std::vector<uint8_t> &out, std::string &name);

/** The size subtitles are drawn at on a picture `height` pixels tall: a 20th of it, 12 at least. */
int subtitlePixels(int height);

/**
 * The lines to draw for `shown` at `now`, at most two: each line said
 * wrapped by `wrap`, one too long for two lines shown two at a time
 * through the time it's said, and the last two of all. With kSpeaker a
 * line opens with who says it.
 */
std::vector<std::string> subtitleRows(const std::vector<ShownSubtitle> &shown, uint64_t now, SubtitleMode mode,
                                      const std::function<std::vector<std::string>(const std::string &)> &wrap);

/** The subtitles of a track, drawn into an overlay of the game's picture. */
class SubtitleOverlay {
public:
    /** @param clock Now, in the milliseconds the engine tells the track in. */
    SubtitleOverlay(std::shared_ptr<const SubtitleTrack> track, SubtitleMode mode, std::function<uint64_t()> clock);

    /** Takes the font (subtitleFont); fails if it isn't TrueType. */
    Error setFont(std::vector<uint8_t> font);
    /** The rows at the picture's bottom kept clear: the game's own bar there. 0 by default. */
    void setKeepClear(int rows) { _keepClear = rows; }
    /** The letters of `text` the font lacks, each once, in order. */
    std::u32string missingLetters(std::string_view text) const;
    /**
     * How wide the widest row of `text` is, wrapped as draw wraps it into a
     * picture `width` by `height`; a row wider than rowRoom is a word the
     * wrap can't break, which runs past the band.
     */
    int widestRow(std::string_view text, int width, int height);
    /** The widest a row is wrapped to in a picture `width` by `height`. */
    static int rowRoom(int width, int height);
    /**
     * Draws what is said now into `over` (RGBA32, as clear as it's left
     * between calls): white letters on a dark band, centred, a 20th of its
     * height from its bottom, or just above the rows kept clear.
     * @return Whether it drew anything.
     */
    bool draw(Surface &over);

private:
    std::shared_ptr<const SubtitleTrack> _track;
    SubtitleMode _mode;
    std::function<uint64_t()> _clock;
    ttf::Font _font;
    int _keepClear = 0;
};

/**
 * `over` (RGBA32) laid over `frame` (RGBA32, the same size) by its alpha,
 * as a window shows the two: for tools' shots. Nothing otherwise.
 */
void blendOverlay(Surface &frame, const Surface &over);

/** What an engine gives startSubtitles besides the pack. */
struct SubtitleStart {
    /** The game's own spoken lines in its English, shown where the pack has none of them (shownSubtitleLines). */
    std::vector<SubtitleLine> game{};
    /** The picture's rows at its bottom kept clear (SubtitleOverlay::setKeepClear). */
    int keepClear = 0;
    /** The clock the engine tells its sounds by, in milliseconds; empty: the System's. */
    std::function<uint64_t()> clock{};
};

/**
 * Subtitles over `sys`'s picture (System::setScreenOverlay) from the pack
 * in `packFolder` and the game's own lines, shown as `choice` says
 * (subtitleChoiceMode: on by the game's way where the pack has
 * subtitles), in the pack's font or the system's: the track the engine
 * tells its sounds to. Null, and nothing set, where none are shown, the
 * pack can't be read, or no font is found; what is shown, and what isn't
 * and why, is told in `log`.
 * @param packFolder Empty for no pack.
 */
std::shared_ptr<SubtitleTrack> startSubtitles(System &sys, const std::filesystem::path &packFolder,
                                              std::string_view choice, std::vector<std::string> *log = nullptr,
                                              const SubtitleStart &start = {});

/** The session's subtitles: its translation's, as its profile's setting says (startSubtitles). */
std::shared_ptr<SubtitleTrack> startSubtitles(System &sys, const ContentSession &session,
                                              std::vector<std::string> *log = nullptr, const SubtitleStart &start = {});

/**
 * The lines of `lines` with letters the subtitles' font lacks (the pack's
 * or the system's, subtitleFont), each with those letters, and the font's
 * name; the speaker counted where `speaker`.
 */
Error subtitleLettersLacking(const Archive *pack, const std::vector<SubtitleLine> &lines, bool speaker,
                             std::vector<std::pair<std::string, std::u32string>> &out, std::string &fontName);

/**
 * The lines of `lines` with a row wider than the overlay wraps to at 640 by
 * 480 (SubtitleOverlay::widestRow), each with that row's width, in the same
 * font as subtitleLettersLacking; `room` the width it wraps to.
 */
Error subtitlesTooWide(const Archive *pack, const std::vector<SubtitleLine> &lines, bool speaker,
                       std::vector<std::pair<std::string, int>> &out, int &room);

} // namespace reluva
