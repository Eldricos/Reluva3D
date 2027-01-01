// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/gpu_raster.h"

#include "common/maths.h"
#include "emulation/x86/directx/internal.h"
#include "emulation/x86/directx/shaders/dx_kernels.h"

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>

namespace reluva::x86::dx {

namespace {

// A state record's words (shaders/rasterize.comp has the same).
enum StateWord : uint32_t {
    kSZTest = 0,
    kSZWrite = 1,
    kSZFunc = 2,
    kSZMax = 3,
    kSZMask = 4,
    kSAlphaTest = 5,
    kSAlphaFunc = 6,
    kSAlphaRef = 7,
    kSBlend = 8,
    kSSrcBlend = 9,
    kSDestBlend = 10,
    kSFog = 11,
    kSFogTableMode = 12,
    kSFogStart = 13,
    kSFogEnd = 14,
    kSFogDensity = 15,
    kSFogByZ = 16,
    kSFogColor = 17,
    kSColorKey = 21,
    kSSpecular = 22,
    kSFlat = 23,
    kSFactor = 24,
    kSStages = 28,
    kSTarget = 29,
    kSBound = 30,
    kSStencil = 31,
    kSStencilMask = 32,
    kSStencilShift = 33,
    kSStencilFail = 34,
    kSStencilZFail = 35,
    kSStencilPass = 36,
    kSStencilFunc = 37,
    kSStencilRef = 38,
    kSStencilRead = 39,
    kSStencilWrite = 40,
    kSKeep = 41,
    kSValues = 42,
    kSBlendOp = 43,
    kSProgram = 44,
    kSCovers = 45, // whether its colour replaces what's there wherever its depth lets it be drawn
    kSStage = 46,
    kStageWords = 27,
    kStateWords = kSStage + 8 * kStageWords, // then a pixel shader's
};
// A triangle's words: these, its planes, each stage's sampler, and flat
// shaded its colours.
enum PrimWord : uint32_t {
    kPState = 0,
    kPY0 = 1,
    kPRows = 2,
    kPSpans = 3,
    kPKind = 4, // 0 a triangle; a clear: what it fills (1 the target, 2 depth); 4 a blit
    kPPlanes = 5,
    kSamplerWords = 5,
    // A clear's or a blit's.
    kPColor = 5,  // a blit's pixels, among the spans
    kPDepth = 6,  // whether a blit is keyed
    kPKeyLow = 7, // a depth clear's mask
    kPKeyHigh = 8,
    kPBlitWidth = 9,
};
constexpr uint32_t kTarget565 = 1;
constexpr uint32_t kTarget888 = 2;
constexpr int kTile = 16;

uint32_t bitsOf(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

// The kernel's uniform block (std140: words in fours).
struct Params {
    uint32_t width;
    uint32_t height;
    uint32_t tilesX;
    uint32_t activeCount;
    uint32_t pad0;
    uint32_t depthWidth;
    uint32_t depthHeight;
    uint32_t pad1;
    uint32_t tileOffsets;
    uint32_t tileList;
    uint32_t activeTiles;
    uint32_t pad2;
};

} // namespace

// Sets works up in the background, the first given first. The thread that
// gives them helps when it needs them done.
class GpuRaster::SetupThreads {
public:
    SetupThreads() {
        const int n = std::clamp(int(std::thread::hardware_concurrency()) - 1, 0, 7);
        for (int i = 0; i < n; ++i)
            _threads.emplace_back([this] { run(); });
    }
    ~SetupThreads() {
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            _quit = true;
        }
        _wake.notify_all();
        for (std::thread &t : _threads)
            t.join();
    }
    SetupThreads(const SetupThreads &) = delete;
    SetupThreads &operator=(const SetupThreads &) = delete;

    void push(Work &work) {
        bool wake = false;
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            _waiting.push_back({&work});
            ++_unfinished;
            _held += work.last - work.first;
            if (_sleeping && _held >= kWakeTriangles) {
                wake = true;
                _held = 0;
            }
        }
        if (wake)
            _wake.notify_all();
    }
    // Given together, for finish to follow at some point.
    void push(const std::vector<std::unique_ptr<Work>> &works) {
        const std::lock_guard<std::mutex> lock(_mutex);
        size_t words = 0;
        for (const auto &work : works) {
            _waiting.push_back({work.get()});
            words += work->words.size();
        }
        _unfinished += works.size();
        if (_sleeping && words >= kWakeWords)
            _wake.notify_all();
    }
    // Calls f with 0 to parts - 1, each on some thread; `f` has to last until finish.
    void share(int parts, const std::function<void(int)> &f) {
        const std::lock_guard<std::mutex> lock(_mutex);
        for (int i = 0; i < parts; ++i)
            _waiting.push_back({nullptr, &f, i});
        _unfinished += size_t(parts);
        if (_sleeping && parts > 1)
            _wake.notify_all();
    }
    void finish() {
        std::unique_lock<std::mutex> lock(_mutex);
        if (_sleeping && _held >= kWakeTriangles / 8)
            _wake.notify_all();
        _held = 0;
        while (!_waiting.empty())
            takeOne(lock);
        _done.wait(lock, [this] { return _unfinished == 0; });
    }

private:
    // Waking threads for each of many small draws takes longer than the draws do.
    static constexpr size_t kWakeTriangles = 2048;
    static constexpr size_t kWakeWords = size_t(1) << 17; // the same of copying them

    // A work to set up or to copy, or a part of what's shared.
    struct Item {
        Work *work = nullptr;
        const std::function<void(int)> *shared = nullptr;
        int part = 0;
    };

    void takeOne(std::unique_lock<std::mutex> &lock) {
        const Item item = _waiting.front();
        _waiting.pop_front();
        lock.unlock();
        if (item.shared)
            (*item.shared)(item.part);
        else if (item.work->wordsTo)
            copyToBatch(*item.work);
        else
            setUp(*item.work);
        lock.lock();
        if (--_unfinished == 0)
            _done.notify_all();
    }
    void run() {
        std::unique_lock<std::mutex> lock(_mutex);
        for (;;) {
            while (!_waiting.empty())
                takeOne(lock);
            if (_quit)
                return;
            ++_sleeping;
            _wake.wait(lock);
            --_sleeping;
        }
    }

    std::mutex _mutex;
    std::condition_variable _wake;
    std::condition_variable _done;
    std::deque<Item> _waiting;
    size_t _unfinished = 0;
    size_t _held = 0; // triangles given since the threads were last woken
    int _sleeping = 0;
    bool _quit = false;
    std::vector<std::thread> _threads;
};

GpuRaster::GpuRaster(std::unique_ptr<gfx::Compute> compute)
    : _gpu(std::move(compute)), _threads(std::make_unique<SetupThreads>()) {
}

std::unique_ptr<GpuRaster> GpuRaster::create(std::string &error) {
    std::unique_ptr<gfx::Compute> gpu = gfx::createCompute(error);
    if (!gpu)
        return nullptr;
    std::unique_ptr<GpuRaster> r(new GpuRaster(std::move(gpu)));
    gfx::ComputeKernelCode code;
    code.readOnlyBuffers = 2;
    code.readWriteBuffers = 2;
    code.uniformBuffers = 1;
    code.threadsX = kTile;
    code.threadsY = kTile;
    code.spirv = shaders::kRasterizeSpirv;
    code.spirvSize = sizeof shaders::kRasterizeSpirv;
    code.msl = shaders::kRasterizeMsl;
    Error e = r->_gpu->createKernel(code, r->_kernel);
    if (!e) {
        code.spirv = shaders::kRasterizeBeyond7Spirv;
        code.spirvSize = sizeof shaders::kRasterizeBeyond7Spirv;
        code.msl = shaders::kRasterizeBeyond7Msl;
        e = r->_gpu->createKernel(code, r->_beyond7Kernel);
    }
    if (e) {
        error = e.message;
        return nullptr;
    }
    return r;
}

bool GpuRaster::canDraw(const Draw &d) {
    using Target = Draw::PixelConfig::Target;
    if (!d.target || d.cfg.logicOp >= 0 || d.cfg.stipple ||
        (d.cfg.target != Target::kRgb565 && d.cfg.target != Target::kRgb888))
        return false;
    return (!d.cfg.zTest && !d.cfg.stencil) || d.cfg.zBytes == 2 || d.cfg.zBytes == 4;
}

bool GpuRaster::canClear(const Surface *target, const Surface *depth) {
    if (target) {
        const PixelFormat &f = target->d.format;
        const bool rgb565 = f.bits == 16 && f.r == 0xf800 && f.g == 0x07e0 && f.b == 0x001f;
        const bool rgb888 = f.bits == 32 && f.r == 0xff0000 && f.g == 0xff00 && f.b == 0xff;
        if ((f.flags & (kPfPaletteIndexed8 | kPfAlphaPixels)) || (!rgb565 && !rgb888))
            return false;
    }
    return !depth || depth->d.format.bytes() == 2 || depth->d.format.bytes() == 4;
}

GpuRaster::~GpuRaster() {
    sync(); // what was drawn here, into the surfaces still there
}

GpuRaster::Resident *GpuRaster::resident(const std::shared_ptr<Surface> &s) {
    uint8_t *at = s->s->cpu.pixels() + s->d.memory;
    for (auto it = _resident.begin(); it != _resident.end(); ++it) {
        Resident &r = **it;
        auto alive = r.surface.lock();
        const bool fits =
            r.width == s->d.width && r.height == s->d.height && r.pitch == s->d.pitch && r.bytes == s->d.format.bytes();
        const bool idle = r.drawnBottom < r.drawnTop && !(pending() && (&r == _target || &r == _depth));
        // Another's memory until a flip, with nothing drawn since: kept with
        // the memory, as send finds what differs.
        if (r.at == at && fits && (alive == s || (alive && idle))) {
            r.surface = s;
            return &r;
        }
        // Gone, or its memory somewhere else now (a mode) or another's:
        // forgotten, what the GPU drew there brought back first if the
        // memory is still its.
        const bool flipped = alive == s && r.at != at && fits && idle;
        if (!alive || (alive == s && !flipped) || r.at == at) {
            if (&r == _target || &r == _depth)
                flush();
            if (alive)
                bringBack(r);
            finishReading(r);
            _gpu->destroyBuffer(r.buffer);
            if (&r == _target)
                _target = nullptr;
            if (&r == _depth)
                _depth = nullptr;
            _resident.erase(it);
            return resident(s);
        }
    }
    auto r = std::make_unique<Resident>();
    r->surface = s;
    r->at = at;
    r->width = s->d.width, r->height = s->d.height, r->pitch = s->d.pitch;
    r->bytes = s->d.format.bytes();
    _resident.push_back(std::move(r));
    return _resident.back().get();
}

void GpuRaster::use(Resident *target, Resident *depth) {
    if (pending() && (target != _target || depth != _depth))
        flush();
    _target = target;
    _depth = depth;
}

// The surface's copy on the GPU made, or the rows the program changed since
// they last agreed sent to it.
Error GpuRaster::send(Resident &r) {
    finishReading(r);
    const size_t rowWords = size_t(r.width);
    std::vector<uint32_t> wide(r.bytes == 2 ? rowWords : 0);
    // A row as the GPU has it, a word a pixel.
    const auto rowOf = [&](int y) -> const uint8_t * {
        const uint8_t *row = r.at + uint32_t(y * r.pitch);
        if (r.bytes != 2)
            return row;
        for (size_t x = 0; x < rowWords; ++x)
            wide[x] = uint32_t(row[2 * x]) | uint32_t(row[2 * x + 1]) << 8;
        return reinterpret_cast<const uint8_t *>(wide.data());
    };
    const auto keep = [&](int y, const uint8_t *row) {
        std::memcpy(r.shadow.data() + size_t(y) * rowWords, row, rowWords * 4);
    };
    if (!r.sent) {
        const size_t words = rowWords * size_t(r.height);
        if (Error e = _gpu->createBuffer(uint32_t(std::max<size_t>(words, 1) * 4), r.buffer))
            return e;
        r.shadow.resize(words);
        for (int y = 0; y < r.height; ++y)
            keep(y, rowOf(y));
        _gpu->upload(r.buffer, 0, r.shadow.data(), uint32_t(words * 4), true);
        r.sent = true;
        return Error::success();
    }
    // Rows that differ, in runs.
    int from = -1;
    for (int y = 0; y <= r.height; ++y) {
        bool differs = false;
        if (y < r.height) {
            const uint8_t *row = rowOf(y);
            differs = std::memcmp(row, r.shadow.data() + size_t(y) * rowWords, rowWords * 4) != 0;
            if (differs)
                keep(y, row);
        }
        if (differs && from < 0)
            from = y;
        if (!differs && from >= 0) {
            const size_t at = size_t(from) * rowWords;
            _gpu->upload(r.buffer, uint32_t(at * 4), r.shadow.data() + at, uint32_t(size_t(y - from) * rowWords * 4));
            from = -1;
        }
    }
    return Error::success();
}

// The rows the GPU drew, back into the surface's memory (if it's still the
// surface's).
void GpuRaster::bringBack(Resident &r) {
    startReading(r);
    finishReading(r);
}

void GpuRaster::startReading(Resident &r) {
    if (r.drawnBottom < r.drawnTop)
        return;
    finishReading(r);
    r.readingTop = r.drawnTop;
    r.readingRows = r.drawnBottom - r.drawnTop + 1;
    r.drawnTop = 0;
    r.drawnBottom = -1;
    const uint32_t rowBytes = uint32_t(r.width) * 4;
    if (Error e = _gpu->startDownload(r.buffer, uint32_t(r.readingTop) * rowBytes, uint32_t(r.readingRows) * rowBytes,
                                      r.reading)) {
        r.reading = 0;
        keepFailure(e);
    }
}

void GpuRaster::finishReading(Resident &r) {
    if (!r.reading)
        return;
    const int top = r.readingTop;
    const int rows = r.readingRows;
    const size_t rowWords = size_t(r.width);
    if (Error e = _gpu->finishDownload(std::exchange(r.reading, 0), r.shadow.data() + size_t(top) * rowWords))
        return keepFailure(e);
    const auto s = r.surface.lock();
    if (!s || s->s->cpu.pixels() + s->d.memory != r.at)
        return;
    for (int y = top; y < top + rows; ++y) {
        uint8_t *row = r.at + uint32_t(y * r.pitch);
        const uint32_t *w = r.shadow.data() + size_t(y) * rowWords;
        if (r.bytes == 2)
            for (int x = 0; x < r.width; ++x) {
                row[2 * x] = uint8_t(w[x]);
                row[2 * x + 1] = uint8_t(w[x] >> 8);
            }
        else
            std::memcpy(row, w, rowWords * 4);
    }
}

void GpuRaster::keepFailure(const Error &e) {
    if (!_failure)
        _failure = e;
}

GpuRaster::Resident *GpuRaster::find(const Surface *s) {
    if (!s)
        return nullptr;
    const uint8_t *at = s->s->cpu.bytes() + s->d.memory;
    for (auto &r : _resident)
        if (r->at == at && r->surface.lock().get() == s)
            return r.get();
    return nullptr;
}

void GpuRaster::sync(const Surface *s) {
    Resident *r = find(s);
    if (!r)
        return;
    if (r == _target || r == _depth)
        flush();
    bringBack(*r);
}

void GpuRaster::startSync(const Surface &s) {
    Resident *r = find(&s);
    if (!r)
        return;
    if (r == _target || r == _depth)
        flush();
    startReading(*r);
}

void GpuRaster::flipped(const std::vector<Surface *> &chain) {
    for (auto &r : _resident)
        for (Surface *s : chain)
            if (r->at == s->s->cpu.pixels() + s->d.memory)
                r->surface = std::static_pointer_cast<Surface>(s->shared_from_this());
}

bool GpuRaster::fill(const Surface &s, const Rect &to, uint32_t value) {
    Resident *r = find(&s);
    if (!r || _failure)
        return false;
    // A depth buffer is filled in the batch of the target it was drawn
    // with; a target in its own, with its depth buffer.
    const bool depth = r == _depth && r != _target;
    if (depth && !_target)
        return false;
    if (depth)
        use(_target, _depth);
    else
        use(r, r == _target ? _depth : nullptr);
    const int x0 = std::max(to.left, 0);
    const int y0 = std::max(to.top, 0);
    const int x1 = std::min(to.right, std::min(r->width, _target->width)) - 1;
    const int y1 = std::min(to.bottom, std::min(r->height, _target->height)) - 1;
    if (x0 > x1 || y0 > y1)
        return true;
    addRectangle(x0, y0, x1, y1, {depth ? 2u : 1u, value, value, 0xffffffffu});
    return true;
}

GpuRaster::Work &GpuRaster::newWork() {
    if (_spare.empty()) {
        _works.push_back(std::make_unique<Work>());
    } else {
        _works.push_back(std::move(_spare.back()));
        _spare.pop_back();
    }
    return *_works.back();
}

GpuRaster::Work &GpuRaster::addRectangle(int x0, int y0, int x1, int y1, std::initializer_list<uint32_t> words) {
    Work &work = newWork();
    work.prims.push_back({0, {x0, y0, x1, y1}});
    work.words = {0, uint32_t(y0), uint32_t(y1 - y0 + 1), 0};
    work.words.insert(work.words.end(), words);
    work.spans.assign(size_t(y1 - y0 + 1), uint32_t(x0) | uint32_t(x1) << 16);
    return work;
}

bool GpuRaster::blit(const Surface &dst, const Surface &src, const Rect &from, const Rect &to, bool keyed,
                     uint32_t keyLow, uint32_t keyHigh) {
    Resident *t = find(&dst);
    if (!t || &dst == &src || src.d.format != dst.d.format || from.width() != to.width() ||
        from.height() != to.height() || (dst.d.format.flags & kPfPaletteIndexed8))
        return false;
    sync(&src); // what the GPU drew there, if anything
    if (_failure)
        return false;
    use(t, t == _target ? _depth : nullptr);
    // Clipped to both surfaces.
    const int dx = from.left - to.left;
    const int dy = from.top - to.top;
    const int x0 = std::max({to.left, 0, -dx});
    const int x1 = std::min({to.right, dst.d.width, src.d.width - dx}) - 1;
    const int y0 = std::max({to.top, 0, -dy});
    const int y1 = std::min({to.bottom, dst.d.height, src.d.height - dy}) - 1;
    if (x0 > x1 || y0 > y1)
        return true;
    Work &work = addRectangle(x0, y0, x1, y1,
                              {4, uint32_t(y1 - y0 + 1), uint32_t(keyed), keyLow, keyHigh, uint32_t(x1 - x0 + 1)});
    const uint8_t *mem = src.s->cpu.bytes() + src.d.memory;
    const uint32_t bytes = src.d.format.bytes();
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            uint32_t v = 0;
            std::memcpy(&v, mem + uint32_t((y + dy) * src.d.pitch) + uint32_t(x + dx) * bytes, bytes);
            work.spans.push_back(v); // its pixels, after its spans
        }
    return true;
}

void GpuRaster::sync() {
    flush();
    for (auto &r : _resident)
        bringBack(*r);
}

bool GpuRaster::clear(const std::shared_ptr<Surface> &target, const std::shared_ptr<Surface> &depth,
                      const std::vector<Rect> &areas, uint32_t color, uint32_t depthValue, uint32_t depthMask) {
    Resident *t = target ? resident(target) : nullptr;
    Resident *z = depth ? resident(depth) : nullptr;
    // A batch draws into a target: a depth buffer alone is cleared in its
    // own batch's, if it's the one waiting, else with no target drawn.
    if (!t && z == _depth && _target)
        t = _target;
    if (!t)
        return false;
    use(t, z ? z : (t == _target ? _depth : nullptr));
    for (const Rect &a : areas) {
        const int x0 = std::max(a.left, 0);
        const int y0 = std::max(a.top, 0);
        const int x1 = std::min(a.right, t->width) - 1;
        const int y1 = std::min(a.bottom, t->height) - 1;
        if (x0 > x1 || y0 > y1)
            continue;
        addRectangle(x0, y0, x1, y1, {(target ? 1u : 0u) | (depth ? 2u : 0u), color, depthValue, depthMask});
    }
    return true;
}

Error GpuRaster::ensureBuffer(gfx::ComputeBuffer &buffer, uint32_t &capacity, uint32_t bytes) {
    if (buffer && bytes <= capacity)
        return Error::success();
    if (buffer)
        _gpu->destroyBuffer(buffer);
    buffer = 0;
    capacity = std::max<uint32_t>(bytes, 4096);
    capacity += capacity / 2;
    return _gpu->createBuffer(capacity, buffer);
}

std::shared_ptr<const GpuRaster::TextureSlot> GpuRaster::textureSlot(const DecodedTexture &t) {
    std::shared_ptr<const TextureSlot> &kept = _textures[&t];
    if (kept && kept->versions == t.versions && kept->levels.size() == t.levels.size() / t.faces)
        return kept;
    // New, or decoded again: its levels added at the end (flush starts
    // texture memory again once it's large).
    auto slot = std::make_shared<TextureSlot>();
    slot->versions = t.versions;
    const size_t levels = t.levels.size() / t.faces;
    const size_t start = _texWords.size();
    for (size_t i = 0; i < t.levels.size(); ++i) {
        const DecodedTexture::Level &l = t.levels[i];
        if (i == levels)
            slot->faceWords = uint32_t(_texWords.size() - start);
        const uint32_t base = uint32_t(_texWords.size());
        _texWords.insert(_texWords.end(), l.argb.begin(), l.argb.end());
        const uint32_t keyBase = uint32_t(_texWords.size());
        _texWords.resize(_texWords.size() + (l.argb.size() + 31) / 32, 0);
        for (size_t k = 0; k < l.keyed.size(); ++k)
            if (l.keyed[k])
                _texWords[keyBase + k / 32] |= 1u << (k % 32);
        if (i < levels)
            slot->levels.push_back({base, keyBase, uint32_t(l.width), uint32_t(l.height)});
    }
    kept = std::move(slot);
    return kept;
}

uint32_t GpuRaster::stateRecord(const Source &source) {
    const Draw &d = source.draw;
    const Draw::PixelConfig &c = d.cfg;
    std::vector<uint32_t> w(kStateWords, 0);
    w[kSZTest] = c.zTest;
    w[kSZWrite] = c.zWrite;
    w[kSZFunc] = c.zFunc;
    w[kSZMax] = bitsOf(float(c.zMax));
    w[kSZMask] = c.zMask;
    w[kSAlphaTest] = c.alphaTest;
    w[kSAlphaFunc] = c.alphaFunc;
    w[kSAlphaRef] = bitsOf(c.alphaRef);
    w[kSBlend] = c.blend;
    w[kSSrcBlend] = c.srcBlend;
    w[kSDestBlend] = c.destBlend;
    w[kSFog] = c.fog;
    w[kSFogTableMode] = c.fogTableMode;
    w[kSFogStart] = bitsOf(c.fogStart);
    w[kSFogEnd] = bitsOf(c.fogEnd);
    w[kSFogDensity] = bitsOf(c.fogDensity);
    w[kSFogByZ] = c.fogByZ;
    const float fog[4] = {c.fogColor.r, c.fogColor.g, c.fogColor.b, c.fogColor.a};
    const float factor[4] = {c.factor.r, c.factor.g, c.factor.b, c.factor.a};
    for (int i = 0; i < 4; ++i) {
        w[kSFogColor + uint32_t(i)] = bitsOf(fog[i]);
        w[kSFactor + uint32_t(i)] = bitsOf(factor[i]);
    }
    w[kSColorKey] = c.colorKey;
    w[kSSpecular] = c.specular;
    w[kSFlat] = c.flat;
    w[kSStages] = uint32_t(d.stages);
    w[kSTarget] = c.target == Draw::PixelConfig::Target::kRgb565 ? kTarget565 : kTarget888;
    w[kSStencil] = c.stencil;
    w[kSStencilMask] = c.stencilMask;
    w[kSStencilShift] = c.stencilShift;
    w[kSStencilFail] = c.stencilFail;
    w[kSStencilZFail] = c.stencilZFail;
    w[kSStencilPass] = c.stencilPass;
    w[kSStencilFunc] = c.stencilFunc;
    w[kSStencilRef] = c.stencilRef;
    w[kSStencilRead] = c.stencilRead;
    w[kSStencilWrite] = c.stencilWrite;
    w[kSKeep] = c.keep;
    w[kSValues] = uint32_t(10 + 2 * d.pairs());
    w[kSBlendOp] = c.blendOp;
    w[kSCovers] = !c.blend && !c.alphaTest && !c.colorKey && !c.keep && !d.program;
    for (int st = 0; st < d.stages; ++st) {
        const TextureSlot *slot = source.slots[size_t(st)].get();
        if (slot)
            w[kSBound] |= 1u << st;
        const Draw::StageConfig &sc = c.stage[st];
        const uint32_t words[kStageWords] = {sc.colorOp,
                                             sc.colorArg1,
                                             sc.colorArg2,
                                             sc.alphaOp,
                                             sc.alphaArg1,
                                             sc.alphaArg2,
                                             sc.addressU,
                                             sc.addressV,
                                             sc.border,
                                             bitsOf(sc.bump[0]),
                                             bitsOf(sc.bump[1]),
                                             bitsOf(sc.bump[2]),
                                             bitsOf(sc.bump[3]),
                                             bitsOf(sc.luminanceScale),
                                             bitsOf(sc.luminanceOffset),
                                             sc.colorArg0,
                                             sc.alphaArg0,
                                             bitsOf(sc.constant.r),
                                             bitsOf(sc.constant.g),
                                             bitsOf(sc.constant.b),
                                             bitsOf(sc.constant.a),
                                             bitsOf(sc.colorScale),
                                             bitsOf(sc.alphaScale),
                                             sc.toTemp,
                                             sc.third ? uint32_t(sc.third + 2) : 0,
                                             slot ? slot->faceWords : 0,
                                             d.bound[st] ? d.bound[st]->signedChannels : 0};
        std::copy(std::begin(words), std::end(words), w.begin() + kSStage + st * kStageWords);
    }
    if (d.program) {
        w[kSProgram] = kStateWords;
        d.program->shader->encode(*d.program, w);
    }
    if (!_states.empty() && w == _lastState)
        return _lastStateAt;
    _lastStateAt = uint32_t(_states.size());
    _states.insert(_states.end(), w.begin(), w.end());
    _lastState = std::move(w);
    return _lastStateAt;
}

void GpuRaster::add(const Draw &d, std::vector<std::array<ClipVertex, 3>> triangles) {
    const size_t count = triangles.size();
    Source source;
    source.triangles = std::move(triangles);
    add(d, std::move(source), count);
}

void GpuRaster::add(const Draw &d, std::shared_ptr<Primitives> primitives) {
    const size_t count = primitives->count();
    Source source;
    source.primitives = std::move(primitives);
    add(d, std::move(source), count);
}

void GpuRaster::add(const Draw &d, Source source, size_t count) {
    if (!count)
        return;
    Resident *target = resident(d.target);
    Resident *depth = (d.cfg.zTest || d.cfg.stencil) && d.depth ? resident(d.depth) : nullptr;
    // Draws without depth go into the batch of the target's depth buffer as
    // well, rather than starting another.
    use(target, depth ? depth : (target == _target ? _depth : nullptr));
    source.draw = d;
    source.draw.target = source.draw.depth = nullptr;
    source.draw.palette = nullptr;
    source.draw.nearest = nullptr;
    source.draw.held.clear();
    for (int st = 0; st < d.stages; ++st)
        if (const DecodedTexture *t = d.bound[st]; t && !t->levels.empty())
            source.slots[size_t(st)] = textureSlot(*t);
    source.state = stateRecord(source);
    const auto shared = std::make_shared<const Source>(std::move(source));
    constexpr size_t kMostTogether = 512;
    for (size_t first = 0; first < count; first += kMostTogether) {
        Work &work = newWork();
        work.source = shared;
        work.first = first;
        work.last = std::min(count, first + kMostTogether);
        work.beyond7 = d.cfg.beyond7;
        _threads->push(work);
    }
}

void GpuRaster::setUp(Work &work) {
    const Source &source = *work.source;
    if (source.primitives)
        source.primitives->each(
            work.first, work.last,
            [&work](const ClipVertex &a, const ClipVertex &b, const ClipVertex &c) { setUpTriangle(work, a, b, c); });
    else
        for (size_t i = work.first; i < work.last; ++i)
            setUpTriangle(work, source.triangles[i][0], source.triangles[i][1], source.triangles[i][2]);
}

void GpuRaster::copyToBatch(Work &work) {
    for (const Prim &p : work.prims) {
        uint32_t *w = work.words.data() + p.at;
        w[kPSpans] += work.spansFrom;
        if (w[kPKind] & 4)
            w[kPColor] += work.spansFrom;
    }
    std::copy(work.words.begin(), work.words.end(), work.wordsTo);
    std::copy(work.spans.begin(), work.spans.end(), work.spansTo);
}

// As Draw::rasterize sets a triangle up: its bounds, its edges (in
// doubles), the span of pixels inside on each row, its values' planes, and
// each stage's mip level.
void GpuRaster::setUpTriangle(Work &work, const ClipVertex &a, const ClipVertex &b, const ClipVertex &c) {
    const Source &source = *work.source;
    const Draw &d = source.draw;
    const Viewport &vp = d.viewport;
    const int left = std::max(vp.x, 0);
    const int top = std::max(vp.y, 0);
    const int right = std::min(vp.x + vp.width, d.cfg.targetWidth);
    const int bottom = std::min(vp.y + vp.height, d.cfg.targetHeight);
    const int x0 = std::max(left, ceilOf(std::min({a.x, b.x, c.x})));
    const int x1 = std::min(right - 1, floorOf(std::max({a.x, b.x, c.x})));
    const int y0 = std::max(top, ceilOf(std::min({a.y, b.y, c.y})));
    const int y1 = std::min(bottom - 1, floorOf(std::max({a.y, b.y, c.y})));
    if (x0 > x1 || y0 > y1)
        return;
    double area = double(b.x - a.x) * (c.y - a.y) - double(c.x - a.x) * (b.y - a.y);
    if (area == 0)
        return;
    const ClipVertex *v[3] = {&a, &b, &c};
    const double sign = area > 0 ? 1 : -1;
    area *= sign;
    struct Edge {
        double a;
        double b;
        double c;
        bool topLeft;
    } e[3];
    for (int i = 0; i < 3; ++i) {
        const ClipVertex &p = *v[(i + 1) % 3];
        const ClipVertex &q = *v[(i + 2) % 3];
        e[i].a = sign * (p.y - q.y);
        e[i].b = sign * (q.x - p.x);
        e[i].c = sign * (double(p.x) * q.y - double(q.x) * p.y);
        e[i].topLeft = e[i].a > 0 || (e[i].a == 0 && e[i].b > 0);
    }
    // Each row's pixels inside, as the software one finds them.
    const uint32_t spansAt = uint32_t(work.spans.size());
    bool any = false;
    for (int y = y0; y <= y1; ++y) {
        int first = x0;
        int last = x1;
        bool empty = false;
        for (const Edge &ed : e) {
            const double rest = ed.b * y + ed.c;
            if (ed.a > 0)
                first = std::max(first, floorOf(std::clamp(-rest / ed.a, x0 - 1.0, x1 + 3.0)) - 1);
            else if (ed.a < 0)
                last = std::min(last, ceilOf(std::clamp(-rest / ed.a, x0 - 3.0, x1 + 1.0)) + 1);
            else if (rest < 0 || (rest == 0 && !ed.topLeft))
                empty = true;
        }
        uint32_t span = 1; // none: from 1 to 0
        if (!empty && first <= last) {
            auto inside = [&](int x) {
                for (const Edge &ed : e) {
                    const double w = ed.a * x + ed.b * y + ed.c;
                    if (!(w > 0 || (w == 0 && ed.topLeft)))
                        return false;
                }
                return true;
            };
            while (first <= last && !inside(first))
                ++first;
            while (last >= first && !inside(last))
                --last;
            if (first <= last) {
                span = uint32_t(first) | uint32_t(last) << 16;
                any = true;
            }
        }
        work.spans.push_back(span);
    }
    if (!any) {
        work.spans.resize(spansAt);
        return;
    }
    const int stages = d.stages;
    const int count = 8 + 2 * d.pairs();
    const uint32_t at = uint32_t(work.words.size());
    work.prims.push_back({at, {x0, y0, x1, y1}});
    work.words.resize(at + kPPlanes + size_t(3 * (2 + count)) + size_t(stages) * kSamplerWords + (d.cfg.flat ? 8 : 0));
    uint32_t *w = work.words.data() + at;
    w[kPState] = source.state;
    w[kPY0] = uint32_t(y0);
    w[kPRows] = uint32_t(y1 - y0 + 1);
    w[kPSpans] = spansAt;
    w[kPKind] = 0;
    w += kPPlanes;
    // z, 1/w and the attributes divided by w, as planes: f = fx x + fy y + f0.
    float values[3][2 + kAttributes];
    for (int i = 0; i < 3; ++i) {
        values[i][0] = v[i]->z;
        values[i][1] = v[i]->w;
        float attributes[kAttributes];
        Draw::attributesOf(*v[i], attributes);
        for (int k = 0; k < count; ++k)
            values[i][2 + k] = attributes[k] * v[i]->w;
    }
    for (int k = 0; k < 2 + count; ++k, w += 3) {
        const double p = values[0][k];
        const double q = values[1][k];
        const double r = values[2][k];
        w[0] = bitsOf(float((e[0].a * p + e[1].a * q + e[2].a * r) / area));
        w[1] = bitsOf(float((e[0].b * p + e[1].b * q + e[2].b * r) / area));
        w[2] = bitsOf(float((e[0].c * p + e[1].c * q + e[2].c * r) / area));
    }
    for (int st = 0; st < stages; ++st, w += kSamplerWords) {
        const TextureSlot *slot = source.slots[size_t(st)].get();
        if (!slot)
            continue; // width 0: no texture
        const Draw::StageConfig &sc = d.cfg.stage[st];
        const float lod =
            d.lodOf(st, int(slot->levels[0][2]), int(slot->levels[0][3]), slot->faceWords != 0, a, b, c, area);
        size_t level = 0;
        if (sc.mipFilter >= 2 && lod > 0)
            level = std::min(slot->levels.size() - 1, size_t(sc.mipFilter == 3 ? std::lround(lod) : int(lod)));
        std::copy(slot->levels[level].begin(), slot->levels[level].end(), w);
        w[4] = (lod > 0 ? sc.minFilter : sc.magFilter) >= 2;
    }
    if (d.cfg.flat)
        for (int k = 0; k < 8; ++k)
            w[k] = bitsOf(values[0][2 + k] / a.w); // the first vertex's colours
}

void GpuRaster::flush() {
    if (!pending())
        return;
    _threads->finish();
    Resident &target = *_target;
    const uint32_t width = uint32_t(target.width);
    const uint32_t height = uint32_t(target.height);
    const uint32_t tilesX = (width + kTile - 1) / kTile;
    const uint32_t tilesY = (height + kTile - 1) / kTile;
    const uint32_t tiles = tilesX * tilesY;
    size_t words = 0;
    size_t spans = 0;
    size_t prims = 0;
    for (const auto &work : _works) {
        words += work->words.size();
        spans += work->spans.size();
        prims += work->prims.size();
    }
    // Binned by several threads, each some of the works one after another:
    // how many it has for each tile, then, once all are known, each where its
    // own go in the tiles' lists.
    struct Part {
        size_t first = 0; // among the works
        size_t last = 0;
        int top = 0;
        int bottom = -1;
        std::vector<uint32_t> tiles; // how many; then where its next goes
        std::vector<uint8_t> beyond; // whether any needs the larger kernel
    };
    constexpr size_t kPrimsEach = 4096;
    constexpr size_t kMostParts = 8;
    std::vector<Part> parts(std::clamp<size_t>(prims / kPrimsEach, 1, kMostParts));
    for (size_t i = 0, at = 0, before = 0; i < parts.size(); ++i) {
        parts[i].first = at;
        for (; at < _works.size() && (i + 1 == parts.size() || before < prims * (i + 1) / parts.size()); ++at)
            before += _works[at]->prims.size();
        parts[i].last = at;
    }
    const auto eachTile = [tilesX](const Prim &p, const auto &f) {
        for (int ty = p.bounds[1] / kTile; ty <= p.bounds[3] / kTile; ++ty)
            for (int tx = p.bounds[0] / kTile; tx <= p.bounds[2] / kTile; ++tx)
                f(size_t(ty) * tilesX + size_t(tx));
    };
    const std::function<void(int)> count = [&](int i) {
        Part &part = parts[size_t(i)];
        part.tiles.assign(tiles, 0);
        part.beyond.assign(tiles, 0);
        int top = int(height);
        int bottom = -1;
        for (size_t at = part.first; at < part.last; ++at)
            for (const Prim &p : _works[at]->prims) {
                top = std::min(top, p.bounds[1]);
                bottom = std::max(bottom, p.bounds[3]);
                eachTile(p, [&](size_t t) {
                    ++part.tiles[t];
                    part.beyond[t] |= uint8_t(_works[at]->beyond7);
                });
            }
        part.top = top, part.bottom = bottom;
    };
    _threads->share(int(parts.size()), count);
    _threads->finish();
    std::vector<uint32_t> offsets(size_t(tiles) + 1, 0);
    std::vector<uint8_t> beyond(size_t(tiles), 0);
    int top = int(height);
    int bottom = -1;
    for (const Part &part : parts) {
        top = std::min(top, part.top);
        bottom = std::max(bottom, part.bottom);
    }
    for (uint32_t t = 0, at = 0; t < tiles; ++t) {
        for (Part &part : parts) {
            beyond[t] |= part.beyond[t];
            at += std::exchange(part.tiles[t], at);
        }
        offsets[t + 1] = at;
    }
    // The batch: states, triangles, spans, tile offsets, tile lists, active
    // tiles. The first three are written where the GPU takes them from, once
    // and in order, as that's slow to read or to go about in.
    const size_t primsBase = _states.size();
    const size_t spansBase = primsBase + words;
    const size_t offsetsBase = spansBase + spans;
    const size_t listBase = offsetsBase + tiles + 1;
    const size_t activeBase = listBase + 2 * size_t(offsets[tiles]);
    _binned.resize(activeBase + tiles - offsetsBase);
    uint32_t *const binned = _binned.data() - offsetsBase;
    std::copy(offsets.begin(), offsets.end(), binned + offsetsBase);
    // The tiles for each kernel, those without the larger one first.
    uint32_t active = 0;
    uint32_t plain = 0;
    for (const uint8_t which : {uint8_t(0), uint8_t(1)}) {
        for (uint32_t t = 0; t < tiles; ++t)
            if (offsets[t + 1] > offsets[t] && beyond[t] == which)
                binned[activeBase + active++] = t;
        if (!which)
            plain = active;
    }
    const uint32_t batchWords = uint32_t(activeBase + active);
    Error e = ensureBuffer(_batchBuffer, _batchCapacity, batchWords * 4);
    uint32_t *batch = e ? nullptr : static_cast<uint32_t *>(_gpu->startUpload(_batchBuffer, batchWords * 4));
    if (!batch && !e)
        e = Error::fail("No memory for what the GPU is to draw");
    if (batch)
        std::copy(_states.begin(), _states.end(), batch);
    size_t wordsAt = primsBase;
    size_t spansAt = spansBase;
    for (const auto &work : _works) {
        work->wordsTo = batch ? batch + wordsAt : nullptr;
        work->spansTo = batch ? batch + spansAt : nullptr;
        work->spansFrom = uint32_t(spansAt);
        work->wordsFrom = uint32_t(wordsAt);
        wordsAt += work->words.size();
        spansAt += work->spans.size();
    }
    // Each list: a triangle, and the pixels of the tile it's within, x0, x1,
    // y0 and y1, four bits each.
    const std::function<void(int)> list = [&](int i) {
        Part &part = parts[size_t(i)];
        for (size_t k = part.first; k < part.last; ++k)
            for (const Prim &p : _works[k]->prims)
                eachTile(p, [&](size_t t) {
                    const int x = int(t % tilesX) * kTile;
                    const int y = int(t / tilesX) * kTile;
                    const auto in = [](int v, int from) { return uint32_t(std::clamp(v - from, 0, kTile - 1)); };
                    uint32_t *entry = binned + listBase + 2 * size_t(part.tiles[t]++);
                    entry[0] = _works[k]->wordsFrom + p.at;
                    entry[1] = in(p.bounds[0], x) | in(p.bounds[2], x) << 4 | in(p.bounds[1], y) << 8 |
                               in(p.bounds[3], y) << 12;
                });
    };
    if (batch) {
        _threads->share(int(parts.size()), list);
        _threads->push(_works);
        _threads->finish();
        std::copy(binned + offsetsBase, binned + batchWords, batch + offsetsBase);
    }
    if (batch)
        _gpu->finishUpload();
    Resident *depth = _depth;
    _states.clear();
    _lastState.clear();
    for (auto &work : _works) {
        work->source = nullptr;
        work->beyond7 = false;
        work->wordsTo = work->spansTo = nullptr;
        work->prims.clear();
        work->words.clear();
        work->spans.clear();
        _spare.push_back(std::move(work));
    }
    _works.clear();

    // The surfaces' copies up to date, texture memory (at least a word, all
    // of it again in a new buffer), then the run.
    if (!e)
        e = send(target);
    if (!e && depth)
        e = send(*depth);
    if (!e && !_noDepth)
        e = _gpu->createBuffer(4, _noDepth);
    if (_texWords.empty())
        _texWords.push_back(0);
    const gfx::ComputeBuffer oldTex = _texBuffer;
    if (!e)
        e = ensureBuffer(_texBuffer, _texCapacity, uint32_t(_texWords.size() * 4));
    if (_texBuffer != oldTex)
        _texUploaded = 0;
    if (e)
        return keepFailure(e);
    if (_texUploaded > _texWords.size())
        _texUploaded = 0;
    if (_texUploaded < _texWords.size()) {
        _gpu->upload(_texBuffer, _texUploaded * 4, _texWords.data() + _texUploaded,
                     uint32_t(_texWords.size() - _texUploaded) * 4);
        _texUploaded = uint32_t(_texWords.size());
    }
    Params p{};
    p.width = width, p.height = height, p.tilesX = tilesX;
    p.depthWidth = depth ? uint32_t(depth->width) : 0;
    p.depthHeight = depth ? uint32_t(depth->height) : 0;
    p.tileOffsets = uint32_t(offsetsBase), p.tileList = uint32_t(listBase);
    const auto dispatch = [&](gfx::ComputeKernel kernel, uint32_t from, uint32_t count) {
        p.activeTiles = uint32_t(activeBase) + from;
        p.activeCount = count;
        if (count)
            _gpu->dispatch(kernel, {_batchBuffer, _texBuffer}, {target.buffer, depth ? depth->buffer : _noDepth}, &p,
                           sizeof p, count);
    };
    dispatch(_kernel, 0, plain);
    dispatch(_beyond7Kernel, plain, active - plain);
    _gpu->flush();
    // What it drew, for sync to bring back.
    auto drawn = [&](Resident &r, int rowTop, int rowBottom) {
        rowBottom = std::min(rowBottom, r.height - 1);
        if (rowTop > rowBottom)
            return;
        r.drawnTop = r.drawnBottom < r.drawnTop ? rowTop : std::min(r.drawnTop, rowTop);
        r.drawnBottom = std::max(r.drawnBottom, rowBottom);
    };
    drawn(target, top, bottom);
    if (depth)
        drawn(*depth, top, bottom);
    // Texture memory starts again once it's large: what's in use is added
    // again as it's used.
    constexpr size_t kMostWords = size_t(64) << 20;
    if (_texWords.size() > kMostWords) {
        _texWords.clear();
        _texUploaded = 0;
        _textures.clear();
    }
}

} // namespace reluva::x86::dx

namespace reluva::x86 {

dx::GpuRaster *DirectX::State::gpuRaster() {
    if (!gpuTried) {
        gpuTried = true;
        std::string error;
        gpu = dx::GpuRaster::create(error);
        // Said in the program's output, so a player can tell which draws.
        if (process.output)
            process.output(gpu ? "Reluva: drawing 3D on the GPU (" + gpu->deviceName() + ")"
                               : "Reluva: no GPU to draw 3D on (" + error + "), so the processor draws it");
        if (!gpu)
            owner.drawThreads = DirectX::DrawThreads::kAuto;
    } else if (gpu && gpu->failure() && owner.drawThreads == DirectX::DrawThreads::kGpu) {
        gpu->sync(); // what can still be brought back, before the processor draws over it
        owner.drawThreads = DirectX::DrawThreads::kAuto;
        if (process.output)
            process.output("Reluva: the GPU stopped drawing (" + gpu->failure().message +
                           "), so the processor draws from here on");
    }
    return owner.drawThreads == DirectX::DrawThreads::kGpu ? gpu.get() : nullptr;
}

} // namespace reluva::x86
