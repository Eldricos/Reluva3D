// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "engines/awe/games.h"
#include "graphics/truetype.h"
#include "common/types.h"

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// The game's text as it shows it: its fonts and their uses
// (Text/fonts.txt, the fonts in Interface/Fonts), and the subtitles of
// its movies (Text/Movies/<movie>.txt). See docs/engines/awe/games/motoe/formats/text.md.

namespace reluva::awe {

/** A use of text, as fonts.txt lists them: "dialogue", "location descriptions"... */
struct TextStyle {
    std::string use;
    std::string fontName;
    float points = 12;
    bool bold = false;
    bool italic = false; // Evil Under the Sun's "ego dialogue"
    bool shadow = false;
    bool boldFace = false;     // the font file is a bold face (not drawn bold by doubling)
    ttf::Font *font = nullptr; // null if the game doesn't ship it (and Arial doesn't load)
    float pixels = 16;         // the size for font's draw calls

    /**
     * How far `utf8` advances in it: a bold made of a face that isn't one
     * a pixel more a character, as Windows makes it.
     */
    int width(std::string_view utf8) const;
    /** The pixels more after each character, as width() counts them. */
    float spacing() const { return bold && !boldFace ? 1.0f : 0.0f; }
};

/** A game's fonts, their uses and its colours, from text/fonts.txt or its code. */
class GameFonts {
public:
    /**
     * Reads fonts.txt and loads the fonts it names that the game has; or,
     * for a game whose code sets up its fonts (`fixed`), those. Fails only
     * if fonts.txt can't be read: a font that won't load leaves its
     * style's `font` null.
     */
    Error load(const Archive &files, const std::vector<GameFont> &fixed = {});

    /** The style whose use starts with `use` ("dialogue"), or null. */
    const TextStyle *style(std::string_view use) const;
    /** A colour by its use ("dialogue for main character"), or `fallback`. */
    Color colour(std::string_view use, Color fallback = {255, 255, 255}) const;
    /** A colour by its place in the list (the game's colour numbers). */
    Color colourAt(size_t index, Color fallback = {255, 255, 255}) const;
    /** That colour's alpha (its A column; 255 if there's none). */
    uint8_t alphaAt(size_t index) const { return index < _alphas.size() ? _alphas[index] : 255; }
    /** Every style, in the file's order. */
    const std::vector<TextStyle> &styles() const { return _styles; }

    /**
     * Draws text in a style: its shadow (one pixel down and right, the
     * shadow colour) first if it has one.
     * @return The x after the text; `x` if the style has no font.
     */
    int draw(Surface &dst, const TextStyle &style, int x, int y, std::string_view utf8, Color colour,
             uint8_t alpha = 255) const;

private:
    std::map<std::string, std::unique_ptr<ttf::Font>> _fonts; // by file name
    std::vector<TextStyle> _styles;
    std::vector<std::pair<std::string, Color>> _colours;
    std::vector<uint8_t> _alphas; // the colours'
    Color _shadow{0, 0, 0};
};

/** A movie's subtitle: who speaks, what, and when (seconds from its start). */
struct Subtitle {
    std::string name; // the movie it's for (the Name column: the game plays a movie's by its name)
    std::string speaker;
    std::string line;
    double start = 0;
    double end = 0;
};
/** Reads a movie's subtitle table (its Speaker, Line and Duration columns; Duration is "start, length"). */
std::vector<Subtitle> parseSubtitles(std::string_view text);
/**
 * The rows named for `movie` (lower case, without its extension), and
 * those named for none: the game starts its subtitles as the conversation
 * of that name (0x42ae7d), so logos.txt, a copy of intro's, shows nothing.
 */
std::vector<Subtitle> moviesOwn(std::vector<Subtitle> all, const std::string &movie);

/**
 * Text broken into rows no wider than `width` as the game breaks it: at
 * spaces, two kept after a sentence's end (game_text.cpp).
 */
std::vector<std::string> gameRows(ttf::Font &font, float pixels, const std::string &text, int width);
/**
 * A line, a choice or a subtitle as the game draws it: whole, as written,
 * when it's no wider than `width` (no second space after a sentence: its
 * width measured first, 0x43dbfa, And Then There Were None's 0x434c26);
 * else its gameRows.
 */
std::vector<std::string> lineRows(ttf::Font &font, float pixels, const std::string &text, int width);

} // namespace reluva::awe
