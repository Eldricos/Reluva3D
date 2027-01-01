// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/directx/device.h"
#include "emulation/x86/opengl/gl_types.h"
#include "graphics/glide/pipeline.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace reluva::x86::gl {

/** A texture stage's texture, as a draw takes it to the Voodoo. */
struct GlideStage {
    std::shared_ptr<const Texture> texture;
    // The palette its indices go through, where it has them: its own or the
    // shared one, as it was when the draw was made.
    std::shared_ptr<const std::vector<uint32_t>> palette;
};

/**
 * The MiniGL's triangles drawn by a Voodoo's pixel pipeline (Glide's core,
 * on the board the machine has), into the window's buffers: its 5:6:5
 * colour and 16-bit depth surfaces, which the pipeline's buffers mirror.
 * A draw whose states the Voodoo hasn't is left to Direct3D's pixel code
 * (docs/common/x86/opengl.md#drawn-by-the-voodoos-pipeline).
 */
class GlideDraws {
public:
    explicit GlideDraws(const glide::Board &board);

    /**
     * Draws the triangles (on the screen, Direct3D's pixel centres) into
     * `target` (front or back) and `depth`, whose pixels are in `memory`.
     * @return False, drawing nothing, for a draw the Voodoo can't do.
     */
    bool draw(const dx::Draw &d, const std::array<GlideStage, 2> &stages,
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
        std::shared_ptr<const dx::DecodedTexture> decoded; // what it was made from, held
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
    const Placed *place(int tmu, const GlideStage &stage, const std::shared_ptr<const dx::DecodedTexture> &held);
    bool stagesFit(const dx::Draw &d, const std::array<GlideStage, 2> &stages);

    glide::Pipeline _pipeline;
    std::array<Mirror, 3> _mirrors; // front, back, depth
    std::array<std::vector<Placed>, glide::kMaxTmus> _placed;
    std::array<uint32_t, glide::kMaxTmus> _nextFree{};
    std::array<std::vector<uint32_t>, glide::kMaxTmus> _tmuPalette;
    uint64_t _drawn = 0;
    uint64_t _declined = 0;
};

} // namespace reluva::x86::gl
