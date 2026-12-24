// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GLU's functions (docs/common/x86/opengl.md#glu), and the cutting up of
// polygons behind its tessellator.
//
//   reluva-tests common.unit.glu

#include "emulation/x86/opengl/glu_constants.h"
#include "emulation/x86/opengl/polygon_regions.h"
#include "tests/common/gl_program.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <functional>
#include <random>
#include <string>
#include <vector>

using namespace reluva;
namespace gl = x86::gl;
namespace glu = x86::glu;
using Program = test::GlProgram;
using test::near;

namespace {

struct GluProgram : Program {
    template<typename... Args>
    uint32_t utility(const std::string &name, Args... args) {
        std::vector<uint32_t> w;
        (push(w, args), ...);
        return function("glu32.dll", name, w);
    }
    uint32_t doubles(const std::vector<double> &v) {
        const uint32_t a = memory(uint32_t(v.size() * 8));
        std::memcpy(cpu.memory().data() + a, v.data(), v.size() * 8);
        return a;
    }
    double number(uint32_t at) {
        double v = 0;
        std::memcpy(&v, cpu.memory().data() + at, 8);
        return v;
    }
    // A function of the program's, which GLU calls.
    uint32_t callback(const std::string &name, int args, std::function<void(x86::Cpu &)> function) {
        process.provideStdcall("callbacks", name, args, [function = std::move(function)](x86::Cpu &c) {
            function(c);
            return 0u;
        });
        return process.provided("callbacks", name);
    }
};

void testMatrices() {
    GluProgram p;
    p("glMatrixMode", gl::kProjection);
    p.utility("gluPerspective", 90.0, 2.0, 1.0, 3.0);
    std::vector<float> m = p.numbers(gl::kProjectionMatrix, 16);
    CHECK(near(m[0], 0.5f) && near(m[5], 1) && near(m[10], -2) && near(m[11], -1) && near(m[14], -3));
    p("glLoadIdentity");
    p.utility("gluOrtho2D", 0.0, 4.0, 0.0, 2.0);
    m = p.numbers(gl::kProjectionMatrix, 16);
    CHECK(near(m[0], 0.5f) && near(m[5], 1) && near(m[10], -1) && near(m[12], -1) && near(m[13], -1));
    // A quarter of the window, at its corner, made all of it.
    p("glLoadIdentity");
    p.utility("gluPickMatrix", 16.0, 12.0, 32.0, 24.0, p.words({0, 0, 64, 48}));
    m = p.numbers(gl::kProjectionMatrix, 16);
    CHECK(near(m[0], 2) && near(m[5], 2) && near(m[12], 1) && near(m[13], 1));
    p("glMatrixMode", gl::kModelview);
    // From +x, looking at the middle: what's at +y stays up, and -z's on the right.
    p.utility("gluLookAt", 5.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 3.0, 0.0);
    m = p.numbers(gl::kModelviewMatrix, 16);
    CHECK(near(m[8], -1) && near(m[5], 1) && near(m[2], 1) && near(m[14], -5) && near(m[0], 0));

    // To the window and back.
    const uint32_t model = p.doubles({2, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, -4, 1});
    const uint32_t projection = p.doubles({1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -2, -1, 0, 0, -3, 0});
    const uint32_t viewport = p.words({10, 20, 200, 100});
    const uint32_t out = p.memory(24);
    CHECK(p.utility("gluProject", 1.0, 1.0, 1.0, model, projection, viewport, out, out + 8, out + 16) == 1);
    CHECK(near(float(p.number(out)), 10 + 200 * (2.0f / 3 + 1) / 2));
    CHECK(near(float(p.number(out + 8)), 20 + 100 * (1.0f / 3 + 1) / 2));
    CHECK(p.utility("gluUnProject", p.number(out), p.number(out + 8), p.number(out + 16), model, projection, viewport,
                    out, out + 8, out + 16) == 1);
    for (uint32_t i = 0; i < 3; ++i)
        CHECK(std::fabs(p.number(out + 8 * i) - 1) < 1e-9);
    CHECK(p.utility("gluUnProject", 0.0, 0.0, 0.0, p.doubles(std::vector<double>(16)), projection, viewport, out,
                    out + 8, out + 16) == 0);
    CHECK(p.cpu.string(p.utility("gluErrorString", gl::kInvalidEnum)) == "invalid enumerant");
    CHECK(p.cpu.string(p.utility("gluGetString", glu::kVersion)) == "1.2");
    CHECK(p.fine());
}

void testImages() {
    GluProgram p;
    p("glPixelStorei", gl::kUnpackAlignment, 1);
    p("glPixelStorei", gl::kPackAlignment, 1);
    // Halved, each new pixel the average of four; and to another type.
    const uint32_t from = p.bytes({0, 20, 100, 100, 40, 60, 100, 104});
    const uint32_t to = p.memory(16);
    CHECK(p.utility("gluScaleImage", gl::kLuminance, 4, 2, gl::kUnsignedByte, from, 2, 1, gl::kUnsignedByte, to) == 0);
    CHECK(p.cpu.read8(to) == 30 && p.cpu.read8(to + 1) == 101);
    // Doubled, between the two.
    CHECK(p.utility("gluScaleImage", gl::kLuminance, 2, 1, gl::kUnsignedByte, from, 4, 1, gl::kUnsignedByte, to) == 0);
    CHECK(p.cpu.read32(to) == 0x140f0500);
    CHECK(p.utility("gluScaleImage", gl::kRgb, 1, 1, gl::kUnsignedByte, p.bytes({255, 0, 255}), 1, 1,
                    gl::kUnsignedShort565, to) == 0);
    CHECK(p.cpu.read16(to) == 0xf81f);
    CHECK(p.utility("gluScaleImage", 1, 2, 1, gl::kUnsignedByte, from, 1, 1, gl::kUnsignedByte, to) ==
          glu::kInvalidEnum);

    // A picture of 5 x 3 is a texture of 4 x 4, with all its levels.
    std::vector<uint32_t> picture(15, 0xff0080ffu);
    CHECK(p.utility("gluBuild2DMipmaps", gl::kTexture2d, 4, 5, 3, gl::kBgra, gl::kUnsignedByte, p.words(picture)) == 0);
    const uint32_t size = p.memory(4);
    for (const auto &[level, side] : {std::pair(0, 4u), {1, 2u}, {2, 1u}, {3, 0u}}) {
        p("glGetTexLevelParameteriv", gl::kTexture2d, level, gl::kTextureWidth, size);
        CHECK(p.cpu.read32(size) == side);
    }
    p.flat();
    p.clear();
    p("glEnable", gl::kTexture2d);
    p("glColor3f", 1.0f, 1.0f, 1.0f);
    p.quad(0, 0, 2, 2); // by the filter a texture starts with, which needs them all
    CHECK(p.pixel(1, 1) == 0x0080ff);
    CHECK(p.fine());
}

void testQuadrics() {
    GluProgram p;
    p("glMatrixMode", gl::kProjection);
    p("glOrtho", 0.0, 64.0, 0.0, 48.0, -50.0, 50.0);
    p("glMatrixMode", gl::kModelview);
    p("glTranslatef", 32.0f, 24.0f, 0.0f);
    p("glColor3f", 1.0f, 1.0f, 1.0f);
    p("glEnable", gl::kCullFace);
    const uint32_t q = p.utility("gluNewQuadric");
    CHECK(q != 0);
    // Pixels a shape covers, which its size gives.
    const auto covered = [&p] {
        const std::vector<uint32_t> all = p.picture();
        return int(std::count_if(all.begin(), all.end(), [](uint32_t v) { return (v & 0xffffff) != 0; }));
    };
    const auto about = [](int count, double expected) { return std::fabs(count - expected) < expected * 0.04; };
    for (const uint32_t normals : {glu::kSmooth, glu::kFlat}) {
        p.utility("gluQuadricNormals", q, normals);
        p.clear();
        p.utility("gluSphere", q, 20.0, 32, 16);
        CHECK(about(covered(), 3.1416 * 400));
        p.clear();
        p.utility("gluDisk", q, 10.0, 20.0, 32, 3);
        CHECK(about(covered(), 3.1416 * 300) && p.pixel(32, 24) == 0);
        // A quarter, from +y to +x.
        p.clear();
        p.utility("gluPartialDisk", q, 0.0, 20.0, 16, 2, 0.0, 90.0);
        CHECK(about(covered(), 3.1416 * 100) && p.pixel(40, 32) == 0xffffff && p.pixel(24, 32) == 0);
        // The cylinder stands up, seen from the side: 20 wide and 15 high.
        p.clear();
        p("glPushMatrix");
        p("glRotatef", -90.0f, 1.0f, 0.0f, 0.0f);
        p.utility("gluCylinder", q, 10.0, 10.0, 15.0, 32, 4);
        p("glPopMatrix");
        CHECK(about(covered(), 300));
        CHECK(p.pixel(32, 25) == 0xffffff && p.pixel(32, 22) == 0);
        // Outwards for the other side: a disk's then the one that's culled.
        p.utility("gluQuadricOrientation", q, glu::kInside);
        p.clear();
        p.utility("gluDisk", q, 0.0, 20.0, 32, 1);
        CHECK(covered() == 0);
        p.utility("gluQuadricOrientation", q, glu::kOutside);
    }
    // Lit from straight ahead, brightest in the middle.
    p.clear();
    p("glEnable", gl::kLighting);
    p("glEnable", gl::kLight0);
    p.utility("gluQuadricNormals", q, glu::kSmooth);
    p.utility("gluSphere", q, 20.0, 32, 16);
    CHECK(near(p.pixel(32, 24), 0xd6d6d6, 3) && near(p.pixel(48, 24), 0x7d7d7d, 4));
    p("glDisable", gl::kLighting);
    // Its texture coordinates, by feedback: a disk's are where it is.
    p.utility("gluQuadricTexture", q, 1);
    p.utility("gluQuadricDrawStyle", q, glu::kPoint);
    const uint32_t told = p.memory(4096);
    p("glFeedbackBuffer", 1024, gl::k3dColorTexture, told);
    p("glRenderMode", gl::kFeedback);
    p.utility("gluDisk", q, 5.0, 10.0, 4, 1);
    CHECK(p("glRenderMode", gl::kRender) == 8 * 12);
    std::array<float, 24> first{};
    std::memcpy(first.data(), p.cpu.memory().data() + told, sizeof first);
    CHECK(near(first[1], 32) && near(first[2], 34) && near(first[8], 0.5f) && near(first[9], 1));
    CHECK(near(first[13], 42) && near(first[14], 24) && near(first[20], 1) && near(first[21], 0.5f));
    // An outline's only the edges, and an error is told.
    p.utility("gluQuadricDrawStyle", q, glu::kSilhouette);
    p.clear();
    p.utility("gluDisk", q, 0.0, 20.0, 32, 4);
    CHECK(p.pixel(32, 34) == 0 && covered() > 80 && covered() < 160);
    uint32_t error = 0;
    p.utility("gluQuadricCallback", q, glu::kError,
              p.callback("error", 1, [&error](x86::Cpu &c) { error = c.arg(0); }));
    p.utility("gluSphere", q, 1.0, 1, 1);
    CHECK(error == glu::kInvalidValue);
    p.utility("gluDeleteQuadric", q);
    CHECK(p.fine());
}

// What a tessellator tells its callbacks, each vertex's data its address.
struct Told {
    std::vector<uint32_t> begins;
    std::vector<uint32_t> vertices;
    std::vector<uint32_t> flags;
    std::vector<uint32_t> errors;
    int combined = 0;
};

void testTessellator() {
    GluProgram p;
    Told told;
    const uint32_t t = p.utility("gluNewTess");
    p.utility("gluTessCallback", t, glu::kBegin,
              p.callback("begin", 1, [&](x86::Cpu &c) { told.begins.push_back(c.arg(0)); }));
    // With the polygon's data, so that both are told.
    p.utility("gluTessCallback", t, glu::kVertex + glu::kWithData, p.callback("vertex", 2, [&](x86::Cpu &c) {
        CHECK(c.arg(1) == 77);
        told.vertices.push_back(c.arg(0));
    }));
    p.utility("gluTessCallback", t, glu::kEdgeFlag,
              p.callback("flag", 1, [&](x86::Cpu &c) { told.flags.push_back(c.arg(0)); }));
    p.utility("gluTessCallback", t, glu::kError,
              p.callback("error", 1, [&](x86::Cpu &c) { told.errors.push_back(c.arg(0)); }));
    const auto polygon = [&](const std::vector<std::vector<std::array<double, 2>>> &contours) {
        told = {};
        p.utility("gluTessBeginPolygon", t, 77);
        for (const auto &c : contours) {
            p.utility("gluTessBeginContour", t);
            for (const auto &[x, y] : c) {
                // On a plane that faces the viewer the other way.
                const uint32_t at = p.doubles({-x, y, 3});
                p.utility("gluTessVertex", t, at, at);
            }
            p.utility("gluTessEndContour", t);
        }
        p.utility("gluTessEndPolygon", t);
        double area = 0;
        for (size_t i = 0; i + 2 < told.vertices.size() && told.begins[0] == gl::kTriangles; i += 3) {
            const auto x = [&](size_t k) { return -p.number(told.vertices[i + k]); };
            const auto y = [&](size_t k) { return p.number(told.vertices[i + k] + 8); };
            const double one = ((x(1) - x(0)) * (y(2) - y(0)) - (x(2) - x(0)) * (y(1) - y(0))) / 2;
            CHECK(one > 0);
            area += one;
        }
        return area;
    };
    using Contour = std::vector<std::array<double, 2>>;
    const Contour square{{0, 0}, {4, 0}, {4, 4}, {0, 4}};
    const Contour within{{1, 1}, {3, 1}, {3, 3}, {1, 3}};
    CHECK(std::fabs(polygon({square}) - 16) < 1e-9 && told.vertices.size() == 6 && told.begins.size() == 1);
    // The edges are the square's, but for the one between its triangles.
    CHECK(told.flags.size() >= 2);
    CHECK(std::fabs(polygon({square, within}) - 12) < 1e-9);
    p.utility("gluTessProperty", t, glu::kWindingRule, double(glu::kWindingNonzero));
    CHECK(std::fabs(polygon({square, within}) - 16) < 1e-9);
    p.utility("gluTessProperty", t, glu::kWindingRule, double(glu::kWindingAbsGeqTwo));
    CHECK(std::fabs(polygon({square, within}) - 4) < 1e-9);
    p.utility("gluTessProperty", t, glu::kWindingRule, double(glu::kWindingOdd));
    CHECK(polygon({{{0, 0}, {1, 1}, {2, 2}}}) == 0 && told.begins.empty() && told.errors.empty());
    // Its boundary alone, the hole's the other way.
    p.utility("gluTessProperty", t, glu::kBoundaryOnly, 1.0);
    polygon({square, within});
    CHECK(told.begins == std::vector<uint32_t>(2, gl::kLineLoop) && told.vertices.size() == 8);
    p.utility("gluTessProperty", t, glu::kBoundaryOnly, 0.0);

    // One that crosses itself needs a vertex the program makes.
    const Contour bow{{0, 0}, {2, 2}, {2, 0}, {0, 2}};
    p.utility("gluTessNormal", t, 0.0, 0.0, -1.0);
    polygon({bow});
    CHECK(told.begins.empty() && told.errors == std::vector<uint32_t>{glu::kNeedCombineCallback});
    int combined = 0;
    p.utility("gluTessCallback", t, glu::kCombine, p.callback("combine", 4, [&](x86::Cpu &c) {
        ++combined;
        CHECK(p.number(c.arg(0)) == -1 && p.number(c.arg(0) + 8) == 1 && p.number(c.arg(0) + 16) == 3);
        for (uint32_t i = 0; i < 4; ++i)
            CHECK(std::bit_cast<float>(c.read32(c.arg(2) + 4 * i)) == 0.25f && c.read32(c.arg(1) + 4 * i) != 0);
        c.write32(c.arg(3), p.doubles({p.number(c.arg(0)), p.number(c.arg(0) + 8), 3}));
    }));
    CHECK(std::fabs(polygon({bow}) - 2) < 1e-9 && combined == 1);
    // A vertex out of turn.
    told = {};
    p.utility("gluTessVertex", t, p.doubles({0, 0, 0}), 0);
    CHECK(told.errors == std::vector<uint32_t>{glu::kMissingBeginPolygon});
    p.utility("gluDeleteTess", t);
}

// How many times contours go round a place.
int windingAt(const std::vector<gl::PlanePoint> &points, const std::vector<std::vector<uint32_t>> &contours,
              const gl::PlanePoint &at) {
    int winding = 0;
    for (const auto &c : contours)
        for (size_t i = 0; i < c.size(); ++i) {
            const gl::PlanePoint &a = points[c[i]];
            const gl::PlanePoint &b = points[c[(i + 1) % c.size()]];
            if ((a.y <= at.y) != (b.y <= at.y) && a.x + (at.y - a.y) / (b.y - a.y) * (b.x - a.x) > at.x)
                winding += a.y < b.y ? 1 : -1;
        }
    return winding;
}

// Random contours, many on a coarse grid so that points and edges fall on
// one another: a place is in one triangle if its winding number is inside,
// and in none if not.
void testRegions() {
    std::mt19937 random(7);
    const auto upTo = [&random](uint32_t n) { return uint32_t(random() % n); };
    const std::function<bool(int)> rules[] = {[](int w) { return w % 2 != 0; }, [](int w) { return w != 0; },
                                              [](int w) { return w > 0; }, [](int w) { return std::abs(w) >= 2; }};
    int wrong = 0;
    for (int round = 0; round < 4000; ++round) {
        std::vector<gl::PlanePoint> points;
        std::vector<std::vector<uint32_t>> contours(1 + upTo(3));
        const bool grid = round % 2 == 0;
        for (auto &c : contours)
            for (uint32_t n = 3 + upTo(7); n > 0; --n) {
                c.push_back(uint32_t(points.size()));
                points.push_back(grid ? gl::PlanePoint{double(upTo(7)), double(upTo(7))}
                                      : gl::PlanePoint{upTo(100000) / 14000.0, upTo(100000) / 14000.0});
            }
        std::vector<gl::PlanePoint> all = points;
        gl::PolygonRegions regions;
        const auto &inside = rules[size_t(round / 2 % 4)];
        const bool done = regions.build(
            points, contours, inside, [&all](uint32_t a, uint32_t b, double t, uint32_t, uint32_t, double) {
                all.push_back({all[a].x + (all[b].x - all[a].x) * t, all[a].y + (all[b].y - all[a].y) * t});
                return uint32_t(all.size() - 1);
            });
        CHECK(done);
        const auto triangles = regions.triangles();
        bool right = true;
        for (int k = 0; k < 40 && right; ++k) {
            const gl::PlanePoint at{upTo(100000) / 14000.0 + 1e-5, upTo(100000) / 14000.0 + 1e-5};
            int in = 0;
            for (const auto &t : triangles) {
                const auto side = [&](size_t i) {
                    const gl::PlanePoint &a = all[t.corner[i]];
                    const gl::PlanePoint &b = all[t.corner[(i + 1) % 3]];
                    return (b.x - a.x) * (at.y - a.y) - (b.y - a.y) * (at.x - a.x) > 0;
                };
                in += side(0) && side(1) && side(2);
            }
            right = in == int(inside(windingAt(points, contours, at)));
        }
        wrong += !right;
    }
    if (wrong)
        std::printf("%d polygons of 4000 cut up wrongly\n", wrong);
    CHECK(wrong == 0);
}

} // namespace

static const test::Suite kSuite("common.unit.glu",
                                {
                                    {"matrices", [](const std::filesystem::path &) { testMatrices(); }},
                                    {"images", [](const std::filesystem::path &) { testImages(); }},
                                    {"quadrics", [](const std::filesystem::path &) { testQuadrics(); }},
                                    {"tessellator", [](const std::filesystem::path &) { testTessellator(); }},
                                    {"regions", [](const std::filesystem::path &) { testRegions(); }},
                                });
