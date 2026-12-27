// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/render/post.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace reluva::stlegacy {

namespace {

const EffectInfo &named(const char *name) {
    return *findEffect(name);
}

} // namespace

PostChain::~PostChain() {
    destroy();
}

Error PostChain::create(gfx::Renderer3D &renderer, const EffectPrograms &programs, int width, int height,
                        const PostSettings &settings) {
    destroy();
    if (!(settings.glows || settings.bloom) || !renderer.hasRenderTargets() || !renderer.hasPrograms() ||
        !programs[size_t(EffectProgram::kBlur)])
        return Error::success();
    _renderer = &renderer;
    _programs = programs;
    _settings = settings;
    _width = width;
    _height = height;
    gfx::RenderTargetParams flat;
    flat.depth = false;
    gfx::RenderTargetParams deep;
    Error err = renderer.createRenderTarget(width, height, flat, _scene);
    if (!err)
        err = renderer.createRenderTarget(kSquareSize, kSquareSize, flat, _square);
    // Both have the depth buffer the glows are drawn with
    // (PostProcessDepthStencil), which the game makes only for new glows.
    if (!err)
        err = renderer.createRenderTarget(width, height, deep, _glow);
    if (!err)
        err = renderer.createRenderTarget(width, height, deep, _bloom);
    for (size_t i = 0; i < _quads.size() && !err; ++i) {
        _quadUv[i] = i == 0 ? 1.0f : i == 1 ? settings.bloomUv : settings.glowUv;
        std::vector<gfx::Vertex> v;
        std::vector<uint32_t> idx;
        gfx::fullScreenQuad(v, idx);
        for (gfx::Vertex &x : v) {
            x.uv[0] *= _quadUv[i];
            x.uv[1] *= _quadUv[i];
        }
        err = renderer.createMesh(v, idx, _quads[i]);
    }
    if (err) {
        destroy();
        return Error::fail("The post-process targets: " + err.message);
    }
    return Error::success();
}

void PostChain::destroy() {
    if (!_renderer)
        return;
    for (gfx::TextureId *t : {&_scene, &_square, &_glow, &_bloom}) {
        if (*t)
            _renderer->destroyTexture(*t);
        *t = 0;
    }
    for (gfx::MeshId &m : _quads) {
        if (m)
            _renderer->destroyMesh(m);
        m = 0;
    }
    _renderer = nullptr;
    _glowing = false;
}

gfx::MeshId PostChain::quad(float uv) {
    for (size_t i = 0; i < _quads.size(); ++i)
        if (_quadUv[i] == uv)
            return _quads[i];
    return _quads[0];
}

void PostChain::pass(const EffectInfo &effect, gfx::TextureId source, int vw, int vh, float uv, float factor) {
    // The post-process effects' picks are the same at every level.
    const EffectTechnique *technique =
        chooseTechnique(effect, GraphicsDetail::kLow, _settings.shaders, _settings.patched12);
    if (!technique || technique->passCount == 0)
        return;
    vw = vw > 0 ? vw : _width;
    vh = vh > 0 ? vh : _height;
    _renderer->setViewport(0, 0, vw, vh);
    EffectInputs in;
    in.textures[size_t(EffectTexture::kDiffuse)] = source;
    in.glowFactor = factor;
    in.bloomThreshold = _settings.bloomThreshold;
    in.sourceWidth = vw;
    in.sourceHeight = vh;
    in.pixelOffset = {-0.5f * uv / float(vw), -0.5f * uv / float(vh)};
    in.game.cull = gfx::Cull::kNone;
    EffectUniforms u;
    gfx::DrawCall call;
    effectCall(effect, *technique, 0, in, _programs, u, call);
    call.mesh = quad(uv);
    call.indexCount = 6;
    _renderer->draw(call);
    ++_draws;
}

void PostChain::composite(gfx::TextureId source, float uv, gfx::Blend src, gfx::Blend dst) {
    _renderer->setViewport(0, 0, 0, 0);
    EffectInputs in;
    in.textures[size_t(EffectTexture::kDiffuse)] = source;
    in.pixelOffset = {-0.5f * uv / float(_width), -0.5f * uv / float(_height)};
    in.game.blend = true;
    in.game.src = src;
    in.game.dst = dst;
    in.game.depthTest = false;
    in.game.depthWrite = false;
    in.game.cull = gfx::Cull::kNone;
    EffectUniforms u;
    gfx::DrawCall call;
    effectCall(named("ScreenGeometry"), 0, in, _programs, u, call);
    call.mesh = quad(uv);
    call.indexCount = 6;
    _renderer->draw(call);
    ++_draws;
}

void PostChain::clearTransparent(int vw, int vh) {
    // A clear to black with alpha 0 (0x564020's), which setRenderTarget's
    // (alpha 1) isn't.
    _renderer->setViewport(0, 0, vw, vh);
    EffectInputs in;
    in.game.depthTest = false;
    in.game.depthWrite = false;
    in.game.cull = gfx::Cull::kNone;
    EffectUniforms u;
    gfx::DrawCall call;
    effectCall(named("ScreenGeometry"), 0, in, _programs, u, call);
    ModulateFragmentUniforms f;
    std::fill(std::begin(f.color), std::end(f.color), 0.0f);
    f.flags[1] = 1;
    std::memcpy(u.fragment.data(), &f, sizeof(f));
    call.color = {0, 0, 0, 0};
    call.mesh = _quads[0];
    call.indexCount = 6;
    _renderer->draw(call);
    ++_draws;
}

void PostChain::copyScene() {
    if (!_renderer)
        return;
    _renderer->copyTarget(_square);
    if (_settings.bloom)
        _renderer->copyTarget(_scene);
}

void PostChain::beginGlows() {
    if (!_renderer || !_settings.glows)
        return;
    const Color black{0, 0, 0};
    _renderer->setRenderTarget(_glow, &black);
    _glowing = true;
}

void PostChain::endGlows() {
    if (!_renderer || !_glowing)
        return;
    _glowing = false;
    const int gw = _width / std::max(_settings.glowFraction, 1);
    const int gh = _height / std::max(_settings.glowFraction, 1);
    const float factor = _settings.glowScale;
    // ColorGlowH from the glows into the bloom target, ColorGlowV back.
    const Color black{0, 0, 0};
    _renderer->setView(gfx::identity(), {0, 0, 0});
    _renderer->setRenderTarget(_bloom, &black);
    pass(named("ColorGlowH"), _glow, gw, gh, _settings.glowUv, factor);
    _renderer->setRenderTarget(_glow, &black);
    pass(named("ColorGlowV"), _bloom, gw, gh, _settings.glowUv, factor);
    // The list at +0x120 lands in the bloom target cleared transparent
    // (0x564020); none of it is drawn here, so it adds nothing.
    _renderer->setRenderTarget(_bloom);
    clearTransparent(_width, _height);
    _renderer->setRenderTarget(0);
    const gfx::Blend debug = _settings.debugGlow ? gfx::Blend::kZero : gfx::Blend::kOne;
    composite(_bloom, 1.0f, gfx::Blend::kSrcAlpha,
              _settings.debugGlow ? gfx::Blend::kZero : gfx::Blend::kOneMinusSrcAlpha);
    composite(_glow, 1.0f, gfx::Blend::kOne, debug);
}

void PostChain::bloom() {
    if (!_renderer || !_settings.bloom)
        return;
    const int frac = std::max(_settings.bloomFraction, 1);
    const int bw = _width / frac;
    const int bh = _height / frac;
    const Color black{0, 0, 0};
    _renderer->setRenderTarget(_glow, &black);
    _renderer->setView(gfx::identity(), {0, 0, 0});
    pass(named("ColorBrightPass"), _scene, bw, bh, 1.0f, _settings.bloomScale);
    // 0x563f80: ColorBloomV into the bloom target, ColorBloomH back, each
    // time, both scaled by g_fBloomScale.
    for (int i = 0; i < _settings.bloomPasses; ++i) {
        _renderer->setRenderTarget(_bloom, &black);
        pass(named("ColorBloomV"), _glow, bw, bh, _settings.bloomUv, _settings.bloomScale);
        _renderer->setRenderTarget(_glow, &black);
        pass(named("ColorBloomH"), _bloom, bw, bh, _settings.bloomUv, _settings.bloomScale);
    }
    _renderer->setRenderTarget(0);
    composite(_glow, _settings.bloomUv, gfx::Blend::kOne, gfx::Blend::kOne);
}

} // namespace reluva::stlegacy
