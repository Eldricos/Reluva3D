// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/ishell/formats/document.h"

#include <filesystem>
#include <string>

namespace reluva::ishell {

/** A place to look around in (cVRElement): a QuickTime VR scene. */
class Panorama {
public:
    /** The node a scene begins in, for goToNode(). */
    static constexpr int kDefaultNode = -2;
    /** Opens a scene for the element that shows it. Not read yet: it always fails. */
    Error open(const std::filesystem::path &file, const Object &element);
    /** The size of its picture. */
    ///@{
    int width() const { return 0; }
    int height() const { return 0; }
    ///@}
    /** What's seen now; null without a picture. */
    const Surface *view() { return nullptr; }
    /** Moves on what's moving; whether the picture has changed. */
    bool idle(double now) { return now < 0; }
    /** Goes to a node by its number, if there's one. */
    ///@{
    bool hasNode(int node) const { return node < kDefaultNode; }
    void goToNode(int node) { (void)node; }
    ///@}
    /** What cGetVRCommand asks for, by its two numbers. */
    std::string get(int target, int type) const { return target + type < 0 ? "?" : std::string(); }
    /** Sets or adds to the pan (0), the tilt (1) or the field of view (2), in degrees. */
    void setAngle(int which, double degrees, bool add) { (void)which, (void)degrees, (void)add; }
    /** Turns from the view shown last to the one set since, over time. */
    void swing(int speed, double now) { (void)speed, (void)now; }
    /** The pointer's place on the screen. */
    void mouseOver(int x, int y) { (void)x, (void)y; }
};

} // namespace reluva::ishell
