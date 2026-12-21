// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/graphics/sdl3/sdl_compute.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstring>
#include <deque>
#include <unordered_map>
#include <vector>

namespace reluva {

namespace {

class SdlCompute : public gfx::Compute {
public:
    explicit SdlCompute(SDL_GPUDevice *device) : _device(device) {}
    ~SdlCompute() override {
        if (_cmd)
            SDL_SubmitGPUCommandBuffer(_cmd);
        SDL_WaitForGPUIdle(_device);
        releaseFences();
        releaseReadBack();
        if (_upload)
            SDL_ReleaseGPUTransferBuffer(_device, _upload);
        for (auto &[id, b] : _buffers)
            SDL_ReleaseGPUBuffer(_device, b);
        for (auto &[id, k] : _kernels)
            SDL_ReleaseGPUComputePipeline(_device, k);
        SDL_DestroyGPUDevice(_device);
    }

    std::string deviceName() const override {
        const char *driver = SDL_GetGPUDeviceDriver(_device);
        std::string name = driver ? driver : "?";
        const SDL_PropertiesID props = SDL_GetGPUDeviceProperties(_device);
        if (const char *n = SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, nullptr))
            name += std::string(", ") + n;
        return name;
    }

    Error createBuffer(uint32_t bytes, gfx::ComputeBuffer &out) override {
        SDL_GPUBufferCreateInfo info{};
        info.usage = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE;
        info.size = bytes;
        SDL_GPUBuffer *b = SDL_CreateGPUBuffer(_device, &info);
        if (!b)
            return Error::fail(std::string("Cannot create a GPU buffer: ") + SDL_GetError());
        out = _next++;
        _buffers[out] = b;
        return {};
    }

    void destroyBuffer(gfx::ComputeBuffer id) override {
        auto it = _buffers.find(id);
        if (it == _buffers.end())
            return;
        SDL_ReleaseGPUBuffer(_device, it->second); // released once the GPU is done with it
        _buffers.erase(it);
    }

    Error createKernel(const gfx::ComputeKernelCode &code, gfx::ComputeKernel &out) override {
        SDL_GPUComputePipelineCreateInfo info{};
        const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(_device);
        if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
            info.format = SDL_GPU_SHADERFORMAT_SPIRV;
            info.code = code.spirv;
            info.code_size = code.spirvSize;
            info.entrypoint = "main";
        } else if ((formats & SDL_GPU_SHADERFORMAT_MSL) && code.msl) {
            info.format = SDL_GPU_SHADERFORMAT_MSL;
            info.code = reinterpret_cast<const Uint8 *>(code.msl);
            info.code_size = std::strlen(code.msl);
            info.entrypoint = "main0";
        } else {
            return Error::fail("The GPU takes no shader format Reluva has");
        }
        info.num_readonly_storage_buffers = code.readOnlyBuffers;
        info.num_readwrite_storage_buffers = code.readWriteBuffers;
        info.num_uniform_buffers = code.uniformBuffers;
        info.threadcount_x = code.threadsX;
        info.threadcount_y = code.threadsY;
        info.threadcount_z = code.threadsZ;
        SDL_GPUComputePipeline *p = SDL_CreateGPUComputePipeline(_device, &info);
        if (!p)
            return Error::fail(std::string("Cannot create a compute kernel: ") + SDL_GetError());
        out = _next++;
        _kernels[out] = p;
        return {};
    }

    void upload(gfx::ComputeBuffer id, uint32_t offset, const void *data, uint32_t bytes, bool replaceAll) override {
        auto it = _buffers.find(id);
        if (it == _buffers.end() || !bytes)
            return;
        ++_times.uploads;
        _times.bytesUploaded += bytes;
        // One transfer buffer, kept and grown, for every upload, as for the
        // read-backs: a drive's uploads are a different size each time.
        // Mapped cycling, SDL gives a fresh one while the GPU may still be
        // reading what an upload before left in it.
        if (bytes > _uploadBytes) {
            if (_upload)
                SDL_ReleaseGPUTransferBuffer(_device, _upload); // freed once the GPU is done with it
            _uploadBytes = 0;
            SDL_GPUTransferBufferCreateInfo tinfo{};
            tinfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
            tinfo.size = std::bit_ceil(std::max(bytes, 1u << 16));
            _upload = SDL_CreateGPUTransferBuffer(_device, &tinfo);
            if (!_upload)
                return;
            _uploadBytes = tinfo.size;
        }
        if (void *p = SDL_MapGPUTransferBuffer(_device, _upload, true)) {
            std::memcpy(p, data, bytes);
            SDL_UnmapGPUTransferBuffer(_device, _upload);
            SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(cmd());
            SDL_GPUTransferBufferLocation from{_upload, 0};
            SDL_GPUBufferRegion to{it->second, offset, bytes};
            SDL_UploadToGPUBuffer(pass, &from, &to, replaceAll);
            SDL_EndGPUCopyPass(pass);
        }
    }

    void dispatch(gfx::ComputeKernel kernel, const std::vector<gfx::ComputeBuffer> &readOnly,
                  const std::vector<gfx::ComputeBuffer> &readWrite, const void *uniforms, uint32_t uniformBytes,
                  uint32_t gx, uint32_t gy, uint32_t gz) override {
        auto k = _kernels.find(kernel);
        if (k == _kernels.end() || !gx || !gy || !gz)
            return;
        std::vector<SDL_GPUStorageBufferReadWriteBinding> rw(readWrite.size());
        for (size_t i = 0; i < readWrite.size(); ++i) {
            rw[i] = {};
            rw[i].buffer = _buffers[readWrite[i]];
            rw[i].cycle = false;
        }
        std::vector<SDL_GPUBuffer *> ro;
        for (gfx::ComputeBuffer b : readOnly)
            ro.push_back(_buffers[b]);
        SDL_GPUCommandBuffer *c = cmd();
        if (uniforms && uniformBytes)
            SDL_PushGPUComputeUniformData(c, 0, uniforms, uniformBytes);
        ++_times.dispatches;
        SDL_GPUComputePass *pass = SDL_BeginGPUComputePass(c, nullptr, 0, rw.data(), uint32_t(rw.size()));
        SDL_BindGPUComputePipeline(pass, k->second);
        if (!ro.empty())
            SDL_BindGPUComputeStorageBuffers(pass, 0, ro.data(), uint32_t(ro.size()));
        SDL_DispatchGPUCompute(pass, gx, gy, gz);
        SDL_EndGPUComputePass(pass);
    }

    Error download(gfx::ComputeBuffer id, uint32_t offset, void *out, uint32_t bytes) override {
        auto it = _buffers.find(id);
        if (it == _buffers.end())
            return Error::fail("No such GPU buffer");
        // One transfer buffer, kept and grown, for every read-back rather
        // than one made and freed for each: there are several a frame.
        if (bytes > _readBackBytes) {
            releaseReadBack();
            SDL_GPUTransferBufferCreateInfo tinfo{};
            tinfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
            tinfo.size = bytes;
            _readBack = SDL_CreateGPUTransferBuffer(_device, &tinfo);
            if (!_readBack)
                return Error::fail(std::string("Cannot read back from the GPU: ") + SDL_GetError());
            _readBackBytes = bytes;
        }
        SDL_GPUTransferBuffer *t = _readBack;
        const auto start = std::chrono::steady_clock::now();
        if (_timing) {
            // The work sent and recorded before, waited for on its own.
            if (_cmd) {
                if (SDL_GPUFence *work = SDL_SubmitGPUCommandBufferAndAcquireFence(_cmd))
                    _inFlight.push_back(work);
                _cmd = nullptr;
            }
            if (!_inFlight.empty()) {
                std::vector<SDL_GPUFence *> all(_inFlight.begin(), _inFlight.end());
                SDL_WaitForGPUFences(_device, true, all.data(), uint32_t(all.size()));
            }
            releaseFences();
        }
        const auto worked = std::chrono::steady_clock::now();
        SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(cmd());
        SDL_GPUBufferRegion from{it->second, offset, bytes};
        SDL_GPUTransferBufferLocation to{t, 0};
        SDL_DownloadFromGPUBuffer(pass, &from, &to);
        SDL_EndGPUCopyPass(pass);
        SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(_cmd);
        _cmd = nullptr;
        Error err;
        auto copied = worked;
        if (!fence || !SDL_WaitForGPUFences(_device, true, &fence, 1)) {
            err = Error::fail(std::string("The GPU's work failed: ") + SDL_GetError());
            releaseReadBack(); // the GPU may still be writing it
        } else if (const void *p = SDL_MapGPUTransferBuffer(_device, t, false)) {
            copied = std::chrono::steady_clock::now();
            std::memcpy(out, p, bytes);
            SDL_UnmapGPUTransferBuffer(_device, t);
        }
        if (fence)
            SDL_ReleaseGPUFence(_device, fence);
        releaseFences(); // sent before, so done too
        if (_timing) {
            const auto done = std::chrono::steady_clock::now();
            _times.work += ns(worked - start);
            _times.copy += ns(copied - worked);
            _times.mapped += ns(done - copied);
            _times.bytesRead += bytes;
            if (++_times.readBacks % gfx::ComputeTimes::kEmptyEvery == 0)
                timeEmptyWait();
        }
        return err;
    }

    void flush() override {
        if (!_cmd)
            return;
        // At most kInFlight sent and not done: SDL's Vulkan backend keeps a
        // descriptor-set cache for good for every command buffer in flight
        // at once (see kTexturesPerWait in sdl_gpu.h), and a command buffer
        // for each batch, with no wait before the frame's read-back, made
        // hundreds.
        if (_inFlight.size() >= kInFlight) {
            const auto start = std::chrono::steady_clock::now();
            SDL_GPUFence *oldest = _inFlight.front();
            _inFlight.pop_front();
            SDL_WaitForGPUFences(_device, true, &oldest, 1);
            SDL_ReleaseGPUFence(_device, oldest);
            if (_timing)
                _times.flushWait += ns(std::chrono::steady_clock::now() - start);
        }
        ++_times.flushes;
        if (SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(_cmd))
            _inFlight.push_back(fence);
        _cmd = nullptr;
    }

    void timeWork(bool on) override { _timing = on; }
    gfx::ComputeTimes times() const override { return _timing ? _times : gfx::ComputeTimes{}; }

private:
    static constexpr size_t kInFlight = 3;

    static uint64_t ns(std::chrono::steady_clock::duration d) {
        return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(d).count());
    }

    // A command buffer with nothing in it, sent and waited for: what a wait
    // costs with no work.
    void timeEmptyWait() {
        const auto start = std::chrono::steady_clock::now();
        SDL_GPUCommandBuffer *c = SDL_AcquireGPUCommandBuffer(_device);
        if (!c)
            return;
        if (SDL_GPUFence *f = SDL_SubmitGPUCommandBufferAndAcquireFence(c)) {
            SDL_WaitForGPUFences(_device, true, &f, 1);
            SDL_ReleaseGPUFence(_device, f);
        }
        _times.emptyWait += ns(std::chrono::steady_clock::now() - start);
        ++_times.emptyWaits;
    }

    void releaseFences() {
        for (SDL_GPUFence *f : _inFlight)
            SDL_ReleaseGPUFence(_device, f);
        _inFlight.clear();
    }

    void releaseReadBack() {
        if (_readBack)
            SDL_ReleaseGPUTransferBuffer(_device, _readBack); // freed once the GPU is done with it
        _readBack = nullptr;
        _readBackBytes = 0;
    }

    SDL_GPUCommandBuffer *cmd() {
        if (!_cmd)
            _cmd = SDL_AcquireGPUCommandBuffer(_device);
        return _cmd;
    }

    SDL_GPUDevice *_device;
    SDL_GPUCommandBuffer *_cmd = nullptr;
    std::deque<SDL_GPUFence *> _inFlight; // flushed, oldest first
    bool _timing = false;
    gfx::ComputeTimes _times;
    SDL_GPUTransferBuffer *_upload = nullptr;
    uint32_t _uploadBytes = 0;
    SDL_GPUTransferBuffer *_readBack = nullptr;
    uint32_t _readBackBytes = 0;
    uint32_t _next = 1;
    std::unordered_map<uint32_t, SDL_GPUBuffer *> _buffers;
    std::unordered_map<uint32_t, SDL_GPUComputePipeline *> _kernels;
};

} // namespace

std::unique_ptr<gfx::Compute> makeSdlCompute(std::string &error) {
    // SDL's GPU devices need its video subsystem; without a display (a
    // tool, a test) its offscreen driver does.
    if (!SDL_WasInit(SDL_INIT_VIDEO) && !SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            error = std::string("no video subsystem: ") + SDL_GetError();
            return nullptr;
        }
    }
    SDL_GPUDevice *device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL, false, nullptr);
    if (!device) {
        error = std::string("no GPU device: ") + SDL_GetError();
        return nullptr;
    }
    return std::make_unique<SdlCompute>(device);
}

} // namespace reluva
