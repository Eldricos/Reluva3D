// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/retained.h"

#include <cmath>
#include <functional>
#include <random>

namespace reluva::x86::rm {

void provideFunctions(Win32Process &process) {
    auto provide = [&](const char *name, int args, const std::function<uint32_t(Cpu &)> &fn) {
        process.provideStdcall("d3drm.dll", name, args, fn);
    };
    // Each writes to where its first argument says, and returns that.
    auto vector = [&](const char *name, int args, const std::function<Vector(Cpu &)> &fn) {
        provide(name, args, [fn](Cpu &c) {
            writeVector(c, c.arg(0), fn(c));
            return c.arg(0);
        });
    };
    auto quaternion = [&](const char *name, int args, const std::function<Quaternion(Cpu &)> &fn) {
        provide(name, args, [fn](Cpu &c) {
            writeQuaternion(c, c.arg(0), fn(c));
            return c.arg(0);
        });
    };

    provide("D3DRMCreateColorRGB", 3,
            [](Cpu &c) { return colorRgb(asFloat(c.arg(0)), asFloat(c.arg(1)), asFloat(c.arg(2))); });
    provide("D3DRMCreateColorRGBA", 4, [](Cpu &c) {
        return colorRgb(asFloat(c.arg(0)), asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3)));
    });
    auto part = [&](const char *name, int shift) {
        provide(name, 1, [shift](Cpu &c) { return returnFloat(c, float((c.arg(0) >> shift) & 0xff) / 255.0f); });
    };
    part("D3DRMColorGetRed", 16);
    part("D3DRMColorGetGreen", 8);
    part("D3DRMColorGetBlue", 0);
    part("D3DRMColorGetAlpha", 24);

    vector("D3DRMVectorAdd", 3, [](Cpu &c) {
        const Vector a = readVector(c, c.arg(1));
        const Vector b = readVector(c, c.arg(2));
        return Vector{a[0] + b[0], a[1] + b[1], a[2] + b[2]};
    });
    vector("D3DRMVectorSubtract", 3, [](Cpu &c) {
        const Vector a = readVector(c, c.arg(1));
        const Vector b = readVector(c, c.arg(2));
        return Vector{a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    });
    vector("D3DRMVectorReflect", 3, [](Cpu &c) { // (out, ray, normal)
        const Vector ray = readVector(c, c.arg(1));
        const Vector n = readVector(c, c.arg(2));
        const float k = 2 * dot(ray, n);
        return Vector{ray[0] - k * n[0], ray[1] - k * n[1], ray[2] - k * n[2]};
    });
    vector("D3DRMVectorCrossProduct", 3,
           [](Cpu &c) { return cross(readVector(c, c.arg(1)), readVector(c, c.arg(2))); });
    provide("D3DRMVectorDotProduct", 2,
            [](Cpu &c) { return returnFloat(c, dot(readVector(c, c.arg(0)), readVector(c, c.arg(1)))); });
    vector("D3DRMVectorNormalize", 1, [](Cpu &c) { return normalized(readVector(c, c.arg(0))); });
    provide("D3DRMVectorModulus", 1, [](Cpu &c) {
        const Vector v = readVector(c, c.arg(0));
        return returnFloat(c, std::sqrt(dot(v, v)));
    });
    vector("D3DRMVectorRotate", 4, [](Cpu &c) { // (out, vector, axis, angle): made one unit long, as documented
        const Matrix turn = rotation(readVector(c, c.arg(2)), asFloat(c.arg(3)));
        return normalized(transformDirection(readVector(c, c.arg(1)), turn));
    });
    vector("D3DRMVectorScale", 3, [](Cpu &c) {
        const Vector v = readVector(c, c.arg(1));
        const float k = asFloat(c.arg(2));
        return Vector{v[0] * k, v[1] * k, v[2] * k};
    });
    // Its own numbers, the same each run, as a recording played back needs.
    vector("D3DRMVectorRandom", 1, [numbers = std::minstd_rand()](Cpu &) mutable {
        for (;;) { // from the ball inside the cube, so no way is likelier than another
            Vector v;
            for (float &f : v)
                f = float(numbers() - std::minstd_rand::min()) /
                        float(std::minstd_rand::max() - std::minstd_rand::min()) * 2 -
                    1;
            const float square = dot(v, v);
            if (square > 1e-4f && square <= 1)
                return normalized(v);
        }
    });

    quaternion("D3DRMQuaternionFromRotation", 3,
               [](Cpu &c) { return quaternionOf(readVector(c, c.arg(1)), asFloat(c.arg(2))); });
    quaternion("D3DRMQuaternionMultiply", 3,
               [](Cpu &c) { return multiply(readQuaternion(c, c.arg(1)), readQuaternion(c, c.arg(2))); });
    quaternion("D3DRMQuaternionSlerp", 4, [](Cpu &c) {
        return slerp(readQuaternion(c, c.arg(1)), readQuaternion(c, c.arg(2)), asFloat(c.arg(3)));
    });
    quaternion("D3DRMQuaternionFromMatrix", 2, [](Cpu &c) { return quaternionOf(readMatrix(c, c.arg(1))); });
    provide("D3DRMMatrixFromQuaternion", 2, [](Cpu &c) {
        writeMatrix(c, c.arg(0), matrixOf(readQuaternion(c, c.arg(1))));
        return 0u;
    });
}

} // namespace reluva::x86::rm
