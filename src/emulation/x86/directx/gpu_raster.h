// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/directx/device.h"
#include "emulation/x86/directx/internal.h"
#include "graphics/gpu_compute.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86::dx {

/**
 * Draws Direct3D's triangles on the GPU, by the software rasterizer's rules
 * (docs/common/x86/directx.md, Drawing on the GPU): each triangle set up
 * here as Draw::rasterize sets it up (its pixels on each row, exactly, and
 * its values' planes), its pixels worked out by a compute kernel
 * (shaders/rasterize.comp) as Draw::shade and Draw::finish work them out.
 *
 * The surfaces drawn into are kept on the GPU between batches, each copy
 * by the block of the program's memory it's of, so it follows the memory
 * when a flip hands it to another surface of the chain: before a batch,
 * the rows the program changed since are sent; after it, nothing comes
 * back until sync(), which brings back the rows the GPU drew, each set of
 * them on its own. Whatever reads or writes the surfaces' memory has to
 * sync first.
 *
 * Supersampled (setSupersampling), the copies are K times the surfaces'
 * size each way and everything is drawn at that size; what comes back is
 * resolved to the surface's pixels (a colour the average of its K by K
 * samples, a depth its middle one), and a pixel the program changed itself
 * is sent as a block of K by K.
 */
class GpuRaster {
public:
    /**
     * One on its own GPU device (gfx::createCompute).
     * @return nullptr, with why in `error`, if there's no GPU or the kernel
     *         can't run on it.
     */
    static std::unique_ptr<GpuRaster> create(std::string &error);
    ~GpuRaster();
    /** The GPU and driver doing the work. */
    std::string deviceName() const { return _gpu->deviceName(); }

    /**
     * Whether it can draw `d`'s pixels: a 16-bit 565 or 32-bit X888 target,
     * a depth buffer of 2 or 4 bytes a pixel, if any; no logic operation or
     * polygon stipple, and nothing only Direct3D 8 has (PixelConfig::beyond7).
     */
    static bool canDraw(const Draw &d);
    /** Whether it can clear these: a target as canDraw takes, a depth buffer of 2 or 4 bytes a pixel. */
    static bool canClear(const Surface *target, const Surface *depth);
    /**
     * Adds a draw's triangles (projected, as Draw::rasterize takes them) to
     * those drawn at the next flush. A draw into other surfaces than those
     * waiting flushes them first.
     */
    void add(const Draw &d, const std::vector<std::array<ClipVertex, 3>> &triangles);
    /**
     * Adds a clear, in its turn with the draws: `areas` of the target to
     * `color` (in its format) and of the depth buffer to `depthValue`, in
     * `depthMask`'s bits alone (either surface null for none).
     * @return False, having done nothing, for a depth buffer alone that
     *         isn't the waiting batch's: the caller clears it, after sync().
     */
    bool clear(const std::shared_ptr<Surface> &target, const std::shared_ptr<Surface> &depth,
               const std::vector<Rect> &areas, uint32_t color, uint32_t depthValue, uint32_t depthMask);
    /**
     * Adds a copy of `src`'s `from` onto `to` in `dst`, in its turn with
     * the draws, if `dst` is kept on the GPU: unstretched, in the same
     * format, keyed (by raw values from `keyLow` to `keyHigh`) or not.
     * The source's pixels are taken now.
     * @return False, having done nothing, for any other: the caller copies
     *         it, after sync(&dst).
     */
    bool blit(const Surface &dst, const Surface &src, const Rect &from, const Rect &to, bool keyed, uint32_t keyLow,
              uint32_t keyHigh);
    /**
     * Adds a fill of `to` in `s` with `value` (in its format), in its turn
     * with the draws, if `s` is kept on the GPU: a target, or the depth
     * buffer of the target last drawn.
     * @return False, having done nothing, for any other.
     */
    bool fill(const Surface &s, const Rect &to, uint32_t value);
    /** Whether draws are waiting for flush(). */
    bool pending() const { return !_bounds.empty(); }
    /** Sends what's waiting to the GPU; its pixels stay there. */
    Error flush();
    /** Flushes, then brings what the GPU drew back into the surfaces' memory. */
    Error sync();
    /** The same for one surface (if it's kept on the GPU), before its pixels are read or written. */
    Error sync(const Surface *s);
    /**
     * Draws each pixel as `k` by `k` samples (1 to 4; 1, the default, as
     * the surface's own pixels), from the next surface it keeps on. Fewer
     * for a large surface: no copy is more than kMostSamples.
     */
    void setSupersampling(int k) { _supersampling = std::clamp(k, 1, 4); }
    /** The samples each way a surface of this size is drawn with, at `k`. */
    static int scaleFor(int k, int width, int height);
    /** The most samples a copy on the GPU has, so it fits there with its depth buffer. */
    static constexpr uint64_t kMostSamples = uint64_t(1) << 23;
    /**
     * After the processor copied `src`'s `from` onto `to` in `dst`, both
     * synced: where `src` is supersampled, the samples of each pixel copied
     * are kept with `dst`'s memory, for picture(). Unstretched copies only.
     */
    void copied(const Surface &dst, const Surface &src, const Rect &from, const Rect &to);
    /**
     * Whether copied() keeps what the GPU drew without supersampling too,
     * so picture() can tell which pixels it drew at any scale.
     */
    void setMarking(bool on) { _marking = on; }
    /**
     * `s`'s pixels at the supersampling's detail, after sync(&s): K times
     * its size each way, a word a sample in its format, into `out`. Where
     * its memory is still what the GPU's samples (its own, or those
     * copied() there) resolved to, those samples; elsewhere, each pixel a
     * block of its own value, as the processor drew it.
     * @param drawn If given, a byte a pixel of `s`: 1 where it's the GPU's,
     *        0 the processor's. Without setMarking, only with supersampling.
     * @return K; 1, with `out` left as it was, without supersampling.
     */
    int picture(const Surface &s, std::vector<uint32_t> &out, std::vector<uint8_t> *drawn = nullptr);
    /** The surfaces' bytes sent and brought back so far. */
    DirectX::GpuTraffic traffic() const { return _traffic; }

private:
    explicit GpuRaster(std::unique_ptr<gfx::Compute> compute) : _gpu(std::move(compute)) {}
    // Where a texture's levels are in texture memory, as last uploaded.
    struct TextureSlot {
        std::vector<uint64_t> versions;
        std::vector<std::array<uint32_t, 4>> levels; // base, key base, width, height
        uint32_t table = 0;                          // where their count is, then those four words of each
    };
    // A block of memory kept on the GPU, a surface's pixels: where it is
    // and its layout, its copy there, and its words as the two last agreed
    // on. `surface` is the last one found there; a flip may have given the
    // memory to another of its chain.
    struct Resident {
        std::weak_ptr<Surface> surface;
        uint8_t *at = nullptr;
        int width = 0;
        int height = 0;
        int pitch = 0;
        uint32_t bytes = 0;
        int scale = 1;      // its copy's samples each way a pixel
        bool depth = false; // a depth buffer's: resolved by its middle sample, not the average
        gfx::ComputeBuffer buffer = 0;
        bool sent = false;            // its copy there made
        std::vector<uint32_t> shadow; // a word a pixel
        std::vector<uint32_t> big;    // scaled, its copy's words as last sent or brought back
        int bigWidth() const { return width * scale; }
        std::vector<uint8_t> drawn; // a byte a row: 1 if the GPU drew in it since the last sync
        // With marking, a byte a pixel (empty: all 0): 1 where the last to
        // put it there was a copy of the processor's pixels (blit()), so
        // the GPU drew it but the processor made it.
        std::vector<uint8_t> flat;
    };
    // Samples copied onto memory the GPU doesn't keep (the primary, a
    // blt's), with each pixel's value as copied (copied()).
    struct Shown {
        int width = 0;
        int height = 0;
        int pitch = 0;
        uint32_t bytes = 0;
        int scale = 1;
        std::vector<uint32_t> values; // a word a pixel
        std::vector<uint8_t> has;     // whether it has samples
        std::vector<uint32_t> big;    // its samples; empty at one a pixel
        std::vector<uint8_t> flat;    // with marking, Resident::flat as copied
    };
    const TextureSlot &textureSlot(const DecodedTexture &t);
    uint32_t stateRecord(const Draw &d);
    void addTriangle(const Draw &d, uint32_t state, const ClipVertex &a, const ClipVertex &b, const ClipVertex &c);
    Error ensureBuffer(gfx::ComputeBuffer &buffer, uint32_t &capacity, uint32_t bytes);
    // The record for `s` (its memory as it is now) at `scale`, made if new
    // (one at another scale forgotten first); or found.
    Resident *resident(const std::shared_ptr<Surface> &s, int scale, bool depth);
    void forget(std::vector<std::unique_ptr<Resident>>::iterator it);
    Resident *find(const Surface *s);
    // Whether its memory is still a surface's: the last one found there's,
    // or another of that one's flipping chain.
    static bool owned(const Resident &r);
    static bool holds(const Resident &r, const Surface &s);
    // Batches go into these: a new pair flushes what's waiting first.
    void use(Resident *target, Resident *depth);
    void addArea(std::vector<uint32_t> &w, int x0, int y0, int x1, int y1);
    // With marking, Resident::flat set to `v` over pixels x0..x1, y0..y1.
    void mark(Resident &r, int x0, int y0, int x1, int y1, uint8_t v) const;
    Error send(Resident &r);
    Error bringBack(Resident &r);
    Error bringBackRows(Resident &r, int top, int rows, bool into);
    // The scaled copy's words for rows top to top + rows - 1, into `big`.
    Error download(Resident &r, int top, int rows);

    std::unique_ptr<gfx::Compute> _gpu;
    gfx::ComputeKernel _kernel = 0;
    gfx::ComputeBuffer _batchBuffer = 0;
    gfx::ComputeBuffer _texBuffer = 0;
    gfx::ComputeBuffer _noDepth = 0; // bound without a depth buffer
    uint32_t _batchCapacity = 0;
    uint32_t _texCapacity = 0;

    std::vector<std::unique_ptr<Resident>> _resident;
    Resident *_target = nullptr; // the waiting batch's
    Resident *_depth = nullptr;
    // The batch being built: state records, then triangles and clears and
    // their spans.
    std::vector<uint32_t> _states;
    std::vector<uint32_t> _lastState; // the last record's words, to reuse it
    uint32_t _lastStateAt = 0;
    std::vector<uint32_t> _prims;
    std::vector<uint32_t> _spans;
    std::vector<std::array<int, 4>> _bounds; // each one's x0, y0, x1, y1
    // Texture memory: its words as uploaded, and where each texture is.
    std::vector<uint32_t> _texWords;
    uint32_t _texUploaded = 0; // words already on the GPU
    std::map<const DecodedTexture *, TextureSlot> _textures;
    DirectX::GpuTraffic _traffic;
    std::map<const uint8_t *, Shown> _shown; // by its memory
    int _supersampling = 1;
    bool _marking = false;
};

} // namespace reluva::x86::dx
