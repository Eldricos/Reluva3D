// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectDraw, DirectInput and DirectSound as the game and its DLLs use
// them: minimal COM objects (Microsoft's published interfaces, their
// methods in vtable order) whose methods are native functions.
//
// - DirectDraw: the display, and surfaces in emulated memory that the
//   renderer DLL locks and draws into; a flip of the primary surface shows
//   a frame (onFrame).
// - DirectInput: the keyboard, the mouse and up to two joysticks, the first
//   with force feedback effects (force_effects.h) when it can give them.
// - DirectSound: buffers the sound DLL fills, played in time (their
//   positions move as they would) and mixed for the speakers (mixSound),
//   with DirectSound 3D's buffers and listener (emulation/x86/directx/sound3d.h) for the
//   game's D3D/EAX sound setting.

#include "common/maths.h"
#include "engines/nfs/host/game_host.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace reluva::nfs {

namespace {

using x86::Cpu;

constexpr uint32_t kOk = 0;
constexpr uint32_t kNoInterface = 0x80004002u;
constexpr uint32_t kInvalidParams = 0x80070057u;
// DSBCAPS bits: a primary buffer, one in "hardware", one placed in 3D.
constexpr uint32_t kPrimaryBuffer = 0x1;
constexpr uint32_t kLocHardware = 0x4;
constexpr uint32_t kLocSoftware = 0x8;
constexpr uint32_t kCtrl3d = 0x10;
// The first part of the interfaces' IIDs (279AFA8x-4981-11CE-A521-0020AF0BE560).
constexpr uint32_t kIidDirectSoundBuffer = 0x279afa85u;
constexpr uint32_t kIidDirectSound3DListener = 0x279afa84u;
constexpr uint32_t kIidDirectSound3DBuffer = 0x279afa86u;
// How many buffers the stand-in says it plays "in hardware" (DSCAPS): the
// game's D3D/EAX setting wants 3D ones. All are mixed in software anyway.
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
        const uint8_t *src = _cpu->memory().data() + s.memory + size_t(y) * size_t(s.pitch);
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
            uint8_t *mem = _cpu->memory().data();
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
            uint8_t *mem = _cpu->memory().data();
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
        f = sumForces(playing, _forceGain, _process->now());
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

uint32_t GameHost::DsBuffer::position(uint64_t nowMs) {
    if (!playing || !size)
        return startPosition;
    const uint64_t played = (nowMs - startMs) * uint64_t(rate) / 1000 * uint64_t(blockAlign);
    const uint64_t at = startPosition + played;
    if (!looping && at >= size) {
        playing = false;
        startPosition = 0;
        return 0;
    }
    return uint32_t(at % size) / uint32_t(blockAlign) * uint32_t(blockAlign);
}

namespace {

class SoundStream : public audio::OutputStream {
public:
    explicit SoundStream(GameHost &host) : _host(host) {}
    void read(int16_t *out, int frames, int rate) override { _host.mixSound(out, frames, rate); }

private:
    GameHost &_host;
};

// DirectSound's attenuation, in hundredths of a decibel (0 down to
// -10000), as a gain.
double decibels(int32_t hundredths) {
    return maths::pow(10.0, std::min(hundredths, 0) / 2000.0);
}

} // namespace

std::shared_ptr<audio::OutputStream> GameHost::soundStream() {
    return std::make_shared<SoundStream>(*this);
}

void GameHost::mixSound(int16_t *out, int frames, int rate) {
    if (frames <= 0)
        return;
    std::lock_guard<std::mutex> lock(_soundMutex);
    _soundMix.assign(size_t(frames) * 2, 0);
    const uint64_t now = _process->now();
    const uint8_t *memory = _cpu->memory().data();
    for (auto &[object, b] : _soundBuffers) {
        if (b.primary || !b.size || b.blockAlign <= 0 || rate <= 0)
            continue;
        const uint32_t at = b.position(now);
        if (!b.playing)
            continue;
        const int bytes = b.bits == 8 ? 1 : 2;
        const uint32_t count = b.size / uint32_t(b.blockAlign);
        if (!count || b.channels < 1 || !_cpu->valid(b.memory, b.size))
            continue;
        // Follow the play cursor the game sees; within a tenth of a second,
        // keep to our own steady pace instead.
        const double target = double(at / uint32_t(b.blockAlign));
        double drift = std::fmod(target - b.outCursor + 1.5 * count, double(count)) - 0.5 * count;
        if (!b.outSynced || std::fabs(drift) > b.rate / 10.0) {
            b.outCursor = target;
            b.outSynced = true;
        }
        const double gain = decibels(b.volume);
        double left = gain * (b.pan > 0 ? decibels(-b.pan) : 1.0);
        double right = gain * (b.pan < 0 ? decibels(b.pan) : 1.0);
        double step = double(b.rate) / double(rate);
        double muffle = 1;       // the rear's low-pass coefficient; 1 passes all
        if (b.flags & kCtrl3d) { // placed by DirectSound 3D, not panned
            const x86::Ds3dResult placed = x86::spatialize(_listener, b.place);
            left = gain * placed.left;
            right = gain * placed.right;
            step *= placed.doppler;
            if (placed.behind > 0)
                muffle = x86::lowPassCoefficient(x86::rearCutoff(placed.behind), rate);
        }
        auto sample = [&](uint32_t frame, int channel) {
            const uint8_t *p = memory + b.memory + frame * uint32_t(b.blockAlign) + uint32_t(channel * bytes);
            return bytes == 1 ? (int(p[0]) - 128) << 8 : int(int16_t(p[0] | p[1] << 8));
        };
        for (int i = 0; i < frames; ++i) {
            if (b.outCursor >= double(count)) {
                if (!b.looping)
                    break;
                b.outCursor = std::fmod(b.outCursor, double(count));
            }
            const uint32_t f = uint32_t(b.outCursor);
            const uint32_t block = f * uint32_t(b.blockAlign) / 256;
            // A streamed buffer's block the game didn't write again in time
            // (it stalled): silence, rather than what it held a loop ago,
            // which DirectSound would play (a stutter).
            const bool streamed = b.bytesWritten > b.size;
            // (Not a 3D buffer's: those hold one sound each, written once
            // and played again and again.)
            if (block != b.lastBlock && b.written && block < b.fresh.size() && !(b.flags & kCtrl3d)) {
                b.lastBlock = block;
                ++_soundStats.blocks;
                if (!b.fresh[block]) {
                    ++_soundStats.stale;
                    const uint8_t *p = memory + b.memory + block * 256;
                    const uint32_t n = std::min(256u, b.size - block * 256) / uint32_t(bytes);
                    for (uint32_t k = 0; k < n; ++k)
                        if (std::abs(bytes == 1 ? (int(p[k]) - 128) << 8 : int(int16_t(p[2 * k] | p[2 * k + 1] << 8))) >
                            64) {
                            ++_soundStats.staleAudible;
                            if (_soundStats.staleAudibleMs.size() < 1000)
                                _soundStats.staleAudibleMs.push_back(now);
                            break;
                        }
                }
                b.staleBlock = streamed && !b.fresh[block];
                b.fresh[block] = 0;
            }
            if (b.staleBlock) {
                b.outCursor += step;
                continue;
            }
            double l = sample(f, 0);
            double r = b.channels > 1 ? sample(f, 1) : l;
            if (muffle < 1) {
                l = b.rearLow[0] += muffle * (l - b.rearLow[0]);
                r = b.rearLow[1] += muffle * (r - b.rearLow[1]);
            } else {
                b.rearLow[0] = l;
                b.rearLow[1] = r;
            }
            _soundMix[size_t(i) * 2] += int32_t(l * left);
            _soundMix[size_t(i) * 2 + 1] += int32_t(r * right);
            b.outCursor += step;
        }
    }
    for (size_t i = 0; i < _soundMix.size(); ++i)
        out[i] = int16_t(std::clamp<int32_t>(_soundMix[i], -32768, 32767));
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
    mixSound(_soundRecord->data() + have * 2, int(due - have), _soundRecordRate);
}

namespace {

float asFloat(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}
uint32_t floatBits(float f) {
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits;
}
void readVector(const Cpu &c, uint32_t p, float *v) {
    for (int i = 0; i < 3; ++i)
        v[i] = asFloat(c.read32(p + 4 * uint32_t(i)));
}
void writeVector(Cpu &c, uint32_t p, const float *v) {
    for (int i = 0; i < 3; ++i)
        c.write32(p + 4 * uint32_t(i), floatBits(v[i]));
}
// Three float arguments from `first` on, as a vector.
void argVector(const Cpu &c, int first, float *v) {
    for (int i = 0; i < 3; ++i)
        v[i] = asFloat(c.arg(first + i));
}

} // namespace

// IDirectSound3DBuffer and IDirectSound3DListener. A setting made with
// DS3D_DEFERRED (1) waits for the listener's CommitDeferredSettings; one
// made with DS3D_IMMEDIATE (0) is heard at once. The Get methods give what
// was last set, deferred or not.
void GameHost::addDirectSound3D(const std::function<void(std::vector<Method> &)> &locked) {
    // The sound buffer a 3D buffer places.
    auto placed = [this](Cpu &c) -> DsBuffer * {
        auto it = _sound3dBuffers.find(c.arg(0));
        if (it == _sound3dBuffers.end())
            return nullptr;
        auto b = _soundBuffers.find(it->second);
        return b == _soundBuffers.end() ? nullptr : &b->second;
    };
    // Changes a 3D buffer's parameters, now or deferred.
    auto set = [placed](Cpu &c, uint32_t apply, const std::function<void(x86::Ds3dSource &)> &change) {
        DsBuffer *b = placed(c);
        if (!b)
            return kInvalidParams;
        change(b->deferredPlace);
        if (!(apply & 1))
            b->place = b->deferredPlace;
        return kOk;
    };
    // Reads a 3D buffer's parameters into the game's memory.
    auto get = [placed](Cpu &c, const std::function<void(const x86::Ds3dSource &)> &read) {
        DsBuffer *b = placed(c);
        if (!b || !c.arg(1))
            return kInvalidParams;
        read(b->deferredPlace);
        return kOk;
    };
    std::vector<Method> b = {
        {"QueryInterface", 3,
         [this](Cpu &c) {
             const uint32_t iid = c.read32(c.arg(1));
             auto it = _sound3dBuffers.find(c.arg(0));
             if (iid == kIidDirectSound3DBuffer) {
                 c.write32(c.arg(2), c.arg(0));
                 return kOk;
             }
             if (iid == kIidDirectSoundBuffer && it != _sound3dBuffers.end()) {
                 c.write32(c.arg(2), it->second);
                 return kOk;
             }
             say("  IDirectSound3DBuffer::QueryInterface(" + guid(c, c.arg(1)) + "): no");
             c.write32(c.arg(2), 0);
             return kNoInterface;
         }},
        {"AddRef", 1, [](Cpu &) { return 2u; }},
        {"Release", 1,
         [this](Cpu &c) {
             _sound3dBuffers.erase(c.arg(0));
             return 0u;
         }},
        // DS3DBUFFER: size, position (+4), velocity (+16), the cone's inside
        // and outside angles (+28), orientation (+36) and outside volume
        // (+48), the least and most distances (+52), the mode (+60).
        {"GetAllParameters", 2,
         [get](Cpu &c) {
             return get(c, [&](const x86::Ds3dSource &s) {
                 const uint32_t p = c.arg(1);
                 writeVector(c, p + 4, s.position);
                 writeVector(c, p + 16, s.velocity);
                 c.write32(p + 28, s.insideCone);
                 c.write32(p + 32, s.outsideCone);
                 writeVector(c, p + 36, s.coneOrientation);
                 c.write32(p + 48, uint32_t(s.coneOutsideVolume));
                 c.write32(p + 52, floatBits(s.minDistance));
                 c.write32(p + 56, floatBits(s.maxDistance));
                 c.write32(p + 60, s.mode);
             });
         }},
        {"GetConeAngles", 3,
         [placed](Cpu &c) {
             DsBuffer *b = placed(c);
             if (!b)
                 return kInvalidParams;
             if (c.arg(1))
                 c.write32(c.arg(1), b->deferredPlace.insideCone);
             if (c.arg(2))
                 c.write32(c.arg(2), b->deferredPlace.outsideCone);
             return kOk;
         }},
        {"GetConeOrientation", 2,
         [get](Cpu &c) {
             return get(c, [&](const x86::Ds3dSource &s) { writeVector(c, c.arg(1), s.coneOrientation); });
         }},
        {"GetConeOutsideVolume", 2,
         [get](Cpu &c) {
             return get(c, [&](const x86::Ds3dSource &s) { c.write32(c.arg(1), uint32_t(s.coneOutsideVolume)); });
         }},
        {"GetMaxDistance", 2,
         [get](Cpu &c) {
             return get(c, [&](const x86::Ds3dSource &s) { c.write32(c.arg(1), floatBits(s.maxDistance)); });
         }},
        {"GetMinDistance", 2,
         [get](Cpu &c) {
             return get(c, [&](const x86::Ds3dSource &s) { c.write32(c.arg(1), floatBits(s.minDistance)); });
         }},
        {"GetMode", 2,
         [get](Cpu &c) { return get(c, [&](const x86::Ds3dSource &s) { c.write32(c.arg(1), s.mode); }); }},
        {"GetPosition", 2,
         [get](Cpu &c) { return get(c, [&](const x86::Ds3dSource &s) { writeVector(c, c.arg(1), s.position); }); }},
        {"GetVelocity", 2,
         [get](Cpu &c) { return get(c, [&](const x86::Ds3dSource &s) { writeVector(c, c.arg(1), s.velocity); }); }},
        {"SetAllParameters", 3,
         [set](Cpu &c) {
             if (!c.arg(1))
                 return kInvalidParams;
             return set(c, c.arg(2), [&](x86::Ds3dSource &s) {
                 const uint32_t p = c.arg(1);
                 readVector(c, p + 4, s.position);
                 readVector(c, p + 16, s.velocity);
                 s.insideCone = c.read32(p + 28);
                 s.outsideCone = c.read32(p + 32);
                 readVector(c, p + 36, s.coneOrientation);
                 s.coneOutsideVolume = int32_t(c.read32(p + 48));
                 s.minDistance = asFloat(c.read32(p + 52));
                 s.maxDistance = asFloat(c.read32(p + 56));
                 s.mode = c.read32(p + 60);
             });
         }},
        {"SetConeAngles", 4,
         [set](Cpu &c) {
             return set(c, c.arg(3), [&](x86::Ds3dSource &s) {
                 s.insideCone = c.arg(1);
                 s.outsideCone = c.arg(2);
             });
         }},
        {"SetConeOrientation", 5,
         [set](Cpu &c) { return set(c, c.arg(4), [&](x86::Ds3dSource &s) { argVector(c, 1, s.coneOrientation); }); }},
        {"SetConeOutsideVolume", 3,
         [set](Cpu &c) {
             return set(c, c.arg(2), [&](x86::Ds3dSource &s) { s.coneOutsideVolume = int32_t(c.arg(1)); });
         }},
        {"SetMaxDistance", 3,
         [set](Cpu &c) { return set(c, c.arg(2), [&](x86::Ds3dSource &s) { s.maxDistance = asFloat(c.arg(1)); }); }},
        {"SetMinDistance", 3,
         [set](Cpu &c) { return set(c, c.arg(2), [&](x86::Ds3dSource &s) { s.minDistance = asFloat(c.arg(1)); }); }},
        {"SetMode", 3, [set](Cpu &c) { return set(c, c.arg(2), [&](x86::Ds3dSource &s) { s.mode = c.arg(1); }); }},
        {"SetPosition", 5,
         [set](Cpu &c) { return set(c, c.arg(4), [&](x86::Ds3dSource &s) { argVector(c, 1, s.position); }); }},
        {"SetVelocity", 5,
         [set](Cpu &c) { return set(c, c.arg(4), [&](x86::Ds3dSource &s) { argVector(c, 1, s.velocity); }); }},
    };
    locked(b);
    _sound3dBufferVtable = makeVtable("IDirectSound3DBuffer", b);

    // The listener: one, the primary buffer's.
    auto setListener = [this](uint32_t apply, const std::function<void(x86::Ds3dListener &)> &change) {
        change(_deferredListener);
        if (!(apply & 1))
            _listener = _deferredListener;
        return kOk;
    };
    auto getListener = [this](Cpu &c, const std::function<void(const x86::Ds3dListener &)> &read) {
        if (!c.arg(1))
            return kInvalidParams;
        read(_deferredListener);
        return kOk;
    };
    std::vector<Method> l = {
        {"QueryInterface", 3,
         [this](Cpu &c) {
             if (c.read32(c.arg(1)) == kIidDirectSound3DListener) {
                 c.write32(c.arg(2), c.arg(0));
                 return kOk;
             }
             say("  IDirectSound3DListener::QueryInterface(" + guid(c, c.arg(1)) + "): no");
             c.write32(c.arg(2), 0);
             return kNoInterface;
         }},
        {"AddRef", 1, [](Cpu &) { return 2u; }},
        {"Release", 1, [](Cpu &) { return 0u; }},
        // DS3DLISTENER: size, position (+4), velocity (+16), front (+28),
        // top (+40), the distance, rolloff and Doppler factors (+52).
        {"GetAllParameters", 2,
         [getListener](Cpu &c) {
             return getListener(c, [&](const x86::Ds3dListener &s) {
                 const uint32_t p = c.arg(1);
                 writeVector(c, p + 4, s.position);
                 writeVector(c, p + 16, s.velocity);
                 writeVector(c, p + 28, s.front);
                 writeVector(c, p + 40, s.top);
                 c.write32(p + 52, floatBits(s.distanceFactor));
                 c.write32(p + 56, floatBits(s.rolloffFactor));
                 c.write32(p + 60, floatBits(s.dopplerFactor));
             });
         }},
        {"GetDistanceFactor", 2,
         [getListener](Cpu &c) {
             return getListener(c,
                                [&](const x86::Ds3dListener &s) { c.write32(c.arg(1), floatBits(s.distanceFactor)); });
         }},
        {"GetDopplerFactor", 2,
         [getListener](Cpu &c) {
             return getListener(c,
                                [&](const x86::Ds3dListener &s) { c.write32(c.arg(1), floatBits(s.dopplerFactor)); });
         }},
        {"GetOrientation", 3,
         [getListener](Cpu &c) {
             return getListener(c, [&](const x86::Ds3dListener &s) {
                 writeVector(c, c.arg(1), s.front);
                 if (c.arg(2))
                     writeVector(c, c.arg(2), s.top);
             });
         }},
        {"GetPosition", 2,
         [getListener](Cpu &c) {
             return getListener(c, [&](const x86::Ds3dListener &s) { writeVector(c, c.arg(1), s.position); });
         }},
        {"GetRolloffFactor", 2,
         [getListener](Cpu &c) {
             return getListener(c,
                                [&](const x86::Ds3dListener &s) { c.write32(c.arg(1), floatBits(s.rolloffFactor)); });
         }},
        {"GetVelocity", 2,
         [getListener](Cpu &c) {
             return getListener(c, [&](const x86::Ds3dListener &s) { writeVector(c, c.arg(1), s.velocity); });
         }},
        {"SetAllParameters", 3,
         [setListener](Cpu &c) {
             if (!c.arg(1))
                 return kInvalidParams;
             return setListener(c.arg(2), [&](x86::Ds3dListener &s) {
                 const uint32_t p = c.arg(1);
                 readVector(c, p + 4, s.position);
                 readVector(c, p + 16, s.velocity);
                 readVector(c, p + 28, s.front);
                 readVector(c, p + 40, s.top);
                 s.distanceFactor = asFloat(c.read32(p + 52));
                 s.rolloffFactor = asFloat(c.read32(p + 56));
                 s.dopplerFactor = asFloat(c.read32(p + 60));
             });
         }},
        {"SetDistanceFactor", 3,
         [setListener](Cpu &c) {
             return setListener(c.arg(2), [&](x86::Ds3dListener &s) { s.distanceFactor = asFloat(c.arg(1)); });
         }},
        {"SetDopplerFactor", 3,
         [setListener](Cpu &c) {
             return setListener(c.arg(2), [&](x86::Ds3dListener &s) { s.dopplerFactor = asFloat(c.arg(1)); });
         }},
        {"SetOrientation", 8,
         [setListener](Cpu &c) {
             return setListener(c.arg(7), [&](x86::Ds3dListener &s) {
                 argVector(c, 1, s.front);
                 argVector(c, 4, s.top);
             });
         }},
        {"SetPosition", 5,
         [setListener](Cpu &c) {
             return setListener(c.arg(4), [&](x86::Ds3dListener &s) { argVector(c, 1, s.position); });
         }},
        {"SetRolloffFactor", 3,
         [setListener](Cpu &c) {
             return setListener(c.arg(2), [&](x86::Ds3dListener &s) { s.rolloffFactor = asFloat(c.arg(1)); });
         }},
        {"SetVelocity", 5,
         [setListener](Cpu &c) {
             return setListener(c.arg(4), [&](x86::Ds3dListener &s) { argVector(c, 1, s.velocity); });
         }},
        // CommitDeferredSettings: the listener's and every buffer's.
        {"CommitDeferredSettings", 1,
         [this](Cpu &) {
             _listener = _deferredListener;
             for (auto &[object, buffer] : _soundBuffers)
                 buffer.place = buffer.deferredPlace;
             return kOk;
         }},
    };
    locked(l);
    _listenerObject = makeObject("IDirectSound3DListener", l);
}

void GameHost::addDirectSound() {
    auto ok = [](Cpu &) { return kOk; };
    auto buffer = [this](Cpu &c) -> DsBuffer * {
        auto it = _soundBuffers.find(c.arg(0));
        if (it == _soundBuffers.end()) {
            c.abort("not a sound buffer");
            return nullptr;
        }
        return &it->second;
    };
    // A WAVEFORMATEX: tag, channels, rate, bytes a second, block align, bits.
    auto readFormat = [](Cpu &c, uint32_t p, DsBuffer &b) {
        if (!p)
            return;
        b.channels = c.read16(p + 2);
        b.rate = int(c.read32(p + 4));
        b.blockAlign = std::max<int>(c.read16(p + 12), 1);
        b.bits = c.read16(p + 14);
    };
    std::vector<Method> m = {
        // QueryInterface: IDirectSound3DBuffer of a buffer made with
        // DSBCAPS_CTRL3D, IDirectSound3DListener of a primary one. Nothing
        // else, IKsPropertySet (EAX's property sets) included.
        {"QueryInterface", 3,
         [this, buffer](Cpu &c) {
             DsBuffer *b = buffer(c);
             const uint32_t iid = c.read32(c.arg(1));
             c.write32(c.arg(2), 0);
             if (!b)
                 return kNoInterface;
             if (iid == kIidDirectSoundBuffer) {
                 c.write32(c.arg(2), c.arg(0));
                 return kOk;
             }
             if (iid == kIidDirectSound3DBuffer && !b->primary && (b->flags & kCtrl3d)) {
                 const uint32_t object = newObject(_sound3dBufferVtable);
                 _sound3dBuffers[object] = c.arg(0);
                 c.write32(c.arg(2), object);
                 return kOk;
             }
             if (iid == kIidDirectSound3DListener && b->primary && (b->flags & kCtrl3d)) {
                 c.write32(c.arg(2), _listenerObject);
                 return kOk;
             }
             say("  IDirectSoundBuffer::QueryInterface(" + guid(c, c.arg(1)) + "): no");
             return kNoInterface;
         }},
        {"AddRef", 1, [](Cpu &) { return 2u; }},
        // Release: the buffer goes, its memory with the last buffer sharing
        // it (DuplicateSoundBuffer).
        {"Release", 1,
         [this](Cpu &c) {
             auto it = _soundBuffers.find(c.arg(0));
             if (it != _soundBuffers.end() && !it->second.primary) {
                 if (--_soundMemoryUsers[it->second.memory] <= 0) {
                     _soundMemoryUsers.erase(it->second.memory);
                     _process->memory().free(it->second.memory);
                 }
                 std::erase_if(_sound3dBuffers, [&](const auto &p) { return p.second == c.arg(0); });
                 _soundBuffers.erase(it);
             }
             return 0u;
         }},
        {"GetCaps", 2,
         [buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c)) {
                 // DSBCAPS_PRIMARYBUFFER, or as created, in software unless
                 // asked for in hardware.
                 const uint32_t f = b->flags & ~(kLocHardware | kLocSoftware);
                 c.write32(c.arg(1) + 4, b->primary ? kPrimaryBuffer | (b->flags & kCtrl3d)
                                                    : f | (b->flags & kLocHardware ? kLocHardware : kLocSoftware));
                 c.write32(c.arg(1) + 8, b->size);
             }
             return kOk;
         }},
        {"GetCurrentPosition", 3,
         [this, buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c)) {
                 const uint32_t at = b->position(_process->now());
                 if (c.arg(1))
                     c.write32(c.arg(1), at);
                 if (c.arg(2)) // the write cursor, a little ahead
                     c.write32(c.arg(2), b->size ? (at + uint32_t(b->rate / 100 * b->blockAlign)) % b->size : 0);
             }
             return kOk;
         }},
        {"GetFormat", 4,
         [buffer](Cpu &c) {
             DsBuffer *b = buffer(c);
             if (!b)
                 return kOk;
             if (c.arg(1) && c.arg(2) >= 16) {
                 c.write16(c.arg(1), 1);
                 c.write16(c.arg(1) + 2, uint16_t(b->channels));
                 c.write32(c.arg(1) + 4, uint32_t(b->rate));
                 c.write32(c.arg(1) + 8, uint32_t(b->rate * b->blockAlign));
                 c.write16(c.arg(1) + 12, uint16_t(b->blockAlign));
                 c.write16(c.arg(1) + 14, uint16_t(b->bits));
             }
             if (c.arg(3))
                 c.write32(c.arg(3), 16);
             return kOk;
         }},
        {"GetVolume", 2,
         [buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c))
                 c.write32(c.arg(1), uint32_t(b->volume));
             return kOk;
         }},
        {"GetPan", 2,
         [buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c))
                 c.write32(c.arg(1), uint32_t(b->pan));
             return kOk;
         }},
        {"GetFrequency", 2,
         [buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c))
                 c.write32(c.arg(1), uint32_t(b->rate));
             return kOk;
         }},
        {"GetStatus", 2,
         [this, buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c)) {
                 b->position(_process->now());
                 c.write32(c.arg(1), (b->playing ? 1u : 0u) | (b->looping && b->playing ? 4u : 0u));
             }
             return kOk;
         }},
        {"Initialize", 3, ok},
        // Lock(this, offset, bytes, part1**, size1*, part2**, size2*, flags):
        // the bytes asked for, wrapping round the end as a second part.
        {"Lock", 8,
         [this, buffer](Cpu &c) {
             DsBuffer *b = buffer(c);
             if (!b || !b->size)
                 return kInvalidParams;
             uint32_t offset = c.arg(1);
             uint32_t bytes = c.arg(2);
             if (c.arg(7) & 1) // DSBLOCK_FROMWRITECURSOR
                 offset = b->position(_process->now());
             if (c.arg(7) & 2) // DSBLOCK_ENTIREBUFFER
                 bytes = b->size;
             offset %= b->size;
             bytes = std::min(bytes, b->size);
             const uint32_t first = std::min(bytes, b->size - offset);
             c.write32(c.arg(3), b->memory + offset);
             c.write32(c.arg(4), first);
             if (c.arg(5))
                 c.write32(c.arg(5), bytes > first ? b->memory : 0);
             if (c.arg(6))
                 c.write32(c.arg(6), bytes - first);
             return kOk;
         }},
        {"Play", 4,
         [this, buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c)) {
                 b->startPosition = b->position(_process->now());
                 b->startMs = _process->now();
                 b->playing = true;
                 b->outSynced = false;
                 b->looping = c.arg(3) & 1; // DSBPLAY_LOOPING
             }
             return kOk;
         }},
        {"SetCurrentPosition", 2,
         [this, buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c)) {
                 b->startPosition = b->size ? c.arg(1) % b->size : 0;
                 b->startMs = _process->now();
                 b->outSynced = false;
             }
             return kOk;
         }},
        {"SetFormat", 2,
         [this, readFormat, buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c)) {
                 readFormat(c, c.arg(1), *b);
                 say("  SetFormat: " + std::to_string(b->rate) + " Hz, " + std::to_string(b->channels) + " channels, " +
                     std::to_string(b->bits) + " bits" + (b->primary ? " (primary)" : ""));
             }
             return kOk;
         }},
        {"SetVolume", 2,
         [buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c))
                 b->volume = int32_t(c.arg(1));
             return kOk;
         }},
        {"SetPan", 2,
         [buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c))
                 b->pan = int32_t(c.arg(1));
             return kOk;
         }},
        {"SetFrequency", 2,
         [this, buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c)) {
                 b->startPosition = b->position(_process->now());
                 b->startMs = _process->now();
                 if (c.arg(1))
                     b->rate = int(c.arg(1));
             }
             return kOk;
         }},
        {"Stop", 1,
         [this, buffer](Cpu &c) {
             if (DsBuffer *b = buffer(c)) {
                 b->startPosition = b->position(_process->now());
                 b->playing = false;
             }
             return kOk;
         }},
        // Unlock(this, part1, size1, part2, size2): what was written, marked
        // as new.
        {"Unlock", 5,
         [buffer](Cpu &c) {
             DsBuffer *b = buffer(c);
             if (!b || !b->size)
                 return kOk;
             b->fresh.resize((b->size + 255) / 256);
             for (int part = 0; part < 2; ++part) {
                 const uint32_t at = c.arg(1 + 2 * part);
                 const uint32_t bytes = c.arg(2 + 2 * part);
                 if (!at || !bytes || at < b->memory || at - b->memory >= b->size)
                     continue;
                 const uint32_t from = at - b->memory;
                 const uint32_t to = std::min(from + bytes, b->size);
                 for (uint32_t block = from / 256; block < (to + 255) / 256; ++block)
                     b->fresh[block] = 1;
                 b->written = true;
                 b->bytesWritten += to - from;
             }
             return kOk;
         }},
        {"Restore", 1, ok},
    };
    // The audio thread reads the buffers and the listener too (mixSound).
    auto locked = [this](std::vector<Method> &methods) {
        for (Method &method : methods)
            if (method.fn)
                method.fn = [this, fn = std::move(method.fn)](Cpu &c) {
                    std::lock_guard<std::mutex> lock(_soundMutex);
                    return fn(c);
                };
    };
    locked(m);
    _soundBufferVtable = makeVtable("IDirectSoundBuffer", m);
    addDirectSound3D(locked);

    std::vector<Method> ds = {
        {"QueryInterface", 3, [](Cpu &) { return kNoInterface; }},
        {"AddRef", 1, [](Cpu &) { return 2u; }},
        {"Release", 1, [](Cpu &) { return 0u; }},
        // CreateSoundBuffer(this, desc*, buffer**, outer): DSBUFFERDESC's
        // flags (+4; DSBCAPS_PRIMARYBUFFER 1), size (+8) and format (+16).
        {"CreateSoundBuffer", 4,
         [this, readFormat](Cpu &c) {
             const uint32_t desc = c.arg(1);
             DsBuffer b;
             b.flags = c.read32(desc + 4);
             b.primary = b.flags & kPrimaryBuffer;
             b.size = b.primary ? 22050 * 4 / 4 : c.read32(desc + 8);
             readFormat(c, c.read32(desc + 16), b);
             say("  CreateSoundBuffer: " + std::string(b.primary ? "primary" : "secondary") + ", " +
                 std::to_string(b.size) + " bytes, " + std::to_string(b.rate) + " Hz, " + std::to_string(b.channels) +
                 " channels, " + std::to_string(b.bits) + " bits, flags " + std::to_string(c.read32(desc + 4)));
             b.memory = _process->memory().alloc(std::max(b.size, 16u));
             if (!b.memory)
                 return 0x8007000eu; // E_OUTOFMEMORY
             const uint32_t object = newObject(_soundBufferVtable);
             std::lock_guard<std::mutex> lock(_soundMutex);
             ++_soundMemoryUsers[b.memory];
             _soundBuffers[object] = b;
             c.write32(c.arg(2), object);
             return kOk;
         }},
        // GetCaps: a sound card that does 8 and 16 bits, mono and stereo, at
        // any rate, with "hardware" buffers, 3D ones too (from +0x14: all,
        // static and streaming, the most and those free; from +0x2c the 3D
        // ones likewise). eacsnd.dll gives the game 3D sound only if the
        // most 3D buffers (+0x2c) isn't 0.
        {"GetCaps", 2,
         [this](Cpu &c) {
             const uint32_t p = c.arg(1);
             const uint32_t size = c.read32(p);
             for (uint32_t o = 4; o < size && o < 96; o += 4)
                 c.write32(p + o, 0);
             c.write32(p + 4, 0x1 | 0x2 | 0x4 | 0x8 | 0x10);
             c.write32(p + 8, 100);
             c.write32(p + 12, 100000);
             uint32_t used = 0;
             uint32_t used3d = 0;
             {
                 std::lock_guard<std::mutex> lock(_soundMutex);
                 for (const auto &[object, b] : _soundBuffers)
                     if (!b.primary && (b.flags & kLocHardware)) {
                         ++used;
                         used3d += (b.flags & kCtrl3d) ? 1 : 0;
                     }
             }
             const uint32_t free = kHardwareBuffers - std::min(used, kHardwareBuffers);
             const uint32_t free3d = kHardwareBuffers - std::min(used3d, kHardwareBuffers);
             const uint32_t counts[12] = {kHardwareBuffers, kHardwareBuffers, kHardwareBuffers, free,   free,   free,
                                          kHardwareBuffers, kHardwareBuffers, kHardwareBuffers, free3d, free3d, free3d};
             for (uint32_t i = 0; i < 12 && 0x14 + 4 * i < size; ++i)
                 c.write32(p + 0x14 + 4 * i, counts[i]);
             return kOk;
         }},
        // DuplicateSoundBuffer(this, original, duplicate**): a buffer of its
        // own sharing the original's memory, as it is set but stopped at
        // the start.
        {"DuplicateSoundBuffer", 3,
         [this](Cpu &c) {
             std::lock_guard<std::mutex> lock(_soundMutex);
             auto it = _soundBuffers.find(c.arg(1));
             if (it == _soundBuffers.end() || it->second.primary || !c.arg(2))
                 return kInvalidParams;
             DsBuffer d;
             const DsBuffer &o = it->second;
             d.memory = o.memory;
             d.size = o.size;
             d.rate = o.rate;
             d.blockAlign = o.blockAlign;
             d.channels = o.channels;
             d.bits = o.bits;
             d.volume = o.volume;
             d.pan = o.pan;
             d.flags = o.flags;
             d.place = o.place;
             d.deferredPlace = o.deferredPlace;
             d.startMs = _process->now();
             const uint32_t object = newObject(_soundBufferVtable);
             ++_soundMemoryUsers[d.memory];
             _soundBuffers[object] = d;
             c.write32(c.arg(2), object);
             return kOk;
         }},
        {"SetCooperativeLevel", 3, ok},
        {"Compact", 1, ok},
        {"GetSpeakerConfig", 2,
         [](Cpu &c) {
             c.write32(c.arg(1), 4); // DSSPEAKER_STEREO
             return kOk;
         }},
        {"SetSpeakerConfig", 2, ok},
        {"Initialize", 2, ok},
    };
    const uint32_t sound = makeObject("IDirectSound", ds);
    provide("DSOUND.dll", "DirectSoundCreate", 3, [sound](Cpu &c) {
        c.write32(c.arg(1), sound);
        return kOk;
    });
}

} // namespace reluva::nfs
