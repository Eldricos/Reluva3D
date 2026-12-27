// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What a SPIR-V module declares, read from its words as Khronos's SPIR-V
// specification lays them out: the stage it's for, the textures and
// buffers it binds, and its inputs. For checking an engine's shaders
// against what it says of them (gfx::checkProgram) before a GPU sees them.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::gfx::spirv {

/** A shader's stage, as SPIR-V numbers its execution models (others: kOther). */
enum class Stage : uint8_t { kVertex, kFragment, kOther };

/** What a resource is: a combined image and sampler of a dimension, a uniform block, or anything else. */
enum class ResourceKind : uint8_t { kSampler2D, kSamplerCube, kSampler3D, kUniformBlock, kOther };

/** A resource the module binds (a variable with a descriptor set and binding). */
struct Resource {
    ResourceKind kind = ResourceKind::kOther;
    uint32_t set = 0;
    uint32_t binding = 0;
    uint32_t bytes = 0; // a uniform block's, by its members' offsets and strides
    bool array = false; // an array of them
    bool plain = true;  // a sampler that isn't arrayed, multisampled or a depth comparison
};

/** What a module declares. */
struct Module {
    Stage stage = Stage::kOther;
    int entryPoints = 0;
    std::vector<Resource> resources;
    // The locations of its inputs that aren't built in.
    std::vector<uint32_t> inputs;
};

/**
 * Reads a module of `size` bytes (a whole number of 32-bit words, in the
 * machine's order, as glslangValidator writes them).
 * @return An error if it isn't SPIR-V or is cut short or malformed.
 */
Error read(const uint8_t *code, size_t size, Module &out);

} // namespace reluva::gfx::spirv
