// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/graphics/sdl3/sdl_gpu.h"
#include "backends/graphics/sdl3/shaders/compiled.h"
#include "graphics/bc_decode.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <span>
#include <string>
#include <vector>

namespace reluva {

namespace {

constexpr uint8_t kStencilMarks = 3; // the stencil reference: a mirror's mark (1) and the sky's (2)

Error sdlError(const char *what) {
    return Error::fail(std::string(what) + ": " + SDL_GetError());
}

// The layouts of draw.vert's and draw.frag's uniform blocks (std140).
struct DeformUniforms {
    float a[4];
    float b[4];
    float c[4];
};
struct VertexUniforms {
    float viewProj[16];
    float model[16];
    float eye[4];
    float preRow0[4];
    float preRow1[4];
    float postRow0[4];
    float postRow1[4];
    float turb[4];
    float texVec0[4];
    float texVec1[4];
    float color[4];
    float mode[4];
    float mode2[4];
    float fogPlane[4];
    float ambient[4];
    float directed[4];
    float lightDir[4];
    DeformUniforms deforms[2];
    float fillColor[2][4];
    float fillDir[2][4];
    float matAmbient[4]; // w: 1 to light as Direct3D does
    float matEmissive[4];
    float linearFog[4]; // x, y: where the fog starts and is complete (y 0: none); z: 1 for screenDepth;
                        // w: 1 for specularFromNormal
    float vlPos[gfx::kMaxVertexLights][4];   // xyz, radius
    float vlColor[gfx::kMaxVertexLights][4]; // rgb
    float vlParams[4];                       // count, scale, specular
};
struct FragmentUniforms {
    float params[4];
    float fog[4];   // rgb, and DrawCall::tableFog (-1: vertex fog)
    float blend[4]; // blendOut's factors (draw); z, w: AlphaTest::kCompare's function and reference (0-255)
    float lightCount[4];
    float lightPos[gfx::kMaxDynamicLights][4]; // xyz, radius
    float lightColor[gfx::kMaxDynamicLights][4];
    float linearFogColor[4];
    float stages[gfx::kMaxTextures - 1][4]; // the colour's and alpha's StageOp, the StageCoord, the texture's type
    float stageW[4];                        // each stage's TextureStage::w
};
// The fragment shader's samplers: the first texture and the stages' as 2D
// textures, then the stages' again as cubes, then as volumes.
constexpr int kStages = gfx::kMaxTextures - 1;
constexpr uint32_t kSamplers = gfx::kMaxTextures + 2 * kStages;

SDL_GPUSamplerAddressMode addressMode(gfx::Address a) {
    return a == gfx::Address::kClamp    ? SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE
           : a == gfx::Address::kMirror ? SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT
                                        : SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
}

SDL_GPUTextureFormat sdlFormat(gfx::TextureFormat f) {
    switch (f) {
    case gfx::TextureFormat::kBc1:
        return SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM;
    case gfx::TextureFormat::kBc2:
        return SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM;
    case gfx::TextureFormat::kBc3:
        return SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM;
    case gfx::TextureFormat::kR32Float:
        return SDL_GPU_TEXTUREFORMAT_R32_FLOAT;
    case gfx::TextureFormat::kRgba16Float:
        return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    case gfx::TextureFormat::kRgba8:
        break;
    }
    return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
}

SDL_GPUTextureType sdlType(gfx::TextureType t) {
    return t == gfx::TextureType::kCube     ? SDL_GPU_TEXTURETYPE_CUBE
           : t == gfx::TextureType::kVolume ? SDL_GPU_TEXTURETYPE_3D
                                            : SDL_GPU_TEXTURETYPE_2D;
}

SDL_GPUBlendFactor blendFactor(gfx::Blend b) {
    switch (b) {
    case gfx::Blend::kZero:
        return SDL_GPU_BLENDFACTOR_ZERO;
    case gfx::Blend::kOne:
        return SDL_GPU_BLENDFACTOR_ONE;
    case gfx::Blend::kSrcColor:
        return SDL_GPU_BLENDFACTOR_SRC_COLOR;
    case gfx::Blend::kOneMinusSrcColor:
        return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
    case gfx::Blend::kDstColor:
        return SDL_GPU_BLENDFACTOR_DST_COLOR;
    case gfx::Blend::kOneMinusDstColor:
        return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR;
    case gfx::Blend::kSrcAlpha:
        return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    case gfx::Blend::kOneMinusSrcAlpha:
        return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    case gfx::Blend::kDstAlpha:
        return SDL_GPU_BLENDFACTOR_DST_ALPHA;
    case gfx::Blend::kOneMinusDstAlpha:
        return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA;
    }
    return SDL_GPU_BLENDFACTOR_ONE;
}

void waitAndRelease(SDL_GPUDevice *device, SDL_GPUFence *&fence) {
    if (!fence)
        return;
    SDL_WaitForGPUFences(device, true, &fence, 1);
    SDL_ReleaseGPUFence(device, fence);
    fence = nullptr;
}

uint32_t packState(const gfx::DrawState &s) {
    return uint32_t(s.src) | uint32_t(s.dst) << 4 | uint32_t(s.depthTest) << 8 | uint32_t(s.depthWrite) << 9 |
           uint32_t(s.cull) << 10 | uint32_t(s.depthEqual) << 12 | uint32_t(s.depthBias) << 13 |
           uint32_t(s.depthLess) << 14;
}

} // namespace

SdlGpuRenderer::~SdlGpuRenderer() {
    flush();
    if (_cmd) {
        if (_pass)
            SDL_EndGPURenderPass(_pass);
        SDL_SubmitGPUCommandBuffer(_cmd);
    }
    // Nothing may still be using the resources.
    SDL_WaitForGPUIdle(_device);
    for (SDL_GPUFence *&f : _frameFences)
        waitAndRelease(_device, f);
    _textures.erase(_frameTexture); // the frame itself, released below
    for (auto &[id, t] : _textures) {
        SDL_ReleaseGPUTexture(_device, t.texture);
        if (t.depth)
            SDL_ReleaseGPUTexture(_device, t.depth);
    }
    for (auto &[id, m] : _meshes) {
        if (!m.sharedVertices) {
            SDL_ReleaseGPUBuffer(_device, m.vertices);
            if (m.tangents)
                SDL_ReleaseGPUBuffer(_device, m.tangents);
        }
        SDL_ReleaseGPUBuffer(_device, m.indices);
    }
    if (_transfer)
        SDL_ReleaseGPUTransferBuffer(_device, _transfer);
    for (auto &[key, p] : _pipelines)
        SDL_ReleaseGPUGraphicsPipeline(_device, p);
    for (auto &[key, s] : _samplers)
        if (s)
            SDL_ReleaseGPUSampler(_device, s);
    for (auto &[id, p] : _programs) {
        SDL_ReleaseGPUShader(_device, p.vertex);
        SDL_ReleaseGPUShader(_device, p.fragment);
    }
    if (_vertexShader)
        SDL_ReleaseGPUShader(_device, _vertexShader);
    if (_fragmentShader)
        SDL_ReleaseGPUShader(_device, _fragmentShader);
    if (_overlay)
        SDL_DestroyTexture(_overlay);
    if (_colorView)
        SDL_DestroyTexture(_colorView);
    if (_gammaView)
        SDL_DestroyTexture(_gammaView);
    if (_gammaFrame)
        SDL_ReleaseGPUTexture(_device, _gammaFrame);
    if (_color)
        SDL_ReleaseGPUTexture(_device, _color);
    if (_depth)
        SDL_ReleaseGPUTexture(_device, _depth);
    if (_msaaColor)
        SDL_ReleaseGPUTexture(_device, _msaaColor);
    if (_msaaDepth)
        SDL_ReleaseGPUTexture(_device, _msaaDepth);
}

int SdlGpuRenderer::setMultisampling(int samples) {
    // The most the device has for both the frame's format and the depth's.
    _wantSamples = SDL_GPU_SAMPLECOUNT_1;
    for (SDL_GPUSampleCount c : {SDL_GPU_SAMPLECOUNT_4, SDL_GPU_SAMPLECOUNT_2}) {
        const int n = c == SDL_GPU_SAMPLECOUNT_4 ? 4 : 2;
        if (n <= samples && SDL_GPUTextureSupportsSampleCount(_device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, c) &&
            SDL_GPUTextureSupportsSampleCount(_device, _depthFormat, c)) {
            _wantSamples = c;
            break;
        }
    }
    return _wantSamples == SDL_GPU_SAMPLECOUNT_4 ? 4 : _wantSamples == SDL_GPU_SAMPLECOUNT_2 ? 2 : 1;
}

bool SdlGpuRenderer::makeMultisampleTargets() {
    // Released once the GPU is done with them.
    if (_msaaColor)
        SDL_ReleaseGPUTexture(_device, _msaaColor);
    if (_msaaDepth)
        SDL_ReleaseGPUTexture(_device, _msaaDepth);
    _msaaColor = _msaaDepth = nullptr;
    for (auto &[key, p] : _pipelines)
        if (p)
            SDL_ReleaseGPUGraphicsPipeline(_device, p);
    _pipelines.clear();
    _samples = _wantSamples;
    if (_samples == SDL_GPU_SAMPLECOUNT_1)
        return true;
    SDL_GPUTextureCreateInfo ci{};
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ci.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    ci.width = uint32_t(_width);
    ci.height = uint32_t(_height);
    ci.layer_count_or_depth = 1;
    ci.num_levels = 1;
    ci.sample_count = _samples;
    _msaaColor = SDL_CreateGPUTexture(_device, &ci);
    ci.format = _depthFormat;
    ci.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    _msaaDepth = SDL_CreateGPUTexture(_device, &ci);
    if (_msaaColor && _msaaDepth)
        return true;
    SDL_Log("Cannot create the multisampled frame: %s", SDL_GetError());
    if (_msaaColor)
        SDL_ReleaseGPUTexture(_device, _msaaColor);
    if (_msaaDepth)
        SDL_ReleaseGPUTexture(_device, _msaaDepth);
    _msaaColor = _msaaDepth = nullptr;
    _samples = _wantSamples = SDL_GPU_SAMPLECOUNT_1;
    return false;
}

SDL_GPURenderPass *SdlGpuRenderer::beginPass(const SDL_FColor *clear, bool keepStencil, bool keepDepth) {
    SDL_GPUColorTargetInfo color{};
    color.load_op = clear ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    if (clear)
        color.clear_color = *clear;
    SDL_GPUDepthStencilTargetInfo depth{};
    auto target = _target ? _textures.find(_target) : _textures.end();
    if (target != _textures.end()) {
        color.texture = target->second.texture;
        color.store_op = SDL_GPU_STOREOP_STORE;
        depth.texture = target->second.depth;
        _passFormat = target->second.format;
        _passSamples = SDL_GPU_SAMPLECOUNT_1;
        _passW = target->second.w;
        _passH = target->second.h;
    } else if (_msaaColor) {
        // Drawn multisampled and resolved into the frame; the samples are
        // kept too, for a pass that goes on after clearDepth().
        color.texture = _msaaColor;
        color.resolve_texture = _color;
        color.store_op = SDL_GPU_STOREOP_RESOLVE_AND_STORE;
        depth.texture = _msaaDepth;
        _passSamples = _samples;
    } else {
        color.texture = _color;
        color.store_op = SDL_GPU_STOREOP_STORE;
        depth.texture = _depth;
        _passSamples = _samples;
    }
    if (target == _textures.end()) {
        _passW = _width;
        _passH = _height;
        _passFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    }
    _passDepth = depth.texture != nullptr;
    // Depth is stored, for a pass that goes on after a render target's.
    depth.clear_depth = 1.0f;
    depth.load_op = keepDepth ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_STORE;
    depth.clear_stencil = 0;
    depth.stencil_load_op = !_hasStencil  ? SDL_GPU_LOADOP_DONT_CARE
                            : keepStencil ? SDL_GPU_LOADOP_LOAD
                                          : SDL_GPU_LOADOP_CLEAR;
    depth.stencil_store_op = _hasStencil ? SDL_GPU_STOREOP_STORE : SDL_GPU_STOREOP_DONT_CARE;
    _passReference = -1;
    return SDL_BeginGPURenderPass(_cmd, &color, 1, _passDepth ? &depth : nullptr);
}

SDL_GPUShader *SdlGpuRenderer::makeShader(SDL_GPUShaderStage stage, const gfx::ShaderCode &code, uint32_t samplers,
                                          uint32_t uniformBuffers) {
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(_device);
    SDL_GPUShaderCreateInfo info{};
    info.stage = stage;
    info.num_samplers = samplers;
    info.num_uniform_buffers = uniformBuffers;
    if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
        info.code = code.spirv;
        info.code_size = code.spirvSize;
        info.entrypoint = "main";
    } else if (formats & SDL_GPU_SHADERFORMAT_MSL) {
        info.format = SDL_GPU_SHADERFORMAT_MSL;
        info.code = reinterpret_cast<const uint8_t *>(code.msl);
        info.code_size = std::strlen(code.msl);
        info.entrypoint = "main0";
    } else {
        return nullptr;
    }
    return SDL_CreateGPUShader(_device, &info);
}

Error SdlGpuRenderer::createProgram(const gfx::ProgramDesc &desc, gfx::ProgramId &out) {
    out = 0;
    if (Error err = gfx::checkProgram(desc))
        return err;
    Program p;
    p.samplers = desc.samplers;
    p.vertexUniformBytes = desc.vertexUniformBytes;
    p.fragmentUniformBytes = desc.fragmentUniformBytes;
    p.tangents = desc.tangents;
    // The vertex shader's ProgramView, then the engine's block.
    p.vertex = makeShader(SDL_GPU_SHADERSTAGE_VERTEX, desc.vertex, 0, desc.vertexUniformBytes > 0 ? 2 : 1);
    p.fragment = makeShader(SDL_GPU_SHADERSTAGE_FRAGMENT, desc.fragment, uint32_t(desc.samplers.size()),
                            desc.fragmentUniformBytes > 0 ? 1 : 0);
    if (!p.vertex || !p.fragment) {
        Error err = sdlError("Cannot create a program's shaders");
        if (p.vertex)
            SDL_ReleaseGPUShader(_device, p.vertex);
        if (p.fragment)
            SDL_ReleaseGPUShader(_device, p.fragment);
        return err;
    }
    out = _nextId++;
    _programs[out] = std::move(p);
    return Error::success();
}

void SdlGpuRenderer::destroyProgram(gfx::ProgramId id) {
    auto it = _programs.find(id);
    if (it == _programs.end())
        return;
    // SDL keeps them until the frames that use them are done.
    for (auto p = _pipelines.begin(); p != _pipelines.end();) {
        if (p->first.program != id) {
            ++p;
            continue;
        }
        if (p->second) {
            if (p->second == _boundPipeline)
                _boundPipeline = nullptr;
            SDL_ReleaseGPUGraphicsPipeline(_device, p->second);
        }
        p = _pipelines.erase(p);
    }
    SDL_ReleaseGPUShader(_device, it->second.vertex);
    SDL_ReleaseGPUShader(_device, it->second.fragment);
    _programs.erase(it);
}

Error SdlGpuRenderer::init(int width, int height) {
    _width = width;
    _height = height;

    _vertexShader =
        makeShader(SDL_GPU_SHADERSTAGE_VERTEX,
                   {shaders::kDrawVertexSpirv, sizeof(shaders::kDrawVertexSpirv), shaders::kDrawVertexMsl}, 0, 1);
    _fragmentShader = makeShader(
        SDL_GPU_SHADERSTAGE_FRAGMENT,
        {shaders::kDrawFragmentSpirv, sizeof(shaders::kDrawFragmentSpirv), shaders::kDrawFragmentMsl}, kSamplers, 1);
    if (!_vertexShader || !_fragmentShader)
        return sdlError("Cannot create the 3D shaders");

    // The sampler every texture made before with a (clamped) sampler of
    // its own uses, made now so that a device without samplers fails here.
    gfx::TextureParams none;
    none.mipmaps = false;
    if (!sampler(gfx::Address::kClamp, gfx::Address::kClamp, gfx::Address::kClamp, false, none))
        return sdlError("Cannot create a sampler");

    // The frame and its depth buffer.
    SDL_GPUTextureCreateInfo ci{};
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ci.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ci.width = uint32_t(width);
    ci.height = uint32_t(height);
    ci.layer_count_or_depth = 1;
    ci.num_levels = 1;
    _color = SDL_CreateGPUTexture(_device, &ci);
    if (!_color)
        return sdlError("Cannot create the 3D frame");
    // Depth with a stencil (for mirrors and portals) if the device has one.
    for (SDL_GPUTextureFormat f : {SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT, SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT,
                                   SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM}) {
        if (SDL_GPUTextureSupportsFormat(_device, f, SDL_GPU_TEXTURETYPE_2D,
                                         SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
            _depthFormat = f;
            _hasStencil = f == SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT || f == SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT;
            break;
        }
    }
    ci.format = _depthFormat;
    ci.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    _depth = SDL_CreateGPUTexture(_device, &ci);
    if (!_depth)
        return sdlError("Cannot create the depth buffer");

    // The renderer shows the frame through a texture wrapping it.
    const SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_RGBA32);
    SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_STATIC);
    SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, width);
    SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, height);
    SDL_SetPointerProperty(props, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, _color);
    _colorView = SDL_CreateTextureWithProperties(_renderer, props);
    SDL_DestroyProperties(props);
    if (!_colorView)
        return sdlError("Cannot show the 3D frame");
    SDL_SetTextureBlendMode(_colorView, SDL_BLENDMODE_NONE);

    // The brightness pass: a second frame, the first as a texture to draw
    // from, and a quad covering it (clip space; v down the frame).
    ci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ci.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    _gammaFrame = SDL_CreateGPUTexture(_device, &ci);
    if (!_gammaFrame)
        return sdlError("Cannot create the 3D frame");
    const SDL_PropertiesID gprops = SDL_CreateProperties();
    SDL_SetNumberProperty(gprops, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_RGBA32);
    SDL_SetNumberProperty(gprops, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_STATIC);
    SDL_SetNumberProperty(gprops, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, width);
    SDL_SetNumberProperty(gprops, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, height);
    SDL_SetPointerProperty(gprops, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, _gammaFrame);
    _gammaView = SDL_CreateTextureWithProperties(_renderer, gprops);
    SDL_DestroyProperties(gprops);
    if (!_gammaView)
        return sdlError("Cannot show the 3D frame");
    SDL_SetTextureBlendMode(_gammaView, SDL_BLENDMODE_NONE);
    _frameTexture = _nextId++;
    _textures[_frameTexture] =
        Texture{_color, sampler(gfx::Address::kClamp, gfx::Address::kClamp, gfx::Address::kClamp, false, none)};

    _overlay = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!_overlay)
        return sdlError("Cannot create the overlay");
    SDL_SetTextureBlendMode(_overlay, SDL_BLENDMODE_BLEND);
    // Sharp pixels, the same size each at a scale that isn't whole (nearest
    // makes a one-pixel stroke one pixel or two by where it falls).
    SDL_SetTextureScaleMode(_overlay, SDL_SCALEMODE_PIXELART);

    const uint8_t white[4] = {255, 255, 255, 255};
    gfx::TextureParams wp;
    wp.mipmaps = false;
    if (Error err = createTexture(1, 1, white, wp, _white))
        return err;
    gfx::TextureDesc whiteDesc;
    whiteDesc.sampling = wp;
    whiteDesc.width = whiteDesc.height = 1;
    whiteDesc.type = gfx::TextureType::kCube;
    if (Error err = createTexture(whiteDesc, std::vector<const uint8_t *>(6, white), _whiteCube))
        return err;
    whiteDesc.type = gfx::TextureType::kVolume;
    if (Error err = createTexture(whiteDesc, {white}, _whiteVolume))
        return err;
    std::vector<gfx::Vertex> quad(4);
    const float corners[4][4] = {{-1, -1, 0, 1}, {1, -1, 1, 1}, {1, 1, 1, 0}, {-1, 1, 0, 0}};
    for (size_t i = 0; i < 4; ++i) {
        quad[i].pos[0] = corners[i][0];
        quad[i].pos[1] = corners[i][1];
        quad[i].uv[0] = corners[i][2];
        quad[i].uv[1] = corners[i][3];
        quad[i].normal[2] = 1;
        std::fill(std::begin(quad[i].color), std::end(quad[i].color), uint8_t(255));
    }
    return createMesh(quad, {0, 1, 2, 0, 2, 3}, _screenQuad);
}

void SdlGpuRenderer::setViewport(int x, int y, int w, int h) {
    if (!_pass)
        return;
    SDL_GPUViewport v{};
    v.x = float(w > 0 && h > 0 ? x : 0);
    v.y = float(w > 0 && h > 0 ? y : 0);
    v.w = float(w > 0 && h > 0 ? w : _passW);
    v.h = float(w > 0 && h > 0 ? h : _passH);
    v.min_depth = 0;
    v.max_depth = _maxDepth;
    _viewport = v;
    SDL_SetGPUViewport(_pass, &v);
}

void SdlGpuRenderer::setDepthRange(float maxDepth) {
    maxDepth = std::clamp(maxDepth, 0.01f, 1.0f);
    if (maxDepth == _maxDepth)
        return;
    _maxDepth = maxDepth;
    if (!_pass)
        return;
    if (_viewport.w <= 0 || _viewport.h <= 0)
        _viewport = {0, 0, float(_passW), float(_passH), 0, 1};
    _viewport.max_depth = _maxDepth;
    SDL_SetGPUViewport(_pass, &_viewport);
}

void SdlGpuRenderer::clearDepthAndStencil() {
    _clearStencil = true;
    clearDepth();
    _clearStencil = false;
}

void SdlGpuRenderer::clearDepth() {
    if (!_pass || !_cmd)
        return;
    // A new pass over the same frame: its colours kept, its depth cleared,
    // the marks kept.
    SDL_EndGPURenderPass(_pass);
    _pass = beginPass(nullptr, !_clearStencil);
    _boundPipeline = nullptr;
    _boundMesh = 0;
    if (_pass && _viewport.w > 0 && _viewport.h > 0)
        SDL_SetGPUViewport(_pass, &_viewport);
    if (_pass)
        setPassReference(currentStencilReference());
}

void SdlGpuRenderer::setStencilMode(StencilMode mode) {
    if (!_hasStencil)
        return;
    _stencilMode = mode;
    if (_pass)
        setPassReference(currentStencilReference());
}

void SdlGpuRenderer::setStencilLevel(uint8_t level) {
    _stencilLevel = level;
    if (_pass && _hasStencil)
        setPassReference(currentStencilReference());
}

uint8_t SdlGpuRenderer::currentStencilReference() const {
    switch (_stencilMode) {
    case StencilMode::kLevelMark:
        return uint8_t(_stencilLevel - 1);
    case StencilMode::kOnce:
        return 1;
    case StencilMode::kLevelInside:
    case StencilMode::kUnmark:
        return _stencilLevel;
    default:
        return _stencilRef;
    }
}

void SdlGpuRenderer::setPassReference(uint8_t ref) {
    SDL_SetGPUStencilReference(_pass, ref);
    _modeReference = ref;
    _passReference = ref;
}

void SdlGpuRenderer::setStencilReference(uint8_t ref) {
    _stencilRef = ref;
    _stencilWhole = true;
    if (_pass)
        setPassReference(ref);
}

bool SdlGpuRenderer::upload(const void *data, uint32_t size, SDL_GPUBuffer *buffer, bool cycle) {
    if (size == 0)
        return true;
    const auto offset = uint32_t(_staging.size());
    const auto *bytes = static_cast<const uint8_t *>(data);
    _staging.insert(_staging.end(), bytes, bytes + size);
    _pending.push_back({buffer, offset, size, cycle});
    return true;
}

bool SdlGpuRenderer::flush() {
    if (_pending.empty())
        return true;
    const auto size = uint32_t(_staging.size());
    if (!_transfer || _transferBytes < size) {
        if (_transfer)
            SDL_ReleaseGPUTransferBuffer(_device, _transfer);
        SDL_GPUTransferBufferCreateInfo ti{};
        ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        ti.size = std::max(size + size / 2, uint32_t(1) << 20);
        _transfer = SDL_CreateGPUTransferBuffer(_device, &ti);
        _transferBytes = _transfer ? ti.size : 0;
    }
    bool ok = _transfer != nullptr;
    // Cycled as it's mapped: the last frame's copies may still be reading it.
    void *mapped = ok ? SDL_MapGPUTransferBuffer(_device, _transfer, true) : nullptr;
    ok = mapped != nullptr;
    SDL_GPUCommandBuffer *cmd = ok ? SDL_AcquireGPUCommandBuffer(_device) : nullptr;
    if (mapped) {
        std::memcpy(mapped, _staging.data(), size);
        SDL_UnmapGPUTransferBuffer(_device, _transfer);
    }
    if (cmd) {
        SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
        for (const PendingUpload &u : _pending) {
            SDL_GPUTransferBufferLocation src{};
            src.transfer_buffer = _transfer;
            src.offset = u.offset;
            SDL_GPUBufferRegion dst{};
            dst.buffer = u.buffer;
            dst.size = u.size;
            SDL_UploadToGPUBuffer(copy, &src, &dst, u.cycle);
        }
        SDL_EndGPUCopyPass(copy);
        ok = SDL_SubmitGPUCommandBuffer(cmd);
    } else {
        ok = false;
    }
    _pending.clear();
    _staging.clear();
    // Bound buffers may have been cycled: bound again on the next draw.
    _boundMesh = 0;
    return ok;
}

Error SdlGpuRenderer::createTexture(int width, int height, const uint8_t *rgba, const gfx::TextureParams &params,
                                    gfx::TextureId &out) {
    out = 0;
    if (width <= 0 || height <= 0)
        return Error::fail("Empty texture");
    int levels = 1;
    if (params.mipmaps)
        while ((std::max(width, height) >> levels) > 0)
            ++levels;
    SDL_GPUTextureCreateInfo ci{};
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ci.width = uint32_t(width);
    ci.height = uint32_t(height);
    ci.layer_count_or_depth = 1;
    ci.num_levels = uint32_t(levels);
    SDL_GPUTexture *tex = SDL_CreateGPUTexture(_device, &ci);
    if (!tex)
        return sdlError("Cannot create a texture");

    // Every level made here, each pixel the average of the 2x2 above it
    // (a lone row or column halves along the other side only), and all
    // uploaded: a level left to the GPU to fill may keep whatever the
    // memory held before.
    struct Level {
        int w;
        int h;
        uint32_t offset;
    };
    std::vector<Level> chain;
    uint32_t size = 0;
    for (int l = 0, w = width, h = height; l < levels; ++l, w = std::max(w / 2, 1), h = std::max(h / 2, 1)) {
        chain.push_back({w, h, size});
        size += uint32_t(w) * uint32_t(h) * 4;
    }
    SDL_GPUTransferBufferCreateInfo ti{};
    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    ti.size = size;
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(_device, &ti);
    auto *mapped = static_cast<uint8_t *>(tb ? SDL_MapGPUTransferBuffer(_device, tb, false) : nullptr);
    if (!mapped) {
        if (tb)
            SDL_ReleaseGPUTransferBuffer(_device, tb);
        SDL_ReleaseGPUTexture(_device, tex);
        return sdlError("Cannot upload a texture");
    }
    std::memcpy(mapped, rgba, size_t(width) * size_t(height) * 4);
    for (size_t l = 1; l < chain.size(); ++l) {
        const Level &up = chain[l - 1];
        const Level &lv = chain[l];
        const uint8_t *in = mapped + up.offset;
        uint8_t *px = mapped + lv.offset;
        const int sx = up.w > 1 ? 2 : 1;
        const int sy = up.h > 1 ? 2 : 1;
        const int n = sx * sy;
        for (int y = 0; y < lv.h; ++y)
            for (int x = 0; x < lv.w; ++x)
                for (int c = 0; c < 4; ++c) {
                    int sum = 0;
                    for (int dy = 0; dy < sy; ++dy)
                        for (int dx = 0; dx < sx; ++dx)
                            sum += in[((y * sy + dy) * up.w + x * sx + dx) * 4 + c];
                    px[(y * lv.w + x) * 4 + c] = uint8_t((sum + n / 2) / n);
                }
    }
    SDL_UnmapGPUTransferBuffer(_device, tb);

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(_device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    for (size_t l = 0; l < chain.size(); ++l) {
        SDL_GPUTextureTransferInfo src{};
        src.transfer_buffer = tb;
        src.offset = chain[l].offset;
        SDL_GPUTextureRegion dst{};
        dst.texture = tex;
        dst.mip_level = uint32_t(l);
        dst.w = uint32_t(chain[l].w);
        dst.h = uint32_t(chain[l].h);
        dst.d = 1;
        SDL_UploadToGPUTexture(copy, &src, &dst, false);
    }
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(_device, tb);
    // SDL submitted a command buffer of its own to make the texture, and
    // the upload is another: let it take them back now and then.
    if (++_texturesUnwaited >= kTexturesPerWait) {
        SDL_WaitForGPUIdle(_device);
        _texturesUnwaited = 0;
    }

    const gfx::Address a = params.clamp ? gfx::Address::kClamp : gfx::Address::kWrap;
    SDL_GPUSampler *samp = sampler(a, a, a, levels > 1, params);
    if (!samp) {
        SDL_ReleaseGPUTexture(_device, tex);
        return sdlError("Cannot create a sampler");
    }
    out = _nextId++;
    _textures[out] = {tex, samp};
    return Error::success();
}

SDL_GPUSampler *SdlGpuRenderer::sampler(gfx::Address u, gfx::Address v, gfx::Address w, bool mipmaps,
                                        const gfx::TextureParams &p) {
    const uint32_t key = uint32_t(u) | uint32_t(v) << 2 | uint32_t(w) << 4 | uint32_t(mipmaps) << 6 |
                         uint32_t(p.nearest) << 7 | uint32_t(p.mipNearest) << 8 | uint32_t(p.anisotropic) << 9;
    if (auto it = _samplers.find(key); it != _samplers.end())
        return it->second;
    SDL_GPUSamplerCreateInfo info{};
    info.min_filter = info.mag_filter = p.nearest ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
    info.mipmap_mode = p.nearest || p.mipNearest ? SDL_GPU_SAMPLERMIPMAPMODE_NEAREST : SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    info.address_mode_u = addressMode(u);
    info.address_mode_v = addressMode(v);
    info.address_mode_w = addressMode(w);
    info.max_lod = mipmaps ? 1000.0f : 0.0f;
    // Sharper textures seen at a slant; every Vulkan and Metal device
    // SDL takes has it.
    info.enable_anisotropy = p.anisotropic && mipmaps;
    info.max_anisotropy = 16.0f;
    SDL_GPUSampler *made = SDL_CreateGPUSampler(_device, &info);
    if (made)
        _samplers[key] = made;
    return made;
}

bool SdlGpuRenderer::storesBlocks(gfx::TextureFormat format, gfx::TextureType type) const {
    return gfx::isCompressed(format) && !_decodeCompressed &&
           SDL_GPUTextureSupportsFormat(_device, sdlFormat(format), sdlType(type), SDL_GPU_TEXTUREUSAGE_SAMPLER);
}

Error SdlGpuRenderer::createTexture(const gfx::TextureDesc &desc, const std::vector<const uint8_t *> &levels,
                                    gfx::TextureId &out) {
    out = 0;
    if (Error err = gfx::checkTexture(desc, levels))
        return err;
    if (desc.type != gfx::TextureType::k2D &&
        (desc.format == gfx::TextureFormat::kR32Float || desc.format == gfx::TextureFormat::kRgba16Float))
        return Error::fail("Float textures are 2D");
    SDL_GPUTextureCreateInfo ci{};
    ci.type = sdlType(desc.type);
    ci.format = sdlFormat(desc.format);
    ci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ci.width = uint32_t(desc.width);
    ci.height = uint32_t(desc.height);
    ci.layer_count_or_depth = desc.type == gfx::TextureType::kCube ? 6 : uint32_t(desc.depth);
    ci.num_levels = uint32_t(desc.levels);
    // Blocks the device hasn't (or a top level not of whole blocks, which
    // SDL refuses) are decoded here.
    const bool decode = gfx::isCompressed(desc.format) &&
                        (desc.width % 4 != 0 || desc.height % 4 != 0 || !storesBlocks(desc.format, desc.type));
    const gfx::TextureFormat stored = decode ? gfx::TextureFormat::kRgba8 : desc.format;
    if (decode)
        ci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    SDL_GPUSampler *samp = sampler(desc.u, desc.v, desc.w, desc.levels > 1, desc.sampling);
    if (!samp)
        return sdlError("Cannot create a sampler");
    SDL_GPUTexture *tex = SDL_CreateGPUTexture(_device, &ci);
    if (!tex)
        return sdlError("Cannot create a texture");

    // Each face's levels, face by face, laid one after another.
    const size_t faces = levels.size() / size_t(desc.levels);
    auto sizeOf = [&](int level, gfx::TextureFormat f) {
        return gfx::textureBytes(f, gfx::levelSize(desc.width, level), gfx::levelSize(desc.height, level),
                                 desc.type == gfx::TextureType::kVolume ? gfx::levelSize(desc.depth, level) : 1);
    };
    size_t size = 0;
    for (int l = 0; l < desc.levels; ++l)
        size += sizeOf(l, stored) * faces;
    SDL_GPUTransferBufferCreateInfo ti{};
    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    ti.size = uint32_t(size);
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(_device, &ti);
    auto *mapped = static_cast<uint8_t *>(tb ? SDL_MapGPUTransferBuffer(_device, tb, false) : nullptr);
    if (!mapped) {
        if (tb)
            SDL_ReleaseGPUTransferBuffer(_device, tb);
        SDL_ReleaseGPUTexture(_device, tex);
        return sdlError("Cannot upload a texture");
    }
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(_device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    uint32_t offset = 0;
    for (size_t face = 0; face < faces; ++face)
        for (int l = 0; l < desc.levels; ++l) {
            const int w = gfx::levelSize(desc.width, l);
            const int h = gfx::levelSize(desc.height, l);
            const int d = desc.type == gfx::TextureType::kVolume ? gfx::levelSize(desc.depth, l) : 1;
            const uint8_t *from = levels[face * size_t(desc.levels) + size_t(l)];
            if (decode)
                gfx::decodeLevel(desc.format, w, h, d, from, mapped + offset);
            else
                std::memcpy(mapped + offset, from, sizeOf(l, stored));
            SDL_GPUTextureTransferInfo src{};
            src.transfer_buffer = tb;
            src.offset = offset;
            SDL_GPUTextureRegion dst{};
            dst.texture = tex;
            dst.mip_level = uint32_t(l);
            dst.layer = uint32_t(face);
            dst.w = uint32_t(w);
            dst.h = uint32_t(h);
            dst.d = uint32_t(d);
            SDL_UploadToGPUTexture(copy, &src, &dst, false);
            offset += uint32_t(sizeOf(l, stored));
        }
    SDL_UnmapGPUTransferBuffer(_device, tb);
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(_device, tb);
    if (++_texturesUnwaited >= kTexturesPerWait) {
        SDL_WaitForGPUIdle(_device);
        _texturesUnwaited = 0;
    }
    out = _nextId++;
    Texture t;
    t.texture = tex;
    t.sampler = samp;
    t.type = desc.type;
    t.format = ci.format;
    _textures[out] = t;
    return Error::success();
}

Error SdlGpuRenderer::updateTextures(const std::vector<gfx::TextureRegion> &regions) {
    // One transfer buffer holding them all, copied in one pass.
    uint32_t size = 0;
    for (const gfx::TextureRegion &r : regions)
        if (r.w > 0 && r.h > 0 && updatable(r.texture))
            size += uint32_t(r.w) * uint32_t(r.h) * 4;
    if (size == 0)
        return Error::success();
    SDL_GPUTransferBufferCreateInfo ti{};
    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    ti.size = size;
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(_device, &ti);
    auto *mapped = static_cast<uint8_t *>(tb ? SDL_MapGPUTransferBuffer(_device, tb, false) : nullptr);
    if (!mapped) {
        if (tb)
            SDL_ReleaseGPUTransferBuffer(_device, tb);
        return sdlError("Cannot update a texture");
    }
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(_device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    uint32_t offset = 0;
    for (const gfx::TextureRegion &r : regions) {
        auto it = _textures.find(r.texture);
        if (r.w <= 0 || r.h <= 0 || !updatable(r.texture))
            continue;
        const uint32_t bytes = uint32_t(r.w) * uint32_t(r.h) * 4;
        std::memcpy(mapped + offset, r.rgba, bytes);
        SDL_GPUTextureTransferInfo src{};
        src.transfer_buffer = tb;
        src.offset = offset;
        SDL_GPUTextureRegion dst{};
        dst.texture = it->second.texture;
        dst.x = uint32_t(r.x);
        dst.y = uint32_t(r.y);
        dst.w = uint32_t(r.w);
        dst.h = uint32_t(r.h);
        dst.d = 1;
        SDL_UploadToGPUTexture(copy, &src, &dst, false);
        offset += bytes;
    }
    SDL_UnmapGPUTransferBuffer(_device, tb);
    SDL_EndGPUCopyPass(copy);
    const bool ok = SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(_device, tb);
    return ok ? Error::success() : sdlError("Cannot update a texture");
}

std::string SdlGpuRenderer::deviceName() const {
    const SDL_PropertiesID props = SDL_GetGPUDeviceProperties(_device);
    std::string name = SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown GPU");
    name += std::string(" (") + SDL_GetGPUDeviceDriver(_device);
    if (const char *driver = SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING, nullptr))
        name += std::string(", ") + driver;
    if (const char *version = SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING, nullptr))
        name += std::string(" ") + version;
    return name + ")";
}

void SdlGpuRenderer::destroyTexture(gfx::TextureId id) {
    auto it = _textures.find(id);
    if (it == _textures.end() || id == _white)
        return;
    SDL_ReleaseGPUTexture(_device, it->second.texture); // SDL defers it until the GPU is done
    if (it->second.depth)
        SDL_ReleaseGPUTexture(_device, it->second.depth);
    _textures.erase(it);
}

Error SdlGpuRenderer::createRenderTarget(int width, int height, const gfx::RenderTargetParams &params,
                                         gfx::TextureId &out) {
    out = 0;
    if (width <= 0 || height <= 0)
        return Error::fail("Empty render target");
    if (params.format != gfx::TextureFormat::kRgba8 && params.format != gfx::TextureFormat::kR32Float &&
        params.format != gfx::TextureFormat::kRgba16Float)
        return Error::fail("A render target of blocks");
    SDL_GPUTextureCreateInfo ci{};
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = sdlFormat(params.format);
    ci.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ci.width = uint32_t(width);
    ci.height = uint32_t(height);
    ci.layer_count_or_depth = 1;
    ci.num_levels = 1;
    Texture t;
    t.target = true;
    t.w = width;
    t.h = height;
    t.format = ci.format;
    gfx::TextureParams sampling;
    sampling.nearest = params.nearest || params.format == gfx::TextureFormat::kR32Float;
    const gfx::Address a = params.clamp ? gfx::Address::kClamp : gfx::Address::kWrap;
    t.sampler = sampler(a, a, a, false, sampling);
    if (!t.sampler)
        return sdlError("Cannot create a sampler");
    t.texture = SDL_CreateGPUTexture(_device, &ci);
    if (t.texture && params.depth) {
        ci.format = _depthFormat;
        ci.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
        t.depth = SDL_CreateGPUTexture(_device, &ci);
    }
    if (!t.texture || (params.depth && !t.depth)) {
        Error err = sdlError("Cannot create a render target");
        if (t.texture)
            SDL_ReleaseGPUTexture(_device, t.texture);
        return err;
    }
    // Cleared to transparent black, so a target sampled before it's drawn
    // into gives the same on every GPU.
    if (SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(_device)) {
        SDL_GPUColorTargetInfo color{};
        color.texture = t.texture;
        color.load_op = SDL_GPU_LOADOP_CLEAR;
        color.store_op = SDL_GPU_STOREOP_STORE;
        if (SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr))
            SDL_EndGPURenderPass(pass);
        SDL_SubmitGPUCommandBuffer(cmd);
    }
    out = _nextId++;
    _textures[out] = t;
    return Error::success();
}

void SdlGpuRenderer::setRenderTarget(gfx::TextureId target, const Color *clear) {
    if (!_cmd)
        return;
    auto it = target ? _textures.find(target) : _textures.end();
    if (target && (it == _textures.end() || !it->second.target))
        return;
    flush();
    if (_pass)
        SDL_EndGPURenderPass(_pass);
    _target = target;
    _stencilMode = StencilMode::kNone;
    _maxDepth = 1;
    const SDL_FColor c =
        clear ? SDL_FColor{clear->r / 255.0f, clear->g / 255.0f, clear->b / 255.0f, 1.0f} : SDL_FColor{};
    // The frame is never cleared here: it goes on as it was left.
    const bool clearing = clear && target;
    _pass = beginPass(clearing ? &c : nullptr, !clearing, !clearing);
    _boundPipeline = nullptr;
    _boundMesh = 0;
    _viewport = {0, 0, float(_passW), float(_passH), 0, 1};
    if (_pass)
        setPassReference(currentStencilReference());
}

void SdlGpuRenderer::copyTarget(gfx::TextureId to) {
    auto dest = _textures.find(to);
    if (!_cmd || !_pass || dest == _textures.end() || !dest->second.target || to == _target)
        return;
    flush();
    // Out of the pass for the copy (the frame's samples resolved as it
    // ends), then on with what it drew.
    SDL_EndGPURenderPass(_pass);
    SDL_GPUBlitInfo blit{};
    blit.source.texture = _target ? _textures[_target].texture : _color;
    blit.source.w = uint32_t(_passW);
    blit.source.h = uint32_t(_passH);
    blit.destination.texture = dest->second.texture;
    blit.destination.w = uint32_t(dest->second.w);
    blit.destination.h = uint32_t(dest->second.h);
    blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
    blit.filter = SDL_GPU_FILTER_LINEAR;
    SDL_BlitGPUTexture(_cmd, &blit);
    _pass = beginPass(nullptr, true, true);
    _boundPipeline = nullptr;
    _boundMesh = 0;
    if (_pass) {
        SDL_SetGPUViewport(_pass, &_viewport);
        setPassReference(currentStencilReference());
    }
}

Error SdlGpuRenderer::createMesh(const std::vector<gfx::Vertex> &vertices, const std::vector<uint32_t> &indices,
                                 gfx::MeshId &out) {
    return makeMesh(vertices, indices, nullptr, out);
}

Error SdlGpuRenderer::createMesh(const std::vector<gfx::Vertex> &vertices, const std::vector<uint32_t> &indices,
                                 const std::vector<gfx::Tangent> &tangents, gfx::MeshId &out) {
    out = 0;
    if (tangents.size() != vertices.size())
        return Error::fail("A mesh of " + std::to_string(vertices.size()) + " vertices given " +
                           std::to_string(tangents.size()) + " tangents");
    return makeMesh(vertices, indices, &tangents, out);
}

Error SdlGpuRenderer::makeMesh(const std::vector<gfx::Vertex> &vertices, const std::vector<uint32_t> &indices,
                               const std::vector<gfx::Tangent> *tangents, gfx::MeshId &out) {
    out = 0;
    static_assert(sizeof(gfx::Vertex) == 44, "the pipeline's vertex layout");
    static_assert(sizeof(gfx::Tangent) == 24, "the programs' tangent layout");
    if (vertices.empty() || indices.empty())
        return Error::fail("Empty mesh");
    Mesh m;
    SDL_GPUBufferCreateInfo bi{};
    bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    bi.size = uint32_t(vertices.size() * sizeof(gfx::Vertex));
    m.vertices = SDL_CreateGPUBuffer(_device, &bi);
    if (tangents) {
        bi.size = uint32_t(tangents->size() * sizeof(gfx::Tangent));
        m.tangents = SDL_CreateGPUBuffer(_device, &bi);
    }
    bi.usage = SDL_GPU_BUFFERUSAGE_INDEX;
    bi.size = uint32_t(indices.size() * sizeof(uint32_t));
    m.indices = SDL_CreateGPUBuffer(_device, &bi);
    if (!m.vertices || !m.indices || (tangents && !m.tangents) ||
        !upload(vertices.data(), uint32_t(vertices.size() * sizeof(gfx::Vertex)), m.vertices) ||
        !upload(indices.data(), uint32_t(indices.size() * sizeof(uint32_t)), m.indices) ||
        (tangents && !upload(tangents->data(), uint32_t(tangents->size() * sizeof(gfx::Tangent)), m.tangents))) {
        Error err = sdlError("Cannot create a mesh");
        for (SDL_GPUBuffer *b : {m.vertices, m.indices, m.tangents})
            if (b)
                SDL_ReleaseGPUBuffer(_device, b);
        return err;
    }
    m.indexBytes = uint32_t(indices.size() * sizeof(uint32_t));
    m.vertexBytes = uint32_t(vertices.size() * sizeof(gfx::Vertex));
    if (tangents) {
        m.tangentBytes = uint32_t(tangents->size() * sizeof(gfx::Tangent));
        m.tangentCount = tangents->size();
    }
    out = _nextId++;
    _meshes[out] = m;
    return Error::success();
}

bool SdlGpuRenderer::replaceBuffer(SDL_GPUBuffer *&buffer, uint32_t &capacity, SDL_GPUBufferUsageFlags usage,
                                   const void *data, uint32_t bytes) {
    // Into the buffer there is when they fit (cycled, as frames still on
    // the GPU may use it), else a bigger one, the old released once those
    // frames are done.
    if (bytes <= capacity)
        return upload(data, bytes, buffer, true);
    flush(); // nothing waiting for the old buffer
    SDL_GPUBufferCreateInfo bi{};
    bi.usage = usage;
    bi.size = bytes + bytes / 2; // room to grow: geometry made anew each frame
    SDL_GPUBuffer *made = SDL_CreateGPUBuffer(_device, &bi);
    if (!made || !upload(data, bytes, made)) {
        if (made)
            SDL_ReleaseGPUBuffer(_device, made);
        return false;
    }
    SDL_ReleaseGPUBuffer(_device, buffer);
    buffer = made;
    capacity = bi.size;
    return true;
}

Error SdlGpuRenderer::setMeshVertices(gfx::MeshId id, const std::vector<gfx::Vertex> &vertices) {
    auto it = _meshes.find(id);
    if (it == _meshes.end() || vertices.empty() || it->second.sharedVertices)
        return Error::fail("No such mesh, or no vertices");
    if (it->second.tangents && vertices.size() > it->second.tangentCount)
        return Error::fail("More vertices than the mesh has tangents");
    const auto bytes = uint32_t(vertices.size() * sizeof(gfx::Vertex));
    if (!replaceBuffer(it->second.vertices, it->second.vertexBytes, SDL_GPU_BUFFERUSAGE_VERTEX, vertices.data(), bytes))
        return sdlError("Cannot replace a mesh's vertices");
    if (_boundMesh == id)
        _boundMesh = 0;
    return Error::success();
}

Error SdlGpuRenderer::setMeshVertices(gfx::MeshId id, const std::vector<gfx::Vertex> &vertices,
                                      const std::vector<gfx::Tangent> &tangents) {
    auto it = _meshes.find(id);
    if (it == _meshes.end() || vertices.empty() || it->second.sharedVertices || tangents.size() != vertices.size())
        return Error::fail("No such mesh, or not a tangent a vertex");
    Mesh &m = it->second;
    const auto bytes = uint32_t(vertices.size() * sizeof(gfx::Vertex));
    const auto tangentBytes = uint32_t(tangents.size() * sizeof(gfx::Tangent));
    if (!m.tangents) {
        SDL_GPUBufferCreateInfo bi{};
        bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        bi.size = tangentBytes;
        m.tangents = SDL_CreateGPUBuffer(_device, &bi);
        if (!m.tangents || !upload(tangents.data(), tangentBytes, m.tangents))
            return sdlError("Cannot replace a mesh's tangents");
        m.tangentBytes = tangentBytes;
    } else if (!replaceBuffer(m.tangents, m.tangentBytes, SDL_GPU_BUFFERUSAGE_VERTEX, tangents.data(), tangentBytes)) {
        return sdlError("Cannot replace a mesh's tangents");
    }
    m.tangentCount = tangents.size();
    if (!replaceBuffer(m.vertices, m.vertexBytes, SDL_GPU_BUFFERUSAGE_VERTEX, vertices.data(), bytes))
        return sdlError("Cannot replace a mesh's vertices");
    if (_boundMesh == id)
        _boundMesh = 0;
    return Error::success();
}

Error SdlGpuRenderer::setMeshIndices(gfx::MeshId id, const std::vector<uint32_t> &indices) {
    auto it = _meshes.find(id);
    if (it == _meshes.end() || indices.empty())
        return Error::fail("No such mesh, or no indices");
    // Into the buffer there is when they fit (cycled, as frames still on
    // the GPU may use it: changed every frame, as the view turns); else a
    // bigger one, the old released once those frames are done.
    const auto bytes = uint32_t(indices.size() * sizeof(uint32_t));
    if (bytes <= it->second.indexBytes) {
        if (!upload(indices.data(), bytes, it->second.indices, true))
            return sdlError("Cannot replace a mesh's indices");
    } else {
        SDL_GPUBufferCreateInfo bi{};
        bi.usage = SDL_GPU_BUFFERUSAGE_INDEX;
        bi.size = bytes + bytes / 2;
        flush(); // nothing waiting for the old buffer
        SDL_GPUBuffer *buffer = SDL_CreateGPUBuffer(_device, &bi);
        if (!buffer || !upload(indices.data(), bytes, buffer)) {
            if (buffer)
                SDL_ReleaseGPUBuffer(_device, buffer);
            return sdlError("Cannot replace a mesh's indices");
        }
        SDL_ReleaseGPUBuffer(_device, it->second.indices);
        it->second.indices = buffer;
        it->second.indexBytes = bi.size;
    }
    if (_boundMesh == id)
        _boundMesh = 0; // bind the new indices on its next draw
    return Error::success();
}

Error SdlGpuRenderer::createIndexedMesh(gfx::MeshId vertices, const std::vector<uint32_t> &indices, gfx::MeshId &out) {
    out = 0;
    auto source = _meshes.find(vertices);
    if (source == _meshes.end() || indices.empty())
        return Error::fail("No such mesh, or no indices");
    Mesh m;
    m.vertices = source->second.vertices;
    m.tangents = source->second.tangents;
    m.tangentCount = source->second.tangentCount;
    m.sharedVertices = true;
    SDL_GPUBufferCreateInfo bi{};
    bi.usage = SDL_GPU_BUFFERUSAGE_INDEX;
    bi.size = uint32_t(indices.size() * sizeof(uint32_t));
    m.indices = SDL_CreateGPUBuffer(_device, &bi);
    if (!m.indices || !upload(indices.data(), bi.size, m.indices)) {
        if (m.indices)
            SDL_ReleaseGPUBuffer(_device, m.indices);
        return sdlError("Cannot create a mesh");
    }
    m.indexBytes = bi.size;
    out = _nextId++;
    _meshes[out] = m;
    return Error::success();
}

void SdlGpuRenderer::destroyMesh(gfx::MeshId id) {
    auto it = _meshes.find(id);
    if (it == _meshes.end())
        return;
    flush(); // nothing waiting for its buffers
    if (!it->second.sharedVertices) {
        SDL_ReleaseGPUBuffer(_device, it->second.vertices);
        if (it->second.tangents)
            SDL_ReleaseGPUBuffer(_device, it->second.tangents);
    }
    SDL_ReleaseGPUBuffer(_device, it->second.indices);
    _meshes.erase(it);
}

SDL_GPUGraphicsPipeline *SdlGpuRenderer::pipeline(const gfx::DrawState &state, const gfx::StencilFunc &stencil,
                                                  gfx::ProgramId programId, const Program *program) {
    const bool func = stencil.enabled && _hasStencil;
    const PipelineKey key{
        packState(state) | uint32_t(_stencilMode) << 15 | uint32_t(_mirrored) << 19 | uint32_t(_stencilWhole) << 20 |
            uint32_t(_passSamples) << 21 | uint32_t(!_passDepth) << 23 |
            uint32_t(_passFormat == SDL_GPU_TEXTUREFORMAT_R32_FLOAT) << 24 |
            uint32_t(_passFormat == SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT) << 25,
        func ? 1u | uint32_t(stencil.compare) << 1 | uint32_t(stencil.fail) << 4 | uint32_t(stencil.depthFail) << 7 |
                   uint32_t(stencil.pass) << 10 | uint32_t(stencil.readMask) << 13 | uint32_t(stencil.writeMask) << 21
             : 0u,
        program ? programId : 0};
    if (auto it = _pipelines.find(key); it != _pipelines.end())
        return it->second;

    // The mesh twice: its vertices, and (slot 1) the ones it's blended
    // towards, another animation frame's. A program's instead: its
    // vertices, and (slot 1) its tangents if it reads them.
    SDL_GPUVertexBufferDescription buffers[2] = {};
    for (uint32_t i = 0; i < 2; ++i) {
        buffers[i].slot = i;
        buffers[i].pitch = program && i == 1 ? sizeof(gfx::Tangent) : sizeof(gfx::Vertex);
        buffers[i].input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    }
    SDL_GPUVertexAttribute attrs[7] = {};
    attrs[0] = {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, uint32_t(offsetof(gfx::Vertex, pos))};
    attrs[1] = {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, uint32_t(offsetof(gfx::Vertex, uv))};
    attrs[2] = {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, uint32_t(offsetof(gfx::Vertex, uv2))};
    attrs[3] = {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, uint32_t(offsetof(gfx::Vertex, normal))};
    attrs[4] = {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, uint32_t(offsetof(gfx::Vertex, color))};
    if (program) {
        attrs[5] = {5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, uint32_t(offsetof(gfx::Tangent, tangent))};
        attrs[6] = {6, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, uint32_t(offsetof(gfx::Tangent, binormal))};
    } else {
        attrs[5] = {5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, uint32_t(offsetof(gfx::Vertex, pos))};
        attrs[6] = {6, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, uint32_t(offsetof(gfx::Vertex, normal))};
    }
    const bool secondStream = !program || program->tangents;

    SDL_GPUColorTargetDescription target{};
    target.format = _passFormat;
    const bool opaque = state.src == gfx::Blend::kOne && state.dst == gfx::Blend::kZero;
    target.blend_state.enable_blend = !opaque;
    target.blend_state.src_color_blendfactor = target.blend_state.src_alpha_blendfactor = blendFactor(state.src);
    target.blend_state.dst_color_blendfactor = target.blend_state.dst_alpha_blendfactor = blendFactor(state.dst);
    target.blend_state.color_blend_op = target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;

    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = program ? program->vertex : _vertexShader;
    info.fragment_shader = program ? program->fragment : _fragmentShader;
    info.vertex_input_state.vertex_buffer_descriptions = buffers;
    info.vertex_input_state.num_vertex_buffers = secondStream ? 2 : 1;
    info.vertex_input_state.vertex_attributes = attrs;
    info.vertex_input_state.num_vertex_attributes = secondStream ? 7 : 5;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = state.cull == gfx::Cull::kBack    ? SDL_GPU_CULLMODE_BACK
                                      : state.cull == gfx::Cull::kFront ? SDL_GPU_CULLMODE_FRONT
                                                                        : SDL_GPU_CULLMODE_NONE;
    info.rasterizer_state.front_face = _mirrored ? SDL_GPU_FRONTFACE_CLOCKWISE : SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    if (state.depthBias) {
        // Towards the camera; depth runs 0 (near) to 1 (far).
        info.rasterizer_state.enable_depth_bias = true;
        info.rasterizer_state.depth_bias_constant_factor = -2.0f;
        info.rasterizer_state.depth_bias_slope_factor = -1.0f;
    }
    info.depth_stencil_state.enable_depth_test = state.depthTest && _passDepth;
    info.depth_stencil_state.enable_depth_write = state.depthWrite && _passDepth;
    info.depth_stencil_state.compare_op = state.depthEqual  ? SDL_GPU_COMPAREOP_EQUAL
                                          : state.depthLess ? SDL_GPU_COMPAREOP_LESS
                                                            : SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    auto compareOp = [](gfx::Compare c) { return SDL_GPUCompareOp(int(c) + 1); }; // both in Direct3D's order
    auto stencilOp = [](gfx::StencilOp o) { return SDL_GPUStencilOp(int(o) + 1); };
    if (func && _passDepth) {
        SDL_GPUStencilOpState op{};
        op.fail_op = stencilOp(stencil.fail);
        op.depth_fail_op = stencilOp(stencil.depthFail);
        op.pass_op = stencilOp(stencil.pass);
        op.compare_op = compareOp(stencil.compare);
        info.depth_stencil_state.enable_stencil_test = true;
        info.depth_stencil_state.front_stencil_state = info.depth_stencil_state.back_stencil_state = op;
        info.depth_stencil_state.compare_mask = stencil.readMask;
        info.depth_stencil_state.write_mask = stencil.writeMask;
    } else if (_stencilMode != StencilMode::kNone && _passDepth) {
        const bool level = _stencilMode == StencilMode::kLevelMark || _stencilMode == StencilMode::kLevelInside ||
                           _stencilMode == StencilMode::kOnce || _stencilMode == StencilMode::kUnmark;
        // Mark: 1 wherever drawn (and the depth test passed); Inside:
        // drawn only where it's 1. Mirrors' and portals' marks are the
        // stencil's bit 1, the sky's bit 2: the reference has both, each
        // mode masks its own. With a reference set (setStencilReference),
        // Mark writes it whole and Inside compares the whole value.
        const bool mark = _stencilMode == StencilMode::kMark || _stencilMode == StencilMode::kSkyMark;
        const bool sky = _stencilMode == StencilMode::kSkyMark || _stencilMode == StencilMode::kSkyInside;
        SDL_GPUStencilOpState op{};
        op.fail_op = op.depth_fail_op = SDL_GPU_STENCILOP_KEEP;
        op.pass_op = mark ? SDL_GPU_STENCILOP_REPLACE : SDL_GPU_STENCILOP_KEEP;
        op.compare_op = mark ? SDL_GPU_COMPAREOP_ALWAYS : SDL_GPU_COMPAREOP_EQUAL;
        if (level) {
            // The level modes compare the whole value with the reference
            // (currentStencilReference): LevelMark raises it by one where
            // it's level - 1, LevelInside draws where it's level, Unmark
            // lowers it there, Once sets 1 where it isn't 1.
            op.pass_op = _stencilMode == StencilMode::kLevelMark ? SDL_GPU_STENCILOP_INCREMENT_AND_CLAMP
                         : _stencilMode == StencilMode::kUnmark  ? SDL_GPU_STENCILOP_DECREMENT_AND_CLAMP
                         : _stencilMode == StencilMode::kOnce    ? SDL_GPU_STENCILOP_REPLACE
                                                                 : SDL_GPU_STENCILOP_KEEP;
            op.compare_op = _stencilMode == StencilMode::kOnce ? SDL_GPU_COMPAREOP_NOT_EQUAL : SDL_GPU_COMPAREOP_EQUAL;
        }
        info.depth_stencil_state.enable_stencil_test = true;
        info.depth_stencil_state.front_stencil_state = info.depth_stencil_state.back_stencil_state = op;
        info.depth_stencil_state.compare_mask = info.depth_stencil_state.write_mask = _stencilWhole || level ? 0xff
                                                                                      : sky                  ? 2
                                                                                                             : 1;
    }
    info.multisample_state.sample_count = _passSamples;
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    info.target_info.depth_stencil_format = _depthFormat;
    info.target_info.has_depth_stencil_target = _passDepth;
    SDL_GPUGraphicsPipeline *p = SDL_CreateGPUGraphicsPipeline(_device, &info);
    if (!p)
        SDL_Log("Cannot create a 3D pipeline: %s", SDL_GetError());
    _pipelines[key] = p; // a failure is remembered too, and those draws skipped
    return p;
}

void SdlGpuRenderer::beginFrame(const gfx::Mat4 &viewProj, const gfx::Vec3 &eye, Color clear) {
    _viewProj = viewProj;
    _eye = eye;
    _boundPipeline = nullptr;
    _maxDepth = 1;
    _viewport = {0, 0, float(_width), float(_height), 0, 1};
    _boundMesh = 0;
    // No more than kFramesInFlight frames on the GPU: each holds command
    // buffers, whose descriptor-set caches SDL keeps.
    waitAndRelease(_device, _frameFences[_frameIndex % kFramesInFlight]);
    _cmd = SDL_AcquireGPUCommandBuffer(_device);
    if (!_cmd)
        return;
    if (_wantSamples != _samples)
        makeMultisampleTargets();
    _stencilMode = StencilMode::kNone;
    _stencilRef = kStencilMarks;
    _stencilWhole = false;
    _stencilLevel = 1;
    _mirrored = false;
    _target = 0;
    // No marks to start with.
    const SDL_FColor c = {clear.r / 255.0f, clear.g / 255.0f, clear.b / 255.0f, 1.0f};
    _pass = beginPass(_keepFrame ? nullptr : &c, false);
    if (_pass)
        setPassReference(_stencilRef); // both kinds of mark, unless set
}

void SdlGpuRenderer::draw(const gfx::DrawCall &call) {
    if (!_pass || call.indexCount == 0)
        return;
    flush();
    auto mesh = _meshes.find(call.mesh);
    if (mesh == _meshes.end())
        return;
    if (call.program) {
        auto program = _programs.find(call.program);
        if (program != _programs.end())
            drawProgram(call, program->second, mesh->second);
        return;
    }
    // With the frame's alpha unused, blends of the source alpha go through
    // one pipeline, (one, one minus source alpha), the factors applied in
    // the fragment shader (blendOut). Games that alternate, say, blended
    // and added polygons (a race of Need for Speed III: about 1,500
    // switches a frame) then don't switch pipelines, each switch taking
    // SDL four new descriptor sets.
    gfx::DrawState state = call.state;
    // FragmentUniforms::blend
    float blendSrc = 0;
    float blendDst = 0;
    if (_frameAlphaUnused && !(state.src == gfx::Blend::kOne && state.dst == gfx::Blend::kZero)) {
        const int s = state.src == gfx::Blend::kZero       ? 0
                      : state.src == gfx::Blend::kOne      ? 1
                      : state.src == gfx::Blend::kSrcAlpha ? 2
                                                           : -1;
        const int d = state.dst == gfx::Blend::kZero               ? 1
                      : state.dst == gfx::Blend::kOne              ? 2
                      : state.dst == gfx::Blend::kOneMinusSrcAlpha ? 3
                                                                   : -1;
        if (s >= 0 && d >= 0) {
            state.src = gfx::Blend::kOne;
            state.dst = gfx::Blend::kOneMinusSrcAlpha;
            blendSrc = float(s);
            blendDst = float(d);
        }
    }
    SDL_GPUGraphicsPipeline *p = pipeline(state, call.stencil, 0, nullptr);
    if (!p)
        return;
    const int reference = call.stencil.enabled ? call.stencil.ref : _modeReference;
    if (_hasStencil && reference != _passReference) {
        SDL_SetGPUStencilReference(_pass, uint8_t(reference));
        _passReference = reference;
    }
    if (p != _boundPipeline) {
        SDL_BindGPUGraphicsPipeline(_pass, p);
        _boundPipeline = p;
    }
    // The frame's vertices and the old frame's, by where the bindings
    // start; without a blend both are the same.
    const int32_t oldOffset = call.backLerp != 0 ? call.oldVertexOffset : call.vertexOffset;
    if (call.mesh != _boundMesh || call.vertexOffset != _boundOffset || oldOffset != _boundOldOffset) {
        SDL_GPUBufferBinding vb[2] = {
            {mesh->second.vertices, uint32_t(call.vertexOffset) * uint32_t(sizeof(gfx::Vertex))},
            {mesh->second.vertices, uint32_t(oldOffset) * uint32_t(sizeof(gfx::Vertex))}};
        SDL_BindGPUVertexBuffers(_pass, 0, vb, 2);
        if (call.mesh != _boundMesh) {
            SDL_GPUBufferBinding ib{mesh->second.indices, 0};
            SDL_BindGPUIndexBuffer(_pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        }
        _boundMesh = call.mesh;
        _boundOffset = call.vertexOffset;
        _boundOldOffset = oldOffset;
    }
    // The first texture and the stages', each stage's in the place of its
    // type, white in the others and where unused.
    SDL_GPUTextureSamplerBinding bindings[kSamplers];
    const Texture &white = _textures[_white];
    const Texture &whiteCube = _textures[_whiteCube];
    const Texture &whiteVolume = _textures[_whiteVolume];
    gfx::TextureType types[kStages] = {};
    for (size_t i = 0; i < size_t(gfx::kMaxTextures); ++i) {
        auto tex = _textures.find(i == 0 ? call.texture : call.stages[i - 1].texture);
        const gfx::TextureType type = tex == _textures.end() ? gfx::TextureType::k2D : tex->second.type;
        const Texture &flat = type == gfx::TextureType::k2D && tex != _textures.end() ? tex->second : white;
        bindings[i] = {flat.texture, flat.sampler};
        if (i == 0)
            continue;
        const Texture &cube = type == gfx::TextureType::kCube ? tex->second : whiteCube;
        const Texture &volume = type == gfx::TextureType::kVolume ? tex->second : whiteVolume;
        bindings[size_t(gfx::kMaxTextures) + i - 1] = {cube.texture, cube.sampler};
        bindings[size_t(gfx::kMaxTextures + kStages) + i - 1] = {volume.texture, volume.sampler};
        types[i - 1] = type;
    }
    SDL_BindGPUFragmentSamplers(_pass, 0, bindings, kSamplers);

    VertexUniforms vu{};
    auto put = [](float *out, const auto &in) { std::copy(in.begin(), in.end(), out); };
    put(vu.viewProj, _viewProj);
    put(vu.model, call.model);
    put(vu.ambient, call.ambientLight);
    put(vu.directed, call.directedLight);
    put(vu.lightDir, call.lightDirection);
    vu.vlParams[0] = float(call.rgbSource == gfx::ColorSource::kLighting ? call.vertexLightCount : 0);
    vu.vlParams[1] = call.vertexLightScale;
    vu.vlParams[2] = call.specular;
    vu.vlParams[3] = call.surfaceLighting ? 1.0f : 0.0f;
    for (int i = 0; i < call.vertexLightCount && i < gfx::kMaxVertexLights; ++i) {
        const gfx::VertexLight &l = call.vertexLights[size_t(i)];
        put(vu.vlPos[i], l.position);
        vu.vlPos[i][3] = l.radius;
        put(vu.vlColor[i], l.color);
        vu.vlColor[i][3] = l.cylinder ? 1.0f : 0.0f;
    }
    if (call.rgbSource == gfx::ColorSource::kShadow) {
        put(vu.ambient, call.shadowLight);
        vu.ambient[3] = call.shadowReach;
        vu.directed[0] = call.shadowStrength;
        vu.directed[1] = call.shadowMax;
    }
    put(vu.eye, _eye);
    vu.eye[3] = call.time;
    put(vu.preRow0, call.preRow0);
    put(vu.preRow1, call.preRow1);
    put(vu.postRow0, call.postRow0);
    put(vu.postRow1, call.postRow1);
    vu.turb[0] = call.turbAmplitude;
    vu.turb[1] = call.turbPhase;
    put(vu.texVec0, call.texVector0);
    put(vu.texVec1, call.texVector1);
    put(vu.color, call.color);
    vu.mode[0] = float(call.texGen);
    vu.mode[1] = float(call.rgbSource);
    vu.mode[2] = float(call.alphaSource);
    vu.mode[3] = call.fogByViewDepth ? -call.fogDistance : call.fogDistance;
    vu.mode2[0] = call.followCamera ? 1.0f : 0.0f;
    vu.mode2[1] = call.backLerp;
    vu.mode2[2] = call.fogDepth;
    vu.mode2[3] = call.tableFogFromDepth ? 1.0f : 0.0f;
    put(vu.fogPlane, call.fogPlane);
    for (size_t k = 0; k < 2; ++k) {
        put(vu.fillColor[k], call.fillLight[k]);
        put(vu.fillDir[k], call.fillDirection[k]);
    }
    put(vu.matAmbient, call.materialAmbient);
    vu.matAmbient[3] = call.materialLit ? 1.0f : 0.0f;
    put(vu.matEmissive, call.materialEmissive);
    vu.linearFog[0] = call.fogNear;
    vu.linearFog[1] = call.fogFar;
    vu.linearFog[2] = call.screenDepth ? 1.0f : 0.0f;
    vu.linearFog[3] = call.specularFromNormal ? 1.0f : 0.0f;
    for (size_t i = 0; i < call.deforms.size(); ++i) {
        const gfx::Deform &d = call.deforms[i];
        DeformUniforms &u = vu.deforms[i];
        u.a[0] = float(d.type);
        u.a[1] = float(d.wave.func);
        u.a[2] = d.wave.base;
        u.a[3] = d.wave.amplitude;
        u.b[0] = d.wave.phase;
        u.b[1] = d.wave.frequency;
        u.b[2] = d.spread;
        if (d.type == gfx::Deform::Type::kBulge) {
            u.c[0] = d.width;
            u.c[1] = d.height;
            u.c[2] = d.speed;
        } else {
            put(u.c, d.vector);
        }
    }
    SDL_PushGPUVertexUniformData(_cmd, 0, &vu, sizeof(vu));
    FragmentUniforms fu{};
    fu.params[0] = float(call.state.alphaTest);
    fu.params[3] = call.fogDepth > 0 ? 1.0f : 0.0f;
    fu.blend[0] = blendSrc;
    fu.blend[1] = blendDst;
    fu.blend[2] = float(call.alphaFunc);
    fu.blend[3] = std::floor(std::clamp(call.alphaRef, 0.0f, 1.0f) * 255 + 0.5f);
    std::copy(call.tableFogColor.begin(), call.tableFogColor.end(), fu.fog);
    fu.fog[3] = call.vertexFog ? -1.0f : call.tableFog;
    std::copy(call.fogColor.begin(), call.fogColor.end(), fu.linearFogColor);
    for (size_t i = 0; i < call.stages.size() && call.stages[i].color != gfx::StageOp::kCurrent; ++i) {
        fu.stages[i][0] = float(call.stages[i].color);
        fu.stages[i][1] = float(call.stages[i].alpha);
        fu.stages[i][2] = float(call.stages[i].coord);
        fu.stages[i][3] = float(types[i]);
        fu.stageW[i] = call.stages[i].w;
    }
    if (call.texture == _frameTexture) {
        fu.params[1] = 2; // the brightness pass
        fu.params[2] = 1.0f / _gamma;
    }
    if (call.volumeLights) {
        fu.params[1] = 4;
        fu.lightCount[0] = float(_volumes.size());
        std::copy(_eye.begin(), _eye.end(), fu.lightCount + 1);
        for (size_t i = 0; i < _volumes.size(); ++i) {
            std::copy(_volumes[i].origin.begin(), _volumes[i].origin.end(), fu.lightPos[i]);
            fu.lightPos[i][3] = _volumes[i].radius;
            std::copy(_volumes[i].color.begin(), _volumes[i].color.end(), fu.lightColor[i]);
            fu.lightColor[i][3] = _volumes[i].fog;
        }
    } else if (call.dynamicLights || call.dynamicLightsTextured) {
        fu.params[1] = call.dynamicLightsTextured ? 3 : 1;
        fu.lightCount[0] = float(_lights.size());
        for (size_t i = 0; i < _lights.size(); ++i) {
            std::copy(_lights[i].origin.begin(), _lights[i].origin.end(), fu.lightPos[i]);
            fu.lightPos[i][3] = _lights[i].radius;
            std::copy(_lights[i].color.begin(), _lights[i].color.end(), fu.lightColor[i]);
        }
    }
    SDL_PushGPUFragmentUniformData(_cmd, 0, &fu, sizeof(fu));

    SDL_DrawGPUIndexedPrimitives(_pass, call.indexCount, 1, call.firstIndex, 0, 0);
}

void SdlGpuRenderer::drawProgram(const gfx::DrawCall &call, const Program &program, const Mesh &mesh) {
    if (program.tangents && !mesh.tangents)
        return; // nothing to read them from
    SDL_GPUGraphicsPipeline *p = pipeline(call.state, call.stencil, call.program, &program);
    if (!p)
        return;
    if (p != _boundPipeline) {
        SDL_BindGPUGraphicsPipeline(_pass, p);
        _boundPipeline = p;
    }
    const int reference = call.stencil.enabled ? call.stencil.ref : _modeReference;
    if (_hasStencil && reference != _passReference) {
        SDL_SetGPUStencilReference(_pass, uint8_t(reference));
        _passReference = reference;
    }
    // Bound each time, the built-in drawing's bindings forgotten: its
    // second stream is another frame's vertices, a program's tangents.
    const SDL_GPUBufferBinding vb[2] = {{mesh.vertices, uint32_t(call.vertexOffset) * uint32_t(sizeof(gfx::Vertex))},
                                        {mesh.tangents, uint32_t(call.vertexOffset) * uint32_t(sizeof(gfx::Tangent))}};
    SDL_BindGPUVertexBuffers(_pass, 0, vb, program.tangents ? 2 : 1);
    const SDL_GPUBufferBinding ib{mesh.indices, 0};
    SDL_BindGPUIndexBuffer(_pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    _boundMesh = 0;

    // Each sampler's texture where it's of the type declared, else white
    // of that type.
    SDL_GPUTextureSamplerBinding bindings[gfx::kMaxTextures];
    for (size_t i = 0; i < program.samplers.size(); ++i) {
        const gfx::TextureType type = program.samplers[i];
        auto tex = _textures.find(i == 0 ? call.texture : call.stages[i - 1].texture);
        const Texture &t = tex != _textures.end() && tex->second.type == type ? tex->second
                           : type == gfx::TextureType::kCube                  ? _textures[_whiteCube]
                           : type == gfx::TextureType::kVolume                ? _textures[_whiteVolume]
                                                                              : _textures[_white];
        bindings[i] = {t.texture, t.sampler};
    }
    if (!program.samplers.empty())
        SDL_BindGPUFragmentSamplers(_pass, 0, bindings, uint32_t(program.samplers.size()));

    gfx::ProgramView view{};
    view.viewProj = _viewProj;
    view.model = call.model;
    std::copy(_eye.begin(), _eye.end(), view.eye);
    view.time = call.time;
    SDL_PushGPUVertexUniformData(_cmd, 0, &view, sizeof(view));
    // The program's sizes, those not given zero.
    std::vector<uint8_t> bytes;
    auto push = [&](std::span<const uint8_t> given, uint32_t size, auto pushData, uint32_t slot) {
        if (size == 0)
            return;
        bytes.assign(size, 0);
        std::copy_n(given.begin(), std::min<size_t>(given.size(), size), bytes.begin());
        pushData(_cmd, slot, bytes.data(), size);
    };
    push(call.vertexUniforms, program.vertexUniformBytes, SDL_PushGPUVertexUniformData, 1);
    push(call.fragmentUniforms, program.fragmentUniformBytes, SDL_PushGPUFragmentUniformData, 0);

    SDL_DrawGPUIndexedPrimitives(_pass, call.indexCount, 1, call.firstIndex, 0, 0);
}

// Submits the frame's commands with a copy of `frame` into memory, waits
// for them and keeps it.
void SdlGpuRenderer::capture(SDL_GPUTexture *frame) {
    const uint32_t size = uint32_t(_width) * uint32_t(_height) * 4;
    SDL_GPUTransferBufferCreateInfo ti{};
    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    ti.size = size;
    SDL_GPUTransferBuffer *buffer = SDL_CreateGPUTransferBuffer(_device, &ti);
    if (!buffer) {
        SDL_SubmitGPUCommandBuffer(_cmd);
        return;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(_cmd);
    SDL_GPUTextureRegion from{};
    from.texture = frame;
    from.w = uint32_t(_width);
    from.h = uint32_t(_height);
    from.d = 1;
    SDL_GPUTextureTransferInfo to{};
    to.transfer_buffer = buffer;
    SDL_DownloadFromGPUTexture(copy, &from, &to);
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(_cmd);
    if (fence) {
        SDL_WaitForGPUFences(_device, true, &fence, 1);
        SDL_ReleaseGPUFence(_device, fence);
        if (const auto *pixels = static_cast<const uint8_t *>(SDL_MapGPUTransferBuffer(_device, buffer, false))) {
            _capture.assign(pixels, pixels + size);
            SDL_UnmapGPUTransferBuffer(_device, buffer);
        }
    }
    SDL_ReleaseGPUTransferBuffer(_device, buffer);
}

void SdlGpuRenderer::endFrame(const Surface *overlay) {
    flush();
    _stencilMode = StencilMode::kNone; // the brightness pass draws everything
    _mirrored = false;
    if (_pass) {
        SDL_EndGPURenderPass(_pass);
        _pass = nullptr;
    }
    _target = 0;
    // Brightness: the frame drawn into the second one through its curve.
    const bool brighten = _cmd && _gamma != 1;
    if (brighten) {
        SDL_GPUColorTargetInfo color{};
        color.texture = _gammaFrame;
        color.load_op = SDL_GPU_LOADOP_DONT_CARE;
        color.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPUDepthStencilTargetInfo depth{};
        depth.texture = _depth;
        depth.load_op = SDL_GPU_LOADOP_DONT_CARE;
        depth.store_op = SDL_GPU_STOREOP_DONT_CARE;
        depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
        depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        _pass = SDL_BeginGPURenderPass(_cmd, &color, 1, &depth);
        _passSamples = SDL_GPU_SAMPLECOUNT_1;
        _passDepth = true;
        _passW = _width;
        _passH = _height;
        _boundPipeline = nullptr;
        _boundMesh = 0;
        _viewProj = gfx::identity();
        gfx::DrawCall call;
        call.mesh = _screenQuad;
        call.indexCount = 6;
        call.texture = _frameTexture;
        call.state.depthTest = call.state.depthWrite = false;
        call.state.cull = gfx::Cull::kNone;
        draw(call);
        SDL_EndGPURenderPass(_pass);
        _pass = nullptr;
    }
    // Submitted before the renderer's own commands, which then sample it.
    if (_cmd && _captureWanted)
        capture(brighten ? _gammaFrame : _color); // waits for it
    else if (_cmd) {
        SDL_GPUFence *&fence = _frameFences[_frameIndex % kFramesInFlight];
        waitAndRelease(_device, fence); // (none: beginFrame took it)
        fence = SDL_SubmitGPUCommandBufferAndAcquireFence(_cmd);
    }
    ++_frameIndex;
    _cmd = nullptr;
    _captureWanted = false;
    _lastBrightened = brighten;
    _lastOverlay = overlay && overlay->w == _width && overlay->h == _height && overlay->format == PixelFormat::kRGBA32;
    if (_lastOverlay)
        SDL_UpdateTexture(_overlay, nullptr, overlay->pixels.data(), overlay->pitch);
    _hasPresentedFrame = true;
    presentLastFrame();
}

void SdlGpuRenderer::presentLastFrame() {
    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
    SDL_RenderClear(_renderer);
    if (_hasPresentedFrame) {
        SDL_RenderTexture(_renderer, _lastBrightened ? _gammaView : _colorView, nullptr, nullptr);
        if (_lastOverlay)
            SDL_RenderTexture(_renderer, _overlay, nullptr, nullptr);
    }
    if (_beforePresent)
        _beforePresent();
    SDL_RenderPresent(_renderer);
}

} // namespace reluva
