// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/render/programs.h"

#include "engines/stlegacy/shaders/compiled.h"

#include <algorithm>

namespace reluva::stlegacy {

gfx::ProgramDesc bumpProgram() {
    gfx::ProgramDesc d;
    d.vertex = {shaders::kBumpVertexSpirv, sizeof(shaders::kBumpVertexSpirv), shaders::kBumpVertexMsl};
    d.fragment = {shaders::kBumpFragmentSpirv, sizeof(shaders::kBumpFragmentSpirv), shaders::kBumpFragmentMsl};
    d.samplers = {gfx::TextureType::k2D, gfx::TextureType::k2D, gfx::TextureType::k2D};
    d.vertexUniformBytes = sizeof(BumpVertexUniforms);
    d.fragmentUniformBytes = sizeof(BumpFragmentUniforms);
    d.tangents = true;
    return d;
}

void bumpCall(const BumpSurface &surface, gfx::ProgramId program, BumpVertexUniforms &vertex,
              BumpFragmentUniforms &fragment, gfx::DrawCall &call) {
    std::copy(surface.lightDirection.begin(), surface.lightDirection.end(), vertex.lightDirection);
    std::copy(surface.ambient.begin(), surface.ambient.end(), fragment.ambient);
    std::copy(surface.light.begin(), surface.light.end(), fragment.diffuse);
    std::copy(surface.highlight.begin(), surface.highlight.end(), fragment.specular);
    fragment.specular[3] = surface.power;
    call.texture = surface.diffuse;
    // The program's second and third samplers; with their operations
    // left off, the built-in drawing doesn't combine them.
    call.stages[0].texture = surface.normal;
    call.stages[1].texture = surface.specular;
    call.rgbSource = gfx::ColorSource::kLighting;
    call.alphaSource = gfx::ColorSource::kConstant;
    call.ambientLight = surface.ambient;
    call.directedLight = surface.light;
    call.lightDirection = surface.lightDirection;
    call.program = program;
    call.vertexUniforms = gfx::uniformBytes(vertex);
    call.fragmentUniforms = gfx::uniformBytes(fragment);
}

} // namespace reluva::stlegacy
