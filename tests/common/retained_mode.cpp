// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D Retained Mode as a program calls it (docs/common/x86/d3drm.md),
// past what common.unit.windows's case builds a scene with.
//
//   reluva-tests common.unit.retained_mode

#include "emulation/x86/directx/d3drm.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/media_libraries.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

using namespace reluva;

namespace {

uint32_t bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

bool near(float a, float b) {
    return std::fabs(a - b) < 1e-3f;
}

using Vector = std::array<float, 3>;

bool near(const Vector &a, const Vector &b) {
    return near(a[0], b[0]) && near(a[1], b[1]) && near(a[2], b[2]);
}

constexpr uint32_t kGreen = 0x07e0; // in a 16-bit display's pixels
constexpr uint32_t kRed = 0xf800;

// A 64x48 display, a Retained Mode device on a surface of it, and a scene
// seen from a camera at its origin.
struct Scene : test::ComProgram {
    x86::MediaLibraries media{process, x86::MediaLibraries::Machine{}};
    uint32_t out = memory(16);
    uint32_t dd = 0;
    uint32_t surface = 0;
    uint32_t rm = 0;
    uint32_t device = 0;
    uint32_t scene = 0;
    uint32_t camera = 0;
    uint32_t viewport = 0;

    Scene() {
        x86::DirectX &dx = media.directX();
        dx.drawThreads = x86::DirectX::DrawThreads::kOne;
        dx.modes = {{64, 48, 16}};
        function("DDRAW.dll", "DirectDrawCreate", {0, out, 0});
        dd = cpu.read32(out);
        CHECK(call(dd, "SetCooperativeLevel", {0, 0x11}) == 0);
        CHECK(call(dd, "SetDisplayMode", {64, 48, 16}) == 0);
        surface = plain(64, 48, 0x40 | 0x2000);
        function("d3drm.dll", "Direct3DRMCreate", {out});
        CHECK(call(cpu.read32(out), "QueryInterface", {guid("{4516ecc8-8f20-11d0-9b6d-0000c0781bc3}"), out}) == 0);
        rm = cpu.read32(out);
        device = make(rm, "CreateDeviceFromSurface", {0, dd, surface});
        scene = make(rm, "CreateFrame", {0});
        camera = make(rm, "CreateFrame", {scene});
        viewport = make(rm, "CreateViewport", {device, camera, 0, 0, 64, 48});
    }

    uint32_t function(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    float floatFunction(const char *name, const std::vector<uint32_t> &args) {
        cpu.fpu.top = 0;
        function("d3drm.dll", name, args);
        return float(cpu.fpuPop());
    }
    // What a method, whose last argument is where, puts there.
    uint32_t make(uint32_t pointer, const std::string &name, std::vector<uint32_t> args) {
        cpu.write32(out, 0);
        args.push_back(out);
        CHECK(call(pointer, name, args) == 0);
        return cpu.read32(out);
    }
    uint32_t plain(uint32_t width, uint32_t height, uint32_t caps) {
        const uint32_t desc = memory(108);
        cpu.write32(desc, 108);
        cpu.write32(desc + 4, 0x7);
        cpu.write32(desc + 8, height);
        cpu.write32(desc + 12, width);
        cpu.write32(desc + 104, caps);
        CHECK(call(dd, "CreateSurface", {desc, out, 0}) == 0);
        return cpu.read32(out);
    }
    // A surface's pixels, as they are or as `change` leaves them.
    uint32_t pixel(int x, int y) { return pixelOf(surface, x, y); }
    uint32_t pixelOf(uint32_t of, int x, int y, int set = -1) {
        const uint32_t desc = memory(108);
        cpu.write32(desc, 108);
        CHECK(call(of, "Lock", {0, desc, 1, 0}) == 0);
        const uint32_t at = cpu.read32(desc + 36) + uint32_t(y) * cpu.read32(desc + 16) + uint32_t(x) * 2;
        if (set >= 0)
            cpu.write16(at, uint16_t(set));
        const uint32_t v = cpu.read16(at);
        CHECK(call(of, "Unlock", {0}) == 0);
        return v;
    }
    void draw() {
        CHECK(call(viewport, "Clear", {}) == 0);
        CHECK(call(viewport, "Render", {scene}) == 0);
    }

    float value(uint32_t p) const {
        float f;
        const uint32_t v = cpu.read32(p);
        std::memcpy(&f, &v, 4);
        return f;
    }
    Vector vector(uint32_t p) const { return {value(p), value(p + 4), value(p + 8)}; }
    uint32_t floats(const std::vector<float> &values) {
        const uint32_t p = memory(uint32_t(4 * values.size()));
        for (size_t i = 0; i < values.size(); ++i)
            cpu.write32(p + uint32_t(4 * i), bits(values[i]));
        return p;
    }
    uint32_t words(const std::vector<uint32_t> &values) {
        const uint32_t p = memory(uint32_t(4 * values.size()));
        for (size_t i = 0; i < values.size(); ++i)
            cpu.write32(p + uint32_t(4 * i), values[i]);
        return p;
    }
    uint32_t text(const std::string &s) {
        const uint32_t p = memory(uint32_t(s.size() + 1));
        cpu.writeString(p, s, uint32_t(s.size() + 1));
        return p;
    }
    // A function of the program's, as Retained Mode's callbacks are: its
    // caller takes its arguments off.
    uint32_t callback(const std::function<uint32_t(x86::Cpu &)> &fn) {
        return cpu.addNative("the program's", [fn](x86::Cpu &c) {
            c.reg[x86::Cpu::EAX] = fn(c);
            return 0u;
        });
    }

    uint32_t frameAt(uint32_t parent, float x, float y, float z) {
        const uint32_t f = make(rm, "CreateFrame", {parent});
        CHECK(call(f, "SetPosition", {parent, bits(x), bits(y), bits(z)}) == 0);
        return f;
    }
    Vector position(uint32_t frame, uint32_t reference) {
        CHECK(call(frame, "GetPosition", {reference, out}) == 0);
        return vector(out);
    }
    Vector facing(uint32_t frame) {
        CHECK(call(frame, "GetOrientation", {scene, out, 0}) == 0);
        return vector(out);
    }
    // A square 2 across, unlit, facing back down z, as a mesh.
    uint32_t square(uint32_t color) {
        const uint32_t mesh = make(rm, "CreateMesh", {});
        CHECK(call(mesh, "AddGroup", {4, 1, 4, words({3, 2, 1, 0}), out}) == 0);
        const uint32_t corners = memory(4 * 36);
        const float xy[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        for (uint32_t i = 0; i < 4; ++i) {
            cpu.write32(corners + 36 * i, bits(xy[i][0]));
            cpu.write32(corners + 36 * i + 4, bits(xy[i][1]));
            cpu.write32(corners + 36 * i + 20, bits(-1)); // its normal
            cpu.write32(corners + 36 * i + 24, bits(xy[i][0] > 0 ? 1 : 0));
            cpu.write32(corners + 36 * i + 28, bits(xy[i][1] > 0 ? 0 : 1));
        }
        CHECK(call(mesh, "SetVertices", {0, 0, 4, corners}) == 0);
        CHECK(call(mesh, "SetGroupColor", {0, color}) == 0);
        CHECK(call(mesh, "SetGroupQuality", {0, 0x80}) == 0);
        return mesh;
    }
};

// Frames moved by their velocities and rotations, and the callbacks as they
// are: a frame's own, its children's, then its own set to come after.
void testMotion() {
    Scene s;
    const uint32_t mover = s.frameAt(s.scene, 0, 0, 5);
    const uint32_t child = s.frameAt(mover, 1, 0, 0);
    CHECK(s.call(mover, "SetVelocity", {s.scene, bits(1), 0, 0, 0}) == 0);
    CHECK(s.call(mover, "SetRotation", {s.scene, 0, bits(1), 0, bits(1.5707964f)}) == 0);
    std::string order;
    auto say = [&](char name) {
        return s.callback([&, name](x86::Cpu &c) {
            CHECK(c.arg(1) == 7 && c.arg(2) == bits(1));
            order += name;
            return 0u;
        });
    };
    CHECK(s.call(mover, "AddMoveCallback2", {say('z'), 7, 1}) == 0);
    CHECK(s.call(mover, "AddMoveCallback", {say('a'), 7}) == 0);
    CHECK(s.call(child, "AddMoveCallback", {say('b'), 7}) == 0);
    const uint32_t dropped = say('x');
    CHECK(s.call(child, "AddMoveCallback", {dropped, 7}) == 0);
    CHECK(s.call(child, "DeleteMoveCallback", {dropped, 7}) == 0);
    CHECK(s.call(s.scene, "Move", {bits(1)}) == 0);
    CHECK(order == "abz");
    CHECK(near(s.position(mover, s.scene), {1, 0, 5})); // turned where it is
    CHECK(near(s.position(child, s.scene), {1, 0, 4})); // +x turned a quarter about y is -z
    CHECK(s.call(mover, "GetVelocity", {s.scene, s.out, 0}) == 0 && near(s.vector(s.out), {1, 0, 0}));
    CHECK(s.call(mover, "GetRotation", {s.scene, s.out, s.out + 12}) == 0);
    CHECK(near(s.vector(s.out), {0, 1, 0}) && near(s.value(s.out + 12), 1.5707964f));
}

// Tick moves every scene, draws the viewports and tells of it.
void testTick() {
    Scene s;
    const uint32_t mover = s.frameAt(s.scene, 30, 0, 5);
    CHECK(s.call(mover, "AddVisual", {s.square(0xff00ff00)}) == 0);
    CHECK(s.call(mover, "SetVelocity", {s.scene, bits(-15), 0, 0, 0}) == 0);
    int updates = 0;
    const uint32_t told = s.callback([&](x86::Cpu &c) {
        CHECK(c.arg(1) == 9 && c.arg(2) == 1 && c.read32(c.arg(3) + 8) == 64 && c.read32(c.arg(3) + 12) == 48);
        ++updates;
        return 0u;
    });
    CHECK(s.call(s.device, "AddUpdateCallback", {told, 9}) == 0);
    CHECK(s.call(s.rm, "Tick", {bits(2)}) == 0);
    CHECK(updates == 1 && s.pixel(32, 24) == kGreen && s.pixel(0, 0) == 0);
    CHECK(s.call(s.device, "GetTrianglesDrawn", {}) == 2);
    const uint32_t views = s.make(s.device, "GetViewports", {});
    CHECK(s.call(views, "GetSize", {}) == 1 && s.make(views, "GetElement", {0}) == s.viewport);
    const uint32_t devices = s.make(s.rm, "GetDevices", {});
    CHECK(s.call(devices, "GetSize", {}) == 1);
}

// LookAt always faces the target, turned about the axes its constraint leaves.
void testLookAt() {
    Scene s;
    const uint32_t target = s.frameAt(s.scene, 3, 4, 5);
    const uint32_t looker = s.frameAt(s.scene, 0, 0, 0);
    const float length = std::sqrt(50.0f);
    for (uint32_t constraint = 0; constraint < 3; ++constraint) {
        CHECK(s.call(looker, "LookAt", {target, s.scene, constraint}) == 0);
        CHECK(near(s.facing(looker), {3 / length, 4 / length, 5 / length}));
        const uint32_t m = s.memory(64);
        CHECK(s.call(looker, "GetTransform", {m}) == 0);
        if (constraint == 0)
            CHECK(near(s.value(m + 4), 0)); // its x level
        else
            CHECK(near(s.value(m + (constraint == 1 ? 8 : 24)), 0)); // its x, or its y, square to z
    }
}

// Axes: a frame whose front is -z is turned, and a camera with them looks,
// that way.
void testAxes() {
    Scene s;
    CHECK(s.call(s.scene, "GetInheritAxes", {}) == 1);
    CHECK(s.call(s.scene, "SetAxes", {0, 0, bits(-1), 0, bits(1), 0}) == 0);
    CHECK(s.call(s.camera, "GetAxes", {s.out, 0}) == 0 && near(s.vector(s.out), {0, 0, -1}));
    CHECK(near(s.facing(s.camera), {0, 0, -1}));
    CHECK(s.call(s.viewport, "SetProjection", {2}) == 0); // right-handed: x still to the right
    const uint32_t holder = s.frameAt(s.scene, 1.2f, 0, -5);
    const uint32_t square = s.square(0xff00ff00);
    // Its back is towards a camera on this side of it.
    CHECK(s.call(square, "AddGroup", {4, 1, 4, s.words({0, 1, 2, 3}), s.out}) == 0);
    CHECK(s.call(holder, "AddVisual", {square}) == 0);
    s.draw();
    CHECK(s.pixel(45, 24) == kGreen && s.pixel(18, 24) == 0);
}

// Boxes: a frame with one is drawn only while it's in view.
void testBoxes() {
    Scene s;
    const uint32_t holder = s.frameAt(s.scene, 0, 0, 5);
    const uint32_t inner = s.frameAt(holder, 0, 0, 1);
    CHECK(s.call(inner, "AddVisual", {s.square(0xff00ff00)}) == 0);
    const uint32_t box = s.memory(24);
    CHECK(s.call(holder, "GetHierarchyBox", {box}) == 0);
    CHECK(near(s.vector(box), {-1, -1, 1}) && near(s.vector(box + 12), {1, 1, 1}));
    CHECK(s.call(holder, "GetBox", {box}) == 0x88760324u); // D3DRMERR_BOXNOTSET
    CHECK(s.call(holder, "SetBoxEnable", {1}) == 0x88760324u);
    CHECK(s.call(holder, "SetBox", {s.floats({1, 0, 0, -1, 0, 0})}) == 0x88760316u); // D3DRMERR_BADVALUE
    auto drawnWith = [&](const std::vector<float> &b) {
        CHECK(s.call(holder, "SetBox", {s.floats(b)}) == 0 && s.call(holder, "SetBoxEnable", {1}) == 0);
        s.draw();
        return s.pixel(32, 24) == kGreen;
    };
    CHECK(drawnWith({-1, -1, 0, 1, 1, 2}));
    CHECK(!drawnWith({99, 99, 0, 100, 100, 2}));
    CHECK(!drawnWith({0, 0, 0, 0, 0, 0}));
}

// A ray across two squares: the nearer first, where it meets each, and
// their boxes alone.
void testRayPick() {
    Scene s;
    const uint32_t far = s.frameAt(s.scene, 0, 0, 8);
    const uint32_t closer = s.frameAt(s.scene, 0, 0, 5);
    const uint32_t squares[2] = {s.square(0xff112233), s.square(0xff00ff00)};
    CHECK(s.call(far, "AddVisual", {squares[0]}) == 0 && s.call(closer, "AddVisual", {squares[1]}) == 0);
    const uint32_t ray = s.floats({0, 0, 2, 0.5f, 0.5f, 0}); // its direction, then its position
    uint32_t picked = 0;
    auto cast = [&](uint32_t flags) {
        CHECK(s.call(s.scene, "RayPick", {0, ray, flags, s.out}) == 0);
        picked = s.cpu.read32(s.out);
        return s.call(picked, "GetSize", {});
    };
    CHECK(cast(4 | 0x10) == 2);
    const uint32_t frames = s.memory(4);
    const uint32_t desc = s.memory(44);
    CHECK(s.call(picked, "GetPick", {0, s.out, frames, desc}) == 0 && s.cpu.read32(s.out) == squares[1]);
    CHECK(near(s.vector(desc + 8), {0.5f, 0.5f, 5}) && near(s.value(desc + 20), 0.75f));
    CHECK(near(s.vector(desc + 28), {0, 0, -1}) && s.cpu.read32(desc + 40) == 0xff00ff00u);
    CHECK(s.call(s.cpu.read32(frames), "GetSize", {}) == 2);
    CHECK(s.call(picked, "GetPick", {1, s.out, 0, desc}) == 0 && s.cpu.read32(s.out) == squares[0]);
    CHECK(cast(1) == 2 && cast(2) == 1);
}

// Objects found by name and listed, made by class, and those told of as
// they go.
void testObjects() {
    Scene s;
    const uint32_t named = s.make(s.rm, "CreateMaterial", {0});
    CHECK(s.call(named, "SetName", {s.text("shiny")}) == 0);
    const uint32_t found = s.make(s.rm, "GetNamedObject", {s.text("shiny")});
    CHECK(found == named);
    CHECK(s.make(s.rm, "GetNamedObject", {s.text("dull")}) == 0);
    int listed = 0;
    const uint32_t list = s.callback([&](x86::Cpu &c) {
        ++listed;
        s.call(c.arg(0), "Release", {});
        return 0u;
    });
    CHECK(s.call(s.rm, "EnumerateObjects", {list, 0}) == 0 && listed == 5); // the device to the material
    CHECK(s.call(s.rm, "CreateObject",
                 {s.guid("{4fa35690-623f-11cf-ac4a-0000c03825a1}"), 0, s.guid("{eb16cb03-d271-11ce-ac48-0000c03825a1}"),
                  s.out}) == 0);
    const uint32_t frame = s.cpu.read32(s.out);
    // Told while it's still there to ask of, whoever let it go last.
    uint32_t data = 0;
    const uint32_t gone = s.callback([&](x86::Cpu &c) {
        CHECK(c.arg(1) == 3);
        data = s.call(c.arg(0), "GetAppData", {});
        return 0u;
    });
    CHECK(s.call(frame, "SetAppData", {41}) == 0 && s.call(frame, "AddDestroyCallback", {gone, 3}) == 0);
    CHECK(s.call(s.scene, "AddChild", {frame}) == 0);
    s.call(frame, "Release", {});
    CHECK(data == 0);
    const uint32_t children = s.make(s.scene, "GetChildren", {});
    const uint32_t child = s.make(children, "GetElement", {1});
    s.call(children, "Release", {});
    CHECK(s.call(s.scene, "DeleteChild", {child}) == 0 && data == 0);
    s.call(child, "Release", {});
    CHECK(data == 41);
}

// The scene's picture and depths behind what's drawn.
void testBackground() {
    Scene s;
    CHECK(s.call(s.scene, "SetSceneFogParams", {bits(1), bits(2), bits(3)}) == 0);
    CHECK(s.call(s.scene, "GetSceneFogParams", {s.out, s.out + 4, s.out + 8}) == 0);
    CHECK(near(s.vector(s.out), {1, 2, 3}));
    const uint32_t picture = s.plain(2, 1, 0x40);
    s.pixelOf(picture, 0, 0, int(kRed));
    s.pixelOf(picture, 1, 0, int(kGreen));
    const uint32_t texture = s.make(s.rm, "CreateTextureFromSurface", {picture});
    CHECK(s.call(s.scene, "SetSceneBackgroundImage", {texture}) == 0);
    s.draw();
    CHECK(s.pixel(5, 5) == kRed && s.pixel(60, 40) == kGreen);
    CHECK(s.call(s.scene, "SetSceneBackgroundDepth", {picture}) == 0);
    CHECK(s.make(s.scene, "GetSceneBackgroundDepth", {}) == picture);
}

// A device of its own on a clipper's window, whose picture Update shows;
// and Direct3D's viewport for one of Retained Mode's.
void testDevices() {
    Scene s;
    CHECK(s.call(s.device, "GetQuality", {}) == 0x88); // D3DRMRENDER_FLAT
    CHECK(s.call(s.rm, "CreateDevice", {64, 48, s.out}) != 0);
    CHECK(s.call(s.dd, "CreateClipper", {0, s.out, 0}) == 0);
    const uint32_t clipper = s.cpu.read32(s.out);
    CHECK(s.call(clipper, "SetHWnd", {0, 77}) == 0);
    const uint32_t windowed = s.make(s.rm, "CreateDeviceFromClipper", {clipper, 0, 32, 24});
    CHECK(s.call(windowed, "GetWidth", {}) == 32 && s.call(windowed, "GetHeight", {}) == 24);
    const uint32_t view = s.make(s.rm, "CreateViewport", {windowed, s.camera, 0, 0, 32, 24});
    CHECK(s.call(s.scene, "SetSceneBackgroundRGB", {bits(1), 0, 0}) == 0);
    CHECK(s.call(view, "Clear", {}) == 0);
    int shown = 0;
    s.media.directX().presented = [&](const x86::DirectX::Frame &f) {
        CHECK(f.width == 32 && f.height == 24 && (f.pixels[40] & 0xffffff) == 0xff0000u);
        ++shown;
    };
    CHECK(s.call(windowed, "Update", {}) == 0 && shown == 1);
    CHECK(s.interfaceOf(s.make(view, "GetDirect3DViewport", {})) == "IDirect3DViewport");
    CHECK(s.interfaceOf(s.make(windowed, "GetDirect3DDevice", {})) == "IDirect3DDevice");
    CHECK(s.interfaceOf(s.make(windowed, "GetDirect3DDevice2", {})) == "IDirect3DDevice2");
}

// d3drm.dll's own functions: colours, vectors, quaternions.
void testFunctions() {
    Scene s;
    const char *const dll = "d3drm.dll";
    CHECK(s.function(dll, "D3DRMCreateColorRGB", {bits(1), bits(0.5f), 0}) == 0xffff8000u);
    CHECK(near(s.floatFunction("D3DRMColorGetGreen", {0xffff3300u}), 0.2f));
    const uint32_t a = s.floats({1, 2, 3});
    const uint32_t b = s.floats({0, 1, 0});
    CHECK(s.function(dll, "D3DRMVectorSubtract", {s.out, a, b}) == s.out && near(s.vector(s.out), {1, 1, 3}));
    s.function(dll, "D3DRMVectorCrossProduct", {s.out, a, b});
    CHECK(near(s.vector(s.out), {-3, 0, 1}));
    CHECK(near(s.floatFunction("D3DRMVectorDotProduct", {a, b}), 2));
    CHECK(near(s.floatFunction("D3DRMVectorModulus", {a}), std::sqrt(14.0f)));
    s.function(dll, "D3DRMVectorReflect", {s.out, a, b});
    CHECK(near(s.vector(s.out), {1, -2, 3}));
    s.function(dll, "D3DRMVectorRotate", {s.out, s.floats({4, 0, 0}), b, bits(1.5707964f)});
    CHECK(near(s.vector(s.out), {0, 0, -1}));
    s.function(dll, "D3DRMVectorRandom", {s.out});
    CHECK(near(s.floatFunction("D3DRMVectorModulus", {s.out}), 1));

    // Half a quarter turn twice is a quarter; the middle of a quarter, half of one.
    const uint32_t q = s.memory(16);
    const uint32_t none = s.memory(16);
    const uint32_t half = s.memory(16);
    s.function(dll, "D3DRMQuaternionFromRotation", {q, b, bits(0.7853982f)});
    s.function(dll, "D3DRMQuaternionMultiply", {s.out, q, q});
    const uint32_t m = s.memory(64);
    s.function(dll, "D3DRMMatrixFromQuaternion", {m, s.out});
    CHECK(near(s.vector(m), {0, 0, -1}) && near(s.vector(m + 32), {1, 0, 0}));
    s.function(dll, "D3DRMQuaternionFromRotation", {none, b, 0});
    s.function(dll, "D3DRMQuaternionFromRotation", {half, b, bits(1.5707964f)});
    s.function(dll, "D3DRMQuaternionSlerp", {s.out, none, half, bits(0.5f)});
    CHECK(near(s.value(s.out), s.value(q)) && near(s.vector(s.out + 4), s.vector(q + 4)));
    const float quarter = std::sqrt(0.5f);
    s.function(dll, "D3DRMQuaternionFromMatrix", {s.out, m});
    CHECK(near(s.value(s.out), quarter) && near(s.vector(s.out + 4), {0, quarter, 0}));
    // The same turn given to a frame.
    CHECK(s.call(s.camera, "SetQuaternion", {s.scene, s.out}) == 0 && near(s.facing(s.camera), {1, 0, 0}));
}

test::Case plain(const char *name, void (*fn)()) {
    return {name, [fn](const std::filesystem::path &) { fn(); }};
}

const test::Suite kSuite("common.unit.retained_mode",
                         {plain("motion", testMotion), plain("tick", testTick), plain("look at", testLookAt),
                          plain("axes", testAxes), plain("boxes", testBoxes), plain("ray pick", testRayPick),
                          plain("objects", testObjects), plain("background", testBackground),
                          plain("devices", testDevices), plain("functions", testFunctions)});

} // namespace
