// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// probe.vert without the tangent frame, for meshes that have none; its
// own uniforms the same.
#version 450

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec2 inUv;
layout(location = 4) in vec4 inColor;

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outColor;

layout(set = 1, binding = 0) uniform View {
    mat4 viewProj;
    mat4 model;
    vec4 eye;
} view;

layout(set = 1, binding = 1) uniform Probe {
    vec4 tint;
    vec4 shown;
} probe;

void main() {
    gl_Position = view.viewProj * view.model * vec4(inPos, 1.0);
    outUv = inUv;
    outColor = inColor * probe.tint;
}
