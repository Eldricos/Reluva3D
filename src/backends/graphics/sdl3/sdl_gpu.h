// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/gfx3d.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace reluva {

/**
 * gfx::Renderer3D on SDL's GPU API (Vulkan, Metal). Frames are drawn into a
 * texture of the requested size which SDL's renderer then scales into the
 * window, with the 2D overlay on top, so the launcher's renderer and this
 * share one GPU device.
 */
class SdlGpuRenderer : public gfx::Renderer3D {
public:
    /**
     * A renderer on `device`, shown through `renderer` (SDL's renderer on the
     * same device); both stay the caller's, and must outlive it.
     */
    SdlGpuRenderer(SDL_GPUDevice *device, SDL_Renderer *renderer) : _device(device), _renderer(renderer) {}
    ~SdlGpuRenderer() override;
    SdlGpuRenderer(const SdlGpuRenderer &) = delete;
    SdlGpuRenderer &operator=(const SdlGpuRenderer &) = delete;

    /** Makes the shaders, the frame of `width` x `height` and its depth buffer. */
    Error init(int width, int height);
    /**
     * Called after each frame is drawn into the window, before it's
     * presented (in the frame's coordinates): the backend's software cursor.
     */
    void setBeforePresent(std::function<void()> fn) { _beforePresent = std::move(fn); }

    // Re-present the last completed frame without advancing GPU simulation.
    void presentLastFrame();

    Error createTexture(int width, int height, const uint8_t *rgba, const gfx::TextureParams &params,
                        gfx::TextureId &out) override;
    Error createTexture(const gfx::TextureDesc &desc, const std::vector<const uint8_t *> &levels,
                        gfx::TextureId &out) override;
    /**
     * Decodes BC1 to BC3 to RGBA8 for the textures made after, even where
     * the device has the formats, as one without them does: for tests.
     */
    void setDecodeCompressed(bool decode) { _decodeCompressed = decode; }
    /** Whether textures of a format of blocks and a type would be kept as blocks on the GPU, not decoded. */
    bool storesBlocks(gfx::TextureFormat format, gfx::TextureType type) const;
    void destroyTexture(gfx::TextureId id) override;
    Error updateTextures(const std::vector<gfx::TextureRegion> &regions) override;
    Error createMesh(const std::vector<gfx::Vertex> &vertices, const std::vector<uint32_t> &indices,
                     gfx::MeshId &out) override;
    Error createMesh(const std::vector<gfx::Vertex> &vertices, const std::vector<uint32_t> &indices,
                     const std::vector<gfx::Tangent> &tangents, gfx::MeshId &out) override;
    void destroyMesh(gfx::MeshId id) override;
    Error setMeshIndices(gfx::MeshId id, const std::vector<uint32_t> &indices) override;
    Error setMeshVertices(gfx::MeshId id, const std::vector<gfx::Vertex> &vertices) override;
    Error setMeshVertices(gfx::MeshId id, const std::vector<gfx::Vertex> &vertices,
                          const std::vector<gfx::Tangent> &tangents) override;
    Error createIndexedMesh(gfx::MeshId vertices, const std::vector<uint32_t> &indices, gfx::MeshId &out) override;
    bool hasRenderTargets() const override { return true; }
    Error createRenderTarget(int width, int height, const gfx::RenderTargetParams &params,
                             gfx::TextureId &out) override;
    void setRenderTarget(gfx::TextureId target, const Color *clear) override;
    void copyTarget(gfx::TextureId to) override;
    bool hasPrograms() const override { return true; }
    Error createProgram(const gfx::ProgramDesc &desc, gfx::ProgramId &out) override;
    void destroyProgram(gfx::ProgramId id) override;
    int width() const override { return _width; }
    int height() const override { return _height; }
    std::string deviceName() const override;
    void setKeepFrame(bool keep) override { _keepFrame = keep; }
    void setFrameAlphaUnused(bool unused) override { _frameAlphaUnused = unused; }
    void beginFrame(const gfx::Mat4 &viewProj, const gfx::Vec3 &eye, Color clear) override;
    void draw(const gfx::DrawCall &call) override;
    void setDynamicLights(const std::vector<gfx::DynamicLight> &lights) override {
        _lights.assign(lights.begin(),
                       lights.begin() + std::min<ptrdiff_t>(ptrdiff_t(lights.size()), gfx::kMaxDynamicLights));
    }
    void setVolumeLights(const std::vector<gfx::DynamicLight> &lights) override {
        _volumes.assign(lights.begin(),
                        lights.begin() + std::min<ptrdiff_t>(ptrdiff_t(lights.size()), gfx::kMaxDynamicLights));
    }
    void setViewport(int x, int y, int w, int h) override;
    void setDepthRange(float maxDepth) override;
    void clearDepth() override;
    void clearDepthAndStencil() override;
    bool hasStencil() const override { return _hasStencil; }
    void setStencilMode(StencilMode mode) override;
    void setStencilLevel(uint8_t level) override;
    void setStencilReference(uint8_t ref) override;
    void setMirrored(bool mirrored) override { _mirrored = mirrored; }
    void setGamma(float gamma) override { _gamma = gamma > 0.05f ? gamma : 1.0f; }
    int setMultisampling(int samples) override;
    void setView(const gfx::Mat4 &viewProj, const gfx::Vec3 &eye) override {
        _viewProj = viewProj;
        _eye = eye;
    }
    void endFrame(const Surface *overlay) override;
    void captureNextFrame() override { _captureWanted = true; }
    bool takeCapture(std::vector<uint8_t> &rgba) override {
        if (_capture.empty())
            return false;
        rgba.swap(_capture);
        _capture.clear();
        return true;
    }

private:
    void capture(SDL_GPUTexture *frame);
    // The multisampled targets for _samples (none for 1), made again
    // when it changes; the pipelines go with them.
    bool makeMultisampleTargets();
    // A pass over where draws land (_target): cleared (with `clear`) or
    // kept, its depth cleared or kept, its stencil cleared or kept.
    SDL_GPURenderPass *beginPass(const SDL_FColor *clear, bool keepStencil, bool keepDepth = false);
    struct Texture {
        SDL_GPUTexture *texture = nullptr;
        SDL_GPUSampler *sampler = nullptr; // one of _samplers'
        gfx::TextureType type = gfx::TextureType::k2D;
        SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM; // as made, after any decoding
        // A render target's: its size, and its depth buffer if it has one.
        bool target = false;
        int w = 0;
        int h = 0;
        SDL_GPUTexture *depth = nullptr;
    };
    struct Mesh {
        SDL_GPUBuffer *vertices = nullptr;
        SDL_GPUBuffer *indices = nullptr;
        uint32_t indexBytes = 0;     // the index buffer's size
        uint32_t vertexBytes = 0;    // the vertex buffer's
        bool sharedVertices = false; // another mesh's (createIndexedMesh), its tangents too
        SDL_GPUBuffer *tangents = nullptr;
        uint32_t tangentBytes = 0;
        size_t tangentCount = 0; // as many vertices as setMeshVertices may give alone
    };
    // A mesh's buffers made from vertices, indices and, if given, tangents.
    Error makeMesh(const std::vector<gfx::Vertex> &vertices, const std::vector<uint32_t> &indices,
                   const std::vector<gfx::Tangent> *tangents, gfx::MeshId &out);
    // `bytes` of `data` into `buffer` (cycled) where they fit in its
    // `capacity`, else into a bigger one that replaces it.
    bool replaceBuffer(SDL_GPUBuffer *&buffer, uint32_t &capacity, SDL_GPUBufferUsageFlags usage, const void *data,
                       uint32_t bytes);
    struct Program {
        SDL_GPUShader *vertex = nullptr;
        SDL_GPUShader *fragment = nullptr;
        std::vector<gfx::TextureType> samplers;
        uint32_t vertexUniformBytes = 0;
        uint32_t fragmentUniformBytes = 0;
        bool tangents = false;
    };
    std::unordered_map<gfx::ProgramId, Program> _programs;
    // A shader from SPIR-V or Metal source, whichever the device takes.
    SDL_GPUShader *makeShader(SDL_GPUShaderStage stage, const gfx::ShaderCode &code, uint32_t samplers,
                              uint32_t uniformBuffers);
    void drawProgram(const gfx::DrawCall &call, const Program &program, const Mesh &mesh);

    // Copies `size` bytes into a GPU buffer, `cycle`: into a fresh copy of
    // the buffer if frames still on the GPU use it. Kept till flush(),
    // which sends all those waiting in one command buffer of their own
    // (done before any draw and at the frame's end, so draws see them).
    bool upload(const void *data, uint32_t size, SDL_GPUBuffer *buffer, bool cycle = false);
    bool flush();
    struct PendingUpload {
        SDL_GPUBuffer *buffer;
        uint32_t offset; // in _staging
        uint32_t size;
        bool cycle;
    };
    std::vector<PendingUpload> _pending;
    std::vector<uint8_t> _staging;
    SDL_GPUTransferBuffer *_transfer = nullptr;
    uint32_t _transferBytes = 0;
    // Command buffers in flight are kept few. SDL's Vulkan backend gives
    // every command buffer a descriptor-set cache from a pool, and returns
    // it only once the buffer is known to be done (when a frame is shown
    // or a fence waited for); a cache is never freed or shrunk, and the
    // pool hands them out in turn, so in time each grows to a whole
    // frame's draws. With Mesa's software driver every descriptor set is
    // a memory mapping of its own: hundreds of command buffers in flight
    // at a load (one SDL submits for every texture it creates, and one
    // for each texture's upload) meant hundreds of caches, and after a
    // few races more mappings than a process may have. So after
    // kTexturesPerWait textures made, the renderer waits for the GPU,
    // which lets SDL take back the command buffers done; and no more than
    // kFramesInFlight frames are on the GPU (beginFrame waits for the one
    // that many before it).
    static constexpr int kTexturesPerWait = 8;
    static constexpr int kFramesInFlight = 2;
    int _texturesUnwaited = 0;                        // made since the last wait for everything
    SDL_GPUFence *_frameFences[kFramesInFlight] = {}; // the last frames sent, by _frameIndex
    unsigned _frameIndex = 0;
    // The pipeline for a draw's state, stencil test and program (none: the
    // built-in shaders), in the pass there is.
    SDL_GPUGraphicsPipeline *pipeline(const gfx::DrawState &state, const gfx::StencilFunc &stencil,
                                      gfx::ProgramId programId, const Program *program);
    struct PipelineKey {
        uint32_t state; // packed DrawState, the stencil mode and the pass
        uint32_t stencil;
        gfx::ProgramId program;
        bool operator==(const PipelineKey &) const = default;
    };
    struct PipelineKeyHash {
        size_t operator()(const PipelineKey &k) const {
            return std::hash<uint64_t>()(uint64_t(k.state) << 32 ^ uint64_t(k.stencil) ^ uint64_t(k.program) << 7);
        }
    };

    SDL_GPUDevice *_device;
    SDL_Renderer *_renderer;
    int _width = 0;
    int _height = 0;
    SDL_GPUTextureFormat _depthFormat = SDL_GPU_TEXTUREFORMAT_D16_UNORM;
    bool _hasStencil = false;
    StencilMode _stencilMode = StencilMode::kNone;
    uint8_t _stencilRef = 3;    // kStencilMarks: both kinds of mark
    bool _stencilWhole = false; // a reference set this frame: written and compared whole
    uint8_t _stencilLevel = 1;  // the level modes' level
    bool _clearStencil = false; // clearDepth clears the marks too
    // The reference the pass compares with: the level modes' own, else _stencilRef.
    uint8_t currentStencilReference() const;
    // Sets the pass's reference for the stencil modes: what draws without
    // a StencilFunc of their own compare with.
    void setPassReference(uint8_t ref);
    uint8_t _modeReference = 0; // what setPassReference set last
    int _passReference = -1;    // the pass's now, as a draw's StencilFunc may leave it; -1: unknown
    bool _mirrored = false;
    bool _keepFrame = false;          // frames begin with the last one's contents
    bool _frameAlphaUnused = false;   // source-alpha blends share a pipeline (draw)
    SDL_GPUTexture *_color = nullptr; // the frame, wrapped by _colorView for the renderer
    SDL_GPUTexture *_depth = nullptr;
    // Multisampling: the count wanted, the count the targets have, and
    // those targets, resolved into _color at the end of each pass. The
    // passes over the frame use _passSamples (1 for the brightness pass).
    SDL_GPUSampleCount _wantSamples = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUSampleCount _samples = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUSampleCount _passSamples = SDL_GPU_SAMPLECOUNT_1;
    // Where draws land: the frame (0) or a render target, the size of
    // what the pass draws into, and whether it has a depth buffer.
    gfx::TextureId _target = 0;
    int _passW = 0;
    int _passH = 0;
    bool _passDepth = true;
    SDL_GPUTextureFormat _passFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    SDL_GPUTexture *_msaaColor = nullptr;
    SDL_GPUTexture *_msaaDepth = nullptr;
    SDL_Texture *_colorView = nullptr;
    SDL_Texture *_overlay = nullptr;
    std::function<void()> _beforePresent;
    bool _lastBrightened = false;
    bool _lastOverlay = false;
    bool _hasPresentedFrame = false;
    // The frame through the brightness curve, shown instead when it isn't
    // 1: drawn from the frame (a texture of it, _frameTexture) with a quad
    // over the whole of it.
    SDL_GPUViewport _viewport{};
    float _maxDepth = 1;
    float _gamma = 1;
    SDL_GPUTexture *_gammaFrame = nullptr;
    SDL_Texture *_gammaView = nullptr;
    gfx::TextureId _frameTexture = 0;
    bool _captureWanted = false;
    std::vector<uint8_t> _capture; // the frame kept by captureNextFrame()
    gfx::MeshId _screenQuad = 0;
    SDL_GPUShader *_vertexShader = nullptr;
    SDL_GPUShader *_fragmentShader = nullptr;
    // Whether updateTextures() may write a texture: a 2D one of RGBA8.
    bool updatable(gfx::TextureId id) const {
        auto it = _textures.find(id);
        return it != _textures.end() && it->second.type == gfx::TextureType::k2D &&
               it->second.format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    }
    // Made as first wanted, by their addressing and filtering.
    std::unordered_map<uint32_t, SDL_GPUSampler *> _samplers;
    SDL_GPUSampler *sampler(gfx::Address u, gfx::Address v, gfx::Address w, bool mipmaps, const gfx::TextureParams &p);
    bool _decodeCompressed = false;
    std::unordered_map<PipelineKey, SDL_GPUGraphicsPipeline *, PipelineKeyHash> _pipelines;
    std::unordered_map<gfx::TextureId, Texture> _textures;
    std::unordered_map<gfx::MeshId, Mesh> _meshes;
    uint32_t _nextId = 1;
    gfx::TextureId _white = 0;
    gfx::TextureId _whiteCube = 0; // bound where a stage's texture isn't a cube
    gfx::TextureId _whiteVolume = 0;

    // The frame being drawn.
    SDL_GPUCommandBuffer *_cmd = nullptr;
    SDL_GPURenderPass *_pass = nullptr;
    gfx::Mat4 _viewProj{};
    gfx::Vec3 _eye{};
    SDL_GPUGraphicsPipeline *_boundPipeline = nullptr;
    gfx::MeshId _boundMesh = 0;
    // the vertex buffers' bindings, in vertices
    int32_t _boundOffset = 0;
    int32_t _boundOldOffset = 0;
    std::vector<gfx::DynamicLight> _lights;
    std::vector<gfx::DynamicLight> _volumes;
};

} // namespace reluva
