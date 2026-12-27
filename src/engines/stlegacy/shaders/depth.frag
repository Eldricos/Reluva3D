// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// ZWrite's colour: the depth on the screen before the divide, over the
// effects' depth scale of 10,000, in every channel (for a float target).
#version 450

layout(location = 5) in vec2 inDepth;

layout(location = 0) out vec4 outColor;

void main() {
    outColor = vec4(inDepth.x / 10000.0);
}
