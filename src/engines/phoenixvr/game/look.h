// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Looking round a panorama with the mouse, as game.exe does (0x43e340).
// See docs/engines/phoenixvr/games/shmummy/systems/panorama.md.

#include "engines/phoenixvr/render/panorama.h"

#include <cstdint>
#include <utility>

namespace reluva::phoenixvr {

/** How the mouse moves the pointer and the view (+0x94c8; the scripts' `_CURSOR_` constants). */
enum class PointerMode {
    kSystem = 0, ///< Windows' own cursor, which moves nothing.
    kStatic = 1, ///< The pointer moves over a still view (`_CURSOR_STATIC`).
    kBound = 2,  ///< As kStatic, the view turning while it's pushed at an edge (`_CURSOR_BOUND`).
    kFollow = 3, ///< No pointer: the view turns with the mouse, coasting (`_CURSOR_FOLLOW`).
};

/**
 * The view and the pointer, stepped once a frame as game.exe's main loop
 * does (0x43ecb0). The game's speeds are per frame, and it doesn't hold its
 * frame rate, so how often to step is the caller's.
 */
class Look {
public:
    /** The mode panoramas use, `Cursor_Mode`'s (0x43ee50); kFollow at first (0x4384aa). */
    void setDefaultMode(PointerMode mode);

    /** The mode in use now, which step() picks. */
    PointerMode mode() const { return _mode; }

    /**
     * Limits the view to `yawDegrees` either side of yaw 0 and `pitchDegrees`
     * either side of level, `Set_View_Clip`'s (0x4470c0); 360 for both at first.
     */
    void setViewClip(float yawDegrees, float pitchDegrees);

    /** `Cursor_Set_Speed(n)` (0x4480a0, 0x43e1b0): kFollow's sensitivity, 128 at first; a byte. */
    void setFollowSensitivity(int n) { _followSensitivity = uint8_t(n); }

    /** Adds the mouse's motion in pixels since the last step, right and down positive. */
    void moveMouse(int dx, int dy);

    /**
     * One frame's look (0x43e340), for a `width` x `height` view. A still
     * picture (`still`) keeps the view, in kStatic; a panorama takes the
     * default mode.
     */
    void step(bool still, int width, int height);

    /**
     * The arrow keys held this frame, a degree each (0x43e9c0); the game
     * reads them only in its state 2 (+0xc), which is still open.
     */
    void arrowKeys(bool left, bool right, bool up, bool down);

    /** Numeric-pad + (`in`) or -: 5° of zoom within 45° to 100° (0x43eb80). */
    void zoom(bool in);

    /** Puts the view at `view`, the pointer looking where the view does. */
    void setView(const ViewAngles &view);

    /** Where the view looks. */
    const ViewAngles &view() const { return _view; }

    /**
     * Puts the pointer on the direction (yaw, pitch) at once, for tools and
     * tests: following, the view turns to it; on a still or bound, the
     * pointer moves to it if it's in sight, else the view turns to it too.
     * False with Windows' cursor, which Reluva doesn't place.
     */
    bool pointAt(float yaw, float pitch, int width, int height);

    /** Where the pointer is, -1 at the view's left or top to 1 at its right or bottom. */
    ///@{
    float pointerX() const { return _pointerX; }
    float pointerY() const { return _pointerY; }
    ///@}

    /** The direction under the pointer, as hot spots are tested (0x4497a0). */
    ///@{
    float pointerYaw() const { return _pointerYaw; }
    float pointerPitch() const { return _pointerPitch; }
    ///@}

    /**
     * Where the pointer will be once the mouse's motion since the last step
     * is taken, as the next step moves it in kStatic and kBound (0x43e881,
     * 0x43e56f), before kBound's edges; in the other modes, where it is.
     * For drawing between steps, so the pointer doesn't wait for one.
     * @return x and y, -1 to 1 as pointerX() and pointerY()
     */
    std::pair<float, float> pointerAhead() const;

private:
    void setMode(PointerMode mode);
    void movePointer(int width, int height);
    void clip();

    PointerMode _default = PointerMode::kFollow;
    PointerMode _mode = PointerMode::kFollow;
    ViewAngles _view;
    float _yawClip = 6.2831855f;
    float _pitchClip = 6.2831855f;
    int _dx = 0;
    int _dy = 0;
    float _pointerX = 0;
    float _pointerY = 0;
    float _pointerYaw = 0;
    float _pointerPitch = 1.5707964f;
    // kBound's turning, in sixteenths of a degree a frame (+0x54, +0x58).
    float _turnYaw = 0;
    float _turnPitch = 0;
    // kFollow's, the same (+0x94bc, +0x94c0).
    float _followYaw = 0;
    float _followPitch = 0;
    uint8_t _followSensitivity = 128; // +0x9496
};

} // namespace reluva::phoenixvr
