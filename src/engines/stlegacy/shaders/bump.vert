// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A surface lit by one directed light through a normal map, diffuse and
// specular: Reluva's own, a first program for Legacy (engines/stlegacy/
// render/programs.h mirrors its uniforms). The light's and the half
// vector's directions go to the fragment shader in the surface's tangent
// space, where the normal map's normals are.
#version 450

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec2 inUv;
layout(location = 3) in vec3 inNormal;
layout(location = 5) in vec3 inTangent;
layout(location = 6) in vec3 inBinormal;

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec3 outLight; // towards the light, in tangent space
layout(location = 2) out vec3 outHalf;  // halfway between it and towards the camera

// gfx::ProgramView.
layout(set = 1, binding = 0) uniform View {
    mat4 viewProj;
    mat4 model;
    vec4 eye; // xyz: the camera
} view;

layout(set = 1, binding = 1) uniform Light {
    vec4 direction; // xyz: towards the light, in the world
} light;

void main() {
    vec4 world = view.model * vec4(inPos, 1.0);
    gl_Position = view.viewProj * world;
    outUv = inUv;
    // The model's rotation and scale, taken to keep directions as they
    // are (no shear in Legacy's node matrices).
    mat3 m = mat3(view.model);
    vec3 n = normalize(m * inNormal);
    vec3 t = normalize(m * inTangent);
    vec3 b = normalize(m * inBinormal);
    vec3 l = normalize(light.direction.xyz);
    vec3 v = normalize(view.eye.xyz - world.xyz / world.w);
    vec3 h = normalize(l + v);
    outLight = vec3(dot(l, t), dot(l, b), dot(l, n));
    outHalf = vec3(dot(h, t), dot(h, b), dot(h, n));
}
