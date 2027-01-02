// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// General-purpose GPU work for code that draws by its own rules (the Glide
// stand-in's GPU backend, graphics/glide): storage buffers, compute kernels
// that read some and write others, uploads and read-backs. Separate from
// gfx::Renderer3D (fixed-function drawing into a window's frame), and
// usable without a window: a backend registers a factory once
// (setComputeFactory) and code asks for a device with createCompute().
//
// Work is recorded in order and run in that order; download() runs what's
// recorded and waits for it, flush() only sends it on, and startDownload()
// sends it on with a read-back to wait for later.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva::gfx {

/**
 * A compute kernel's code and the resources it declares. SPIR-V for Vulkan
 * (set 0: read-only storage buffers; set 1: read-write storage buffers;
 * set 2: uniform buffers) and the same as Metal source (buffer indices:
 * uniforms, then read-only, then read-write), entry point "main" / "main0".
 * The threads are a workgroup's size.
 */
struct ComputeKernelCode {
    const uint8_t *spirv = nullptr;
    size_t spirvSize = 0;
    const char *msl = nullptr;
    uint32_t readOnlyBuffers = 0;
    uint32_t readWriteBuffers = 0;
    uint32_t uniformBuffers = 0;
    uint32_t threadsX = 1;
    uint32_t threadsY = 1;
    uint32_t threadsZ = 1;
};

/** A storage buffer or a kernel a Compute device made; 0 is none. */
///@{
using ComputeBuffer = uint32_t;
using ComputeKernel = uint32_t;
/** A read-back started and not yet waited for; 0 is none. */
using ComputeReading = uint32_t;
///@}

/**
 * A GPU device for compute work (this file's opening comment says how it
 * runs). Used by one thread at a time, but for finishDownload, which another
 * may call meanwhile.
 */
class Compute {
public:
    virtual ~Compute() = default;
    /** The GPU and driver doing the work, for diagnostics. */
    virtual std::string deviceName() const = 0;
    /** Makes a storage buffer of `bytes`. */
    virtual Error createBuffer(uint32_t bytes, ComputeBuffer &out) = 0;
    /** Frees a buffer. */
    virtual void destroyBuffer(ComputeBuffer buffer) = 0;
    /** Makes a kernel from its code; fails if the device can't run it. */
    virtual Error createKernel(const ComputeKernelCode &code, ComputeKernel &out) = 0;
    /**
     * Copies `bytes` into the buffer at `offset`, after the work recorded
     * before.
     * @param replaceAll Nothing else in the buffer is wanted any more (the
     *        GPU may then use fresh memory rather than wait).
     */
    virtual void upload(ComputeBuffer buffer, uint32_t offset, const void *data, uint32_t bytes,
                        bool replaceAll = false) = 0;
    /**
     * Memory for `bytes` to write, for finishUpload to copy to the start of
     * the buffer, as upload with `replaceAll`: what's large is written once,
     * by whichever threads. One at a time; slow to read.
     * @return Null if there's none.
     */
    virtual void *startUpload(ComputeBuffer buffer, uint32_t bytes) = 0;
    /** Copies what was written to where startUpload said, after the work recorded before. */
    virtual void finishUpload() = 0;
    /**
     * Records the kernel run over groupsX x groupsY x groupsZ workgroups,
     * with these buffers bound in order and `uniforms` as its one uniform
     * block.
     */
    virtual void dispatch(ComputeKernel kernel, const std::vector<ComputeBuffer> &readOnly,
                          const std::vector<ComputeBuffer> &readWrite, const void *uniforms, uint32_t uniformBytes,
                          uint32_t groupsX, uint32_t groupsY = 1, uint32_t groupsZ = 1) = 0;
    /** Runs everything recorded and waits for it, then copies `bytes` from the buffer at `offset`. */
    Error download(ComputeBuffer buffer, uint32_t offset, void *out, uint32_t bytes) {
        ComputeReading reading = 0;
        if (Error e = startDownload(buffer, offset, bytes, reading))
            return e;
        return finishDownload(reading, out);
    }
    /**
     * Sends what's recorded to the GPU without waiting, then a copy of
     * `bytes` from the buffer at `offset`, as they are by then.
     * @param out For finishDownload, which has to follow.
     */
    virtual Error startDownload(ComputeBuffer buffer, uint32_t offset, uint32_t bytes, ComputeReading &out) = 0;
    /** Waits for a read-back, and copies its bytes to `out`. */
    virtual Error finishDownload(ComputeReading reading, void *out) = 0;
    /** Sends what's recorded to the GPU without waiting. */
    virtual void flush() = 0;
};

/** Makes a device, or gives null with `error` set. */
using ComputeFactory = std::function<std::unique_ptr<Compute>(std::string &error)>;
/** Set by the program's backend at start-up (none: no GPU compute). Any thread may call it. */
void setComputeFactory(ComputeFactory factory);
/**
 * A device of its own for the caller, from the factory (null, with `error`
 * set, if there is none).
 */
std::unique_ptr<Compute> createCompute(std::string &error);

} // namespace reluva::gfx
