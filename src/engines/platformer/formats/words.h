// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <filesystem>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::platformer {

/**
 * The folder of a game's translations of the engine's own words, one
 * `<code>.txt` to a language (docs/engines/platformer/formats/lang.md).
 */
constexpr const char *kLangFolder = "lang";

/** The code of the engine's own language, built in. */
constexpr const char *kEnglish = "en";

/** One of the texts the game shows that are the engine's, not the game's. */
struct WordSpec {
    const char *key;     // as a strings file names it: "menu.main"
    const char *english; // its words, with placeholders in braces: "In {level}"
    // The most characters its words can have, its placeholders left out, and still fit their place on the
    // 320-pixel screen; 0 for words that wrap.
    int room;
};

/** Every text the engine shows of its own, in the order the docs list them. */
std::span<const WordSpec> wordSpecs();

/** The names of the placeholders in a text, `{name}` each, in order; a brace without a name in it is a brace. */
std::vector<std::string> placeholders(std::string_view text);

/** A language the engine carries a translation of, as the text of a strings file. */
struct BuiltInLanguage {
    const char *code;
    const char *text;
};

/** The translations the engine carries of its own: none yet, English being built into wordSpecs(). */
std::span<const BuiltInLanguage> engineLanguages();

/**
 * The engine's words in one language: English, with a strings file's
 * translations put over it, key by key. What a file leaves out, or gets
 * wrong, stays as it was. Only the front end shows them; the play
 * never reads them.
 */
class Words {
public:
    /** English, as built in. */
    Words();
    /** The built-in English, for what's drawn without a game's choice of language. */
    static const Words &english();

    /** The language's code: "en", "fr", ... */
    const std::string &code() const { return _code; }
    /** Its name, in its own words, as Options shows it. */
    std::string name() const;

    /** A key's words, as they are, placeholders and all; the key itself for one the engine hasn't. */
    std::string say(std::string_view key) const;
    /** A key's words with each `{name}` put in its value; one not given is left as it is. */
    std::string say(std::string_view key, std::initializer_list<std::pair<std::string_view, std::string>> values) const;

    /**
     * Puts a strings file's translations over these, as its code: a
     * `[words]` section of `key = words` lines. A line of a key the engine
     * hasn't, or whose placeholders aren't the English one's, is left out.
     * A file that can't be split into sections is left out whole.
     * @param file What the problems call it: "lang/fr.txt".
     * @return What was wrong with it, a sentence each.
     */
    std::vector<std::string> read(std::string_view text, const std::string &file, const std::string &code);

private:
    std::string _code = kEnglish;
    std::vector<std::string> _texts; // by the key's place in wordSpecs()
};

/** A language a game can be played in, as Options lists it. */
struct Language {
    std::string code;
    std::string name; // in its own words
};

/**
 * The languages a game can be played in: English first, then the
 * engine's own, then the game's lang/<code>.txt files that can be read,
 * each code once, ordered by code. A code is a file's name without
 * `.txt`, in lower case: up to 16 letters, digits, `-` and `_`.
 * @param builtIn The engine's own translations; engineLanguages() but in tests.
 */
std::vector<Language> gameLanguages(const std::filesystem::path &gameDir,
                                    std::span<const BuiltInLanguage> builtIn = engineLanguages());

/**
 * A game's words in a language: the built-in English, the game's
 * lang/en.txt, then the engine's translation and the game's file for the
 * code. Any other code than the languages' is English.
 * @param problems Set to what's wrong with the files read; null for none.
 */
Words loadWords(const std::filesystem::path &gameDir, const std::string &code,
                std::span<const BuiltInLanguage> builtIn = engineLanguages(),
                std::vector<std::string> *problems = nullptr);

/**
 * What Check says of a game's lang/ files: what loadWords would leave
 * out, files named so that they aren't used, words with characters the
 * built-in font draws otherwise, and words too long for their place.
 */
std::vector<std::string> languageProblems(const std::filesystem::path &gameDir);

/** The engine's English words as a strings file, each key's room and placeholders before it: for translating. */
std::string englishWordsFile();

} // namespace reluva::platformer
