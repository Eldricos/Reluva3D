// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/graphics/sdl3/sdl_compute.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <bit>
#include <cstring>
#include <deque>
#include <mutex>
#include <unordered_map>
#include <utility>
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
        while (!_inFlight.empty())
            releaseOldest();
        for (auto &[id, r] : _readings) {
            SDL_ReleaseGPUFence(_device, r.fence);
            SDL_ReleaseGPUTransferBuffer(_device, r.to);
        }
        for (auto &[room, t] : _uploads)
            SDL_ReleaseGPUTransferBuffer(_device, t);
        for (auto &[room, all] : _downloads)
            for (SDL_GPUTransferBuffer *t : all)
                SDL_ReleaseGPUTransferBuffer(_device, t);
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
        void *p = nullptr;
        SDL_GPUTransferBuffer *t = mapped(id, bytes, p);
        if (!t)
            return;
        std::memcpy(p, data, bytes);
        send(t, {_buffers[id], offset, bytes}, replaceAll);
    }

    void *startUpload(gfx::ComputeBuffer id, uint32_t bytes) override {
        void *p = nullptr;
        _writing = mapped(id, bytes, p);
        _writingTo = {_writing ? _buffers[id] : nullptr, 0, bytes};
        return p;
    }

    void finishUpload() override {
        if (_writing)
            send(std::exchange(_writing, nullptr), _writingTo, true);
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
        if (!c)
            return;
        if (uniforms && uniformBytes)
            SDL_PushGPUComputeUniformData(c, 0, uniforms, uniformBytes);
        SDL_GPUComputePass *pass = SDL_BeginGPUComputePass(c, nullptr, 0, rw.data(), uint32_t(rw.size()));
        SDL_BindGPUComputePipeline(pass, k->second);
        if (!ro.empty())
            SDL_BindGPUComputeStorageBuffers(pass, 0, ro.data(), uint32_t(ro.size()));
        SDL_DispatchGPUCompute(pass, gx, gy, gz);
        SDL_EndGPUComputePass(pass);
    }

    Error startDownload(gfx::ComputeBuffer id, uint32_t offset, uint32_t bytes, gfx::ComputeReading &out) override {
        auto it = _buffers.find(id);
        if (it == _buffers.end())
            return Error::fail("No such GPU buffer");
        Reading r;
        r.bytes = bytes;
        r.room = roomFor(bytes);
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            std::vector<SDL_GPUTransferBuffer *> &spare = _downloads[r.room];
            if (!spare.empty()) {
                r.to = spare.back();
                spare.pop_back();
            }
        }
        if (!r.to)
            r.to = transferBuffer(SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, r.room);
        if (!r.to || !cmd()) {
            if (r.to) {
                const std::lock_guard<std::mutex> lock(_mutex);
                _downloads[r.room].push_back(r.to);
            }
            return Error::fail(std::string("Cannot read back from the GPU: ") + SDL_GetError());
        }
        SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(_cmd);
        SDL_GPUBufferRegion from{it->second, offset, bytes};
        SDL_GPUTransferBufferLocation to{r.to, 0};
        SDL_DownloadFromGPUBuffer(pass, &from, &to);
        SDL_EndGPUCopyPass(pass);
        r.fence = SDL_SubmitGPUCommandBufferAndAcquireFence(_cmd);
        _cmd = nullptr;
        r.sent = ++_sent;
        out = _next++;
        const std::lock_guard<std::mutex> lock(_mutex);
        _readings[out] = r;
        return {};
    }

    Error finishDownload(gfx::ComputeReading reading, void *out) override {
        Reading r;
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            auto it = _readings.find(reading);
            if (it == _readings.end())
                return Error::fail("No such read-back from the GPU");
            r = it->second;
            _readings.erase(it);
        }
        Error err;
        if (!r.fence || !SDL_WaitForGPUFences(_device, true, &r.fence, 1)) {
            err = Error::fail(std::string("The GPU's work failed: ") + SDL_GetError());
        } else if (const void *p = SDL_MapGPUTransferBuffer(_device, r.to, false)) {
            std::memcpy(out, p, r.bytes);
            SDL_UnmapGPUTransferBuffer(_device, r.to);
        } else {
            err = Error::fail(std::string("Cannot read back from the GPU: ") + SDL_GetError());
        }
        if (r.fence)
            SDL_ReleaseGPUFence(_device, r.fence);
        const std::lock_guard<std::mutex> lock(_mutex);
        _downloads[r.room].push_back(r.to);
        while (!_inFlight.empty() && _inFlight.front().sent < r.sent) // so done too
            releaseOldest();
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
        Sent oldest;
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            if (_inFlight.size() >= kInFlight) {
                oldest = _inFlight.front();
                _inFlight.pop_front();
            }
        }
        if (oldest.fence) {
            SDL_WaitForGPUFences(_device, true, &oldest.fence, 1);
            SDL_ReleaseGPUFence(_device, oldest.fence);
        }
        if (SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(_cmd)) {
            const std::lock_guard<std::mutex> lock(_mutex);
            _inFlight.push_back({fence, ++_sent});
        }
        _cmd = nullptr;
    }

private:
    static constexpr size_t kInFlight = 3;

    // Work sent to the GPU: done once its fence is. `sent` counts up.
    struct Sent {
        SDL_GPUFence *fence = nullptr;
        uint64_t sent = 0;
    };
    struct Reading : Sent {
        SDL_GPUTransferBuffer *to = nullptr;
        uint32_t room = 0; // its size
        uint32_t bytes = 0;
    };

    void releaseOldest() {
        SDL_ReleaseGPUFence(_device, _inFlight.front().fence);
        _inFlight.pop_front();
    }

    // Transfer buffers are kept, as making one of a frame's size each time
    // has the system clear fresh memory for it: one of each power of two.
    static uint32_t roomFor(uint32_t bytes) {
        return bytes > 0x80000000u ? bytes : std::bit_ceil(std::max(bytes, 4096u));
    }
    // A transfer buffer for so much, to write at `p`; null if there's none.
    SDL_GPUTransferBuffer *mapped(gfx::ComputeBuffer to, uint32_t bytes, void *&p) {
        if (!bytes || !_buffers.contains(to))
            return nullptr;
        const uint32_t room = roomFor(bytes);
        SDL_GPUTransferBuffer *&t = _uploads[room];
        if (!t)
            t = transferBuffer(SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, room);
        // Cycled: other memory of its own while the GPU still reads the last.
        p = t && cmd() ? SDL_MapGPUTransferBuffer(_device, t, true) : nullptr;
        return p ? t : nullptr;
    }
    // Copies what's written in `t`, mapped, to the GPU.
    void send(SDL_GPUTransferBuffer *t, const SDL_GPUBufferRegion &to, bool replaceAll) {
        SDL_UnmapGPUTransferBuffer(_device, t);
        if (!cmd())
            return;
        SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(_cmd);
        const SDL_GPUTransferBufferLocation from{t, 0};
        SDL_UploadToGPUBuffer(pass, &from, &to, replaceAll);
        SDL_EndGPUCopyPass(pass);
    }
    SDL_GPUTransferBuffer *transferBuffer(SDL_GPUTransferBufferUsage usage, uint32_t bytes) {
        SDL_GPUTransferBufferCreateInfo info{};
        info.usage = usage;
        info.size = bytes;
        return SDL_CreateGPUTransferBuffer(_device, &info);
    }

    SDL_GPUCommandBuffer *cmd() {
        if (!_cmd)
            _cmd = SDL_AcquireGPUCommandBuffer(_device);
        return _cmd;
    }

    SDL_GPUDevice *_device;
    std::mutex _mutex; // for what finishDownload shares with the rest: _inFlight, _readings and _downloads
    SDL_GPUCommandBuffer *_cmd = nullptr;
    std::deque<Sent> _inFlight; // flushed, oldest first
    uint64_t _sent = 0;
    SDL_GPUTransferBuffer *_writing = nullptr; // startUpload's, and where it goes
    SDL_GPUBufferRegion _writingTo{};
    std::unordered_map<gfx::ComputeReading, Reading> _readings;
    std::unordered_map<uint32_t, SDL_GPUTransferBuffer *> _uploads;                // by their sizes
    std::unordered_map<uint32_t, std::vector<SDL_GPUTransferBuffer *>> _downloads; // the same, those not in use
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
