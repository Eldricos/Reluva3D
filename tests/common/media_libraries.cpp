// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The graphics, sound and input libraries given to the x86 emulator's
// programs: what a program needs of them (MediaScanner), and which methods
// of their COM interfaces would end a program's run.
//
//   reluva-tests common.unit.media_libraries

#include "audio/mixer.h"
#include "common/pe.h"
#include "common/stream.h"
#include "emulation/x86/com.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/media_needs.h"
#include "emulation/x86/win32.h"
#include "tests/common/com_program.h"
#include "tests/common/three_colour_movie.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace reluva;

namespace {

// The methods that end the run when called, "Interface::Method", in order.
// Each is a gap: what's added is taken out, and nothing is put in.
const std::set<std::string> kMissing = {};

// A program with every library, and one of each object they make.
struct Objects : test::ComProgram {
    audio::Mixer mixer{22050};
    x86::MediaLibraries media{process, [this] {
                                  x86::MediaLibraries::Machine every;
                                  every.a3d = true;
                                  every.voodooOpenGl = true;
                                  every.directMusicMixer = &mixer;
                                  every.directShowMixer = &mixer;
                                  return every;
                              }()};
    std::map<std::string, uint32_t> pointers; // an interface's name -> a pointer to one
    uint32_t out = memory(4);

    // Keeps a pointer, and one to each other interface its object has.
    uint32_t keep(uint32_t pointer) {
        if (!pointer) {
            test::fail("an object wasn't made");
            return 0;
        }
        pointers.emplace(interfaceOf(pointer), pointer);
        const auto known = process.comInterfaces;
        for (const auto &[name, iid] : known)
            if (!iid.empty() && !pointers.count(name) && call(pointer, "QueryInterface", {guid(iid), out}) == 0)
                pointers.emplace(name, cpu.read32(out));
        return pointer;
    }
    // The same for what a method, whose last argument is where, makes.
    uint32_t make(uint32_t pointer, const std::string &name, std::vector<uint32_t> args, size_t outAt) {
        cpu.write32(out, 0);
        args.insert(args.begin() + long(outAt), out);
        CHECK(call(pointer, name, args) == 0);
        return keep(cpu.read32(out));
    }
    uint32_t function(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        cpu.write32(out, 0);
        CHECK(!cpu.call(process.provided(dll, name), args, r) && r == 0);
        return keep(cpu.read32(out));
    }
    uint32_t surface(uint32_t dd, uint32_t caps, uint32_t backs) {
        const uint32_t desc = memory(108);
        cpu.write32(desc, 108);
        cpu.write32(desc + 4, backs ? 0x21 : 0x7); // CAPS and BACKBUFFERCOUNT; or HEIGHT and WIDTH
        cpu.write32(desc + 8, 48);
        cpu.write32(desc + 12, 64);
        cpu.write32(desc + 20, backs);
        cpu.write32(desc + 104, caps);
        return make(dd, "CreateSurface", {desc, 0}, 1);
    }

    Objects() {
        media.directX().drawThreads = x86::DirectX::DrawThreads::kOne;
        media.directX().modes = {{64, 48, 16}};
        const uint32_t dd = function("DDRAW.dll", "DirectDrawCreate", {0, out, 0});
        call(dd, "SetCooperativeLevel", {0, 0x11});
        call(dd, "SetDisplayMode", {64, 48, 16});
        make(dd, "CreateClipper", {0, 0}, 1);
        make(dd, "CreatePalette", {4, 0, 0}, 2);
        const uint32_t drawnTo = surface(dd, 0x40 | 0x2000, 0); // OFFSCREENPLAIN, 3DDEVICE
        surface(dd, 0x1000, 0);                                 // TEXTURE
        const char *const kHal = "{84e63de0-46aa-11cf-816f-0000c020156e}";
        cpu.write32(out, 0);
        CHECK(call(drawnTo, "QueryInterface", {guid(kHal), out}) == 0);
        const uint32_t device1 = keep(cpu.read32(out));
        const uint32_t bufferDesc = memory(20);
        cpu.write32(bufferDesc, 20);
        cpu.write32(bufferDesc + 12, 256);
        make(device1, "CreateExecuteBuffer", {bufferDesc, 0}, 1);
        const uint32_t d3d2 = pointers.at("IDirect3D2");
        make(pointers.at("IDirect3D"), "CreateViewport", {0}, 0);
        make(pointers.at("IDirect3D"), "CreateLight", {0}, 0);
        make(pointers.at("IDirect3D"), "CreateMaterial", {0}, 0);
        const uint32_t device2 = make(d3d2, "CreateDevice", {guid(kHal), drawnTo}, 2);
        const uint32_t vertices = memory(16);
        cpu.write32(vertices, 16);
        cpu.write32(vertices + 8, 0x112); // XYZ, normal, a texture's u and v
        cpu.write32(vertices + 12, 4);
        make(pointers.at("IDirect3D7"), "CreateVertexBuffer", {vertices, 0}, 1);
        const uint32_t d3d3 = pointers.at("IDirect3D3");
        make(d3d3, "CreateDevice", {guid(kHal), drawnTo, 0}, 2);

        makeRetained(d3d2, device2, drawnTo);
        makeSound();
        makeInput();
        makeMusic();
        makeFilm();

        const uint32_t play = memory(16);
        x86::ComHost::writeGuid(cpu, play, "{d1eb6d20-8923-11d0-9d97-00a0c90a43cb}");
        function("ole32.dll", "CoCreateInstance", {play, 0, 1, guid("{2b74f7c0-9154-11cf-a9cd-00aa006886e3}"), out});
        function("DPLAYX.dll", "DirectPlayLobbyCreateA", {0, out, 0, 0, 0});

        const uint32_t a3d = function("ole32.dll", "CoCreateInstance",
                                      {guid("{92fa2c24-253c-11d2-90fb-006008a1f441}"), 0, 1,
                                       guid("{9ae07221-8ac4-11d3-b6aa-00600879f3ee}"), out});
        make(a3d, "NewSource", {1}, 1);
        make(pointers.at("IA3d4"), "NewSource", {1}, 1);
        make(pointers.at("IA3dGeom2"), "NewMaterial", {}, 0);
        make(pointers.at("IA3dGeom2"), "NewList", {}, 0);
    }

    void makeRetained(uint32_t d3d2, uint32_t device2, uint32_t pixels) {
        function("d3drm.dll", "Direct3DRMCreate", {out});
        const uint32_t rm = pointers.at("IDirect3DRM2");
        const uint32_t scene = make(rm, "CreateFrame", {0}, 1);
        make(rm, "CreateFrame", {scene}, 1);
        const uint32_t light = make(rm, "CreateLight", {0, 0xffffff}, 2);
        make(rm, "CreateMaterial", {0}, 1);
        const uint32_t mesh = make(rm, "CreateMesh", {}, 0);
        make(rm, "CreateShadow", {mesh, light, 0, 0, 0, 0, 0, 0}, 8);
        make(rm, "CreateUserVisual", {0, 0}, 2);
        make(rm, "CreateProgressiveMesh", {}, 0);
        const uint32_t interpolator = make(
            rm, "CreateObject",
            {guid("{0de9eaa2-3b84-11d0-9b6d-0000c0781bc3}"), 0, guid("{242f6bc1-3849-11d0-9b6d-0000c0781bc3}")}, 3);
        make(interpolator, "GetAttachedObjects", {}, 0);
        make(rm, "CreateTextureFromSurface", {pixels}, 1);
        const uint32_t device = make(rm, "CreateDeviceFromD3D", {d3d2, device2}, 2);
        const uint32_t viewport = make(rm, "CreateViewport", {device, scene, 0, 0, 64, 48}, 6);
        make(scene, "GetChildren", {}, 0);
        make(scene, "GetLights", {}, 0);
        make(scene, "GetVisuals", {}, 0);
        make(viewport, "Pick", {32, 24}, 2);
        make(rm, "GetDevices", {}, 0);
        const uint32_t builder = make(rm, "CreateMeshBuilder", {}, 0);
        make(builder, "CreateFace", {}, 0);
        make(builder, "GetFaces", {}, 0);
        make(rm, "CreateAnimation", {}, 0);
        make(rm, "CreateAnimationSet", {}, 0);
        make(rm, "CreateWrap", std::vector<uint32_t>(15, 0), 15);
        make(device, "GetViewports", {}, 0);
        make(scene, "RayPick", {0, memory(24), 0}, 3);
    }

    void makeSound() {
        media.directSound()->offerHardware(1);
        const uint32_t sound = function("DSOUND.dll", "DirectSoundCreate", {0, out, 0});
        function("ole32.dll", "CoCreateInstance",
                 {guid("{d8f1eee0-f634-11cf-8700-00a0245d918b}"), 0, 1, guid("{d8f1eee1-f634-11cf-8700-00a0245d918b}"),
                  out}); // A3D 1
        const uint32_t format = memory(18);
        cpu.write16(format, 1); // PCM, mono, 8000 Hz, 8 bits
        cpu.write16(format + 2, 1);
        cpu.write32(format + 4, 8000);
        cpu.write32(format + 8, 8000);
        cpu.write16(format + 12, 1);
        cpu.write16(format + 14, 8);
        const uint32_t desc = memory(20);
        cpu.write32(desc, 20);
        cpu.write32(desc + 4, 0x1 | 0x10); // the primary buffer, with 3D: the listener's
        make(sound, "CreateSoundBuffer", {desc, 0}, 1);
        cpu.write32(desc + 4, 0x10 | 0x100); // with 3D and notifications
        cpu.write32(desc + 8, 800);
        cpu.write32(desc + 16, format);
        make(sound, "CreateSoundBuffer", {desc, 0}, 1);
        function("ole32.dll", "CoCreateInstance",
                 {guid("{b0210780-89cd-11d0-af08-00a0c925cd16}"), 0, 1, guid("{b0210781-89cd-11d0-af08-00a0c925cd16}"),
                  out});
    }

    void makeMusic() {
        const auto create = [&](const std::string &clsid, const char *iid) {
            return function("ole32.dll", "CoCreateInstance", {guid(clsid), 0, 1, guid(iid), out});
        };
        const auto numbered = [](const char *digits) {
            return "{d2ac28" + std::string(digits) + "-b39b-11d1-8704-00600893b1bd}";
        };
        const char *const kUnknown = "{00000000-0000-0000-c000-000000000046}";
        const uint32_t music = create("{636b9f10-0c7d-11d1-95b2-0020afdc7421}", kUnknown);
        const uint32_t desc = memory(28);
        cpu.write32(desc + 24, 256);
        make(music, "CreateMusicBuffer", {desc, 0}, 1);
        const uint32_t port = make(music, "CreatePort", {0, 0, 0}, 2);
        make(music, "GetMasterClock", {0}, 1);
        const uint32_t loader = create(numbered("92"), kUnknown);
        const uint32_t collection = memory(848);
        cpu.write32(collection, 848);
        cpu.write32(collection + 4, 0x3); // the object, and its class
        x86::ComHost::writeGuid(cpu, collection + 8, "{f17e8673-c3b4-11d1-870b-00600893b1bd}");
        x86::ComHost::writeGuid(cpu, collection + 24, "{480ff4b0-28b2-11d1-bef7-00c04fbf8fef}");
        const uint32_t general = make(loader, "GetObject", {collection, guid(kUnknown)}, 2);
        const uint32_t instrument = make(general, "GetInstrument", {5}, 1);
        make(port, "DownloadInstrument", {instrument, 0, 0}, 1);
        const uint32_t segment = create(numbered("82"), kUnknown);
        make(segment, "InitPlay", {pointers.at("IDirectMusicSegment"), 0}, 0);
        for (const char *each : {"81", "8a", "8f", "90", "86"}) // performance, style, chordmap, composer, a track
            create(numbered(each), kUnknown);
        create("{79ba9e00-b6ee-11d1-86be-00c04fbf8fef}", kUnknown); // a band
    }

    void makeFilm() {
        const std::filesystem::path file = std::filesystem::temp_directory_path() / "reluva-objects-film.avi";
        CHECK(writeFile(file, test::threeColourMovie()));
        process.mapPath = [file](const std::string &, bool) { return std::optional(file); };
        const uint32_t graph = function("ole32.dll", "CoCreateInstance",
                                        {guid("{e436ebb3-524f-11ce-9f53-0020af0ba770}"), 0, 1,
                                         guid("{56a868a9-0ad4-11ce-b03a-0020af0ba770}"), out});
        const uint32_t name = memory(4);
        cpu.write16(name, 'f');
        CHECK(call(graph, "RenderFile", {name, 0}) == 0);
        const uint32_t filter = make(graph, "AddSourceFilter", {name, 0}, 2);
        make(graph, "EnumFilters", {}, 0);
        const uint32_t pins = make(filter, "EnumPins", {}, 0);
        make(pins, "Next", {1, 0}, 1);
        const uint32_t avi = function("AVIFIL32.dll", "AVIFileOpenA", {out, name, 0, 0});
        const uint32_t video = make(avi, "GetStream", {0, 0}, 0);
        uint32_t frames = 0;
        CHECK(!cpu.call(process.provided("AVIFIL32.dll", "AVIStreamGetFrameOpen"), {video, 0}, frames));
        keep(frames);
        process.mapPath = nullptr;
        std::filesystem::remove(file);
    }

    void makeInput() {
        const uint32_t input = function("DINPUT.dll", "DirectInputCreateA", {0, 0x500, out, 0});
        make(input, "CreateDevice", {guid("{6f1d2b60-d5a0-11cf-bfc7-444553540000}"), 0}, 1);
    }
};

// Each method of each interface called, with nothing in its arguments: one
// not stood in for says so, whatever it's given.
void testMissingMethods() {
    std::set<std::string> missing;
    std::vector<std::string> names;
    {
        Objects first;
        for (const auto &[name, iid] : first.process.comInterfaces) {
            if (!first.pointers.count(name))
                test::fail("no " + name + " to try");
            else
                names.push_back(name);
        }
    }
    for (const std::string &name : names) {
        Objects o; // a new one each, as some calls spoil it
        const uint32_t pointer = o.pointers.at(name);
        for (uint32_t i = 3;; ++i) {
            const std::string method = o.method(pointer, i);
            if (method.rfind(name + "::", 0) != 0)
                break;
            std::vector<uint32_t> args(20, 0);
            args[0] = pointer;
            uint32_t r = 0;
            const Error e = o.cpu.call(o.cpu.read32(o.cpu.read32(pointer) + 4 * i), args, r);
            if (e && e.message.find("isn't stood in for") != std::string::npos)
                missing.insert(method);
        }
    }
    for (const std::string &m : missing)
        if (!kMissing.count(m))
            test::fail(m + " isn't stood in for");
    for (const std::string &m : kMissing)
        if (!missing.count(m))
            test::fail(m + " is stood in for: take it out of the list");
}

// A program importing DirectDraw, naming two libraries (one in
// 16-bit characters) and a file that only ends as one does, and holding a
// class's ID and two interfaces'.
void testScanner() {
    std::vector<uint8_t> file;
    auto text = [&](const std::string &s, bool wide) {
        for (const char ch : s) {
            file.push_back(uint8_t(ch));
            if (wide)
                file.push_back(0);
        }
        file.insert(file.end(), 2, uint8_t(0));
    };
    text("Glide2x.dll", false);
    text("my_opengl32.dll", false);
    text("WinG32.dll", true);
    x86::Cpu cpu(1u << 20);
    const uint32_t at = 0x2000;
    for (const char *id : {"{9c59509a-39bd-11d1-8c4a-00c04fd930c5}", "{28801141-0000-0000-0000-000000000000}",
                           "{56a868b1-0ad4-11ce-b03a-0020af0ba770}", "{d1eb6d20-8923-11d0-9d97-00a0c90a43cb}"}) {
        x86::ComHost::writeGuid(cpu, at, id);
        file.push_back(1); // not aligned
        file.insert(file.end(), cpu.memory().data() + at, cpu.memory().data() + at + 16);
    }
    PeImage pe;
    pe.imports = {{"DDRAW.dll", {{"DirectDrawCreate"}, {"NoSuchFunction"}}}, {"KERNEL32.dll", {{"ExitProcess"}}}};
    const x86::MediaNeeds needs = x86::MediaScanner().scan(file, pe);

    using Have = x86::MediaNeeds::Have;
    std::map<std::string, x86::MediaNeeds::Library> libraries;
    for (const x86::MediaNeeds::Library &l : needs.libraries)
        libraries[l.dll] = l;
    CHECK(libraries.size() == 3);
    const x86::MediaNeeds::Library &ddraw = libraries["ddraw.dll"];
    CHECK(ddraw.imported && ddraw.have == Have::kYes && ddraw.functions.size() == 2);
    CHECK(ddraw.functions.size() == 2 && ddraw.functions[0].have == Have::kYes && ddraw.functions[1].have == Have::kNo);
    CHECK(!libraries["glide2x.dll"].imported && libraries["glide2x.dll"].have == Have::kYes);
    CHECK(libraries.count("wing32.dll") && !libraries["wing32.dll"].imported);
    std::map<std::string, Have> ids;
    for (const x86::MediaNeeds::Id &id : needs.ids)
        ids[id.name] = id.have;
    CHECK(ids.size() == 3 && ids.count("IMediaControl"));
    CHECK(ids["IDirectDraw4"] == Have::kYes && ids["CLSID_DirectPlay"] == Have::kYes);
}

// A program of DirectX 9's time: importing DirectInput 8, D3DX and Bink,
// naming Direct3D 9 in 16-bit characters as it loads it, holding DirectPlay
// 8's IDs and DirectInput 8's; what the loader would leave unbound of its
// imports; and a DLL that holds its own name.
void testScannerDirectX9() {
    std::vector<uint8_t> file;
    for (const char ch : std::string("\\d3d9.dll")) {
        file.push_back(uint8_t(ch));
        file.push_back(0);
    }
    file.insert(file.end(), 2, uint8_t(0));
    x86::Cpu cpu(1u << 20);
    const uint32_t at = 0x2000;
    for (const char *id : {"{286f484d-375e-4458-a272-b138e2f80a6a}", "{5102dacf-241b-11d3-aea7-006097b01411}",
                           "{bf798030-483a-4da2-aa99-5d64ed369700}", "{25e609e4-b259-11cf-bfc7-444553540000}"}) {
        x86::ComHost::writeGuid(cpu, at, id);
        file.insert(file.end(), cpu.memory().data() + at, cpu.memory().data() + at + 16);
    }
    PeImage pe;
    pe.imports = {{"DINPUT8.dll", {{"DirectInput8Create"}}},
                  {"d3dx9_27.dll", {{"D3DXCreateTextureFromFileInMemory"}}},
                  {"binkw32.dll", {{"_BinkOpen@8"}}},
                  {"KERNEL32.dll", {{"GetVersion"}, {"NoSuchFunction"}}},
                  {"MSVCRT.dll", {{"_setjmp3"}}},
                  {"kernel32", {{"ExitProcess"}}}};
    const x86::MediaScanner scanner;
    const x86::MediaNeeds needs = scanner.scan(file, pe);

    using Have = x86::MediaNeeds::Have;
    std::map<std::string, x86::MediaNeeds::Library> libraries;
    for (const x86::MediaNeeds::Library &l : needs.libraries)
        libraries[l.dll] = l;
    CHECK(libraries.size() == 4);
    const x86::MediaNeeds::Library &input = libraries["dinput8.dll"];
    CHECK(input.imported && input.have == Have::kYes && input.functions.size() == 1 &&
          input.functions[0].have == Have::kYes);
    CHECK(libraries.count("d3d9.dll") && !libraries["d3d9.dll"].imported && libraries["d3d9.dll"].have == Have::kYes);
    const x86::MediaNeeds::Library &d3dx = libraries["d3dx9_27.dll"];
    // D3DX9 is stood in for, but not its functions that need a device.
    CHECK(d3dx.imported && d3dx.have == Have::kYes && d3dx.functions.size() == 1 &&
          d3dx.functions[0].have == Have::kNo);
    CHECK(libraries["binkw32.dll"].imported && libraries["binkw32.dll"].have == Have::kYes &&
          libraries["binkw32.dll"].functions[0].have == Have::kYes);
    std::map<std::string, Have> ids;
    for (const x86::MediaNeeds::Id &id : needs.ids)
        ids[id.name] = id.have;
    CHECK(ids.size() == 4 && ids.count("CLSID_DirectPlay8Peer") && ids["CLSID_DirectPlay8Peer"] == Have::kNo);
    CHECK(ids.count("IDirectPlay8Peer") && ids["IDirectPlay8Peer"] == Have::kNo);
    CHECK(ids.count("IDirectInput8A") && ids["IDirectInput8A"] == Have::kYes);
    CHECK(ids.count("CLSID_DirectInput8") && ids["CLSID_DirectInput8"] == Have::kYes);

    // Each DLL once, in the program's order, KERNEL32's two lists as one
    // though one leaves out ".dll"; _setjmp3 is bound once a program
    // imports it.
    CHECK(needs.unbound.size() == 5);
    if (needs.unbound.size() == 5) {
        CHECK(needs.unbound[0].dll == "DINPUT8.dll" && needs.unbound[0].imports == 1 &&
              needs.unbound[0].functions.empty());
        CHECK(needs.unbound[1].functions == std::vector<std::string>{"D3DXCreateTextureFromFileInMemory"});
        CHECK(needs.unbound[3].dll == "KERNEL32.dll" && needs.unbound[3].imports == 3 &&
              needs.unbound[3].functions == std::vector<std::string>{"NoSuchFunction"});
        CHECK(needs.unbound[4].dll == "MSVCRT.dll" && needs.unbound[4].functions.empty());
    }

    // A DLL holds its own name: it isn't one it loads, with or without
    // ".dll", as the loader reads a name.
    const std::string name = "BINKW32.DLL";
    const std::vector<uint8_t> bink(name.begin(), name.end());
    PeImage self;
    CHECK(scanner.scan(bink, self).libraries.size() == 1);
    self.exportName = "binkw32.dll";
    CHECK(scanner.scan(bink, self).libraries.empty());
    self.exportName = "BinkW32";
    CHECK(scanner.scan(bink, self).libraries.empty());
}

// Each stand-in a host can ask for is in the scanner's process: an import
// of each, which only that one gives, isn't unbound. A stand-in before a
// loaded module's export, as the loader binds them, and a DLL named with no
// extension the same as one with.
void testScannerStandIns() {
    PeImage pe;
    pe.imports = {
        {"KERNEL32", {{"SetFileAttributesA"}, {"TlsAlloc"}, {"GetSystemTimeAsFileTime"}}}, // drives, threads, XP
        {"GDI32.dll", {{"Polyline"}}},                                                     // the era's GDI
        {"D3D8.dll", {{"Direct3DCreate8"}}},
        {"DINPUT8.dll", {{"DirectInput8Create"}}},
        {"DSOUND.dll", {{"DirectSoundCreate8"}}},
        {"WS2_32.dll", {{"WSAStartup"}}},
        {"MSVCR70.dll", {{"malloc"}}},
        {"MSVCR71.dll", {{"malloc"}}},
        {"MSVCP60.dll", {{"??0?$basic_ios@DU?$char_traits@D@std@@@std@@IAE@XZ"}}}, // Reluva's own image's export
        {"MSVCP71.dll", {{"??0?$basic_ios@DU?$char_traits@D@std@@@std@@IAE@XZ"}}}, // and the other's
        {"kernel32.dll", {{"NoSuchFunction"}}},
    };
    const x86::MediaNeeds needs = x86::MediaScanner().scan({}, pe);
    CHECK(needs.unbound.size() == pe.imports.size() - 1);
    for (const x86::MediaNeeds::Unbound &dll : needs.unbound) {
        const bool kernel = dll.dll == "KERNEL32";
        CHECK(dll.imports == (kernel ? 4u : 1u));
        CHECK(dll.functions == (kernel ? std::vector<std::string>{"NoSuchFunction"} : std::vector<std::string>{}));
    }
    using Have = x86::MediaNeeds::Have;
    std::map<std::string, x86::MediaNeeds::Library> libraries;
    for (const x86::MediaNeeds::Library &l : needs.libraries)
        libraries[l.dll] = l;
    // MSVCP60 and MSVCP71 are modules loaded, not stood in for; LoadLibrary
    // finds them.
    for (const char *dll : {"msvcp60.dll", "msvcp71.dll"})
        CHECK(libraries.count(dll) && libraries[dll].have == Have::kYes && libraries[dll].functions.size() == 1 &&
              libraries[dll].functions[0].have == Have::kYes);
    for (const char *dll : {"d3d8.dll", "dinput8.dll", "dsound.dll", "msvcr70.dll", "msvcr71.dll"})
        CHECK(libraries.count(dll) && libraries[dll].have == Have::kYes && libraries[dll].functions.size() == 1 &&
              libraries[dll].functions[0].have == Have::kYes);
}

const test::Suite kSuite("common.unit.media_libraries",
                         {{"missing methods", [](const std::filesystem::path &) { testMissingMethods(); }},
                          {"scanner", [](const std::filesystem::path &) { testScanner(); }},
                          {"scanner, DirectX 9's time", [](const std::filesystem::path &) { testScannerDirectX9(); }},
                          {"scanner, every stand-in", [](const std::filesystem::path &) { testScannerStandIns(); }}});

} // namespace
