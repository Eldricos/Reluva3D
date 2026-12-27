// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the vertex shaders of Legacy's effects share (included, not a
// shader of its own): the inputs, the view, the block of the effect's
// parameters that render/effects.h's EffectVertexUniforms mirrors, and the
// game's own light, which fades to nothing over a length past where it
// starts to.

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec2 inUv2;
layout(location = 3) in vec3 inNormal;
layout(location = 4) in vec4 inColor;

// gfx::ProgramView.
layout(set = 1, binding = 0) uniform View {
    mat4 viewProj;
    mat4 model;
    vec4 eye; // xyz: the camera; w: the call's time
} view;

layout(set = 1, binding = 1) uniform Effect {
    vec4 lightPosition[4]; // xyz: in the world; w: the length it fades over
    vec4 lightColor[4];    // rgb; w: how far it reaches before it fades
    vec4 ambient;          // the material's
    vec4 diffuse;
    vec4 specular;         // w: the highlight's power
    vec4 globalAmbient;    // the fixed function's
    vec4 offsets;          // xy: added to the texture coordinates; z: a volume's size in the model
    vec4 cloak;            // x: the distortion's amplitude (0: none); y: its time
    ivec4 counts;          // x: the lights; y: EffectVertexUniforms' flags
} fx;

// The model's normals into the world, as the effects turn them.
vec3 worldNormal(vec3 n) {
    return normalize(transpose(inverse(mat3(view.model))) * n);
}

// Towards light i from a point in the world (xyz) and how much of the
// light reaches it (w): all of it as far as it reaches, then less over
// the length it fades over, and none past.
vec4 effectLight(int i, vec3 world) {
    vec3 d = fx.lightPosition[i].xyz - world;
    float len = length(d);
    float past = len - fx.lightColor[i].w;
    float reach = fx.lightPosition[i].w > 0.0 ? clamp(1.0 - past / fx.lightPosition[i].w, 0.0, 1.0)
                                              : (past <= 0.0 ? 1.0 : 0.0);
    return vec4(len > 0.0 ? d / len : vec3(0.0), reach);
}

// A ship's cloaking ripple, added to the position on the screen: the same
// offset across and down, a wave over the screen moving with time.
vec4 cloaked(vec4 clip) {
    if (fx.cloak.x != 0.0)
        clip.xy += sin(clip.x * 0.15 + clip.y * 0.15 + 6.0 * fx.cloak.y) * fx.cloak.x;
    return clip;
}
