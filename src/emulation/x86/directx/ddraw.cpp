// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DDRAW.dll's functions and the DirectDraw object, as the DirectX 7
// documentation describes them. The display is one adapter ("Primary
// Display Driver") with 3D, the modes DirectX::modes lists, and
// DirectX::videoMemory of video memory.

#include "emulation/x86/directx/glide_draws.h"
#include "emulation/x86/directx/internal.h"

#include <algorithm>
#include <cstring>
#include <string_view>

namespace reluva::x86::dx {

namespace {

enum : uint32_t {
    kSdCaps = 0x1,
    kSdHeight = 0x2,
    kSdWidth = 0x4,
    kSdPitch = 0x8,
    kSdBackBufferCount = 0x20,
    kSdZBufferBitDepth = 0x40,
    kSdPixelFormat = 0x1000,
    kSdCkSrcBlt = 0x10000,
    kSdMipMapCount = 0x20000,
    kSdRefreshRate = 0x40000,
    kSdLpSurface = 0x800
};
constexpr uint32_t kCapsOverlay = 0x80;
constexpr uint32_t kScExclusive = 0x10;
constexpr uint32_t kCreateEmulationOnly = 2;
// The Voodoo's device (DirectX::offerVoodoo): Reluva's own GUID, not
// 3dfx's driver's, which isn't known here.
constexpr const char *kVoodooDeviceGuid = "{52656c75-7661-4456-9f6f-6f646f6f3344}";

// What the adapter can do (DDCAPS's fields).
constexpr uint32_t kDdCaps = 0x1 /* 3D */ | 0x40 /* BLT */ | 0x200 /* BLTSTRETCH */ | 0x400000 /* COLORKEY */ |
                             0x04000000 /* BLTCOLORFILL */ | 0x10000000 /* BLTDEPTHFILL */ |
                             0x80000000u /* CANBLTSYSMEM */;
constexpr uint32_t kDdCaps2 = 0x1000 /* WIDESURFACES */ | 0x80000 /* CANRENDERWINDOWED */ |
                              0x02000000 /* FLIPNOVSYNC */ | 0x00020000 /* PRIMARYGAMMA */;
constexpr uint32_t kSurfaceCaps = kCapsBackBuffer | kCapsComplex | kCapsFlip | kCapsFrontBuffer | kCapsOffscreenPlain |
                                  kCapsPalette | kCapsPrimarySurface | kCapsSystemMemory | kCapsTexture |
                                  kCaps3DDevice | kCapsVideoMemory | kCapsVisible | kCapsZBuffer | kCapsMipMap |
                                  kCapsLocalVidMem;

int log2Size(int n) {
    int l = 0;
    while ((1 << (l + 1)) <= n)
        ++l;
    return l;
}

} // namespace

const ComInterface *DirectDraw::query(const std::string &iid) {
    Interfaces &i = s->interfaces;
    for (ComInterface *f : {&i.directDraw7, &i.directDraw4, &i.directDraw2, &i.directDraw, &i.direct3d7, &i.direct3d3,
                            &i.direct3d2, &i.direct3d})
        if (iid == f->iid)
            return f;
    return nullptr;
}

void DirectDraw::writeCaps(Cpu &c, uint32_t p, bool hardware) const {
    const uint32_t size = c.read32(p);
    if (size < 8 || !c.valid(p, size))
        return;
    std::memset(c.memory().data() + p + 4, 0, size - 4);
    auto put = [&](uint32_t at, uint32_t v) {
        if (at + 4 <= size)
            c.write32(p + at, v);
    };
    const GraphicsCard *card = hardware ? s->owner.card : nullptr;
    const uint32_t codes = uint32_t((hardware ? fourCCs(s->owner) : fourCCs(s->owner.formats)).size());
    put(4, kDdCaps | (codes ? 0x100 : 0)); // BLTFOURCC
    put(8, kDdCaps2);
    put(12, 0x200); // dwCKeyCaps: DDCKEYCAPS_SRCBLT
    put(24, 0x4);   // dwPalCaps: DDPCAPS_8BIT
    put(76, codes);
    put(56, card && card->only16 ? 0x400 : 0x400 | 0x200 | 0x100); // dwZBufferBitDepths: 16, 24, 32
    const uint32_t total = hardware ? s->owner.videoMemory : 0;
    put(60, total);
    put(64, total - std::min(total, s->videoUsed));
    put(132, kSurfaceCaps); // ddsOldCaps
    put(364, kSurfaceCaps); // ddsCaps
}

// NOLINTNEXTLINE(readability-make-member-function-const): calls the program back
uint32_t DirectDraw::enumModes(Cpu &c, const ComInterface &iface) {
    const uint32_t filter = c.arg(2);
    const uint32_t context = c.arg(3);
    const uint32_t callback = c.arg(4);
    const bool v2 = &iface == &s->interfaces.directDraw7 || &iface == &s->interfaces.directDraw4;
    const uint32_t size = v2 ? 124 : 108;
    const uint32_t desc = s->process.memory().alloc(size);
    uint32_t result = kDDOk;
    for (const DirectX::Mode &mode : s->owner.modes) {
        if (!s->offersMode(mode))
            continue;
        if (filter) {
            const uint32_t f = c.read32(filter + 4);
            if (((f & kSdWidth) && c.read32(filter + 12) != uint32_t(mode.width)) ||
                ((f & kSdHeight) && c.read32(filter + 8) != uint32_t(mode.height)) ||
                ((f & kSdPixelFormat) && c.read32(filter + 84) != uint32_t(mode.bits)))
                continue;
        }
        std::memset(c.memory().data() + desc, 0, size);
        const PixelFormat format = rgbFormat(mode.bits);
        c.write32(desc, size);
        c.write32(desc + 4, kSdWidth | kSdHeight | kSdPitch | kSdPixelFormat | kSdRefreshRate);
        c.write32(desc + 8, uint32_t(mode.height));
        c.write32(desc + 12, uint32_t(mode.width));
        c.write32(desc + 16, format.pitch(mode.width)); // the primary's, as made
        c.write32(desc + 24, 60);
        format.write(c, desc + 72);
        uint32_t keepGoing = 0;
        if (Error e = c.call(callback, {desc, context}, keepGoing)) {
            result = kDDErrGeneric;
            break;
        }
        if (!keepGoing) // DDENUMRET_CANCEL
            break;
    }
    s->process.memory().free(desc);
    return result;
}

// CreateSurface(desc, out, outer): a primary surface (with back buffers if
// it flips), a Z buffer, or an off-screen surface or texture (with its
// smaller mip levels).
// NOLINTNEXTLINE(readability-make-member-function-const): creates a surface of its own
uint32_t DirectDraw::createSurface(Cpu &c, const ComInterface &iface, uint32_t p, uint32_t out) {
    if (!c.valid(p, 108) || !c.valid(out, 4))
        return kDDErrInvalidParams;
    const bool desc2 = c.read32(p) == 124;
    const uint32_t flags = c.read32(p + 4);
    std::array<uint32_t, 4> caps{c.read32(p + 104), desc2 ? c.read32(p + 108) : 0, 0, 0};
    const ComInterface &surfaceIface = &iface == &s->interfaces.directDraw7   ? s->interfaces.surface7
                                       : &iface == &s->interfaces.directDraw4 ? s->interfaces.surface4
                                                                              : s->interfaces.surface;
    const int displayBits = s->bits ? s->bits : s->process.screenBits;
    int width = int(c.read32(p + 12));
    int height = int(c.read32(p + 8));
    PixelFormat format = (flags & kSdPixelFormat) ? PixelFormat::read(c, p + 72) : rgbFormat(displayBits);
    if ((format.flags & kPfFourCC) && !format.compressed())
        return kDDErrInvalidPixelFormat;
    if (caps[0] & kCapsOverlay)
        return kDDErrNoOverlayHw;
    if (!(caps[0] & kCapsSystemMemory) && !(caps[1] & kCaps2TextureManage))
        caps[0] |= kCapsVideoMemory | kCapsLocalVidMem;

    std::shared_ptr<Surface> surface;
    if (caps[0] & kCapsPrimarySurface) {
        width = s->exclusive && s->width ? s->width : s->process.screenWidth;
        height = s->exclusive && s->height ? s->height : s->process.screenHeight;
        format = rgbFormat(displayBits);
        caps[0] |= kCapsVisible;
        const int backs = (caps[0] & kCapsFlip) && (flags & kSdBackBufferCount) ? int(c.read32(p + 20)) : 0;
        if (backs)
            caps[0] |= kCapsFrontBuffer;
        surface = s->makeSurface(width, height, format, caps);
        if (!surface)
            return kDDErrOutOfMemory;
        surface->chain.push_back(surface.get());
        Surface *previous = surface.get();
        for (int i = 0; i < backs; ++i) {
            std::array<uint32_t, 4> backCaps = caps;
            backCaps[0] &= ~(kCapsPrimarySurface | kCapsFrontBuffer | kCapsVisible);
            if (i == 0)
                backCaps[0] |= kCapsBackBuffer;
            auto back = s->makeSurface(width, height, format, backCaps);
            if (!back)
                return kDDErrOutOfMemory;
            previous->attached.push_back(back);
            surface->chain.push_back(back.get());
            back->front = surface;
            previous = back.get();
        }
        s->primary = surface;
    } else {
        if (caps[0] & kCapsZBuffer) {
            if (!(flags & kSdPixelFormat))
                format = zFormat((flags & kSdZBufferBitDepth) && c.read32(p + 24) ? int(c.read32(p + 24)) : 16);
        }
        if (!(flags & kSdWidth) || !(flags & kSdHeight) || width <= 0 || height <= 0)
            return kDDErrInvalidParams;
        int levels = 1;
        if (caps[0] & kCapsMipMap)
            levels = (flags & kSdMipMapCount) ? int(c.read32(p + 24)) : log2Size(std::max(width, height)) + 1;
        surface = s->makeSurface(width, height, format, caps);
        if (!surface)
            return kDDErrOutOfMemory;
        Surface *previous = surface.get();
        for (int l = 1; l < levels; ++l) {
            std::array<uint32_t, 4> levelCaps = caps;
            levelCaps[1] |= kCaps2MipMapSubLevel;
            auto level = s->makeSurface(std::max(1, width >> l), std::max(1, height >> l), format, levelCaps);
            if (!level)
                return kDDErrOutOfMemory;
            previous->attached.push_back(level);
            previous = level.get();
        }
    }
    if (flags & kSdLpSurface)
        if (const uint32_t r = surface->useMemory(c, p); r != kDDOk)
            return r;
    if (flags & kSdCkSrcBlt) {
        surface->hasSrcKey = true;
        surface->srcKeyLow = c.read32(p + 64);
        surface->srcKeyHigh = c.read32(p + 68);
    }
    c.write32(out, s->com.pointer(surface, surfaceIface));
    return kDDOk;
}

std::optional<uint32_t> DirectDraw::invoke(const ComInterface &iface, int index, Cpu &c) {
    if (&iface == &s->interfaces.direct3d7)
        return invoke3d(iface, index, c);
    if (&iface == &s->interfaces.direct3d || &iface == &s->interfaces.direct3d2 || &iface == &s->interfaces.direct3d3)
        return invoke3d5(iface, index, c);
    const std::string_view m = iface.methods[size_t(index)].name;
    // Some change the surfaces (the mode, restoring them): what's drawn
    // first. On the GPU, only for those, as the rest are called every frame.
    if (s->owner.drawThreads != DirectX::DrawThreads::kGpu || m == "SetDisplayMode" || m == "RestoreDisplayMode" ||
        m == "RestoreAllSurfaces" || m == "SetCooperativeLevel" || m == "FlipToGDISurface")
        s->finishDraws();
    if (m == "CreateSurface")
        return createSurface(c, iface, c.arg(1), c.arg(2));
    if (m == "EnumDisplayModes")
        return enumModes(c, iface);
    if (m == "GetCaps") {
        if (c.arg(1))
            writeCaps(c, c.arg(1), !emulationOnly);
        if (c.arg(2))
            writeCaps(c, c.arg(2), false);
        return kDDOk;
    }
    if (m == "GetDisplayMode") {
        const uint32_t p = c.arg(1);
        if (!c.valid(p, 108))
            return kDDErrInvalidParams;
        const uint32_t size = c.read32(p) == 124 ? 124 : 108;
        std::memset(c.memory().data() + p + 4, 0, size - 4);
        c.write32(p, size);
        const int w = s->width ? s->width : s->process.screenWidth;
        const int h = s->height ? s->height : s->process.screenHeight;
        const PixelFormat format = rgbFormat(s->bits ? s->bits : s->process.screenBits);
        c.write32(p + 4, kSdWidth | kSdHeight | kSdPitch | kSdPixelFormat | kSdRefreshRate);
        c.write32(p + 8, uint32_t(h));
        c.write32(p + 12, uint32_t(w));
        c.write32(p + 16, format.pitch(w));
        c.write32(p + 24, 60);
        format.write(c, p + 72);
        return kDDOk;
    }
    if (m == "SetCooperativeLevel") {
        s->window = c.arg(1);
        s->exclusive = (c.arg(2) & kScExclusive) != 0;
        s->noWindowChanges = (c.arg(2) & 0x4) != 0; // DDSCL_NOWINDOWCHANGES
        s->fpuPreserve = (c.arg(2) & 0x1000) != 0;  // DDSCL_FPUPRESERVE
        return kDDOk;
    }
    if (m == "SetDisplayMode") {
        return s->setMode(int(c.arg(1)), int(c.arg(2)), int(c.arg(3))) ? kDDOk : kDDErrInvalidMode;
    }
    if (m == "RestoreDisplayMode") {
        s->restoreMode();
        return kDDOk;
    }
    if (m == "GetAvailableVidMem") {
        const uint32_t total = c.arg(2);
        const uint32_t free = c.arg(3);
        if (total)
            c.write32(total, s->owner.videoMemory);
        if (free)
            c.write32(free, s->owner.videoMemory - std::min(s->owner.videoMemory, s->videoUsed));
        return kDDOk;
    }
    if (m == "GetDeviceIdentifier") {
        const uint32_t p = c.arg(1);
        const uint32_t size = &iface == &s->interfaces.directDraw7 ? 1072 : 1064;
        if (!c.valid(p, size))
            return kDDErrInvalidParams;
        std::memset(c.memory().data() + p, 0, size);
        c.writeString(p, "reluva.drv", 512);
        if (const GraphicsCard *card = s->owner.card) {
            c.writeString(p + 512, card->description, 512);
            c.write32(p + 1032, card->vendorId);
            c.write32(p + 1036, card->deviceId);
        } else {
            c.writeString(p + 512, "Reluva DirectDraw", 512);
        }
        return kDDOk;
    }
    if (m == "CreateClipper") {
        auto clipper = std::make_shared<Clipper>();
        clipper->s = s;
        c.write32(c.arg(2), s->com.pointer(clipper, s->interfaces.clipper));
        return kDDOk;
    }
    if (m == "CreatePalette") {
        auto palette = std::make_shared<Palette>();
        palette->s = s;
        palette->caps = c.arg(1);
        const uint32_t entries = c.arg(2);
        if (entries && c.valid(entries, 256 * 4))
            for (uint32_t i = 0; i < 256; ++i) {
                palette->argb[i] = palette->fromEntry(c.read32(entries + 4 * i));
                palette->flags[i] = c.read8(entries + 4 * i + 3);
            }
        c.write32(c.arg(3), s->com.pointer(palette, s->interfaces.palette));
        return kDDOk;
    }
    if (m == "GetFourCCCodes") { // (count, codes): as many as there's room for; the count there is
        const std::vector<uint32_t> codes = fourCCs(s->owner);
        const uint32_t count = c.arg(1);
        if (!c.valid(count, 4))
            return kDDErrInvalidParams;
        const uint32_t room = std::min(c.read32(count), uint32_t(codes.size()));
        if (c.arg(2) && c.valid(c.arg(2), 4 * room))
            for (uint32_t i = 0; i < room; ++i)
                c.write32(c.arg(2) + 4 * i, codes[i]);
        c.write32(count, uint32_t(codes.size()));
        return kDDOk;
    }
    if (m == "GetMonitorFrequency") {
        c.write32(c.arg(1), 60);
        return kDDOk;
    }
    if (m == "GetScanLine") {
        c.write32(c.arg(1), 0);
        return kDDOk;
    }
    if (m == "GetVerticalBlankStatus") {
        c.write32(c.arg(1), 1);
        return kDDOk;
    }
    if (std::optional<uint32_t> r = invokeSurfaces(iface, m, c))
        return r;
    if (m == "Compact" || m == "FlipToGDISurface" || m == "RestoreAllSurfaces" || m == "TestCooperativeLevel" ||
        m == "WaitForVerticalBlank" || m == "Initialize")
        return kDDOk;
    return std::nullopt;
}

} // namespace reluva::x86::dx

namespace reluva::x86 {

DirectX::~DirectX() {
    _s->closing = true;
}

bool DirectX::State::setMode(int modeWidth, int modeHeight, int modeBits) {
    if (std::none_of(owner.modes.begin(), owner.modes.end(), [&](const DirectX::Mode &mode) {
            return mode.width == modeWidth && mode.height == modeHeight && mode.bits == modeBits && offersMode(mode);
        }))
        return false;
    if (!desktopWidth) {
        desktopWidth = process.screenWidth;
        desktopHeight = process.screenHeight;
        desktopBits = process.screenBits;
    }
    width = modeWidth, height = modeHeight, bits = modeBits;
    process.screenWidth = modeWidth, process.screenHeight = modeHeight, process.screenBits = modeBits;
    if (exclusive && !noWindowChanges && window)
        process.moveWindow(window, 0, 0, modeWidth, modeHeight);
    return true;
}

void DirectX::State::restoreMode() {
    width = height = bits = 0;
    if (!desktopWidth)
        return;
    process.screenWidth = desktopWidth;
    process.screenHeight = desktopHeight;
    process.screenBits = desktopBits;
    desktopWidth = 0;
}

void DirectX::State::singlePrecision(Cpu &c) const {
    if (!fpuPreserve)
        c.fpu.control &= ~0x300;
}

const DirectX::Frame &DirectX::frame() const {
    return _s->frame;
}

DirectX::DirectX(Win32Process &process) : _s(std::make_unique<State>(*this, process)) {
    State *s = _s.get();
    process.windowDrawn = [s](uint32_t window, const uint32_t *pixels, int width, int height) {
        s->presentWindow(window, pixels, width, height);
    };
    dx::Interfaces &i = s->interfaces;
    for (ComInterface *f :
         {&i.directDraw, &i.directDraw2, &i.directDraw4,   &i.directDraw7,   &i.surface,  &i.surface2,
          &i.surface3,   &i.surface4,    &i.surface7,      &i.palette,       &i.clipper,  &i.gammaControl,
          &i.direct3d,   &i.direct3d2,   &i.device1,       &i.executeBuffer, &i.viewport, &i.viewport2,
          &i.material,   &i.material2,   &i.light,         &i.texture,       &i.texture2, &i.direct3d7,
          &i.device2,    &i.device7,     &i.vertexBuffer7, &i.direct3d3,     &i.device3,  &i.viewport3,
          &i.material3,  &i.vertexBuffer})
        s->com.define(*f);
    const char *dll = "DDRAW.dll";
    Cpu &c = process.cpu();
    // Called every frame, many times over, and writing the process's memory
    // only through Cpu::write32 or not at all (the draws fill surfaces later,
    // on the drawing threads), so the instruction cache needn't check its
    // code after each (Cpu::setWritesTracked).
    for (const char *m : {"SetRenderState", "SetTextureStageState", "SetTexture", "SetTransform", "MultiplyTransform",
                          "SetViewport", "SetMaterial", "SetLight", "LightEnable", "BeginScene", "EndScene",
                          "DrawPrimitive", "DrawIndexedPrimitive", "DrawPrimitiveVB", "DrawIndexedPrimitiveVB"})
        c.setWritesTracked(i.device7.name + "::" + m);
    c.setWritesTracked(i.surface7.name + "::IsLost");
    auto create = [s](Cpu &c, uint32_t guid) {
        auto dd = std::make_shared<dx::DirectDraw>();
        dd->s = s;
        dd->emulationOnly = guid == dx::kCreateEmulationOnly;
        s->useVoodoo(s->voodoo && guid > dx::kCreateEmulationOnly && c.valid(guid, 16) &&
                     ComHost::guid(c, guid) == dx::kVoodooDeviceGuid);
        s->directDraw = dd;
        return dd;
    };
    // DirectDrawCreate(guid, out, outer): an IDirectDraw.
    process.provideStdcall(dll, "DirectDrawCreate", 3, [s, create](Cpu &c) {
        if (!c.valid(c.arg(1), 4))
            return dx::kDDErrInvalidParams;
        c.write32(c.arg(1), s->com.pointer(create(c, c.arg(0)), s->interfaces.directDraw));
        return dx::kDDOk;
    });
    // DirectDrawCreateEx(guid, out, iid, outer): an IDirectDraw7.
    process.provideStdcall(dll, "DirectDrawCreateEx", 4, [s, create](Cpu &c) {
        if (!c.valid(c.arg(1), 4))
            return dx::kDDErrInvalidParams;
        if (ComHost::guid(c, c.arg(2)) != dx::kIidDirectDraw7)
            return dx::kDDErrInvalidParams;
        c.write32(c.arg(1), s->com.pointer(create(c, c.arg(0)), s->interfaces.directDraw7));
        return dx::kDDOk;
    });
    // The primary display (no GUID), and with DirectX::offerVoodoo the
    // Voodoo by its own, each to the program's callback until it says
    // stop: in 8- or 16-bit characters, and Ex's with a monitor (none).
    for (const bool wide : {false, true})
        for (const bool ex : {false, true}) {
            const std::string name = std::string("DirectDrawEnumerate") + (ex ? "Ex" : "") + (wide ? "W" : "A");
            process.provideStdcall(dll, name, ex ? 3 : 2, [s, wide, ex](Cpu &c) {
                std::vector<uint32_t> made;
                auto text = [&](std::string_view chars) {
                    const uint32_t bytes = uint32_t(chars.size() + 1) * (wide ? 2 : 1);
                    const uint32_t at = s->process.memory().alloc(bytes);
                    for (uint32_t i = 0; at && i <= chars.size(); ++i) {
                        const uint8_t ch = i < chars.size() ? uint8_t(chars[i]) : 0;
                        if (wide)
                            c.write16(at + 2 * i, ch);
                        else
                            c.write8(at + i, ch);
                    }
                    made.push_back(at);
                    return at;
                };
                std::vector<std::array<uint32_t, 3>> devices{{0, text("Primary Display Driver"), text("display")}};
                if (s->voodoo) {
                    const uint32_t guid = s->process.memory().alloc(16);
                    ComHost::writeGuid(c, guid, dx::kVoodooDeviceGuid);
                    made.push_back(guid);
                    const GraphicsCard &card = voodooDeviceCard(s->voodoo->generation == glide::Generation::kVoodoo2);
                    devices.push_back({guid, text(card.description), text("3dfxvoodoo")});
                }
                for (const auto &[guid, about, called] : devices) {
                    std::vector<uint32_t> args{guid, about, called, c.arg(1)};
                    if (ex)
                        args.push_back(0);
                    uint32_t keepGoing = 0;
                    if (c.call(c.arg(0), args, keepGoing) || !keepGoing)
                        break;
                }
                for (const uint32_t at : made)
                    s->process.memory().free(at);
                return dx::kDDOk;
            });
        }
}

// The boards after them drew the desktop themselves, so had no second device.
void DirectX::offerVoodoo(const glide::Board &board) {
    if (board.generation == glide::Generation::kVoodoo1 || board.generation == glide::Generation::kVoodoo2)
        _s->voodoo = board;
}

void DirectX::State::useVoodoo(bool on) {
    if (on == onVoodoo)
        return;
    finishDraws();
    if (on) {
        primaryCard = {owner.card, owner.videoMemory, owner.videoFilter};
        const GraphicsCard &card = voodooDeviceCard(voodoo->generation == glide::Generation::kVoodoo2);
        owner.useCard(&card, glide::hasVideoFilter(*voodoo) && voodoo->videoFilter == glide::VideoFilter::kOn);
        if (!voodooDraws)
            voodooDraws = std::make_shared<dx::GlideDraws>(*voodoo);
    } else {
        owner.card = primaryCard.card;
        owner.videoMemory = primaryCard.videoMemory;
        owner.videoFilter = primaryCard.videoFilter;
    }
    onVoodoo = on;
}

void DirectX::State::releaseVoodoo() {
    if (voodooDraws)
        voodooDraws->release(cpu.memory().data());
}

// Those whose front, back and depth buffers, 16 bits each, fit its frame
// buffer: 640 x 480 of the Voodoo Graphics' 2 MB, 800 x 600 of the
// Voodoo2's 4.
bool DirectX::State::offersMode(const DirectX::Mode &mode) const {
    return !onVoodoo || (mode.bits == 16 && mode.width <= voodoo->maxWidth && mode.height <= voodoo->maxHeight &&
                         uint64_t(mode.width) * mode.height * 6 <= voodoo->frameBufferMemory);
}

} // namespace reluva::x86
