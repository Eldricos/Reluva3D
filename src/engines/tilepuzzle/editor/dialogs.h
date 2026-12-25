// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/ui/screen.h"

#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace reluva::tilepuzzle {

/** The size of the editor's screens, in pixels: more than the game's, to see more of a level. */
///@{
constexpr int kEditorWidth = 640;
constexpr int kEditorHeight = 480;
///@}

/**
 * The key that opened a screen, and that may still be held down: neither its
 * repeats nor the letters they type are meant for the screen.
 */
class OpeningKey {
public:
    /** The screen has just come up. */
    void reset() { *this = OpeningKey(); }
    /** Whether an event is that key's; the screen gives it every one. */
    bool sent(const Event &ev) {
        if (ev.type == EventType::kKeyDown) {
            if (!ev.repeat)
                _pressed.insert(ev.key);
            _held = !_pressed.contains(ev.key);
        } else if (ev.type == EventType::kKeyUp) {
            _held = false;
        }
        return _held && (ev.type == EventType::kKeyDown || ev.type == EventType::kTextInput);
    }

private:
    std::set<uint32_t> _pressed; // since it came up
    bool _held = false;
};

/** A line of a form: its name, what's in it, and what it's for. */
struct Field {
    /** What it takes: anything typed, digits alone, or a tune picked from the game's folder (Pack::Entry::music). */
    enum class Kind { kText, kNumber, kTune };
    std::string label;
    std::string text;
    std::string help;
    Kind kind = Kind::kText;
    // For a tune: what having none of its own is called, and what's heard then.
    std::string unset{};
    std::string unsetTune{};
};
/** A form over the editor; `done` gets the fields when it's accepted, and returns what's wrong with them, if anything. */
std::unique_ptr<Screen> makeForm(std::string title, std::vector<Field> fields,
                                 std::function<std::string(Context &, const std::vector<Field> &)> done);

/** A question with answers to pick from; `answered` gets the one picked, and Esc picks none. */
std::unique_ptr<Screen> makeQuestion(std::string question, std::vector<std::string> answers,
                                     std::function<void(Context &, size_t)> answered);

/** The game's levels, to open, add, copy, move and take away. `open` gets the one to edit. */
std::unique_ptr<Screen> makeLevelList(size_t current, std::function<void(Context &, size_t)> open);

/** The editor's keys. */
std::unique_ptr<Screen> makeEditorHelp();

} // namespace reluva::tilepuzzle
