// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Legacy's render targets and what it draws through them after the scene
// (docs/engines/stlegacy/systems/effects.md): the copy of the screen the
// effects read, the glows blurred and added, and the bloom.

#include "engines/stlegacy/render/effects.h"
#include "graphics/gfx3d.h"

#include <array>

namespace reluva::stlegacy {

/** The settings the chain reads, with the program's defaults (registered at 0x69ffc0 to 0x6a02bb). */
struct PostSettings {
    bool glows = true;            // g_EnableGlows (0x7445f0)
    bool bloom = true;            // g_bEnableBloom (0x7445f4)
    float bloomThreshold = 0.08f; // g_fBloomThreshold (0x7445e0)
    float glowScale = 2.0f;       // g_fGlowScale (0x7445e4); the shipped config.cfg sets 1.1
    float bloomScale = 1.1f;      // g_fBloomScale (0x7445e8)
    int bloomPasses = 3;          // g_BloomPassCount (0x7445ec)
    int bloomFraction = 2;        // g_iBloomFractionOfMain (0x744670): the bloom's share of the screen, across and down
    float bloomUv = 0.5f;         // g_fBloomUV (0x744674): the share of its targets the bloom's passes read
    int glowFraction = 1;         // g_iGlowFractionOfMain (0x744678)
    float glowUv = 1.0f;          // g_fGlowUV (0x74467c)
    bool debugGlow = false;       // g_debugGlow (0x79e7a8): the glows alone, the scene left out
    // The card and the release, which pick the passes' techniques: patch
    // 1.2's empty ones below ps_2_0, which draw nothing, so neither glows
    // nor bloom show; 1.0 and 1.1 have none to pick there (the program
    // reads past its empty list), and nothing is drawn here either.
    PixelShaders shaders = PixelShaders::kPs2b;
    bool patched12 = false;
};

/**
 * The targets 0x565470 makes and the passes 0x564380 draws through them,
 * on a renderer with programs and render targets; on another, nothing (the
 * scene as drawn, the glows and bloom left out). The scene is drawn into
 * the frame, as the game draws it into the back buffer.
 */
class PostChain {
public:
    PostChain() = default;
    PostChain(const PostChain &) = delete;
    PostChain &operator=(const PostChain &) = delete;
    ~PostChain();

    /**
     * Makes the targets for a screen of width x height, the effects'
     * programs already made by createEffectPrograms.
     */
    Error create(gfx::Renderer3D &renderer, const EffectPrograms &programs, int width, int height,
                 const PostSettings &settings);
    /** Frees the targets. */
    void destroy();
    /** Whether there are targets: the renderer had them and the settings want glows or bloom. */
    bool active() const { return _renderer != nullptr; }

    /**
     * Copies the frame into 3DSceneTextureSquare (0x5659a0), the texture
     * Mad3D_BackBufferTexture names, before the glows; and, for the bloom,
     * into 3DSceneTexture (which the game refreshes only for its save
     * command, 0x5658a0: see the systems page).
     */
    void copyScene();
    /**
     * Makes the glow target where the draws that follow land, cleared
     * black, with a depth buffer of its own: the glows' list
     * (PostProcessDepthStencil, 0x565470).
     */
    void beginGlows();
    /**
     * Blurs the glows (0x563f00) and adds them over the frame, which
     * becomes where draws land again; nothing without new glows. The view
     * is left the identity, for the passes.
     */
    void endGlows();
    /** The bright pass, its blurs and their sum over the frame; nothing without bloom. The view is left the identity. */
    void bloom();

    /** The targets, by the names 0x565470 gives them; 0 when not made. */
    ///@{
    gfx::TextureId sceneTexture() const { return _scene; }
    gfx::TextureId sceneSquare() const { return _square; }
    gfx::TextureId glowTexture() const { return _glow; }
    gfx::TextureId bloomTexture() const { return _bloom; }
    ///@}
    /** The draws made since create(), and the targets made. */
    ///@{
    size_t draws() const { return _draws; }
    size_t targets() const { return _renderer ? 4 : 0; }
    ///@}
    /** The square copy's side (3DSceneTextureSquare's 512). */
    static constexpr int kSquareSize = 512;

private:
    // Draws a full-screen pass of an effect from `source` into what's
    // bound, over a viewport of vw x vh at the origin (0: the whole), its
    // texture coordinates 0 to uv (0x563a70).
    void pass(const EffectInfo &effect, gfx::TextureId source, int vw, int vh, float uv, float factor);
    // Adds `source` over the frame as the composites do, 0 to uv of it.
    void composite(gfx::TextureId source, float uv, gfx::Blend src, gfx::Blend dst);
    gfx::MeshId quad(float uv);
    void clearTransparent(int vw, int vh);

    gfx::Renderer3D *_renderer = nullptr;
    EffectPrograms _programs{};
    PostSettings _settings;
    int _width = 0;
    int _height = 0;
    gfx::TextureId _scene = 0;
    gfx::TextureId _square = 0;
    gfx::TextureId _glow = 0;
    gfx::TextureId _bloom = 0;
    // Quads with texture coordinates to 1, the bloom's and the glow's
    // shares.
    std::array<gfx::MeshId, 3> _quads{};
    std::array<float, 3> _quadUv{};
    bool _glowing = false;
    size_t _draws = 0;
};

} // namespace reluva::stlegacy
