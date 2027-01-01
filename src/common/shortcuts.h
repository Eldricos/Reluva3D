// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace reluva::shortcuts {

/** What one of Reluva's own keys in a game does. */
enum class Action {
    kReturnToLauncher,
    kFullscreen,
    kScreenshot,
    kPause, ///< with manual_pause alone
    kNextPixels,
    kNextAspect,
    kSlower, ///< where the engine offers Game Speed
    kFaster,
    kRecord, ///< with a recordings folder set
    kCount
};

/** A key (events.h's key::) with exactly these modifiers (keymod::) held. */
struct Chord {
    uint32_t key = 0;
    uint16_t mods = 0;

    bool empty() const { return key == 0; }
    bool operator==(const Chord &) const = default;
};

/**
 * A chord from its name: modifiers then the key, joined by "+" ("Ctrl+F5",
 * "Alt+Enter", "F12", "PrintScreen", "Ctrl+Shift+P"), any case. "", "off"
 * and anything not understood: none.
 */
Chord parse(std::string_view text);
/** The chord's name, as parse() takes it; "" for none. */
std::string name(Chord chord);

/**
 * Every in-game shortcut, each with at most one chord, which no other
 * has. A key press is one only with exactly its modifiers held, so a
 * game's Ctrl+F12 stays the game's while F12 takes screenshots.
 */
class Table {
public:
    /** Reluva's defaults: Ctrl+F5, Alt+Enter, F12, Pause; the rest none. */
    Table();
    /** Gives `action` the chord, taking it from any other that had it. */
    void bind(Action action, Chord chord);
    Chord chord(Action action) const { return _chords[static_cast<size_t>(action)]; }
    /** The action whose chord this is. */
    std::optional<Action> match(uint32_t key, uint16_t mods) const;
    /**
     * The defaults with the player's settings (screenshot_key,
     * shortcut_pixels, shortcut_aspect, shortcut_slower, shortcut_faster,
     * shortcut_record); one naming another's chord is
     * left out, and "off" or one not understood unbinds it.
     */
    static Table fromSettings(const std::map<std::string, std::string> &settings);

private:
    std::array<Chord, static_cast<size_t>(Action::kCount)> _chords{};
};

/** Game Speed's steps, percent, that Slower and Faster move through. */
inline constexpr std::array<int, 8> kSpeedSteps{25, 50, 75, 100, 150, 200, 300, 400};
/**
 * The step after `percent` one way (`faster`) or the other; at the end,
 * the end. A speed between steps goes to the next one that way.
 */
int nextSpeed(int percent, bool faster);

/** What a shortcut did, shown over the game's picture for a moment. */
class Toast {
public:
    static constexpr uint64_t kShownMs = 2000;
    /** Shows `text` from `now` (ms), in place of any shown. */
    void show(std::string text, uint64_t now);
    /** The text to show at `now`; null once it's gone. */
    const std::string *visible(uint64_t now) const;

private:
    std::string _text;
    uint64_t _since = 0;
};

} // namespace reluva::shortcuts
