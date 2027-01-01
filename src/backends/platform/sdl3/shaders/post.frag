// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The post stage (sdl_post.h): the game's picture drawn into the window
// by SDL's GPU renderer with this in place of its own fragment shader.
// Its inputs are that renderer's: the vertex colour, then the texture
// coordinate; the picture is sampler 0 of set 2, its glow (blur.frag's,
// as light) sampler 1, these uniforms set 3.
#version 450

layout(location = 0) in vec4 inColor;
layout(location = 1) in vec2 inUv;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D picture;
layout(set = 2, binding = 1) uniform sampler2D glow;

layout(set = 3, binding = 0) uniform Post {
    vec4 scale; // xy: window pixels a texel, across and down; z: the tube's lines a texel's (1, 2);
                // w: convergence, texels red is right of green and blue left
    vec4 look;  // x: scaling (0 as sampled, 1 area, 2 in linear light), y: scanlines (0-1),
                // z: brightness (a factor on linear light), w: contrast (an exponent about mid-grey)
    vec4 crt;   // x: mask (0-1), y: its type (0 grille, 1 slot, 2 shadow), z: vignette (0-1)
    vec4 dest;  // the picture's place in the window, pixels: x, y, width, height
    vec4 from;  // the texture's part drawn there, as texture coordinates: x, y, width, height
    vec4 shape; // x: crt::warp's bulge; y: the corners' radius, window pixels
    vec4 shine; // x: bloom (0-1), y: halation (0-1)
    vec4 vision[3]; // the colour-vision matrix's rows on light; vision[0].w: 1 where it's on
    vec4 gamma; // x: 1 where the ramp is applied
    vec4 ramp[192]; // the game's gamma ramp, red's 256 values out, green's, blue's, four a vec4
};

float rampAt(int n) {
    return ramp[n >> 2][n & 3];
}

// The game's gamma ramp on a picture's values, as a card's DAC put it
// between them and the screen; between its entries, in proportion.
vec3 ramped(vec3 v) {
    if (gamma.x == 0.0)
        return v;
    vec3 p = clamp(v, 0.0, 1.0) * 255.0;
    ivec3 i = ivec3(floor(p));
    ivec3 j = min(i + 1, ivec3(255));
    vec3 f = p - vec3(i);
    return vec3(mix(rampAt(i.r), rampAt(j.r), f.r), mix(rampAt(256 + i.g), rampAt(256 + j.g), f.g),
                mix(rampAt(512 + i.b), rampAt(512 + j.b), f.b));
}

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

// common/crt.cpp's mask, by the window's pixels.
vec3 maskTint(vec2 window) {
    int x = int(floor(window.x));
    int y = int(floor(window.y));
    vec3 out_ = vec3(1.0 - crt.x);
    int lit = x % 3;
    if (crt.y == 2.0)
        lit = (x + y % 2) % 3;
    else if (crt.y == 1.0 && (y + ((x / 3) % 2) * 2) % 4 == 3)
        return out_;
    out_[lit] = 1.0;
    return out_;
}

// The four nearest texels blended as light, not as their values.
vec3 linearLight(vec2 t, ivec2 size) {
    vec2 p = t - 0.5;
    ivec2 i = ivec2(floor(p));
    vec2 f = p - vec2(i);
    ivec2 hi = size - 1;
    vec3 a = toLinear(ramped(texelFetch(picture, clamp(i, ivec2(0), hi), 0).rgb));
    vec3 b = toLinear(ramped(texelFetch(picture, clamp(i + ivec2(1, 0), ivec2(0), hi), 0).rgb));
    vec3 c = toLinear(ramped(texelFetch(picture, clamp(i + ivec2(0, 1), ivec2(0), hi), 0).rgb));
    vec3 d = toLinear(ramped(texelFetch(picture, clamp(i + ivec2(1, 1), ivec2(0), hi), 0).rgb));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// The picture's light at texel position `at`, as Pixels says.
vec4 sampleLight(vec2 at, vec2 size, ivec2 isize) {
    if (look.x == 2.0)
        return vec4(linearLight(at, isize), 1.0);
    vec4 c = texture(picture, look.x == 1.0 ? areaUv(at, size) : at / size);
    // The sampler's blend comes first: between two pixels, the ramp of
    // their blend, which differs from the blend of their ramps only where
    // the ramp bends.
    return vec4(toLinear(ramped(c.rgb)), c.a);
}

void main() {
    ivec2 isize = textureSize(picture, 0);
    vec2 size = vec2(isize);
    // The tube's shape (common/crt.cpp's warp): where it shows the picture,
    // and how much of this pixel is inside its rounded corners.
    vec2 uv = inUv;
    float inside = 1.0;
    if (shape.x > 0.0 || shape.y > 0.0) {
        vec2 p = (gl_FragCoord.xy - dest.xy) / max(dest.zw, vec2(1.0)) * 2.0 - 1.0;
        p = vec2(p.x * (1.0 + shape.x * p.y * p.y), p.y * (1.0 + shape.x * p.x * p.x));
        vec2 halfSize = dest.zw * 0.5;
        float radius = min(shape.y, min(halfSize.x, halfSize.y));
        vec2 q = abs(p) * halfSize - (halfSize - radius);
        float d = length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - radius;
        inside = clamp(0.5 - d, 0.0, 1.0);
        uv = from.xy + (clamp(p, -1.0, 1.0) * 0.5 + 0.5) * from.zw;
    }
    vec2 t = uv * size;
    // The tube's lines: one a texel's, or two where it's double-scanned.
    float rows = t.y * scale.z;
    // Fewer than two window pixels a line can't show a line's beam;
    // from two, fully.
    float lines = look.y * clamp(scale.y / scale.z - 1.0, 0.0, 1.0);
    // With scanlines a line is one colour down its height: its centre's.
    vec2 at = lines > 0.0 ? vec2(t.x, (floor(rows) + 0.5) / scale.z) : t;

    vec4 c = sampleLight(at, size, isize);
    vec3 light = c.rgb;
    float alpha = c.a;
    // Convergence: the red and blue beams landing either side of green's.
    if (scale.w != 0.0) {
        light.r = sampleLight(at - vec2(scale.w, 0.0), size, isize).r;
        light.b = sampleLight(at + vec2(scale.w, 0.0), size, isize).b;
    }

    // Contrast turns about middle grey (0.5 as a value) so black stays
    // black; brightness is more light, as turning a set's knob up was.
    const float kMid = 0.214;
    light = look.z * kMid * pow(light / kMid, vec3(look.w));
    // The colour-vision filter, as common/picture_adjust.cpp's on the processor.
    if (vision[0].w > 0.0)
        light = max(vec3(dot(vision[0].xyz, light), dot(vision[1].xyz, light), dot(vision[2].xyz, light)), 0.0);

    if (lines > 0.0) {
        // A beam's height across the line, wider where it's brighter, as a
        // tube's spot grew with its current; scaled so a line's light
        // stays about what it was, up to twice where it's narrow.
        float luma = dot(light, vec3(0.2126, 0.7152, 0.0722));
        float sigma = mix(0.16, 0.34, clamp(luma, 0.0, 1.0));
        float d = fract(rows) - 0.5;
        float beam = exp(-0.5 * (d * d) / (sigma * sigma));
        float gain = min(2.0, 1.0 / (sigma * 2.5066));
        light *= mix(1.0, beam * gain, lines);
    }

    // The glow, over the tube's lines as its glass spread it: bloom the
    // bright parts' light by how bright, halation all of it, warmer.
    if (shine.x > 0.0 || shine.y > 0.0) {
        vec3 g = texture(glow, (uv - from.xy) / from.zw).rgb;
        float luma = dot(g, vec3(0.2126, 0.7152, 0.0722));
        light += shine.x * g * luma * 2.0 + shine.y * 0.5 * g * vec3(1.0, 0.7, 0.55);
    }

    // The mask and vignette on the values, as the basic tier blends them,
    // so the two look the same.
    vec3 value = toEncoded(light);
    if (crt.x > 0.0)
        value *= maskTint(gl_FragCoord.xy);
    if (crt.z > 0.0) {
        // From 0.6 of the way out, by the square of how far past.
        vec2 p = (gl_FragCoord.xy - dest.xy) / max(dest.zw, vec2(1.0)) * 2.0 - 1.0;
        float past = clamp((length(p) - 0.6) / (1.41421356 - 0.6), 0.0, 1.0);
        value *= 1.0 - crt.z * past * past;
    }

    outColor = vec4(value * inside, alpha) * inColor;
}
