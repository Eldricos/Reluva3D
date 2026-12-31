// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GLU's matrices, pictures and strings (docs/common/x86/opengl.md#glu).

#include "common/maths.h"
#include "emulation/x86/opengl/gl_memory.h"
#include "emulation/x86/opengl/gl_words.h"
#include "emulation/x86/opengl/glu_constants.h"
#include "emulation/x86/opengl/library.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace reluva::x86 {

using gl::Arguments;
using gl::Context;
using gl::Kind;
using gl::Op;

namespace {

constexpr double kPi = 3.14159265358979323846;

// A matrix by columns, of doubles as GLU's functions are given them.
using Matrix = std::array<double, 16>;
using Point = std::array<double, 4>;

Matrix times(const Matrix &a, const Matrix &b) {
    Matrix out{};
    for (size_t column = 0; column < 4; ++column)
        for (size_t row = 0; row < 4; ++row)
            for (size_t k = 0; k < 4; ++k)
                out[column * 4 + row] += a[k * 4 + row] * b[column * 4 + k];
    return out;
}
Point times(const Matrix &m, const Point &p) {
    Point out{};
    for (size_t row = 0; row < 4; ++row)
        for (size_t k = 0; k < 4; ++k)
            out[row] += m[k * 4 + row] * p[k];
    return out;
}

// The point a matrix takes to `to`; none if the matrix has no inverse.
std::optional<Point> solve(Matrix m, Point to) {
    for (size_t i = 0; i < 4; ++i) {
        size_t best = i;
        for (size_t row = i + 1; row < 4; ++row)
            if (std::fabs(m[i * 4 + row]) > std::fabs(m[i * 4 + best]))
                best = row;
        if (m[i * 4 + best] == 0)
            return std::nullopt;
        for (size_t column = 0; column < 4; ++column)
            std::swap(m[column * 4 + i], m[column * 4 + best]);
        std::swap(to[i], to[best]);
        for (size_t row = 0; row < 4; ++row) {
            if (row == i)
                continue;
            const double by = m[i * 4 + row] / m[i * 4 + i];
            for (size_t column = i; column < 4; ++column)
                m[column * 4 + row] -= by * m[column * 4 + i];
            to[row] -= by * to[i];
        }
    }
    for (size_t i = 0; i < 4; ++i)
        to[i] /= m[i * 4 + i];
    return to;
}

Matrix readMatrix(const Cpu &c, uint32_t at) {
    Matrix m{};
    for (uint32_t i = 0; i < 16; ++i)
        m[i] = gl::readNumber(c, gl::kDouble, at + 8 * i);
    return m;
}
std::array<double, 4> readViewport(const Cpu &c, uint32_t at) {
    std::array<double, 4> v{};
    for (uint32_t i = 0; i < 4; ++i)
        v[i] = gl::readNumber(c, gl::kInt, at + 4 * i);
    return v;
}
void multiply(Context &x, const Matrix &m) {
    std::array<uint32_t, 16> w{};
    for (size_t i = 0; i < 16; ++i)
        w[i] = gl::wordOf(float(m[i]));
    x.issue(Op::kMultMatrix, w);
}

// How much of each of a row's old pixels goes in each new one: the average
// of those it covers when there are fewer, and between the nearest two when
// there are more.
struct Share {
    int from;
    double weight;
};
std::vector<std::vector<Share>> sharesOf(int before, int after) {
    std::vector<std::vector<Share>> out(static_cast<size_t>(after));
    const double step = double(before) / after;
    for (int i = 0; i < after; ++i) {
        std::vector<Share> &shares = out[size_t(i)];
        if (after > before) {
            const double at = std::clamp((i + 0.5) * step - 0.5, 0.0, double(before - 1));
            const int first = int(at);
            shares.push_back({first, 1 - (at - first)});
            if (at > first)
                shares.push_back({first + 1, at - first});
            continue;
        }
        const double low = i * step;
        const double high = std::min(low + step, double(before));
        for (int k = int(low); k < before && k < high; ++k)
            shares.push_back({k, (std::min(high, k + 1.0) - std::max(low, double(k))) / step});
    }
    return out;
}

// A picture of `each` components a pixel, made another size.
std::vector<double> scaled(const std::vector<double> &from, int each, int width, int height, int toWidth,
                           int toHeight) {
    if (width == toWidth && height == toHeight)
        return from;
    const auto columns = sharesOf(width, toWidth);
    const auto rows = sharesOf(height, toHeight);
    std::vector<double> across(size_t(toWidth) * size_t(height) * size_t(each));
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < toWidth; ++x)
            for (const Share &s : columns[size_t(x)])
                for (int c = 0; c < each; ++c)
                    across[size_t((y * toWidth + x) * each + c)] +=
                        s.weight * from[size_t((y * width + s.from) * each + c)];
    std::vector<double> out(size_t(toWidth) * size_t(toHeight) * size_t(each));
    const auto line = size_t(toWidth * each);
    for (int y = 0; y < toHeight; ++y)
        for (const Share &s : rows[size_t(y)])
            for (size_t i = 0; i < line; ++i)
                out[size_t(y) * line + i] += s.weight * across[size_t(s.from) * line + i];
    return out;
}

// The power of two nearest a texture's side, that a texture can have.
int textureSide(int size, int largest) {
    int side = 1;
    while (side < largest && size - side >= side * 2 - size)
        side *= 2;
    return side;
}

// A picture as a texture, from its full size down to one pixel.
uint32_t buildMipmaps(Context &x, const Arguments &a, uint32_t internalFormat, int width, int height, uint32_t format,
                      uint32_t type, uint32_t pixels) {
    if (width < 1 || height < 1)
        return glu::kInvalidValue;
    const int each = gl::pixelLayout(format, type, width).components;
    if (!each)
        return glu::kInvalidEnum;
    std::vector<uint32_t> words;
    gl::appendPixels(words, a.cpu(), x.client.unpack, format, type, width, height, pixels);
    if (!words[0])
        return glu::kInvalidValue;
    std::vector<double> picture = gl::readComponents(words, width, height, format, type);
    if (type == gl::kBitmap)
        type = gl::kUnsignedByte;
    int w = textureSide(width, x.largestTexture());
    int h = textureSide(height, x.largestTexture());
    picture = scaled(picture, each, width, height, w, h);
    for (uint32_t level = 0;; ++level) {
        const std::vector<uint8_t> bytes = gl::writeComponents(picture, w, h, format, type);
        std::vector<uint32_t> image{a.u(0), level,  internalFormat, uint32_t(w),           uint32_t(h),
                                    0,      format, type,           uint32_t(bytes.size())};
        const size_t header = image.size();
        image.resize(header + (bytes.size() + 3) / 4);
        std::copy(bytes.begin(), bytes.end(), reinterpret_cast<uint8_t *>(&image[header]));
        x.issue(Op::kTexImage, image);
        if (w == 1 && h == 1)
            return 0;
        const int nextWidth = std::max(w / 2, 1);
        const int nextHeight = std::max(h / 2, 1);
        picture = scaled(picture, each, w, h, nextWidth, nextHeight);
        w = nextWidth;
        h = nextHeight;
    }
}

const char *describe(uint32_t error) {
    switch (error) {
    case 0:
        return "no error";
    case gl::kInvalidEnum:
    case glu::kInvalidEnum:
        return "invalid enumerant";
    case gl::kInvalidValue:
    case glu::kInvalidValue:
        return "invalid value";
    case gl::kInvalidOperation:
        return "invalid operation";
    case gl::kStackOverflow:
        return "stack overflow";
    case gl::kStackUnderflow:
        return "stack underflow";
    case gl::kOutOfMemory:
    case glu::kOutOfMemory:
        return "out of memory";
    case glu::kIncompatibleVersion:
        return "incompatible OpenGL version";
    case glu::kMissingBeginPolygon:
        return "a polygon was used before gluTessBeginPolygon";
    case glu::kMissingBeginContour:
        return "a contour was used before gluTessBeginContour";
    case glu::kMissingEndPolygon:
        return "a polygon was begun before gluTessEndPolygon";
    case glu::kMissingEndContour:
        return "a contour wasn't ended by gluTessEndContour";
    case glu::kCoordTooLarge:
        return "a tessellated coordinate is too large";
    case glu::kNeedCombineCallback:
        return "contours cross, and there's no combine callback";
    default:
        return nullptr;
    }
}

} // namespace

void OpenGl::State::addUtility(const std::string &name, int words, UtilityFunction function) {
    process.provideStdcall(glu::kDll, name, words,
                           [function = std::move(function)](Cpu &c) { return function(Arguments(c)); });
}

void OpenGl::State::provideUtilities() {
    // With a context, which the calls OpenGL would be sent need.
    const auto drawing = [this](const char *name, int words, const Function &function) {
        addUtility(name, words, [this, function](const Arguments &a) {
            Context *x = context();
            return x ? function(*x, a) : 0u;
        });
    };
    drawing("gluOrtho2D", 8, [](Context &x, const Arguments &a) {
        const double width = a.g(2) - a.g(0);
        const double height = a.g(6) - a.g(4);
        if (width == 0 || height == 0)
            return x.error(gl::kInvalidValue), 0u;
        multiply(x, {2 / width, 0, 0, 0, 0, 2 / height, 0, 0, 0, 0, -1, 0, -(a.g(2) + a.g(0)) / width,
                     -(a.g(6) + a.g(4)) / height, 0, 1});
        return 0u;
    });
    // gluPerspective(angle up and down in degrees, width by height, near, far)
    drawing("gluPerspective", 8, [](Context &x, const Arguments &a) {
        const double half = a.g(0) * kPi / 360;
        const double near = a.g(4);
        const double far = a.g(6);
        if (maths::sin(half) == 0 || a.g(2) == 0 || near == far)
            return 0u;
        const double f = maths::cos(half) / maths::sin(half);
        multiply(x, {f / a.g(2), 0, 0, 0, 0, f, 0, 0, 0, 0, (far + near) / (near - far), -1, 0, 0,
                     2 * far * near / (near - far), 0});
        return 0u;
    });
    drawing("gluLookAt", 18, [](Context &x, const Arguments &a) {
        using Vector = std::array<double, 3>;
        const auto unit = [](Vector v) {
            const double length = maths::hypot(v[0], v[1], v[2]);
            for (double &c : v)
                c = length > 0 ? c / length : c;
            return v;
        };
        const auto cross = [](const Vector &u, const Vector &v) {
            return Vector{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        };
        const Vector ahead = unit({a.g(6) - a.g(0), a.g(8) - a.g(2), a.g(10) - a.g(4)});
        const Vector side = unit(cross(ahead, {a.g(12), a.g(14), a.g(16)}));
        const Vector up = cross(side, ahead);
        multiply(
            x, {side[0], up[0], -ahead[0], 0, side[1], up[1], -ahead[1], 0, side[2], up[2], -ahead[2], 0, 0, 0, 0, 1});
        x.issue(Op::kTranslate, {gl::wordOf(float(-a.g(0))), gl::wordOf(float(-a.g(2))), gl::wordOf(float(-a.g(4)))});
        return 0u;
    });
    // gluPickMatrix(x, y, width, height, viewport): that part of the window fills the volume.
    drawing("gluPickMatrix", 9, [](Context &x, const Arguments &a) {
        const std::array<double, 4> v = readViewport(a.cpu(), a.u(8));
        const double width = a.g(4);
        const double height = a.g(6);
        if (width <= 0 || height <= 0)
            return 0u;
        multiply(x, {v[2] / width, 0, 0, 0, 0, v[3] / height, 0, 0, 0, 0, 1, 0, (v[2] - 2 * (a.g(0) - v[0])) / width,
                     (v[3] - 2 * (a.g(2) - v[1])) / height, 0, 1});
        return 0u;
    });
    // gluProject(x, y, z, model, projection, viewport, window's x, y, z)
    addUtility("gluProject", 12, [](const Arguments &a) {
        Point p =
            times(readMatrix(a.cpu(), a.u(7)), times(readMatrix(a.cpu(), a.u(6)), Point{a.g(0), a.g(2), a.g(4), 1}));
        if (p[3] == 0)
            return 0u;
        for (size_t i = 0; i < 3; ++i)
            p[i] = (p[i] / p[3] + 1) / 2;
        const std::array<double, 4> v = readViewport(a.cpu(), a.u(8));
        gl::writeNumbers(a.cpu(), Kind::kDouble, a.u(9), {v[0] + v[2] * p[0]});
        gl::writeNumbers(a.cpu(), Kind::kDouble, a.u(10), {v[1] + v[3] * p[1]});
        gl::writeNumbers(a.cpu(), Kind::kDouble, a.u(11), {p[2]});
        return 1u;
    });
    addUtility("gluUnProject", 12, [](const Arguments &a) {
        const std::array<double, 4> v = readViewport(a.cpu(), a.u(8));
        const Matrix both = times(readMatrix(a.cpu(), a.u(7)), readMatrix(a.cpu(), a.u(6)));
        const std::optional<Point> p =
            solve(both, {2 * (a.g(0) - v[0]) / v[2] - 1, 2 * (a.g(2) - v[1]) / v[3] - 1, 2 * a.g(4) - 1, 1});
        if (!p || (*p)[3] == 0)
            return 0u;
        for (int i = 0; i < 3; ++i)
            gl::writeNumbers(a.cpu(), Kind::kDouble, a.u(9 + i), {(*p)[size_t(i)] / (*p)[3]});
        return 1u;
    });

    // gluScaleImage(format, width, height, type, pixels, new width, height, type, pixels)
    drawing("gluScaleImage", 9, [](Context &x, const Arguments &a) {
        const uint32_t format = a.u(0);
        const int width = a.i(1);
        const int height = a.i(2);
        const int toWidth = a.i(5);
        const int toHeight = a.i(6);
        if (width < 0 || height < 0 || toWidth < 0 || toHeight < 0)
            return glu::kInvalidValue;
        const int each = gl::pixelLayout(format, a.u(3), width).components;
        if (!each || !gl::pixelLayout(format, a.u(7), toWidth).components)
            return glu::kInvalidEnum;
        std::vector<uint32_t> words;
        gl::appendPixels(words, a.cpu(), x.client.unpack, format, a.u(3), width, height, a.u(4));
        if (!words[0] || !toWidth || !toHeight)
            return 0u;
        const std::vector<double> picture =
            scaled(gl::readComponents(words, width, height, format, a.u(3)), each, width, height, toWidth, toHeight);
        gl::storePixels(a.cpu(), x.client.pack, format, a.u(7), toWidth, toHeight,
                        gl::writeComponents(picture, toWidth, toHeight, format, a.u(7)), a.u(8));
        return 0u;
    });
    // gluBuild1DMipmaps(target, internal format, width, format, type, pixels)
    drawing("gluBuild1DMipmaps", 6, [](Context &x, const Arguments &a) {
        return buildMipmaps(x, a, a.u(1), a.i(2), 1, a.u(3), a.u(4), a.u(5));
    });
    drawing("gluBuild2DMipmaps", 7, [](Context &x, const Arguments &a) {
        return buildMipmaps(x, a, a.u(1), a.i(2), a.i(3), a.u(4), a.u(5), a.u(6));
    });

    addUtility("gluErrorString", 1, [this](const Arguments &a) {
        const char *is = describe(a.u(0));
        return is ? text(a.u(0) + kErrorStrings, is) : 0u;
    });
    addUtility("gluGetString", 1, [this](const Arguments &a) {
        if (a.u(0) == glu::kVersion)
            return text(a.u(0), "1.2");
        return a.u(0) == glu::kExtensions ? text(a.u(0), "") : 0u;
    });
    // NURBS aren't drawn: there's no renderer to be had, which a program
    // is told as if memory had run out.
    addUtility("gluNewNurbsRenderer", 0, [](const Arguments &) { return 0u; });
    constexpr std::pair<const char *, int> kNurbs[] = {
        {"gluDeleteNurbsRenderer", 1}, {"gluBeginSurface", 1},        {"gluBeginCurve", 1},    {"gluEndCurve", 1},
        {"gluEndSurface", 1},          {"gluBeginTrim", 1},           {"gluEndTrim", 1},       {"gluPwlCurve", 5},
        {"gluNurbsCurve", 7},          {"gluNurbsSurface", 11},       {"gluNurbsProperty", 3}, {"gluNurbsCallback", 3},
        {"gluGetNurbsProperty", 3},    {"gluLoadSamplingMatrices", 4}};
    for (const auto &[name, words] : kNurbs)
        addUtility(name, words, [](const Arguments &) { return 0u; });
    provideQuadrics();
    provideTessellator();
}

} // namespace reluva::x86
