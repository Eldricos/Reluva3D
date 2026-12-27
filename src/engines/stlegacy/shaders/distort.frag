// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The screen's copy seen through a surface, bent by how far the normal
// map's normal turns from the way the camera looks (the copy mirrored past
// its edges, as the effects' sampler addresses it). Cloaking's is tinted
// by the cloak's colour where the surface turns away; the portal's is the
// copy alone, faded.
#version 450

layout(location = 0) in vec3 inCopyUv;
layout(location = 1) in vec2 inNormalUv;
layout(location = 2) in vec3 inIncident;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D normalMap;
layout(set = 2, binding = 1) uniform sampler2D screenCopy;

// render/effects.h's DistortFragmentUniforms.
layout(set = 3, binding = 0) uniform Distort {
    vec4 color; // cloaking's Mad3D_CloakColor
    ivec4 kind; // x: 0 cloaking, 1 the portal
} dis;

vec2 mirrored(vec2 uv) {
    return 1.0 - abs(mod(uv, 2.0) - 1.0);
}

void main() {
    // The normal made unit length with its alpha as a fourth part, as the
    // effects' float4 is.
    vec4 n = normalize(texture(normalMap, inNormalUv) * 2.0 - 1.0);
    float facing = 1.0 + dot(normalize(inIncident), n.xyz);
    if (dis.kind.x == 0) {
        float f = pow(max(facing, 0.0), 3.0) * dis.color.a;
        vec3 back = texture(screenCopy, mirrored(inCopyUv.xy + f * 0.1)).rgb;
        outColor = vec4(mix(back, dis.color.rgb, min(f, 0.7)), dis.color.a);
    } else {
        outColor = vec4(texture(screenCopy, mirrored(inCopyUv.xy + facing * 0.5)).rgb, inCopyUv.z);
    }
}
