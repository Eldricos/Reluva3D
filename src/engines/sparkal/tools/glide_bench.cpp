// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool sparkal glidebench: the Glide stand-in's GPU backend timed on
// batches like a Streets of SimCity drive's, each drawn and read back many
// times, back to back and then with gaps between them as a drive's frames
// leave. It tells the shader's cost (a batch slow however it's sent) from
// a card's clocks (slow only with gaps) and from the cost of sending work
// at all (one pixel as slow as the rest). No game files.

#include "backends/graphics/sdl3/sdl_compute.h"
#include "devtools/tool.h"
#include "graphics/glide/glide2.h"
#include "graphics/glide/gpu_renderer.h"
#include "graphics/gpu_compute.h"
#include "graphics/gpu_compute_record.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::glide;
using reluva::tool::Commands;

// About a drive's batch: 290 primitives over 220 of the screen's 1,200
// tiles (-glidetimes' batch line on a drive).
constexpr int kTriangles = 300;

Glide2Vertex vtx(float x, float y, float r, float g, float b, float a, float ooz, float oow, float s, float t) {
    Glide2Vertex v;
    v.x = x;
    v.y = y;
    v.r = r;
    v.g = g;
    v.b = b;
    v.a = a;
    v.ooz = ooz;
    v.oow = oow;
    for (auto &m : v.tmuvtx) {
        m.sow = s * oow;
        m.tow = t * oow;
        m.oow = oow;
    }
    return v;
}

// A 64x64 5:6:5 texture with its mipmaps, a checker of two colours.
void loadTexture(Glide2 &g) {
    std::vector<uint16_t> mip;
    for (int size = 64; size >= 1; size /= 2)
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
                mip.push_back(uint16_t(((x / 4 + y / 4) & 1) ? 0xf800 | (size * 3) : 0x07e0 | (x * 31 / size)));
    const Glide2TexInfo info{6, 2, 3, kTexRgb565}; // GR_LOD_1 to GR_LOD_64
    g.texDownloadMipMap(0, 0, kLevelsBoth, info, reinterpret_cast<const uint8_t *>(mip.data()));
    g.texSource(0, 0, kLevelsBoth, info);
}

// kTriangles triangles of 30 to 70 pixels, the same ones each time,
// spread over the screen; perspective-textured from w 1 to 4.
void triangles(Glide2 &g) {
    uint32_t seed = 12345;
    auto next = [&seed](int range) {
        seed = seed * 1664525u + 1013904223u;
        return float(seed >> 8 & 0xffff) / 65536.0f * float(range);
    };
    for (int i = 0; i < kTriangles; ++i) {
        const float x = next(580);
        const float y = next(420);
        const float size = 30 + next(40);
        const float depth = 1000 + next(60000);
        g.drawTriangle(vtx(x, y, 255, next(255), 80, 200, depth, 1, 0, 0),
                       vtx(x + size, y + next(10), next(255), 255, 80, 255, depth, 0.25f, 512, 0),
                       vtx(x + next(10), y + size, 80, 120, next(255), 160, depth, 0.5f, 0, 512));
    }
}

// A drive's look: textured, bilinear, fogged by table, blended, with the
// chroma key and the depth buffer.
void driveState(Glide2 &g) {
    loadTexture(g);
    g.texFilterMode(0, kFilterBilinear, kFilterBilinear);
    g.texClampMode(0, kClampWrap, kClampWrap);
    g.colorCombine(kFuncScaleOther, kFactorLocal, kLocalIterated, kOtherTexture, false);
    g.alphaCombine(kFuncScaleOther, kFactorLocal, kLocalIterated, kOtherTexture, false);
    g.alphaBlendFunction(kBlendSrcAlpha, kBlendOneMinusSrcAlpha, kBlendOne, kBlendZero);
    g.chromakeyMode(1);
    g.chromakeyValue(0x0000ffff);
    uint8_t fog[64];
    for (int i = 0; i < 64; ++i)
        fog[i] = uint8_t(i * 4);
    g.fogTable(fog);
    g.fogColorValue(0x00808890);
    g.fogMode(kFogWithTable);
    g.depthBufferMode(kDepthWBuffer);
    g.depthBufferFunction(kCmpLess);
    g.depthMask(true);
}

struct Case {
    const char *name;
    std::function<void(Glide2 &)> setUp; // once
    std::function<void(Glide2 &)> draw;  // each time, before the sync
};

struct Timing {
    double work = 0;    // the mean wait for the GPU's work, ms
    double least = 0;   // the least of those
    double copy = 0;    // the mean copy back, ms
    double whole = 0;   // the mean time of a draw and its sync, ms
    double batches = 0; // dispatches each time
};

Timing timeCase(Glide2 &g, gfx::Compute &gpu, const Case &c, int times, int gapMs) {
    for (int i = 0; i < 3; ++i) { // the kernel and buffers made, the caches warm
        c.draw(g);
        g.pipeline().sync();
    }
    Timing t;
    t.least = 1e9;
    for (int i = 0; i < times; ++i) {
        if (gapMs)
            std::this_thread::sleep_for(std::chrono::milliseconds(gapMs));
        const gfx::ComputeTimes before = gpu.times();
        const auto start = std::chrono::steady_clock::now();
        c.draw(g);
        g.pipeline().sync();
        const auto end = std::chrono::steady_clock::now();
        const gfx::ComputeTimes after = gpu.times();
        const double work = double(after.work - before.work) / 1e6;
        t.work += work;
        t.least = std::min(t.least, work);
        t.copy += double(after.copy - before.copy) / 1e6;
        t.whole += std::chrono::duration<double, std::milli>(end - start).count();
        t.batches += double(after.dispatches - before.dispatches);
    }
    t.work /= times;
    t.copy /= times;
    t.whole /= times;
    t.batches /= times;
    return t;
}

// The share of `v` at or under `p` (0 to 1), of a sorted copy.
double percentile(std::vector<double> v, double p) {
    if (v.empty())
        return 0;
    std::sort(v.begin(), v.end());
    return v[std::min(v.size() - 1, size_t(p * double(v.size() - 1) + 0.5))];
}

double mean(const std::vector<double> &v) {
    double sum = 0;
    for (double x : v)
        sum += x;
    return v.empty() ? 0 : sum / double(v.size());
}

// -replay: a drive's GPU work, as host -glidebatches wrote it, played
// back `times` times on its own; the first warms the device.
int replay(const std::filesystem::path &file, int times) {
    std::string error;
    std::unique_ptr<gfx::Compute> gpu = gfx::createCompute(error);
    if (!gpu) {
        std::fprintf(stderr, "no GPU: %s\n", error.c_str());
        return 1;
    }
    std::printf("%s replayed %d times on %s; ms each read-back\n", file.filename().string().c_str(), times,
                gpu->deviceName().c_str());
    for (int i = 0; i < times; ++i) {
        gfx::Replay r;
        if (Error e = gfx::replayCompute(file, *gpu, r)) {
            std::fprintf(stderr, "%s\n", e.message.c_str());
            return 1;
        }
        std::printf("%d: %zu read-backs, %llu dispatches, %llu uploads (%.0f MB), %.1f s; the work %.3f "
                    "(half under %.3f, 90%% under %.3f, at most %.3f), the copy %.3f; %llu read back otherwise\n",
                    i + 1, r.work.size(), static_cast<unsigned long long>(r.dispatches),
                    static_cast<unsigned long long>(r.uploads), double(r.bytesUploaded) / 1048576.0, r.seconds,
                    mean(r.work), percentile(r.work, 0.5), percentile(r.work, 0.9), percentile(r.work, 1.0),
                    mean(r.copy), static_cast<unsigned long long>(r.mismatches));
    }
    return 0;
}

int cmdGlideBench(int argc, char **argv) {
    int times = 0; // 50, or 3 for a replay
    int gapMs = 10;
    std::filesystem::path replayFile;
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-times" && i + 1 < argc)
            times = std::max(1, std::atoi(argv[++i]));
        else if (arg == "-gap" && i + 1 < argc)
            gapMs = std::max(0, std::atoi(argv[++i]));
        else if (arg == "-replay" && i + 1 < argc)
            replayFile = argv[++i];
        else {
            std::fprintf(stderr, "usage: reluva-tool sparkal glidebench [-times N] [-gap ms] [-replay file]\n");
            return 2;
        }
    }
    gfx::setComputeFactory(makeSdlCompute);
    if (!replayFile.empty())
        return replay(replayFile, times ? times : 3);
    if (!times)
        times = 50;
    const std::vector<Case> cases = {
        {"one pixel", [](Glide2 &) {},
         [](Glide2 &g) {
             g.drawTriangle(vtx(10, 10, 255, 255, 255, 255, 0, 1, 0, 0), vtx(11.5f, 10, 255, 255, 255, 255, 0, 1, 0, 0),
                            vtx(10, 11.5f, 255, 255, 255, 255, 0, 1, 0, 0));
         }},
        {"300 flat triangles",
         [](Glide2 &g) {
             g.colorCombine(kFuncLocal, kFactorZero, kLocalConstant, kOtherIterated, false);
             g.constantColorValue(0xff6080a0);
         },
         triangles},
        {"300 Gouraud triangles with depth",
         [](Glide2 &g) {
             g.colorCombine(kFuncLocal, kFactorZero, kLocalIterated, kOtherIterated, false);
             g.depthBufferMode(kDepthZBuffer);
             g.depthBufferFunction(kCmpAlways);
             g.depthMask(true);
         },
         triangles},
        {"300 textured triangles",
         [](Glide2 &g) {
             loadTexture(g);
             g.colorCombine(kFuncScaleOther, kFactorLocal, kLocalIterated, kOtherTexture, false);
         },
         triangles},
        {"300 triangles as a drive draws them", driveState, triangles},
        {"the screen as a drive draws it", driveState,
         [](Glide2 &g) {
             g.drawTriangle(vtx(0, 0, 255, 255, 255, 255, 0, 1, 0, 0),
                            vtx(640, 0, 255, 255, 255, 255, 0, 0.25f, 2048, 0),
                            vtx(640, 480, 255, 255, 255, 255, 0, 0.25f, 2048, 2048));
             g.drawTriangle(vtx(0, 0, 255, 255, 255, 255, 0, 1, 0, 0),
                            vtx(640, 480, 255, 255, 255, 255, 0, 0.25f, 2048, 2048),
                            vtx(0, 480, 255, 255, 255, 255, 0, 1, 0, 2048));
         }},
        {"as a drive draws, each time a different size", driveState,
         [n = 0](Glide2 &g) mutable {
             // A batch, and a region written straight in, of a size that
             // changes each time, as a drive's do: 150 to 450 triangles,
             // 1 to 120 rows of 640 pixels.
             ++n;
             uint32_t seed = uint32_t(n) * 2654435761u;
             const int count = 150 + int(seed % 301);
             for (int i = 0; i < count; ++i) {
                 seed = seed * 1664525u + 1013904223u;
                 const float x = float(seed >> 8 & 511);
                 const float y = float(seed >> 20 & 383);
                 g.drawTriangle(vtx(x, y, 255, 200, 80, 200, 2000, 1, 0, 0),
                                vtx(x + 50, y + 5, 120, 255, 80, 255, 2000, 0.25f, 512, 0),
                                vtx(x + 5, y + 50, 80, 120, 255, 160, 2000, 0.5f, 0, 512));
             }
             const uint32_t rows = 1 + uint32_t(n * 37 % 120);
             static const std::vector<uint16_t> kRegion(size_t(640) * 120, 0x7bef);
             g.lfbWriteRegion(kBufferBack, 0, 0, kLfb565, 640, rows, 640 * 2,
                              reinterpret_cast<const uint8_t *>(kRegion.data()));
         }},
        {"a lock's 44,000 pixels, half see-through",
         [](Glide2 &g) {
             // As the dashboard's: 1555 through the pixel pipeline, the
             // alpha test dropping the see-through ones.
             g.colorCombine(kFuncLocal, kFactorZero, kLocalIterated, kOtherIterated, false);
             g.alphaCombine(kFuncLocal, kFactorZero, kLocalIterated, kOtherIterated, false);
             g.alphaTestFunction(kCmpGreater);
             g.alphaTestReferenceValue(0);
         },
         [](Glide2 &g) {
             Glide2LfbLock lock;
             if (!g.lfbLock(1, kBufferBack, kLfb1555, 0, true, lock))
                 return;
             std::vector<LfbPixel> pixels;
             pixels.reserve(44000);
             for (int y = 300; y < 480 && pixels.size() < 44000; ++y)
                 for (int x = 0; x < 640 && pixels.size() < 44000; x += 2)
                     pixels.push_back({x, y, uint32_t((x / 2 + y) & 1 ? 0x8000 : 0) | uint32_t(x * 31 + y)});
             g.lfbWritePixels(lock, pixels);
             g.lfbUnlock(1, kBufferBack);
         }},
    };
    std::printf("each %d times, back to back and with %d ms between; ms each time\n", times, gapMs);
    bool first = true;
    for (const Case &c : cases) {
        std::string error;
        std::unique_ptr<gfx::Compute> gpu = gfx::createCompute(error);
        if (!gpu) {
            std::fprintf(stderr, "no GPU: %s\n", error.c_str());
            return 1;
        }
        gfx::Compute *const compute = gpu.get();
        const std::string device = compute->deviceName();
        std::unique_ptr<Renderer> renderer = makeGpuRenderer(std::move(gpu), error);
        if (!renderer) {
            std::fprintf(stderr, "no GPU backend: %s\n", error.c_str());
            return 1;
        }
        if (first) {
            std::printf("on %s\n", device.c_str());
            first = false;
        }
        Glide2 g{Board{}};
        g.pipeline().setRenderer(std::move(renderer));
        if (!g.sstWinOpen(0, 7, 0, kColorArgb, 0, 2, 1)) {
            std::fprintf(stderr, "no 640x480 window\n");
            return 1;
        }
        compute->timeWork(true);
        c.setUp(g);
        const Timing close = timeCase(g, *compute, c, times, 0);
        const Timing apart = timeCase(g, *compute, c, times, gapMs);
        std::printf("%s (%.1f batches):\n", c.name, close.batches);
        std::printf("  back to back: the work %.3f (at least %.3f), the copy %.3f, all of it %.3f\n", close.work,
                    close.least, close.copy, close.whole);
        std::printf("  with gaps:    the work %.3f (at least %.3f), the copy %.3f, all of it %.3f\n", apart.work,
                    apart.least, apart.copy, apart.whole);
    }
    // An upload alone, as large as a buffer's read-back, and nothing at all.
    std::string error;
    std::unique_ptr<gfx::Compute> gpu = gfx::createCompute(error);
    if (!gpu)
        return 1;
    gfx::ComputeBuffer buffer = 0;
    const uint32_t bytes = 640 * 480 * 4;
    if (gpu->createBuffer(bytes, buffer))
        return 1;
    std::vector<uint8_t> data(bytes, 0x5a);
    uint32_t word = 0;
    gpu->timeWork(true);
    for (bool upload : {false, true}) {
        double work = 0;
        double whole = 0;
        for (int i = 0; i < times; ++i) {
            const gfx::ComputeTimes before = gpu->times();
            const auto start = std::chrono::steady_clock::now();
            if (upload)
                gpu->upload(buffer, 0, data.data(), bytes, true);
            gpu->download(buffer, 0, &word, 4);
            whole += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            work += double(gpu->times().work - before.work) / 1e6;
        }
        std::printf("%s: the work %.3f, all of it %.3f\n", upload ? "a 1,200 KB upload" : "nothing", work / times,
                    whole / times);
    }
    gpu->destroyBuffer(buffer);
    return 0;
}

const Commands kCommands("sparkal",
                         {
                             {"glidebench", "[-times N] [-gap ms] [-replay file]",
                              "time the Glide stand-in's GPU backend on batches like a drive's (no game files), "
                              "or a drive's own, recorded by host -glidebatches",
                              cmdGlideBench},
                         });

} // namespace
