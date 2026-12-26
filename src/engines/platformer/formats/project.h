// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/platformer/formats/text_file.h"

#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/** The file that makes a folder a game of this engine's. */
constexpr const char *kProjectFile = "game.ini";
/** A game's folders: its levels and maps, its music, and its own sounds. */
///@{
constexpr const char *kLevelsFolder = "levels";
constexpr const char *kMusicFolder = "music";
constexpr const char *kSoundsFolder = "sounds";
///@}

/**
 * The files a game's sounds can be, as Reluva's sound decoder reads them
 * (audio/decode.h): a sound is looked for with each in turn.
 */
constexpr std::array<const char *, 5> kSoundExtensions = {".wav", ".ogg", ".flac", ".mp3", ".voc"};
/**
 * The files a game's music can be, told by their extensions: MIDI, tracker
 * modules, and recorded tunes, as audio/ reads each.
 */
///@{
constexpr std::array<const char *, 2> kMidiExtensions = {".mid", ".midi"};
constexpr std::array<const char *, 4> kTrackerExtensions = {".mod", ".s3m", ".xm", ".it"};
constexpr std::array<const char *, 11> kMusicExtensions = {".mid", ".midi", ".mod", ".s3m", ".xm", ".it",
                                                           ".ogg", ".flac", ".mp3", ".wav", ".voc"};
///@}

/** Whether a file's extension, in any case, is one of `extensions`. */
template<size_t N>
bool hasExtensionOf(const std::filesystem::path &file, const std::array<const char *, N> &extensions) {
    std::string ext = file.extension().string();
    for (char &c : ext)
        c = char(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    for (const char *e : extensions)
        if (ext == e)
            return true;
    return false;
}

/**
 * How the player moves: speeds in 16ths of a pixel each of the game's
 * ticks (60 a second), accelerations in those each tick, times in ticks.
 * A game can change any of them in its game.ini's [player].
 */
struct Tuning {
    int walk = 24;      // the speed walking
    int air = 2;        // how quickly the speed in the air changes towards walk
    int jump = 56;      // the speed going up, jumping
    int jumpHold = 10;  // the longest the jump keeps that speed while held
    int coyote = 6;     // after walking off an edge, the ticks in which a jump pressed still jumps; 0: none
    int jumpBuffer = 6; // the ticks before landing in which a jump pressed in the air jumps on landing; 0: none
    int gravity = 4;    // added to the speed down each tick
    int maxFall = 72;   // the fastest fall
    int pogo = 52;      // a bounce on the pogo stick
    int pogoHigh = 62;  // a bounce with jump held
    int pogoHold = 14;  // the longest a bounce keeps its speed while jump is held
    int climb = 16;     // up a pole
    int slide = 40;     // down a pole
    int shot = 80;      // a shot's speed
    int shotTicks = 90; // how long a shot flies, at most
    int conveyor = 12;  // the speed a conveyor tile carries what stands on it
    int spring = 80;    // the speed up off a spring tile
    int swim = 20;      // the speed up of a stroke, jump pressed in water
    int waterWalk = 12; // the speed walking, and the most steered to, in water
    int waterGravity = 1;
    int waterFall = 16; // the fastest sinking; a faster fall slows to it

    /** Equal when every field is. */
    bool operator==(const Tuning &) const = default;
};

/**
 * How the view follows the player (docs/engines/platformer/systems/physics.md#the-view):
 * distances in pixels, times in ticks, places in the view in percent of
 * its width or height. A game can change any of them in its game.ini's [view].
 */
struct ViewTuning {
    int lead = 48;      // how far ahead of the player, the way they face, the view keeps in its middle
    int leadTurn = 24;  // the ticks they face the other way before it looks that way
    int leadSpeed = 3;  // the most a tick the lead, and the falling lead, move: eased, an eighth of the way
    int zone = 20;      // the width of the view's middle, where the point ahead is kept, in percent
    int standAt = 60;   // where the feet settle, standing, from the view's top in percent
    int settle = 6;     // standing, the view moves a settle'th of the way there each tick, a pixel at least
    int top = 20;       // the least, in percent, between the head and the view's top
    int bottom = 15;    // the least, in percent, between the feet and the view's bottom
    int fastFall = 32;  // falling at least this fast, in units a tick, the view leads down
    int fallShows = 64; // until this much shows below the feet
    int lookAfter = 20; // the ticks up or down is held before the view looks that way
    int lookUp = 64;
    int lookDown = 72;
    int lookSpeed = 3; // the pixels a tick looking moves the view

    /** Equal when every field is. */
    bool operator==(const ViewTuning &) const = default;
};

/** What a difficulty changes: a game's game.ini's [easy], [normal] or [hard]. */
struct SkillTuning {
    int extraLives = 0;     // added to game.ini's lives at a new game's start, at least 1 left
    int extraAmmo = 0;      // added to its ammo, at least 0 left
    int enemySpeed = 100;   // the enemies' speeds across, in percent
    int extraShots = 0;     // added to each enemy's shots to stun, at least 1 left
    int dartInterval = 100; // each shooter's interval, in percent

    /** Equal when every field is. */
    bool operator==(const SkillTuning &) const = default;
};

/** Each difficulty's settings when game.ini doesn't change them: Easy kinder, Hard quicker. */
constexpr std::array<SkillTuning, 3> kSkillDefaults = {SkillTuning{2, 5, 75, 0, 150}, SkillTuning{},
                                                       SkillTuning{0, 0, 125, 0, 75}};

/** A game made with the engine: its game.ini (docs/engines/platformer/formats/game-ini.md). */
struct Project {
    std::string title = "Untitled Game";
    std::string author;
    std::string start = "world.lvl"; // the map or level a new game starts in, in levels/
    int lives = 3;                   // at the start of a game
    int extraLife = 20000;           // a life each time the score passes a multiple of this; 0: never
    int dropsForLife = 100;          // a life for collecting this many drops; 0: never
    int ammo = 5;                    // shots at the start of a game
    int goalCount = 0;               // goal items to collect to win; 0: the game is won otherwise
    std::string goalName = "goal items";
    std::string titleMusic; // files in music/
    std::string mapMusic;
    bool editor = true;     // whether the main menu offers the level editor
    int timeBonus = 10;     // points at a level's end for each second left of its par
    int secretBonus = 1000; // points at a level's end for each secret area found in it
    int itemsBonus = 0;     // points at a level's end for every item in it collected; 0: none
    int demoWait = 20;      // seconds on the title screen before a demo plays; 0: none
    Tuning tuning;
    ViewTuning view;
    std::array<SkillTuning, 3> skills = kSkillDefaults; // by Skill
    UnusedLines unused; // [game]'s, [player]'s and [view]'s keys and the sections the engine doesn't know

    /** Equal when every field is. */
    bool operator==(const Project &) const = default;
};

/** A difficulty's settings, by its Skill; one out of range is Normal's. */
inline const SkillTuning &skillTuning(const Project &project, int skill) {
    return project.skills[skill >= 0 && skill < 3 ? size_t(skill) : 1];
}

/**
 * Whether `text` is a game.ini of this engine's: a [game] section saying
 * `engine=platformer`. Read for every folder the launcher looks in.
 */
bool isProjectText(std::string_view text);

/**
 * Reads a game.ini; other keys of [game], [player], [view] and the
 * difficulties' sections, and other sections,
 * are kept in Project::unused. @return An error naming the line at fault.
 */
Error parseProject(std::string_view text, Project &out);

/** A game.ini as parseProject reads it back. */
std::string writeProject(const Project &project);

/** Reads a game's game.ini from its folder. */
Error loadProject(const std::filesystem::path &dir, Project &out);

/**
 * The files in a game's levels/, music/ and own folder, of the kinds it
 * reads from each (.lvl, kMusicExtensions, .png), that it can't use for their names
 * (plainFileName), each with its folder (`levels/Level 2.lvl`), in order.
 */
std::vector<std::string> badlyNamedFiles(const std::filesystem::path &gameDir);

/** Why a file can't be used for its name, as a sentence that starts with it. */
std::string badFileName(const std::string &file);

} // namespace reluva::platformer
