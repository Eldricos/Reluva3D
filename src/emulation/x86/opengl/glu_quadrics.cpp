// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GLU's spheres, cylinders and disks, each a grid of rows and columns: the
// columns go round from the y axis towards the x axis, as their texture
// coordinates do.

#include "common/maths.h"
#include "emulation/x86/opengl/gl_words.h"
#include "emulation/x86/opengl/glu_constants.h"
#include "emulation/x86/opengl/library.h"

#include <cmath>

namespace reluva::x86 {

using gl::Arguments;
using gl::Context;
using gl::Op;
using gl::wordOf;

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Quadric {
    uint32_t normals = glu::kSmooth;
    uint32_t orientation = glu::kOutside;
    uint32_t style = glu::kFill;
    uint32_t onError = 0;
    bool textured = false;
};

struct Vector3 {
    double x = 0;
    double y = 0;
    double z = 0;
};
struct Corner {
    Vector3 at;
    double s = 0;
    double t = 0;
};

// What's drawn, by places on its grid, which can be between its lines.
struct Shape {
    int rows = 0;
    int columns = 0;
    std::function<Corner(double row, double column)> corner;
    std::function<Vector3(double row, double column)> normal; // unit, outwards
    // Which lines an outline has: those down its columns, and along which rows.
    bool outlineColumns = false;
    bool outlineRows = false; // all of them, not only the first and the last
    bool outlineSides = false;
};

class Drawer {
public:
    Drawer(Context &context, const Quadric &quadric, const Shape &shape)
        : _context(context), _quadric(quadric), _shape(shape) {}

    void draw() const {
        switch (_quadric.style) {
        case glu::kPoint:
            begin(gl::kPoints);
            for (int row = 0; row <= _shape.rows; ++row)
                for (int column = 0; column < _shape.columns + (_shape.outlineSides ? 1 : 0); ++column)
                    vertex(row, column);
            return end();
        case glu::kFill:
            return _quadric.normals == glu::kFlat ? facets() : strips();
        default:
            return lines();
        }
    }

private:
    void strips() const {
        const bool out = _quadric.orientation == glu::kOutside;
        for (int row = 0; row < _shape.rows; ++row) {
            begin(gl::kQuadStrip);
            for (int column = 0; column <= _shape.columns; ++column) {
                vertex(out ? row : row + 1, column);
                vertex(out ? row + 1 : row, column);
            }
            end();
        }
    }
    void facets() const {
        begin(gl::kQuads);
        for (int row = 0; row < _shape.rows; ++row)
            for (int column = 0; column < _shape.columns; ++column) {
                normal(row + 0.5, column + 0.5);
                const int next = _quadric.orientation == glu::kOutside ? row + 1 : row;
                const int other = 2 * row + 1 - next;
                vertex(other, column, false);
                vertex(next, column, false);
                vertex(next, column + 1, false);
                vertex(other, column + 1, false);
            }
        end();
    }
    void lines() const {
        const bool outline = _quadric.style == glu::kSilhouette;
        for (int row = 0; row <= _shape.rows; ++row) {
            if (outline && !_shape.outlineRows && row > 0 && row < _shape.rows)
                continue;
            begin(gl::kLineStrip);
            for (int column = 0; column <= _shape.columns; ++column)
                vertex(row, column);
            end();
        }
        const int last = _shape.outlineSides ? _shape.columns : _shape.columns - 1;
        for (int column = 0; column <= last; ++column) {
            const bool side = _shape.outlineSides && (column == 0 || column == last);
            if (outline && !_shape.outlineColumns && !side)
                continue;
            begin(gl::kLineStrip);
            for (int row = 0; row <= _shape.rows; ++row)
                vertex(row, column);
            end();
        }
    }

    void begin(uint32_t mode) const { _context.issue(Op::kBegin, {mode}); }
    void end() const { _context.issue(Op::kEnd, std::span<const uint32_t>()); }
    void normal(double row, double column) const {
        if (_quadric.normals == glu::kNone)
            return;
        const Vector3 n = _shape.normal(row, column);
        const double way = _quadric.orientation == glu::kOutside ? 1 : -1;
        _context.issue(Op::kNormal, {wordOf(float(way * n.x)), wordOf(float(way * n.y)), wordOf(float(way * n.z))});
    }
    void vertex(int row, int column, bool withNormal = true) const {
        if (withNormal)
            normal(row, column);
        const Corner c = _shape.corner(row, column);
        if (_quadric.textured)
            _context.issue(Op::kTexCoord, {0, wordOf(float(c.s)), wordOf(float(c.t)), 0, wordOf(1)});
        _context.issue(Op::kVertex, {wordOf(float(c.at.x)), wordOf(float(c.at.y)), wordOf(float(c.at.z)), wordOf(1)});
    }

    Context &_context;
    const Quadric &_quadric;
    const Shape &_shape;
};

// A circle's point, the last column's exactly the first's.
Vector3 round(double column, int columns) {
    const double angle = column >= columns ? 0 : 2 * kPi * column / columns;
    return {maths::sin(angle), maths::cos(angle), 0};
}

} // namespace

void OpenGl::State::provideQuadrics() {
    // By the addresses the program knows them by.
    const auto quadrics = std::make_shared<std::map<uint32_t, Quadric>>();
    addUtility("gluNewQuadric", 0, [this, quadrics](const Arguments &) {
        const uint32_t at = process.memory().alloc(4);
        (*quadrics)[at] = {};
        return at;
    });
    addUtility("gluDeleteQuadric", 1, [this, quadrics](const Arguments &a) {
        if (quadrics->erase(a.u(0)))
            process.memory().free(a.u(0));
        return 0u;
    });
    const auto fail = [](const Quadric &q, const Arguments &a, uint32_t error) {
        uint32_t ignored = 0;
        if (q.onError)
            if (const Error e = a.cpu().call(q.onError, {error}, ignored))
                a.cpu().abort(e.message);
        return 0u;
    };
    const auto set = [this, quadrics, fail](const char *name, uint32_t Quadric::*field, uint32_t first, uint32_t last) {
        addUtility(name, 2, [quadrics, fail, field, first, last](const Arguments &a) {
            const auto it = quadrics->find(a.u(0));
            if (it == quadrics->end())
                return 0u;
            if (a.u(1) < first || a.u(1) > last)
                return fail(it->second, a, glu::kInvalidEnum);
            it->second.*field = a.u(1);
            return 0u;
        });
    };
    set("gluQuadricNormals", &Quadric::normals, glu::kSmooth, glu::kNone);
    set("gluQuadricOrientation", &Quadric::orientation, glu::kOutside, glu::kInside);
    set("gluQuadricDrawStyle", &Quadric::style, glu::kPoint, glu::kSilhouette);
    addUtility("gluQuadricTexture", 2, [quadrics](const Arguments &a) {
        if (const auto it = quadrics->find(a.u(0)); it != quadrics->end())
            it->second.textured = (a.u(1) & 0xff) != 0;
        return 0u;
    });
    addUtility("gluQuadricCallback", 3, [quadrics, fail](const Arguments &a) {
        const auto it = quadrics->find(a.u(0));
        if (it == quadrics->end())
            return 0u;
        if (a.u(1) != glu::kError)
            return fail(it->second, a, glu::kInvalidEnum);
        it->second.onError = a.u(2);
        return 0u;
    });

    // Each shape's function, which gives none for values it can't have.
    using Make = std::function<std::optional<Shape>(const Arguments &)>;
    const auto shape = [this, quadrics, fail](const char *name, int words, const Make &make) {
        addUtility(name, words, [this, quadrics, fail, make](const Arguments &a) {
            Context *x = context();
            const auto it = quadrics->find(a.u(0));
            if (!x || it == quadrics->end())
                return 0u;
            const Quadric quadric = it->second;
            const std::optional<Shape> made = make(a);
            if (!made)
                return fail(quadric, a, glu::kInvalidValue);
            Drawer(*x, quadric, *made).draw();
            return 0u;
        });
    };
    // gluSphere(quadric, radius, slices, stacks): from the bottom, -z, up.
    shape("gluSphere", 5, [](const Arguments &a) -> std::optional<Shape> {
        const double radius = a.g(1);
        const int slices = a.i(3);
        const int stacks = a.i(4);
        if (radius < 0 || slices < 2 || stacks < 1)
            return std::nullopt;
        const auto normal = [slices, stacks](double row, double column) {
            const double angle = kPi * row / stacks;
            const double across = row <= 0 || row >= stacks ? 0 : maths::sin(angle);
            const Vector3 r = round(column, slices);
            return Vector3{r.x * across, r.y * across, -maths::cos(angle)};
        };
        Shape s;
        s.rows = stacks;
        s.columns = slices;
        s.normal = normal;
        s.corner = [=](double row, double column) {
            const Vector3 n = normal(row, column);
            return Corner{{n.x * radius, n.y * radius, n.z * radius}, column / slices, row / stacks};
        };
        s.outlineColumns = s.outlineRows = true;
        return s;
    });
    // gluCylinder(quadric, base radius, top radius, height, slices, stacks)
    shape("gluCylinder", 9, [](const Arguments &a) -> std::optional<Shape> {
        const double base = a.g(1);
        const double top = a.g(3);
        const double height = a.g(5);
        const int slices = a.i(7);
        const int stacks = a.i(8);
        if (base < 0 || top < 0 || height < 0 || slices < 2 || stacks < 1)
            return std::nullopt;
        const double slope = maths::hypot(height, base - top);
        Shape s;
        s.rows = stacks;
        s.columns = slices;
        s.normal = [=](double, double column) {
            const Vector3 r = round(column, slices);
            if (slope == 0)
                return r;
            return Vector3{r.x * height / slope, r.y * height / slope, (base - top) / slope};
        };
        s.corner = [=](double row, double column) {
            const double up = row / stacks;
            const double radius = base + (top - base) * up;
            const Vector3 r = round(column, slices);
            return Corner{{r.x * radius, r.y * radius, height * up}, column / slices, up};
        };
        s.outlineColumns = true;
        return s;
    });
    // gluDisk(quadric, inner radius, outer radius, slices, loops), and
    // gluPartialDisk's start and sweep after those, in degrees.
    const auto disk = [shape](const char *name, int words, bool partial) {
        shape(name, words, [partial](const Arguments &a) -> std::optional<Shape> {
            const double inner = a.g(1);
            const double outer = a.g(3);
            const int slices = a.i(5);
            const int loops = a.i(6);
            const double start = partial ? a.g(7) * kPi / 180 : 0;
            const double sweep = partial ? std::clamp(a.g(9), -360.0, 360.0) * kPi / 180 : 0;
            if (inner < 0 || outer <= 0 || inner > outer || slices < 2 || loops < 1)
                return std::nullopt;
            Shape s;
            s.rows = loops;
            s.columns = slices;
            s.normal = [](double, double) { return Vector3{0, 0, 1}; };
            // From the edge in, so that the +z side is the outer one.
            s.corner = [=](double row, double column) {
                const double radius = outer + (inner - outer) * row / loops;
                Vector3 r = round(column, slices);
                if (partial) {
                    // A sweep the other way has its columns the other way, to face the same.
                    const double from = sweep < 0 ? start + sweep : start;
                    const double angle = from + std::fabs(sweep) * column / slices;
                    r = {maths::sin(angle), maths::cos(angle), 0};
                }
                const double by = radius / outer / 2;
                return Corner{{r.x * radius, r.y * radius, 0}, 0.5 + r.x * by, 0.5 + r.y * by};
            };
            s.outlineSides = partial && std::fabs(sweep) < 2 * kPi;
            return s;
        });
    };
    disk("gluDisk", 7, false);
    disk("gluPartialDisk", 11, true);
}

} // namespace reluva::x86
