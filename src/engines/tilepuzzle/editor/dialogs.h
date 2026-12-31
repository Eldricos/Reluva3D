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

/** What the dialogs share: the editor's size, and keys taken as they are, not as the game's controls. */
class Dialog : public Screen {
public:
    int width() const override { return kEditorWidth; }
    int height() const override { return kEditorHeight; }
    void update(Context & /*ctx*/, const Controls & /*controls*/, int /*ticks*/) override {}
};

/** Whether it's a click of the left button. */
inline bool clicked(const Event &ev) {
    return ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft;
}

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
    /** What it takes: anything typed, digits alone, or a file picked from the game's folder: a tune (Pack::Entry::music)
     * or a picture; or one of the game's levels, by its file; or "yes" or nothing. */
    enum class Kind { kText, kNumber, kTune, kPicture, kLevel, kYes };
    std::string label;
    std::string text;
    std::string help;
    Kind kind = Kind::kText;
    std::string unset{};     // what having no file is called
    std::string unsetTune{}; // what's heard then
};
/** What a tune's field says of itself. */
constexpr const char *kTuneHelp =
    "A tune from the game's folder: a .mid, .ogg, .mp3, .flac or .wav file. It's heard as you pick it.";
/** A form over the editor; `done` gets the fields when it's accepted, and returns what's wrong with them, if anything. */
std::unique_ptr<Screen> makeForm(std::string title, std::vector<Field> fields,
                                 std::function<std::string(Context &, const std::vector<Field> &)> done);

/** A question with answers to pick from; `answered` gets the one picked, and Esc picks none. */
std::unique_ptr<Screen> makeQuestion(const std::string &question, std::vector<std::string> answers,
                                     std::function<void(Context &, size_t)> answered);

/** The editor's keys. */
std::unique_ptr<Screen> makeEditorHelp();

} // namespace reluva::tilepuzzle
