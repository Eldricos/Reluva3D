// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "devtools/scene_check.h"

#include "common/stream.h"
#include "image/image.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace reluva::tool {

namespace {

using Scene = x86::DirectX::Scene;

void writeRgba(const std::filesystem::path &path, int w, int h, std::vector<uint8_t> rgba) {
    image::Image img;
    img.w = w;
    img.h = h;
    img.rgba = std::move(rgba);
    writeFile(path, image::encodePng(img));
}

// Where a scene draws, by its triangles' bounds (as SceneCapture::kInstead
// covers): around them the buffer has what the game left there.
std::vector<uint8_t> drawnIn(const Scene &scene) {
    std::vector<uint8_t> inside(scene.software.size(), 0);
    const auto mark = [&](int x0, int y0, int x1, int y1, const int *vp) {
        for (int y = std::max({0, y0, vp[1]}); y <= std::min({scene.height - 1, y1, vp[1] + vp[3] - 1}); ++y)
            for (int x = std::max({0, x0, vp[0]}); x <= std::min({scene.width - 1, x1, vp[0] + vp[2] - 1}); ++x)
                inside[size_t(y) * size_t(scene.width) + size_t(x)] = 1;
    };
    for (const Scene::Step &st : scene.steps) {
        if (st.clearColor)
            mark(0, 0, scene.width - 1, scene.height - 1, st.viewport);
        for (uint32_t t = st.first; t + 2 < st.first + st.count && t + 2 < scene.vertices.size(); t += 3) {
            const Scene::Vertex *v = &scene.vertices[t];
            const auto [x0, x1] = std::minmax({v[0].x, v[1].x, v[2].x});
            const auto [y0, y1] = std::minmax({v[0].y, v[1].y, v[2].y});
            mark(int(std::ceil(x0)), int(std::ceil(y0)), int(std::floor(x1)), int(std::floor(y1)), st.viewport);
        }
    }
    return inside;
}

} // namespace

SceneCheck::~SceneCheck() {
    _gpu.setRenderer(nullptr);
}

Error SceneCheck::open(const Options &options, x86::DirectX &directX, int width, int height) {
    _options = options;
    _width = width;
    _height = height;
    gfx::Renderer3D *renderer = nullptr;
    if (Error e = _window.init())
        return e;
    if (Error e = _window.init3D(width * options.scale, height * options.scale, renderer))
        return e;
    if (!renderer)
        return Error::fail("no GPU renderer");
    std::printf("GPU: %s, %d samples a pixel\n", renderer->deviceName().c_str(),
                renderer->setMultisampling(options.samples));
    _gpu.setRenderer(renderer);
    _overlay.create(width, height, PixelFormat::kRGBA32);
    std::filesystem::create_directories(options.folder);
    directX.sceneCapture = options.play ? x86::DirectX::SceneCapture::kInstead : x86::DirectX::SceneCapture::kAlso;
    _open = true;
    return Error::success();
}

void SceneCheck::shown(const x86::DirectX::Frame &frame) {
    if (!_open || frame.width != _width || frame.height != _height)
        return;
    if (_options.play)
        play(frame);
    else if (frame.scene)
        compare(*frame.scene);
}

// Drawn larger: each of the game's pixels the average of its own.
std::vector<uint8_t> SceneCheck::shrink(const std::vector<uint8_t> &large) const {
    const int scale = _options.scale;
    if (scale == 1)
        return large;
    std::vector<uint8_t> small(size_t(_width) * size_t(_height) * 4);
    const int n = scale * scale;
    for (int y = 0; y < _height; ++y)
        for (int x = 0; x < _width; ++x)
            for (size_t k = 0; k < 4; ++k) {
                int sum = 0;
                for (int dy = 0; dy < scale; ++dy)
                    for (int dx = 0; dx < scale; ++dx)
                        sum +=
                            large[(size_t(y * scale + dy) * size_t(_width * scale) + size_t(x * scale + dx)) * 4 + k];
                small[(size_t(y) * size_t(_width) + size_t(x)) * 4 + k] = uint8_t((sum + n / 2) / n);
            }
    return small;
}

void SceneCheck::compare(const Scene &scene) {
    if (scene.width != _width || scene.height != _height || scene.software.size() != size_t(_width) * size_t(_height))
        return;
    _gpu.captureNext();
    _gpu.draw(&scene, _overlay);
    std::vector<uint8_t> gpu;
    if (!_gpu.capture(gpu) || gpu.size() != scene.software.size() * 4 * size_t(_options.scale * _options.scale))
        return;
    gpu = shrink(gpu);
    const std::vector<uint8_t> inside = drawnIn(scene);
    std::vector<uint8_t> cpu(gpu.size());
    std::vector<uint8_t> diff(gpu.size());
    uint64_t differing = 0;
    uint64_t pixels = 0;
    for (size_t i = 0; i < scene.software.size(); ++i) {
        const uint32_t p = scene.software[i];
        const uint8_t c[3] = {uint8_t(p >> 16), uint8_t(p >> 8), uint8_t(p)};
        // In the steps of a 16-bit buffer (5, 6 and 5 bits): more than one
        // apart is a difference, not rounding.
        constexpr int kDrop[3] = {3, 2, 3};
        int most = 0;
        for (size_t k = 0; k < 3; ++k) {
            cpu[4 * i + k] = c[k];
            most = std::max(most, std::abs((int(c[k]) >> kDrop[k]) - (int(gpu[4 * i + k]) >> kDrop[k])));
        }
        cpu[4 * i + 3] = gpu[4 * i + 3] = diff[4 * i + 3] = 255;
        if (!inside[i])
            continue;
        ++pixels;
        diff[4 * i] = diff[4 * i + 1] = diff[4 * i + 2] = uint8_t(std::min(255, most * 64));
        differing += most > 1;
    }
    if (!pixels)
        return;
    ++_frames;
    _pixels += pixels;
    _differing += differing;
    const double share = double(differing) / double(pixels);
    const bool worst = share > _worst;
    if (worst)
        _worst = share, _worstFrame = _frames;
    // The first of every 20, and the worst so far.
    if (_frames % 20 == 1 || worst) {
        char name[32];
        std::snprintf(name, sizeof name, "%s%05llu", worst ? "worst-" : "", (unsigned long long)_frames);
        writeRgba(_options.folder / (std::string(name) + "-cpu.png"), _width, _height, std::move(cpu));
        writeRgba(_options.folder / (std::string(name) + "-gpu.png"), _width, _height, std::move(gpu));
        writeRgba(_options.folder / (std::string(name) + "-diff.png"), _width, _height, std::move(diff));
    }
}

// The scene on the GPU under the 2D, as an engine shows it; one frame in 60
// written.
void SceneCheck::play(const x86::DirectX::Frame &frame) {
    for (int y = 0; y < _height; ++y) {
        uint8_t *row = _overlay.row(y);
        for (int x = 0; x < _width; ++x, row += 4) {
            const uint32_t v = frame.pixels[size_t(y) * size_t(_width) + size_t(x)];
            row[0] = uint8_t(v >> 16), row[1] = uint8_t(v >> 8), row[2] = uint8_t(v);
            row[3] = frame.scene ? uint8_t(v >> 24) : 255;
        }
    }
    _scenes += frame.scene != nullptr;
    const bool keep = ++_frames % 60 == 0;
    if (keep)
        _gpu.captureNext();
    _gpu.draw(frame.scene.get(), _overlay);
    std::vector<uint8_t> rgba;
    const int w = _width * _options.scale;
    const int h = _height * _options.scale;
    if (!keep || !_gpu.capture(rgba) || rgba.size() != size_t(w) * size_t(h) * 4)
        return;
    // The capture is without the overlay: put over it as the renderer
    // does, enlarged as SceneGpu enlarges it.
    for (int y = 0; y < h; ++y) {
        const uint8_t *row = _overlay.row(y / _options.scale);
        for (int x = 0; x < w; ++x) {
            const uint8_t *o = row + size_t(x / _options.scale) * 4;
            uint8_t *p = &rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
            for (int k = 0; k < 3; ++k)
                p[k] = uint8_t((o[k] * o[3] + p[k] * (255 - o[3]) + 127) / 255);
            p[3] = 255;
        }
    }
    char name[32];
    std::snprintf(name, sizeof name, "play-%05llu.png", (unsigned long long)_frames);
    writeRgba(_options.folder / name, w, h, std::move(rgba));
}

std::string SceneCheck::summary() const {
    char line[160];
    if (_options.play)
        std::snprintf(line, sizeof line, "frames drawn on the GPU: %llu, %llu with a scene",
                      (unsigned long long)_frames, (unsigned long long)_scenes);
    else
        std::snprintf(line, sizeof line,
                      "scenes compared: %llu; pixels differing: %.4f%%; the worst, scene %llu: %.4f%%",
                      (unsigned long long)_frames, _pixels ? 100.0 * double(_differing) / double(_pixels) : 0.0,
                      (unsigned long long)_worstFrame, 100.0 * std::max(0.0, _worst));
    return line;
}

} // namespace reluva::tool
