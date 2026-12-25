// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/subtitles.h"
#include "engines/stharbinger/formats/resources.h"
#include "engines/stharbinger/platform.h"

#include <atomic>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace reluva::stharbinger {

/** The game's screen size, in pixels. */
///@{
const int kScreenWidth = 640;
const int kScreenHeight = 480;
///@}

/** The game's settings (difficulty, autosave, the last save shown), in its save folder. */
inline constexpr const char *kSettingsFile = "dlas.ds9";

/**
 * A fault in the game's data that the game can't go on from: thrown by
 * fatal(), and returned by the Engine's run() as its Error.
 */
class FatalError : public std::runtime_error {
public:
    /** The message says what the fault is. */
    explicit FatalError(const std::string &message) : std::runtime_error(message) {}
};

/** Throws a FatalError with the printf-style message (up to 1023 characters). */
[[noreturn]] void fatal(const char *fmt, ...)
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;

/**
 * How the game runs: the launcher's settings for it (stharbinger.cpp lists
 * them, under "Developer" for those that aren't part of the game), or
 * reluva-tool's options.
 */
struct Options {
    std::vector<std::string> paths; // the game's folders: an install, a CD or both CDs
    // Developer: start in this scene (a name or CC.ALL slot), with every
    // variable at 0, so later scenes may not behave as in a playthrough.
    // The viewer's one-video mode takes a video in DS9 here instead
    // (INTRO/VNM.SMK).
    std::string startScene;
    std::string resumeSave; ///< Launcher-selected local save, mutually exclusive with developer starts.
    // Developer: keys and options that aren't part of the game (F2 hotspots,
    // F10 variables, the scene in the title bar).
    bool debug = false;
    bool original = false; // none of the added conveniences: exactly as the original plays
    // The mod profile played, frozen for the run; null for the game as it is.
    std::shared_ptr<const ContentSession> content;
    // The files its mods' scripts wrote, by their mods' layers.
    ContentScriptFolders scripts;
    // A translation pack's folder, where the profile has none (the tools').
    std::filesystem::path translation;
    // Where a translation's files are written, emptied first; a folder of
    // the system's temporary one if empty.
    std::filesystem::path translationFolder;
    // The subtitles' setting where the profile has none (the tools'): off, on, speaker.
    std::string subtitles;
};

/**
 * Star Trek: Deep Space Nine - Harbinger: the game's data, and the game
 * (Game, the scene scripts) run on it.
 */
class Harbinger {
public:
    /** `system` must outlive it. */
    Harbinger(Platform *system, Options options);

    /** Runs the game until the player quits; FatalError on a fault in its data. */
    void run();
    /** Writes what the game data holds (scenes, dialogues, credits) to stdout. */
    void printInfo();

    /** The platform, the options and the data the game runs with. */
    ///@{
    Platform *getSystem() const { return _system; }
    const Options &getOptions() const { return _options; }
    Resources &getResources() { return _resources; }
    ///@}
    /** Every scene, in CC.ALL's order; empty until initResources(). */
    const std::vector<Scene> &getScenes() const { return _scenes; }
    /** Whether the player has asked to leave. */
    bool shouldQuit() const { return _system && _system->quitRequested(); }

    /**
     * Index into getScenes() of the scene with this name (ignoring case) or,
     * failing that, CC.ALL slot number; -1 if none.
     */
    int findScene(const std::string &nameOrSlot) const;
    /** Index into getScenes() of the scene with this SCENE number (as NEWSCENE gives it); -1 if none. */
    int findSceneByNumber(int number) const;

    /**
     * Opens the game folders and loads the scene scripts (run() and
     * printInfo() call it; tests may call it directly). FatalError if the
     * scripts can't be read.
     */
    void initResources();

    /** The conversations' lines told as they're said; null where no subtitles are shown. */
    SubtitleTrack *getSubtitles() const { return _subtitles.get(); }
    /** The game's clock, as the subtitles are told by (Game's milliseconds). */
    void setSubtitleClock(uint32_t millis) { _subtitleClock->store(millis); }

private:
    // The subtitles over the picture, from the pack's lines and the game's own.
    void startSpokenSubtitles();

    Platform *_system;
    Options _options;
    Resources _resources;
    std::vector<Scene> _scenes;
    std::shared_ptr<SubtitleTrack> _subtitles;
    // Read by the overlay where the picture is shown.
    std::shared_ptr<std::atomic<uint32_t>> _subtitleClock = std::make_shared<std::atomic<uint32_t>>(0);
};

} // namespace reluva::stharbinger
