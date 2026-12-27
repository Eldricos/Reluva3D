// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A shield's glow where it's hit, brightest at the impact point and fading
// over its coverage, its noise from a cube texture by the model's own
// position: a beam's flickering with time, or a bullet's a ring that
// spreads and fades over the hit's time.
#version 450

layout(location = 2) in vec3 inWorld;
layout(location = 3) in vec3 inModel;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform samplerCube noiseMap;

// render/effects.h's ShieldFragmentUniforms.
layout(set = 3, binding = 0) uniform Shield {
    vec4 impact; // xyz: the impact point, in the world; w: the coverage
    vec4 color;
    vec4 times;  // x: the effects' time, y: the hit's (0 to 1)
    ivec4 kind;  // x: 0 a beam's, 1 a bullet's
} shield;

// A cube that is none below 0.
float cubed(float x) {
    return x > 0.0 ? x * x * x : 0.0;
}

void main() {
    vec4 noise = texture(noiseMap, inModel);
    if (shield.kind.x == 0) {
        float i = 1.0 - length((inWorld - shield.impact.xyz) / (shield.impact.w * 2.0));
        float r = min(noise.r * noise.r * 4.0, 1.0);
        r = max(mod(r + shield.times.x, 1.4), 0.6);
        if (r > 1.0)
            r = 2.0 - r;
        vec3 c = r * shield.color.rgb * i + cubed(i);
        outColor = vec4(c, i * r * shield.color.a);
        return;
    }
    float t = shield.times.y;
    float i = 1.0 - abs(length((inWorld - shield.impact.xyz) / shield.impact.w) + 1.0 - t - 2.0 * t);
    vec3 c = shield.color.rgb * i + noise.r * i * 0.3 + cubed(i) * 0.5;
    outColor = vec4(c, i * (1.0 - t) * shield.color.a);
}
