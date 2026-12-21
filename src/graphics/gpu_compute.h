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
// recorded and waits for it, flush() only sends it on.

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
///@}

/**
 * Where a device's time went, in nanoseconds on the host's clock, while
 * timed (Compute::timeWork). The GPU's own clock isn't read: a backend
 * may have none to give.
 */
struct ComputeTimes {
    uint64_t readBacks = 0;
    uint64_t work = 0;      // a read-back waiting for the work recorded before it, sent alone
    uint64_t copy = 0;      // then its copy, sent and waited for alone
    uint64_t mapped = 0;    // then copying out of the GPU's memory
    uint64_t emptyWait = 0; // nothing sent and waited for, every kEmptyEvery read-backs
    uint64_t emptyWaits = 0;
    uint64_t flushWait = 0; // flush() waiting for a batch sent before
    uint64_t flushes = 0;
    uint64_t dispatches = 0;
    uint64_t bytesRead = 0;
    uint64_t uploads = 0;
    uint64_t bytesUploaded = 0;
    static constexpr uint64_t kEmptyEvery = 8;
};

/** A GPU device for compute work (this file's opening comment says how it runs). */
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
     * Records the kernel run over groupsX x groupsY x groupsZ workgroups,
     * with these buffers bound in order and `uniforms` as its one uniform
     * block.
     */
    virtual void dispatch(ComputeKernel kernel, const std::vector<ComputeBuffer> &readOnly,
                          const std::vector<ComputeBuffer> &readWrite, const void *uniforms, uint32_t uniformBytes,
                          uint32_t groupsX, uint32_t groupsY = 1, uint32_t groupsZ = 1) = 0;
    /** Runs everything recorded and waits for it, then copies `bytes` from the buffer at `offset`. */
    virtual Error download(ComputeBuffer buffer, uint32_t offset, void *out, uint32_t bytes) = 0;
    /** Sends what's recorded to the GPU without waiting. */
    virtual void flush() = 0;
    /**
     * Whether to time the work (times()). Timed, a read-back sends the
     * work before it and its copy apart, to time each, and every few
     * waits for nothing besides: it takes longer than untimed.
     */
    virtual void timeWork(bool on) { (void)on; }
    /** The time taken while timed; all 0 where the device can't time. */
    virtual ComputeTimes times() const { return {}; }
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
