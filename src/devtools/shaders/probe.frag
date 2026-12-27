// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The fragment shader of the program for trying programs: one of its
// four textures, one of each type and a second 2D one, or the colour,
// times a scale.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inColor;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D first;
layout(set = 2, binding = 1) uniform samplerCube cube;
layout(set = 2, binding = 2) uniform sampler3D volume;
layout(set = 2, binding = 3) uniform sampler2D fourth;

layout(set = 3, binding = 0) uniform Probe {
    vec4 scale;
    vec4 at;   // xyz: the cube's direction; w: the volume's third coordinate
    vec4 pick; // x: 0 the colour, 1 the first texture times it, 2 the cube, 3 the volume, 4 the fourth texture
} probe;

void main() {
    vec4 c = inColor;
    if (probe.pick.x == 1.0)
        c = texture(first, inUv) * inColor;
    else if (probe.pick.x == 2.0)
        c = texture(cube, probe.at.xyz);
    else if (probe.pick.x == 3.0)
        c = texture(volume, vec3(inUv, probe.at.w));
    else if (probe.pick.x == 4.0)
        c = texture(fourth, inUv);
    outColor = c * probe.scale;
}
