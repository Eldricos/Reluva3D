// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>

namespace reluva::starfighter {

/** A place, direction or size. The game's x is right, y forward and z up. */
struct Vector {
    float x = 0;
    float y = 0;
    float z = 0;
};

/** A turn (and stretch): rows of a matrix that columns are multiplied by. */
struct Matrix {
    std::array<float, 9> m = {1, 0, 0, 0, 1, 0, 0, 0, 1};
};

Matrix operator*(const Matrix &a, const Matrix &b);
Vector operator*(const Matrix &a, const Vector &v);
Vector operator+(const Vector &a, const Vector &b);

/** A turn by `radians` about `axis`, of unit length; anticlockwise as seen from the axis' tip. */
Matrix turnAbout(const Vector &axis, float radians);
/** The turn a .mdl's three angles, in degrees, stand for: about z, then the new y, then the new x (0x1001bda5). */
Matrix turnOfAngles(const Vector &degrees);
/** A stretch along each axis. */
Matrix stretch(const Vector &scale);

/** Where a thing is: its points are turned, then moved. */
struct Placement {
    Matrix turn;
    Vector position;
};
/** A placement given in `parent`'s space, in the space `parent` is in. */
Placement operator*(const Placement &parent, const Placement &child);
Vector operator*(const Placement &p, const Vector &v);

} // namespace reluva::starfighter
