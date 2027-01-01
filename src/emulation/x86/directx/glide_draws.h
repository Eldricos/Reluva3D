// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/directx/device.h"
#include "graphics/glide/pipeline.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace reluva::x86::dx {

/**
 * Triangles drawn by a Voodoo's pixel pipeline (Glide's core, on the
 * board the machine has) into 5:6:5 colour and 16-bit depth surfaces,
 * which the pipeline's buffers mirror: the MiniGL's, and the Voodoo's
 * DirectDraw device's. A draw whose states the Voodoo hasn't is left to
 * Direct3D's pixel code (docs/common/x86/opengl.md#drawn-by-the-voodoos-pipeline).
 */
class GlideDraws {
public:
    explicit GlideDraws(const glide::Board &board);

    /**
     * Draws the triangles (on the screen, Direct3D's pixel centres) into
     * `target` (front or back) and `depth`, whose pixels are in `memory`;
     * `textures` says how the first two stages' go to the board.
     * @return False, drawing nothing, for a draw the Voodoo can't do.
     */
    bool draw(const dx::Draw &d, const std::array<GlideTexture, 2> &textures,
              const std::vector<std::array<dx::ClipVertex, 3>> &triangles, const std::shared_ptr<dx::Surface> &target,
              bool front, const std::shared_ptr<dx::Surface> &depth, uint8_t *memory);
    /**
     * Puts what the pipeline drew into the surfaces, and lets them go: they
     * can be read, shown or drawn in another way, and are copied to the
     * pipeline again at its next draw (Direct3D's pixel code doesn't say
     * when it changes a depth buffer).
     */
    void release(uint8_t *memory);

    /** Draws drawn by the pipeline, and those left to Direct3D's pixel code. */
    ///@{
    uint64_t drawn() const { return _drawn; }
    uint64_t declined() const { return _declined; }
    ///@}
    /** The pipeline, open while the window's buffers are mirrored. */
    const glide::Pipeline &pipeline() const { return _pipeline; }

private:
    // A surface a pipeline buffer mirrors, and its version when they were
    // last the same; none once it's been released.
    struct Mirror {
        std::weak_ptr<dx::Surface> surface;
        uint64_t version = 0;
        bool drawn = false; // the pipeline's is newer
    };
    // Where a texture is in a TMU's memory.
    struct Placed {
        // What it was made from: a decoded texture is made again in place
        // (Direct3D's), so its levels' versions and its surface say which.
        const DecodedTexture *decoded = nullptr;
        std::vector<uint64_t> versions;
        std::weak_ptr<Surface> owner;
        glide::TextureInfo info;
        uint32_t start = 0;
        uint32_t end = 0;
        float sRange = 256; // s and t across the texture, as Glide counts them
        float tRange = 256;
        std::vector<uint32_t> palette; // a P8 texture's
    };

    bool open(int width, int height);
    void settle(uint8_t *memory);
    void mirror(int buffer, const std::shared_ptr<dx::Surface> &surface, uint8_t *memory);
    const Placed *place(int tmu, const GlideTexture &texture, const DecodedTexture &decoded);
    bool stagesFit(const dx::Draw &d, const std::array<GlideTexture, 2> &textures);

    glide::Pipeline _pipeline;
    std::array<Mirror, 3> _mirrors; // front, back, depth
    std::array<std::vector<Placed>, glide::kMaxTmus> _placed;
    std::array<const Placed *, 2> _drawing{}; // the draw's stages' textures
    bool _atMostDiffuse = false;              // the draw's stages' colour: the vertices' or less
    std::array<uint32_t, glide::kMaxTmus> _nextFree{};
    std::array<std::vector<uint32_t>, glide::kMaxTmus> _tmuPalette;
    uint64_t _drawn = 0;
    uint64_t _declined = 0;
};

} // namespace reluva::x86::dx
