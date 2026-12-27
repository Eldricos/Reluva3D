// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The vertex shader of the effects that light nothing: the position on
// the screen (for vertices given on the screen, the view is the
// identity), and what each pixel shader may take of the vertex.
#version 450
#extension GL_GOOGLE_include_directive : require

#include "effect.glsl"

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outColor;
layout(location = 2) out vec3 outWorld;
layout(location = 3) out vec3 outModel;
layout(location = 4) out vec3 outVolume; // the model's place in a volume texture of offsets.z a side
layout(location = 5) out vec2 outDepth;  // z and w on the screen
layout(location = 6) out vec3 outUvw;    // uv, and uv2's first as the third

void main() {
    vec4 world = view.model * vec4(inPos, 1.0);
    vec4 clip = cloaked(view.viewProj * world);
    gl_Position = clip;
    outUv = inUv + fx.offsets.xy;
    outColor = inColor;
    outWorld = world.xyz / world.w;
    outModel = inPos;
    outVolume = fx.offsets.z != 0.0 ? inPos / fx.offsets.z * 0.5 + 0.5 : vec3(0.0);
    outDepth = clip.zw;
    outUvw = vec3(inUv, inUv2.x);
}
