// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/client/console_state.h"
#include "engines/idtech3/client/scene.h"
#include "engines/idtech3/cvars.h"
#include "engines/idtech3/games.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::idtech3 {

/**
 * What differs between the games' consoles: Jedi Outcast's
 * (docs/engines/idtech3/games/jk2/systems/console.md) and Elite Force's
 * (docs/engines/idtech3/games/stvef/systems/console.md).
 */
struct ConsoleStyle {
    std::array<float, 4> line{0.509f, 0.609f, 0.847f, 1}; // the line under it, and the version
    std::array<float, 4> scrolledBack{1, 0, 0, 1};        // the carets standing for the newest line
    bool xAdjust = true;                                  // each x moved on by 640 / the screen's width
    int lineWidth = 0;                                    // characters to a printed line; 0: the screen's width / 8 - 2
    bool bigChat = true;                                  // the chat line in big characters, not small
    float notifySeconds = 3;                              // con_notifytime's default
    float conAlpha = 0;           // conAlpha's default, the background's alpha over how open it is; 0: opaque
    bool notifyOverMenus = false; // the notify lines and chat drawn while a menu has the keys
};
inline constexpr ConsoleStyle kJediOutcastConsole{};
// stvoyHM.exe 1.2 (0x408740, 0x408590, 0x4081e0) and stvoy.exe 1.2's
// and the Expansion's, which differ only in the notify time.
inline constexpr ConsoleStyle kEliteForceConsole{{1, 1, 0, 1}, {1, 1, 0, 1}, false, 78, false, 5, 1.6f, true};
inline constexpr ConsoleStyle kEliteForceSpConsole{{1, 1, 0, 1}, {1, 1, 0, 1}, false, 78, false, 3, 1.6f, true};

/** The characters a printed line holds, wrapped. */
int consoleLineWidth(const ConsoleStyle &style, int screenW);

/**
 * The engine's console as the original draws it: dropped over the top of
 * the screen, or the notify lines and the chat being typed when it's shut.
 */
struct ConsoleFrame {
    ConsoleStyle style;
    int screenW = 640; // the frame, in pixels
    int screenH = 480;
    float frac = 0; // how much of the screen it covers: 0 shut, 0.5 open
    std::string version;
    // The lines printed, oldest first, each with its colour codes;
    // wrapped to the console's width as they're drawn.
    const std::deque<std::string> *lines = nullptr;
    int scroll = 0;      // lines scrolled back from the newest
    bool typing = false; // the console has the keys: its input line shown
    std::string input;
    size_t cursor = 0;
    int fieldScroll = 0;     // the first character shown of what's typed (or the chat's)
    int fieldWidth = 78;     // characters of it shown
    bool overstrike = false; // typing over: the cursor is character 11
    bool cursorOn = true;    // the cursor's blink
    // Shut: the lines still shown over the game, oldest first.
    std::vector<std::string> notify;
    enum class Chat { kNone, kSay, kSayTeam } chat = Chat::kNone;
    std::string chatInput;
    size_t chatCursor = 0;
    int chatWidth = 30; // characters of it shown
    float conAlpha = 0; // the conAlpha setting (ConsoleStyle::conAlpha)
};

/** The shaders it's drawn with, as the renderer's materials. */
struct ConsoleShaders {
    int32_t charSet = -1; // gfx/2d/charsgrid_med
    int32_t console = -1; // the background
    int32_t white = -1;
};

/**
 * The console's pictures, in the original's 640 x 480 screen, each
 * Picture::shader one of `shaders`.
 */
std::vector<Picture> consolePictures(const ConsoleFrame &frame, const ConsoleShaders &shaders);

/**
 * The console as it stands, sliding open while `typing`, in `game`'s
 * style with the scr_conspeed and conAlpha settings; the notify lines
 * and chat are the caller's.
 */
ConsoleFrame consoleFrame(ConsoleState &console, const CvarStore &cvars, const GameInfo &game, int screenW, int screenH,
                          uint64_t nowMs, bool typing);

/**
 * A printed line as the console wraps it, `width` characters across:
 * at a word that would reach the edge, or at the edge itself. Each piece
 * after the first starts with the colour in force.
 */
std::vector<std::string> wrapConsoleLine(std::string_view text, int width);

} // namespace reluva::idtech3
