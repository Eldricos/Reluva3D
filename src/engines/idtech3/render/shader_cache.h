// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/cinematic.h"
#include "engines/idtech3/formats/shader.h"
#include "engines/idtech3/render/facing_quads.h"

#include "common/archive.h"
#include "graphics/gfx3d.h"
#include "image/image.h"

#include <deque>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::idtech3 {

/**
 * How a surface is lit, which decides the original's implicit shader for
 * names without a script and what $lightmap and lightingDiffuse mean:
 * lightmapped map surfaces, map surfaces lit by their vertex colours, and
 * models lit by a light (the light grid, for models in a map); and
 * pictures drawn flat on the screen (menus, the HUD), tinted by their
 * vertex colours, with no depth test or culling.
 * Effect: the game's sprites and beams, whose colour is in their
 * vertices; both sides drawn.
 * kTwoDMipmapped: a picture whose program registered its shader with
 * mipmaps (R_RegisterShader rather than R_RegisterShaderNoMip), drawn as
 * kTwoD; the two differ only for a name without a script.
 */
enum class Lighting { kLightmap, kVertex, kDiffuse, kTwoD, kEffect, kTwoDMipmapped };

/**
 * Shaders turned into what the GPU draws, shared by everything a page
 * shows: each stage's textures loaded and states decided once, the parts
 * that change with time evaluated per draw. The rules follow the
 * original renderer, see docs/engines/idtech3/formats/shader.md.
 */
class ShaderCache {
public:
    /** One stage, resolved. */
    struct Stage {
        std::vector<gfx::TextureId> frames; // empty for a $lightmap stage
        float fps = 0;
        bool once = false; // the last frame held once played
        int video = -1;    // a videoMap's, in _videos
        bool lightmap = false;
        gfx::DrawState state;
        const ShaderStage *def = nullptr;
        gfx::TexGen texGen = gfx::TexGen::kUv;
    };
    /** A shader made ready to draw, lit one way. */
    struct Material {
        bool skip = false; // sky, fog volume, nodraw or no stages
        float sort = 3;
        Lighting lighting = Lighting::kLightmap;
        std::vector<Stage> stages;
        std::array<gfx::Deform, 2> deforms{};
        // deformVertexes autosprite (1: each quad facing the camera) or
        // autosprite2 (2: each turned about its long axis to face it).
        uint8_t autosprite = 0;
        // deformVertexes text0 to text7: which of the view's strings is
        // written over the surface in place of it (-1: none).
        int text = -1;
        bool portal = false;     // a mirror or portal surface
        float portalRange = 0;   // beyond which a portal's view isn't drawn (mirrors: always is)
        bool fogSurface = false; // surfaceparm fog
    };

    /** Drawing with `renderer`, images from `files` and scripts from `shaders`, which must outlive it. */
    ShaderCache(gfx::Renderer3D &renderer, const SearchSet &files, const ShaderLibrary &shaders);
    ~ShaderCache() { clear(); }
    ShaderCache(const ShaderCache &) = delete;
    ShaderCache &operator=(const ShaderCache &) = delete;

    /** Frees every texture; materials handed out before are invalid. */
    void clear();

    /**
     * The material for a shader name lit one way, made on first use: the
     * script of that name, or the original's implicit shader for the image
     * of that name.
     */
    int material(const std::string &name, Lighting lighting);
    /**
     * A new material from a shader definition, which must outlive the cache
     * (a picture's is copied).
     * @param sky A sky shader's stages, its cloud layers (other materials
     *        skip sky shaders).
     */
    int material(const ShaderDef &def, Lighting lighting, bool sky = false);
    /** A material by the number material() gave. */
    const Material &get(int material) const { return _materials[size_t(material)]; }
    // Quake III's R_RemapShader: what's drawn with `from` is drawn with
    // `to` instead, its time `timeOffset` seconds behind; `to` the same as
    // `from` undoes it. Until clear().
    void remap(const std::string &from, const std::string &to, float timeOffset);
    // The strings the view's text0 to text7 surfaces show; Raven's until
    // set (ravenDeformTexts).
    void setDeformTexts(const DeformTexts &texts) { _deformTexts = texts; }
    const std::string &deformText(int n) const { return _deformTexts[size_t(n) & 7]; }

    /**
     * An image the engine makes itself, found by `name` as image() finds
     * files (clamped and without mipmaps, as asked of image()); nearest
     * filtering if `nearest`. Until clear().
     */
    void addImage(const std::string &name, const image::Image &image, bool clamp, bool nearest);
    /**
     * An image's texture, loaded once for each set of flags; grey checks
     * if it can't be found or read.
     * @param picmip Whether the texture detail setting may make it smaller.
     */
    gfx::TextureId image(const std::string &name, bool clamp, bool mipmaps, bool picmip = false);
    /** The grey checks image() gives for an image that can't be found. */
    gfx::TextureId missingImage() const { return _missingTexture; }
    /**
     * The video settings for textures loaded from now on: each halved
     * `picmip` times (unless its shader says nopicmip), and how mipmapped
     * ones are filtered (r_texturemode).
     */
    struct TextureOptions {
        int picmip = 0;
        bool nearest = false;
        bool mipmaps = true;
        bool mipNearest = false;
        bool anisotropic = false; // r_ext_texture_filter_anisotropic
    };
    /** Sets the TextureOptions for textures loaded from now on. */
    void setTextureOptions(const TextureOptions &options) { _textureOptions = options; }
    /** A white pixel's texture, made on first use. */
    gfx::TextureId white();

    /**
     * A light style's lightmap over the first (Raven's): drawn after the
     * lightmap stage as a copy of it, added, coloured by the style.
     */
    struct StyledLightmap {
        gfx::TextureId texture = 0;
        std::array<float, 4> color{};
    };
    /**
     * Draws every stage of `material` over the geometry `base` describes
     * (mesh, index range, vertex offset, model matrix, light). `time` in
     * seconds is the shaders' clock.
     * @param lightmap What $lightmap stages show (0: white).
     * @param sky Draws cloud layers around the camera, behind everything.
     * @param entity The colour rgbGen and alphaGen entity ask for (white if
     *        not given).
     * @param styles The light styles' lightmaps, if any.
     * @param animFrame The animMap frame the entity chose (its skin
     *        number), or -1 to go by the time.
     */
    void draw(int material, const gfx::DrawCall &base, gfx::TextureId lightmap, float time, bool sky = false,
              const std::array<float, 4> *entity = nullptr, const std::vector<StyledLightmap> *styles = nullptr,
              int animFrame = -1) const;
    /** A fog: its colour, its depth for opaque, its surface (see gfx::DrawCall::fogPlane). */
    struct Fog {
        std::array<float, 3> color{};
        float distance = 0;
        std::array<float, 4> plane{0, 0, 0, 1};
    };
    /**
     * While set, what takes the vertices' colour takes white instead (one
     * minus it, black): the level's surfaces under the goggles, whose
     * vertex colours the original makes white (0x48395d).
     */
    void setWhiteVertexLight(bool on) { _whiteVertexLight = on; }
    /**
     * A fog pass over geometry drawn with `material`, if its shader takes one.
     * @param distance The fog's depth for opaque.
     * @param plane Its surface (see gfx::DrawCall::fogPlane).
     */
    void drawFog(int material, const gfx::DrawCall &base, const std::array<float, 3> &color, float distance,
                 const std::array<float, 4> &plane, float time) const;
    void drawFog(int material, const gfx::DrawCall &base, const Fog &fog, float time) const {
        drawFog(material, base, fog.color, fog.distance, fog.plane, time);
    }

    /** How many images have been asked for, and how many of those were missing. */
    ///@{
    size_t imageCount() const { return _images.size(); }
    int missingImages() const { return _missing; }
    ///@}
    /** Features met that aren't drawn, with how many shaders use each. */
    const std::map<std::string, int> &unsupported() const { return _unsupported; }

private:
    Material makeMaterial(const ShaderDef &def, Lighting lighting, bool sky);
    Stage makeStage(const ShaderStage &def, const ShaderDef &shader);
    void note(const std::string &feature) { ++_unsupported[feature]; }

    gfx::Renderer3D &_r;
    const SearchSet &_files;
    const ShaderLibrary &_shaders;
    std::vector<Material> _materials;
    std::map<std::pair<std::string, Lighting>, int> _byName;
    struct Remap {
        std::string to;
        float timeOffset = 0;
    };
    std::map<std::string, Remap> _remaps; // by the name remapped
    // Each remapped material's replacement and time offset.
    std::map<int, std::pair<int, float>> _remapped;
    bool _remapping = false;
    bool _whiteVertexLight = false;
    std::deque<ShaderDef>
        _implicit; // the original's shaders for names without a script, and pictures' copies (stable addresses)
    std::unordered_map<std::string, gfx::TextureId> _images; // by normalized name and flags
    gfx::TextureId _missingTexture = 0;
    gfx::TextureId _whiteTexture = 0;
    int _missing = 0;
    std::map<std::string, int> _unsupported;
    // videoMap stages' videos: each played on a loop from when it's first
    // drawn, its frame due uploaded as a texture of its own as it's drawn.
    struct Video {
        std::vector<uint8_t> file;
        std::string extension; // .roq, or the one it names
        CinematicMovie movie;
        gfx::TextureId texture = 0;
        float start = -1; // the time it last started
        std::vector<uint8_t> rgba;
    };
    mutable std::vector<std::unique_ptr<Video>> _videos;
    // The video's texture at `time` (0 if it has none yet).
    gfx::TextureId videoTexture(int video, float time) const;
    TextureOptions _textureOptions;
    DeformTexts _deformTexts = ravenDeformTexts();
};

} // namespace reluva::idtech3
