// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/ishell/formats/scene.h"

#include <filesystem>
#include <string>

namespace reluva::ishell {

/** A view of a node: which way, and how much is seen from top to bottom, in degrees. */
struct View {
    double pan = 0; ///< 0 to 360, more to the left.
    double tilt = 0;
    double fov = 0;

    /** Equal when all three are. */
    bool operator==(const View &) const = default;
};

/**
 * A place to look around in (cVRElement): a QuickTime VR scene, one of its
 * nodes shown, turned by dragging and by commands
 * (docs/engines/ishell/games/crystalkey/systems/panorama.md).
 */
class Panorama {
public:
    /** The node a scene begins in, for goToNode(). */
    static constexpr int kDefaultNode = -2;

    /** Opens a scene and goes to a node of it, or its own first with none by that number. */
    Error open(const std::filesystem::path &file, int node);
    /** The size of its picture. */
    ///@{
    int width() const { return _scene.width(); }
    int height() const { return _scene.height(); }
    ///@}
    /** What's seen now (RGBA32); null without a picture. */
    const Surface *picture();
    /** Turns it as it's dragged and swung; whether the picture has changed. */
    bool idle(double now);

    /** Goes to a node by its number, if there's one, and looks its way. */
    ///@{
    bool hasNode(int node) const { return node == kDefaultNode || _scene.node(node); }
    Error goToNode(int node);
    ///@}
    /** The node shown's number. */
    int node() const { return _node ? _node->id : 0; }
    /** What cGetVRCommand asks for, by its two numbers. */
    std::string get(int target, int type) const;
    /** Sets or adds to the pan (0), the tilt (1) or the field of view (2), in degrees, within the node's limits. */
    void setAngle(int which, double degrees, bool add);
    /** Where it looks, or will once it has swung there. */
    const View &view() const { return _view; }
    /** Turns to where it's been set to look since the last picture, over time. */
    void swing(double now);

    /** The hot spot at a point of the picture, 0 for none. */
    int hotSpotAt(int x, int y) const;
    /** The node's hot spots, one by its number (null without one), and
     * the view one is in the middle of, false for one that isn't in the picture. */
    ///@{
    const std::vector<SceneHotSpot> &hotSpots() const { return _node->hotSpots; }
    const SceneHotSpot *findHotSpot(int id) const;
    bool viewOf(int hotSpot, View &out) const;
    ///@}
    /** The one the pointer is over, 0 for none, for get(). */
    ///@{
    int hotSpot() const { return _hotSpot; }
    void setHotSpot(int id) { _hotSpot = id; }
    ///@}

    /** Dragging, from the button's press to its release, by points of the picture. */
    ///@{
    void press(int x, int y, double now);
    void drag(int x, int y);
    void release() { _pressed = false; }
    /** Whether it was let go as it was pressed: soon, and in the same place. */
    bool clicked(double now) const;
    ///@}
    /** The pointer QuickTime VR shows over it, by Cursors' names: a ring, with a hand
     * over a hot spot; an arrow the way it's dragged, barred when it can't tilt further,
     * and another over a hot spot. */
    std::string pointer() const;
    /** Zooms in (1) or out (-1) as time passes, or stops (0). */
    void zoom(int direction) { _zoom = direction; }

private:
    /** Where in the stored picture each point of a view is. */
    class Camera {
    public:
        Camera(const View &view, int width, int height, const Surface &around);
        void look(double x, double y, double &column, double &row) const;

    private:
        double _middleX;
        double _middleY;
        double _ahead; // to the view, in its pixels
        double _sine;
        double _cosine;
        double _turn; // of a whole one
        int _width;
        int _height;
    };

    void limit(View &view) const;
    void draw(const View &view);
    void drawStill();
    void blend(double column, double row, uint8_t *to) const;

    Scene _scene;
    const SceneNode *_node = nullptr;
    Surface _around;   // the node's picture as stored
    Surface _hotSpots; // the same places, in hot spots' numbers
    Surface _drawn;
    View _view;
    View _shown; // drawn last
    bool _stale = true;
    int _hotSpot = 0;

    bool _swinging = false;
    View _from;
    double _swungAt = 0;
    double _swingMs = 0;

    bool _pressed = false;
    int _pressX = 0;
    int _pressY = 0;
    int _dragX = 0;
    int _dragY = 0;
    int _zoom = 0;
    double _movedAt = 0;
    double _pressedAt = 0;
    bool _moved = false; // too far for a click
};

} // namespace reluva::ishell
