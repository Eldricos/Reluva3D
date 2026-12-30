// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Edge smoothing, its second pass: how much of the pixel across each of
// this pixel's edges each side takes (after Reshetov's 2009 MLAA paper).
// An edge's line is followed both ways to its ends; at each end, an edge
// crossing it on one side or the other makes the end's shape. The edge's
// true line is taken to run from the middle of a crossing edge to the
// middle of the line, and the part of a pixel between it and the edge
// takes the colour across: the pixel above (r) or this one (g) for the
// edge above, the pixel to the left (b) or this one (a) for the edge to
// the left. An end with no crossing leaves its half sharp. So do a line
// crossed the same way at both ends (a U, as a box's side) and one with
// an end out of reach, which may be a U too: that keeps boxes and text
// square, Reluva's own choice.
#version 450

layout(location = 0) out vec4 outWeights;

layout(set = 2, binding = 0) uniform sampler2D edges;

const int kReach = 32; // pixels followed each way

// The edge marks at p: r to the left, g above; none outside the frame.
vec2 edgeAt(ivec2 p) {
    ivec2 size = textureSize(edges, 0);
    if (p.x < 0 || p.y < 0 || p.x >= size.x || p.y >= size.y)
        return vec2(0.0);
    return texelFetch(edges, p, 0).rg;
}

// A crossing's side: 1 on the first side (above, or left), -1 on the
// second, 0 for none or both.
float side(bool first, bool second) {
    return first == second ? 0.0 : first ? 1.0 : -1.0;
}

// The signed area between the edge and the line over [u, u + 1], along
// a line of pixels from `a` to `b` whose ends are at `ha` and `hb` (half
// a pixel each way, or 0) and meet in the middle; the first side's share
// in x, the second's in y.
vec2 covered(float u, float a, float b, float ha, float hb) {
    if (ha == hb && ha != 0.0) // a U: left sharp
        return vec2(0.0);
    float m = 0.5 * (a + b);
    float area[2] = float[2](0.0, 0.0);
    // The first half, from the end at a to the middle.
    float u0 = max(u, a);
    float u1 = min(u + 1.0, m);
    if (u1 > u0 && ha != 0.0) {
        float s = ha / (m - a) * 0.5 * ((m - u0) * (m - u0) - (m - u1) * (m - u1));
        area[s > 0.0 ? 0 : 1] += abs(s);
    }
    u0 = max(u, m);
    u1 = min(u + 1.0, b);
    if (u1 > u0 && hb != 0.0) {
        float s = hb / (b - m) * 0.5 * ((u1 - m) * (u1 - m) - (u0 - m) * (u0 - m));
        area[s > 0.0 ? 0 : 1] += abs(s);
    }
    return vec2(area[0], area[1]);
}

void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec2 here = edgeAt(p);
    vec4 w = vec4(0.0);
    if (here.g > 0.5) { // the edge above, along the row
        int back = 0;
        while (back < kReach && edgeAt(p - ivec2(back + 1, 0)).g > 0.5)
            ++back;
        int on = 0;
        while (on < kReach && edgeAt(p + ivec2(on + 1, 0)).g > 0.5)
            ++on;
        int first = p.x - back;
        int last = p.x + on;
        float ha = 0.5 * side(edgeAt(ivec2(first, p.y - 1)).r > 0.5, edgeAt(ivec2(first, p.y)).r > 0.5);
        float hb = 0.5 * side(edgeAt(ivec2(last + 1, p.y - 1)).r > 0.5, edgeAt(ivec2(last + 1, p.y)).r > 0.5);
        if (back < kReach && on < kReach)
            w.rg = covered(float(p.x), float(first), float(last + 1), ha, hb);
    }
    if (here.r > 0.5) { // the edge to the left, down the column
        int back = 0;
        while (back < kReach && edgeAt(p - ivec2(0, back + 1)).r > 0.5)
            ++back;
        int on = 0;
        while (on < kReach && edgeAt(p + ivec2(0, on + 1)).r > 0.5)
            ++on;
        int first = p.y - back;
        int last = p.y + on;
        float ha = 0.5 * side(edgeAt(ivec2(p.x - 1, first)).g > 0.5, edgeAt(ivec2(p.x, first)).g > 0.5);
        float hb = 0.5 * side(edgeAt(ivec2(p.x - 1, last + 1)).g > 0.5, edgeAt(ivec2(p.x, last + 1)).g > 0.5);
        if (back < kReach && on < kReach)
            w.ba = covered(float(p.y), float(first), float(last + 1), ha, hb);
    }
    outWeights = w;
}
