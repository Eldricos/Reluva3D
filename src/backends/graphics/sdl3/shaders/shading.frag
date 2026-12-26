// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Fragment shader for draw calls with a gfx::Shading (graphics/gfx3d.h).
// Resource sets as in draw.frag.
#version 450

layout(location = 0) in vec4 inUv01;
layout(location = 1) in vec4 inUv23;
layout(location = 2) in vec4 inTint;
layout(location = 3) in vec3 inLight;
layout(location = 4) in vec3 inNormal;
layout(location = 5) in vec3 inWorld;
layout(location = 6) in vec3 inMore;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D tex0;
layout(set = 2, binding = 1) uniform sampler2D tex1;
layout(set = 2, binding = 2) uniform sampler2D tex2;
layout(set = 2, binding = 3) uniform sampler2D tex3;
layout(set = 2, binding = 4) uniform samplerCube cube;

layout(set = 3, binding = 0) uniform Fragment {
    vec4 mode;     // x: kind (Shading::Kind), y: the alpha's texture's too, z: cut out below, w: most light
    vec4 eye;      // w: the shine's power
    vec4 sun;      // w: the glint's mix
    vec4 toSun;    // w: nothing nearer is drawn
    vec4 shine;
    vec4 distance; // x, y: where the detail fades, z, w: where the alpha does (y, w 0: nowhere)
    vec4 fog;      // w: 1 with fog
    vec4 fogRange; // x: near, y: far; z, w: blendOut's factors
    vec4 reflectRow[3]; // w: the share (ReflectionShare), whether it mixes, whether there is one
    vec4 reflectColor;
};

const int kDetail = 1;
const int kBump = 2;
const int kShine = 3;
const int kMix = 4;
const int kGlint = 5;
const int kLightmap = 6;

// How much is left, `depth` along from near (all) to far (none).
float left(float depth, float near, float far) {
    return far > 0.0 ? clamp((far - depth) / max(far - near, 1e-6), 0.0, 1.0) : 1.0;
}

// As draw.frag's.
vec4 blendOut(vec4 c) {
    int d = int(fogRange.w + 0.5);
    if (d == 0)
        return c;
    int s = int(fogRange.z + 0.5);
    float fs = s == 0 ? 0.0 : (s == 1 ? 1.0 : c.a);
    float fd = d == 1 ? 0.0 : (d == 2 ? 1.0 : 1.0 - c.a);
    return vec4(c.rgb * fs, 1.0 - fd);
}

// The normal map's normal in the world: u's and v's directions across the
// surface come from how the place and the coordinates change over the pixel.
vec3 bumped(vec3 n, vec3 texel, vec3 px, vec3 py, vec2 ux, vec2 uy) {
    vec3 rx = cross(py, n);
    vec3 ry = cross(n, px);
    vec3 alongU = rx * ux.x + ry * uy.x;
    vec3 alongV = rx * ux.y + ry * uy.y;
    float most = max(dot(alongU, alongU), dot(alongV, alongV));
    if (most <= 0.0)
        return n;
    // Turned over where the way the pixels lie turns the cross products over.
    float side = dot(cross(px, py), n) < 0.0 ? -1.0 : 1.0;
    float scale = side / sqrt(most);
    vec3 m = texel * 2.0 - 1.0;
    vec3 out_ = alongU * scale * m.x + alongV * scale * m.y + n * m.z;
    float len = length(out_);
    return len > 0.0 ? out_ / len : n;
}

void main() {
    // Taken before anything is discarded, which would leave them unknown.
    int kind = int(mode.x + 0.5);
    vec4 t0 = texture(tex0, inUv01.xy);
    vec4 t1 = texture(tex1, kind == kLightmap ? inMore.xy : inUv01.zw);
    vec4 t2 = texture(tex2, inUv23.xy);
    vec4 t3 = texture(tex3, inUv23.zw);
    vec3 px = dFdx(inWorld);
    vec3 py = dFdy(inWorld);
    vec2 ux = dFdx(inUv01.zw);
    vec2 uy = dFdy(inUv01.zw);

    float length_ = length(inNormal);
    vec3 n = length_ > 0.0 ? inNormal / length_ : vec3(0.0, 1.0, 0.0);
    vec3 surface = n;
    if (kind == kBump)
        n = bumped(n, t1.rgb, px, py, ux, uy);
    vec3 r = reflect(normalize(inWorld - eye.xyz), n);
    vec4 mirrored = texture(cube, vec3(dot(reflectRow[0].xyz, r), dot(reflectRow[1].xyz, r), dot(reflectRow[2].xyz, r)));

    float depth = inMore.z;
    if (t0.a < mode.z || depth < toSun.w)
        discard;

    // What the surface itself faces away from doesn't light its bumps.
    float facing = dot(surface, toSun.xyz);
    float direct = facing > 0.0 ? max(0.0, dot(n, toSun.xyz)) : 0.0;
    vec3 light = min(inLight + sun.rgb * direct, vec3(mode.w));

    vec3 c = t0.rgb;
    vec3 detail = vec3(0.5);
    if (kind == kMix) {
        c = t0.rgb * inMore.x + t1.rgb * inMore.y + t2.rgb * max(0.0, 1.0 - inMore.x - inMore.y);
        detail = t3.rgb;
    } else if (kind == kDetail) {
        detail = t1.rgb;
    } else if (kind == kLightmap) {
        c *= t1.rgb;
    }
    c *= 2.0 * mix(vec3(0.5), detail, left(depth, distance.x, distance.y));
    c *= light * inTint.rgb;

    float shows = kind == kBump ? t1.a : kind == kShine ? t0.a : 0.0;
    vec3 glint = kind == kGlint ? mix(t1.rgb, t2.rgb, sun.w) : vec3(shows);
    if (facing > 0.0 && kind >= kBump && kind != kMix && kind != kLightmap) {
        vec3 halfway = normalize(normalize(eye.xyz - inWorld) + toSun.xyz);
        c += shine.rgb * glint * pow(max(0.0, dot(n, halfway)), max(eye.w, 1e-3));
    }
    if (reflectRow[2].w > 0.5) {
        int share_ = int(reflectRow[0].w + 0.5);
        float share = share_ == 1 ? t0.a : share_ == 2 ? 1.0 - t0.a : 1.0;
        vec3 seen = mirrored.rgb * reflectColor.rgb;
        c = reflectRow[1].w > 0.5 ? mix(c, seen, share) : c + seen * share;
    }
    c = clamp(c, 0.0, 1.0);
    if (fog.w > 0.5)
        c = mix(fog.rgb, c, left(depth, fogRange.x, fogRange.y));
    float a = inTint.a * (mode.y > 0.5 ? t0.a : 1.0) * left(depth, distance.z, distance.w);
    outColor = blendOut(vec4(c, clamp(a, 0.0, 1.0)));
}
