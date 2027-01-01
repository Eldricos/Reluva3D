// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/model.h"
#include "engines/gamepp/snapshot.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace reluva::gamepp {

/**
 * What can be heard of a mission: which files go with what happens to
 * whom, and which of those asked for are played, in what order
 * (docs/engines/gamepp/systems/sound.md). It plays nothing itself.
 */
class SoundEnvironment {
public:
    enum class Kind { kEffects, kSpeech };

    /** A file for something that happens to someone. Several for the same are chosen from by chance. */
    struct Sound {
        int32_t situation = 0;
        int32_t whose = 0;
        std::string file;
        int32_t priority = 0;
        float volume = 1;
        /** How far from the camera it's for. It fades towards `far`; both the same, it's the same everywhere. */
        ///@{
        float near = 0;
        float far = 0;
        ///@}
        void keep(Snapshot &s) { s(situation, whose, file, priority, volume, near, far); }
    };
    /** One to be played now. */
    struct Playing {
        std::string file;
        int32_t situation = 0;
        int32_t whose = 0;
        float volume = 1;
        float pan = 0;      ///< -1, the left, to 1.
        uint32_t delay = 0; ///< Frames of quiet after it.
        void keep(Snapshot &s) { s(file, situation, whose, volume, pan, delay); }
    };

    /** Forgets a kind's sounds. */
    void clear(Kind kind) { _kinds[size_t(kind)] = {}; }
    void add(Kind kind, const Sound &sound);
    /** Asks for one; nothing where there's none for it, or the place is too far. */
    void play(Kind kind, int32_t situation, int32_t whose, const Model::Vec3 &place, uint32_t delay,
              std::mt19937 &generator);

    void setCamera(const Model::Vec3 &place) { _camera = place; }
    void setCameraYaw(int32_t yaw) { _yaw = yaw; }

    /** The effects to play of those asked for since the last time. */
    std::vector<Playing> effects();
    /**
     * Starts the next line of speech if the last has ended.
     * @param frame Now, by any clock that always goes on.
     * @param start Plays one, and gives how many frames it lasts; 0 for one that isn't there.
     */
    void speak(uint64_t frame, const std::function<uint32_t(const Playing &)> &start);
    /** The line being spoken; nullptr for none. */
    const Playing *speaking() const { return _speaking ? &*_speaking : nullptr; }
    /**
     * How loud a sound is that a script plays at a place by itself, and not
     * through the lists: not by how far the camera is, but the map's corner,
     * as the program never says where it's heard from (0x6ae1f0).
     * @param far Where it's no longer heard.
     */
    static float loudnessAt(const Model::Vec3 &place, float far);
    /** Ends it, and with `waiting` those asked for too. */
    void stopSpeech(bool waiting);

    void keep(Snapshot &s) { s(_kinds, _camera, _yaw, _speaking, _until); }

private:
    static constexpr size_t kPriorities = 16;
    struct Sounds {
        /** By situation and whose, then by how near. */
        std::map<std::pair<int32_t, int32_t>, std::vector<std::vector<Sound>>> sounds;
        std::array<std::vector<Playing>, kPriorities> asked; ///< The oldest first.
        void keep(Snapshot &s) { s(sounds, asked); }
    };
    /** How loud, and from which side; false if it's out of its range. */
    bool hear(const Sound &sound, const Model::Vec3 &place, Playing &out) const;
    /** Takes the next to be played; those of the first priority wait for their turn. */
    static std::optional<Playing> next(Sounds &of, bool firstToo);
    static void dropUnplayed(Sounds &of);

    std::array<Sounds, 2> _kinds;
    Model::Vec3 _camera{};
    int32_t _yaw = 0;
    std::optional<Playing> _speaking;
    uint64_t _until = 0;
};

} // namespace reluva::gamepp
