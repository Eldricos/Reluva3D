// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectDraw and DirectInput as the game and its DLLs use them: minimal
// COM objects (Microsoft's published interfaces, their
// methods in vtable order) whose methods are native functions.
//
// - DirectDraw: the display, and surfaces in emulated memory that the
//   renderer DLL locks and draws into; a flip of the primary surface shows
//   a frame (onFrame).
// - DirectInput: the keyboard, the mouse and up to two joysticks, the first
//   with force feedback effects (emulation/x86/directx/force_effects.h) when
//   it can give them.
//
// DirectSound is the shared one (emulation/x86/directx/dsound.h), set up
// here for the sound DLL.

#include "common/maths.h"
#include "engines/nfs/host/game_host.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace reluva::nfs {

namespace {

using x86::Cpu;
using x86::DiEffect;

constexpr uint32_t kOk = 0;
constexpr uint32_t kNoInterface = 0x80004002u;
constexpr uint32_t kInvalidParams = 0x80070057u;
// How many buffers the sound card has in hardware: eacsnd.dll gives the
// game 3D sound, its D3D/EAX setting, only on a card that has 3D ones
// (iSNDdirectcaps, 0x401428).
constexpr uint32_t kHardwareBuffers = 64;
// DDSCAPS bits.
constexpr uint32_t kBackBuffer = 0x4;
constexpr uint32_t kFlip = 0x10;
constexpr uint32_t kPrimary = 0x200;

std::string guid(const Cpu &c, uint32_t p) {
    char buf[48];
    std::snprintf(buf, sizeof buf, "%08x-%04x-%04x", c.read32(p), c.read16(p + 4), c.read16(p + 6));
    return buf;
}

// A DDSURFACEDESC (108 bytes): size, flags, height, width, pitch, the
// surface's memory at 36, the pixel format at 72, the caps at 104.
void writeDesc(Cpu &c, uint32_t p, int w, int h, int bits, int pitch, uint32_t memory, uint32_t caps) {
    for (uint32_t i = 0; i < 108; i += 4)
        c.write32(p + i, 0);
    c.write32(p, 108);
    c.write32(p + 4, 0x1 | 0x2 | 0x4 | 0x8 | 0x1000); // caps, height, width, pitch, pixel format
    c.write32(p + 8, uint32_t(h));
    c.write32(p + 12, uint32_t(w));
    c.write32(p + 16, uint32_t(pitch));
    c.write32(p + 36, memory);
    c.write32(p + 72, 32);
    c.write32(p + 76, bits == 8 ? 0x20 | 0x40 : 0x40); // DDPF_PALETTEINDEXED8, DDPF_RGB
    c.write32(p + 84, uint32_t(bits));
    if (bits == 16) {
        c.write32(p + 88, 0xf800);
        c.write32(p + 92, 0x07e0);
        c.write32(p + 96, 0x001f);
    } else if (bits == 32) {
        c.write32(p + 88, 0xff0000);
        c.write32(p + 92, 0x00ff00);
        c.write32(p + 96, 0x0000ff);
    }
    c.write32(p + 104, caps);
}

// The joystick offered (GameHost::Options::joystick), as DirectInput
// describes a pad's objects in DIJOYSTATE (c_dfDIJoystick, the data format
// the game sets): five axes (X and Y the left stick, Z the triggers, Rx
// and Ry the right stick), a hat (the d-pad) and twelve buttons. Its
// instance, product and force feedback driver GUIDs are Reluva's own
// (these their first parts).
constexpr uint32_t kJoystickInstance = 0x52e1a000;
constexpr uint32_t kJoystickProduct = 0x52e1a001;
constexpr uint32_t kJoystickFFDriver = 0x52e1a002;
constexpr uint32_t kJoystick2Instance = 0x52e1a003; // the second (Options::joystick2)
constexpr int kJoystickAxes = 5;
constexpr int kJoystickButtons = 12;
constexpr uint32_t kPovOffset = 32;
constexpr uint32_t kButtonsOffset = 48;
constexpr uint32_t kJoyStateSize = 80;
// DirectInput's GUID_XAxis... (all A36D02xx-C9F3-11CF-BFC7-444553540000).
constexpr uint32_t kAxisGuids[kJoystickAxes] = {0xa36d02e0, 0xa36d02e1, 0xa36d02e2, 0xa36d02f4, 0xa36d02f5};
constexpr uint32_t kButtonGuid = 0xa36d02f0;
constexpr uint32_t kPovGuid = 0xa36d02f2;
// DI buttons from SDL's pad: A B X Y, the shoulders, Back, Start, the sticks, Guide.
constexpr GamepadButton kButtonOrder[kJoystickButtons - 1] = {kPadSouth,        kPadEast,          kPadWest, kPadNorth,
                                                              kPadLeftShoulder, kPadRightShoulder, kPadBack, kPadStart,
                                                              kPadLeftStick,    kPadRightStick,    kPadGuide};

void writeGuid(Cpu &c, uint32_t at, uint32_t data1) {
    c.write32(at, data1);
    c.write16(at + 4, 0xc9f3);
    c.write16(at + 6, 0x11cf);
    const uint8_t rest[8] = {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00};
    for (uint32_t i = 0; i < 8; ++i)
        c.write8(at + 8 + i, rest[i]);
}

// The object at a DIJOYSTATE offset: its GUID, DIDFT type and name; false
// if the pad has none there.
bool joystickObject(uint32_t offset, uint32_t &guid, uint32_t &type, std::string &name) {
    static const char *const kAxisNames[kJoystickAxes] = {"X Axis", "Y Axis", "Z Axis", "X Rotation", "Y Rotation"};
    if (offset < 4 * kJoystickAxes && offset % 4 == 0) {
        guid = kAxisGuids[offset / 4];
        type = 0x2 | (offset / 4) << 8; // DIDFT_ABSAXIS
        name = kAxisNames[offset / 4];
        return true;
    }
    if (offset == kPovOffset) {
        guid = kPovGuid;
        type = 0x10; // DIDFT_POV, instance 0
        name = "Hat Switch";
        return true;
    }
    if (offset >= kButtonsOffset && offset < kButtonsOffset + kJoystickButtons) {
        guid = kButtonGuid;
        type = 0x4 | (offset - kButtonsOffset) << 8; // DIDFT_PSHBUTTON
        name = "Button " + std::to_string(offset - kButtonsOffset + 1);
        return true;
    }
    return false;
}

} // namespace

uint32_t GameHost::newSurface(int width, int height, int bits, uint32_t caps) {
    DdSurface s;
    s.width = width;
    s.height = height;
    s.bits = bits;
    s.pitch = (width * bits / 8 + 3) & ~3;
    s.memory = _process->memory().alloc(uint32_t(s.pitch * height), 16);
    s.caps = caps;
    s.primary = caps & kPrimary;
    const uint32_t object = newObject(_surfaceVtable);
    _surfaces[object] = s;
    return object;
}

void GameHost::present(const DdSurface &s) {
    if (!s.memory)
        return;
    _frame.create(s.width, s.height, PixelFormat::kRGBA32);
    const std::array<uint32_t, 256> *palette = nullptr;
    if (auto it = _palettes.find(s.palette); it != _palettes.end())
        palette = &it->second;
    for (int y = 0; y < s.height; ++y) {
        const uint8_t *src = _cpu->bytes() + s.memory + size_t(y) * size_t(s.pitch);
        uint8_t *dst = _frame.row(y);
        for (int x = 0; x < s.width; ++x, dst += 4) {
            if (s.bits == 16) {
                const uint16_t v = uint16_t(src[2 * x] | src[2 * x + 1] << 8);
                dst[0] = uint8_t(((v >> 11) & 31) * 255 / 31);
                dst[1] = uint8_t(((v >> 5) & 63) * 255 / 63);
                dst[2] = uint8_t((v & 31) * 255 / 31);
            } else if (s.bits == 32) {
                dst[0] = src[4 * x + 2];
                dst[1] = src[4 * x + 1];
                dst[2] = src[4 * x];
            } else {
                const uint32_t rgba = palette ? (*palette)[src[x]] : uint32_t(src[x]) * 0x010101u;
                dst[0] = uint8_t(rgba);
                dst[1] = uint8_t(rgba >> 8);
                dst[2] = uint8_t(rgba >> 16);
            }
            dst[3] = 255;
        }
    }
    if (onFrame)
        onFrame(_frame);
}

void GameHost::presentPendingFront() {
    // 4 ms of the game's clock with no more writing: NFS II SE writes a
    // race's strips well within that, and draws at most 40 frames a second.
    // Or 25 ms since the first writing, for drawing that doesn't stop.
    const uint64_t now = _process->now();
    if (!_pendingFront || (now < _pendingFrontMs + 4 && now < _pendingFrontSince + 25))
        return;
    const auto it = _surfaces.find(_pendingFront);
    _pendingFront = 0;
    if (it != _surfaces.end())
        present(it->second);
}

void GameHost::addDirectX() {
    // DirectDrawEnumerateA(callback, context): the one display.
    const uint32_t description = _process->memory().alloc(32);
    const uint32_t driver = _process->memory().alloc(16);
    _cpu->writeString(description, "Primary Display Driver", 32);
    _cpu->writeString(driver, "display", 16);
    provide("DDRAW.dll", "DirectDrawEnumerateA", 2, [description, driver](Cpu &c) {
        uint32_t result = 0;
        if (Error e = c.call(c.arg(0), {0, description, driver, c.arg(1)}, result))
            c.abort(e.message);
        return kOk;
    });

    // QueryInterface, AddRef, Release; QueryInterface giving the object
    // itself unless `refuse` says no to the interface.
    auto unknown = [this](const std::string &name, const std::function<bool(uint32_t data1)> &refuse = {}) {
        return std::vector<Method>{
            {"QueryInterface", 3,
             [this, name, refuse](Cpu &c) {
                 const uint32_t data1 = c.read32(c.arg(1));
                 if (refuse && refuse(data1)) {
                     say("  " + name + "::QueryInterface(" + guid(c, c.arg(1)) + "): no");
                     c.write32(c.arg(2), 0);
                     return kNoInterface;
                 }
                 c.write32(c.arg(2), c.arg(0));
                 return kOk;
             }},
            {"AddRef", 1, [](Cpu &) { return 2u; }},
            {"Release", 1, [](Cpu &) { return 0u; }},
        };
    };
    auto ok = [](Cpu &) { return kOk; };

    // Surfaces.
    {
        std::vector<Method> m = unknown("IDirectDrawSurface3");
        auto add = [&](const char *n, int args, std::function<uint32_t(Cpu &)> fn = {}) {
            m.push_back({n, args, std::move(fn)});
        };
        auto surface = [this](Cpu &c, uint32_t object) -> DdSurface * {
            auto it = _surfaces.find(object);
            if (it == _surfaces.end()) {
                c.abort("not a surface: " + std::to_string(object));
                return nullptr;
            }
            return &it->second;
        };
        // A rectangle argument, or the whole surface.
        auto rectOf = [](Cpu &c, uint32_t p, const DdSurface &s, int &l, int &t, int &r, int &b) {
            if (p) {
                l = int32_t(c.read32(p));
                t = int32_t(c.read32(p + 4));
                r = int32_t(c.read32(p + 8));
                b = int32_t(c.read32(p + 12));
            } else {
                l = t = 0;
                r = s.width;
                b = s.height;
            }
        };
        // Copies src's rectangle into dst's, scaled to fit, skipping the
        // source's colour key if asked.
        auto blit = [this](const DdSurface &dst, int dl, int dt, int dr, int db, const DdSurface &src, int sl, int st,
                           int sr, int sb, bool keyed) {
            const int bpp = dst.bits / 8;
            if (src.bits != dst.bits || dr <= dl || db <= dt || sr <= sl || sb <= st)
                return;
            uint8_t *mem = _cpu->pixels();
            for (int y = std::max(dt, 0); y < std::min(db, dst.height); ++y) {
                const int sy = st + (y - dt) * (sb - st) / (db - dt);
                if (sy < 0 || sy >= src.height)
                    continue;
                for (int x = std::max(dl, 0); x < std::min(dr, dst.width); ++x) {
                    const int sx = sl + (x - dl) * (sr - sl) / (dr - dl);
                    if (sx < 0 || sx >= src.width)
                        continue;
                    const uint8_t *from = mem + src.memory + size_t(sy) * size_t(src.pitch) + size_t(sx * bpp);
                    uint32_t v = 0;
                    std::memcpy(&v, from, size_t(bpp));
                    if (keyed && v == src.colorKey)
                        continue;
                    std::memcpy(mem + dst.memory + size_t(y) * size_t(dst.pitch) + size_t(x * bpp), from, size_t(bpp));
                }
            }
        };
        auto fill = [this](const DdSurface &dst, int l, int t, int r, int b, uint32_t colour) {
            const int bpp = dst.bits / 8;
            uint8_t *mem = _cpu->pixels();
            for (int y = std::max(t, 0); y < std::min(b, dst.height); ++y)
                for (int x = std::max(l, 0); x < std::min(r, dst.width); ++x)
                    std::memcpy(mem + dst.memory + size_t(y) * size_t(dst.pitch) + size_t(x * bpp), &colour,
                                size_t(bpp));
        };
        add("AddAttachedSurface", 2, [this, surface](Cpu &c) {
            if (DdSurface *s = surface(c, c.arg(0)))
                s->back = c.arg(1);
            return kOk;
        });
        add("AddOverlayDirtyRect", 2, ok);
        // Blt(this, destRect*, source, sourceRect*, flags, fx*): DDBLT_COLORFILL
        // (0x400) fills with fx's colour (+80); DDBLT_KEYSRC (0x8000) skips
        // the source's colour key.
        add("Blt", 6, [this, surface, rectOf, blit, fill](Cpu &c) {
            DdSurface *d = surface(c, c.arg(0));
            if (!d)
                return kOk;
            int l;
            int t;
            int r;
            int b;
            rectOf(c, c.arg(1), *d, l, t, r, b);
            if (c.arg(4) & 0x400) {
                fill(*d, l, t, r, b, c.read32(c.arg(5) + 80));
            } else if (c.arg(2)) {
                DdSurface *s = surface(c, c.arg(2));
                if (!s)
                    return kOk;
                int sl;
                int st;
                int sr;
                int sb;
                rectOf(c, c.arg(3), *s, sl, st, sr, sb);
                blit(*d, l, t, r, b, *s, sl, st, sr, sb, (c.arg(4) & 0x8000) && s->hasColorKey);
            }
            if (d->primary)
                present(*d);
            return kOk;
        });
        add("BltBatch", 4, ok);
        // BltFast(this, x, y, source, sourceRect*, flags): DDBLTFAST_SRCCOLORKEY (1).
        add("BltFast", 6, [this, surface, rectOf, blit](Cpu &c) {
            DdSurface *d = surface(c, c.arg(0));
            DdSurface *s = surface(c, c.arg(3));
            if (!d || !s)
                return kOk;
            int sl;
            int st;
            int sr;
            int sb;
            rectOf(c, c.arg(4), *s, sl, st, sr, sb);
            const int x = int32_t(c.arg(1));
            const int y = int32_t(c.arg(2));
            blit(*d, x, y, x + sr - sl, y + sb - st, *s, sl, st, sr, sb, (c.arg(5) & 1) && s->hasColorKey);
            if (d->primary)
                present(*d);
            return kOk;
        });
        add("DeleteAttachedSurface", 3, ok);
        add("EnumAttachedSurfaces", 3, ok);
        add("EnumOverlayZOrders", 4, ok);
        // Flip(this, target, flags): the back buffer's memory and the front's
        // change places, and the frame is shown.
        add("Flip", 3, [this, surface](Cpu &c) {
            DdSurface *front = surface(c, c.arg(0));
            if (!front)
                return kOk;
            if (front->back)
                if (DdSurface *back = surface(c, front->back))
                    std::swap(front->memory, back->memory);
            _pendingFront = 0;
            present(*front);
            return kOk;
        });
        add("GetAttachedSurface", 3, [this, surface](Cpu &c) {
            DdSurface *s = surface(c, c.arg(0));
            if (!s || !s->back) {
                c.write32(c.arg(2), 0);
                return 0x887600ffu; // DDERR_NOTFOUND
            }
            c.write32(c.arg(2), s->back);
            return kOk;
        });
        add("GetBltStatus", 2, ok);
        add("GetCaps", 2, [this, surface](Cpu &c) {
            if (DdSurface *s = surface(c, c.arg(0)))
                c.write32(c.arg(1), s->caps);
            return kOk;
        });
        add("GetClipper", 2);
        add("GetColorKey", 3, [this, surface](Cpu &c) {
            if (DdSurface *s = surface(c, c.arg(0))) {
                c.write32(c.arg(2), s->colorKey);
                c.write32(c.arg(2) + 4, s->colorKey);
            }
            return kOk;
        });
        add("GetDC", 2, [](Cpu &) { return 0x88760000u + 9; }); // no GDI drawing
        add("GetFlipStatus", 2, ok);
        add("GetOverlayPosition", 3);
        add("GetPalette", 2, [this, surface](Cpu &c) {
            DdSurface *s = surface(c, c.arg(0));
            c.write32(c.arg(1), s ? s->palette : 0);
            return s && s->palette ? kOk : 0x887600f1u; // DDERR_NOPALETTEATTACHED
        });
        add("GetPixelFormat", 2, [this, surface](Cpu &c) {
            DdSurface *s = surface(c, c.arg(0));
            if (!s)
                return kOk;
            const uint32_t scratch = _process->memory().alloc(108);
            writeDesc(c, scratch, s->width, s->height, s->bits, s->pitch, 0, 0);
            std::memcpy(c.memory().data() + c.arg(1), c.memory().data() + scratch + 72, 32);
            _process->memory().free(scratch);
            return kOk;
        });
        add("GetSurfaceDesc", 2, [this, surface](Cpu &c) {
            if (DdSurface *s = surface(c, c.arg(0)))
                writeDesc(c, c.arg(1), s->width, s->height, s->bits, s->pitch, 0, s->caps);
            return kOk;
        });
        add("Initialize", 3, ok);
        add("IsLost", 1, ok);
        // Lock(this, rect*, desc*, flags, event): the memory, at the rectangle.
        add("Lock", 5, [this, surface](Cpu &c) {
            DdSurface *s = surface(c, c.arg(0));
            if (!s)
                return kInvalidParams;
            uint32_t memory = s->memory;
            if (c.arg(1))
                memory += c.read32(c.arg(1) + 4) * uint32_t(s->pitch) + c.read32(c.arg(1)) * uint32_t(s->bits / 8);
            writeDesc(c, c.arg(2), s->width, s->height, s->bits, s->pitch, memory, s->caps);
            return kOk;
        });
        add("ReleaseDC", 2, ok);
        add("Restore", 1, ok);
        add("SetClipper", 2, ok);
        add("SetColorKey", 3, [this, surface](Cpu &c) {
            if (DdSurface *s = surface(c, c.arg(0))) {
                s->hasColorKey = c.arg(2) != 0;
                s->colorKey = c.arg(2) ? c.read32(c.arg(2)) : 0;
            }
            return kOk;
        });
        add("SetOverlayPosition", 3, ok);
        add("SetPalette", 2, [this, surface](Cpu &c) {
            if (DdSurface *s = surface(c, c.arg(0)))
                s->palette = c.arg(1);
            return kOk;
        });
        // Unlock: drawing straight onto the primary surface shows. Without
        // a back buffer at once; with one (NFS II SE draws its movies and
        // races into the front surface of its flipping pair, a race's
        // picture in 9 strips) once the writing stops (presentPendingFront).
        add("Unlock", 2, [this, surface](Cpu &c) {
            DdSurface *s = surface(c, c.arg(0));
            if (!s || !s->primary)
                return kOk;
            if (s->back) {
                if (!_pendingFront)
                    _pendingFrontSince = _process->now();
                _pendingFront = c.arg(0);
                _pendingFrontMs = _process->now();
            } else {
                present(*s);
            }
            return kOk;
        });
        add("UpdateOverlay", 6, ok);
        add("UpdateOverlayDisplay", 2, ok);
        add("UpdateOverlayZOrder", 3, ok);
        add("GetDDInterface", 2);
        add("PageLock", 2, ok);
        add("PageUnlock", 2, ok);
        add("SetSurfaceDesc", 3, ok);
        _surfaceVtable = makeVtable("IDirectDrawSurface3", m);
    }

    // Palettes: 256 entries of PALETTEENTRY (red, green, blue, flags).
    {
        std::vector<Method> m = unknown("IDirectDrawPalette");
        m.push_back({"GetCaps", 2, [](Cpu &c) {
                         c.write32(c.arg(1), 0x4); // DDPCAPS_8BIT
                         return kOk;
                     }});
        m.push_back({"GetEntries", 5, [this](Cpu &c) {
                         auto &p = _palettes[c.arg(0)];
                         for (uint32_t i = 0; i < c.arg(3) && c.arg(2) + i < 256; ++i)
                             c.write32(c.arg(4) + 4 * i, p[c.arg(2) + i] & 0xffffff);
                         return kOk;
                     }});
        m.push_back({"Initialize", 4, ok});
        m.push_back({"SetEntries", 5, [this](Cpu &c) {
                         auto &p = _palettes[c.arg(0)];
                         for (uint32_t i = 0; i < c.arg(3) && c.arg(2) + i < 256; ++i)
                             p[c.arg(2) + i] = c.read32(c.arg(4) + 4 * i) | 0xff000000u;
                         return kOk;
                     }});
        _paletteVtable = makeVtable("IDirectDrawPalette", m);
    }
    {
        std::vector<Method> m = unknown("IDirectDrawClipper");
        for (auto [n, args] : {std::pair{"GetClipList", 4},
                               {"GetHWnd", 2},
                               {"Initialize", 3},
                               {"IsClipListChanged", 2},
                               {"SetClipList", 3},
                               {"SetHWnd", 3}})
            m.push_back({n, args, ok});
        _clipperVtable = makeVtable("IDirectDrawClipper", m);
    }

    // IDirectDraw, its methods as IDirectDraw2's (SetDisplayMode takes 5
    // arguments there, and the game asks for that interface). Direct3D
    // isn't there: the software renderer is used.
    std::vector<Method> dd = unknown("IDirectDraw2", [](uint32_t data1) {
        return data1 == 0x3bba0080 || data1 == 0x6aae1ec1 || data1 == 0xbb223240; // IDirect3D, 2, 3
    });
    auto add = [&](const char *n, int args, std::function<uint32_t(Cpu &)> fn = {}) {
        dd.push_back({n, args, std::move(fn)});
    };
    add("Compact", 1, ok);
    add("CreateClipper", 4, [this](Cpu &c) {
        c.write32(c.arg(2), newObject(_clipperVtable));
        return kOk;
    });
    add("CreatePalette", 5, [this](Cpu &c) {
        const uint32_t object = newObject(_paletteVtable);
        auto &p = _palettes[object];
        for (uint32_t i = 0; i < 256; ++i)
            p[i] = c.arg(2) ? c.read32(c.arg(2) + 4 * i) | 0xff000000u : 0xff000000u;
        c.write32(c.arg(3), object);
        return kOk;
    });
    // CreateSurface(this, desc*, surface**, outer): a primary surface (with
    // its back buffers if it flips) at the display mode's size, or one of
    // the size asked for.
    add("CreateSurface", 4, [this](Cpu &c) {
        const uint32_t desc = c.arg(1);
        const uint32_t flags = c.read32(desc + 4);
        const uint32_t caps = flags & 1 ? c.read32(desc + 104) : 0;
        int w = _modeWidth;
        int h = _modeHeight;
        int bits = _modeBits;
        if (!(caps & kPrimary)) {
            if (flags & 4)
                w = int(c.read32(desc + 12));
            if (flags & 2)
                h = int(c.read32(desc + 8));
            if (flags & 0x1000)
                bits = int(c.read32(desc + 84));
        }
        w = std::clamp(w, 1, 2048);
        h = std::clamp(h, 1, 2048);
        if (bits != 8 && bits != 16 && bits != 32)
            bits = 16;
        const uint32_t object = newSurface(w, h, bits, caps);
        if ((caps & kPrimary) && (flags & 0x20) && c.read32(desc + 20) > 0) // DDSD_BACKBUFFERCOUNT
            _surfaces[object].back = newSurface(w, h, bits, kBackBuffer | kFlip);
        c.write32(c.arg(2), object);
        return kOk;
    });
    add("DuplicateSurface", 3);
    add("EnumDisplayModes", 5, [this](Cpu &c) {
        const uint32_t desc = _process->memory().alloc(108);
        for (int bits : {8, 16})
            for (const std::pair<int, int> &size :
                 {std::pair{320, 200}, {512, 384}, {640, 480}, {800, 600}, {1024, 768}}) {
                const int w = size.first;
                const int h = size.second;
                writeDesc(c, desc, w, h, bits, w * bits / 8, 0, 0);
                uint32_t more = 0;
                if (Error e = c.call(c.arg(4), {desc, c.arg(3)}, more)) {
                    c.abort(e.message);
                    return kOk;
                }
                if (!more)
                    return kOk;
            }
        return kOk;
    });
    add("EnumSurfaces", 5, ok);
    add("FlipToGDISurface", 1, ok);
    add("GetCaps", 3, [](Cpu &c) {
        // DDCAPS: its size kept, the rest nothing but video memory (60, 64).
        for (int i = 1; i <= 2; ++i)
            if (c.arg(i)) {
                const uint32_t size = c.read32(c.arg(i));
                for (uint32_t o = 4; o < size && o < 400; o += 4)
                    c.write32(c.arg(i) + o, 0);
                c.write32(c.arg(i) + 60, 8u << 20);
                c.write32(c.arg(i) + 64, 8u << 20);
            }
        return kOk;
    });
    add("GetDisplayMode", 2, [this](Cpu &c) {
        writeDesc(c, c.arg(1), _modeWidth, _modeHeight, _modeBits, _modeWidth * _modeBits / 8, 0, 0);
        return kOk;
    });
    add("GetFourCCCodes", 3, [](Cpu &c) {
        c.write32(c.arg(1), 0);
        return kOk;
    });
    add("GetGDISurface", 2);
    add("GetMonitorFrequency", 2, [](Cpu &c) {
        c.write32(c.arg(1), 60);
        return kOk;
    });
    add("GetScanLine", 2);
    add("GetVerticalBlankStatus", 2, [](Cpu &c) {
        c.write32(c.arg(1), 1);
        return kOk;
    });
    add("Initialize", 2, ok);
    add("RestoreDisplayMode", 1, ok);
    add("SetCooperativeLevel", 3, ok);
    add("SetDisplayMode", 6, [this](Cpu &c) {
        _modeWidth = int(c.arg(1));
        _modeHeight = int(c.arg(2));
        _modeBits = int(c.arg(3));
        say("  display mode " + std::to_string(_modeWidth) + "x" + std::to_string(_modeHeight) + "x" +
            std::to_string(_modeBits));
        return kOk;
    });
    add("WaitForVerticalBlank", 3, ok);
    add("GetAvailableVidMem", 4, [](Cpu &c) {
        if (c.arg(2))
            c.write32(c.arg(2), 8u << 20);
        if (c.arg(3))
            c.write32(c.arg(3), 8u << 20);
        return kOk;
    });
    const uint32_t ddrawVtable = makeVtable("IDirectDraw2", dd);
    provide("DDRAW.dll", "DirectDrawCreate", 3, [this, ddrawVtable](Cpu &c) {
        c.write32(c.arg(1), newObject(ddrawVtable));
        return kOk;
    });

    // DirectInput: the keyboard and mouse, by their GUIDs.
    auto makeDevice = [this, unknown, ok](const std::string &kind) {
        std::vector<Method> m = unknown("IDirectInputDevice(" + kind + ")");
        auto add = [&](const char *n, int args, std::function<uint32_t(Cpu &)> fn = {}) {
            m.push_back({n, args, std::move(fn)});
        };
        // DIDEVCAPS: attached, a gamepad, its axes, buttons and hats.
        // With force feedback (DIDC_FORCEFEEDBACK), its timings in
        // microseconds: samples every millisecond.
        const bool stick = kind == "joystick" || kind == "joystick2";
        const bool second = kind == "joystick2";
        add("GetCapabilities", 2, [this, kind, stick, second](Cpu &c) {
            const uint32_t p = c.arg(1);
            const uint32_t size = c.read32(p);
            for (uint32_t o = 4; o + 4 <= size && o < 44; o += 4)
                c.write32(p + o, 0);
            c.write32(p + 4, 1); // DIDC_ATTACHED
            if (stick) {
                c.write32(p + 8, joystickType(second));
                c.write32(p + 12, kJoystickAxes);
                c.write32(p + 16, kJoystickButtons);
                c.write32(p + 20, 1);
                if (_options.forceFeedback && !second) {
                    c.write32(p + 4, 1 | 0x100);
                    if (size >= 32) {
                        c.write32(p + 24, 1000);
                        c.write32(p + 28, 1000);
                    }
                }
            }
            return kOk;
        });
        add("EnumObjects", 4, ok);
        // Properties (DIPROPHEADER: size, header size, object, how): an
        // axis's range (DIPROP_RANGE, 4), by offset (how 1) or for all
        // (how 0); the rest taken and ignored.
        auto axes = [](Cpu &c) {
            const uint32_t header = c.arg(2);
            const uint32_t object = c.read32(header + 8);
            const uint32_t how = c.read32(header + 12);
            std::vector<size_t> out;
            for (uint32_t a = 0; a < kJoystickAxes; ++a)
                if (how == 0 || (how == 1 && object == 4 * a) ||
                    (how == 2 && (object & 0xff00) >> 8 == a && (object & 3)))
                    out.push_back(a);
            return out;
        };
        add("GetProperty", 3, [this, stick, second, axes](Cpu &c) {
            if (!stick || c.arg(1) != 4)
                return 0x80004001u; // E_NOTIMPL
            for (size_t a : axes(c)) {
                c.write32(c.arg(2) + 16, uint32_t(_axisRange[second][a].first));
                c.write32(c.arg(2) + 20, uint32_t(_axisRange[second][a].second));
            }
            return kOk;
        });
        // ... and the force feedback gain (DIPROP_FFGAIN, 7) and
        // auto-centring (DIPROP_AUTOCENTER, 9), DIPROPDWORDs.
        add("SetProperty", 3, [this, kind, stick, second, axes](Cpu &c) {
            if (stick && c.arg(1) == 4)
                for (size_t a : axes(c))
                    _axisRange[second][a] = {int32_t(c.read32(c.arg(2) + 16)), int32_t(c.read32(c.arg(2) + 20))};
            if (kind == "joystick" && (c.arg(1) == 7 || c.arg(1) == 9)) {
                std::lock_guard<std::mutex> lock(_forceMutex);
                const uint32_t value = c.read32(c.arg(2) + 16);
                if (c.arg(1) == 7)
                    _forceGain = std::min<uint32_t>(value, 10000);
                else
                    _autoCentre = value != 0;
            }
            return kOk;
        });
        add("Acquire", 1, ok);
        add("Unacquire", 1, ok);
        // GetDeviceState: the keys' states, or the mouse's movement since
        // last asked and its buttons (DIMOUSESTATE).
        add("GetDeviceState", 3, [this, kind, stick, second](Cpu &c) {
            if (stick) {
                joystickState(c, c.arg(2), c.arg(1), second);
                return kOk;
            }
            for (uint32_t i = 0; i < c.arg(1); ++i)
                c.write8(c.arg(2) + i, kind == "keyboard" && i < 256 ? _keys[i] : 0);
            if (kind == "mouse" && c.arg(1) >= 16) {
                c.write32(c.arg(2), uint32_t(_mouseDx));
                c.write32(c.arg(2) + 4, uint32_t(_mouseDy));
                c.write8(c.arg(2) + 12, _mouseButton ? 0x80 : 0);
                _mouseDx = _mouseDy = 0;
            }
            return kOk;
        });
        // GetDeviceData(this, objectSize, data*, count*, flags): the keyboard's
        // presses and releases since last asked (DIDEVICEOBJECTDATA: scan
        // code, 0x80 or 0, time, sequence); DIGDD_PEEK (1) leaves them.
        add("GetDeviceData", 5, [this, kind](Cpu &c) {
            const uint32_t room = c.arg(3) ? c.read32(c.arg(3)) : 0;
            const uint32_t size = std::max(c.arg(1), 16u);
            uint32_t n = 0;
            if (kind == "mouse") {
                for (; n < room && n < _bufferedMouse.size(); ++n) {
                    const MouseEvent &e = _bufferedMouse[n];
                    if (c.arg(2)) {
                        const uint32_t p = c.arg(2) + n * size;
                        c.write32(p, e.offset);
                        c.write32(p + 4, e.data);
                        c.write32(p + 8, uint32_t(e.atMs));
                        c.write32(p + 12, ++_inputSequence);
                    }
                }
                if (!(c.arg(4) & 1))
                    _bufferedMouse.erase(_bufferedMouse.begin(), _bufferedMouse.begin() + n);
            } else if (kind == "keyboard") {
                for (; n < room && n < _bufferedKeys.size(); ++n) {
                    const KeyEvent &e = _bufferedKeys[n];
                    if (c.arg(2)) {
                        const uint32_t p = c.arg(2) + n * size;
                        c.write32(p, e.scan);
                        c.write32(p + 4, e.down ? 0x80 : 0);
                        c.write32(p + 8, uint32_t(e.atMs));
                        c.write32(p + 12, ++_inputSequence);
                    }
                }
                if (!(c.arg(4) & 1))
                    _bufferedKeys.erase(_bufferedKeys.begin(), _bufferedKeys.begin() + n);
            }
            if (c.arg(3))
                c.write32(c.arg(3), n);
            return kOk;
        });
        add("SetDataFormat", 2, ok);
        add("SetEventNotification", 2, [this, kind](Cpu &c) {
            (kind == "mouse" ? _mouseEvent : _keyboardEvent) = c.arg(1);
            return kOk;
        });
        add("SetCooperativeLevel", 3, ok);
        // GetObjectInfo(this, DIDEVICEOBJECTINSTANCEA*, object, how): the
        // joystick's objects by their offset (how 1) in DIJOYSTATE.
        // With force feedback, X is the axis forces act on (DIDFT_FFACTUATOR,
        // DIDOI_FFACTUATOR), as a wheel's is.
        add("GetObjectInfo", 4, [this, kind, stick](Cpu &c) {
            uint32_t guid = 0;
            uint32_t type = 0;
            std::string name;
            if (!stick || c.arg(3) != 1 || !joystickObject(c.arg(2), guid, type, name))
                return 0x80070002u; // DIERR_OBJECTNOTFOUND
            const uint32_t p = c.arg(1);
            const uint32_t size = c.read32(p);
            for (uint32_t o = 4; o + 4 <= size; o += 4)
                c.write32(p + o, 0);
            const bool actuator = _options.forceFeedback && kind == "joystick" && c.arg(2) == 0;
            writeGuid(c, p + 4, guid);
            c.write32(p + 20, c.arg(2));
            c.write32(p + 24, type | (actuator ? 0x01000000u : 0));
            c.write32(p + 28, ((type & 2) ? 0x100 : 0) | (actuator ? 1 : 0)); // DIDOI_ASPECTPOSITION
            c.writeString(p + 32, name, 260);
            if (actuator && size >= 300) {
                c.write32(p + 292, 10000); // dwFFMaxForce
                c.write32(p + 296, 1);     // dwFFForceResolution
            }
            return kOk;
        });
        add("GetDeviceInfo", 2);
        add("RunControlPanel", 3);
        add("Initialize", 4, ok);
        // Force feedback (IDirectInputDevice2), when it's offered.
        // CreateEffect(this, guid, DIEFFECT*, effect**, outer).
        add("CreateEffect", 5, [this, kind](Cpu &c) {
            DiEffect e;
            if (kind != "joystick" || !_options.forceFeedback)
                return 0x80040154u; // DIERR_DEVICENOTREG
            if (!DiEffect::kindOf(c.read32(c.arg(1)), e.kind) || e.kind == DiEffect::kCustom)
                return 0x80040154u;
            if (c.arg(2))
                e.set([&c](uint32_t a) { return c.read32(a); }, c.arg(2), 0x3ff);
            const uint32_t object = newObject(_effectVtable);
            {
                std::lock_guard<std::mutex> lock(_forceMutex);
                _effects[object] = e;
            }
            c.write32(c.arg(3), object);
            return kOk;
        });
        // EnumEffects(this, callback, ref, type): the kinds stood in for,
        // as DIEFFECTINFOA, all (DIEFT_ALL, 0) or one type's.
        add("EnumEffects", 4, [this, kind](Cpu &c) {
            if (kind != "joystick" || !_options.forceFeedback)
                return kOk;
            const uint32_t info = _process->memory().alloc(292);
            for (uint32_t k = 0; k < DiEffect::kCustom; ++k) {
                const uint32_t type = effectInfo(c, info, 0x13541c20 + k);
                if (c.arg(3) & 0xff && (c.arg(3) & 0xff) != (type & 0xff))
                    continue;
                uint32_t more = 0;
                if (Error e = c.call(c.arg(1), {info, c.arg(2)}, more))
                    c.abort(e.message);
                if (!more) // DIENUM_STOP
                    break;
            }
            _process->memory().free(info);
            return kOk;
        });
        // GetEffectInfo(this, DIEFFECTINFOA*, guid).
        add("GetEffectInfo", 3, [this](Cpu &c) {
            DiEffect::Kind k;
            if (!_options.forceFeedback || !DiEffect::kindOf(c.read32(c.arg(2)), k) || k == DiEffect::kCustom)
                return 0x80040154u;
            effectInfo(c, c.arg(1), c.read32(c.arg(2)));
            return kOk;
        });
        // GetForceFeedbackState: DIGFFS_ flags (stopped, paused, actuators
        // on or off, powered).
        add("GetForceFeedbackState", 2, [this](Cpu &c) {
            std::lock_guard<std::mutex> lock(_forceMutex);
            bool playing = false;
            for (const auto &entry : _effects) // (not a structured binding: Visual Studio wants it captured)
                playing = playing || entry.second.active(_process->now());
            c.write32(c.arg(1), (_effects.empty() ? 0x1 : 0) | (playing ? 0 : 0x2) | (_forcePaused ? 0x4 : 0) |
                                    (_actuatorsOff ? 0x20 : 0x10) | 0x40);
            return kOk;
        });
        // SendForceFeedbackCommand(this, DISFFC_): reset (1, every effect
        // stopped), stop all (2), pause (4) and go on (8), the motors on
        // (0x10) or off (0x20).
        add("SendForceFeedbackCommand", 2, [this](Cpu &c) {
            std::lock_guard<std::mutex> lock(_forceMutex);
            const uint32_t command = c.arg(1);
            if (command & 0x3)
                for (auto &entry : _effects)
                    entry.second.playing = false;
            if (command & 0x1)
                _forcePaused = _actuatorsOff = false;
            if (command & 0x4)
                _forcePaused = true;
            if (command & 0x8)
                _forcePaused = false;
            if (command & 0x10)
                _actuatorsOff = false;
            if (command & 0x20)
                _actuatorsOff = true;
            return kOk;
        });
        add("EnumCreatedEffectObjects", 4, ok);
        add("Escape", 2);
        add("Poll", 1, ok);
        add("SendDeviceData", 5);
        return makeObject("IDirectInputDevice(" + kind + ")", m);
    };
    const uint32_t keyboard = makeDevice("keyboard");
    const uint32_t mouse = makeDevice("mouse");
    const uint32_t joystick = makeDevice("joystick");
    const uint32_t joystick2 = makeDevice("joystick2");
    addForceEffects(unknown);
    for (auto &ranges : _axisRange)
        ranges.fill({0, 65535});
    std::vector<Method> di = unknown("IDirectInput");
    di.push_back({"CreateDevice", 4, [this, keyboard, mouse, joystick, joystick2](Cpu &c) {
                      const uint32_t id = c.read32(c.arg(1));
                      if (id == kJoystickInstance && !_options.joystick.empty()) {
                          c.write32(c.arg(2), joystick);
                          return kOk;
                      }
                      if (id == kJoystick2Instance && !_options.joystick.empty() && !_options.joystick2.empty()) {
                          c.write32(c.arg(2), joystick2);
                          return kOk;
                      }
                      if (id != 0x6f1d2b61 && id != 0x6f1d2b60) {
                          say("  DirectInput: no device " + guid(c, c.arg(1)));
                          return 0x80040154u; // REGDB_E_CLASSNOTREG
                      }
                      c.write32(c.arg(2), id == 0x6f1d2b61 ? keyboard : mouse);
                      return kOk;
                  }});
    // EnumDevices(this, type, callback, ref, flags): the joysticks offered,
    // for all devices (0) or joysticks (4), as DIDEVICEINSTANCEAs; with
    // DIEDFL_FORCEFEEDBACK (0x100) only those that give forces, the first.
    di.push_back({"EnumDevices", 5, [this](Cpu &c) {
                      if (_options.joystick.empty() || (c.arg(1) != 0 && c.arg(1) != 4))
                          return kOk;
                      const bool forcesOnly = c.arg(4) & 0x100;
                      const uint32_t d = _process->memory().alloc(0x244);
                      for (bool second : {false, true}) {
                          const std::string &name = second ? _options.joystick2 : _options.joystick;
                          if (name.empty() || (forcesOnly && (second || !_options.forceFeedback)))
                              continue;
                          for (uint32_t i = 0; i < 0x244; i += 4)
                              c.write32(d + i, 0);
                          c.write32(d, 0x244);
                          writeGuid(c, d + 4, second ? kJoystick2Instance : kJoystickInstance);
                          writeGuid(c, d + 20, kJoystickProduct);
                          c.write32(d + 36, joystickType(second));
                          c.writeString(d + 40, name, 260);
                          c.writeString(d + 300, name, 260);
                          if (_options.forceFeedback && !second)
                              writeGuid(c, d + 560, kJoystickFFDriver);
                          uint32_t more = 0;
                          if (Error e = c.call(c.arg(2), {d, c.arg(3)}, more))
                              c.abort(e.message);
                          if (!more) // DIENUM_STOP
                              break;
                      }
                      _process->memory().free(d);
                      return kOk;
                  }});
    di.push_back({"GetDeviceStatus", 2, [](Cpu &) { return 1u; }}); // DI_NOTATTACHED
    di.push_back({"RunControlPanel", 3, {}});
    di.push_back({"Initialize", 3, ok});
    const uint32_t input = makeObject("IDirectInput", di);
    provide("DINPUT.dll", "DirectInputCreateA", 4, [input](Cpu &c) {
        c.write32(c.arg(2), input);
        return kOk;
    });
}

uint32_t GameHost::joystickType(bool second) const {
    // DIDEVTYPE_JOYSTICK, and a wheel (DIDEVTYPEJOYSTICK_WHEEL, 6) or a
    // plain joystick (DIDEVTYPEJOYSTICK_TRADITIONAL, 2). Not a gamepad (4),
    // even for one: the game reads a gamepad's axes as on or off
    // (0x43c000), and a pad's sticks and triggers are better analog.
    return 4 | ((second ? _options.joystick2Wheel : _options.joystickWheel) ? 6 : 2) << 8;
}

uint32_t GameHost::effectInfo(Cpu &c, uint32_t at, uint32_t guidData1) {
    static const char *const kNames[] = {"Constant Force", "Ramp Force", "Square", "Sine",    "Triangle", "Sawtooth Up",
                                         "Sawtooth Down",  "Spring",     "Damper", "Inertia", "Friction"};
    DiEffect::Kind k = DiEffect::kConstant;
    DiEffect::kindOf(guidData1, k);
    // DIEFT_CONSTANTFORCE 1, RAMPFORCE 2, PERIODIC 3, CONDITION 4; with
    // envelopes (DIEFT_FFATTACK, FFFADE) or both coefficients and
    // saturations (DIEFT_POSNEGCOEFFICIENTS, POSNEGSATURATION, SATURATION),
    // and a start delay (DIEFT_STARTDELAY).
    const uint32_t type = k == DiEffect::kConstant ? 1 | 0x600
                          : k == DiEffect::kRamp   ? 2 | 0x600
                          : k < DiEffect::kSpring  ? 3 | 0x600
                                                   : 4 | 0x3800;
    for (uint32_t o = 0; o < 292; o += 4)
        c.write32(at + o, 0);
    c.write32(at, 292);
    c.write32(at + 4, guidData1);
    c.write16(at + 8, 0x8e33);
    c.write16(at + 10, 0x11d0);
    const uint8_t rest[8] = {0x9a, 0xd0, 0x00, 0xa0, 0xc9, 0xa0, 0x6e, 0x35};
    for (uint32_t i = 0; i < 8; ++i)
        c.write8(at + 12 + i, rest[i]);
    c.write32(at + 20, type | 0x8000);
    c.write32(at + 24, 0x3ff); // DIEP_ALLPARAMS, set when made...
    c.write32(at + 28, 0x3ff); // ... and while it plays
    c.writeString(at + 32, kNames[k], 260);
    return type;
}

void GameHost::addForceEffects(
    const std::function<std::vector<Method>(const std::string &, std::function<bool(uint32_t)>)> &unknown) {
    // IDirectInputEffect: each effect's parameters (DIEFFECT, force_effects.h)
    // and whether it plays. Release ends it.
    std::vector<Method> m = unknown("IDirectInputEffect", {});
    m[2] = {"Release", 1, [this](Cpu &c) {
                std::lock_guard<std::mutex> lock(_forceMutex);
                _effects.erase(c.arg(0));
                return 0u;
            }};
    auto ok = [](Cpu &) { return kOk; };
    auto withEffect = [this](Cpu &c, const std::function<uint32_t(DiEffect &)> &fn) {
        std::lock_guard<std::mutex> lock(_forceMutex);
        auto it = _effects.find(c.arg(0));
        return it == _effects.end() ? 0x80070057u : fn(it->second); // E_INVALIDARG
    };
    auto start = [this](DiEffect &e, uint32_t iterations, uint32_t flags) {
        if (flags & 1) // DIES_SOLO: the others stop
            for (auto &entry : _effects)
                entry.second.playing = false;
        e.playing = true;
        e.startedMs = _process->now();
        e.iterations = iterations;
    };
    m.push_back({"Initialize", 4, ok});
    m.push_back({"GetEffectGuid", 2, [withEffect](Cpu &c) {
                     return withEffect(c, [&c](DiEffect &e) {
                         c.write32(c.arg(1), 0x13541c20 + uint32_t(e.kind));
                         c.write16(c.arg(1) + 4, 0x8e33);
                         c.write16(c.arg(1) + 6, 0x11d0);
                         const uint8_t rest[8] = {0x9a, 0xd0, 0x00, 0xa0, 0xc9, 0xa0, 0x6e, 0x35};
                         for (uint32_t i = 0; i < 8; ++i)
                             c.write8(c.arg(1) + 8 + i, rest[i]);
                         return kOk;
                     });
                 }});
    // GetParameters(this, DIEFFECT*, DIEP_ flags): its duration, gain and
    // start delay; the rest left as given.
    m.push_back({"GetParameters", 3, [withEffect](Cpu &c) {
                     return withEffect(c, [&c](DiEffect &e) {
                         const uint32_t p = c.arg(1);
                         const uint32_t which = c.arg(2);
                         if (which & 0x1)
                             c.write32(p + 8, e.durationUs);
                         if (which & 0x4)
                             c.write32(p + 16, e.gain);
                         if (which & 0x200 && c.read32(p) >= 56)
                             c.write32(p + 52, e.startDelayUs);
                         return kOk;
                     });
                 }});
    // SetParameters(this, DIEFFECT*, DIEP_ flags): DIEP_START (0x20000000)
    // starts it over as well.
    m.push_back({"SetParameters", 3, [withEffect, start](Cpu &c) {
                     return withEffect(c, [&](DiEffect &e) {
                         e.set([&c](uint32_t a) { return c.read32(a); }, c.arg(1), c.arg(2));
                         if (c.arg(2) & 0x20000000)
                             start(e, 1, 0);
                         return kOk;
                     });
                 }});
    // Start(this, iterations, DIES_ flags), Stop(this).
    m.push_back({"Start", 3, [withEffect, start](Cpu &c) {
                     return withEffect(c, [&](DiEffect &e) {
                         start(e, c.arg(1), c.arg(2));
                         return kOk;
                     });
                 }});
    m.push_back({"Stop", 1, [withEffect](Cpu &c) {
                     return withEffect(c, [](DiEffect &e) {
                         e.playing = false;
                         return kOk;
                     });
                 }});
    // GetEffectStatus: DIEGES_PLAYING (1) while it plays.
    m.push_back({"GetEffectStatus", 2, [this, withEffect](Cpu &c) {
                     return withEffect(c, [&](DiEffect &e) {
                         c.write32(c.arg(1), e.active(_process->now()) ? 1 : 0);
                         return kOk;
                     });
                 }});
    m.push_back({"Download", 1, ok});
    m.push_back({"Unload", 1, [withEffect](Cpu &c) {
                     return withEffect(c, [](DiEffect &e) {
                         e.playing = false;
                         return kOk;
                     });
                 }});
    m.push_back({"Escape", 2, {}});
    _effectVtable = makeVtable("IDirectInputEffect", m);
}

GamepadForce GameHost::gamepadForce() {
    std::lock_guard<std::mutex> lock(_forceMutex);
    GamepadForce f;
    if (!_options.forceFeedback || !_process || _actuatorsOff)
        return f;
    if (!_forcePaused) {
        std::vector<const DiEffect *> playing;
        for (const auto &[object, e] : _effects)
            playing.push_back(&e);
        f = x86::sumForces(playing, _forceGain, _process->now());
    }
    f.autoCentre = _autoCentre;
    return f;
}

void GameHost::joystickState(Cpu &c, uint32_t to, uint32_t size, bool second) {
    for (uint32_t i = 0; i < size; ++i)
        c.write8(to + i, 0);
    if (size < kJoyStateSize)
        return;
    const GamepadState &j = _joystick[second];
    // Axes: -1..1, a dead zone round the middle, over the range the game set.
    // A wheel's pedals are on Y as well, together as a wheel's were then:
    // the accelerator up (forward, as a stick's), the brake down.
    const float y = j.wheel ? j.axes[4] - j.axes[5] : j.axes[1];
    const float values[kJoystickAxes] = {j.axes[0], y, j.axes[4] - j.axes[5], j.axes[2], j.axes[3]};
    for (int a = 0; a < kJoystickAxes; ++a) {
        float v = std::clamp(values[a], -1.0f, 1.0f);
        const float dead = 0.1f;
        v = std::fabs(v) < dead ? 0 : (v - std::copysign(dead, v)) / (1 - dead);
        const auto [low, high] = _axisRange[second][size_t(a)];
        c.write32(to + 4 * uint32_t(a), uint32_t(int32_t(std::lround(low + (v + 1) / 2 * double(high - low)))));
    }
    // The hat: hundredths of a degree clockwise from up, or centred.
    const bool up = j.buttons & 1u << kPadUp;
    const bool down = j.buttons & 1u << kPadDown;
    const bool left = j.buttons & 1u << kPadLeft;
    const bool right = j.buttons & 1u << kPadRight;
    uint32_t pov = 0xffffffffu;
    if (up || down || left || right) {
        const int dx = int(right) - int(left);
        const int dy = int(down) - int(up);
        pov = uint32_t(
            std::lround(std::fmod(maths::atan2(double(dx), double(-dy)) * 18000 / 3.14159265358979 + 36000, 36000)));
    }
    for (uint32_t i = 0; i < 4; ++i)
        c.write32(to + kPovOffset + 4 * i, i == 0 ? pov : 0xffffffffu);
    for (int b = 0; b < kJoystickButtons - 1; ++b)
        c.write8(to + kButtonsOffset + uint32_t(b), (j.buttons & 1u << kButtonOrder[b]) ? 0x80 : 0);
    c.write8(to + kButtonsOffset + 11, (j.virtualButtons & (1u << 11)) ? 0x80 : 0);
}

std::shared_ptr<audio::OutputStream> GameHost::soundStream() {
    return _sound->output();
}

x86::DirectSound::Freshness GameHost::soundStats() {
    return _sound->freshness();
}

void GameHost::recordSound(std::vector<int16_t> *to, int rate) {
    _soundRecord = to;
    _soundRecordRate = rate;
    _soundRecordNextMs = 0;
}

void GameHost::recordSoundDue(uint64_t nowMs) {
    // From now to the next step: the play cursors are at now, and what lies
    // just ahead of them the game has written already. Pulled so, the
    // stream's own pace stays on the cursors. Where the clock jumped (no
    // system call for a while), the frames before now are silence: what
    // they held is gone, and the frames stay on the clock.
    const uint64_t step = 10;
    const uint64_t rate = uint64_t(_soundRecordRate);
    const uint64_t untilMs = nowMs / step * step + step;
    _soundRecordNextMs = untilMs;
    const size_t at = size_t(nowMs * rate / 1000);
    const size_t due = size_t(untilMs * rate / 1000);
    if (_soundRecord->size() / 2 < at)
        _soundRecord->resize(at * 2, 0);
    const size_t have = _soundRecord->size() / 2;
    if (due <= have)
        return;
    _soundRecord->resize(due * 2);
    _soundOutput->read(_soundRecord->data() + have * 2, int(due - have), _soundRecordRate);
}

void GameHost::addDirectSound() {
    _sound = std::make_unique<x86::DirectSound>(*_process);
    _sound->offerHardware(kHardwareBuffers);
    _sound->silenceStale();
    _soundOutput = _sound->output();
    addNativeExport("DSOUND.dll", "DirectSoundCreate", _process->provided("DSOUND.dll", "DirectSoundCreate"));
}

} // namespace reluva::nfs
