// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The post stage's source pass (sdl_post.h): the game's picture as a
// tube was sent and kept it, drawn by SDL's GPU renderer into a texture
// of the picture's size, which the post shader then draws in its place.
// The picture is sampler 0 of set 2, this pass's last result sampler 1.
#version 450

layout(location = 0) in vec4 inColor;
layout(location = 1) in vec2 inUv;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D picture;
layout(set = 2, binding = 1) uniform sampler2D previous;

layout(set = 3, binding = 0) uniform Source {
    vec4 frame; // x: composite (0-1), y: persistence, the share of last frame's light kept (0-0.9),
                // z: interlace (0, 1), w: this frame's field (0 even lines, 1 odd)
    vec4 from;  // the picture's part of its texture, texture coordinates: x, y, width, height
    vec4 pixel; // xy: a picture pixel in texture coordinates; z: the picture's lines
};

vec3 toLinear(vec3 c) {
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

vec3 toEncoded(vec3 c) {
    c = clamp(c, 0.0, 1.0);
    return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}

// NTSC's YIQ (FCC's 1953 coefficients).
const mat3 kToYiq = mat3(0.299, 0.596, 0.211, 0.587, -0.274, -0.523, 0.114, -0.322, 0.312);
const mat3 kToRgb = mat3(1.0, 1.0, 1.0, 0.956, -0.272, -1.106, 0.621, -0.647, 1.703);

void main() {
    vec3 c = texture(picture, inUv).rgb;
    if (frame.x > 0.0) {
        // Composite: the signal's values, its brightness sharp and its
        // colour blurred across, a sigma of up to two picture pixels.
        vec3 yiq = kToYiq * c;
        vec2 chroma = vec2(0.0);
        float total = 0.0;
        float sigma = 2.0 * frame.x;
        for (int i = -6; i <= 6; ++i) {
            float at = float(i) * sigma / 3.0;
            float w = exp(-0.5 * float(i * i) / 9.0);
            vec2 uv = clamp(inUv + vec2(at * pixel.x, 0.0), from.xy, from.xy + from.zw);
            chroma += w * (kToYiq * texture(picture, uv).rgb).yz;
            total += w;
        }
        c = clamp(kToRgb * vec3(yiq.x, chroma / total), 0.0, 1.0);
    }
    vec3 light = toLinear(c);
    if (frame.y > 0.0 || frame.z > 0.0) {
        vec3 last = toLinear(texture(previous, (inUv - from.xy) / from.zw).rgb);
        float line = floor((inUv.y - from.y) / from.w * pixel.z);
        if (frame.z > 0.0 && mod(line, 2.0) != frame.w)
            // Not this field's: the last one's, fading; by half without
            // persistence.
            light = last * (frame.y > 0.0 ? frame.y : 0.5);
        else
            light = max(light, last * frame.y);
    }
    outColor = vec4(toEncoded(light), 1.0);
}
