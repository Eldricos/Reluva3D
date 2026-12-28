// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace reluva::x86 {

/**
 * A3D's geometry engine (IA3dGeom): the polygons a program sends each
 * audio frame, through a stack of matrices as in OpenGL, and what they do
 * to sound going from one place to another: what's in the way, and what
 * it's reflected by.
 */
class A3dGeometry {
public:
    using Vector = std::array<double, 3>;
    using Matrix = std::array<float, 16>; // by columns, as the program's
    static constexpr Matrix kIdentity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    /** The features polygons can be used for (A3D_1ST_REFLECTIONS, A3D_OCCLUSIONS), as flags. */
    ///@{
    static constexpr uint32_t kReflections = 0x2;
    static constexpr uint32_t kOcclusions = 0x40;
    ///@}

    /** How much of a sound is let by, 0 to 1: all of it, and of that its high frequencies. */
    struct Passed {
        double gain = 1;
        double high = 1;
    };
    /** What a surface does to sound; as made, it reflects all and lets nothing through. */
    struct Material {
        Passed reflected;
        Passed transmitted{0, 0};
    };
    struct Polygon {
        std::vector<Vector> corners;
        Vector normal{};
        Material material;
        uint32_t uses = 0; // the features it's for
        bool tagged = false;
        uint32_t tag = 0;
        bool subface = false;            // part of the polygon it lies on, open as far as `opening` says
        std::function<double()> opening; // asked for each time: a program may move a door in a list
    };

    /** The matrices: false when the stack is full, or has one left. */
    ///@{
    bool push();
    bool pop();
    ///@}
    void load(const Matrix &m) { _state.stack.back() = m; }
    const Matrix &matrix() const { return _state.stack.back(); }
    /** The current matrix times another, which so comes first for what's sent. */
    ///@{
    void multiply(const Matrix &m);
    void translate(const Vector &by);
    void scale(const Vector &by);
    void rotate(double degrees, const Vector &axis);
    ///@}

    /** The states for the polygons sent next. */
    ///@{
    void setMaterial(const Material &m) { _state.material = m; }
    void setUses(uint32_t features) { _state.uses = features; }
    uint32_t uses() const { return _state.uses; }
    void setTag(uint32_t tag);
    void setOpening(std::function<double()> opening) { _state.opening = std::move(opening); }
    ///@}
    /** Polygons: of 3 or 4 corners each by `type` (A3D_TRIANGLES...), false for a type there isn't. */
    ///@{
    bool begin(uint32_t type);
    void end();
    void corner(const Vector &at);
    ///@}

    /** Starts an audio frame with nothing in it, and ends it: what's sent afterwards doesn't count. */
    ///@{
    void clear();
    void finish() { _open = false; }
    ///@}

    /**
     * Records polygons instead of adding them to the frame, until stopped;
     * the states are then as they were before.
     */
    ///@{
    bool recording() const { return _recorded != nullptr; }
    void record(std::vector<Polygon> *into);
    void stopRecording();
    ///@}
    /** Adds recorded polygons to the frame, as they were recorded. */
    void add(const std::vector<Polygon> &list);

    /** How much larger polygons are taken to be, about their middles (SetPolygonBloatFactor). */
    double bloat = 1;

    /** What gets through from one place to another. */
    struct Occlusion {
        Passed passed;
        double blocked = 0; // how much is in the way, 0 to 1, whatever it's made of
    };
    Occlusion between(const Vector &from, const Vector &to) const { return between(from, to, nullptr); }

    /** A sound's reflection by one polygon. */
    struct Reflection {
        uint32_t tag = 0;
        Passed passed;
        Vector from{}; // where it seems to come from: behind the polygon
        double distance = 0;
    };
    /** The reflections heard at a place, the nearest first; what's in their way taken off if `occluded`. */
    std::vector<Reflection> reflections(const Vector &from, const Vector &to, bool occluded) const;

    /** A place, or a direction (without the matrix's translation), by a matrix. */
    static Vector transformed(const Matrix &m, const Vector &v, bool direction = false);

private:
    struct State {
        std::vector<Matrix> stack{kIdentity};
        Material material;
        uint32_t uses = kReflections | kOcclusions;
        bool tagged = false;
        uint32_t tag = 0;
        std::function<double()> opening;
    };
    Occlusion between(const Vector &from, const Vector &to, const Polygon *except) const;
    bool covers(const Polygon &p, const Vector &at) const;
    double openAt(const Polygon &p, const Vector &at) const;

    State _state;
    State _before; // the states when recording started
    std::vector<Polygon> _polygons;
    std::vector<Polygon> *_recorded = nullptr;
    bool _open = false; // between clear() and finish()
    size_t _corners = 0;
    bool _subfaces = false;
    std::vector<Vector> _sent;
};

} // namespace reluva::x86
