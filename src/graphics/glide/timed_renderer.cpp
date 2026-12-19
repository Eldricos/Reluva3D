// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/glide/timed_renderer.h"

#include <chrono>
#include <utility>

namespace reluva::glide {

namespace {

// Adds the time from its making to its end to a counter.
class Timer {
public:
    explicit Timer(uint64_t &into) : _into(into), _start(std::chrono::steady_clock::now()) {}
    ~Timer() {
        _into += uint64_t(
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - _start).count());
    }
    Timer(const Timer &) = delete;
    Timer &operator=(const Timer &) = delete;

private:
    uint64_t &_into;
    std::chrono::steady_clock::time_point _start;
};

class TimedRenderer : public Renderer {
public:
    TimedRenderer(std::unique_ptr<Renderer> inner, RendererTimes &times) : _inner(std::move(inner)), _times(times) {}

    void triangle(Pipeline &p, const Vertex &a, const Vertex &b, const Vertex &c) override {
        const Timer t(_times.drawing);
        _inner->triangle(p, a, b, c);
    }
    void line(Pipeline &p, const Vertex &a, const Vertex &b) override {
        const Timer t(_times.drawing);
        _inner->line(p, a, b);
    }
    void point(Pipeline &p, const Vertex &a) override {
        const Timer t(_times.drawing);
        _inner->point(p, a);
    }
    void fragments(Pipeline &p, const raster::Fragments &f) override {
        const Timer t(_times.drawing);
        _inner->fragments(p, f);
    }
    void clear(Pipeline &p, uint32_t argb, int alpha, int depth) override {
        const Timer t(_times.drawing);
        _inner->clear(p, argb, alpha, depth);
    }
    void sync(Pipeline &p) override {
        ++_times.syncs;
        const Timer t(_times.sync);
        _inner->sync(p);
    }
    void syncBuffer(Pipeline &p, int buffer) override {
        ++_times.syncBuffers;
        const Timer t(_times.syncBuffer);
        _inner->syncBuffer(p, buffer);
    }
    void textureMemoryChanged(Pipeline &p, int tmu, uint32_t start, uint32_t bytes) override {
        const Timer t(_times.textures);
        _inner->textureMemoryChanged(p, tmu, start, bytes);
    }
    void tablesChanged(Pipeline &p, int tmu) override {
        const Timer t(_times.textures);
        _inner->tablesChanged(p, tmu);
    }
    void swapped(Pipeline &p) override {
        const Timer t(_times.swapped);
        _inner->swapped(p);
    }
    void hostWrote(Pipeline &p, int slot, int x, int y) override {
        const Timer t(_times.hostWrote);
        _inner->hostWrote(p, slot, x, y);
    }

private:
    std::unique_ptr<Renderer> _inner;
    RendererTimes &_times;
};

} // namespace

std::unique_ptr<Renderer> makeTimedRenderer(std::unique_ptr<Renderer> inner, RendererTimes &times) {
    return std::make_unique<TimedRenderer>(std::move(inner), times);
}

} // namespace reluva::glide
