// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/game/things.h"
#include "engines/strata/world/level.h"

#include <compare>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::strata::edit {

/** A place in a script's text: a line, from 0, and a byte of it, at the start of a character. */
struct TextPlace {
    int line = 0;
    int col = 0;
    auto operator<=>(const TextPlace &) const = default;
};

/**
 * A map's script as the editor's script page edits it: its lines, a
 * cursor and a selection, undo, and indenting by the blocks, a step of
 * kIndent spaces for each "on" and "if" a line is inside.
 */
class ScriptText {
public:
    static constexpr int kIndent = 2; // spaces to a block's step in
    static constexpr int kMostUndo = 500;

    /** Replaces the text, the cursor at its start; undo is emptied and it counts as saved. */
    void set(std::string_view text);
    /** The lines joined by newlines, with one at the end unless it's empty. */
    std::string text() const;
    const std::vector<std::string> &lines() const { return _lines; }

    TextPlace cursor() const { return _cursor; }
    /** Where the selection starts: the cursor, when nothing's selected. */
    TextPlace anchor() const { return _anchor; }
    bool hasSelection() const { return _cursor != _anchor; }
    std::string selection() const;

    /** The cursor at `p`, kept in the text and on a character; `select` keeps the selection's start. */
    void place(TextPlace p, bool select = false);
    void selectAll();
    /** The word at `p` selected, as a double-click does. */
    void selectWord(TextPlace p);

    enum class Move { kLeft, kRight, kWordLeft, kWordRight, kUp, kDown, kHome, kEnd, kTop, kBottom };
    /** @param lines For kUp and kDown: how many, a page's for PageUp and PageDown. */
    void move(Move m, bool select = false, int lines = 1);

    /**
     * Text typed, over the selection: a tab as spaces, a newline as
     * newline(), other control characters dropped. One undo step takes
     * back a run of typing. An end or else finished on a line of its own
     * goes out a step.
     */
    void type(std::string_view s);
    /** Text pasted, over the selection, its lines kept as they are: one undo step. */
    void paste(std::string_view s);
    /**
     * A new line at the cursor, the spaces either side of it dropped: the
     * one left indented again if it starts with end or else, the new one
     * indented.
     */
    void newline();
    void backspace();
    void del();
    /** The lines selected, or the cursor's, a step in, or out. */
    void indent(bool out);
    /** The cursor's line from byte `from` to the cursor replaced by `with`, as a completion chosen. */
    void complete(int from, std::string_view with);

    bool undo();
    bool redo();

    /** Whether it's changed since set() or saved(). */
    bool dirty() const { return _version != _savedVersion; }
    void saved() { _savedVersion = _version; }

    /** How many blocks the line is inside, as its indentation shows them: an end or else is a step out. */
    int depth(int line) const;

private:
    struct State {
        std::vector<std::string> lines;
        TextPlace cursor;
        TextPlace anchor;
        int version = 0;
    };

    void remember(bool typing); // before an edit: the state, for undo
    void eraseSelection();
    void insertLines(std::string_view s); // at the cursor, newlines splitting lines
    TextPlace clamped(TextPlace p) const;
    int goalFor(TextPlace p) const; // the character the cursor is at on its line, for up and down
    void reindent(int line);        // to its depth

    std::vector<std::string> _lines{""};
    TextPlace _cursor;
    TextPlace _anchor;
    int _goal = 0; // the character up and down keep to
    std::vector<State> _undo;
    std::vector<State> _redo;
    bool _typing = false; // the last edit was typing, and the cursor hasn't moved since
    int _version = 0;     // of the text: a new one for each edit
    int _nextVersion = 1;
    int _savedVersion = 0;
};

/** What a word of a script is drawn as. */
enum class ScriptColour {
    kPlain,
    kKeyword,
    kEvent,
    kCommand,
    kName,
    kNumber,
    kText,
    kComment,
    kVariable,
    kCompare,
    kUnknown
};

/** A run of a line, in bytes from `from` to before `to`, in one colour. */
struct ColourSpan {
    size_t from = 0;
    size_t to = 0;
    ScriptColour colour = ScriptColour::kPlain;
};

/**
 * A line's colours, by what each word is where it stands, as the
 * compiler reads it: a word it wouldn't take there (a command, an event,
 * an action, a sound or a kind of thing it doesn't know, a quote left
 * open) is kUnknown. The spaces between words have no span.
 */
std::vector<ColourSpan> colourLine(std::string_view line, const ThingCatalog &things);

/** What a map has that a script's tags can name, for completion: each list in order, once each. */
struct ScriptFacts {
    std::vector<int> triggerTags; // of walls whose special is Run Script
    std::vector<int> sectorTags;
    std::vector<int> monsterTags;
    std::vector<int> destinationTags; // of Teleport Destinations
};
ScriptFacts scriptFacts(const Level &level, const ThingCatalog &things);

/** The word at the cursor, from byte `from` of its line, and what it could be there, starting with what's typed. */
struct Completion {
    int from = 0;
    std::vector<std::string> choices;
};

/**
 * What the word being typed at the cursor could be, by where it is on
 * its line: a command or if, else and end in a block, "on" outside one;
 * an event after "on"; an action after "special", a sound after "sound",
 * a kind of thing after "spawn" and something to pick up after "give";
 * the script's variables, comparisons and "not" where they go; and the
 * map's tags where a tag goes. None in a quote or a comment.
 */
Completion complete(const ScriptText &text, const ThingCatalog &things, const ScriptFacts &facts);

/** The tag a word at byte `col` of a line names, where a tag goes (after on trigger, special, light...); none else. */
std::optional<int> tagAt(std::string_view line, size_t col);

} // namespace reluva::strata::edit
