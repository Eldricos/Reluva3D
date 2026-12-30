// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The post stage's glow (sdl_post.h): one way of a two-way Gaussian blur,
// drawn by SDL's GPU renderer into the glow's own texture, which keeps
// light, not values. Its inputs are the post shader's.
#version 450

layout(location = 0) in vec4 inColor;
layout(location = 1) in vec2 inUv;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D picture;

layout(set = 3, binding = 0) uniform Blur {
    vec4 stride; // xy: texture coordinates from one tap to the next; z: 1 where the texture holds values, not light
    vec4 bounds; // the texture coordinates the taps stay in, so none reads past the picture: x, y least, z, w most
};

vec3 toLinear(vec3 c) {
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

void main() {
    // Thirteen taps, a sigma of three of them.
    vec3 sum = vec3(0.0);
    float total = 0.0;
    for (int i = -6; i <= 6; ++i) {
        float w = exp(-0.5 * float(i * i) / 9.0);
        vec3 c = texture(picture, clamp(inUv + stride.xy * float(i), bounds.xy, bounds.zw)).rgb;
        sum += w * (stride.z > 0.5 ? toLinear(c) : c);
        total += w;
    }
    outColor = vec4(sum / total, 1.0);
}
