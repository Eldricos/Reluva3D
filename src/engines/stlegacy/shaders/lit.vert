// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A surface lit per vertex by the game's lights, for the vertex-lit
// techniques (render/effects.h lists them): each light's diffuse by how
// much the normal faces it, and a highlight by the half vector's, none on
// a side facing away; how each technique weighs them by
// EffectVertexUniforms' flags. Also the detail map's coordinates and the
// point in the shadow map, for the pixel shader's second map.
#version 450
#extension GL_GOOGLE_include_directive : require

#include "effect.glsl"

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outDiffuse; // a: the material's
layout(location = 2) out vec3 outSpecular;
layout(location = 3) out vec2 outDetailUv;
layout(location = 4) out vec4 outShadow;

void main() {
    vec4 world = view.model * vec4(inPos, 1.0);
    gl_Position = cloaked(view.viewProj * world);
    outUv = inUv + fx.offsets.xy;
    outDetailUv = inUv * fx.offsets.w;
    outShadow = shadowCoord(world);
    vec3 p = world.xyz / world.w;
    vec3 n = worldNormal(inNormal);
    vec3 toEye = normalize(view.eye.xyz - p);
    vec3 lit = (fx.counts.y & 4) != 0 ? fx.ambient.rgb : vec3(0.0);
    vec3 highlight = vec3(0.0);
    for (int i = 0; i < 8 && i < fx.counts.x; ++i) {
        vec4 l = effectLight(i, p);
        float facing = max(dot(n, l.xyz), 0.0);
        float glint = facing > 0.0 ? max(dot(n, normalize(toEye + l.xyz)), 0.0) : 0.0;
        vec3 d = fx.lightColor[i].rgb * l.w * facing;
        lit += (fx.counts.y & 1) != 0 ? d * fx.diffuse.rgb : d;
        vec3 s = fx.specular.rgb * pow(glint, fx.specular.w) * l.w;
        highlight += (fx.counts.y & 2) != 0 ? s * fx.lightColor[i].rgb : s;
    }
    // The colours go to the pixel shader clamped, as Direct3D 9's colour
    // outputs of a vs_1_1 shader are, and as the vs_2_0 ones clamp them.
    outDiffuse = vec4(clamp(lit, 0.0, 1.0), fx.diffuse.a);
    outSpecular = clamp(highlight, 0.0, 1.0);
}
