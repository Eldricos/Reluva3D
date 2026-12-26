// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Vertex shader for draw calls with a gfx::Shading (graphics/gfx3d.h).
// Resource sets as in draw.vert.
#version 450

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec2 inUv2;
layout(location = 3) in vec3 inNormal;
layout(location = 4) in vec4 inColor;

layout(location = 0) out vec4 outUv01; // the first two textures' coordinates
layout(location = 1) out vec4 outUv23;
layout(location = 2) out vec4 outTint;
layout(location = 3) out vec3 outLight; // all but the sun's
layout(location = 4) out vec3 outNormal;
layout(location = 5) out vec3 outWorld;
layout(location = 6) out vec3 outMore; // xy: kMix's shares, z: depth along the view

layout(set = 1, binding = 0) uniform Draw {
    mat4 viewProj;
    mat4 model;
    vec4 map[8];        // two rows a texture
    vec4 color;
    vec4 mode;          // x: map from the world, y: 1 colours tint, 2 are light, z: their scale, w: how many lights
    vec4 ambientTop;
    vec4 ambientBottom;
    vec4 lightPos[4];   // w: radius
    vec4 lightColor[4];
};

void main() {
    vec4 world = model * vec4(inPos, 1.0);
    gl_Position = viewProj * world;
    // Right for turns, and scales the same every way.
    vec3 n = normalize(mat3(model) * inNormal);
    vec4 from = mode.x > 0.5 ? vec4(world.xyz, 1.0) : vec4(inUv, 0.0, 1.0);
    outUv01 = vec4(dot(map[0], from), dot(map[1], from), dot(map[2], from), dot(map[3], from));
    outUv23 = vec4(dot(map[4], from), dot(map[5], from), dot(map[6], from), dot(map[7], from));

    int colors = int(mode.y + 0.5);
    outTint = colors == 1 ? color * inColor : color;
    vec3 light = mix(ambientBottom.rgb, ambientTop.rgb, 0.5 + 0.5 * n.y);
    if (colors == 2)
        light += inColor.rgb * mode.z;
    int count = int(mode.w + 0.5);
    for (int i = 0; i < count; ++i) {
        vec3 to = lightPos[i].xyz - world.xyz;
        float square = dot(to, to);
        float near = 1.0 - square / (lightPos[i].w * lightPos[i].w);
        if (near > 0.0)
            light += lightColor[i].rgb * near * max(0.0, dot(n, to / sqrt(max(square, 1e-12))));
    }
    outLight = light;
    outNormal = n;
    outWorld = world.xyz;
    outMore = vec3(inUv2, gl_Position.w);
}
