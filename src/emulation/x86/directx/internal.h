// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What DirectDraw and Direct3D share: the interfaces, surfaces and pixel
// formats. Structure offsets are those of the DirectX 7 SDK's definitions.

#pragma once

#include "emulation/x86/com.h"
#include "emulation/x86/directx/directx.h"

#include <array>
#include <map>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace reluva::x86::dx {

/** The DDERR_ and D3DERR_ results the stand-ins return. */
///@{
constexpr uint32_t kDDOk = 0;
constexpr uint32_t kDDErrGeneric = 0x80004005u;
constexpr uint32_t kDDErrInvalidParams = 0x80070057u;
constexpr uint32_t kDDErrOutOfMemory = 0x8007000eu;
constexpr uint32_t kDDErrUnsupported = 0x80004001u;
constexpr uint32_t kDDErrNotFound = 0x887600ffu;
constexpr uint32_t kDDErrInvalidObject = 0x88760082u;
constexpr uint32_t kDDErrSurfaceBusy = 0x887601aeu;
constexpr uint32_t kDDErrNoClipList = 0x887600cdu;
constexpr uint32_t kDDErrNotLocked = 0x887602b8u;
constexpr uint32_t kDDErrNoPalette = 0x887600ffu;
constexpr uint32_t kDDErrInvalidMode = 0x88760078u;
constexpr uint32_t kDDErrInvalidRect = 0x88760096u;
constexpr uint32_t kDDErrNoBlitHw = 0x8876023au;
constexpr uint32_t kDDErrNotFlippable = 0x887601e5u;
constexpr uint32_t kDDErrNoColorKey = 0x887600d7u;
constexpr uint32_t kD3DErrInvalidVertexType = 0x887602d4u;
constexpr uint32_t kDDErrCantCreateDc = 0x8876024bu;
///@}

/** DDPIXELFORMAT's flags. */
enum : uint32_t {
    kPfAlphaPixels = 0x1,
    kPfFourCC = 0x4,
    kPfPaletteIndexed8 = 0x20,
    kPfRgb = 0x40,
    kPfZBuffer = 0x400,
    kPfStencilBuffer = 0x4000,
    kPfLuminance = 0x20000,
    kPfBumpLuminance = 0x40000,
    kPfBumpDuDv = 0x80000
};
/** DXT1's four characters, as DDPIXELFORMAT and D3DFORMAT have them; DXT2 to DXT5 differ in the last. */
constexpr uint32_t kDxt1 = 0x31545844;
/**
 * A DDPIXELFORMAT: the channels' masks. For a Z buffer, `bits` is its
 * depth with any stencil bits, `r` how many those are, `g` its Z mask and
 * `b` its stencil mask (zFormat()).
 */
struct PixelFormat {
    uint32_t flags = 0;
    uint32_t fourCC = 0;
    uint32_t bits = 0;
    uint32_t r = 0;
    uint32_t g = 0;
    uint32_t b = 0;
    uint32_t a = 0;
    /** Whether every field is the same. */
    bool operator==(const PixelFormat &o) const {
        return flags == o.flags && fourCC == o.fourCC && bits == o.bits && r == o.r && g == o.g && b == o.b && a == o.a;
    }
    /** Whether it's a Z buffer's. */
    bool isZ() const { return flags & kPfZBuffer; }
    /** A Z buffer's bits that are its stencil's, 0 for none. */
    uint32_t stencilMask() const { return (flags & kPfStencilBuffer) ? b : 0; }
    /**
     * Which of a bump map's channels are signed, a bit each for red,
     * green, blue and alpha (its u, v, w and q); 0 for any other format.
     */
    uint32_t signedChannels() const {
        return !(flags & kPfBumpDuDv) ? 0 : 3u | (b && !(flags & kPfBumpLuminance) ? 4u : 0) | (a ? 8u : 0);
    }
    /** Bytes per pixel. */
    uint32_t bytes() const { return (bits + 7) / 8; }
    /** A compressed format's bytes for each block of 4 x 4 pixels (DXT1 to DXT5); 0 for any other. */
    uint32_t blockBytes() const { return !(flags & kPfFourCC) ? 0 : fourCC == kDxt1 ? 8 : 16; }
    /** The DDPIXELFORMAT at `p` in the process's memory, and one written there (with its dwSize, 32). */
    ///@{
    static PixelFormat read(Cpu &c, uint32_t p);
    void write(Cpu &c, uint32_t p) const;
    ///@}
    /**
     * A pixel's value as 0xAARRGGBB (alpha 255 without an alpha mask), and
     * back. A palettized value is looked up in `palette` (256 colours as
     * 0xAARRGGBB; without one, a grey of the index); from 0xAARRGGBB, it is
     * the blue taken as the index.
     */
    ///@{
    uint32_t toArgb(uint32_t value, const uint32_t *palette) const;
    uint32_t fromArgb(uint32_t argb) const;
    ///@}
};

/** A compressed image's pixels as 0xAARRGGBB, `fourCC` DXT1 to DXT5; `blocks` holds a whole number of blocks. */
std::vector<uint32_t> decodeBlocks(uint32_t fourCC, const uint8_t *blocks, int width, int height);

/**
 * The value a buffer is filled with where a scene kept for the engine
 * shows through (DirectX::SceneCapture::kInstead): the faintest red,
 * green and blue together, a colour programs rarely draw.
 */
inline uint32_t sceneKey(const PixelFormat &f) {
    return (f.r & (~f.r + 1)) | (f.g & (~f.g + 1)) | (f.b & (~f.b + 1));
}

/**
 * PixelFormat::toArgb for many pixels of one format: each channel's
 * position worked out once, its scaling to 8 bits a table.
 */
class ArgbConverter {
public:
    /** A converter for `format`; `palette` (or null) has to outlive it. */
    ArgbConverter(const PixelFormat &format, const uint32_t *palette);
    /** A pixel's value as 0xAARRGGBB, as PixelFormat::toArgb gives it. */
    uint32_t operator()(uint32_t value) const {
        if (_wide)
            return (*_wide)[value & 0xffff];
        if (_direct)
            return _alpha ? (value & 0xffffffu) | _alpha : value;
        if (_general)
            return _format.toArgb(value, _palette);
        uint32_t argb = _alpha;
        for (const Channel &c : _channels)
            argb |= uint32_t(c.table[((value >> c.shift) & c.mask) >> c.drop]) << c.to;
        return argb;
    }
    /** Converts `count` pixels from `bytes` (stored in the format) to `out`. */
    void row(const uint8_t *bytes, int count, uint32_t *out) const;

private:
    struct Channel {
        uint32_t shift = 0;
        uint32_t mask = 0;
        uint32_t drop = 0;
        uint32_t to = 0;
        uint8_t table[256]{};
    };
    PixelFormat _format;
    const uint32_t *_palette;
    bool _general = false; // palettized or luminance: toArgb itself
    uint32_t _alpha = 0;   // 0xff000000 without an alpha channel
    std::vector<Channel> _channels;
    // 16-bit formats: every value's colour, shared by every converter of
    // the format.
    std::shared_ptr<const std::vector<uint32_t>> _wide;
    // 32-bit 0x(AA)RRGGBB: the value is the colour (its alpha 255 without
    // an alpha channel).
    bool _direct = false;
};
/** The display's format at `bits` per pixel: 8 (palettized), 16 (565), 24, 32 (X888). */
PixelFormat rgbFormat(int bits);
/** A Z buffer's format at `bits` per pixel, all of them Z. */
PixelFormat zFormat(int bits);
/** Texture formats offered: 565, 1555, 4444, 555, 8888, X888. */
std::vector<PixelFormat> textureFormats();

/** DDSCAPS2's first word's flags. */
enum : uint32_t {
    kCapsAlpha = 0x2,
    kCapsBackBuffer = 0x4,
    kCapsComplex = 0x8,
    kCapsFlip = 0x10,
    kCapsFrontBuffer = 0x20,
    kCapsOffscreenPlain = 0x40,
    kCapsPalette = 0x100,
    kCapsPrimarySurface = 0x200,
    kCapsSystemMemory = 0x800,
    kCapsTexture = 0x1000,
    kCaps3DDevice = 0x2000,
    kCapsVideoMemory = 0x4000,
    kCapsVisible = 0x8000,
    kCapsZBuffer = 0x20000,
    kCapsMipMap = 0x400000,
    kCapsLocalVidMem = 0x10000000,
    kCapsNonLocalVidMem = 0x08000000
};
/** DDSCAPS2's second word's flags. */
///@{
constexpr uint32_t kCaps2TextureManage = 0x10;
constexpr uint32_t kCaps2MipMapSubLevel = 0x10000;
///@}

/** A RECT: right and bottom are past the edge. */
struct Rect {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
    /** Its size; negative if it's back to front. */
    ///@{
    int width() const { return right - left; }
    int height() const { return bottom - top; }
    ///@}
    /** The RECT at `p` in the process's memory. */
    static Rect read(Cpu &c, uint32_t p);
};

class DirectDraw;
class GpuRaster;
class Surface;
class Palette;
class Clipper;
struct Resource8;

/** Where a surface's pixels are, and how they're laid out. */
struct SurfaceData {
    int width = 0;
    int height = 0;
    int pitch = 0;       // bytes from one row to the next
    uint32_t memory = 0; // in the process
    PixelFormat format;
    std::array<uint32_t, 4> caps{};
    uint64_t version = 1; // changes whenever the pixels may have
    /** The rows of memory, `pitch` apart: of blocks, in a compressed format. */
    int rows() const { return format.blockBytes() ? (height + 3) / 4 : height; }
};

/** An IDirectDrawSurface7 (and the older surface interfaces). */
class Surface : public ComObject {
public:
    SurfaceData d;
    bool hasSrcKey = false;
    bool hasDestKey = false;
    uint32_t srcKeyLow = 0;
    uint32_t srcKeyHigh = 0;
    uint32_t destKeyLow = 0;
    uint32_t destKeyHigh = 0;
    std::shared_ptr<Palette> palette;
    std::shared_ptr<Clipper> clipper;
    // Surfaces attached to this one: a flipping chain's next buffer, its Z
    // buffer, the next smaller mip level.
    std::vector<std::shared_ptr<Surface>> attached;
    // A flipping chain's front buffer lists the chain: itself, then its back
    // buffers in order.
    std::vector<Surface *> chain;
    int locks = 0;
    uint32_t dc = 0; // GetDC's
    uint32_t priority = 0;
    uint32_t lod = 0;
    DirectX::State *s = nullptr;

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
    /** A Direct3D 1 device asked of the surface by the device's IID (d3d5.cpp). */
    std::shared_ptr<ComObject> aggregate(const std::string &iid, const ComInterface *&iface) override;
    /** IDirect3DTexture's and IDirect3DTexture2's methods on the surface (d3d5.cpp). */
    std::optional<uint32_t> invokeTexture(const ComInterface &iface, int index, Cpu &c);
    ~Surface() override;
    std::shared_ptr<ComObject> legacyDevice; // the Direct3D 1 device on it, once asked for
    uint32_t textureHandle = 0;              // its D3DTEXTUREHANDLE, once asked for

    /** What it is to Direct3D 8, if that made it: an IDirect3DSurface8 or IDirect3DTexture8 then, and no other. */
    std::shared_ptr<Resource8> resource;
    /** Those interfaces' methods and their finding (d3d8_resource.cpp). */
    ///@{
    std::optional<uint32_t> invoke8(const ComInterface &iface, int index, Cpu &c);
    const ComInterface *query8(const std::string &iid) const;
    ///@}

    /**
     * A pixel's value as stored, and one stored; unchecked against the
     * surface's size (memory outside the process's reads 0).
     */
    ///@{
    uint32_t pixel(int x, int y) const;
    void setPixel(int x, int y, uint32_t value);
    ///@}
    /** A pixel as 0xAARRGGBB. */
    uint32_t argb(int x, int y) const;
    /** The palette's 256 colours as 0xAARRGGBB, or nullptr. */
    const uint32_t *paletteArgb() const;
    /** Notes that the pixels may have changed (d.version). */
    void touched() { ++d.version; }

    /** IDirectDrawSurface's Flip, Blt and BltFast, their arguments read from `c`; a DD_OK or DDERR_ result. */
    ///@{
    uint32_t flip(Cpu &c, const ComInterface &iface);
    uint32_t blt(Cpu &c);
    uint32_t bltFast(Cpu &c);
    ///@}
    /**
     * Blt to the primary with DirectX::presentLate: a plain copy from a
     * surface a device draws to, done in turn with its draws.
     * @return False, having done nothing, for any other.
     */
    bool bltLate(Surface *src, uint32_t srcRect, const Rect &to, uint32_t flags, Cpu &c);
    /**
     * With DirectX::DrawThreads::kGpu, a copy onto this surface done on the
     * GPU (GpuRaster::blit), if it keeps it.
     * @return False, having done nothing, for any other.
     */
    bool bltOnGpu(const Surface &src, const Rect &from, const Rect &to, bool keyed, uint32_t keyLow, uint32_t keyHigh);
    /**
     * Copies src's `from` onto `to` here, stretching and clipped to both
     * surfaces; with a source colour key, its colours are left out.
     */
    void copy(const Surface &src, Rect from, Rect to, bool keyed, uint32_t keyLow, uint32_t keyHigh);
    /** Fills `r`, clipped to the surface, with a pixel's value. */
    void fill(Rect r, uint32_t value);
    /** The whole surface. */
    Rect bounds() const { return {0, 0, d.width, d.height}; }
};

/** An IDirectDrawPalette. */
class Palette : public ComObject {
public:
    std::array<uint32_t, 256> argb{}; // from PALETTEENTRY's r, g, b
    uint32_t caps = 0;
    DirectX::State *s = nullptr;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
};

/** An IDirectDrawClipper: only the window it clips to. */
class Clipper : public ComObject {
public:
    uint32_t window = 0;
    DirectX::State *s = nullptr;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
};

class Device;

/**
 * The DirectDraw object: IDirectDraw to IDirectDraw7, and IDirect3D2 and
 * IDirect3D7 (which programs get from it with QueryInterface).
 */
class DirectDraw : public ComObject {
public:
    DirectX::State *s = nullptr;
    bool emulationOnly = false; // made for DirectDraw's software emulation
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
    /** IDirect3D7's methods (d3d7.cpp), as ComObject::invoke runs them. */
    std::optional<uint32_t> invoke3d(const ComInterface &iface, int index, Cpu &c);
    /** IDirect3D's and IDirect3D2's methods (d3d5.cpp), as ComObject::invoke runs them. */
    std::optional<uint32_t> invoke3d5(const ComInterface &iface, int index, Cpu &c) const;

private:
    uint32_t createSurface(Cpu &c, const ComInterface &iface);
    uint32_t enumModes(Cpu &c, const ComInterface &iface);
    void writeCaps(Cpu &c, uint32_t p, bool hardware) const;
};

/** Each interface's methods, one set for a DirectX: ComHost::define makes their vtables. */
struct Interfaces {
    ComInterface directDraw;
    ComInterface directDraw2;
    ComInterface directDraw4;
    ComInterface directDraw7;
    ComInterface surface;
    ComInterface surface2;
    ComInterface surface3;
    ComInterface surface4;
    ComInterface surface7;
    ComInterface palette;
    ComInterface clipper;
    ComInterface gammaControl;
    ComInterface direct3d;
    ComInterface direct3d2;
    ComInterface device1;
    ComInterface executeBuffer;
    ComInterface viewport;
    ComInterface viewport2;
    ComInterface material;
    ComInterface material2;
    ComInterface light;
    ComInterface texture;
    ComInterface texture2;
    ComInterface direct3d7;
    ComInterface device2;
    ComInterface device7;
    ComInterface vertexBuffer7;
    ComInterface direct3d8;
    ComInterface device8;
    ComInterface surface8;
    ComInterface texture8;
    ComInterface cubeTexture8;
    ComInterface vertexBuffer8;
    ComInterface indexBuffer8;
    Interfaces();
};

/** The interfaces' and devices' IIDs, as ComHost::guid writes them. */
///@{
extern const char *const kIidDirectDraw;
extern const char *const kIidDirectDraw2;
extern const char *const kIidDirectDraw4;
extern const char *const kIidDirectDraw7;
extern const char *const kIidSurface;
extern const char *const kIidSurface2;
extern const char *const kIidSurface3;
extern const char *const kIidSurface4;
extern const char *const kIidSurface7;
extern const char *const kIidPalette;
extern const char *const kIidClipper;
extern const char *const kIidGammaControl;
extern const char *const kIidDirect3D;
extern const char *const kIidDirect3D2;
extern const char *const kIidDevice1;
extern const char *const kIidExecuteBuffer;
extern const char *const kIidViewport;
extern const char *const kIidViewport2;
extern const char *const kIidMaterial;
extern const char *const kIidMaterial2;
extern const char *const kIidLight;
extern const char *const kIidTexture;
extern const char *const kIidRampDevice;
extern const char *const kIidDirect3D7;
extern const char *const kIidDevice2;
extern const char *const kIidDevice7;
extern const char *const kIidVertexBuffer7;
extern const char *const kIidHalDevice;
extern const char *const kIidTnLHalDevice;
extern const char *const kIidRgbDevice;
extern const char *const kIidMmxDevice;
extern const char *const kIidRefDevice;
extern const char *const kIidTexture2;
///@}

} // namespace reluva::x86::dx

namespace reluva::x86 {

/** What a DirectX's objects share: the display, the devices and the COM host. */
struct DirectX::State {
    DirectX &owner;
    Win32Process &process;
    Cpu &cpu;
    // The Direct3D devices, whose draws may still be drawing on threads of
    // their own: finishDraws waits for them, before anything else touches
    // surfaces' pixels. (Before com, which holds the devices, so it's there
    // while they go.)
    std::set<dx::Device *> devices;
    // With DirectX::presentLate: whether a flip's frame waits to be shown at
    // the next, and the draws each device had queued by that flip. (Before
    // com too: a device going takes itself out.)
    bool latePending = false;
    std::map<dx::Device *, uint64_t> lateDraws;
    // gpuRaster()'s, and whether it's been tried. (Before com too: a device
    // going finishes what it drew there.)
    std::shared_ptr<dx::GpuRaster> gpu; // (shared: its type is gpu_raster.h's)
    bool gpuTried = false;
    ComHost com;
    dx::Interfaces interfaces;
    DirectX::Frame frame;
    // The display: its mode, and whether the program owns it (fullscreen).
    int width = 0;
    int height = 0;
    int bits = 0;
    bool exclusive = false;
    bool noWindowChanges = false;
    bool fpuPreserve = false;
    // The display's gamma ramp (IDirectDrawGammaControl): red, green and
    // blue, 256 entries each, 0..65535; applied to the frames shown.
    std::array<uint16_t, 768> gamma = identityGamma();
    /** The ramp that changes nothing. */
    static std::array<uint16_t, 768> identityGamma() {
        std::array<uint16_t, 768> g{};
        for (size_t i = 0; i < 768; ++i)
            g[i] = uint16_t((i % 256) * 257);
        return g;
    }
    // while a mode is set: the desktop's
    int desktopWidth = 0;
    int desktopHeight = 0;
    int desktopBits = 0;
    uint32_t window = 0;
    uint32_t videoUsed = 0;
    std::weak_ptr<dx::Surface> primary;
    std::shared_ptr<dx::DirectDraw> directDraw;
    /**
     * With DirectX::DrawThreads::kGpu, the GPU drawing the devices'
     * triangles: made when first wanted; null if there's no GPU, when
     * DirectX::drawThreads becomes kAuto.
     */
    dx::GpuRaster *gpuRaster();
    // Direct3D 1 and 2's handles, which the program passes in render states
    // and execute buffers: textures (D3DTEXTUREHANDLE) and materials
    // (D3DMATERIALHANDLE), from 1.
    std::map<uint32_t, std::weak_ptr<dx::Surface>> textureHandles;
    std::map<uint32_t, std::weak_ptr<ComObject>> materialHandles;
    uint32_t nextHandle = 1;
    // With DirectX::sceneCapture: the scene being drawn into each buffer of
    // the flipping chain (by its memory), until it's shown.
    std::map<uint32_t, std::shared_ptr<DirectX::Scene>> scenes;

    /** The state of `o`, whose objects live in `p`. */
    State(DirectX &o, Win32Process &p) : owner(o), process(p), cpu(p.cpu()), com(p) {}
    /** Waits for every device's draws to be done. */
    void finishDraws();
    /**
     * The same, but for the GPU's (DirectX::DrawThreads::kGpu) only those
     * into `a` and `b` (either may be null): before their pixels are read
     * or written.
     */
    void finishDrawsFor(const dx::Surface *a, const dx::Surface *b);
    /**
     * Copies the primary surface (with a window, its client area) to the
     * frame and tells the engine: once its draws are done, or
     * (presentShown) as it is.
     */
    ///@{
    void present();
    void presentShown();
    // A window's picture drawn through GDI (Win32Process::windowDrawn), as
    // a frame: how a game windowed shows its frames.
    void presentWindow(uint32_t window, const uint32_t *pixels, int width, int height);
    // The gamma ramp (IDirectDrawGammaControl's) on the frame.
    void applyGamma();
    ///@}
    /**
     * With DirectX::presentLate: shows the frame before, once the draws
     * queued by its flip or blt are done (or the primary as it is, if
     * there's none).
     */
    void presentFrameBefore();
    /** A Z buffer filled with `value` (Blt's depth fill): the scenes kept that use it clear their depth. */
    void depthFilled(dx::Surface &z, uint32_t value);

    /**
     * Sets the display's mode, the program's window covering it if it owns
     * the display.
     * @return False, having done nothing, if the mode isn't offered.
     */
    bool setMode(int modeWidth, int modeHeight, int modeBits);
    /** Puts the desktop's mode back. */
    void restoreMode();
    /**
     * Puts the calling thread's FPU in single precision (24 bits), as
     * Direct3D does when it makes a device and when it's called, unless
     * the program asked to keep the FPU as it was. A program made with it
     * does its sums that way, and some of its choices, such as which
     * camera base LEGO Alpha Team's camera takes, depend on them.
     */
    void singlePrecision(Cpu &c) const;

    /** Makes a surface's memory, setting its pitch; 0 if there's no room. */
    uint32_t allocate(dx::SurfaceData &d);
    /** A surface with its memory; nullptr if there's no room. */
    std::shared_ptr<dx::Surface> makeSurface(int width, int height, const dx::PixelFormat &format,
                                             const std::array<uint32_t, 4> &caps);
};

} // namespace reluva::x86
