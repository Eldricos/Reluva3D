// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GLU's tessellator: a program's polygon laid on a plane, cut up there
// (polygon_regions.h), and told to its callbacks.

#include "common/maths.h"
#include "emulation/x86/opengl/gl_memory.h"
#include "emulation/x86/opengl/gl_words.h"
#include "emulation/x86/opengl/glu_constants.h"
#include "emulation/x86/opengl/library.h"
#include "emulation/x86/opengl/polygon_regions.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace reluva::x86 {

using gl::Arguments;
using gl::PlanePoint;

namespace {

using Vector3 = std::array<double, 3>;
constexpr double kMostCoordinate = 1e150; // GLU_TESS_MAX_COORD

// Twice a contour's area, along its normal (Newell's method).
Vector3 areaOf(const std::vector<Vector3> &places, const std::vector<uint32_t> &contour) {
    Vector3 sum{};
    for (size_t i = 0; i < contour.size(); ++i) {
        const Vector3 &a = places[contour[i]];
        const Vector3 &b = places[contour[(i + 1) % contour.size()]];
        for (size_t k = 0; k < 3; ++k) {
            const size_t u = (k + 1) % 3;
            const size_t v = (k + 2) % 3;
            sum[k] += (a[u] - b[u]) * (a[v] + b[v]);
        }
    }
    return sum;
}

class Tessellator {
public:
    Tessellator(Win32Process &process, Cpu &cpu) : _process(process), _cpu(cpu) {}

    void beginPolygon(uint32_t data) {
        if (_inPolygon)
            fail(glu::kMissingEndPolygon);
        _data = data;
        _places.clear();
        _vertices.clear();
        _contours.clear();
        _inPolygon = true;
        _inContour = false;
    }
    void beginContour() {
        if (!_inPolygon) {
            fail(glu::kMissingBeginPolygon);
            beginPolygon(0);
        }
        if (_inContour)
            fail(glu::kMissingEndContour);
        _contours.emplace_back();
        _inContour = true;
    }
    void vertex(Vector3 at, uint32_t data) {
        if (!_inContour) {
            fail(_inPolygon ? glu::kMissingBeginContour : glu::kMissingBeginPolygon);
            if (!_inPolygon)
                beginPolygon(0);
            beginContour();
        }
        for (double &c : at) {
            if (std::fabs(c) <= kMostCoordinate)
                continue;
            fail(glu::kCoordTooLarge);
            c = std::clamp(c, -kMostCoordinate, kMostCoordinate);
        }
        _contours.back().push_back(uint32_t(_places.size()));
        _places.push_back(at);
        _vertices.push_back(data);
    }
    void endContour() {
        if (!_inContour)
            fail(glu::kMissingBeginContour);
        _inContour = false;
    }
    void endPolygon() {
        if (!_inPolygon)
            return fail(glu::kMissingBeginPolygon);
        if (_inContour)
            fail(glu::kMissingEndContour);
        _inPolygon = _inContour = false;
        gl::PolygonRegions regions;
        gl::PolygonRegions::Crossing crossing;
        if (callback(glu::kCombine))
            crossing = [this](uint32_t a, uint32_t b, double t, uint32_t c, uint32_t d, double u) {
                return combine(a, b, t, c, d, u);
            };
        if (!regions.build(flattened(), _contours, [this](int winding) { return isInside(winding); }, crossing))
            return fail(glu::kNeedCombineCallback);
        if (boundaryOnly)
            return tellLoops(regions.loops());
        tellTriangles(regions.triangles());
    }

    void fail(uint32_t error) { tell(glu::kError, {error}); }

    std::map<uint32_t, uint32_t> callbacks;
    uint32_t windingRule = glu::kWindingOdd;
    bool boundaryOnly = false;
    double tolerance = 0;
    Vector3 normal{};

private:
    // One, which is called in preference if it takes the polygon's data.
    uint32_t callback(uint32_t which) const {
        for (const uint32_t w : {which + glu::kWithData, which})
            if (const auto it = callbacks.find(w); it != callbacks.end() && it->second)
                return it->second;
        return 0;
    }
    void tell(uint32_t which, std::vector<uint32_t> args) {
        const uint32_t function = callback(which);
        if (!function)
            return;
        if (const auto it = callbacks.find(which + glu::kWithData); it != callbacks.end() && it->second)
            args.push_back(_data);
        uint32_t ignored = 0;
        if (const Error e = _cpu.call(function, args, ignored))
            _cpu.abort(e.message);
    }

    bool isInside(int winding) const {
        switch (windingRule) {
        case glu::kWindingNonzero:
            return winding != 0;
        case glu::kWindingPositive:
            return winding > 0;
        case glu::kWindingNegative:
            return winding < 0;
        case glu::kWindingAbsGeqTwo:
            return std::abs(winding) >= 2;
        default:
            return winding % 2 != 0;
        }
    }

    // The polygon seen along its normal, one coordinate dropped, which keeps
    // the places that are the same the same.
    std::vector<PlanePoint> flattened() const {
        Vector3 along = normal;
        if (along == Vector3{}) {
            // The largest contour's, turned so that all of them together go anticlockwise.
            Vector3 whole{};
            double most = 0;
            for (const std::vector<uint32_t> &c : _contours) {
                const Vector3 area = areaOf(_places, c);
                const double size = maths::hypot(area[0], area[1], area[2]);
                if (size > most)
                    most = size, along = area;
                for (size_t k = 0; k < 3; ++k)
                    whole[k] += area[k];
            }
            if (along[0] * whole[0] + along[1] * whole[1] + along[2] * whole[2] < 0)
                for (double &c : along)
                    c = -c;
        }
        size_t drop = 2;
        for (const size_t k : {size_t(0), size_t(1)})
            if (std::fabs(along[k]) > std::fabs(along[drop]))
                drop = k;
        std::vector<PlanePoint> out;
        for (const Vector3 &p : _places) {
            const double x = p[(drop + 1) % 3];
            out.push_back({along[drop] < 0 ? -x : x, p[(drop + 2) % 3]});
        }
        return out;
    }

    // The program makes a vertex for where two edges cross, out of the four at their ends.
    uint32_t combine(uint32_t a, uint32_t b, double t, uint32_t c, uint32_t d, double u) {
        const std::array<uint32_t, 4> of{a, b, c, d};
        const std::array<double, 4> weights{(1 - t) / 2, t / 2, (1 - u) / 2, u / 2};
        Vector3 at{};
        for (size_t i = 0; i < 4; ++i)
            for (size_t k = 0; k < 3; ++k)
                at[k] += weights[i] * _places[of[i]][k];
        // Its place, the four's data, their weights, and where the new one's data goes.
        const uint32_t memory = _process.memory().alloc(60);
        gl::writeNumbers(_cpu, gl::Kind::kDouble, memory, {at[0], at[1], at[2]});
        for (uint32_t i = 0; i < 4; ++i) {
            _cpu.write32(memory + 24 + 4 * i, _vertices[of[i]]);
            _cpu.write32(memory + 40 + 4 * i, gl::wordOf(float(weights[i])));
        }
        _cpu.write32(memory + 56, 0);
        tell(glu::kCombine, {memory, memory + 24, memory + 40, memory + 56});
        _places.push_back(at);
        _vertices.push_back(_cpu.read32(memory + 56));
        _process.memory().free(memory);
        return uint32_t(_places.size() - 1);
    }

    void tellLoops(const std::vector<std::vector<uint32_t>> &loops) {
        for (const std::vector<uint32_t> &loop : loops) {
            tell(glu::kBegin, {gl::kLineLoop});
            for (const uint32_t p : loop)
                tell(glu::kVertex, {_vertices[p]});
            tell(glu::kEnd, {});
        }
    }
    void tellTriangles(const std::vector<gl::PolygonRegions::Triangle> &triangles) {
        if (triangles.empty())
            return;
        tell(glu::kBegin, {gl::kTriangles});
        int flag = -1;
        for (const gl::PolygonRegions::Triangle &t : triangles)
            for (size_t i = 0; i < 3; ++i) {
                if (flag != int(t.boundary[i])) {
                    flag = int(t.boundary[i]);
                    tell(glu::kEdgeFlag, {uint32_t(flag)});
                }
                tell(glu::kVertex, {_vertices[t.corner[i]]});
            }
        tell(glu::kEnd, {});
    }

    Win32Process &_process;
    Cpu &_cpu;
    uint32_t _data = 0;
    bool _inPolygon = false;
    bool _inContour = false;
    std::vector<Vector3> _places;
    std::vector<uint32_t> _vertices; // the program's data for each
    std::vector<std::vector<uint32_t>> _contours;
};

} // namespace

void OpenGl::State::provideTessellator() {
    // By the addresses the program knows them by.
    const auto all = std::make_shared<std::map<uint32_t, std::shared_ptr<Tessellator>>>();
    addUtility("gluNewTess", 0, [this, all](const Arguments &) {
        const uint32_t at = process.memory().alloc(4);
        (*all)[at] = std::make_shared<Tessellator>(process, cpu);
        return at;
    });
    addUtility("gluDeleteTess", 1, [this, all](const Arguments &a) {
        if (all->erase(a.u(0)))
            process.memory().free(a.u(0));
        return 0u;
    });
    using Use = std::function<void(Tessellator &, const Arguments &)>;
    const auto use = [this, all](const char *name, int words, const Use &function) {
        addUtility(name, words, [all, function](const Arguments &a) {
            const auto it = all->find(a.u(0));
            if (it == all->end())
                return 0u;
            // Kept, as a callback may delete it.
            const std::shared_ptr<Tessellator> t = it->second;
            function(*t, a);
            return 0u;
        });
    };
    use("gluTessBeginPolygon", 2, [](Tessellator &t, const Arguments &a) { t.beginPolygon(a.u(1)); });
    use("gluTessBeginContour", 1, [](Tessellator &t, const Arguments &) { t.beginContour(); });
    use("gluTessEndContour", 1, [](Tessellator &t, const Arguments &) { t.endContour(); });
    use("gluTessEndPolygon", 1, [](Tessellator &t, const Arguments &) { t.endPolygon(); });
    use("gluTessVertex", 3, [](Tessellator &t, const Arguments &a) {
        Vector3 at{};
        for (uint32_t i = 0; i < 3; ++i)
            at[i] = gl::readNumber(a.cpu(), gl::kDouble, a.u(1) + 8 * i);
        t.vertex(at, a.u(2));
    });
    use("gluTessNormal", 7, [](Tessellator &t, const Arguments &a) { t.normal = {a.g(1), a.g(3), a.g(5)}; });
    use("gluTessCallback", 3, [](Tessellator &t, const Arguments &a) {
        if (a.u(1) < glu::kBegin || a.u(1) > glu::kCombineData)
            return t.fail(glu::kInvalidEnum);
        t.callbacks[a.u(1)] = a.u(2);
    });
    use("gluTessProperty", 4, [](Tessellator &t, const Arguments &a) {
        const double value = a.g(2);
        switch (a.u(1)) {
        case glu::kWindingRule:
            if (value < glu::kWindingOdd || value > glu::kWindingAbsGeqTwo)
                return t.fail(glu::kInvalidValue);
            t.windingRule = uint32_t(value);
            return;
        case glu::kBoundaryOnly:
            t.boundaryOnly = value != 0;
            return;
        case glu::kTolerance:
            if (value < 0 || value > 1)
                return t.fail(glu::kInvalidValue);
            t.tolerance = value;
            return;
        default:
            return t.fail(glu::kInvalidEnum);
        }
    });
    use("gluGetTessProperty", 3, [](Tessellator &t, const Arguments &a) {
        double value = 0;
        switch (a.u(1)) {
        case glu::kWindingRule:
            value = t.windingRule;
            break;
        case glu::kBoundaryOnly:
            value = t.boundaryOnly;
            break;
        case glu::kTolerance:
            value = t.tolerance;
            break;
        default:
            return t.fail(glu::kInvalidEnum);
        }
        gl::writeNumbers(a.cpu(), gl::Kind::kDouble, a.u(2), {value});
    });
    // Version 1.1's, whose polygons are contours one after another. What
    // kind each contour is (gluNextContour) the winding rule finds for itself.
    use("gluBeginPolygon", 1, [](Tessellator &t, const Arguments &) {
        t.beginPolygon(0);
        t.beginContour();
    });
    use("gluNextContour", 2, [](Tessellator &t, const Arguments &) {
        t.endContour();
        t.beginContour();
    });
    use("gluEndPolygon", 1, [](Tessellator &t, const Arguments &) {
        t.endContour();
        t.endPolygon();
    });
}

} // namespace reluva::x86
