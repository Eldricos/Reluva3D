// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The cinematics' camera as the program moves it: the cineractive
// director's shots along the map's paths or between objects, their paths'
// curve and pace, the camera they make, and the screen's fade the missions
// start with them. See docs/engines/stlegacy/systems/camera.md.

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace reluva::stlegacy {

struct SolPath;

using Vec3 = std::array<float, 3>;

/** A camera's place and axes, as the program keeps its matrix: right, up, forward, then the place. */
struct CameraFrame {
    Vec3 right = {1, 0, 0};
    Vec3 up = {0, 1, 0};
    Vec3 forward = {0, 0, 1};
    Vec3 at = {0, 0, 0};
};

/**
 * The frame at `eye` looking along `direction` (0x59ec10): right is
 * across the world's y, or the world's x when the direction is all but
 * straight up or down (its level parts' squares under 0.02).
 */
CameraFrame lookAlong(const Vec3 &eye, const Vec3 &direction);

/** Where a path's curve is, and which way it goes there, at a share of its legs (0x61fc00). */
struct PathSample {
    Vec3 at = {0, 0, 0};
    /** The curve's derivative by the share: a leg's length, or so, a whole. */
    Vec3 tangent = {0, 0, 0};
    /** Past its last point, or no curve: the track's done. */
    bool done = true;
};
/**
 * A path's curve at `progress` legs past its point `start` (0x61fc00):
 * a Hermite curve through its points, each point's tangent the way from
 * the one before to the one after, as long as the leg (0x61f480), the
 * ends' made by reflecting the next point; a path of type 2 closes on
 * itself. `relative` takes the point before `start` off, as the
 * director's offsets' tracks have it.
 */
PathSample samplePath(const SolPath &path, int type, int start, float progress, bool relative);

/**
 * How much faster each of a path's legs is gone along for +0x524's flag
 * (0x621ba0): the first leg's length over each's, the last's to the
 * first point, so that the camera goes at one pace; empty for a path
 * under two points.
 */
std::vector<float> evenPace(const SolPath &path);
/**
 * A step of `step` legs along a path at its legs' own pace (0x620460):
 * each leg's share of it scaled by `pace`, the last pace kept past the
 * path's end (a closed path's taken round).
 * @return How far the progress goes, from `progress`.
 */
float pacedStep(const std::vector<float> &pace, bool closed, float progress, float step);

/** An object's place and forward, as the director asks of it; false for none live with a model. */
using CameraObject = std::function<bool(int32_t id, Vec3 &at, Vec3 &forward)>;

/**
 * The cineractive director ([0x7cf754], 0x620170): its four tracks, the
 * camera's place, what it looks at and an offset for each, and how they
 * make the camera (0x61f950). A cinematic's start makes it (+0x4dc,
 * 0x620630) and its end deletes it (+0x52c, 0x621ac0).
 */
class Cineractive {
public:
    /** What a track follows (its +0x38). */
    enum class Mode { kNone = 0, kPoint = 1, kObject = 2, kPath = 3, kFollow = 4 };
    /** A track (CameraTrack, 0x5c bytes). */
    struct Track {
        Mode mode = Mode::kNone;
        float progress = 0;            // +4: legs past its start
        Vec3 at = {0, 0, 0};           // +8
        Vec3 tangent = {0, 0, 0};      // +0x14: the object's forward, or the path's way
        Vec3 point = {0, 0, 0};        // +0x3c
        int32_t object = 0;            // +0x48
        const SolPath *path = nullptr; // +0x4c
        int pathType = 0;              // the path's +0: 2 closes it
        bool relative = false;         // +0x50
        int start = 0;                 // +0x54
        bool done = true;              // +0x59
    };

    /**
     * Made for a script (the mission's, or 0): the script is held until
     * the director lets it go, as 0x61f130 holds it at the start.
     */
    explicit Cineractive(uint32_t script);

    /** The script the camera is held for, and whether it holds it (its +4 and +0). */
    uint32_t script() const { return _script; }
    bool holding() const { return _holding; }
    /**
     * The camera taken for a script (0x61f230): another's is let go without
     * being let on. @return Whether the script is newly held, to suspend.
     */
    bool take(uint32_t script);
    /** The script let go when the shot is done (0x61f1b0). @return The script to let on, or 0. */
    uint32_t release();

    /** +0x4f4's shot (0x6218d0): the eye along a path at `speed` legs a second, looking at an object. */
    void shotAlong(const SolPath &path, int type, float speed, int32_t target, const CameraObject &objects);
    /** +0x504's shot (0x621510): the eye at one object, looking at another. */
    void shotBetween(int32_t eye, int32_t target, const CameraObject &objects);
    /** +0x4e4 (0x620c80): the eye's offset, turned by the eye's track's way when `turned`. */
    void eyeOffset(const Vec3 &offset, bool turned, const CameraObject &objects);
    /** +0x524 (0x621d00): the eye's path gone along at one pace, or its legs' own. */
    void setEvenPace(bool even);

    /**
     * The director's update after the world's part (0x620720): the tracks
     * moved on by `dt` and the camera made; then done() is whether every
     * track is.
     */
    void step(float dt, const CameraObject &objects);
    /** Whether all four tracks are done: isCineractiveDone. */
    bool done() const;
    /** The camera as the director made it last (its +0x34). */
    const CameraFrame &camera() const { return _camera; }
    const Track &track(int i) const { return _tracks[size_t(i)]; }
    /** Whether the eye's path is gone along at one pace (+8). */
    bool even() const { return _even; }

private:
    std::array<Track, 4> _tracks;                // the eye, what it looks at, and their offsets (+0x24 to +0x30)
    std::array<float, 4> _speeds = {0, 0, 0, 0}; // +0x64 to +0x70
    std::vector<float> _pace;                    // +0x18: each leg's
    uint32_t _script = 0;
    bool _holding = false;
    bool _even = false;        // +8
    bool _lookAlong = true;    // +9: along the eye's way, not at a target
    bool _alongOffset = false; // +0xa: the offset's way rather than the eye's
    bool _turnEye = false;     // +0xb
    bool _turnTarget = false;  // +0xc
    float _clock = 0;          // +0x80
    CameraFrame _camera;

    void evaluate(Track &t, const CameraObject &objects) const;
    void reset(const CameraObject &objects);
    void apply();
};

/**
 * The screen's fade (ScreenFade, the static at 0x798b80): +0x484 darkens
 * it to black or white over some seconds (0x50cf30), +0x488 clears it
 * from dark (0x50cf60), +0x48c takes it off (0x50cfa0). The program moves
 * it on each frame drawn, by the frame's time, not the game's passes.
 */
struct ScreenFade {
    /** 0 none, 1 to dark, 2 to clear (+0x254). */
    int state = 0;
    bool white = false;  // +0x258
    float alpha = 0;     // +0x25c: how dark
    float rate = 0;      // +0x260: a cycle's change
    float seconds = 1;   // +0x264
    float delay = 0;     // +0x268
    uint32_t script = 0; // +0x26c: held until it's over

    /** +0x484 (`out`) or +0x488, after `after` seconds; `holding` is the script let on when it's over. */
    void start(bool out, float overSeconds, float after, bool toWhite, uint32_t holding);
    void clear();
    /**
     * A frame of `dt` seconds: its update (0x50cea0), then its drawing
     * (0x50cfc0), which moves it on. @return The script to let on, when
     * it's over, or 0.
     */
    uint32_t step(float dt);
};

} // namespace reluva::stlegacy
