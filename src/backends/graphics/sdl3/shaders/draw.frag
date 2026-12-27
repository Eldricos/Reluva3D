// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Fragment shader for gfx::Renderer3D draw calls: texture times colour,
// then up to three more textures (2D, cube or volume) combined in
// (stages), with an optional alpha test, table fog and linear fog; or
// (params.y) the light the dynamic lights cast on the pixel, fading
// linearly to nothing at each one's radius, alone (1) or times the
// texture (3). Resource sets follow SDL_gpu.h: a fragment
// shader's textures are set 2, its uniform buffers set 3.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inColor;
layout(location = 2) in vec3 inWorld;
layout(location = 3) in vec2 inFog;
layout(location = 4) in float inFogW;
layout(location = 5) in float inLinearFog;
layout(location = 6) in vec3 inSpecular;
layout(location = 7) in vec4 inStageUv; // xy: the first coordinates as given, zw: the second
layout(location = 8) in vec3 inNormal;
layout(location = 9) in vec3 inReflect;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D tex;
layout(set = 2, binding = 1) uniform sampler2D tex1;
layout(set = 2, binding = 2) uniform sampler2D tex2;
layout(set = 2, binding = 3) uniform sampler2D tex3;
// The stages' textures again, as whichever of a cube and a volume each is.
layout(set = 2, binding = 4) uniform samplerCube cube1;
layout(set = 2, binding = 5) uniform samplerCube cube2;
layout(set = 2, binding = 6) uniform samplerCube cube3;
layout(set = 2, binding = 7) uniform sampler3D volume1;
layout(set = 2, binding = 8) uniform sampler3D volume2;
layout(set = 2, binding = 9) uniform sampler3D volume3;

layout(set = 3, binding = 0) uniform Fragment {
    vec4 params; // x: alpha test (0 none, 1 > 0, 2 < 0.5, 3 >= 0.5, 4 blend.z's), y: dynamic lights instead (1),
                 // times the texture (3), the brightness pass (2, z: 1 / gamma), or volume lights (4),
                 // w: a fog volume pass (1)
    vec4 fog;    // rgb: table fog's colour, w: its value (0 none; DrawCall::tableFog; -1 vertex fog, inFogW)
    vec4 blend;  // x, y: blendOut's factors (y 0: none); z, w: alpha test 4's function (Compare) and
                 // reference (0-255)
    vec4 lightCount; // x; yzw: the camera, for volume lights
    vec4 lightPos[16]; // xyz, w: radius
    vec4 lightColor[16];
    vec4 linearFogColor; // rgb: what the linear fog mixes towards (DrawCall::fogColor)
    vec4 stages[3]; // x: the colour's gfx::StageOp (0: this stage and those after it off), y: the alpha's,
                    // z: the coordinates (gfx::StageCoord), w: the texture's type (0 2D, 1 cube, 2 volume)
    vec4 stageW;    // xyz: each stage's third coordinate (TextureStage::w)
};

vec3 dynamicLight() {
    vec3 sum = vec3(0.0);
    int n = int(lightCount.x + 0.5);
    for (int i = 0; i < n; ++i) {
        float d = distance(inWorld, lightPos[i].xyz);
        sum += lightColor[i].rgb * clamp(1.0 - d / lightPos[i].w, 0.0, 1.0);
    }
    return sum;
}

// A volume light's glow between the camera and the pixel: the sphere's
// density (1 - (d / r)^2) along the line, 1 straight through it all.
float volumeGlow(vec3 eye, vec3 at, vec4 l) {
    vec3 r = at - eye;
    float len = length(r);
    if (len <= 0.0 || l.w <= 0.0)
        return 0.0;
    vec3 u = r / len, c = l.xyz - eye;
    float along = dot(c, u), r2 = l.w * l.w, b2 = dot(c, c) - along * along;
    if (b2 >= r2)
        return 0.0;
    float half_ = sqrt(r2 - b2);
    float s1 = max(0.0, along - half_) - along, s2 = min(len, along + half_) - along;
    if (s2 <= s1)
        return 0.0;
    return ((s2 - s1) * (1.0 - b2 / r2) - (s2 * s2 * s2 - s1 * s1 * s1) / (3.0 * r2)) * 3.0 / (4.0 * l.w);
}

// A blend the pipeline does as (one, one minus source alpha), for fewer
// pipelines (blend.y > 0): the source's factor applied here (blend.x: 0
// zero, 1 one, 2 its alpha), and the destination's as one minus the alpha
// put out (blend.y: 1 zero, 2 one, 3 one minus the source's alpha).
// Direct3D's comparisons (gfx::Compare): a against b.
bool compare(int func, float a, float b) {
    if (func == 0) return false;
    if (func == 1) return a < b;
    if (func == 2) return a == b;
    if (func == 3) return a <= b;
    if (func == 4) return a > b;
    if (func == 5) return a != b;
    if (func == 6) return a >= b;
    return true;
}

// A stage's operation (gfx::StageOp) on the colour so far c and its texel
// t; must match gfx::combine().
float stageOp(int op, float c, float t, float ca, float ta) {
    if (op == 1) return t;
    if (op == 2) return c * t;
    if (op == 3) return c * t * 2.0;
    if (op == 4) return c * t * 4.0;
    if (op == 5) return c + t;
    if (op == 6) return c + t - 0.5;
    if (op == 7) return t * ta + c * (1.0 - ta);
    if (op == 8) return t * ca + c * (1.0 - ca);
    return c;
}

// A stage's texel, from whichever of its textures its type says, at its
// coordinates (gfx::StageCoord).
vec4 stageTexel(vec4 stage, float w, sampler2D picture, samplerCube cube, sampler3D volume) {
    int from = int(stage.z + 0.5), type = int(stage.w + 0.5);
    vec3 p = from == 3 ? inReflect : from == 2 ? inNormal : vec3(from == 1 ? inStageUv.zw : inStageUv.xy, w);
    if (type == 1)
        return texture(cube, p);
    if (type == 2)
        return texture(volume, p);
    return texture(picture, p.xy);
}

vec4 combine(vec4 stage, vec4 c, vec4 t) {
    int rgb = int(stage.x + 0.5), a = int(stage.y + 0.5);
    return clamp(vec4(stageOp(rgb, c.r, t.r, c.a, t.a), stageOp(rgb, c.g, t.g, c.a, t.a),
                      stageOp(rgb, c.b, t.b, c.a, t.a), stageOp(a, c.a, t.a, c.a, t.a)), 0.0, 1.0);
}

vec4 blendOut(vec4 c) {
    int d = int(blend.y + 0.5);
    if (d == 0)
        return c;
    int s = int(blend.x + 0.5);
    float fs = s == 0 ? 0.0 : (s == 1 ? 1.0 : c.a);
    float fd = d == 1 ? 0.0 : (d == 2 ? 1.0 : 1.0 - c.a);
    return vec4(c.rgb * fs, 1.0 - fd);
}

void main() {
    if (params.y > 3.5) {
        // The volume lights' glow and fog, blended over drawn geometry.
        vec3 sum = vec3(0.0);
        float hidden = 0.0;
        int n = int(lightCount.x + 0.5);
        for (int i = 0; i < n; ++i) {
            float g = volumeGlow(lightCount.yzw, inWorld, lightPos[i]);
            sum += lightColor[i].rgb * g;
            hidden += lightColor[i].a * g;
        }
        outColor = blendOut(vec4(sum, min(hidden, 1.0)));
        return;
    }
    if (params.y > 2.5) {
        // The texture times the dynamic lights' light, alpha tested.
        vec4 t = texture(tex, inUv);
        int test = int(params.x + 0.5);
        if ((test == 1 && t.a <= 0.0) || (test == 2 && t.a >= 0.5) || (test == 3 && t.a < 0.5))
            discard;
        outColor = blendOut(vec4(t.rgb * dynamicLight(), 1.0));
        return;
    }
    if (params.y > 1.5) {
        // The brightness pass: the frame through the curve (params.z = 1 / gamma).
        outColor = vec4(pow(texture(tex, inUv).rgb, vec3(params.z)), 1.0);
        return;
    }
    if (params.y > 0.5) {
        outColor = blendOut(vec4(dynamicLight(), 1.0));
        return;
    }
    if (params.w > 0.5) {
        // A fog volume: thickening with the square root of the depth.
        outColor = vec4(inColor.rgb, sqrt(clamp(inFog.x * inFog.y, 0.0, 1.0)));
        return;
    }
    vec4 c = texture(tex, inUv) * inColor;
    // Each stage samples in turn; an unused one stops them.
    if (stages[0].x > 0.5) {
        c = combine(stages[0], clamp(c, 0.0, 1.0), stageTexel(stages[0], stageW.x, tex1, cube1, volume1));
        if (stages[1].x > 0.5) {
            c = combine(stages[1], c, stageTexel(stages[1], stageW.y, tex2, cube2, volume2));
            if (stages[2].x > 0.5)
                c = combine(stages[2], c, stageTexel(stages[2], stageW.z, tex3, cube3, volume3));
        }
    }
    c.rgb = min(c.rgb + inSpecular, vec3(1.0));
    int test = int(params.x + 0.5);
    if ((test == 1 && c.a <= 0.0) || (test == 2 && c.a >= 0.5) || (test == 3 && c.a < 0.5) ||
        (test == 4 && !compare(int(blend.z + 0.5), floor(c.a * 255.0 + 0.5), blend.w)))
        discard;
    if (fog.w < 0.0)
        c.rgb = mix(fog.rgb, c.rgb, clamp(inFogW, 0.0, 1.0));
    else if (fog.w > 0.0) {
        float d = 1.0 / fog.w;
        float f = clamp((1.0 - exp(-d * inFogW)) / (1.0 - exp(-d * 52428.8)), 0.0, 1.0);
        c.rgb = mix(c.rgb, fog.rgb, f);
    }
    c.rgb = mix(c.rgb, linearFogColor.rgb, inLinearFog);
    outColor = blendOut(c);
}
