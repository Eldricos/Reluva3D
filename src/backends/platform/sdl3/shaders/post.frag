// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The post stage (sdl_post.h): the game's picture drawn into the window
// by SDL's GPU renderer with this in place of its own fragment shader.
// Its inputs are that renderer's: the vertex colour, then the texture
// coordinate; the picture is sampler 0 of set 2, these uniforms set 3.
#version 450

layout(location = 0) in vec4 inColor;
layout(location = 1) in vec2 inUv;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D picture;

layout(set = 3, binding = 0) uniform Post {
    vec4 scale; // xy: window pixels a texel, across and down
    vec4 look;  // x: scaling (0 as sampled, 1 area, 2 in linear light), y: scanlines (0-1),
                // z: brightness (a factor on linear light), w: contrast (an exponent about mid-grey)
};

// sRGB's curve (IEC 61966-2-1), as the picture's values are taken to be.
vec3 toLinear(vec3 c) {
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

vec3 toEncoded(vec3 c) {
    c = clamp(c, 0.0, 1.0);
    return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}

// Each window pixel covers 1/scale texels; a texel edge inside that span
// is a blend of the two by how much of it each covers, which the linear
// sampler gives at the right place. Shrinking, plain linear.
vec2 areaUv(vec2 t, vec2 size) {
    vec2 span = 0.5 / max(scale.xy, vec2(1e-4));
    vec2 edge = floor(t + span);
    vec2 past = clamp((t + span - edge) / (2.0 * span), 0.0, 1.0);
    vec2 uv = (edge - 0.5 + past) / size;
    return mix(uv, t / size, step(vec2(0.5), span));
}

// The four nearest texels blended as light, not as their values.
vec3 linearLight(vec2 t, ivec2 size) {
    vec2 p = t - 0.5;
    ivec2 i = ivec2(floor(p));
    vec2 f = p - vec2(i);
    ivec2 hi = size - 1;
    vec3 a = toLinear(texelFetch(picture, clamp(i, ivec2(0), hi), 0).rgb);
    vec3 b = toLinear(texelFetch(picture, clamp(i + ivec2(1, 0), ivec2(0), hi), 0).rgb);
    vec3 c = toLinear(texelFetch(picture, clamp(i + ivec2(0, 1), ivec2(0), hi), 0).rgb);
    vec3 d = toLinear(texelFetch(picture, clamp(i + ivec2(1, 1), ivec2(0), hi), 0).rgb);
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

void main() {
    ivec2 isize = textureSize(picture, 0);
    vec2 size = vec2(isize);
    vec2 t = inUv * size;
    // Fewer than two window pixels a line can't show a line's beam;
    // from two, fully.
    float lines = look.y * clamp(scale.y - 1.0, 0.0, 1.0);
    // With scanlines a line is one colour down its height: its centre's.
    vec2 at = lines > 0.0 ? vec2(t.x, floor(t.y) + 0.5) : t;

    vec3 light;
    float alpha = 1.0;
    if (look.x == 2.0) {
        light = linearLight(at, isize);
    } else {
        vec4 c = texture(picture, look.x == 1.0 ? areaUv(at, size) : at / size);
        light = toLinear(c.rgb);
        alpha = c.a;
    }

    // Contrast turns about middle grey (0.5 as a value) so black stays
    // black; brightness is more light, as turning a set's knob up was.
    const float kMid = 0.214;
    light = look.z * kMid * pow(light / kMid, vec3(look.w));

    if (lines > 0.0) {
        // A beam's height across the line, wider where it's brighter, as a
        // tube's spot grew with its current; scaled so a line's light
        // stays about what it was, up to twice where it's narrow.
        float luma = dot(light, vec3(0.2126, 0.7152, 0.0722));
        float sigma = mix(0.16, 0.34, clamp(luma, 0.0, 1.0));
        float d = fract(t.y) - 0.5;
        float beam = exp(-0.5 * (d * d) / (sigma * sigma));
        float gain = min(2.0, 1.0 / (sigma * 2.5066));
        light *= mix(1.0, beam * gain, lines);
    }

    outColor = vec4(toEncoded(light), alpha) * inColor;
}
