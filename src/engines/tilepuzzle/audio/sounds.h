// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::tilepuzzle {

/** The folder in a game's own with the sounds it has instead of the engine's. */
constexpr const char *kSoundsFolder = "sounds";

/**
 * The game's sounds: square waves, as a PC's speaker had them, but for
 * those the game has files of its own for, named as
 * docs/engines/tilepuzzle/formats/sounds.md says.
 */
class Sounds {
public:
    /** Plays through `mixer`, which has to outlive it. */
    Sounds(audio::Mixer &mixer, std::filesystem::path folder);

    /** Reads the game's own sounds again: their files may have changed. */
    void reload();
    /** Plays what goes with a tick's `happening` bits. */
    void play(uint32_t happened);
    /** A menu's tick, and a move taken back. */
    ///@{
    void tick();
    void rewind();
    ///@}

    /**
     * Writes the engine's own sounds into a game's folder as WAV files, to
     * be changed, but for those the game has already.
     * @param written How many were.
     */
    static Error writeOwn(const std::filesystem::path &folder, int &written);
    /** Whether a file is one of a game's own sounds, by its name from the game's folder. */
    static bool isOwn(std::string_view file);
    /** What's wrong with a game's own sounds, a line each: files that are no sound of the game's, or can't be used. */
    static std::vector<std::string> problems(const std::filesystem::path &folder);

private:
    // The sounds, the first played of several at once first.
    enum class Effect {
        kDied,
        kWon,
        kBlast,
        kExit,
        kTeleport,
        kSplash,
        kBurn,
        kFuse,
        kDoor,
        kSnap,
        kGates,
        kLight,
        kRobbed,
        kTreasure,
        kPlaced,
        kPipe,
        kLever,
        kGem,
        kKey,
        kCrumble,
        kSpit,
        kDart,
        kDig,
        kPush,
        kTick,
        kRewind,
        kCount
    };
    using Effects = std::array<std::shared_ptr<const audio::Sound>, size_t(Effect::kCount)>;
    static const Effects &engineEffects();
    static Effects ownEffects(const std::filesystem::path &folder, std::vector<std::string> *problems);
    void play(Effect effect);

    audio::Mixer &_mixer;
    std::filesystem::path _folder;
    Effects _effects;
    audio::SoundHandle _playing = audio::kNoSound;
};

} // namespace reluva::tilepuzzle
