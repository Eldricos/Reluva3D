// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D Retained Mode as a program calls it (docs/common/x86/d3drm.md),
// past what common.unit.windows's case builds a scene with.
//
//   reluva-tests common.unit.retained_mode

#include "common/maths.h"
#include "emulation/x86/directx/d3drm.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/media_libraries.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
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

void put(std::vector<uint8_t> &to, uint32_t value, int size) {
    for (int i = 0; i < size; ++i)
        to.push_back(uint8_t(value >> (8 * i)));
}

// A bitmap 2 across of 8-bit pixels: a red row over a green one. Its rows
// are stored the lower first.
std::vector<uint8_t> dibOf() {
    std::vector<uint8_t> dib;
    for (uint32_t v : {40u, 2u, 2u})
        put(dib, v, 4);
    put(dib, 1, 2); // planes
    put(dib, 8, 2); // bits
    for (uint32_t v : {0u, 8u, 0u, 0u, 3u, 3u})
        put(dib, v, 4);
    for (uint32_t color : {0u, 0xff0000u, 0x00ff00u}) // blue lowest
        put(dib, color, 4);
    put(dib, 0x0202, 4); // the lower row, green, padded to 4 bytes
    put(dib, 0x0101, 4);
    return dib;
}

std::vector<uint8_t> bmpOf() {
    std::vector<uint8_t> file{'B', 'M'};
    const std::vector<uint8_t> dib = dibOf();
    for (uint32_t v : {uint32_t(dib.size()) + 14, 0u, 14u + 40 + 12})
        put(file, v, 4);
    file.insert(file.end(), dib.begin(), dib.end());
    return file;
}

// A DLL of one resource, named by numbers.
std::vector<uint8_t> dllOf(uint32_t type, uint32_t name, const std::vector<uint8_t> &data) {
    std::vector<uint8_t> f(0x260 + data.size(), 0);
    auto put32 = [&](size_t at, uint32_t v) { std::memcpy(&f[at], &v, 4); };
    const auto size = uint32_t(0x60 + data.size());
    put32(0, 0x5a4d);
    put32(0x3c, 0x80);
    put32(0x80, 0x00004550);
    put32(0x84, 0x1014c);             // i386, one section
    put32(0x94, 224);                 // the optional header's size
    put32(0x98, 0x10b);               // PE32
    put32(0x98 + 32, 0x1000);         // section alignment
    put32(0x98 + 36, 0x200);          // file alignment
    put32(0x98 + 56, 0x2000);         // image size
    put32(0x98 + 60, 0x200);          // headers' size
    put32(0x98 + 92, 16);             // data directories
    put32(0x98 + 96 + 2 * 8, 0x1000); // the resource directory
    put32(0x98 + 96 + 2 * 8 + 4, size);
    const size_t section = 0x98 + 224;
    std::memcpy(&f[section], ".rsrc", 5);
    put32(section + 8, size);
    put32(section + 12, 0x1000);
    put32(section + 16, size);
    put32(section + 20, 0x200);
    // Type, name, language, each a directory of one entry; then the data's.
    const uint32_t keys[3] = {type, name, 1033};
    for (uint32_t i = 0; i < 3; ++i) {
        put32(0x200 + 0x18 * i + 12, 1u << 16);
        put32(0x200 + 0x18 * i + 16, keys[i]);
        put32(0x200 + 0x18 * i + 20, i < 2 ? 0x80000000 | 0x18 * (i + 1) : 0x48);
    }
    put32(0x248, 0x1060);
    put32(0x24c, uint32_t(data.size()));
    std::copy(data.begin(), data.end(), f.begin() + 0x260);
    return f;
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

    // A file of the program's, in its current folder or one below.
    void file(const std::filesystem::path &folder, const std::string &name, const std::vector<uint8_t> &bytes) {
        std::filesystem::create_directories((folder / name).parent_path());
        std::ofstream(folder / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        process.setProgram("Prog.exe", "C:\\Game\\");
        process.setCurrentFolder("C:\\Game");
        process.mapPath = [folder](const std::string &path, bool) -> std::optional<std::filesystem::path> {
            if (path.rfind("C:\\Game\\", 0) != 0)
                return std::nullopt;
            std::string below = path.substr(8);
            std::replace(below.begin(), below.end(), '\\', '/');
            return folder / below;
        };
    }
    // A DLL of one resource; its handle.
    uint32_t loadDll(const std::string &name, const std::vector<uint8_t> &bytes) {
        const x86::Win32Process::Module *module = nullptr;
        CHECK(!process.load(name, bytes, module) && module);
        return module ? module->base : 0;
    }
    uint32_t value32(uint32_t p) const { return cpu.read32(p); }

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

// A texture's picture, seen on a square: its upper and lower halves.
struct Halves {
    uint32_t upper;
    uint32_t lower;
    bool operator==(const Halves &) const = default;
};

Halves seen(Scene &s, uint32_t square, uint32_t texture) {
    CHECK(s.call(square, "SetGroupTexture", {0, texture}) == 0);
    s.draw();
    return {s.pixel(32, 20), s.pixel(32, 28)};
}

// Textures from a picture in memory, used where it is; from files, found by
// the search path, the first interface's upside down; and from resources.
void testTextures(const std::filesystem::path &tmp) {
    Scene s;
    const uint32_t square = s.square(0xffffffff);
    CHECK(s.call(s.frameAt(s.scene, 0, 0, 5), "AddVisual", {square}) == 0);
    const Halves upright{kRed, kGreen};
    const Halves inverted{kGreen, kRed};

    const uint32_t colors = s.words({0, 0x0000ff, 0x00ff00}); // red lowest
    const uint32_t pixels = s.words({0x0101, 0x0202});
    const uint32_t image = s.words({2, 2, 1, 1, 8, 0, 4, pixels, 0, 0xff, 0xff, 0xff, 0, 3, colors});
    const uint32_t texture = s.make(s.rm, "CreateTexture", {image});
    CHECK(s.interfaceOf(texture) == "IDirect3DRMTexture2" && s.call(texture, "GetImage", {}) == image);
    CHECK(seen(s, square, texture) == upright);
    s.cpu.write32(pixels, 0x0202);
    s.cpu.write32(pixels + 4, 0x0101);
    CHECK(s.call(texture, "Changed", {1, 0}) == 0 && seen(s, square, texture) == inverted);
    s.cpu.write32(colors + 4, 0x00ff00);
    CHECK(s.call(texture, "Changed", {0, 1}) == 0 && (seen(s, square, texture) == Halves{kGreen, kGreen}));
    s.cpu.write32(image + 16, 5); // no such depth
    CHECK(s.call(s.rm, "CreateTexture", {image, s.out}) == 0x88760316u);

    s.file(tmp, "PICTURES/WALL.BMP", bmpOf());
    const std::string ppm = std::string("P6\n# two rows\n1 2 255\n") + "\xff" + std::string(3, '\0') + "\xff" + '\0';
    s.file(tmp, "FLOOR.PPM", {ppm.begin(), ppm.end()});
    CHECK(s.call(s.rm, "LoadTexture", {s.text("WALL.BMP"), s.out}) == 0x88760313u); // D3DRMERR_FILENOTFOUND
    CHECK(s.call(s.rm, "SetSearchPath", {s.text("NOWHERE;PICTURES")}) == 0);
    const uint32_t wall = s.make(s.rm, "LoadTexture", {s.text("WALL.BMP")});
    CHECK(seen(s, square, wall) == upright);
    CHECK(seen(s, square, s.make(s.rm, "LoadTexture", {s.text("FLOOR.PPM")})) == upright);
    const uint32_t made = s.call(wall, "GetImage", {});
    CHECK(s.value32(made) == 2 && s.value32(made + 4) == 2 && s.value32(made + 16) == 8 && s.value32(made + 20) == 0);
    CHECK(s.call(s.rm, "QueryInterface", {s.guid("{2bc49361-8327-11cf-ac4a-0000c03825a1}"), s.out}) == 0);
    const uint32_t first = s.cpu.read32(s.out);
    CHECK(seen(s, square, s.make(first, "LoadTexture", {s.text("WALL.BMP")})) == inverted);

    const uint32_t dll = s.loadDll("pictures.dll", dllOf(2, 7, dibOf())); // RT_BITMAP
    const uint32_t handle = s.function("KERNEL32.dll", "FindResourceA", {dll, s.text("#7"), 2});
    CHECK(seen(s, square, s.make(first, "LoadTextureFromResource", {handle})) == inverted);
    CHECK(seen(s, square, s.make(s.rm, "LoadTextureFromResource", {dll, 7, 2})) == upright);
    CHECK(s.call(texture, "InitFromResource2", {dll, 7, 2}) == 0 && seen(s, square, texture) == upright);
    CHECK(s.call(texture, "InitFromResource2", {dll, 8, 2}) == 0x88760311u); // D3DRMERR_NOTFOUND
}

// A square far off, of a texture of fine black and white stripes: grey by
// its smaller levels.
void testMipMaps() {
    Scene s;
    const uint32_t square = s.square(0xffffffff);
    CHECK(s.call(s.frameAt(s.scene, 0, 0, 20), "AddVisual", {square}) == 0);
    std::vector<uint32_t> stripes;
    for (uint32_t i = 0; i < 64 * 64; ++i)
        stripes.push_back((i & 1) ? 0xffffff : 0);
    const uint32_t image = s.words({64, 64, 1, 1, 32, 1, 256, s.words(stripes), 0, 0xff0000, 0xff00, 0xff, 0, 0, 0});
    const uint32_t texture = s.make(s.rm, "CreateTexture", {image});
    CHECK(s.call(square, "SetGroupTexture", {0, texture}) == 0);
    CHECK(s.call(texture, "GenerateMIPMap", {0}) == 0);
    s.draw();
    const uint32_t near = s.pixel(32, 24);
    CHECK(near == 0 || near == 0xffff);
    CHECK(s.call(s.device, "SetTextureQuality", {5}) == 0); // D3DRMTEXTURE_LINEARMIPLINEAR
    s.draw();
    const uint32_t grey = s.pixel(32, 24) & 0x1f;
    CHECK(grey >= 14 && grey <= 17);
}

// A builder's square: two triangles back down z, their corners in common.
uint32_t builderSquare(Scene &s) {
    const uint32_t builder = s.make(s.rm, "CreateMeshBuilder", {});
    const uint32_t corners = s.floats({-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0});
    CHECK(s.call(builder, "AddFaces", {4, corners, 0, 0, s.words({3, 3, 2, 1, 3, 3, 1, 0, 0}), 0}) == 0);
    return builder;
}

// A builder's faces and vertices, made, read back and changed.
void testMeshBuilder() {
    Scene s;
    const uint32_t builder = s.make(s.rm, "CreateMeshBuilder", {});
    CHECK(s.interfaceOf(builder) == "IDirect3DRMMeshBuilder2" && s.call(builder, "GetQuality", {}) == 0x89);
    const uint32_t corners = s.floats({-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0});
    const uint32_t normal = s.floats({0, 0, -1});
    const std::vector<uint32_t> given{3, 3, 0, 2, 0, 1, 0, 3, 3, 0, 1, 0, 0, 0, 0};
    CHECK(s.call(builder, "AddFaces", {4, corners, 1, normal, s.words(given), s.out}) == 0);
    const uint32_t array = s.cpu.read32(s.out);
    CHECK(s.call(array, "GetSize", {}) == 2 && s.call(builder, "GetFaceCount", {}) == 2);
    CHECK(s.call(builder, "AddFaces", {4, corners, 0, 0, s.words({3, 0, 1, 4, 0}), 0}) == 0x88760316u);
    const uint32_t counts = s.words({0, 0, 0});
    CHECK(s.call(builder, "GetVertices", {counts, 0, counts + 4, 0, counts + 8, 0}) == 0);
    CHECK(s.value32(counts) == 4 && s.value32(counts + 4) == 1 && s.value32(counts + 8) == given.size());
    const uint32_t data = s.memory(4 * 32);
    CHECK(s.call(builder, "GetVertices", {counts, data + 64, counts + 4, 0, counts + 8, data}) == 0);
    for (uint32_t i = 0; i < given.size(); ++i)
        CHECK(s.value32(data + 4 * i) == given[i]);
    CHECK(near(s.vector(data + 64 + 24), {1, 1, 0}));

    const uint32_t face = s.make(array, "GetElement", {1});
    CHECK(s.make(builder, "GetFace", {1}) == face);
    CHECK(s.call(face, "GetVertexCount", {}) == 3 && s.call(face, "GetVertexIndex", {1}) == 1);
    CHECK(s.call(face, "GetNormal", {s.out}) == 0 && near(s.vector(s.out), {0, 0, -1}));
    CHECK(s.call(face, "SetTextureCoordinates", {2, bits(0.25f), bits(0.75f)}) == 0);
    CHECK(s.call(builder, "GetTextureCoordinates", {0, s.out, s.out + 4}) == 0);
    CHECK(near(s.value(s.out), 0.25f) && near(s.value(s.out + 4), 0.75f));
    CHECK(s.call(builder, "AddVertex", {0, 0, 0}) == 4 && s.call(builder, "AddNormal", {0, 0, bits(1)}) == 1);

    // A face made on its own is one mesh's from then on.
    const uint32_t loose = s.make(s.rm, "CreateFace", {});
    for (const float x : {0.0f, 5.0f, 5.0f})
        CHECK(s.call(loose, "AddVertex", {bits(x), 0, bits(x)}) == 0);
    CHECK(s.call(loose, "AddVertexAndNormalIndexed", {0, 0}) != 0);
    CHECK(s.call(builder, "AddFace", {loose}) == 0 && s.call(loose, "GetVertexIndex", {0}) == 5);
    CHECK(s.call(builder, "AddFace", {loose}) == 0x88760310u); // D3DRMERR_FACEUSED
    CHECK(s.call(loose, "AddVertexAndNormalIndexed", {0, 1}) == 0 && s.call(loose, "GetVertexCount", {}) == 4);
    const uint32_t box = s.memory(24);
    CHECK(s.call(builder, "Scale", {bits(2), bits(1), bits(1)}) == 0 && s.call(builder, "GetBox", {box}) == 0);
    CHECK(near(s.vector(box), {-2, -1, 0}) && near(s.vector(box + 12), {10, 1, 5}));

    const uint32_t mesh = s.make(builder, "CreateMesh", {});
    CHECK(s.interfaceOf(mesh) == "IDirect3DRMMesh" && s.call(mesh, "GetGroupCount", {}) == 1);
    CHECK(s.call(face, "SetColor", {0xff0000ff}) == 0);
    CHECK(s.call(s.make(builder, "CreateMesh", {}), "GetGroupCount", {}) == 2);
    // Copies of a builder, of a mesh, and of what's in a frame where that puts it.
    const uint32_t all = s.make(s.rm, "CreateMeshBuilder", {});
    CHECK(s.call(all, "AddMeshBuilder", {builder}) == 0 && s.call(all, "AddMesh", {mesh}) == 0);
    CHECK(s.call(all, "GetFaceCount", {}) == 6);
    const uint32_t frame = s.frameAt(s.scene, 0, 0, 100);
    CHECK(s.call(frame, "AddVisual", {builder}) == 0 && s.call(all, "AddFrame", {frame}) == 0);
    CHECK(s.call(all, "GetFaceCount", {}) == 9 && s.call(all, "GetBox", {box}) == 0);
    CHECK(near(s.vector(box + 12), {10, 1, 105}));
}

// Normals: the mean of the faces round a vertex, or apart at a crease.
void testNormals() {
    Scene s;
    // Two triangles at a right angle, their common edge given twice.
    auto fold = [&] {
        const uint32_t builder = s.make(s.rm, "CreateMeshBuilder", {});
        const uint32_t at = s.floats({0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1});
        CHECK(s.call(builder, "AddFaces", {6, at, 0, 0, s.words({3, 0, 1, 2, 3, 3, 5, 4, 0}), 0}) == 0);
        return builder;
    };
    auto normalOf = [&](uint32_t builder, uint32_t face, uint32_t corner) {
        CHECK(s.call(s.make(builder, "GetFace", {face}), "GetVertex", {corner, 0, s.out}) == 0);
        return s.vector(s.out);
    };
    const uint32_t apart = fold();
    CHECK(near(normalOf(apart, 0, 0), {0, 0, -1}) && near(normalOf(apart, 1, 0), {-1, 0, 0}));
    CHECK(s.call(apart, "GenerateNormals", {}) == 0);
    CHECK(near(normalOf(apart, 0, 0), {0, 0, -1}));
    const float half = std::sqrt(0.5f);
    const uint32_t joined = fold();
    CHECK(s.call(joined, "GenerateNormals2", {0, 1}) == 0); // D3DRMGENERATENORMALS_PRECOMPACT
    CHECK(s.call(joined, "GetVertexCount", {}) == 4);
    CHECK(near(normalOf(joined, 0, 0), {-half, 0, -half}) && near(normalOf(joined, 0, 2), {0, 0, -1}));
    CHECK(s.call(joined, "GenerateNormals2", {bits(1), 2}) == 0); // USECREASEANGLE: 57 degrees
    CHECK(near(normalOf(joined, 0, 0), {0, 0, -1}) && near(normalOf(joined, 1, 0), {-1, 0, 0}));
    CHECK(s.call(joined, "GenerateNormals2", {bits(1.6f), 2}) == 0);
    CHECK(near(normalOf(joined, 0, 0), {-half, 0, -half}));
}

// A builder drawn: at the lower of its quality and the device's, by its
// faces' colours or its vertices', and picked by its faces' numbers.
void testBuilderDrawn() {
    Scene s;
    const uint32_t builder = builderSquare(s);
    CHECK(s.call(s.frameAt(s.scene, 0, 0, 5), "AddVisual", {builder}) == 0);
    CHECK(s.call(builder, "SetColor", {0xff00ff00}) == 0);
    s.draw();
    CHECK(s.pixel(30, 26) == 0); // lit, and no light
    CHECK(s.call(s.device, "SetQuality", {0x81}) == 0);
    s.draw();
    CHECK(s.pixel(30, 26) == kGreen && s.pixel(34, 22) == kGreen);
    CHECK(s.call(builder, "SetVertexColor", {0, 0xffff0000}) == 0 && s.call(builder, "SetColorSource", {1}) == 0);
    s.draw();
    CHECK(s.pixel(20, 35) != kGreen && (s.pixel(20, 35) >> 11) > 16); // near its lower left: red
    CHECK(s.call(builder, "SetColorSource", {0}) == 0);
    CHECK(s.call(s.device, "SetQuality", {0x41}) == 0); // wire frame: its edges, not its middle
    s.draw();
    int edge = 0;
    for (int x = 0; x < 32; ++x)
        edge += s.pixel(x, 28) == kGreen;
    CHECK(edge >= 1 && edge <= 2 && s.pixel(28, 26) == 0);
    const uint32_t picked = s.make(s.viewport, "Pick", {28, 30});
    const uint32_t desc = s.memory(20);
    CHECK(s.call(picked, "GetPick", {0, s.out, 0, desc}) == 0 && s.cpu.read32(desc) == 1);
}

// Texture coordinates by each wrap, and a texture that goes round.
void testWraps() {
    Scene s;
    const uint32_t builder = s.make(s.rm, "CreateMeshBuilder", {});
    CHECK(s.call(builder, "AddVertex", {bits(2), 0, bits(3)}) == 0);
    auto wrapped = [&](uint32_t type, float ou, float su, float sv) {
        const uint32_t wrap =
            s.make(s.rm, "CreateWrap",
                   {type, 0, 0, 0, bits(1), 0, 0, bits(1), 0, bits(1), 0, bits(ou), 0, bits(su), bits(sv)});
        CHECK(s.call(wrap, "Apply", {builder}) == 0);
        CHECK(s.call(builder, "GetTextureCoordinates", {0, s.out, s.out + 4}) == 0);
        return Vector{s.value(s.out), s.value(s.out + 4), 0};
    };
    CHECK(near(wrapped(0, 0.5f, 2, 1), {3.5f, 0, 0}));
    CHECK(near(wrapped(1, 0, 1, 0.5f), {0.25f, 1, 0})); // a quarter round from y, and 2 along
    CHECK(near(wrapped(2, 0, 1, 1), {0.25f, maths::atan(std::sqrt(0.5f)) / 3.1415927f, 0}));

    // From 0.9 round to 1.1 is a fifth of it: the left of the texture.
    const uint32_t square = builderSquare(s);
    CHECK(s.call(s.frameAt(s.scene, 0, 0, 5), "AddVisual", {square}) == 0);
    CHECK(s.call(s.device, "SetQuality", {0x81}) == 0);
    for (uint32_t i = 0; i < 4; ++i)
        CHECK(s.call(square, "SetTextureCoordinates", {i, bits(i == 1 || i == 2 ? 0.1f : 0.9f), 0}) == 0);
    const uint32_t image = s.words(
        {4, 1, 1, 1, 32, 1, 16, s.words({0xff0000, 0x00ff00, 0x00ff00, 0xff0000}), 0, 0xff0000, 0xff00, 0xff, 0, 0, 0});
    CHECK(s.call(square, "SetTexture", {s.make(s.rm, "CreateTexture", {image})}) == 0);
    s.draw();
    CHECK(s.pixel(32, 24) == kGreen);
    CHECK(s.call(square, "SetTextureTopology", {1, 0}) == 0);
    s.draw();
    CHECK(s.pixel(32, 24) == kRed && s.pixel(24, 24) == kRed && s.pixel(40, 24) == kRed);
}

// A frame moved, turned and sized between an animation's keys, open and closed.
void testAnimation() {
    Scene s;
    const uint32_t frame = s.frameAt(s.scene, 0, 7, 0);
    const uint32_t animation = s.make(s.rm, "CreateAnimation", {});
    CHECK(s.call(animation, "GetOptions", {}) == 5);
    CHECK(s.call(animation, "SetFrame", {frame}) == 0);
    auto position = [&](float time) {
        CHECK(s.call(animation, "SetTime", {bits(time)}) == 0);
        return s.position(frame, s.scene);
    };
    CHECK(near(position(3), {0, 7, 0})); // no keys: left where it is
    auto key = [&](const char *kind, float time, float x) {
        CHECK(s.call(animation, kind, {bits(time), bits(x), bits(1), bits(1)}) == 0);
    };
    key("AddPositionKey", 20, 4);
    key("AddPositionKey", 0, 0); // out of order
    key("AddPositionKey", 10, 9);
    key("AddPositionKey", 10, 2); // in place of the last
    CHECK(near(position(5), {1, 1, 1}) && near(position(15), {3, 1, 1}));
    CHECK(near(position(-5), {0, 1, 1}) && near(position(50), {4, 1, 1}));

    // Closed: its last key is its first again, 20 on.
    CHECK(s.call(animation, "SetOptions", {2 | 4}) == 0);
    key("AddPositionKey", 20, 0);
    CHECK(near(position(15), {1, 1, 1}) && near(position(25), {1, 1, 1}) && near(position(-15), {1, 1, 1}));
    CHECK(s.call(animation, "SetOptions", {1 | 8}) == 0);
    CHECK(near(position(10), {4.0f / 3, 1, 1})); // a B-spline passes by its keys, not through

    CHECK(s.call(animation, "DeleteKey", {bits(10)}) == 0 && s.call(animation, "DeleteKey", {bits(10)}) != 0);
    const float half = std::sqrt(0.5f);
    CHECK(s.call(animation, "AddRotateKey", {0, s.floats({1, 0, 0, 0})}) == 0);
    CHECK(s.call(animation, "AddRotateKey", {bits(20), s.floats({half, 0, half, 0})}) == 0); // a quarter about y
    key("AddScaleKey", 0, 3);
    const uint32_t set = s.make(s.rm, "CreateAnimationSet", {});
    CHECK(s.call(set, "AddAnimation", {animation}) == 0 && s.call(set, "SetTime", {bits(10)}) == 0);
    CHECK(near(s.facing(frame), {half, 0, half}));
    const uint32_t matrix = s.memory(64);
    CHECK(s.call(frame, "GetTransform", {matrix}) == 0);
    CHECK(near(s.vector(matrix), {3 * half, 0, -3 * half})); // x, sized then turned
    CHECK(s.call(set, "DeleteAnimation", {animation}) == 0 && s.call(set, "DeleteAnimation", {animation}) != 0);
}

const char *const kModel = R"(xof 0302txt 0032
Header { 1;0;1; }
Material Green { 0;1;0;1;; 0; 0;0;0;; 0;0;0;; }
Mesh Square {
 4; -1;-1;0;, 1;-1;0;, 1;1;0;, -1;1;0;;
 2; 3;0,2,1;, 3;0,3,2;;
 MeshMaterialList { 2; 2; 0,1;;
  { Green }
  Material { 1;1;1;1;; 0; 0;0;0;; 0;0;0;; TextureFilename { "blue.bmp"; } }
 }
 MeshTextureCoords { 4; 0;0;, 1;0;, 1;1;, 0;1;; }
 MeshFaceWraps { 2; 0;1;, 1;0;; }
}
Frame Outer {
 FrameTransformMatrix { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,5,1;; }
 Frame Inner { FrameTransformMatrix { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1;; } { Square } }
}
AnimationSet Moves {
 Animation { { Inner }
  AnimationKey { 2; 3; 0; 3; 0,0,0;;, 50; 3; 8,0,0;;, 100; 3; 0,0,0;;; }
  AnimationKey { 0; 1; 0; 4; 1,0,0,0;;; }
  AnimationOptions { 0; 0; }
 }
}
)";

std::vector<uint8_t> bytesOf(const std::string &text) {
    return {text.begin(), text.end()};
}

// Meshes, frames and animations from a file, a resource and memory.
void testLoad(const std::filesystem::path &folder) {
    Scene s;
    s.file(folder, "model.x", bytesOf(kModel));
    const uint32_t name = s.text("model.x");
    std::string asked;
    const uint32_t textures = s.callback([&](x86::Cpu &c) {
        asked += c.string(c.arg(0));
        CHECK(c.arg(1) == 5);
        const uint32_t image = s.words({1, 1, 1, 1, 32, 1, 4, s.words({0xff}), 0, 0xff0000, 0xff00, 0xff, 0, 0, 0});
        const uint32_t to = c.arg(2);
        uint32_t r = 0;
        const uint32_t rm = s.rm;
        CHECK(!c.call(c.read32(c.read32(rm) + 4 * 10), {rm, image, to}, r) && r == 0); // CreateTexture
        return 0u;
    });

    const uint32_t builder = s.make(s.rm, "CreateMeshBuilder", {});
    CHECK(s.call(builder, "Load", {name, 0, 0, textures, 5}) == 0 && asked == "blue.bmp");
    CHECK(s.call(builder, "GetFaceCount", {}) == 2 && s.call(builder, "GetVertexCount", {}) == 4);
    const uint32_t face = s.make(builder, "GetFace", {0});
    CHECK(s.call(face, "GetColor", {}) == 0xff00ff00);
    CHECK(s.call(face, "GetNormal", {s.out}) == 0 && near(s.vector(s.out), {0, 0, -1}));
    CHECK(s.call(face, "GetTextureTopology", {s.out, s.out + 4}) == 0);
    CHECK(s.value32(s.out) == 0 && s.value32(s.out + 4) == 1);
    const uint32_t second = s.make(builder, "GetFace", {1});
    CHECK(s.make(second, "GetTexture", {}) != 0);

    CHECK(s.call(s.scene, "Load", {name, 0, 0, textures, 5}) == 0);
    CHECK(s.call(s.device, "SetQuality", {0x81}) == 0);
    s.draw();
    CHECK(s.pixel(35, 26) == kGreen && s.pixel(29, 22) == 0x1f);

    // An animation set on its own brings its frames, in the parent it's given.
    const uint32_t parent = s.frameAt(s.scene, 0, 0, 0);
    const uint32_t set = s.make(s.rm, "CreateAnimationSet", {});
    CHECK(s.call(set, "Load", {name, s.text("Moves"), 0x10, textures, 5, parent}) == 0);
    CHECK(s.call(set, "SetTime", {bits(125)}) == 0); // closed: 25
    CHECK(s.make(s.rm, "GetNamedObject", {s.text("Moves")}) != 0);
    const uint32_t children = s.make(parent, "GetChildren", {});
    CHECK(s.call(children, "GetSize", {}) == 1);
    const uint32_t outer = s.make(children, "GetElement", {0});
    const uint32_t inner = s.make(s.make(outer, "GetChildren", {}), "GetElement", {0});
    CHECK(near(s.position(inner, s.scene), {4, 0, 5})); // half way between two keys

    // By place and name; what isn't there, or isn't whole.
    CHECK(s.call(builder, "Load", {name, s.words({2}), 0x20, 0, 0}) == 0);
    CHECK(s.call(builder, "GetFaceCount", {}) == 2);
    CHECK(s.call(builder, "Load", {name, s.words({3}), 0x20, 0, 0}) == 0x88760311u);
    CHECK(s.call(builder, "Load", {name, s.text("Outer"), 0x10, 0, 0}) == 0x88760311u);
    CHECK(s.call(builder, "Load", {s.text("none.x"), 0, 0, 0, 0}) == 0x88760313u);
    const std::vector<uint8_t> damaged = bytesOf("xof 0302txt 0032 Mesh { 1; 0;0;0;; 1; 3;0,1,2;; }");
    const uint32_t memory = s.memory(256);
    std::copy(damaged.begin(), damaged.end(), s.cpu.memory().data() + memory);
    const uint32_t where = s.words({memory, uint32_t(damaged.size())});
    CHECK(s.call(builder, "Load", {where, 0, 2, 0, 0}) == 0x88760314u);
    const uint32_t module = s.loadDll("models.dll", dllOf(300, 7, bytesOf(kModel)));
    CHECK(s.call(builder, "Load", {s.words({module, 7, 300}), 0, 1, 0, 0}) == 0);
    CHECK(s.call(builder, "GetFaceCount", {}) == 2);
}

// IDirect3DRM::Load: every object of the kinds asked for, the highest first.
void testLoadObjects(const std::filesystem::path &folder) {
    Scene s;
    s.file(folder, "model.x", bytesOf(kModel));
    const uint32_t name = s.text("model.x");
    const uint32_t mesh = s.guid("{a3a80d02-6e12-11cf-ac4a-0000c03825a1}");
    const uint32_t frame = s.guid("{eb16cb03-d271-11ce-ac48-0000c03825a1}");
    std::string order;
    uint32_t kept = 0;
    const uint32_t loaded = s.callback([&](x86::Cpu &c) {
        CHECK(c.arg(2) == 6);
        const std::string kind = s.interfaceOf(c.arg(0));
        order += kind == "IDirect3DRMFrame" ? 'f' : kind == "IDirect3DRMMeshBuilder" ? 'm' : '?';
        CHECK(c.read32(c.arg(1)) == (order.back() == 'f' ? 0xeb16cb03 : 0xa3a80d02));
        uint32_t r = 0;
        if (order.back() == 'm') {
            kept = c.arg(0);
            CHECK(!c.call(c.read32(c.read32(kept) + 4), {kept}, r) && r >= 2); // AddRef
        }
        return 0u;
    });
    const uint32_t kinds = s.words({mesh, frame});
    CHECK(s.call(s.rm, "Load", {name, 0, kinds, 2, 0, loaded, 6, 0, 0, 0}) == 0);
    const uint32_t first = kept;
    CHECK(order == "mff" && s.call(kept, "GetFaceCount", {}) == 2);
    CHECK(s.call(s.rm, "Load", {name, s.text("Inner"), kinds, 2, 0x10, loaded, 6, 0, 0, 0}) == 0 && order == "mfffm");
    // The first mesh the program kept, again, for one of its name.
    CHECK(s.call(s.rm, "Load", {name, 0, kinds, 1, 0x100, loaded, 6, 0, 0, 0}) == 0);
    CHECK(order == "mfffmm" && kept == first && s.call(first, "GetFaceCount", {}) == 2);
}

// What's saved, as text and as binary, loaded again.
void testSave(const std::filesystem::path &folder) {
    Scene s;
    s.file(folder, "model.x", bytesOf(kModel));
    s.file(folder, "blue.bmp", bmpOf());
    const uint32_t frame = s.make(s.rm, "CreateFrame", {0});
    CHECK(s.call(frame, "Load", {s.text("model.x"), 0, 0, 0, 0}) == 0);
    for (const uint32_t format : {0u, 2u}) {
        const uint32_t name = s.text(format ? "text.x" : "binary.x");
        CHECK(s.call(frame, "Save", {name, format, 15 | 16 | 32}) == 0);
        const uint32_t scene = s.make(s.rm, "CreateFrame", {0});
        CHECK(s.call(scene, "Load", {name, 0, 0, 0, 0}) == 0);
        const uint32_t builder = s.make(s.rm, "CreateMeshBuilder", {});
        CHECK(s.call(builder, "Load", {name, s.text("Square"), 0x10, 0, 0}) == 0);
        CHECK(s.call(builder, "GetVertexCount", {}) == 4 && s.call(builder, "GetFaceCount", {}) == 2);
        const uint32_t face = s.make(builder, "GetFace", {1});
        const uint32_t texture = s.make(face, "GetTexture", {});
        CHECK(texture && s.call(texture, "GetName", {s.words({16}), s.out}) == 0);
        CHECK(s.cpu.string(s.out) == "blue.bmp");
        CHECK(s.call(face, "GetTextureTopology", {s.out, s.out + 4}) == 0 && s.value32(s.out) == 1);
        CHECK(s.call(builder, "GetTextureCoordinates", {2, s.out, s.out + 4}) == 0 && near(s.value(s.out), 1));
        const uint32_t box = s.memory(24);
        CHECK(s.call(scene, "GetHierarchyBox", {box}) == 0 && near(s.vector(box), {-1, -1, 5}));
        CHECK(s.call(builder, "Save", {name, 1, 15}) != 0); // compressed
        CHECK(s.call(builder, "Save", {name, format, 0}) == 0 && s.call(builder, "Load", {name, 0, 0, 0, 0}) == 0);
        CHECK(s.call(s.make(builder, "GetFace", {0}), "GetColor", {}) == 0xffffffff);
    }
}

// A square's shadow on a wall behind it, by a light that shines one way and by one near it.
void testShadows() {
    Scene s;
    const uint32_t wall = s.square(0xff00ff00);
    CHECK(s.call(wall, "Scale", {bits(20), bits(20), bits(1)}) == 0);
    CHECK(s.call(s.frameAt(s.scene, 0, 0, 10), "AddVisual", {wall}) == 0);
    const uint32_t caster = s.frameAt(s.scene, -2, 0, 8);
    const uint32_t square = s.square(0xffff0000);
    CHECK(s.call(caster, "AddVisual", {square}) == 0);
    const uint32_t lamp = s.frameAt(s.scene, -4, 0, 6);
    CHECK(s.call(lamp, "SetOrientation", {s.scene, bits(1), 0, bits(1), 0, bits(1), 0}) == 0);
    const uint32_t light = s.make(s.rm, "CreateLight", {3, 0xffffffff});
    CHECK(s.call(lamp, "AddLight", {light}) == 0);
    s.draw();
    CHECK(s.pixel(32, 24) == kGreen);
    const uint32_t shadow = s.make(s.rm, "CreateShadow", {square, light, 0, 0, bits(10), 0, 0, bits(-1)});
    CHECK(s.interfaceOf(shadow) == "IDirect3DRMShadow" && s.call(caster, "AddVisual", {shadow}) == 0);
    s.draw();
    CHECK(s.pixel(32, 24) == 0 && s.pixel(37, 24) == 0 && s.pixel(41, 24) == kGreen); // 1 either way of the middle
    CHECK(s.pixel(20, 24) == kRed);
    CHECK(s.call(light, "SetType", {1}) == 0);
    s.draw();
    CHECK(s.pixel(32, 24) == 0 && s.pixel(41, 24) == 0 && s.pixel(47, 24) == kGreen); // twice as big
    CHECK(s.call(lamp, "SetPosition", {s.scene, bits(-2), 0, bits(9)}) == 0);         // the square isn't in its way
    s.draw();
    CHECK(s.pixel(32, 24) == kGreen);
}

// The program's own visual: asked if it's seen, then told to draw, its
// frame's place in Direct3D's world transform.
void testUserVisual() {
    Scene s;
    std::string told;
    bool seen = false;
    uint32_t visual = 0;
    const uint32_t function = s.callback([&](x86::Cpu &c) {
        CHECK(c.arg(0) == visual && c.arg(1) == 8 && c.arg(4) == s.viewport &&
              s.interfaceOf(c.arg(3)) == "IDirect3DRMDevice");
        told += c.arg(2) ? 'r' : 'c';
        return seen ? 1u : 0u;
    });
    visual = s.make(s.rm, "CreateUserVisual", {function, 8});
    CHECK(s.call(s.frameAt(s.scene, 0, 0, 5), "AddVisual", {visual}) == 0);
    s.draw();
    CHECK(told == "c");
    seen = true;
    s.draw();
    CHECK(told == "ccr");
}

// Interpolators: a frame's position, colour and turn between keys, chains
// apart, those attached, and what they won't keep.
void testInterpolators() {
    Scene s;
    auto interpolator = [&](const char *digit, const char *iid) {
        const uint32_t p = s.make(s.rm, "CreateObject",
                                  {s.guid(std::string("{0de9eaa") + digit + "-3b84-11d0-9b6d-0000c0781bc3}"), 0,
                                   s.guid("{242f6bc1-3849-11d0-9b6d-0000c0781bc3}")});
        CHECK(s.call(p, "QueryInterface", {s.guid(iid), s.out}) == 0);
        return std::pair{p, s.cpu.read32(s.out)};
    };
    const auto [frames, keys] = interpolator("2", "{c3dfbd60-3988-11d0-9ec2-0000c0291ac3}");
    CHECK(s.interfaceOf(keys) == "IDirect3DRMFrame2");
    auto at = [&](float index) { CHECK(s.call(frames, "SetIndex", {bits(index)}) == 0); };
    auto position = [&](float x) { CHECK(s.call(keys, "SetPosition", {s.scene, bits(x), 0, bits(5)}) == 0); };
    const float half = std::sqrt(0.5f);
    at(0);
    position(0);
    CHECK(s.call(keys, "SetColor", {0xff000000}) == 0);
    CHECK(s.call(keys, "SetQuaternion", {s.scene, s.floats({1, 0, 0, 0})}) == 0);
    at(10);
    position(10);
    CHECK(s.call(keys, "SetQuaternion", {s.scene, s.floats({half, 0, half, 0})}) == 0);
    at(20);
    position(0);
    CHECK(s.call(keys, "SetColor", {0xffffffff}) == 0);
    CHECK(s.call(keys, "AddVisual", {0}) == 0x8876030du && s.call(keys, "SetZbufferMode", {0}) == 0x8876030du);

    const uint32_t frame = s.frameAt(s.scene, 1, 2, 3);
    auto play = [&](float index, uint32_t object, uint32_t options) {
        CHECK(s.call(frames, "Interpolate", {bits(index), object, options}) == 0);
        return s.position(frame, s.scene)[0];
    };
    CHECK(near(play(5, frame, 5), 5) && near(s.facing(frame)[0], maths::sin(0.7853982f)));
    CHECK(s.call(frame, "GetColor", {}) == 0xff404040);
    CHECK(near(play(4, frame, 0x101), 0) && near(play(6, frame, 0x101), 10)); // the nearest key's
    CHECK(near(play(25, frame, 5), 0) && near(play(25, frame, 6), 5));        // open, then round again
    CHECK(near(play(10, frame, 9), 20.0f / 3));                               // a B-spline

    // Attached: the frame, and another interpolator, whose index follows.
    CHECK(s.call(frames, "AttachObject", {frame}) == 0 && near(play(5, 0, 5), 5));
    const auto [lights, lightKeys] = interpolator("6", "{eb16cb08-d271-11ce-ac48-0000c03825a1}");
    const uint32_t light = s.make(s.rm, "CreateLight", {0, 0xffffffff});
    CHECK(s.call(frames, "AttachObject", {light}) == 0x8876030du);
    CHECK(s.call(lights, "AttachObject", {light}) == 0 && s.call(frames, "AttachObject", {lights}) == 0);
    CHECK(s.call(lights, "AttachObject", {frames}) == 0); // a round of them, which ends all the same
    at(0);
    CHECK(s.call(lightKeys, "SetRange", {bits(100)}) == 0);
    at(10);
    CHECK(s.call(lightKeys, "SetRange", {bits(200)}) == 0);
    play(5, 0, 5);
    s.cpu.fpu.top = 0;
    s.call(light, "GetRange", {});
    CHECK(near(float(s.cpu.fpuPop()), 150));
    const uint32_t attached = s.make(frames, "GetAttachedObjects", {});
    CHECK(s.call(attached, "GetSize", {}) == 2);
    CHECK(s.interfaceOf(s.make(attached, "GetElement", {1})) == "IDirect3DRMInterpolator");
    CHECK(s.call(frames, "DetachObject", {frame}) == 0 && s.call(frames, "DetachObject", {frame}) != 0);

    // A mesh's vertices, their colours as told.
    const auto [meshes, meshKeys] = interpolator("3", "{a3a80d01-6e12-11cf-ac4a-0000c03825a1}");
    const uint32_t mesh = s.square(0xff00ff00);
    const uint32_t vertex = s.memory(36);
    for (const uint32_t index : {0u, 1u}) {
        CHECK(s.call(meshes, "SetIndex", {bits(float(index))}) == 0);
        s.cpu.write32(vertex, bits(float(index) * 4));
        s.cpu.write32(vertex + 32, index ? 0xffffffff : 0xff000000);
        CHECK(s.call(meshKeys, "SetVertices", {0, 2, 1, vertex}) == 0);
    }
    for (const uint32_t options : {0x5u, 0x45u}) {
        CHECK(s.call(meshes, "Interpolate", {bits(0.5f), mesh, options}) == 0);
        CHECK(s.call(mesh, "GetVertices", {0, 2, 1, vertex}) == 0 && near(s.value(vertex), 2));
        CHECK(s.value32(vertex + 32) == (options & 0x40 ? 0xff808080 : 0xff000000));
    }
}

// A progressive mesh, whose data can't be read, says so and draws nothing.
void testProgressiveMesh() {
    Scene s;
    const uint32_t mesh = s.make(s.rm, "CreateProgressiveMesh", {});
    CHECK(s.call(s.frameAt(s.scene, 0, 0, 5), "AddVisual", {mesh}) == 0);
    s.draw();
    CHECK(s.call(mesh, "GetFaceDetail", {s.out}) == 0x8876031cu && s.call(mesh, "CreateMesh", {s.out}) == 0x8876031du);
    CHECK(s.call(mesh, "Load", {s.text("a.x"), 0, 0x80, 0, 0}) == 0x88760325u);
    const uint32_t status = s.memory(32);
    CHECK(s.call(mesh, "GetLoadStatus", {status}) == 0 && s.value32(status + 24) == 0x88760325u);
    CHECK(s.call(mesh, "GetQuality", {s.out}) == 0 && s.value32(s.out) == 0x89);
}

test::Case plain(const char *name, void (*fn)()) {
    return {name, [fn](const std::filesystem::path &) { fn(); }};
}

const test::Suite kSuite("common.unit.retained_mode", {plain("motion", testMotion),
                                                       plain("tick", testTick),
                                                       plain("look at", testLookAt),
                                                       plain("axes", testAxes),
                                                       plain("boxes", testBoxes),
                                                       plain("ray pick", testRayPick),
                                                       plain("objects", testObjects),
                                                       plain("background", testBackground),
                                                       plain("devices", testDevices),
                                                       plain("functions", testFunctions),
                                                       {"textures", testTextures},
                                                       plain("mipmaps", testMipMaps),
                                                       plain("mesh builder", testMeshBuilder),
                                                       plain("normals", testNormals),
                                                       plain("builder drawn", testBuilderDrawn),
                                                       plain("wraps", testWraps),
                                                       plain("animation", testAnimation),
                                                       {"load", testLoad},
                                                       {"load objects", testLoadObjects},
                                                       {"save", testSave},
                                                       plain("shadows", testShadows),
                                                       plain("user visual", testUserVisual),
                                                       plain("interpolators", testInterpolators),
                                                       plain("progressive mesh", testProgressiveMesh)});

} // namespace
