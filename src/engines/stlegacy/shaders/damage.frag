// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Damage's streaks: black, as opaque as the damage volume's alpha where
// the three coordinates are all inside 0 to 1 and the point is on the
// clip plane's side, transparent elsewhere.
#version 450

layout(location = 2) in vec3 inWorld;
layout(location = 6) in vec3 inUvw;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler3D damageMap;

// render/effects.h's DamageFragmentUniforms.
layout(set = 3, binding = 0) uniform Damage {
    vec4 planePosition; // xyz: a point on the clip plane
    vec4 planeNormal;   // xyz: towards the side kept
} dmg;

void main() {
    float a = 0.0;
    if (all(greaterThan(inUvw, vec3(0.0))) && all(lessThan(inUvw, vec3(1.0)))) {
        if (dot(inWorld - dmg.planePosition.xyz, dmg.planeNormal.xyz) < 0.0)
            discard;
        a = texture(damageMap, inUvw).a;
    }
    outColor = vec4(0.0, 0.0, 0.0, a);
}
