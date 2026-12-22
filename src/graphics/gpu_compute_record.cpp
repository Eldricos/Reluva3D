// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/gpu_compute_record.h"

#include <chrono>
#include <cstring>
#include <fstream>
#include <string>
#include <unordered_map>

namespace reluva::gfx {

namespace {

constexpr char kMagic[8] = {'R', 'L', 'V', 'G', 'P', 'U', '1', 0};

enum Op : uint8_t {
    kEnd = 0,
    kCreateBuffer = 1,
    kDestroyBuffer = 2,
    kCreateKernel = 3,
    kUpload = 4,
    kDispatch = 5,
    kDownload = 6,
    kFlush = 7,
};

// FNV-1a, 64 bits: enough to tell a replay's read-back from the run's.
uint64_t checksum(const void *data, size_t bytes) {
    uint64_t h = 1469598103934665603ull;
    const auto *p = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < bytes; ++i)
        h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

class RecordingCompute : public Compute {
public:
    RecordingCompute(std::unique_ptr<Compute> inner, std::ofstream file, uint64_t maxBytes)
        : _inner(std::move(inner)), _file(std::move(file)), _maxBytes(maxBytes) {
        _file.write(kMagic, sizeof kMagic);
        _written = sizeof kMagic;
    }
    ~RecordingCompute() override { stop(); }

    std::string deviceName() const override { return _inner->deviceName(); }

    Error createBuffer(uint32_t bytes, ComputeBuffer &out) override {
        Error e = _inner->createBuffer(bytes, out);
        if (!e && on()) {
            op(kCreateBuffer);
            u32(bytes);
            u32(out);
        }
        return e;
    }

    void destroyBuffer(ComputeBuffer buffer) override {
        _inner->destroyBuffer(buffer);
        if (on()) {
            op(kDestroyBuffer);
            u32(buffer);
        }
    }

    Error createKernel(const ComputeKernelCode &code, ComputeKernel &out) override {
        Error e = _inner->createKernel(code, out);
        if (!e && on()) {
            op(kCreateKernel);
            u32(out);
            for (uint32_t v : {code.readOnlyBuffers, code.readWriteBuffers, code.uniformBuffers, code.threadsX,
                               code.threadsY, code.threadsZ})
                u32(v);
            u32(uint32_t(code.spirvSize));
            bytes(code.spirv, code.spirvSize);
            const size_t msl = code.msl ? std::strlen(code.msl) : 0;
            u32(uint32_t(msl));
            bytes(code.msl, msl);
        }
        return e;
    }

    void upload(ComputeBuffer buffer, uint32_t offset, const void *data, uint32_t size, bool replaceAll) override {
        _inner->upload(buffer, offset, data, size, replaceAll);
        if (on()) {
            op(kUpload);
            u32(buffer);
            u32(offset);
            u32(size);
            u8(replaceAll ? 1 : 0);
            bytes(data, size);
        }
    }

    void dispatch(ComputeKernel kernel, const std::vector<ComputeBuffer> &readOnly,
                  const std::vector<ComputeBuffer> &readWrite, const void *uniforms, uint32_t uniformBytes, uint32_t gx,
                  uint32_t gy, uint32_t gz) override {
        _inner->dispatch(kernel, readOnly, readWrite, uniforms, uniformBytes, gx, gy, gz);
        if (on()) {
            op(kDispatch);
            u32(kernel);
            for (const std::vector<ComputeBuffer> *list : {&readOnly, &readWrite}) {
                u32(uint32_t(list->size()));
                for (ComputeBuffer b : *list)
                    u32(b);
            }
            u32(uniforms ? uniformBytes : 0);
            if (uniforms)
                bytes(uniforms, uniformBytes);
            u32(gx);
            u32(gy);
            u32(gz);
        }
    }

    Error download(ComputeBuffer buffer, uint32_t offset, void *out, uint32_t size) override {
        Error e = _inner->download(buffer, offset, out, size);
        if (on()) {
            op(kDownload);
            u32(buffer);
            u32(offset);
            u32(size);
            u64(e ? 0 : checksum(out, size));
            if (_written >= _maxBytes)
                stop();
        }
        return e;
    }

    void flush() override {
        _inner->flush();
        if (on())
            op(kFlush);
    }

    void timeWork(bool timing) override { _inner->timeWork(timing); }
    ComputeTimes times() const override { return _inner->times(); }

private:
    bool on() const { return _file.is_open(); }
    void stop() {
        if (!on())
            return;
        op(kEnd);
        _file.close();
    }
    void bytes(const void *data, size_t n) {
        if (n)
            _file.write(static_cast<const char *>(data), std::streamsize(n));
        _written += n;
    }
    void u8(uint8_t v) { bytes(&v, 1); }
    void op(Op o) { u8(o); }
    void u32(uint32_t v) {
        const uint8_t b[4] = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)};
        bytes(b, 4);
    }
    void u64(uint64_t v) {
        u32(uint32_t(v));
        u32(uint32_t(v >> 32));
    }

    std::unique_ptr<Compute> _inner;
    std::ofstream _file;
    uint64_t _maxBytes;
    uint64_t _written = 0;
};

// Reads a recording, failing from the first short read on.
class Reader {
public:
    explicit Reader(std::ifstream &in) : _in(in) {}
    bool ok() const { return _ok; }
    void read(void *to, size_t n) {
        if (_ok && n && !_in.read(static_cast<char *>(to), std::streamsize(n)))
            _ok = false;
    }
    uint8_t u8() {
        uint8_t v = 0;
        read(&v, 1);
        return v;
    }
    uint32_t u32() {
        uint8_t b[4] = {};
        read(b, 4);
        return uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24;
    }
    uint64_t u64() {
        const uint64_t low = u32();
        return low | uint64_t(u32()) << 32;
    }
    std::vector<uint8_t> block(uint32_t n) {
        std::vector<uint8_t> v(n);
        read(v.data(), n);
        return v;
    }

private:
    std::ifstream &_in;
    bool _ok = true;
};

} // namespace

std::unique_ptr<Compute> makeRecordingCompute(std::unique_ptr<Compute> inner, const std::filesystem::path &file,
                                              uint64_t maxBytes, std::string &error) {
    if (!inner) {
        error = "no GPU";
        return nullptr;
    }
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "cannot write " + file.string();
        return nullptr;
    }
    return std::make_unique<RecordingCompute>(std::move(inner), std::move(out), maxBytes);
}

Error replayCompute(const std::filesystem::path &file, Compute &device, Replay &out) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return Error::fail("cannot read " + file.string());
    char magic[sizeof kMagic] = {};
    in.read(magic, sizeof magic);
    if (!in || std::memcmp(magic, kMagic, sizeof magic) != 0)
        return Error::fail(file.string() + " isn't a recording of GPU work");
    Reader r(in);
    // The recording's buffer and kernel ids, and the replay's for them.
    std::unordered_map<uint32_t, ComputeBuffer> buffers;
    std::unordered_map<uint32_t, ComputeKernel> kernels;
    std::vector<uint8_t> scratch;
    out = {};
    device.timeWork(true);
    const auto start = std::chrono::steady_clock::now();
    for (;;) {
        const uint8_t o = r.u8();
        if (!r.ok())
            return Error::fail(file.string() + " ends early");
        if (o == kEnd)
            break;
        switch (o) {
        case kCreateBuffer: {
            const uint32_t bytes = r.u32();
            const uint32_t id = r.u32();
            ComputeBuffer b = 0;
            if (Error e = device.createBuffer(bytes, b))
                return e;
            buffers[id] = b;
            break;
        }
        case kDestroyBuffer: {
            const uint32_t id = r.u32();
            device.destroyBuffer(buffers[id]);
            buffers.erase(id);
            break;
        }
        case kCreateKernel: {
            const uint32_t id = r.u32();
            ComputeKernelCode code;
            code.readOnlyBuffers = r.u32();
            code.readWriteBuffers = r.u32();
            code.uniformBuffers = r.u32();
            code.threadsX = r.u32();
            code.threadsY = r.u32();
            code.threadsZ = r.u32();
            const std::vector<uint8_t> spirv = r.block(r.u32());
            std::vector<uint8_t> msl = r.block(r.u32());
            msl.push_back(0);
            code.spirv = spirv.data();
            code.spirvSize = spirv.size();
            code.msl = msl.size() > 1 ? reinterpret_cast<const char *>(msl.data()) : nullptr;
            ComputeKernel k = 0;
            if (Error e = device.createKernel(code, k))
                return e;
            kernels[id] = k;
            break;
        }
        case kUpload: {
            const uint32_t id = r.u32();
            const uint32_t offset = r.u32();
            const uint32_t bytes = r.u32();
            const bool replaceAll = r.u8() != 0;
            scratch.resize(bytes);
            r.read(scratch.data(), bytes);
            device.upload(buffers[id], offset, scratch.data(), bytes, replaceAll);
            ++out.uploads;
            out.bytesUploaded += bytes;
            break;
        }
        case kDispatch: {
            const uint32_t kernel = r.u32();
            std::vector<ComputeBuffer> lists[2];
            for (std::vector<ComputeBuffer> &list : lists) {
                list.resize(r.u32());
                for (ComputeBuffer &b : list)
                    b = buffers[r.u32()];
            }
            const std::vector<uint8_t> uniforms = r.block(r.u32());
            const uint32_t gx = r.u32();
            const uint32_t gy = r.u32();
            const uint32_t gz = r.u32();
            device.dispatch(kernels[kernel], lists[0], lists[1], uniforms.empty() ? nullptr : uniforms.data(),
                            uint32_t(uniforms.size()), gx, gy, gz);
            ++out.dispatches;
            break;
        }
        case kDownload: {
            const uint32_t id = r.u32();
            const uint32_t offset = r.u32();
            const uint32_t bytes = r.u32();
            const uint64_t sum = r.u64();
            scratch.resize(bytes);
            const ComputeTimes before = device.times();
            if (Error e = device.download(buffers[id], offset, scratch.data(), bytes))
                return e;
            const ComputeTimes after = device.times();
            out.work.push_back(double(after.work - before.work) / 1e6);
            out.copy.push_back(double(after.copy - before.copy) / 1e6);
            if (checksum(scratch.data(), bytes) != sum)
                ++out.mismatches;
            break;
        }
        case kFlush:
            device.flush();
            break;
        default:
            return Error::fail(file.string() + " has a record of an unknown kind");
        }
        if (!r.ok())
            return Error::fail(file.string() + " ends early");
    }
    out.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    for (auto &[id, b] : buffers)
        device.destroyBuffer(b);
    return {};
}

} // namespace reluva::gfx
