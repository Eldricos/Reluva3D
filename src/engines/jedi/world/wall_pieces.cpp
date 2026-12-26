// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/wall_pieces.h"

#include "engines/jedi/world/sorting.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr Fixed kNearest = kOne;
constexpr size_t kMostSplits = 40;

// Whether both places are on the same side of the line, with less
// precision, so that the products fit (0x57b08).
bool sameSide(PlanPoint a, PlanPoint b, PlanPoint one, PlanPoint other) {
    const auto across = [&](PlanPoint p) {
        const Fixed dx = subtract(b.x >> 4, a.x >> 4);
        const Fixed dz = subtract(b.z >> 4, a.z >> 4);
        return subtract(multiply(subtract(p.x >> 4, a.x >> 4), dz), multiply(dx, subtract(p.z >> 4, a.z >> 4)));
    };
    return multiply(across(one), across(other)) > 0;
}

// Whether all that is drawn of the wall would be on the camera's side of a place.
bool cutsOff(const WallPiece &wall, PlanPoint place) {
    return !sameSide(wall.from, wall.to, place, {});
}

/** What is left of a wall while it's cut to the view, the camera at 0. */
struct Cut {
    PlanPoint from;
    PlanPoint to;
    Fixed u = 0;
    Fixed uEnd = 0;
    Fixed dx = 0;
    Fixed dz = 0;
    Fixed du = 0;

    void measure() {
        dx = subtract(to.x, from.x);
        dz = subtract(to.z, from.z);
    }
    void moveStart(Fixed part) {
        u = add(u, multiply(du, part));
        du = subtract(uEnd, u);
    }
    void moveEnd(Fixed part) {
        uEnd = add(uEnd, multiply(du, part));
        du = subtract(uEnd, u);
    }
};

Fixed size(Fixed value) {
    return value < 0 ? Fixed(-uint32_t(value)) : value;
}

// Where it meets an edge of the view, a line on which x is as far as z.
Fixed meeting(const Cut &cut, Fixed divisor) {
    const Fixed product = subtract(multiply(cut.from.x, cut.to.z), multiply(cut.to.x, cut.from.z));
    return divisor != 0 ? divide(product, divisor) : product;
}

void cutLeft(Cut &cut) {
    const Fixed z = meeting(cut, subtract(-cut.dz, cut.dx));
    const Fixed part = size(cut.dz) > size(cut.dx) ? divide(subtract(z, cut.from.z), cut.dz)
                                                   : divide(subtract(-z, cut.from.x), cut.dx);
    cut.from = {-z, z};
    if (part != 0)
        cut.moveStart(part);
    cut.measure();
}

void cutRight(Cut &cut) {
    const Fixed z = meeting(cut, subtract(cut.dz, cut.dx));
    const Fixed part =
        size(cut.dz) > size(cut.dx) ? divide(subtract(z, cut.to.z), cut.dz) : divide(subtract(z, cut.to.x), cut.dx);
    cut.to = {z, z};
    if (part != 0)
        cut.moveEnd(part);
    cut.measure();
}

/** Which ends were cut where the camera itself is too near. */
struct TooNear {
    bool from = false;
    bool to = false;
};

// Moves what is nearer than kNearest away to there: along the wall for an
// end at the edge of the view, along the line of sight for another.
TooNear pushAway(Cut &cut, bool leftCut, bool rightCut) {
    TooNear near;
    const bool fromNear = cut.from.z < kNearest;
    const bool toNear = cut.to.z < kNearest;
    if (fromNear && toNear) {
        near = {leftCut, rightCut};
        cut.from = {leftCut ? -kOne : divide(cut.from.x, cut.from.z), kNearest};
        cut.to = {rightCut ? kOne : divide(cut.to.x, cut.to.z), kNearest};
        cut.measure();
    } else if (fromNear && leftCut) {
        if (cut.dz != 0) {
            const Fixed part = divide(subtract(kNearest, cut.from.z), cut.dz);
            cut.from.x = add(cut.from.x, multiply(cut.dx, part));
            cut.moveStart(part);
        }
        cut.from.z = kNearest;
        near.from = true;
        cut.measure();
    } else if (fromNear) {
        cut.from = {divide(cut.from.x, cut.from.z), kNearest};
        cut.measure();
    } else if (toNear && rightCut) {
        if (cut.dz != 0) {
            const Fixed part = divide(subtract(kNearest, cut.to.z), cut.dz);
            cut.to.x = add(cut.to.x, multiply(cut.dx, part));
            cut.moveEnd(part);
        }
        cut.to.z = kNearest;
        near.to = true;
        cut.measure();
    } else if (toNear) {
        cut.to = {divide(cut.to.x, cut.to.z), kNearest};
        cut.measure();
    }
    return near;
}

/** How the depths of two walls lie. */
bool depthsApart(const WallPiece &a, const WallPiece &b) {
    return std::max(a.from.z, a.to.z) < std::min(b.from.z, b.to.z) ||
           std::min(a.from.z, a.to.z) > std::max(b.from.z, b.to.z);
}

// Which of two walls hides the other in the columns both have.
bool isBefore(const WallPiece &a, const WallPiece &b) {
    if (depthsApart(a, b))
        return a.from.z < b.from.z;
    if (a.from.z < b.from.z)
        return (cutsOff(a, b.from) && cutsOff(a, b.to)) || (!cutsOff(b, a.from) && !cutsOff(b, a.to));
    return (!cutsOff(b, a.from) || !cutsOff(b, a.to)) && (cutsOff(a, b.from) || cutsOff(a, b.to));
}

/** The walls sorted out so far. */
class Pieces {
public:
    explicit Pieces(size_t limit) : _limit(limit) {}

    void add(WallPiece piece);
    /** What was left past a wall that hides the middle of another; add() may add more. */
    std::vector<WallPiece> &splits() { return _splits; }
    std::vector<WallPiece> take();

private:
    bool split(const WallPiece &piece, const WallPiece &around);

    size_t _limit;
    std::vector<WallPiece> _kept;
    std::vector<WallPiece> _splits;
};

// Keeps what `piece` has to the right of `around`; false if there's no room.
bool Pieces::split(const WallPiece &piece, const WallPiece &around) {
    if (_splits.size() == kMostSplits)
        return false;
    _splits.push_back(piece);
    _splits.back().left = around.right + 1;
    return true;
}

void Pieces::add(WallPiece piece) {
    for (size_t i = 0; i < _kept.size();) {
        WallPiece &other = _kept[i];
        ++i;
        if (piece.left > other.right || other.left > piece.right)
            continue;
        if (piece.left <= other.left && piece.right >= other.right) {
            if (isBefore(piece, other)) {
                _kept.erase(_kept.begin() + ptrdiff_t(--i));
            } else if (other.left > piece.left && piece.right > other.right) {
                if (!split(piece, other))
                    return;
                piece.right = other.left - 1;
            } else if (other.left > piece.left) {
                piece.right = other.left - 1;
            } else {
                piece.left = other.right + 1;
            }
        } else if (piece.left >= other.left && piece.right <= other.right) {
            if (!isBefore(piece, other))
                return;
            if (piece.left > other.left && other.right > piece.right) {
                if (!split(other, piece))
                    return;
                other.right = piece.left - 1;
            } else if (piece.left > other.left) {
                other.right = piece.left - 1;
            } else {
                other.left = piece.right + 1;
            }
        } else if (piece.right >= other.left && other.right > piece.right) {
            const bool behind = depthsApart(piece, other) ? piece.to.z >= other.from.z
                                                          : cutsOff(other, piece.to) || !cutsOff(piece, other.from);
            if (behind)
                piece.right = other.left - 1;
            else
                other.left = piece.right + 1;
        } else {
            const bool behind = depthsApart(piece, other) ? piece.from.z >= other.to.z
                                                          : cutsOff(other, piece.from) || !cutsOff(piece, other.to);
            if (behind)
                piece.left = other.right + 1;
            else
                other.right = piece.left - 1;
        }
    }
    if (piece.left <= piece.right && _kept.size() < _limit)
        _kept.push_back(piece);
}

std::vector<WallPiece> Pieces::take() {
    sortAsOriginal(std::span(_kept), [](const WallPiece &a, const WallPiece &b) { return a.left > b.left; });
    return std::move(_kept);
}

} // namespace

std::optional<WallPiece> fitWall(const View &view, PlanPoint from, PlanPoint to, Fixed length) {
    Cut cut{from, to, 0, length, 0, 0, length};
    cut.measure();
    if ((from.z < 0 && to.z < 0) || (from.x < -from.z && to.x < -to.z) || (from.x > from.z && to.x > to.z) ||
        add(multiply(-from.z, -cut.dx), multiply(-from.x, cut.dz)) < 0)
        return std::nullopt;
    const bool leftCut = from.x < -from.z;
    if (leftCut)
        cutLeft(cut);
    const bool rightCut = to.x > to.z;
    if (rightCut)
        cutRight(cut);
    // Past the camera where the edges meet behind it.
    if ((cut.from.z < 0 || cut.to.z < 0) && !sameSide(cut.from, cut.to, {}, {0, fromWhole(-100)}))
        return std::nullopt;
    const TooNear near = pushAway(cut, leftCut, rightCut);

    const int left = view.frame().left();
    const int right = view.frame().right();
    WallPiece piece;
    piece.from = from;
    piece.to = to;
    piece.fullLeft = toWhole(view.columnOf(cut.from.x, cut.from.z));
    piece.fullRight = toWhole(view.columnOf(cut.to.x, cut.to.z)) - 1;
    if (near.from && piece.fullLeft > left) {
        piece.fullLeft = left;
        cut.from.x = -kOne;
        cut.dx = add(cut.to.x, kOne);
    }
    if (near.to && piece.fullRight < right) {
        piece.fullRight = right;
        cut.dx = subtract(kOne, cut.from.x);
    }
    if (piece.fullLeft > piece.fullRight || piece.fullLeft > right || piece.fullRight < left)
        return std::nullopt;
    // The original keeps them cut to the screen, so slopes start there.
    piece.fullLeft = piece.left = std::max(piece.fullLeft, left);
    piece.fullRight = piece.right = std::min(piece.fullRight, right);
    piece.start = cut.from;
    piece.endZ = cut.to.z;
    piece.u = cut.u;
    piece.alongZ = size(cut.dx) <= size(cut.dz);
    piece.slope = piece.alongZ ? divide(cut.dx, cut.dz) : divide(cut.dz, cut.dx);
    piece.uSlope = divide(cut.du, piece.alongZ ? cut.dz : cut.dx);
    if (piece.fullLeft == piece.fullRight)
        piece.slope = 0;
    return piece;
}

std::vector<WallPiece> visiblePieces(const std::vector<WallPiece> &walls, const Opening &opening, size_t limit) {
    Pieces pieces(limit);
    const auto place = [&](WallPiece piece) {
        // How far off the opening is, is taken from the walls as they're drawn.
        if ((opening.depth > piece.start.z && opening.depth > piece.endZ) || piece.left > opening.right ||
            piece.right < opening.left)
            return;
        piece.left = std::max(piece.left, opening.left);
        piece.right = std::min(piece.right, opening.right);
        pieces.add(piece);
    };
    for (const WallPiece &wall : walls)
        place(wall);
    for (size_t i = 0; i < pieces.splits().size(); ++i)
        place(pieces.splits()[i]);
    return pieces.take();
}

} // namespace reluva::jedi
