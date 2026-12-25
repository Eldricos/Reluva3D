// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

// A game's spoken lines shown over its picture (T16): a pack's
// subtitles.tsv, each line keyed by the sound it is said with, shown as
// the engine tells when each sound starts and stops. The drawing is
// graphics/subtitle_overlay.h's. See docs/common/translation.md.

namespace reluva {

class Archive;

/** The most lines a pack's subtitles may hold. */
inline constexpr size_t kSubtitleLines = 100000;

/** Whether subtitles are shown, and with who speaks. */
enum class SubtitleMode { kOff, kOn, kSpeaker };

/** Whether `choice` is a profile's subtitles setting (ContentProfile::subtitles): `off`, `on`, `speaker` or empty. */
bool validSubtitleChoice(std::string_view choice);

/**
 * What a profile's subtitles setting shows. Empty, the game's way: on
 * when the profile's language holds subtitles, else off.
 * @param languageHasThem Whether the profile's translation holds subtitles.
 */
SubtitleMode subtitleChoiceMode(std::string_view choice, bool languageHasThem);

/** One spoken line of a pack's subtitles. */
struct SubtitleLine {
    std::string sound; ///< the sound it's said with, as subtitleSoundName gives it
    /** Its span of the sound, in milliseconds from its start; both 0: the whole sound. */
    ///@{
    uint32_t from = 0;
    uint32_t to = 0;
    ///@}
    std::string speaker; ///< who says it; empty: not known
    std::string english;
    std::string translation; ///< empty: shown in English
    size_t line = 0;         ///< its line in the table, from 1
    /** Of an engine's own lines (TranslationAdapter::subtitles), not in a table. */
    ///@{
    uint32_t length = 0;      ///< the sound's, in milliseconds; 0: not known
    bool shownByGame = false; ///< the game shows these words itself, so they are never drawn over it
    ///@}
    /** What is shown: the translation, else the English. */
    const std::string &text() const { return translation.empty() ? english : translation; }
    bool operator==(const SubtitleLine &) const = default;
};

/**
 * A sound's name as a subtitle's key: lower case, `/` between folders,
 * its extension (a last dot, then one to four letters or digits, one at
 * least a letter) dropped. An archive's entry, such as a conversation's
 * line, is named so by its engine.
 */
std::string subtitleSoundName(std::string_view name);

/**
 * A pack's subtitles.tsv, written as a translation table is
 * (parseTranslationTable) but with the headings `sound`, `from`, `to`,
 * `speaker`, `english` and `translation`. `from` and `to` are whole
 * milliseconds into the sound, `from` before `to`, or both empty for the
 * whole of it; a sound has one line for the whole, or lines of spans that
 * don't overlap. A line with no words is a place for them, as
 * translation-export writes one for a sound whose words aren't on file:
 * read, never shown.
 * @param name The table's, for messages.
 */
Error parseSubtitleTable(std::string_view text, std::string_view name, std::vector<SubtitleLine> &out);

/** The lines as parseSubtitleTable reads them, headings first. */
std::string formatSubtitleTable(const std::vector<SubtitleLine> &lines);

/** A pack's subtitles (kSubtitleTable); none if it has no such table. */
Error readSubtitles(const Archive &pack, std::vector<SubtitleLine> &out);

/** A line's place, for messages: its sound, and its span where it has one (`com010/4 0-2400`). */
std::string subtitleLineName(const SubtitleLine &line);

/**
 * What is shown of a game's own spoken lines with a pack's: each of
 * `game`'s, its translation and speaker the pack's line's for the same
 * sound and span where that one was made from the same English and is
 * translated; else the game's English. For a sound of `game`'s with no
 * words on file, the pack's lines for it, each span, with the game's
 * speaker where they name none. Then the pack's lines for sounds `game`
 * hasn't, as they are. Never a line the game shows itself, nor a pack's
 * of another span of a sound the game has words for, nor one with no
 * words.
 */
std::vector<SubtitleLine> shownSubtitleLines(const std::vector<SubtitleLine> &game,
                                             const std::vector<SubtitleLine> &pack);

/**
 * A pack's subtitles brought up to the game's spoken lines: each of
 * `pack`'s as it is (an out-of-date one is the translator's to update),
 * then each of `game`'s for a sound it has no line for, untranslated, in
 * the game's order; with no words where the game has none on file, a
 * place for a person to write them. Not the lines the game shows itself.
 */
std::vector<SubtitleLine> exportSubtitles(const std::vector<SubtitleLine> &game, const std::vector<SubtitleLine> &pack);

/** A pack's subtitles held up to the game's spoken lines (checkSubtitles). */
struct SubtitleCheck {
    /** Of the game's lines with their English on file. */
    ///@{
    size_t translated = 0;                 ///< the pack translates, up to date
    std::vector<std::string> untranslated; ///< it hasn't, or leaves empty
    std::vector<std::string> outOfDate;    ///< made from English the game's line no longer has
    std::vector<std::string> unknown;      ///< a span the game hasn't, of a sound it has a line for
    ///@}
    /** Of the game's sounds with no words on file (T18). */
    ///@{
    size_t written = 0;                   ///< the pack has words for
    std::vector<std::string> unwritten;   ///< it hasn't
    std::vector<std::string> englishOnly; ///< the pack's lines for them in English alone, untranslated
    std::vector<std::string> pastEnd;     ///< the pack's spans from at or after the sound's end: never shown
    ///@}
    std::vector<std::string> shownByGame; ///< the pack's lines for words the game shows itself: never drawn
    std::vector<std::string> added;       ///< for sounds the game hasn't: shown as they are
};

/** How much of `game`'s lines `pack` translates, and what of it isn't the game's (subtitleLineName each). */
SubtitleCheck checkSubtitles(const std::vector<SubtitleLine> &pack, const std::vector<SubtitleLine> &game);

/** The least time a line stays up to be read, in milliseconds: a second, and 60 ms a letter. */
uint32_t subtitleReadingTime(std::string_view text);

/** A line up now, as SubtitleTrack::shown gives it. */
struct ShownSubtitle {
    std::string text;
    std::string speaker;
    /** When it is said, in the engine's clock's milliseconds; a sound whose end isn't known yet: its reading time. */
    ///@{
    uint64_t from = 0;
    uint64_t to = 0;
    ///@}
};

/**
 * The lines being said, as the engine tells when each sound starts and
 * stops. A line stays up while its sound plays and until it has been up
 * its reading time (subtitleReadingTime); a sound stopped before its end
 * takes its lines with it. Safe from any thread: a game may start sounds
 * on its audio's.
 */
class SubtitleTrack {
public:
    explicit SubtitleTrack(std::vector<SubtitleLine> lines);

    /** Whether a line is said with the sound (as subtitleSoundName gives it). */
    bool has(std::string_view sound) const;
    /** How many lines it holds; a place with no words isn't one. */
    size_t size() const { return _count; }
    /**
     * The sound started at `now`, in milliseconds of the engine's clock.
     * @param length Its length in milliseconds, where known; 0: until stopped().
     * @return Its handle for stopped(); 0 if no line is said with it.
     */
    uint64_t started(std::string_view sound, uint64_t now, uint32_t length = 0);
    /** The sound stopped at `now`: its end, unless its length was given and it is short of it. */
    void stopped(uint64_t handle, uint64_t now);
    /** Every sound stopped at `now`, as stopped() is. */
    void stopAll(uint64_t now);
    /** Every sound forgotten, its lines gone at once: for an engine whose clock starts again. */
    void clear();
    /** The lines up at `now`, in the order they're said. */
    std::vector<ShownSubtitle> shown(uint64_t now) const;

private:
    struct Playing {
        uint64_t handle = 0;
        uint64_t start = 0;
        uint64_t end = 0; ///< 0: not known yet
        bool cut = false; ///< stopped short: its lines go at end
        const std::vector<SubtitleLine> *lines = nullptr;
    };
    // When the line is up from and to, and said to; false if it isn't up at all.
    static bool window(const Playing &sound, const SubtitleLine &line, uint64_t now, uint64_t &from, uint64_t &until,
                       uint64_t &said);
    void forget(uint64_t now);

    std::map<std::string, std::vector<SubtitleLine>> _bySound; // a sound's spans in order
    size_t _count = 0;
    mutable std::mutex _mutex;
    std::vector<Playing> _playing;
    uint64_t _next = 1;
};

} // namespace reluva
