// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The bump techniques lit per pixel, each by its pixel shader's sums
// (render/effects.h's kBumpLit* kinds): the light by how much the normal
// map's normal faces it, the highlight by the half vector's power, none
// on a side facing away; the ambient added and clamped, times the diffuse
// texture (scaled by the detail map where the technique has one), plus
// the highlight. The fourth map is the detail map or the shadow map.
#version 450
#extension GL_GOOGLE_include_directive : require

#include "shadow.glsl"

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inLight;
layout(location = 2) in vec3 inHalf;
layout(location = 3) in vec2 inDetailUv;
layout(location = 4) in vec4 inShadow;
layout(location = 5) in vec3 inWorld;
layout(location = 6) in vec3 inLava;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D diffuseMap;
layout(set = 2, binding = 1) uniform sampler2D normalMap;   // rgb: the normal, 0 to 1 as -1 to 1
layout(set = 2, binding = 2) uniform sampler2D specularMap; // or the specular lookup
layout(set = 2, binding = 3) uniform sampler2D fourthMap;   // the detail map or the shadow map

// render/effects.h's BumpLitFragmentUniforms.
layout(set = 3, binding = 0) uniform BumpLit {
    vec4 ambient;
    vec4 diffuse;
    vec4 specular; // w: the power
    vec4 light;    // rgb: the pass's light's colour
    vec4 detailScalar;
    vec4 detailOffset;
    vec4 shadow; // x: the shadow map's texel size; y: its size (0: none)
    vec4 clipPoint;
    vec4 clipNormal;
    vec4 params; // x: the opacity
    ivec4 flags; // x: the kind; y: 1 detail, 2 shadow, 4 clipped
} bl;

void main() {
    int kind = bl.flags.x;
    vec4 base = texture(diffuseMap, inUv);
    vec3 n = texture(normalMap, inUv).rgb * 2.0 - 1.0;
    vec4 spec = texture(specularMap, inUv);
    vec4 diffMat = base;
    if ((bl.flags.y & 1) != 0)
        diffMat = base * (texture(fourthMap, inDetailUv) * bl.detailScalar + bl.detailOffset);
    if ((bl.flags.y & 4) != 0 && dot(inWorld - bl.clipPoint.xyz, bl.clipNormal.xyz) < 0.0)
        discard;
    vec3 light = bl.light.rgb;
    if (kind == 0) {
        // BumpSpecularFull's and cloaking's: what reaches taken first, the
        // shadow only on a side facing the light.
        float facing = inLight.w * clamp(dot(n, inLight.xyz), 0.0, 1.0);
        float glint = inLight.w * clamp(dot(n, inHalf), 0.0, 1.0);
        if (facing <= 0.0) {
            glint = 0.0;
        } else if ((bl.flags.y & 2) != 0) {
            float s = shadowed(fourthMap, inShadow, bl.shadow);
            facing *= s;
            glint *= s;
        }
        vec3 h = bl.specular.rgb * spec.rgb * light * pow(glint, bl.specular.w);
        vec3 d = bl.diffuse.rgb * light * facing;
        outColor = vec4(clamp(d + bl.ambient.rgb, 0.0, 1.0) * base.rgb + h, bl.diffuse.a * bl.params.x);
        return;
    }
    float facing = clamp(dot(n, inLight.xyz), 0.0, 1.0);
    vec3 d = bl.diffuse.rgb * light * facing * inLight.w;
    if (kind == 2) {
        // The highlight looked up by how much the normal faces the light
        // and the half vector; the lookup's alpha squared.
        float a = texture(specularMap, vec2(facing, dot(n, inHalf))).a;
        vec3 h = a * a * light * bl.specular.rgb;
        outColor = vec4(clamp(d + bl.ambient.rgb, 0.0, 1.0) * diffMat.rgb + h, bl.diffuse.a);
        return;
    }
    float glint = facing <= 0.0 ? 0.0 : clamp(dot(n, inHalf), 0.0, 1.0);
    vec3 h = spec.rgb * light * pow(glint, bl.specular.w) * inLight.w;
    if (kind == 1) {
        outColor = vec4(clamp(d + bl.ambient.rgb, 0.0, 1.0) * diffMat.rgb + h, bl.diffuse.a);
    } else if (kind == 3) {
        // planet_lava's base pass: the lava glows where the texture's alpha
        // is, the lit rock shows where it isn't, unclamped.
        vec3 lava = base.a * (inLava + base.rgb) + h;
        outColor = vec4(lava, 1.0) + (1.0 - base.a) * vec4((d + bl.ambient.rgb) * base.rgb + h, base.a * bl.diffuse.a);
    } else {
        // Its per-light passes: the rock alone.
        outColor = (1.0 - base.a) * vec4(d * diffMat.rgb + h, diffMat.a * bl.diffuse.a);
    }
}
