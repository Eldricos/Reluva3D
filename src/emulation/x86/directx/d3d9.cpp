// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// d3d9.dll: Direct3DCreate9, the D3DPERF_ markers, and IDirect3D9, the one
// adapter, from Microsoft's DirectX 9 documentation of each.

#include "emulation/x86/directx/d3d9.h"

#include "emulation/x86/directx/d3d9_objects.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <utility>

namespace reluva::x86 {

namespace d3d9 {

namespace {

constexpr const char *kDll = "d3d9.dll";
constexpr uint32_t kSdkVersion = 32; // D3D_SDK_VERSION, Direct3D 9.0c's
constexpr uint32_t kRefresh = 60;    // the display's, in Hz
constexpr uint32_t kHal = 1;         // D3DDEVTYPE_HAL
constexpr uint32_t kCreateFpuPreserve = 0x2;
constexpr uint32_t kCreateVertexProcessing = 0x20 | 0x40 | 0x80; // software, hardware or mixed

const std::vector<ComInterface::Method> kUnknown = {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}};

std::vector<ComInterface::Method> with(std::vector<ComInterface::Method> m) {
    m.insert(m.begin(), kUnknown.begin(), kUnknown.end());
    return m;
}

const std::vector<ComInterface::Method> kResource = {
    {"GetDevice", 1},   {"SetPrivateData", 4}, {"GetPrivateData", 3}, {"FreePrivateData", 1},
    {"SetPriority", 1}, {"GetPriority", 0},    {"PreLoad", 0},        {"GetType", 0}};

// IDirect3DBaseTexture9's, after IDirect3DResource9's, and a texture
// kind's own after them.
std::vector<ComInterface::Method> texture(std::vector<ComInterface::Method> own) {
    std::vector<ComInterface::Method> m = kResource;
    m.insert(m.end(), {{"SetLOD", 1},
                       {"GetLOD", 0},
                       {"GetLevelCount", 0},
                       {"SetAutoGenFilterType", 1},
                       {"GetAutoGenFilterType", 0},
                       {"GenerateMipSubLevels", 0}});
    m.insert(m.end(), own.begin(), own.end());
    return with(m);
}

std::vector<ComInterface::Method> resource(std::vector<ComInterface::Method> own) {
    std::vector<ComInterface::Method> m = kResource;
    m.insert(m.end(), own.begin(), own.end());
    return with(m);
}

// The modes offered, at 60 Hz in both formats; the desktop's is added.
constexpr std::pair<int, int> kModes[] = {{640, 480},  {800, 600},  {1024, 768},  {1152, 864},
                                          {1280, 720}, {1280, 960}, {1280, 1024}, {1600, 1200}};

uint32_t displayFormat(int bits) {
    return bits == 16 ? kFmtR5G6B5 : kFmtX8R8G8B8;
}

bool isDisplayFormat(uint32_t format) {
    return format == kFmtX8R8G8B8 || format == kFmtR5G6B5 || format == kFmtX1R5G5B5;
}

// Back buffers of `back` shown on a display of `display`: the same, or with alpha.
bool showsOn(uint32_t back, uint32_t display) {
    return back == display || (display == kFmtX8R8G8B8 && back == kFmtA8R8G8B8) ||
           (display == kFmtX1R5G5B5 && back == kFmtA1R5G5B5);
}

std::vector<std::pair<int, int>> modes(const Win32Process &p) {
    std::vector<std::pair<int, int>> all(std::begin(kModes), std::end(kModes));
    const std::pair<int, int> desktop{p.screenWidth, p.screenHeight};
    if (std::find(all.begin(), all.end(), desktop) == all.end())
        all.push_back(desktop);
    std::stable_sort(all.begin(), all.end());
    return all;
}

// A D3DDISPLAYMODE.
void writeMode(Cpu &c, uint32_t at, int width, int height, uint32_t format) {
    c.write32(at, uint32_t(width));
    c.write32(at + 4, uint32_t(height));
    c.write32(at + 8, kRefresh);
    c.write32(at + 12, format);
}

uint32_t asBits(float f) {
    return std::bit_cast<uint32_t>(f);
}

} // namespace

Interfaces::Interfaces() {
    direct3d = {"IDirect3D9", "{81bdcbca-64d4-426d-ae8d-ad0147f4275c}",
                with({{"RegisterSoftwareDevice", 1},
                      {"GetAdapterCount", 0},
                      {"GetAdapterIdentifier", 3},
                      {"GetAdapterModeCount", 2},
                      {"EnumAdapterModes", 4},
                      {"GetAdapterDisplayMode", 2},
                      {"CheckDeviceType", 5},
                      {"CheckDeviceFormat", 6},
                      {"CheckDeviceMultiSampleType", 6},
                      {"CheckDepthStencilMatch", 5},
                      {"CheckDeviceFormatConversion", 4},
                      {"GetDeviceCaps", 3},
                      {"GetAdapterMonitor", 1},
                      {"CreateDevice", 6}})};
    device = {"IDirect3DDevice9", "{d0223b96-bf7a-43fd-92bd-a43b0d82b9eb}",
              with({{"TestCooperativeLevel", 0},
                    {"GetAvailableTextureMem", 0},
                    {"EvictManagedResources", 0},
                    {"GetDirect3D", 1},
                    {"GetDeviceCaps", 1},
                    {"GetDisplayMode", 2},
                    {"GetCreationParameters", 1},
                    {"SetCursorProperties", 3},
                    {"SetCursorPosition", 3},
                    {"ShowCursor", 1},
                    {"CreateAdditionalSwapChain", 2},
                    {"GetSwapChain", 2},
                    {"GetNumberOfSwapChains", 0},
                    {"Reset", 1},
                    {"Present", 4},
                    {"GetBackBuffer", 4},
                    {"GetRasterStatus", 2},
                    {"SetDialogBoxMode", 1},
                    {"SetGammaRamp", 3},
                    {"GetGammaRamp", 2},
                    {"CreateTexture", 8},
                    {"CreateVolumeTexture", 9},
                    {"CreateCubeTexture", 7},
                    {"CreateVertexBuffer", 6},
                    {"CreateIndexBuffer", 6},
                    {"CreateRenderTarget", 8},
                    {"CreateDepthStencilSurface", 8},
                    {"UpdateSurface", 4},
                    {"UpdateTexture", 2},
                    {"GetRenderTargetData", 2},
                    {"GetFrontBufferData", 2},
                    {"StretchRect", 5},
                    {"ColorFill", 3},
                    {"CreateOffscreenPlainSurface", 6},
                    {"SetRenderTarget", 2},
                    {"GetRenderTarget", 2},
                    {"SetDepthStencilSurface", 1},
                    {"GetDepthStencilSurface", 1},
                    {"BeginScene", 0},
                    {"EndScene", 0},
                    {"Clear", 6},
                    {"SetTransform", 2},
                    {"GetTransform", 2},
                    {"MultiplyTransform", 2},
                    {"SetViewport", 1},
                    {"GetViewport", 1},
                    {"SetMaterial", 1},
                    {"GetMaterial", 1},
                    {"SetLight", 2},
                    {"GetLight", 2},
                    {"LightEnable", 2},
                    {"GetLightEnable", 2},
                    {"SetClipPlane", 2},
                    {"GetClipPlane", 2},
                    {"SetRenderState", 2},
                    {"GetRenderState", 2},
                    {"CreateStateBlock", 2},
                    {"BeginStateBlock", 0},
                    {"EndStateBlock", 1},
                    {"SetClipStatus", 1},
                    {"GetClipStatus", 1},
                    {"GetTexture", 2},
                    {"SetTexture", 2},
                    {"GetTextureStageState", 3},
                    {"SetTextureStageState", 3},
                    {"GetSamplerState", 3},
                    {"SetSamplerState", 3},
                    {"ValidateDevice", 1},
                    {"SetPaletteEntries", 2},
                    {"GetPaletteEntries", 2},
                    {"SetCurrentTexturePalette", 1},
                    {"GetCurrentTexturePalette", 1},
                    {"SetScissorRect", 1},
                    {"GetScissorRect", 1},
                    {"SetSoftwareVertexProcessing", 1},
                    {"GetSoftwareVertexProcessing", 0},
                    {"SetNPatchMode", 1},
                    {"GetNPatchMode", 0},
                    {"DrawPrimitive", 3},
                    {"DrawIndexedPrimitive", 6},
                    {"DrawPrimitiveUP", 4},
                    {"DrawIndexedPrimitiveUP", 8},
                    {"ProcessVertices", 6},
                    {"CreateVertexDeclaration", 2},
                    {"SetVertexDeclaration", 1},
                    {"GetVertexDeclaration", 1},
                    {"SetFVF", 1},
                    {"GetFVF", 1},
                    {"CreateVertexShader", 2},
                    {"SetVertexShader", 1},
                    {"GetVertexShader", 1},
                    {"SetVertexShaderConstantF", 3},
                    {"GetVertexShaderConstantF", 3},
                    {"SetVertexShaderConstantI", 3},
                    {"GetVertexShaderConstantI", 3},
                    {"SetVertexShaderConstantB", 3},
                    {"GetVertexShaderConstantB", 3},
                    {"SetStreamSource", 4},
                    {"GetStreamSource", 4},
                    {"SetStreamSourceFreq", 2},
                    {"GetStreamSourceFreq", 2},
                    {"SetIndices", 1},
                    {"GetIndices", 1},
                    {"CreatePixelShader", 2},
                    {"SetPixelShader", 1},
                    {"GetPixelShader", 1},
                    {"SetPixelShaderConstantF", 3},
                    {"GetPixelShaderConstantF", 3},
                    {"SetPixelShaderConstantI", 3},
                    {"GetPixelShaderConstantI", 3},
                    {"SetPixelShaderConstantB", 3},
                    {"GetPixelShaderConstantB", 3},
                    {"DrawRectPatch", 3},
                    {"DrawTriPatch", 3},
                    {"DeletePatch", 1},
                    {"CreateQuery", 2}})};
    swapChain = {"IDirect3DSwapChain9", "{794950f2-adfc-458a-905e-10a10b0b503b}",
                 with({{"Present", 5},
                       {"GetFrontBufferData", 1},
                       {"GetBackBuffer", 3},
                       {"GetRasterStatus", 1},
                       {"GetDisplayMode", 1},
                       {"GetDevice", 1},
                       {"GetPresentParameters", 1}})};
    surface = {
        "IDirect3DSurface9", "{0cfbaf3a-9ff6-429a-99b3-a2796af8b89b}",
        resource(
            {{"GetContainer", 2}, {"GetDesc", 1}, {"LockRect", 3}, {"UnlockRect", 0}, {"GetDC", 1}, {"ReleaseDC", 1}})};
    volume = {"IDirect3DVolume9", "{24f416e6-1f67-4aa7-b88e-d33f6f3128a1}",
              with({{"GetDevice", 1},
                    {"SetPrivateData", 4},
                    {"GetPrivateData", 3},
                    {"FreePrivateData", 1},
                    {"GetContainer", 2},
                    {"GetDesc", 1},
                    {"LockBox", 3},
                    {"UnlockBox", 0}})};
    texture = {
        "IDirect3DTexture9", "{85c31227-3de5-4f00-9b3a-f11ac38c18b5}",
        d3d9::texture(
            {{"GetLevelDesc", 2}, {"GetSurfaceLevel", 2}, {"LockRect", 4}, {"UnlockRect", 1}, {"AddDirtyRect", 1}})};
    cubeTexture = {
        "IDirect3DCubeTexture9", "{fff32f81-d953-473a-9223-93d652aba93f}",
        d3d9::texture(
            {{"GetLevelDesc", 2}, {"GetCubeMapSurface", 3}, {"LockRect", 5}, {"UnlockRect", 2}, {"AddDirtyRect", 2}})};
    volumeTexture = {
        "IDirect3DVolumeTexture9", "{2518526c-e789-4111-a7b9-47ef328d13e6}",
        d3d9::texture(
            {{"GetLevelDesc", 2}, {"GetVolumeLevel", 2}, {"LockBox", 4}, {"UnlockBox", 1}, {"AddDirtyBox", 1}})};
    vertexBuffer = {"IDirect3DVertexBuffer9", "{b64bb1b5-fd70-4df6-bf91-19d0a12455e3}",
                    resource({{"Lock", 4}, {"Unlock", 0}, {"GetDesc", 1}})};
    indexBuffer = {"IDirect3DIndexBuffer9", "{7c9dd65e-d3f7-4529-acee-785830acde35}",
                   resource({{"Lock", 4}, {"Unlock", 0}, {"GetDesc", 1}})};
    declaration = {"IDirect3DVertexDeclaration9", "{dd13c59c-36fa-4098-a8fb-c7ed39dc8546}",
                   with({{"GetDevice", 1}, {"GetDeclaration", 2}})};
    vertexShader = {"IDirect3DVertexShader9", "{efc5557e-6265-4613-8a94-43857889eb36}",
                    with({{"GetDevice", 1}, {"GetFunction", 2}})};
    pixelShader = {"IDirect3DPixelShader9", "{6d3bdbdc-5b02-4415-b852-ce5e8bccb289}",
                   with({{"GetDevice", 1}, {"GetFunction", 2}})};
    stateBlock = {"IDirect3DStateBlock9", "{b07c4fe5-310d-4ba8-a23c-4f0f206f218b}",
                  with({{"GetDevice", 1}, {"Capture", 0}, {"Apply", 0}})};
    query = {"IDirect3DQuery9", "{d9771460-a695-4f26-bbd3-27b840b541cc}",
             with({{"GetDevice", 1}, {"GetType", 0}, {"GetDataSize", 0}, {"Issue", 1}, {"GetData", 3}})};
}

std::optional<FormatInfo> formatInfo(uint32_t format) {
    switch (format) {
    case kFmtR8G8B8:
        return FormatInfo{24, 0, false};
    case kFmtA8R8G8B8:
    case kFmtX8R8G8B8:
    case 31:  // A2B10G10R10
    case 32:  // A8B8G8R8
    case 33:  // X8B8G8R8
    case 34:  // G16R16
    case 35:  // A2R10G10B10
    case 62:  // X8L8V8U8
    case 63:  // Q8W8V8U8
    case 64:  // V16U16
    case 67:  // A2W10V10U10
    case 112: // G16R16F
    case 114: // R32F
        return FormatInfo{32, 0, false};
    case kFmtR5G6B5:
    case kFmtX1R5G5B5:
    case kFmtA1R5G5B5:
    case 26:         // A4R4G4B4
    case 29:         // A8R3G3B2
    case 30:         // X4R4G4B4
    case 40:         // A8P8
    case 51:         // A8L8
    case 60:         // V8U8
    case 61:         // L6V5U5
    case 81:         // L16
    case 111:        // R16F
    case 117:        // CxV8U8
    case 0x59565955: // UYVY
    case 0x32595559: // YUY2
        return FormatInfo{16, 0, false};
    case 27: // R3G3B2
    case 28: // A8
    case 41: // P8
    case 50: // L8
    case 52: // A4L4
        return FormatInfo{8, 0, false};
    case 36:  // A16B16G16R16
    case 110: // Q16W16V16U16
    case 113: // A16B16G16R16F
    case 115: // G32R32F
        return FormatInfo{64, 0, false};
    case 116: // A32B32G32R32F
        return FormatInfo{128, 0, false};
    case 0x31545844: // DXT1
        return FormatInfo{0, 8, false};
    case 0x32545844: // DXT2 to DXT5
    case 0x33545844:
    case 0x34545844:
    case 0x35545844:
        return FormatInfo{0, 16, false};
    case 70: // D16_LOCKABLE
    case kFmtD16:
    case 73: // D15S1
        return FormatInfo{16, 0, true};
    case 71: // D32
    case kFmtD24S8:
    case kFmtD24X8:
    case 79: // D24X4S4
    case 82: // D32F_LOCKABLE
    case 83: // D24FS8
        return FormatInfo{32, 0, true};
    case kFmtVertexData:
        return FormatInfo{8, 0, false};
    case kFmtIndex16:
        return FormatInfo{16, 0, false};
    case kFmtIndex32:
        return FormatInfo{32, 0, false};
    default:
        return std::nullopt;
    }
}

Layout layoutOf(const FormatInfo &f, uint32_t width, uint32_t height, uint32_t depth) {
    Layout l;
    l.width = std::max(width, 1u);
    l.height = std::max(height, 1u);
    l.depth = std::max(depth, 1u);
    if (f.blockBytes) {
        l.pitch = (l.width + 3) / 4 * f.blockBytes;
        l.slicePitch = l.pitch * ((l.height + 3) / 4);
    } else {
        l.pitch = ((l.width * f.bits + 7) / 8 + 3) & ~3u;
        l.slicePitch = l.pitch * l.height;
    }
    return l;
}

uint32_t fullChain(uint32_t width, uint32_t height, uint32_t depth) {
    uint32_t most = std::max({width, height, depth, 1u});
    uint32_t n = 1;
    while (most > 1) {
        most /= 2;
        ++n;
    }
    return n;
}

// D3DCAPS9, as a card of 2006 with shader model 3 answers: what each is
// is in docs/common/x86/direct3d9.md, with what the programs that use it
// check.
std::array<uint32_t, 76> caps(uint32_t deviceType) {
    return {
        deviceType,
        0,       // the adapter
        0x20000, // the scan line can be read
        // Gamma full screen and calibrated, managed and dynamic textures, mipmaps made
        0x20000 | 0x100000 | 0x10000000 | 0x20000000 | 0x40000000,
        0x20 | 0x80 | 0x100 | 0x200,         // alpha flips, sRGB shown, copies either way
        0x80000000u | 0x1 | 0x2 | 0x4 | 0x8, // shown at once, or at each first to fourth refresh
        0x1 | 0x2,                           // a colour cursor, at any size
        // Every memory, T&L vertices, DrawPrimitives2Ex, transform and
        // lighting and rasterization in hardware, a pure device.
        0x10 | 0x20 | 0x40 | 0x80 | 0x100 | 0x200 | 0x400 | 0x800 | 0x1000 | 0x2000 | 0x8000 | 0x10000 | 0x20000 |
            0x80000 | 0x100000,
        // MASKZ, culling, COLORWRITEENABLE, clipping scaled points and TL
        // vertices, TSSARGTEMP, BLENDOP, independent write masks, per-stage
        // constants, fog and specular alpha, separate alpha blending,
        // render targets of their own depths, blending into them.
        0x2 | 0x10 | 0x20 | 0x40 | 0x80 | 0x100 | 0x200 | 0x400 | 0x800 | 0x4000 | 0x8000 | 0x10000 | 0x20000 |
            0x40000 | 0x80000,
        // DITHER, ZTEST, fog by vertex and table, MIPMAPLODBIAS, fog by
        // range, anisotropy, W fog, Z fog, colour perspective, scissor,
        // slope-scaled and plain depth bias, multisampling toggled
        0x1 | 0x10 | 0x80 | 0x100 | 0x2000 | 0x10000 | 0x20000 | 0x100000 | 0x200000 | 0x400000 | 0x1000000 |
            0x2000000 | 0x4000000 | 0x8000000,
        0xff,   // Z compare: all
        0x3fff, // source and destination blends: all, BLENDFACTOR too
        0x3fff,
        0xff,                           // alpha compare: all
        0x8 | 0x200 | 0x4000 | 0x80000, // Gouraud colour, specular, alpha, fog
        // PERSPECTIVE, ALPHA, PROJECTED, cube, volume, mipmaps of each;
        // cubes and volumes a power of two a side, any other size of any
        0x1 | 0x4 | 0x400 | 0x800 | 0x2000 | 0x4000 | 0x8000 | 0x10000 | 0x20000 | 0x40000,
        0x07030700, // filters: point, linear and anisotropic; mipmaps point and linear
        0x03030300, // cubes', volumes': point and linear
        0x03030300,
        0x3f, // addressing: wrap, mirror, clamp, border, mirror once, by axis
        0x3f,
        0x1f, // lines: textures, Z test, blends, alpha test, fog
        4096, // texture size
        4096,
        512,  // a volume's side
        8192, // texture repeat
        4096, // aspect ratio
        16,   // anisotropy
        asBits(1e10f),
        asBits(-1e8f), // guard band
        asBits(-1e8f),
        asBits(1e8f),
        asBits(1e8f),
        0,
        0x1ff,        // stencil operations: all, two-sided
        8 | 0x100000, // 8 texture coordinate sets, PSIZE
        0x3ffffff,    // texture operations: all
        8,            // blend stages
        8,            // simultaneous textures
        0x1 | 0x2 | 0x8 | 0x10 | 0x20 | 0x40 |
            0x100, // TEXGEN, MATERIALSOURCE7, lights, LOCALVIEWER, tweening, sphere maps
        8,         // active lights
        6,         // user clip planes
        4,         // vertex blending
        8,
        asBits(8192.0f), // point size
        0xfffff,         // primitives
        0xfffff,         // vertex index
        16,              // streams
        255,             // stream stride
        0xfffe0300u,     // vertex shaders: version 3.0
        256,             // their constants
        0xffff0300u,     // pixel shaders: version 3.0
        asBits(65504.0f),
        0x1 | 0x10 | 0x40, // stream offsets, StretchRect from textures, elements sharing a stream offset
        0,
        0,
        0, // the master adapter
        0,
        1,
        0x33f,      // declaration types: all but UDEC3 and DEC3N
        4,          // render targets at once
        0x03000300, // StretchRect: point and linear
        // vs_2_x: predication, 24 deep dynamic flow, 32 temporaries, 4 deep static
        0x1,
        24,
        32,
        4,
        // ps_2_x: every extra, 24 deep dynamic flow, 32 temporaries, 4 deep static, 512 instructions
        0x1f,
        24,
        32,
        4,
        512,
        0x01000100, // vertex textures: point
        65535,      // shader instructions run
        65535,
        512, // shader model 3's slots
        512,
    };
}

bool supports(uint32_t usage, uint32_t type, uint32_t format) {
    const std::optional<FormatInfo> f = formatInfo(format);
    if (!f || format == kFmtVertexData || format == kFmtIndex16 || format == kFmtIndex32)
        return false;
    const bool eightBit = format == kFmtA8R8G8B8 || format == kFmtX8R8G8B8 || format == kFmtR5G6B5 ||
                          format == kFmtX1R5G5B5 || format == kFmtA1R5G5B5 || format == 26 || format == 30;
    const bool halfFloat = format == 111 || format == 112 || format == 113;
    const bool fullFloat = format == 114 || format == 115 || format == 116;
    if (f->depth)
        return (usage & kUsageDepthStencil) && type == kSurface &&
               (format == kFmtD16 || format == kFmtD24S8 || format == kFmtD24X8);
    if (usage & kUsageDepthStencil)
        return false;
    // None of these a card has, as a resource; UYVY and YUY2 only as plain surfaces.
    if (format == 27 || format == 29 || format == 31 || format == 33 || format == 35 || format == 40 || format == 41 ||
        format == 52 || format == 61 || format == 67 || format == 110 || format == 117 || format == kFmtR8G8B8 ||
        format == 0x59565955 || format == 0x32595559)
        return type == kSurface && usage == 0 && (format == 0x59565955 || format == 0x32595559);
    if (usage & kUsageRenderTarget) {
        if (!(eightBit && format != 26 && format != 30) && !halfFloat && !fullFloat && format != 34 && format != 36)
            return false;
    }
    if ((usage & 0x400) && !eightBit) // AUTOGENMIPMAP
        return false;
    if ((usage & 0x20000) && fullFloat) // QUERY_FILTER
        return false;
    if ((usage & 0x80000) && !(eightBit && format != 26 && format != 30) && format != 113) // POSTPIXELSHADER_BLENDING
        return false;
    if ((usage & 0x100000) && format != 114 && format != 116) // QUERY_VERTEXTEXTURE
        return false;
    if ((usage & 0x40000) && !eightBit) // QUERY_SRGBWRITE
        return false;
    if ((usage & 0x8000) && format != 60 && format != 62 && format != 63 && format != 64) // QUERY_LEGACYBUMPMAP
        return false;
    if ((usage & 0x4000) && format != 114) // DMAP
        return false;
    return type == kSurface || type == kTexture || type == kCubeTexture || type == kVolumeTexture;
}

PresentParameters PresentParameters::read(const Cpu &c, uint32_t at) {
    PresentParameters p;
    for (uint32_t i = 0; i < p.words.size(); ++i)
        p.words[i] = c.read32(at + 4 * i);
    return p;
}

void PresentParameters::write(Cpu &c, uint32_t at) const {
    for (uint32_t i = 0; i < words.size(); ++i)
        c.write32(at + 4 * i, words[i]);
}

const ComInterface *Direct3D9::query(const std::string &iid) {
    return iid == s->interfaces.direct3d.iid ? &s->interfaces.direct3d : nullptr;
}

std::optional<uint32_t> Direct3D9::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    const Win32Process &p = s->process;
    if (m == "RegisterSoftwareDevice")
        return kOk;
    if (m == "GetAdapterCount")
        return 1;
    // Every other's first argument is the adapter.
    if (c.arg(1) != 0)
        return m == "GetAdapterModeCount" || m == "GetAdapterMonitor" ? 0 : kInvalidCall;
    if (m == "GetAdapterMonitor")
        return 1;                   // the one monitor
    if (m == "GetAdapterModeCount") // (adapter, format)
        return c.arg(2) == kFmtX8R8G8B8 || c.arg(2) == kFmtR5G6B5 ? uint32_t(modes(p).size()) : 0;
    if (m == "EnumAdapterModes") { // (adapter, format, index, D3DDISPLAYMODE*)
        const auto all = modes(p);
        if ((c.arg(2) != kFmtX8R8G8B8 && c.arg(2) != kFmtR5G6B5) || c.arg(3) >= all.size() || !c.valid(c.arg(4), 16))
            return kInvalidCall;
        writeMode(c, c.arg(4), all[c.arg(3)].first, all[c.arg(3)].second, c.arg(2));
        return kOk;
    }
    if (m == "GetAdapterDisplayMode") {
        if (!c.valid(c.arg(2), 16))
            return kInvalidCall;
        writeMode(c, c.arg(2), p.screenWidth, p.screenHeight, displayFormat(p.screenBits));
        return kOk;
    }
    if (m == "GetAdapterIdentifier") { // (adapter, flags, D3DADAPTER_IDENTIFIER9*)
        constexpr uint32_t kSize = 1100;
        const uint32_t at = c.arg(3);
        if (!c.valid(at, kSize))
            return kInvalidCall;
        std::memset(c.memory().data() + at, 0, kSize);
        c.writeString(at, "reluva.dll", 512);
        c.writeString(at + 512, "Reluva Direct3D 9 recording device", 512);
        c.writeString(at + 1024, "\\\\.\\DISPLAY1", 32);
        // DriverVersion 6.14.0.1, as Windows XP's drivers are numbered: the
        // low half's subversion and build, the high half's product and version.
        c.write32(at + 1056, 1);
        c.write32(at + 1060, 0x6000e);
        ComHost::writeGuid(c, at + 1080, "{5265c075-6100-4d39-9eb5-6c6c4f775700}");
        c.write32(at + 1096, (c.arg(2) & 2) ? 1 : 0); // D3DENUM_WHQL_LEVEL: certified
        return kOk;
    }
    if (m == "CheckDeviceType") { // (adapter, type, display, back buffer, windowed)
        const uint32_t display = c.arg(3);
        const uint32_t back = c.arg(4) ? c.arg(4) : display;
        if (c.arg(2) != kHal)
            return kNotAvailable;
        if (!isDisplayFormat(display) || !showsOn(back, display) ||
            (c.arg(5) && display != displayFormat(p.screenBits)))
            return kNotAvailable;
        return kOk;
    }
    if (m == "CheckDeviceFormat") // (adapter, type, display, usage, D3DRESOURCETYPE, format)
        return c.arg(2) == kHal && isDisplayFormat(c.arg(3)) && supports(c.arg(4), c.arg(5), c.arg(6)) ? kOk
                                                                                                       : kNotAvailable;
    if (m == "CheckDeviceMultiSampleType") { // (adapter, type, format, windowed, D3DMULTISAMPLE_TYPE, levels*)
        const uint32_t samples = c.arg(5);
        const std::optional<FormatInfo> f = formatInfo(c.arg(3));
        const bool target = f && (f->depth || supports(kUsageRenderTarget, kSurface, c.arg(3)));
        // None, two or four samples, and non-maskable at four levels of quality.
        const uint32_t levels = samples == 1 ? 4 : 1;
        if (c.arg(2) != kHal || !target || (samples != 0 && samples != 1 && samples != 2 && samples != 4))
            return kNotAvailable;
        if (c.arg(6) && c.valid(c.arg(6), 4))
            c.write32(c.arg(6), levels);
        return kOk;
    }
    if (m == "CheckDepthStencilMatch") { // (adapter, type, display, target, depth)
        const std::optional<FormatInfo> depth = formatInfo(c.arg(5));
        if (c.arg(2) != kHal || !depth || !depth->depth || !supports(kUsageDepthStencil, kSurface, c.arg(5)))
            return kNotAvailable;
        return kOk;
    }
    if (m == "CheckDeviceFormatConversion") // (adapter, type, from, to)
        return c.arg(2) == kHal && formatInfo(c.arg(3)) && isDisplayFormat(c.arg(4)) ? kOk : kNotAvailable;
    if (m == "GetDeviceCaps") { // (adapter, type, D3DCAPS9*)
        if (c.arg(2) != kHal)
            return kNotAvailable;
        if (!c.valid(c.arg(3), 76 * 4))
            return kInvalidCall;
        const auto all = caps(c.arg(2));
        for (uint32_t i = 0; i < all.size(); ++i)
            c.write32(c.arg(3) + 4 * i, all[i]);
        return kOk;
    }
    if (m == "CreateDevice") { // (adapter, type, focus window, behaviour, D3DPRESENT_PARAMETERS*, out)
        const uint32_t out = c.arg(6);
        if (!c.valid(out, 4) || !c.valid(c.arg(5), 56))
            return kInvalidCall;
        c.write32(out, 0);
        if (c.arg(2) != kHal)
            return kNotAvailable;
        if (!(c.arg(4) & kCreateVertexProcessing))
            return kInvalidCall;
        auto device = std::make_shared<Device>();
        device->s = s;
        device->parent = std::static_pointer_cast<Direct3D9>(shared_from_this());
        device->deviceType = c.arg(2);
        device->focusWindow = c.arg(3);
        device->behavior = c.arg(4);
        device->softwareVertices = (c.arg(4) & 0x20) != 0;
        PresentParameters params = PresentParameters::read(c, c.arg(5));
        if (const uint32_t r = device->makeChain(params))
            return r;
        params.write(c, c.arg(5));
        // Direct3D puts the thread's FPU in single precision, unless asked not to.
        if (!(c.arg(4) & kCreateFpuPreserve))
            c.fpu.control &= ~0x300;
        s->current = device;
        ++s->totals.devices;
        s->hand(c, device, s->interfaces.device, out);
        return kOk;
    }
    return std::nullopt;
}

} // namespace d3d9

// Every interface is defined at once, so that the process lists them all as
// stood in for (media-needs reads that list), not only those made so far.
Direct3d9::State::State(Win32Process &p) : process(p), cpu(p.cpu()), com(p) {
    for (ComInterface *iface :
         {&interfaces.direct3d, &interfaces.device, &interfaces.swapChain, &interfaces.surface, &interfaces.volume,
          &interfaces.texture, &interfaces.cubeTexture, &interfaces.volumeTexture, &interfaces.vertexBuffer,
          &interfaces.indexBuffer, &interfaces.declaration, &interfaces.vertexShader, &interfaces.pixelShader,
          &interfaces.stateBlock, &interfaces.query})
        com.define(*iface);
}

void Direct3d9::State::hand(Cpu &c, const std::shared_ptr<ComObject> &object, const ComInterface &iface, uint32_t out) {
    const uint32_t pointer = com.hand(object, iface);
    if (out && c.valid(out, 4))
        c.write32(out, pointer);
}

Direct3d9::Direct3d9(Win32Process &process) : _s(std::make_unique<State>(process)) {
    State *s = _s.get();
    s->presented = &presented;
    // Direct3DCreate9(SDK version): Direct3D 9.0c's alone, as the
    // documentation says it fails on another.
    process.provideStdcall(d3d9::kDll, "Direct3DCreate9", 1, [s](Cpu &c) -> uint32_t {
        if (c.arg(0) != d3d9::kSdkVersion)
            return 0;
        auto d3d = std::make_shared<d3d9::Direct3D9>();
        d3d->s = s;
        return s->com.hand(d3d, s->interfaces.direct3d);
    });
    // The markers PIX reads: nothing reads them here. D3DPERF_BeginEvent and
    // EndEvent give the depth of events they leave; none is nested.
    process.provideStdcall(d3d9::kDll, "D3DPERF_BeginEvent", 2, [](Cpu &) { return 0u; });
    process.provideStdcall(d3d9::kDll, "D3DPERF_EndEvent", 0, [](Cpu &) { return ~0u; });
    process.provideStdcall(d3d9::kDll, "D3DPERF_SetMarker", 2, [](Cpu &) { return 0u; });
    process.provideStdcall(d3d9::kDll, "D3DPERF_SetRegion", 2, [](Cpu &) { return 0u; });
    process.provideStdcall(d3d9::kDll, "D3DPERF_QueryRepeatFrame", 0, [](Cpu &) { return 0u; });
    process.provideStdcall(d3d9::kDll, "D3DPERF_SetOptions", 1, [](Cpu &) { return 0u; });
    // Nothing is profiling the program.
    process.provideStdcall(d3d9::kDll, "D3DPERF_GetStatus", 0, [](Cpu &) { return 0u; });
}

Direct3d9::~Direct3d9() = default;

const Direct3d9::Totals &Direct3d9::totals() const {
    return _s->totals;
}

const Direct3d9::Frame &Direct3d9::lastFrame() const {
    return _s->last;
}

const Direct3d9::Frame &Direct3d9::frame() const {
    const std::shared_ptr<d3d9::Device> device = _s->current.lock();
    return device ? device->frame : _s->none;
}

bool Direct3d9::record(uint32_t device, Call call) {
    d3d9::Device *d = _s->com.as<d3d9::Device>(device);
    if (!d)
        return false;
    d->record(std::move(call));
    return true;
}

} // namespace reluva::x86
