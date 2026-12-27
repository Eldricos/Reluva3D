// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The vertex shader of a program for trying programs (devtools/probe_program.h,
// which mirrors its uniforms): the vertex colour times a tint, or the
// tangent frame shown as a colour.
#version 450

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec2 inUv;
layout(location = 4) in vec4 inColor;
layout(location = 5) in vec3 inTangent;
layout(location = 6) in vec3 inBinormal;

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outColor;

// gfx::ProgramView.
layout(set = 1, binding = 0) uniform View {
    mat4 viewProj;
    mat4 model;
    vec4 eye;
} view;

layout(set = 1, binding = 1) uniform Probe {
    vec4 tint;
    vec4 shown; // x: 0 the colour times the tint, 1 the tangent, 2 the binormal (-1 to 1 as 0 to 1)
} probe;

void main() {
    gl_Position = view.viewProj * view.model * vec4(inPos, 1.0);
    outUv = inUv;
    if (probe.shown.x == 1.0)
        outColor = vec4(inTangent * 0.5 + 0.5, 1.0);
    else if (probe.shown.x == 2.0)
        outColor = vec4(inBinormal * 0.5 + 0.5, 1.0);
    else
        outColor = inColor * probe.tint;
}
