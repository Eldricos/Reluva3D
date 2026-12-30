// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 8: its objects over Direct3D 7's device and DirectDraw's
// surfaces, which do the drawing. Constants are the DirectX 8 SDK's
// (d3d8.h, d3d8types.h, d3d8caps.h).

#pragma once

#include "emulation/x86/directx/device.h"
#include "emulation/x86/directx/internal.h"
#include "emulation/x86/directx/shader.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86::dx {

class Device8;

/** The D3DERR_ results Direct3D 8 returns. */
///@{
constexpr uint32_t kD3DErrInvalidCall = 0x8876086cu;
constexpr uint32_t kD3DErrNotAvailable = 0x8876086au;
constexpr uint32_t kD3DErrOutOfVideoMemory = 0x8876017cu;
constexpr uint32_t kD3DErrNotFound = 0x88760866u;
constexpr uint32_t kD3DErrMoreData = 0x88760867u;
///@}

/** D3DFORMAT's values that are used by name. */
enum : uint32_t {
    kFmtA8R8G8B8 = 21,
    kFmtX8R8G8B8 = 22,
    kFmtR5G6B5 = 23,
    kFmtVertexData = 100,
    kFmtIndex16 = 101,
    kFmtIndex32 = 102
};

/** D3DUSAGE_'s flags for what's drawn into. */
///@{
constexpr uint32_t kUsageRenderTarget = 0x1;
constexpr uint32_t kUsageDepthStencil = 0x2;
///@}

/** The layout a D3DFORMAT names; nothing for one that isn't stood in for. */
std::optional<PixelFormat> formatOf(uint32_t d3dFormat);
/** The D3DFORMAT of a display of so many bits per pixel: R5G6B5 or X8R8G8B8. */
uint32_t displayFormat(int bits);

/** What Direct3D 8 keeps of a surface, a texture or a buffer besides its memory. */
struct Resource8 {
    uint32_t type = 1; // D3DRESOURCETYPE: 1 a surface, 3 a texture, 5 a cube, 6 and 7 vertex and index buffers
    uint32_t format = 0;
    uint32_t usage = 0;
    uint32_t pool = 0;
    uint32_t priority = 0;
    uint32_t lod = 0;
    std::weak_ptr<Device8> device;
    std::weak_ptr<Surface> container;                        // a texture's, for its other levels and faces
    std::vector<std::shared_ptr<Surface>> faces;             // a cube's after +X, itself: -X, +Y, -Y, +Z, -Z
    std::map<std::string, std::vector<uint8_t>> privateData; // by GUID

    /** Whether it's a texture of either kind, by its first level. */
    bool isTexture() const { return type == 3 || type == 5; }
    /**
     * The methods every resource has: its device, private data, priority
     * and type.
     * @return Nothing for any other.
     */
    std::optional<uint32_t> invoke(std::string_view method, DirectX::State &s, Cpu &c);
};

/** An IDirect3DVertexBuffer8 or IDirect3DIndexBuffer8. */
class Buffer8 : public ComObject {
public:
    Resource8 resource;
    uint32_t fvf = 0;
    uint32_t size = 0;
    uint32_t memory = 0; // in the process
    DirectX::State *s = nullptr;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
    ~Buffer8() override;
};

/** An IDirect3D8: the one adapter, what its device does, and making it. */
class Direct3D8 : public ComObject {
public:
    DirectX::State *s = nullptr;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
};

/** A D3DPRESENT_PARAMETERS. */
struct PresentParameters {
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t format = 0;
    uint32_t count = 0; // back buffers
    uint32_t multiSample = 0;
    uint32_t swapEffect = 0; // DISCARD 1, FLIP 2, COPY 3, COPY_VSYNC 4
    uint32_t window = 0;
    bool windowed = false;
    bool autoDepth = false;
    uint32_t depthFormat = 0;
    /** The one at `p`, and its size and buffer count written back there, as making the buffers settled them. */
    ///@{
    static PresentParameters read(Cpu &c, uint32_t p);
    void write(Cpu &c, uint32_t p) const;
    ///@}
};

/**
 * An IDirect3DDevice8: Direct3D 7's device, whose methods of the same name
 * and arguments it shares, with its own buffers to draw into and show,
 * vertex streams and shaders, among them vertex layouts made as shaders
 * without a function.
 */
class Device8 : public Device {
public:
    /** The buffers shown and drawn into, made together (CreateDevice, Reset, CreateAdditionalSwapChain). */
    struct Chain {
        PresentParameters p;
        std::shared_ptr<Surface> front; // the display; windowed, the whole desktop; none for an additional chain's
        std::vector<std::shared_ptr<Surface>> back;
        std::shared_ptr<Surface> depth;
    };

    std::shared_ptr<Direct3D8> parent;
    uint32_t focusWindow = 0;
    uint32_t deviceType = 1;
    uint32_t behavior = 0;

    /**
     * A device showing in the window `p` gives, or on the whole display.
     * @param result Why there's none.
     * @return nullptr if `p` asks for what can't be had.
     */
    static std::shared_ptr<Device8> create(const std::shared_ptr<Direct3D8> &parent, uint32_t focusWindow,
                                           uint32_t behavior, PresentParameters &p, uint32_t &result);
    Device8(DirectX::State *state, const std::shared_ptr<Surface> &backBuffer) : Device(state, backBuffer) {
        version8 = true;
    }
    ~Device8() override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;

    /**
     * Present(source rectangle, destination rectangle, window, dirty
     * region) of an additional chain: its first back buffer shown in
     * `window`'s client area, or the one the call names, as the device's
     * own are in a window.
     */
    uint32_t presentAdditional(Cpu &c, Chain &chain, uint32_t window);

private:
    /** A vertex stream: a buffer and the bytes from one vertex to the next. */
    struct Stream {
        std::shared_ptr<Buffer8> buffer;
        uint32_t stride = 0;
    };
    /** The index buffer, and what's added to its indices. */
    struct Indices {
        std::shared_ptr<Buffer8> buffer;
        uint32_t base = 0;
    };
    /** Direct3D 8's own part of a state block; nothing for what it doesn't set. */
    struct Block8 {
        std::optional<uint32_t> vertexShader;
        std::map<uint32_t, ShaderValue> vertexConstants;
        std::optional<uint32_t> pixelShader;
        std::map<uint32_t, ShaderValue> pixelConstants;
        std::map<uint32_t, Stream> streams;
        std::optional<Indices> indices;
    };
    /**
     * What CreateVertexShader makes: where in the streams each register
     * is, the constants it brings, and its function or, without one, the
     * FVF its registers come to.
     */
    struct Layout8 {
        struct Element {
            uint32_t reg;
            uint32_t type; // D3DVSDT_
            uint32_t stream;
            uint32_t offset;
        };
        std::vector<Element> elements; // by register, the order an FVF has them in
        std::vector<ShaderConstant> constants;
        std::optional<VertexShader> shader;
        uint32_t fvf = 0;
        std::vector<uint32_t> tokens;
    };
    static constexpr uint32_t kStreams = 8;

    static uint32_t makeChain(DirectX::State &s, uint32_t focusWindow, PresentParameters &p, Chain &out);
    void adopt(Chain chain);
    void setDefaults8();
    // A resource of this device's.
    std::shared_ptr<Resource8> resource8(uint32_t type, uint32_t format, uint32_t usage, uint32_t pool);
    std::shared_ptr<Surface> surface8(uint32_t width, uint32_t height, uint32_t format, uint32_t usage, uint32_t pool,
                                      uint32_t caps);
    // CreateTexture, or CreateCubeTexture.
    uint32_t createTexture(Cpu &c, bool cube);
    // One texture's levels, or one face's of a cube; nullptr without the memory.
    std::shared_ptr<Surface> makeLevels(uint32_t width, uint32_t height, uint32_t levels, uint32_t usage,
                                        uint32_t format, uint32_t pool);
    uint32_t createBuffer(Cpu &c, uint32_t type, uint32_t format, uint32_t fvf, uint32_t pool, uint32_t out);
    // A declaration at `at`; nothing if it isn't one.
    static std::optional<Layout8> readDeclaration(const Cpu &c, uint32_t at);
    // The FVF of a layout for the fixed pipeline; nothing if it can't take
    // it. Blend weights and indices only with `blending` (DirectX::vertexBlending).
    static std::optional<uint32_t> fvfOf(const Layout8 &layout, bool blending);
    uint32_t createVertexShader(Cpu &c);
    void setVertexShader(uint32_t handle);
    // Set- or GetVertex- or PixelShaderConstant(first, memory, count) on
    // the `size` constants at `all`, `recorded` too while a block records.
    uint32_t shaderConstants(Cpu &c, bool set, ShaderValue *all, uint32_t size,
                             std::map<uint32_t, ShaderValue> &recorded) const;
    uint32_t createPixelShader(Cpu &c);
    void setPixelShader(uint32_t handle);
    std::optional<uint32_t> invokePixelShaders(std::string_view m, Cpu &c);
    // The pixel shader set, with the states it takes, for the draws that follow.
    void bindPixelShader();
    uint32_t present(Cpu &c);
    // The windowed (or COPY) part of Present: the first back buffer copied
    // into the front's part for `window`, shown, and the back buffers turned.
    uint32_t copyToFront(Cpu &c, Chain &chain, Surface &front, uint32_t window);
    // CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS*, out).
    uint32_t createSwapChain(Cpu &c);
    // ProcessVertices(first source vertex, first destination vertex, count, destination, flags).
    uint32_t processVertices(Cpu &c);
    uint32_t copyRects(Cpu &c);
    uint32_t updateTexture(const Surface *from, Surface *to);
    uint32_t getFrontBuffer(Surface *to);
    uint32_t setRenderTarget(Cpu &c);
    int askedSamples() const override;
    std::optional<uint32_t> invokeResources(std::string_view m, Cpu &c);
    std::optional<uint32_t> invokeStates(std::string_view m, Cpu &c);
    std::optional<uint32_t> invokeBlocks(std::string_view m, Cpu &c);
    std::optional<uint32_t> invokeDraws(std::string_view m, Cpu &c);
    std::optional<uint32_t> invokeShaders(std::string_view m, Cpu &c);
    /** Where a stream's vertices are in the process, and the bytes from one to the next. */
    struct Source {
        uint32_t memory = 0;
        uint32_t stride = 0;
    };
    // `count` vertices from `first` on drawn, by `order` (from `first`) if
    // there is one.
    uint32_t drawStreams(uint32_t primitive, const std::array<Source, kStreams> &from, uint32_t first, uint32_t count,
                         const std::vector<uint32_t> *order);
    // Those vertices put through a vertex shader, and drawn.
    uint32_t drawShaded(uint32_t primitive, const Layout8 &layout, const std::array<Source, kStreams> &from,
                        uint32_t first, uint32_t count, const std::vector<uint32_t> *order);
    // `size` bytes at `offset` in each of those vertices; nullptr if they aren't all in the process.
    const uint8_t *vertexPart(const Source &from, uint32_t first, uint32_t count, uint32_t offset, uint32_t size) const;
    // The same, by the 16-bit (`wide`: 32-bit) indices at `indices`, `base` added to each.
    uint32_t drawIndexed(uint32_t primitive, uint32_t primitives, const std::array<Source, kStreams> &from,
                         uint32_t indices, bool wide, uint32_t base);
    std::array<Source, kStreams> sources() const;
    // A layout's parts gathered from their streams as its FVF has them; nothing if any isn't in the process.
    std::optional<std::vector<uint8_t>> gathered(const Layout8 &layout, const std::array<Source, kStreams> &from,
                                                 uint32_t first, uint32_t count) const;
    // Each vertex `used` (all with none) put through the layout's shader, and given to `each`.
    uint32_t eachShaded(const Layout8 &layout, const std::array<Source, kStreams> &from, uint32_t first, uint32_t count,
                        const std::vector<bool> *used,
                        const std::function<void(uint32_t, const VertexShader::Output &)> &each);
    // The current palette given to the palettized textures set.
    void bindPalettes();

    Chain _chain;
    uint32_t _vertexShader = 0; // an FVF, or a handle of _layouts (odd, as an FVF isn't)
    std::map<uint32_t, Layout8> _layouts;
    uint32_t _nextLayout = 1;
    VertexShader::Constants _vertexConstants{};
    uint32_t _pixelShader = 0; // a handle of _pixelShaders; 0 for the texture stages
    std::map<uint32_t, std::shared_ptr<const PixelShader>> _pixelShaders;
    uint32_t _nextPixelShader = 1;
    PixelShader::Constants _pixelConstants{};
    std::array<Stream, kStreams> _streams;
    Indices _indices;
    std::map<uint32_t, std::shared_ptr<Palette>> _palettes;
    uint32_t _palette = 0;
    std::map<uint32_t, std::array<uint32_t, 4>> _clipPlanes;
    std::map<uint32_t, Block8> _blocks;
    // While a state block is recorded: what it sets, and the states to put
    // back at its end, as what's recorded isn't set on the device.
    Block8 _recording;
    struct Kept {
        std::array<uint32_t, 256> renderStates;
        std::array<std::array<uint32_t, 32>, 8> stageStates;
        std::array<std::shared_ptr<Surface>, 8> textures;
        std::map<uint32_t, Matrix> transforms;
        Viewport viewport;
        Material material;
        std::map<uint32_t, Light> lights;
        uint32_t vertexShader;
        VertexShader::Constants vertexConstants;
        uint32_t pixelShader;
        PixelShader::Constants pixelConstants;
        std::array<Stream, kStreams> streams;
        Indices indices;
    };
    std::optional<Kept> _kept;
    bool _cursorShown = false;
    bool _inBlank = false; // as GetRasterStatus last said
};

/**
 * An IDirect3DSwapChain8: back buffers of its own for a windowed device,
 * shown in their window, or the device's, by Present.
 */
class SwapChain8 : public ComObject {
public:
    DirectX::State *s = nullptr;
    std::weak_ptr<Device8> device; // the program's references hold it, as a chain has no GetDevice
    Device8::Chain chain;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
};

} // namespace reluva::x86::dx
