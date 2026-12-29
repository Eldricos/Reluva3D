// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The English Reluva shows in Midtown Madness 2 of its own, not the
// game's: its menus' hints and fields, the network's messages, the race's
// words where the game has none. A translation pack's table for it is
// reluva.txt's (T42), each line keyed by its English, %1 to %9 standing for
// what's put in it. The game's own words are mmlang.dll's (GameStrings::get);
// their English fallbacks aren't here, as the release's mmlang.dll has a
// line for each.

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace reluva::age {

/** The name translated lines of Reluva's own are read from, among the game's files. */
inline constexpr std::string_view kOwnTextFile = "reluva.txt";

/** Every line of Reluva's own, in the order its table lists them. */
inline constexpr std::array kOwnText = {
    // the front end's
    "Player",
    "%1 (Professional)",
    "%1 (Amateur)",
    "%1 (Pro)",
    "%1 (locked)",
    "Changed: not recorded",
    "Best: 1st",
    "Best: 2nd",
    "Best: 3rd",
    "Best: %1th",
    "Left/Right: the city, the lesson   Enter: the garage",
    "Manual",
    "Automatic",
    "Up/Down, Left/Right, Enter, Esc; U: everything open (on)",
    "Up/Down, Left/Right, Enter, Esc; U: everything open (off)",
    // the options
    "Default output",
    "Full Screen",
    "Window",
    "Enter: change it",
    "Left/Right: which key",
    "Backspace: none",
    "Esc: as it was",
    "Press a key",
    "None: this is Reluva",
    "No replays saved yet",
    "Up/Down, Left/Right, Enter, Esc",
    "NO GAME CONTROLLER",
    "IS CONNECTED.",
    "USE IT ANYWAY?",
    // the drivers' records
    "1st",
    "2nd",
    "3rd",
    "4th",
    "5th",
    "6th",
    "7th",
    "8th",
    "Race                       Amateur          Professional",
    "Race                       Amateur              Professional",
    // the network's menus
    "Morning",
    "Noon",
    "Evening",
    "Night",
    "Clear",
    "Cloudy",
    "Fog",
    "Rain",
    "%1 minutes",
    "%1 is the host now",
    "The host plays other files than yours: other mods, their order or the game's release",
    "%1 plays other files than yours: other mods, their order or the game's release",
    "The session is full",
    "The game has started: wait for the lobby",
    "The password is wrong",
    "The host plays only with players who have its files: the same mods, in the same order",
    "The host didn't answer",
    "The network is not available",
    "Playing on this computer only: %1",
    "no network",
    "Can't find the meeting server %1",
    "Can't find %1",
    "Listed at the meeting server %1: players there can join",
    "The meeting server %1 isn't answering",
    "%1: for players on the Internet, pass UDP port %2 on to this computer by hand",
    "The router passes the port on (%1): players on the Internet join %2",
    "this computer's Internet address",
    "%1 pts",
    "%1 laps",
    "No limit",
    "%1 points",
    "%1, %2",
    "Player          Car                 Team      Ready  Ping",
    "Player          Car                           Ready  Ping",
    "yes",
    "Session          Players  Event           Ping",
    "None on this network yet. JOIN to give an address.",
    "via server",
    " (playing)",
    " (password)",
    " (other version)",
    "MEETING SERVER",
    "When players can't reach each other",
    "Can't find that server",
    "Asking the server...",
    "%1 session(s) there",
    "Port %1 unless given",
    "Up/Down, Left/Right, Enter, Esc; type in the boxes",
    // the results
    "Blitz",
    "Circuit",
    "Checkpoint",
    "Crash Course",
    "Cruise",
    "Failed",
    "Time %1",
    "Penalty %1 s",
    // the controls' list
    "Controls (F1 to go on)",
    // the race
    "Busted! %1",
    "Game over!",
    "Wrecked! Game over!",
    "Lesson passed",
    "Lesson failed",
    "PENALTY %1 s",
    "Enter: next lesson   R: restart lesson   Esc: back to the menu",
    "R: restart lesson   Enter: back to the menu",
    "racing",
    "Enter: back to the menu   I: instant replay",
    "Enter: everyone back to the lobby",
    "Waiting for the host (Esc: leave the session)",
    "POLICE CHASING",
    // the cruise and the stunt
    "Busted!",
    "Wrecked!",
    "You fell in!",
    "%1 m from the end",
    // a network race
    "The gold is back where it started",
    "%1 won",
    "Waiting for the host",
    "%1  (%2)",
    "LEFT %1",
    "TIME %1",
    // a replay
    "This replay has gone its own way from %1: Reluva has changed since it was saved",
    "Saved as \"%1\"",
    // the keys' names
    "Up",
    "Down",
    "Left",
    "Right",
    "Space",
    "Enter",
    "Tab",
    "Backspace",
    "Insert",
    "Delete",
    "Home",
    "End",
    "Page Up",
    "Page Down",
    "Left Shift",
    "Right Shift",
    "Left Ctrl",
    "Right Ctrl",
    "Left Alt",
    "Right Alt",
    "Keypad Enter",
    "Keypad .",
    "Keypad %1",
    "Key %1",
};

/**
 * One of kOwnText's lines, named by its English: a line that isn't in the
 * table doesn't compile, so the table and what's shown can't part.
 */
class OwnLine {
public:
    // NOLINTNEXTLINE(google-explicit-constructor): named by its English where it's shown
    consteval OwnLine(const char *english) : _index(indexOf(english)) {}
    std::string_view english() const { return kOwnText[_index]; }

private:
    static consteval size_t indexOf(std::string_view english) {
        for (size_t i = 0; i < kOwnText.size(); ++i)
            if (std::string_view(kOwnText[i]) == english)
                return i;
        // Not a constant expression, so not compiled: add the line to kOwnText.
        throw "not one of kOwnText's lines";
    }
    size_t _index;
};

/** reluva.txt as Reluva has it: its English, a line each. */
std::string ownTextFile();

} // namespace reluva::age
