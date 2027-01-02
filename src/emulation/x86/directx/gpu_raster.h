// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/directx/device.h"
#include "emulation/x86/directx/internal.h"
#include "graphics/gpu_compute.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::x86::dx {

/**
 * Draws Direct3D's triangles on the GPU, by the software rasterizer's rules
 * (docs/common/x86/directx.md, Drawing on the GPU): each triangle set up
 * here as Draw::rasterize sets it up (its pixels on each row, exactly, and
 * its values' planes), on threads of its own while the program goes on; its
 * pixels worked out by a compute kernel (shaders/rasterize.comp) as
 * Draw::shade and Draw::finish work them out. A batch is put together and
 * sent by another thread, the runner, while the program goes on to the next.
 *
 * The surfaces drawn into are kept on the GPU between batches: before a
 * batch, the rows the program changed since are sent; after it, nothing
 * comes back until sync(), which brings back the rows the GPU drew.
 * Whatever reads or writes the surfaces' memory has to sync first.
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
     * polygon stipple.
     */
    static bool canDraw(const Draw &d);
    static bool canDraw(const Surface *target, const Draw::PixelConfig &cfg);
    /** Whether it can clear these: a target as canDraw takes, a depth buffer of 2 or 4 bytes a pixel. */
    static bool canClear(const Surface *target, const Surface *depth);
    /**
     * Adds a draw's triangles (projected, as Draw::rasterize takes them) to
     * those drawn at the next flush. A draw into other surfaces than those
     * waiting flushes them first.
     */
    void add(Draw d, std::vector<std::array<ClipVertex, 3>> triangles);
    /** The same for a primitive's triangles, set up from its vertices on the threads here. */
    void add(Draw d, std::shared_ptr<Primitives> primitives);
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
    /**
     * Whether `s` was last drawn here, and its pixels are still only here:
     * it can be a texture (DecodedTexture::onGpu) without bringing them
     * back. What's waiting to be drawn into it is flushed.
     */
    bool drewLast(const Surface &s);
    /** Whether there's a copy of `s` here, for a texture it was made before (by drewLast), its pixels the same since. */
    bool has(const Surface &s) { return canCopy(find(&s)); }
    /** Whether draws are waiting for flush(). */
    bool pending() const { return !_batch->works.empty(); }
    /** Has what's waiting sent to the GPU, by a thread of its own; its pixels stay there. */
    void flush();
    /** Flushes, then brings what the GPU drew back into the surfaces' memory. */
    void sync();
    /**
     * The same for one surface (if it's kept on the GPU), before its pixels
     * are read or written; or only read, if `toRead`, so that nothing has to
     * be sent of it after.
     */
    void sync(const Surface *s, bool toRead = false);
    /** Starts what sync(&s) does, for it to finish: the GPU goes on with what it's given meanwhile. */
    void startSync(const Surface &s);
    /** What's kept of a flipping chain's surfaces goes with their memory, which has just moved round. */
    void flipped(const std::vector<Surface *> &chain);
    /** What first went wrong on the GPU (its memory full, say), if anything has: some of what was drawn is lost. */
    const Error &failure() const;

private:
    explicit GpuRaster(std::unique_ptr<gfx::Compute> compute);
    // Where a texture's levels are in texture memory, as last uploaded.
    // Not changed once made: triangles waiting to be set up have it.
    struct TextureSlot {
        std::vector<uint64_t> versions;
        std::vector<std::array<uint32_t, 4>> levels; // base, key base, width, height; a cube's first face's
        uint32_t faceWords = 0;                      // from one of a cube's faces to the next; 0: flat
        uint32_t drawnWords = 0;                     // of its one level, copied from a surface here; 0: uploaded
        mutable uint64_t usedIn = 0;                 // the last batch that draws with it
    };
    // A draw's triangles before they're set up, and what that takes of the draw.
    struct Source {
        Draw draw; // without its surfaces, and `bound` not to be followed: both may change meanwhile
        std::array<std::shared_ptr<const TextureSlot>, 8> slots; // none: no texture
        uint32_t state = 0;
        std::shared_ptr<Primitives> primitives; // or:
        std::vector<std::array<ClipVertex, 3>> triangles;
    };
    // Where one of a batch's triangles, clears or copies is among its
    // work's words, and the pixels it's within.
    struct Prim {
        uint32_t at = 0;
        std::array<int, 4> bounds{}; // x0, y0, x1, y1
    };
    // Some of a draw's triangles, one after another, or a clear or a copy:
    // set up by one thread, into words of its own.
    struct Work {
        const Source *source = nullptr; // (its batch's) none for a clear or a copy
        size_t first = 0;
        size_t last = 0;
        bool beyond7 = false;
        std::vector<Prim> prims;
        std::vector<uint32_t> words;
        std::vector<uint32_t> spans;
        // Once it's set up and the whole batch is known: where these go in
        // it, and from which of its words the spans are.
        uint32_t *wordsTo = nullptr;
        uint32_t *spansTo = nullptr;
        uint32_t wordsFrom = 0;
        uint32_t spansFrom = 0;
    };
    struct Resident;
    // What's drawn together, and what the GPU needs for it: made by the
    // program's thread, then the runner's.
    struct Batch {
        std::vector<uint32_t> states; // the state records
        // Its triangles, clears and copies, in order.
        std::vector<std::unique_ptr<Work>> works;
        std::vector<std::unique_ptr<Source>> sources;
        size_t unfinished = 0; // of the works given to the threads (theirs to count)
        Resident *target = nullptr;
        Resident *depth = nullptr;
        bool compareTarget = true; // whether the program may have changed it since it was last sent
        bool compareDepth = true;
        // Words of texture memory copied from the surfaces drawn here (or, with
        // none, from the buffer before a new one) before the batch is drawn.
        struct Copy {
            const Resident *from = nullptr;
            uint32_t at = 0;
            uint32_t count = 0;
        };
        std::vector<Copy> copies;
        uint32_t texAt = 0; // texture memory's new words, and from where they go
        std::vector<uint32_t> texWords;
        uint32_t texRoom = 0; // the bytes of the new buffer they go in, if it's to be one
    };
    class SetupThreads;
    class Runner;
    // A surface kept on the GPU: its memory, its copy there, and its words
    // as the two last agreed on.
    struct Resident {
        std::weak_ptr<Surface> surface;
        uint8_t *at = nullptr;
        int width = 0;
        int height = 0;
        int pitch = 0;
        uint32_t bytes = 0;
        // The program's thread's, as the runner will have made things:
        uint64_t lastJob = 0;  // the last of its jobs that takes this or the surface's memory
        bool drawn = false;    // into, since it was last asked for
        bool asked = false;    // for, and not yet back in the surface's memory
        bool used = false;     // in a batch: its copy there is made, or will be
        bool mayDiffer = true; // the memory from the copy, as the program may have written there
        // The runner's until lastJob is done:
        gfx::ComputeBuffer buffer = 0;
        bool sent = false;            // its copy there made
        std::vector<uint32_t> shadow; // a word a pixel
        int drawnTop = 0;             // the rows the GPU drew since it was last asked for
        int drawnBottom = -1;
        gfx::ComputeReading reading = 0; // rows on their way back
        int readingTop = 0;
        int readingRows = 0;
    };
    std::shared_ptr<const TextureSlot> textureSlot(const DecodedTexture &t);
    uint32_t stateRecord(const Source &source);
    // Adds `count` triangles of `source`, a new one with them and nothing else.
    void add(Draw d, std::unique_ptr<Source> source, size_t count);
    Work &newWork();
    std::unique_ptr<Source> newSource();
    // A clear, a fill or a copy of a rectangle's pixels, `words` (from kPKind on) saying what.
    Work &addRectangle(int x0, int y0, int x1, int y1, std::initializer_list<uint32_t> words);
    static void setUp(Work &work);
    static void copyToBatch(Work &work);
    static void setUpTriangle(Work &work, const ClipVertex &a, const ClipVertex &b, const ClipVertex &c);
    Error ensureBuffer(gfx::ComputeBuffer &buffer, uint32_t &capacity, uint32_t bytes);
    // The record for `s` (its memory as it is now), made if new; or found.
    Resident *resident(const std::shared_ptr<Surface> &s);
    Resident *find(const Surface *s);
    // Batches go into these: a new pair flushes what's waiting first.
    void use(Resident *target, Resident *depth);
    // Whether it can be copied to a texture: one drawn here, in a format drawn to as it's shown.
    static bool canCopy(const Resident *r);
    void run(Batch &batch); // on the runner
    void copyTextures(const Batch &batch, gfx::ComputeBuffer before);
    Error send(Resident &r, bool compare);
    void bringBack(Resident &r);
    void startReading(Resident &r);
    void finishReading(Resident &r);
    void keepFailure(const Error &e);

    // The runner's alone once there's one, but for finishDownload.
    std::unique_ptr<gfx::Compute> _gpu;
    std::mutex _mutex; // for _failure and _done
    Error _failure;
    std::atomic<bool> _failed{false};
    gfx::ComputeKernel _kernel = 0;
    gfx::ComputeKernel _beyond7Kernel = 0; // for the tiles with a draw that needs it
    gfx::ComputeKernel _copyKernel = 0;
    gfx::ComputeBuffer _batchBuffer = 0;
    gfx::ComputeBuffer _texBuffer = 0;
    gfx::ComputeBuffer _noDepth = 0; // bound without a depth buffer
    uint32_t _batchCapacity = 0;

    std::vector<std::unique_ptr<Resident>> _resident;
    Resident *_target = nullptr; // the waiting batch's
    Resident *_depth = nullptr;
    std::shared_ptr<Batch> _batch;    // being built
    uint64_t _batches = 1;            // that one's number
    std::vector<uint32_t> _lastState; // its last state record's words, to reuse it
    uint32_t _lastStateAt = 0;
    std::vector<uint32_t> _state; // the one being made
    // Works and sources done with, their memory kept: the runner's leavings,
    // and those of them the program's thread has taken to use again, all at
    // once, so as not to wait for the other at each draw.
    struct Spare {
        std::vector<std::unique_ptr<Work>> works;
        std::vector<std::unique_ptr<Source>> sources;
    };
    Spare _done;
    Spare _spare;
    std::vector<uint32_t> _binned; // the part of a batch that says what's in each tile
    // Texture memory: its words as uploaded, and where each texture is.
    std::vector<uint32_t> _texWords;
    uint32_t _texUploaded = 0; // words already given to the runner
    size_t _texRoom = 0;       // words the buffer has room for, as the runner will have made it
    std::unordered_map<const DecodedTexture *, std::shared_ptr<const TextureSlot>> _textures;
    // The last members: they stop before the rest goes, the runner first.
    std::unique_ptr<SetupThreads> _threads;
    std::unique_ptr<Runner> _runner;
};

} // namespace reluva::x86::dx
