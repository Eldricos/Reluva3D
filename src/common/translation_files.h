// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/subtitles.h"
#include "common/translation.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A translation pack over a game's files, for every engine (T8): the
// engine's adapter finds the game's text and writes a pack's lines into
// its files; reading, checking, exporting and applying a pack is shared.
// See docs/common/translation.md.

namespace reluva {

class Archive;
class BitmapLetters;
class ContentSession;
struct TranslationPack;

/** A translated line too long for where the game draws it, and by how much. */
struct TranslationOverflow {
    TranslationKey key;
    std::string detail;
};

/** One of a game's bitmap fonts, for letters made to sit among its own (T23). */
struct TranslationBitmapFont {
    std::shared_ptr<const BitmapLetters> letters; ///< its own and those built, by code point
    std::vector<std::array<uint8_t, 4>> colours;  ///< RGBA of each pixel value, where the font has its own; empty: none
};

/** A game's bitmap fonts, by the names its text's lines give (TranslatableText::font). */
using TranslationBitmapFonts = std::map<std::string, TranslationBitmapFont>;

/** What a game's engine knows of its text, for a translation. */
class TranslationAdapter {
public:
    virtual ~TranslationAdapter() = default;
    /** Every line of the game's text a pack can replace, in `files`' order. */
    virtual std::vector<TranslatableText> text(const Archive &files) const = 0;
    /** The pack's table that lines of the game's `file` (normalized) are exported to. */
    virtual std::string table(std::string_view file) const = 0;
    /**
     * `file` (normalized) as read, with each line of `applied` that is its
     * own written in where the game shows it.
     * @param filled Counts the lines written, where not null.
     */
    virtual Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
                       const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
                       size_t *filled = nullptr) const = 0;
    /** The files of `pack`, normalized, read in place of `game`'s: its fonts. None by default. */
    virtual std::vector<std::string> packFiles(const Archive & /*pack*/, const Archive & /*game*/) const { return {}; }
    /**
     * The letters each of the game's fonts draws, as `files` has them.
     * Fails if the fonts can't be read; nothing is checked then.
     * @param borrowed Whether a letter drawn from another font
     *     (borrowedFrom) counts; one built of the font's own always does.
     */
    virtual Error letters(const Archive & /*files*/, bool /*borrowed*/, TranslationFonts &out) const {
        out.clear();
        return Error::success();
    }
    /**
     * The game's bitmap fonts, as `files` has them, for letters made of a
     * pack's TrueType font to their measure (MadeLetters); none by default,
     * for an engine whose fonts aren't bitmaps or aren't given yet.
     */
    virtual Error bitmapFonts(const Archive & /*files*/, TranslationBitmapFonts &out) const {
        out.clear();
        return Error::success();
    }
    /**
     * What opens and closes a made-up line (madeUpTranslation): brackets,
     * but for a game that reads them as marks of its own.
     */
    virtual std::array<std::string_view, 2> madeUpMarks() const { return {"[", "]"}; }
    /** The font a letter a game's font lacks is drawn from, for messages; empty: none. */
    virtual std::string borrowedFrom() const { return {}; }
    /**
     * Where the player types, and what the game keeps of the pack's
     * letters there (T36), for the check: one line each; none where
     * nothing's known.
     */
    virtual std::vector<std::string> typing() const { return {}; }
    /**
     * The game's spoken lines in its English, as `files` has them, for
     * subtitles over the game (kSubtitleTable); none where the engine
     * doesn't know them, by default.
     */
    virtual std::vector<SubtitleLine> subtitles(const Archive & /*files*/) const { return {}; }
    /** The lines of `applied` too long for where the game draws them, where that's known. */
    virtual std::vector<TranslationOverflow> overlong(const Archive & /*files*/,
                                                      const std::vector<TranslatableText> & /*text*/,
                                                      const std::map<TranslationKey, std::string> & /*applied*/) const {
        return {};
    }

    /** This adapter for a pack in `script`, which fill gives the game in codePage(). */
    std::shared_ptr<const TranslationAdapter> forScript(TranslationScript script) const;
    /** This adapter for a pack in `language`: its script, and its code page (translationCodePage). */
    std::shared_ptr<const TranslationAdapter> forLanguage(std::string_view language) const;
    /**
     * This adapter for `pack` over `game`: for its language, and its files
     * read in place of the game's (packFiles) known as the pack's, for
     * fontCodePage.
     */
    std::shared_ptr<const TranslationAdapter> forPack(const TranslationPack &pack, const Archive &game) const;
    /**
     * The code page a font file's bytes are letters of (T23): the pack's,
     * codePage(), for one of the pack's own (forPack), as a font for the
     * pack's text; Windows-1252 for the game's.
     */
    text::CodePage fontCodePage(std::string_view file) const;
    /** The pack's files, given by forPack; null for another adapter. */
    const std::shared_ptr<const Archive> &pack() const { return _pack; }
    /** The script it's for: Latin until forScript or forLanguage says otherwise. */
    TranslationScript script() const { return _script; }
    /** The code page of the pack's language, for a game that reads bytes: Windows-1252 until told otherwise. */
    text::CodePage packCodePage() const { return _packCodePage; }
    /** What fill gives the game a pack's text in, and what letters and overlong count it in. */
    text::CodePage codePage() const { return gameCodePage(_packCodePage); }

protected:
    TranslationAdapter() = default;
    TranslationAdapter(const TranslationAdapter &) = default;
    TranslationAdapter &operator=(const TranslationAdapter &) = default;

    /** A copy of this adapter, for forScript. */
    virtual std::shared_ptr<TranslationAdapter> copy() const = 0;
    /**
     * The code page the game is given a pack in, from the pack's
     * language's (packCodePage): that one, by default; kUnicode for a
     * game that reads Unicode, and the one the game reads where it can't
     * take another.
     */
    virtual text::CodePage gameCodePage(text::CodePage pack) const { return pack; }

private:
    TranslationScript _script = TranslationScript::kLatin;
    text::CodePage _packCodePage = text::CodePage::kWindows1252;
    std::vector<std::string> _packFiles; // sorted, normalized
    std::shared_ptr<const Archive> _pack;
};

/**
 * What a game's fonts need to draw a pack's text, kept from its start
 * (T24): the code page its bytes are in, which of the fonts read are the
 * pack's, and its files, its font.ttf among them (the adapter's pack()).
 * With no pack, the game's own Windows-1252 text in its own fonts.
 */
struct TranslationLettering {
    std::shared_ptr<const TranslationAdapter> adapter; ///< for the pack (forPack); null without one

    /** The code page of the text's bytes, as the adapter gives the game them. */
    text::CodePage codePage() const { return adapter ? adapter->codePage() : text::CodePage::kWindows1252; }
    /** The code page of `file`'s letters, as TranslationAdapter::fontCodePage. */
    text::CodePage fontCodePage(std::string_view file) const {
        return adapter ? adapter->fontCodePage(file) : text::CodePage::kWindows1252;
    }
};

/**
 * `files`, each file `applied` has lines for read with them written in
 * (TranslationAdapter::fill, once each), and `pack`'s files read in place
 * of the game's (TranslationAdapter::packFiles).
 */
std::unique_ptr<Archive> translatedFiles(std::unique_ptr<Archive> files,
                                         std::shared_ptr<const TranslationAdapter> adapter,
                                         std::map<TranslationKey, std::string> applied,
                                         std::shared_ptr<const Archive> pack = nullptr);

/**
 * A pack's lines brought up to the game's text: each of `pack`'s as it is,
 * its translation and the English it was made from kept (an out-of-date
 * line is the translator's to update), then each line of `game` it hasn't
 * got, untranslated, in its table (TranslationAdapter::table), in the
 * game's order.
 */
std::vector<TranslationLine> exportTranslation(const TranslationAdapter &adapter,
                                               const std::vector<TranslatableText> &game,
                                               const std::vector<TranslationLine> &pack);

/** A pack read from its folder: its lines, its files, for its fonts, and its manifest's language. */
struct TranslationPack {
    std::vector<TranslationLine> lines;
    std::shared_ptr<const Archive> files;
    std::string language; ///< empty where it has no manifest: taken as Latin
};

/** Reads the pack in `folder`, and its manifest where it has one. */
Error readTranslationFolder(const std::filesystem::path &folder, TranslationPack &out);

/**
 * The pack in `folder` over `files`, its lines that are the game's shown
 * in their place; what it shows, and what it can't, is told in `log`.
 * @param name The pack's name and language, for messages.
 * @param lettering Given what the game's fonts need for the pack's text, where not null.
 */
Error applyTranslationFolder(std::shared_ptr<const TranslationAdapter> adapter, const std::filesystem::path &folder,
                             const std::string &name, std::unique_ptr<Archive> &files,
                             std::vector<std::string> *log = nullptr, TranslationLettering *lettering = nullptr);

/** The session's translation over `files`, as applyTranslationFolder; nothing done without one. */
Error applyTranslation(std::shared_ptr<const TranslationAdapter> adapter, const ContentSession &session,
                       std::unique_ptr<Archive> &files, std::vector<std::string> *log = nullptr,
                       TranslationLettering *lettering = nullptr);

/** How far the pack in `packFolder` is with the game's text in `files`, its letters checked against its fonts. */
Error translationProgress(const std::shared_ptr<const TranslationAdapter> &adapter, std::unique_ptr<Archive> files,
                          const std::filesystem::path &packFolder, TranslationProgress &out);

} // namespace reluva
