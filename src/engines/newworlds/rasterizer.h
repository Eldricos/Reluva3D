// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <array>
#include <condition_variable>
#include <functional>
#include <cstddef>
#include <cstring>
#include <new>
#include <memory>
#include <mutex>
#include <thread>
#include <type_traits>
#include <vector>

namespace reluva::newworlds {

// A vertex after projection to the screen.
struct ScreenVertex {
    float x, y; // pixels; pixel centres are at +0.5
    float invZ; // 1 / view-space depth: larger is nearer
    float u, v; // texture coordinates
    float s = 1; // light level, interpolated for smooth shading
    float eu = 0, ev = 0; // environment-map coordinates, for shade(u, v, light, eu, ev, rgba)
    float t = 0;          // a tint's share, for shade(u, v, light, eu, ev, t, rgba)
};

// Threads that share out a triangle's rows: run(job) calls job(k) on each
// of the count() workers (k = 0 on the caller) and returns when all are
// done. Workers spin a little for the next job, then sleep.
class RowWorkers {
public:
    explicit RowWorkers(int count) : count_(std::max(1, count)) {
        for (int k = 1; k < count_; ++k)
            threads_.emplace_back([this, k] { loop(k); });
    }
    ~RowWorkers() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
            generation_.fetch_add(1);
        }
        wake_.notify_all();
        for (std::thread& t : threads_)
            t.join();
    }
    RowWorkers(const RowWorkers&) = delete;
    RowWorkers& operator=(const RowWorkers&) = delete;
    int count() const { return count_; }

    template <typename Job>
    void run(Job& job) {
        job_ = [](void* j, int k) { (*static_cast<Job*>(j))(k); };
        context_ = &job;
        remaining_.store(count_ - 1);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            generation_.fetch_add(1);
        }
        wake_.notify_all();
        job(0);
        while (remaining_.load() > 0)
            std::this_thread::yield();
    }

    // job(k) started on the workers but the caller (k = 1 ...); wait() for
    // them. The job must live till then.
    template <typename Job>
    void start(Job& job) {
        job_ = [](void* j, int k) { (*static_cast<Job*>(j))(k); };
        context_ = &job;
        remaining_.store(count_ - 1);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            generation_.fetch_add(1);
        }
        wake_.notify_all();
    }
    void wait() {
        while (remaining_.load() > 0)
            std::this_thread::yield();
    }

private:
    void loop(int k) {
        unsigned seen = 0;
        for (;;) {
            // A short spin (jobs come many to a frame), then a sleep.
            for (int i = 0; i < 4000 && generation_.load() == seen; ++i)
                std::this_thread::yield();
            if (generation_.load() == seen) {
                std::unique_lock<std::mutex> lock(mutex_);
                wake_.wait(lock, [&] { return generation_.load() != seen; });
            }
            seen = generation_.load();
            if (stop_)
                return;
            job_(context_, k);
            remaining_.fetch_sub(1);
        }
    }

    int count_;
    std::vector<std::thread> threads_;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::atomic<unsigned> generation_{0};
    std::atomic<int> remaining_{0};
    bool stop_ = false;
    void (*job_)(void*, int) = nullptr;
    void* context_ = nullptr;
};

// Software triangle rasteriser with a depth buffer, drawing into an RGBA32
// surface. A top-left fill rule draws each pixel of a shared edge once, and
// texture coordinates (and light levels) are interpolated with perspective
// correction.
class Rasterizer {
public:
    void begin(Surface& target) {
        flush();
        target_ = &target;
        depth_.assign(size_t(target.w) * size_t(target.h), 0.0f);
    }

    // Linear depth fog, as STNW.exe's renderer computes it per vertex
    // (exe-tables.md#fog): none nearer than `start`, rising to all fog
    // colour at `end`, where the far plane drops what's beyond. It's applied
    // to what a pixel's shade drew (one left as it was isn't fogged again).
    void setFog(float start, float end, const uint8_t (&rgb)[3]) {
        fogStart_ = start, fogEnd_ = end, fogScale_ = 1 / (end - start);
        std::copy(rgb, rgb + 3, fog_);
    }
    void clearFog() { fogEnd_ = 0; }
    // The depth buffer's 1/z at a pixel of the last frame (0: nothing there).
    float depthAt(int x, int y) const {
        if (!target_ || x < 0 || y < 0 || x >= target_->w || y >= target_->h ||
            depth_.size() != size_t(target_->w) * size_t(target_->h))
            return 0;
        return depth_[size_t(y) * size_t(target_->w) + size_t(x)];
    }
    // For a shade that blends a see-through texel over what's there: its
    // own colour's channel fogged as the pixel's depth has it (the game
    // fogs the fragment, not what lies behind it). A pixel whose shade
    // asked isn't fogged again after.
    float fogged(float value, int channel) {
        sourceFogged_ = true;
        return value + (float(fog_[channel]) - value) * pixelFog_;
    }
    // Nothing drawn further than z (0: no limit): the game's near pass
    // for decor, which its far pass draws as sprites beyond.
    void setDepthLimit(float z) { limit_ = z > 0 ? 1 / z : 0; }
    // Large triangles' rows shared among this many threads (1: none). The
    // picture is the same either way: each row is one thread's, and the
    // triangles are drawn in order. The shades must only read what they
    // share.
    void setThreads(int n) {
        if (n <= 1)
            workers_.reset();
        else if (!workers_ || workers_->count() != n)
            workers_ = std::make_shared<RowWorkers>(n);
    }

    // shade(u, v, rgba), shade(u, v, light, rgba) or shade(u, v, light, eu,
    // ev, rgba) (with the environment-map coordinates too) sets the pixel's colour
    // (4 bytes, R G B A; it may blend with what's there) and returns whether to
    // record its depth: false for a transparent or translucent texel, so it
    // doesn't hide faces drawn later.
    template <typename Shade>
    void drawTriangle(const ScreenVertex& a, const ScreenVertex& b, const ScreenVertex& c, Shade&& shade) {
        using S = std::decay_t<Shade>;
        if (deferred_ && workers_) {
            // Kept, with a copy of its shade and the state it came with,
            // for the workers drawing the frame's triangles as they come
            // (so the shade may only hold values, and pointers to what
            // outlives the frame).
            static_assert(std::is_trivially_copyable_v<S> && std::is_trivially_destructible_v<S>,
                          "a kept shade is copied as bytes");
            static_assert(sizeof(S) <= kShadeBytes && alignof(S) <= alignof(std::max_align_t), "a kept shade's room");
            if (count_ == kChunk * kChunks)
                flush(); // (full: drawn, and started again)
            Queued& q = slot(count_);
            q.v[0] = a, q.v[1] = b, q.v[2] = c;
            q.state = state();
            std::memcpy(static_cast<void*>(q.shade), static_cast<const void*>(&shade), sizeof(S));
            q.draw = [](Rasterizer& r, const Queued& k, int band, int bands) {
                const S& sh = *std::launder(reinterpret_cast<const S*>(k.shade));
                S copy = sh; // (its call operator may not be const)
                r.rasterRows(k.v[0], k.v[1], k.v[2], copy, k.state, band, bands);
            };
            published_.store(++count_, std::memory_order_release);
            return;
        }
        // A large triangle's rows in bands of 8, dealt round the workers.
        const State st = state();
        const float y0 = std::min({a.y, b.y, c.y}), y1 = std::max({a.y, b.y, c.y});
        const float x0 = std::min({a.x, b.x, c.x}), x1 = std::max({a.x, b.x, c.x});
        if (workers_ && (x1 - x0 + 1) * (y1 - y0 + 1) >= float(kParallelPixels) && y1 - y0 >= 16) {
            const int n = workers_->count();
            auto job = [&](int k) { rasterRows(a, b, c, shade, st, k, n); };
            workers_->run(job);
        } else {
            rasterRows(a, b, c, shade, st, 0, 1);
        }
    }

    // Triangles sent while deferred (with workers) are kept, and drawn by
    // flush(): each worker draws them all, in order, on its own rows (bands
    // of 8), so every pixel sees them in the order they came, as drawn at
    // once. Drawing on the target or changing its depth (begin) waits for
    // a flush.
    void setDeferred(bool on) {
        if (on == deferred_)
            return;
        if (!on)
            drain();
        deferred_ = on;
        if (on && workers_)
            startConsumers();
    }
    // Everything sent so far drawn (and the workers, deferred, started
    // again for what follows).
    void flush() {
        if (!consuming_)
            return;
        drain();
        if (deferred_)
            startConsumers();
    }

private:
    // What a triangle is drawn with besides its shade.
    struct State {
        float fogStart, fogEnd, fogScale, limit;
    };
    State state() const { return {fogStart_, fogEnd_, fogScale_, limit_}; }
    static constexpr size_t kShadeBytes = 160;
    struct Queued {
        ScreenVertex v[3];
        State state;
        void (*draw)(Rasterizer&, const Queued&, int band, int bands);
        alignas(std::max_align_t) unsigned char shade[kShadeBytes];
    };
    // The kept triangles, in chunks that never move (the workers read them
    // while more come): kBands bands of rows ((y >> 3) % kBands), each drawn
    // by one thread at a time, in order, from its cursor.
    static constexpr size_t kChunk = 4096, kChunks = 64;
    static constexpr int kBands = 16;
    Queued& slot(size_t i) {
        auto& chunk = chunks_[i / kChunk];
        if (!chunk)
            chunk = std::make_unique<Queued[]>(kChunk);
        return chunk[i % kChunk];
    }
    // A worker's share: any band free and behind, drawn up to what's
    // published; until the frame's all sent and every band's caught up.
    void consume(int k) {
        for (;;) {
            const bool more = producing_.load(std::memory_order_acquire);
            const size_t end = published_.load(std::memory_order_acquire);
            bool behind = false;
            for (int i = 0; i < kBands; ++i) {
                const int b = (i + k * 5) % kBands;
                if (cursor_[size_t(b)] >= end)
                    continue;
                behind = true;
                if (busy_[size_t(b)].test_and_set(std::memory_order_acquire))
                    continue;
                size_t c = cursor_[size_t(b)];
                for (; c < end; ++c) {
                    const Queued& q = chunks_[c / kChunk][c % kChunk];
                    q.draw(*this, q, b, kBands);
                }
                cursor_[size_t(b)] = c;
                busy_[size_t(b)].clear(std::memory_order_release);
            }
            if (!more && !behind)
                return;
            if (!behind)
                std::this_thread::yield();
        }
    }
    void startConsumers() {
        for (size_t b = 0; b < size_t(kBands); ++b)
            cursor_[b] = 0;
        count_ = 0;
        published_.store(0);
        producing_.store(true);
        consuming_ = true;
        consumeJob_ = [this](int k) { consume(k); };
        workers_->start(consumeJob_);
    }
    // All sent drawn: the caller joins in, then waits.
    void drain() {
        if (!consuming_)
            return;
        producing_.store(false, std::memory_order_release);
        consume(0);
        workers_->wait();
        consuming_ = false;
        count_ = 0;
        published_.store(0);
        for (size_t b = 0; b < size_t(kBands); ++b)
            cursor_[b] = 0;
    }

    // The triangle's rows whose band of 8 is `band` of `bands` (all with
    // 0 of 1).
    template <typename Shade>
    void rasterRows(const ScreenVertex& a, const ScreenVertex& b, const ScreenVertex& c, Shade& shade, const State& st,
                    int band, int bands) {
        // (No rows of this band: nothing to set up.)
        int firstBand = 0;
        if (bands > 1) {
            const int ya = std::max(0, int(std::floor(std::min({a.y, b.y, c.y})))) >> 3;
            const int yb = std::min(target_->h - 1, int(std::ceil(std::max({a.y, b.y, c.y})))) >> 3;
            firstBand = ya + ((band - ya) % bands + bands) % bands;
            if (firstBand > yb)
                return;
        }
        // Copies, so writing the pixels (through a byte pointer, which may
        // alias anything) doesn't make the compiler reload them each pixel.
        ScreenVertex v0 = a, v1 = b, v2 = c;
        float area = edge(v0, v1, v2.x, v2.y);
        if (area == 0 || !std::isfinite(area))
            return;
        if (area < 0) {
            std::swap(v1, v2);
            area = -area;
        }
        const int w = target_->w, h = target_->h;
        const int x0 = std::max(0, int(std::floor(std::min({v0.x, v1.x, v2.x}))));
        const int x1 = std::min(w - 1, int(std::ceil(std::max({v0.x, v1.x, v2.x}))));
        const int y0 = std::max(0, int(std::floor(std::min({v0.y, v1.y, v2.y}))));
        const int y1 = std::min(h - 1, int(std::ceil(std::max({v0.y, v1.y, v2.y}))));
        if (x0 > x1 || y0 > y1)
            return;
        const bool tl0 = topLeft(v1, v2), tl1 = topLeft(v2, v0), tl2 = topLeft(v0, v1);
        const float inv = 1.0f / area;
        // Each attribute over z at the corners: interpolated linearly on
        // the screen, then divided by the interpolated 1/z.
        constexpr bool kTint = std::is_invocable_v<Shade, float, float, float, float, float, float, uint8_t*>;
        constexpr bool kEnv = kTint || std::is_invocable_v<Shade, float, float, float, float, float, uint8_t*>;
        constexpr bool kLight = kEnv || std::is_invocable_v<Shade, float, float, float, uint8_t*>;
        const float z0 = v0.invZ, z1 = v1.invZ, z2 = v2.invZ;
        const float u0 = v0.u * z0, u1 = v1.u * z1, u2 = v2.u * z2;
        const float t0 = v0.v * z0, t1 = v1.v * z1, t2 = v2.v * z2;
        const float s0 = v0.s * z0, s1 = v1.s * z1, s2 = v2.s * z2;
        const float e0 = v0.eu * z0, e1 = v1.eu * z1, e2 = v2.eu * z2;
        const float f0 = v0.ev * z0, f1 = v1.ev * z1, f2 = v2.ev * z2;
        const float g0 = v0.t * z0, g1 = v1.t * z1, g2 = v2.t * z2;
        // Each edge function as dx * x + rowValue along a row.
        const float d0 = -(v2.y - v1.y), d1 = -(v0.y - v2.y), d2 = -(v1.y - v0.y);
        const bool fogging = st.fogEnd > 0;
        const float fogStart = st.fogStart, fogEnd = st.fogEnd, fogScale = st.fogScale, limit = st.limit;
        auto drawRow = [&](int y) {
            const float py = float(y) + 0.5f;
            // The row's span: where no edge function is negative (a pixel
            // either side for rounding; each pixel is still tested).
            float lo = float(x0), hi = float(x1);
            const float c0 = edge(v1, v2, 0.5f, py) - d0 * 0.5f, c1 = edge(v2, v0, 0.5f, py) - d1 * 0.5f,
                        c2 = edge(v0, v1, 0.5f, py) - d2 * 0.5f;
            bool empty = false;
            for (const auto& [d, cc] : {std::pair{d0, c0}, std::pair{d1, c1}, std::pair{d2, c2}}) {
                if (d > 0)
                    lo = std::max(lo, -cc / d - 0.5f - 1);
                else if (d < 0)
                    hi = std::min(hi, -cc / d - 0.5f + 1);
                else if (cc < 0)
                    empty = true;
            }
            if (empty || !(lo <= hi))
                return;
            const int xs = std::max(x0, int(std::floor(lo))), xe = std::min(x1, int(std::ceil(hi)));
            uint8_t* row = target_->row(y);
            float* depthRow = &depth_[size_t(y) * size_t(w)];
            // (Each edge function is linear along the row: its value at
            // the row's start plus its slope times x, not recomputed whole.)
            const float r0 = edge(v1, v2, 0, py), r1 = edge(v2, v0, 0, py), r2 = edge(v0, v1, 0, py);
            for (int x = xs; x <= xe; ++x) {
                const float px = float(x) + 0.5f;
                const float w0 = r0 + d0 * px, w1 = r1 + d1 * px, w2 = r2 + d2 * px;
                if (w0 < 0 || w1 < 0 || w2 < 0 || (w0 == 0 && !tl0) || (w1 == 0 && !tl1) || (w2 == 0 && !tl2))
                    continue;
                const float b0 = w0 * inv, b1 = w1 * inv, b2 = w2 * inv;
                const float invZ = b0 * z0 + b1 * z1 + b2 * z2;
                if (invZ <= depthRow[x] || (fogging && invZ * fogEnd < 1) || invZ < limit)
                    continue;
                const float depth = 1 / invZ;
                uint8_t* const px4 = row + x * 4;
                const uint8_t before[3] = {px4[0], px4[1], px4[2]};
                pixelFog_ = fogging ? std::clamp((depth - fogStart) * fogScale, 0.0f, 1.0f) : 0.0f;
                sourceFogged_ = false;
                const float u = (b0 * u0 + b1 * u1 + b2 * u2) * depth;
                const float v = (b0 * t0 + b1 * t1 + b2 * t2) * depth;
                bool opaque;
                if constexpr (kLight) {
                    const float light = (b0 * s0 + b1 * s1 + b2 * s2) * depth;
                    if constexpr (kEnv) {
                        const float eu = (b0 * e0 + b1 * e1 + b2 * e2) * depth;
                        const float ev = (b0 * f0 + b1 * f1 + b2 * f2) * depth;
                        if constexpr (kTint) {
                            const float tt = (b0 * g0 + b1 * g1 + b2 * g2) * depth;
                            opaque = shade(u, v, light, eu, ev, tt, px4);
                        } else {
                            opaque = shade(u, v, light, eu, ev, px4);
                        }
                    } else {
                        opaque = shade(u, v, light, px4);
                    }
                } else {
                    opaque = shade(u, v, px4);
                }
                if (fogging && !sourceFogged_)
                    if (const float f = (depth - fogStart) * fogScale;
                        f > 0 && (px4[0] != before[0] || px4[1] != before[1] || px4[2] != before[2]))
                        for (int i = 0; i < 3; ++i)
                            px4[i] = uint8_t(float(px4[i]) + (float(fog_[i]) - float(px4[i])) * std::min(f, 1.0f) + 0.5f);
                if (opaque)
                    depthRow[x] = invZ;
            }
        };
        if (bands <= 1) {
            for (int y = y0; y <= y1; ++y)
                drawRow(y);
            return;
        }
        for (int bandY = firstBand; bandY <= (y1 >> 3); bandY += bands)
            for (int y = std::max(y0, bandY << 3); y <= std::min(y1, (bandY << 3) + 7); ++y)
                drawRow(y);
    }

    // Twice the signed area of (p, q, (x, y)); its gradient points into the
    // triangle when the triangle's area is positive.
    static float edge(const ScreenVertex& p, const ScreenVertex& q, float x, float y) {
        return (q.x - p.x) * (y - p.y) - (q.y - p.y) * (x - p.x);
    }
    // With y pointing down: a top edge is horizontal with the inside below it,
    // a left edge has the inside to its right.
    static bool topLeft(const ScreenVertex& p, const ScreenVertex& q) {
        const float dx = q.x - p.x, dy = q.y - p.y;
        return dy < 0 || (dy == 0 && dx > 0);
    }

    Surface* target_ = nullptr;
    std::vector<float> depth_;
    float fogStart_ = 0, fogEnd_ = 0, fogScale_ = 0; // fogEnd_ 0: no fog
    // (Each thread's own: the pixel it is shading.)
    static inline thread_local float pixelFog_ = 0;      // the pixel being shaded's fog share
    static inline thread_local bool sourceFogged_ = false; // its shade fogged its own colour (fogged)
    static constexpr int kParallelPixels = 4096;
    std::shared_ptr<RowWorkers> workers_;
    float limit_ = 0;                                // 1 / the depth limit (0: none)
    bool deferred_ = false, consuming_ = false;
    std::array<std::unique_ptr<Queued[]>, kChunks> chunks_;
    size_t count_ = 0;
    std::atomic<size_t> published_{0};
    std::atomic<bool> producing_{false};
    std::array<size_t, kBands> cursor_{};
    std::array<std::atomic_flag, kBands> busy_{};
    std::function<void(int)> consumeJob_;
    uint8_t fog_[3] = {};
};

} // namespace reluva::newworlds
