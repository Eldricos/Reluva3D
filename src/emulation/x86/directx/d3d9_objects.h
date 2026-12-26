// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 9's objects (d3d9.h): the adapter, the recording device and its
// resources. Constants and structures are those Microsoft's DirectX 9
// documentation gives; the interfaces' methods are in d3d9.h's order.

#pragma once

#include "emulation/x86/com.h"
#include "emulation/x86/directx/d3d9.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86::d3d9 {

/** The results the methods return. */
///@{
constexpr uint32_t kOk = 0;
constexpr uint32_t kInvalidCall = 0x8876086cu;      // D3DERR_INVALIDCALL
constexpr uint32_t kNotAvailable = 0x8876086au;     // D3DERR_NOTAVAILABLE
constexpr uint32_t kOutOfVideoMemory = 0x8876017cu; // D3DERR_OUTOFVIDEOMEMORY
constexpr uint32_t kNotFound = 0x88760866u;         // D3DERR_NOTFOUND
///@}

/** D3DFORMAT's values used by name. */
enum : uint32_t {
    kFmtUnknown = 0,
    kFmtR8G8B8 = 20,
    kFmtA8R8G8B8 = 21,
    kFmtX8R8G8B8 = 22,
    kFmtR5G6B5 = 23,
    kFmtX1R5G5B5 = 24,
    kFmtA1R5G5B5 = 25,
    kFmtD24S8 = 75,
    kFmtD24X8 = 77,
    kFmtD16 = 80,
    kFmtVertexData = 100,
    kFmtIndex16 = 101,
    kFmtIndex32 = 102,
};

/** D3DRESOURCETYPE. */
enum : uint32_t {
    kSurface = 1,
    kVolume = 2,
    kTexture = 3,
    kVolumeTexture = 4,
    kCubeTexture = 5,
    kVertexBuffer = 6,
    kIndexBuffer = 7,
};

/** D3DCREATE_NOWINDOWCHANGES: Direct3D leaves the focus window as it is. */
constexpr uint32_t kCreateNoWindowChanges = 0x800;

/** D3DUSAGE_'s flags. */
///@{
constexpr uint32_t kUsageRenderTarget = 0x1;
constexpr uint32_t kUsageDepthStencil = 0x2;
constexpr uint32_t kUsageDynamic = 0x200;
constexpr uint32_t kUsageAutoGenMipMap = 0x400;
///@}

/** How a D3DFORMAT's pixels are stored: bits a pixel, or bytes a 4 x 4 block. */
struct FormatInfo {
    uint32_t bits = 0;       // 0 for a compressed one
    uint32_t blockBytes = 0; // DXT1's 8, DXT2 to DXT5's 16; 0 for any other
    bool depth = false;      // a depth buffer's
};
/** What a format is; nothing for one that isn't stood in for. */
std::optional<FormatInfo> formatInfo(uint32_t format);

/** A level's size and how its bytes are laid out. */
struct Layout {
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t depth = 1;
    uint32_t pitch = 0;      // bytes from a row (of blocks, compressed) to the next
    uint32_t slicePitch = 0; // from a slice to the next
    uint32_t size() const { return slicePitch * depth; }
};
/** The layout of `format` at that size: rows padded to 4 bytes; a block's row for a compressed one. */
Layout layoutOf(const FormatInfo &format, uint32_t width, uint32_t height, uint32_t depth);
/** The levels a full chain from that size down to 1 has. */
uint32_t fullChain(uint32_t width, uint32_t height, uint32_t depth);

/** The interfaces, each with its methods in d3d9.h's order. */
struct Interfaces {
    ComInterface direct3d;
    ComInterface device;
    ComInterface swapChain;
    ComInterface surface;
    ComInterface volume;
    ComInterface texture;
    ComInterface cubeTexture;
    ComInterface volumeTexture;
    ComInterface vertexBuffer;
    ComInterface indexBuffer;
    ComInterface declaration;
    ComInterface vertexShader;
    ComInterface pixelShader;
    ComInterface stateBlock;
    ComInterface query;
    Interfaces();
};

class Device;

/** Memory in the process: a level, a surface's or a buffer's, freed with it. */
struct Memory {
    Layout layout;
    uint32_t address = 0;
    int locks = 0;
};

/** What every resource has: IDirect3DResource9's part. */
class Resource : public ComObject {
public:
    Direct3d9::State *s = nullptr;
    std::weak_ptr<Device> device;
    uint32_t type = kSurface;
    uint32_t format = kFmtUnknown;
    uint32_t usage = 0;
    uint32_t pool = 0;
    uint32_t priority = 0;
    std::map<std::string, std::vector<uint8_t>> privateData; // by GUID
    /**
     * IDirect3DResource9's methods: the device, private data, priority and type.
     * @return Nothing for any other.
     */
    std::optional<uint32_t> invokeResource(std::string_view method, Cpu &c);
    /** Makes `m`'s memory for its layout; false if there's no room. */
    bool allocate(Memory &m) const;
    void free(Memory &m) const;
};

class Texture;

/**
 * An IDirect3DSurface9: one of its own (a render target, a depth buffer,
 * a plain surface, a back buffer), or a texture's level, or a cube's face's.
 */
class Surface : public Resource {
public:
    Memory own;
    std::shared_ptr<Texture> container; // a texture's level holds it alive, as COM's do
    uint32_t face = 0;
    uint32_t level = 0;
    uint32_t multiSample = 0;
    uint32_t multiSampleQuality = 0;
    uint32_t dc = 0; // GetDC's, while held
    /** Its memory: its own, or its container's level. */
    Memory &memory();
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
    ~Surface() override;
};

/** An IDirect3DVolume9: a volume texture's level. */
class Volume : public Resource {
public:
    std::shared_ptr<Texture> container;
    uint32_t level = 0;
    Memory &memory();
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
};

/** An IDirect3DTexture9, IDirect3DCubeTexture9 or IDirect3DVolumeTexture9, by its type. */
class Texture : public Resource {
public:
    std::vector<std::vector<Memory>> faces; // each face's levels, largest first: a cube's six, +X first
    uint32_t lod = 0;
    uint32_t autoGenFilter = 2; // D3DTEXF_LINEAR
    // The surfaces and volumes handed out, made when first asked for.
    std::vector<std::weak_ptr<ComObject>> parts;
    /** The interface the program knows it by. */
    const ComInterface &iface() const;
    uint32_t levels() const { return faces.empty() ? 0 : uint32_t(faces[0].size()); }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
    ~Texture() override;

private:
    // A level's surface (or volume), its pointer handed out to `out`.
    uint32_t handPart(Cpu &c, uint32_t face, uint32_t level, uint32_t out);
    uint32_t lock(Cpu &c, uint32_t face, uint32_t level, uint32_t locked, uint32_t area, bool box);
};

/** An IDirect3DVertexBuffer9 or IDirect3DIndexBuffer9. */
class Buffer : public Resource {
public:
    Memory memory;
    uint32_t fvf = 0; // a vertex buffer's
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
    ~Buffer() override;
};

class DeviceChild;

/**
 * What the device's Set methods set, each only once set (a state block
 * holds those it records): what Get gives, by default its documented
 * starting value.
 */
struct Settings {
    struct Stream {
        std::shared_ptr<Buffer> buffer;
        uint32_t offset = 0;
        uint32_t stride = 0;
    };
    std::map<uint32_t, uint32_t> render;                     // D3DRENDERSTATETYPE
    std::map<uint32_t, uint32_t> samplers;                   // sampler << 8 | D3DSAMPLERSTATETYPE
    std::map<uint32_t, uint32_t> stages;                     // stage << 8 | D3DTEXTURESTAGESTATETYPE
    std::map<uint32_t, std::shared_ptr<Texture>> textures;   // by sampler; null for none
    std::map<uint32_t, std::array<uint32_t, 16>> transforms; // D3DTRANSFORMSTATETYPE
    std::optional<std::array<uint32_t, 6>> viewport;         // D3DVIEWPORT9
    std::optional<std::array<uint32_t, 17>> material;        // D3DMATERIAL9
    std::map<uint32_t, std::array<uint32_t, 26>> lights;     // D3DLIGHT9
    std::map<uint32_t, uint32_t> lightsOn;
    std::map<uint32_t, std::array<uint32_t, 4>> clipPlanes;
    std::map<uint32_t, Stream> streams;
    std::map<uint32_t, uint32_t> frequencies;
    std::optional<std::shared_ptr<Buffer>> indices;
    std::optional<std::shared_ptr<DeviceChild>> declaration;
    std::optional<uint32_t> fvf;
    std::optional<std::shared_ptr<DeviceChild>> vertexShader;
    std::optional<std::shared_ptr<DeviceChild>> pixelShader;
    // Shader constants, a register each: float, int and bool.
    std::map<uint32_t, std::array<uint32_t, 4>> vertexFloats;
    std::map<uint32_t, std::array<uint32_t, 4>> vertexInts;
    std::map<uint32_t, uint32_t> vertexBools;
    std::map<uint32_t, std::array<uint32_t, 4>> pixelFloats;
    std::map<uint32_t, std::array<uint32_t, 4>> pixelInts;
    std::map<uint32_t, uint32_t> pixelBools;
    std::optional<std::array<uint32_t, 4>> scissor;
    std::optional<uint32_t> nPatchMode; // a float's bits
    /** Sets here what `other` sets. */
    void apply(const Settings &other);
    /** What `other` sets, from this: a state block's Capture. */
    Settings captured(const Settings &other) const;
};

/** The small objects a device makes: declarations, shaders, queries and state blocks. */
class DeviceChild : public ComObject {
public:
    Direct3d9::State *s = nullptr;
    std::weak_ptr<Device> device;
    const ComInterface *iface = nullptr;
    std::vector<uint32_t> words; // a declaration's D3DVERTEXELEMENT9s or a shader's tokens, as given
    uint32_t queryType = 0;      // a query's D3DQUERYTYPE
    bool issued = false;
    Settings settings; // a state block's
    std::optional<uint32_t> invoke(const ComInterface &face, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
};

/** A D3DPRESENT_PARAMETERS. */
struct PresentParameters {
    std::array<uint32_t, 14> words{};
    uint32_t width() const { return words[0]; }
    uint32_t height() const { return words[1]; }
    uint32_t format() const { return words[2]; }
    uint32_t backBuffers() const { return words[3]; }
    uint32_t multiSample() const { return words[4]; }
    uint32_t multiSampleQuality() const { return words[5]; }
    uint32_t window() const { return words[7]; }
    bool windowed() const { return words[8] != 0; }
    bool autoDepth() const { return words[9] != 0; }
    uint32_t depthFormat() const { return words[10]; }
    static PresentParameters read(const Cpu &c, uint32_t at);
    void write(Cpu &c, uint32_t at) const;
};

/** An IDirect3DSwapChain9: the device's, its back buffers. */
class SwapChain : public ComObject {
public:
    Direct3d9::State *s = nullptr;
    std::weak_ptr<Device> device;
    PresentParameters p;
    std::vector<std::shared_ptr<Surface>> back;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
};

/** An IDirect3D9: the one adapter. */
class Direct3D9 : public ComObject {
public:
    Direct3d9::State *s = nullptr;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
};

/** D3DCAPS9's 76 words, as the adapter gives them. */
std::array<uint32_t, 76> caps(uint32_t deviceType);
/** Whether a resource of `format` can be made for `usage` and `type`, as CheckDeviceFormat answers. */
bool supports(uint32_t usage, uint32_t type, uint32_t format);

/**
 * An IDirect3DDevice9 that records: its resources keep their memory, its
 * states are kept to be asked for again, and the calls of each frame are
 * kept as Direct3d9::Call, nothing drawn.
 */
class Device : public ComObject {
public:
    Direct3d9::State *s = nullptr;
    std::shared_ptr<Direct3D9> parent;
    uint32_t deviceType = 1;
    uint32_t focusWindow = 0;
    uint32_t behavior = 0;
    std::shared_ptr<SwapChain> chain;
    std::shared_ptr<Surface> depth; // the automatic depth buffer
    Settings now;
    std::array<std::shared_ptr<Surface>, 4> targets;
    std::shared_ptr<Surface> depthStencil;
    std::optional<Settings> recording; // what BeginStateBlock records
    bool inScene = false;
    bool softwareVertices = false;
    std::array<uint32_t, 384> gamma{}; // D3DGAMMARAMP's red, green and blue
    Direct3d9::Frame frame;

    /**
     * Makes the buffers a D3DPRESENT_PARAMETERS asks for, setting the size
     * of a windowed one that gives none.
     * @return A D3D result.
     */
    uint32_t makeChain(PresentParameters &p);
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
    /** Records a call, as the frame's. */
    void record(Direct3d9::Call call);

private:
    // Each part's methods (d3d9_device.cpp); nothing for another's.
    std::optional<uint32_t> invokeMaking(std::string_view m, Cpu &c);
    std::optional<uint32_t> invokeStates(std::string_view m, Cpu &c);
    std::optional<uint32_t> invokeShaders(std::string_view m, Cpu &c);
    std::optional<uint32_t> invokeDrawing(std::string_view m, Cpu &c);
    // The settings a Set changes: those recorded into a state block while
    // one is, else the device's own.
    Settings &settings() { return recording ? *recording : now; }
    std::shared_ptr<Surface> makeSurface(uint32_t width, uint32_t height, uint32_t format, uint32_t usage,
                                         uint32_t pool);
    uint32_t createTexture(Cpu &c, uint32_t type);
    uint32_t createBuffer(Cpu &c, uint32_t type);
    uint32_t present();
};

} // namespace reluva::x86::d3d9

namespace reluva::x86 {

/** What the DLL's objects share. */
struct Direct3d9::State {
    Win32Process &process;
    Cpu &cpu;
    d3d9::Interfaces interfaces; // (before com, which builds their tables and must go first)
    ComHost com;
    Totals totals;
    Frame last;
    Frame none;
    std::weak_ptr<d3d9::Device> current; // the device last made
    std::function<void(const Frame &)> *presented = nullptr;
    State(Win32Process &p);
    /** An object's interface pointer for the program, a reference with it, to `out` (if `out` is there). */
    void hand(Cpu &c, const std::shared_ptr<ComObject> &object, const ComInterface &iface, uint32_t out);
};

} // namespace reluva::x86
