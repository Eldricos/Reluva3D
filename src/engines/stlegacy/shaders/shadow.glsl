// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The shadow map's lookup the lit passes share (included, not a shader of
// its own): four texels' tests blended by where the point falls between
// them. The map holds the depth its pass drew, scaled as shadowCoord
// scales the point's; 0, the colour it was cleared to, is nothing drawn.

// One texel's test: lit unless what's stored, plus the effects' own
// margin against a surface shadowing itself, is short of the point's depth.
float shadowTap(sampler2D map, vec2 uv, float depth) {
    float stored = texture(map, uv).r;
    if (stored == 0.0)
        stored = 1.0;
    return stored + 0.00000002 < depth ? 0.0 : 1.0;
}

// How lit a point is (0 to 1), by its place from shadowCoord; params x the
// map's texel size, y its size in texels, 0 for no map (all lit).
float shadowed(sampler2D map, vec4 coord, vec4 params) {
    if (params.y <= 0.0)
        return 1.0;
    // No divide by w: the light's projection is orthographic (0x5803d0).
    vec2 uv = vec2(0.5 * coord.x + 0.5, 0.5 - 0.5 * coord.y);
    float t = params.x;
    vec2 f = fract(params.y * uv);
    return mix(mix(shadowTap(map, uv, coord.z), shadowTap(map, uv + vec2(t, 0.0), coord.z), f.x),
               mix(shadowTap(map, uv + vec2(0.0, t), coord.z), shadowTap(map, uv + vec2(t, t), coord.z), f.x), f.y);
}
