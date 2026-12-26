// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/wall_pieces.h"

#include "engines/jedi/world/sorting.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace reluva::jedi {

namespace {

// What is nearer is cut off, or moved. At the edges of a wide view, a wall
// that the player stands against is nearer than the original's 1.
template<typename Number>
constexpr Number kNearest = std::is_same_v<Number, Fixed> ? wholeNumber<Number>(1) : Number(1) / 64;
template<typename Number>
constexpr size_t kMostSplits = std::is_same_v<Number, Fixed> ? 40 : 640;

Fixed coarser(Fixed value) {
    return value >> 4;
}
Fine coarser(Fine value) {
    return value;
}

// Whether both places are on the same side of the line, with less
// precision, so that the products fit (0x57b08).
template<typename Number>
bool sameSide(PlanPointOf<Number> a, PlanPointOf<Number> b, PlanPointOf<Number> one, PlanPointOf<Number> other) {
    const auto across = [&](PlanPointOf<Number> p) {
        const Number dx = subtract(coarser(b.x), coarser(a.x));
        const Number dz = subtract(coarser(b.z), coarser(a.z));
        return subtract(multiply(subtract(coarser(p.x), coarser(a.x)), dz),
                        multiply(dx, subtract(coarser(p.z), coarser(a.z))));
    };
    return multiply(across(one), across(other)) > 0;
}

// Whether all that is drawn of the wall would be on the camera's side of a place.
template<typename Number>
bool cutsOff(const WallPieceOf<Number> &wall, PlanPointOf<Number> place) {
    return !sameSide(wall.from, wall.to, place, PlanPointOf<Number>());
}

/** What is left of a wall while it's cut to the view, the camera at 0. */
template<typename Number>
struct Cut {
    PlanPointOf<Number> from;
    PlanPointOf<Number> to;
    Number side; // how far the edges of the view are from its middle, for each z
    Number u = 0;
    Number uEnd = 0;
    Number dx = 0;
    Number dz = 0;
    Number du = 0;

    void measure() {
        dx = subtract(to.x, from.x);
        dz = subtract(to.z, from.z);
    }
    void moveStart(Number part) {
        u = add(u, multiply(du, part));
        du = subtract(uEnd, u);
    }
    void moveEnd(Number part) {
        uEnd = add(uEnd, multiply(du, part));
        du = subtract(uEnd, u);
    }
};

Fixed size(Fixed value) {
    return value < 0 ? Fixed(-uint32_t(value)) : value;
}
Fine size(Fine value) {
    return std::abs(value);
}

// How far off it meets an edge of the view.
template<typename Number>
Number meeting(const Cut<Number> &cut, Number divisor) {
    const Number product = subtract(multiply(cut.from.x, cut.to.z), multiply(cut.to.x, cut.from.z));
    return divisor != 0 ? divide(product, divisor) : product;
}

template<typename Number>
void cutLeft(Cut<Number> &cut) {
    const Number z = meeting(cut, subtract(-multiply(cut.dz, cut.side), cut.dx));
    const Number x = -multiply(z, cut.side);
    const Number part =
        size(cut.dz) > size(cut.dx) ? divide(subtract(z, cut.from.z), cut.dz) : divide(subtract(x, cut.from.x), cut.dx);
    cut.from = {x, z};
    if (part != 0)
        cut.moveStart(part);
    cut.measure();
}

template<typename Number>
void cutRight(Cut<Number> &cut) {
    const Number z = meeting(cut, subtract(multiply(cut.dz, cut.side), cut.dx));
    const Number x = multiply(z, cut.side);
    const Number part =
        size(cut.dz) > size(cut.dx) ? divide(subtract(z, cut.to.z), cut.dz) : divide(subtract(x, cut.to.x), cut.dx);
    cut.to = {x, z};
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
template<typename Number>
TooNear pushAway(Cut<Number> &cut, bool leftCut, bool rightCut) {
    constexpr Number kNear = kNearest<Number>;
    TooNear near;
    const bool fromNear = cut.from.z < kNear;
    const bool toNear = cut.to.z < kNear;
    if (fromNear && toNear) {
        near = {leftCut, rightCut};
        cut.from = {leftCut ? -cut.side : divide(cut.from.x, cut.from.z), kNear};
        cut.to = {rightCut ? cut.side : divide(cut.to.x, cut.to.z), kNear};
        cut.measure();
    } else if (fromNear && leftCut) {
        if (cut.dz != 0) {
            const Number part = divide(subtract(kNear, cut.from.z), cut.dz);
            cut.from.x = add(cut.from.x, multiply(cut.dx, part));
            cut.moveStart(part);
        }
        cut.from.z = kNear;
        near.from = true;
        cut.measure();
    } else if (fromNear) {
        cut.from = {divide(cut.from.x, cut.from.z), kNear};
        cut.measure();
    } else if (toNear && rightCut) {
        if (cut.dz != 0) {
            const Number part = divide(subtract(kNear, cut.to.z), cut.dz);
            cut.to.x = add(cut.to.x, multiply(cut.dx, part));
            cut.moveEnd(part);
        }
        cut.to.z = kNear;
        near.to = true;
        cut.measure();
    } else if (toNear) {
        cut.to = {divide(cut.to.x, cut.to.z), kNear};
        cut.measure();
    }
    return near;
}

/** How the depths of two walls lie. */
template<typename Number>
bool depthsApart(const WallPieceOf<Number> &a, const WallPieceOf<Number> &b) {
    return std::max(a.from.z, a.to.z) < std::min(b.from.z, b.to.z) ||
           std::min(a.from.z, a.to.z) > std::max(b.from.z, b.to.z);
}

// Which of two walls hides the other in the columns both have.
template<typename Number>
bool isBefore(const WallPieceOf<Number> &a, const WallPieceOf<Number> &b) {
    if (depthsApart(a, b))
        return a.from.z < b.from.z;
    if (a.from.z < b.from.z)
        return (cutsOff(a, b.from) && cutsOff(a, b.to)) || (!cutsOff(b, a.from) && !cutsOff(b, a.to));
    return (!cutsOff(b, a.from) || !cutsOff(b, a.to)) && (cutsOff(a, b.from) || cutsOff(a, b.to));
}

/** The walls sorted out so far. */
template<typename Number>
class Pieces {
public:
    using WallPiece = WallPieceOf<Number>;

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
template<typename Number>
bool Pieces<Number>::split(const WallPiece &piece, const WallPiece &around) {
    if (_splits.size() == kMostSplits<Number>)
        return false;
    _splits.push_back(piece);
    _splits.back().left = around.right + 1;
    return true;
}

template<typename Number>
void Pieces<Number>::add(WallPiece piece) {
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

template<typename Number>
std::vector<WallPieceOf<Number>> Pieces<Number>::take() {
    sortAsOriginal(std::span(_kept), [](const WallPiece &a, const WallPiece &b) { return a.left > b.left; });
    return std::move(_kept);
}

} // namespace

template<typename Number>
std::optional<WallPieceOf<Number>> fitWall(const ViewOf<Number> &view, PlanPointOf<Number> from, PlanPointOf<Number> to,
                                           Number length) {
    const Number side = view.sideSlope();
    const auto leftEdge = [side](const PlanPointOf<Number> &p) { return -multiply(p.z, side); };
    const auto rightEdge = [side](const PlanPointOf<Number> &p) { return multiply(p.z, side); };
    Cut<Number> cut{from, to, side, 0, length, 0, 0, length};
    cut.measure();
    if ((from.z < 0 && to.z < 0) || (from.x < leftEdge(from) && to.x < leftEdge(to)) ||
        (from.x > rightEdge(from) && to.x > rightEdge(to)) ||
        add(multiply(-from.z, -cut.dx), multiply(-from.x, cut.dz)) < 0)
        return std::nullopt;
    const bool leftCut = from.x < leftEdge(from);
    if (leftCut)
        cutLeft(cut);
    const bool rightCut = to.x > rightEdge(to);
    if (rightCut)
        cutRight(cut);
    // Past the camera where the edges meet behind it.
    if ((cut.from.z < 0 || cut.to.z < 0) && !sameSide(cut.from, cut.to, {}, {0, wholeNumber<Number>(-100)}))
        return std::nullopt;
    const TooNear near = pushAway(cut, leftCut, rightCut);

    const int left = view.frame().left();
    const int right = view.frame().right();
    WallPieceOf<Number> piece;
    piece.from = from;
    piece.to = to;
    piece.fullLeft = toWhole(view.columnOf(cut.from.x, cut.from.z));
    piece.fullRight = toWhole(view.columnOf(cut.to.x, cut.to.z)) - 1;
    if (near.from && piece.fullLeft > left) {
        piece.fullLeft = left;
        cut.from.x = -side;
        cut.dx = add(cut.to.x, side);
    }
    if (near.to && piece.fullRight < right) {
        piece.fullRight = right;
        cut.dx = subtract(side, cut.from.x);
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

template<typename Number>
std::vector<WallPieceOf<Number>> visiblePieces(const std::vector<WallPieceOf<Number>> &walls,
                                               const OpeningOf<Number> &opening, size_t limit) {
    Pieces<Number> pieces(limit);
    const auto place = [&](WallPieceOf<Number> piece) {
        // How far off the opening is, is taken from the walls as they're drawn.
        if ((opening.depth > piece.start.z && opening.depth > piece.endZ) || piece.left > opening.right ||
            piece.right < opening.left)
            return;
        piece.left = std::max(piece.left, opening.left);
        piece.right = std::min(piece.right, opening.right);
        pieces.add(piece);
    };
    for (const WallPieceOf<Number> &wall : walls)
        place(wall);
    for (size_t i = 0; i < pieces.splits().size(); ++i)
        place(pieces.splits()[i]);
    return pieces.take();
}

template std::optional<WallPiece> fitWall(const View &view, PlanPoint from, PlanPoint to, Fixed length);
template std::vector<WallPiece> visiblePieces(const std::vector<WallPiece> &walls, const Opening &opening,
                                              size_t limit);
template std::optional<WallPieceOf<Fine>> fitWall(const ViewOf<Fine> &view, PlanPointOf<Fine> from,
                                                  PlanPointOf<Fine> to, Fine length);
template std::vector<WallPieceOf<Fine>> visiblePieces(const std::vector<WallPieceOf<Fine>> &walls,
                                                      const OpeningOf<Fine> &opening, size_t limit);

} // namespace reluva::jedi
