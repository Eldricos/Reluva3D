// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/formats/eal.h"

#include "audio/mixer.h"
#include "audio/reverb.h"

#include <cstdint>
#include <memory>
#include <string>

namespace reluva {
class SearchSet;
}

namespace reluva::idtech3 {

// How a sound is muffled on its way to the listener, as EAX 3.0 gives it
// to a source (EAX Manager works it out from a level's geometry): levels
// in mB, ratios 0..1 (room's 0..10).
struct SourcePath {
    int32_t obstruction = 0;        // the direct path's highs
    float obstructionLFRatio = 0;   // ... its lows, as a part of that
    int32_t occlusion = 0;          // the direct path's highs and the reverb's
    float occlusionLFRatio = 0.25f; // ... their lows, as a part of that
    float occlusionRoomRatio = 1.5f;
    float occlusionDirectRatio = 1; // the engine leaves it at its default
};

// The mixer's two paths for it: the direct path down by obstruction and
// occlusion (times the direct ratio), the reverb's by occlusion times the
// room ratio; the lows by the LF ratios' parts *(inferred)*: EAX's SDK
// describes them, not how a card applies them.
audio::Mixer::RoomPaths sourceFilter(const SourcePath &path);

// EAX 3.0's "underwater" preset (environment 22), which Jedi Outcast sets
// while the listener is underwater: its values as Creative published
// them.
audio::ReverbSettings underwaterEnvironment();

// Jedi Outcast's morph between environments (0x4290b0, which each of the
// morph's steps calls, 0x428fd0): `ratio` of the way from `from` to `to`.
// Values that are the same stay; sizes, times, ratios and references
// move geometrically, levels and depths linearly (levels made whole), the
// pans linearly once made at most 1 long; the environment becomes 26 (undefined), the flags those
// both have, the delays at most EAX's longest.
audio::ReverbSettings interpolateEnvironment(const audio::ReverbSettings &from, const audio::ReverbSettings &to,
                                             float ratio);

// The DS3D point EAX Manager's files use for a point in the game's world.
inline Vec3f ds3dPoint(const Vec3f &p) {
    return {p[0], p[2], p[1]};
}

/**
 * What Jedi Outcast asks Creative's EAX Manager (EaxMan.dll) about a level
 * with an `.eal` file: the listener's room and its environment, and how
 * the rooms and obstacles between a sound and the listener muffle it.
 * Points are DS3D's (ds3dPoint).
 */
class EaxRooms {
public:
    explicit EaxRooms(std::shared_ptr<const EalFile> file) : _file(std::move(file)) {}
    const EalFile &file() const { return *_file; }

    /// The room `point` is in, by the file's BSP tree (0x100048c0); -1 if
    /// none.
    int32_t room(const Vec3f &point) const;
    /// GetEnvironmentAttributes (0x10002580): -1 the file's default; nullptr
    /// for an id it doesn't have.
    const audio::ReverbSettings *environment(int32_t id) const;
    /// GetListenerDynamicAttributes (0x10002810): the environment of the
    /// listener's room (-1 the default). With `lock`, the room and point are
    /// kept for source() to measure from.
    int32_t listenerEnvironment(const Vec3f &point, bool lock);
    /// GetSourceDynamicAttributes (0x100028a0): what lies between the room
    /// a sound at `point` is in and the listener's last locked room, and
    /// within one room, the obstacles round which it is diffracted.
    SourcePath source(const Vec3f &point) const;

private:
    // The diffraction past the edge of `box` nearest the line, through
    // `hit` on its face (0 zmin, 1 zmax, 2 ymax, 3 ymin, 4 xmin, 5 xmax).
    int32_t diffraction(const Vec3f &source, Vec3f hit, int face, const EalFile::Box &box) const;

    std::shared_ptr<const EalFile> _file;
    int32_t _listenerRoom = -1;
    Vec3f _listenerPoint{};
};

// A level's rooms, `eagle/<map>.eal`, as Jedi Outcast loads them when its
// sound starts for the level (0x423b70); nullptr if it has none.
std::shared_ptr<EaxRooms> loadLevelRooms(const SearchSet &files, const std::string &map);

} // namespace reluva::idtech3
