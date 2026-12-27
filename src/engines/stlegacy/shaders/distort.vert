// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The surfaces that bend the screen's copy seen through them: the way
// from the camera to the point, in the surface's tangent space, and where
// to read the copy. Cloaking's reads it where the point falls on the
// screen, before its ripple moves the point; the transwarp portal's by the
// model's own coordinates twisted and scrolled (counts.z 1), the screen
// position not taken (a quirk of the effect's), faded out above y 160.
#version 450
#extension GL_GOOGLE_include_directive : require

#include "effect.glsl"

layout(location = 5) in vec3 inTangent;
layout(location = 6) in vec3 inBinormal;

layout(location = 0) out vec3 outCopyUv; // z: the portal's alpha
layout(location = 1) out vec2 outNormalUv;
layout(location = 2) out vec3 outIncident;

void main() {
    vec4 world = view.model * vec4(inPos, 1.0);
    vec4 clip = view.viewProj * world;
    // The camera less the model's place, against the point in the model:
    // as the effects have it, not the camera brought into the model.
    vec3 camera = view.eye.xyz - view.model[3].xyz;
    outIncident = toTangent(inPos - camera, inTangent, inBinormal);
    float t = view.eye.w;
    if (fx.counts.z == 0) {
        vec2 s = (clip.xy / clip.w + 1.0) * 0.5;
        outCopyUv = vec3(s.x, 1.0 - s.y, 0.0);
        outNormalUv = inUv;
        gl_Position = cloaked(clip);
    } else {
        outCopyUv = vec3(inUv.x + inPos.y * 0.01, inUv.y - t * 0.2, clamp(160.0 - inPos.y, 0.0, 1.0));
        outNormalUv = inUv - vec2(0.0, t * 0.08);
        gl_Position = clip;
    }
}
