// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The edge smoothing passes' vertex shader (SdlGpuRenderer::smoothEdges):
// one triangle covering the frame, from the vertex's index alone, so no
// vertex buffer. Each pass reads its inputs by whole pixels.
#version 450

void main() {
    vec2 at = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = vec4(at * 2.0 - 1.0, 0.0, 1.0);
}
