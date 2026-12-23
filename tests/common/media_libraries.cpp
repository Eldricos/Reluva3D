// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The graphics, sound and input libraries given to the x86 emulator's
// programs: what a program needs of them (MediaScanner), and which methods
// of their COM interfaces would end a program's run.
//
//   reluva-tests common.unit.media_libraries

#include "common/pe.h"
#include "emulation/x86/com.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/media_needs.h"
#include "emulation/x86/win32.h"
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
const std::set<std::string> kMissing = {
    "IA3dMaterial::Duplicate",
    "IA3dMaterial::Load",
    "IA3dMaterial::Save",
    "IA3dMaterial::Serialize",
    "IA3dMaterial::UnSerialize",
    "IA3dSource::LoadWaveFile",
    "IDirect3DDevice2::AddViewport",
    "IDirect3DDevice2::Begin",
    "IDirect3DDevice2::BeginIndexed",
    "IDirect3DDevice2::DeleteViewport",
    "IDirect3DDevice2::End",
    "IDirect3DDevice2::GetCurrentViewport",
    "IDirect3DDevice2::GetLightState",
    "IDirect3DDevice2::GetStats",
    "IDirect3DDevice2::Index",
    "IDirect3DDevice2::NextViewport",
    "IDirect3DDevice2::SetCurrentViewport",
    "IDirect3DDevice2::SetLightState",
    "IDirect3DDevice2::SwapTextureHandles",
    "IDirect3DDevice2::Vertex",
    "IDirect3DDevice7::ComputeSphereVisibility",
    "IDirect3DDevice7::DrawIndexedPrimitiveStrided",
    "IDirect3DDevice7::DrawPrimitiveStrided",
    "IDirect3DDevice7::GetClipPlane",
    "IDirect3DDevice7::GetInfo",
    "IDirect3DDevice7::GetLight",
    "IDirect3DDevice7::SetClipPlane",
    "IDirect3DDevice::GetPickRecords",
    "IDirect3DDevice::NextViewport",
    "IDirect3DDevice::Pick",
    "IDirect3DRM2::CreateAnimation",
    "IDirect3DRM2::CreateAnimationSet",
    "IDirect3DRM2::CreateDevice",
    "IDirect3DRM2::CreateDeviceFromClipper",
    "IDirect3DRM2::CreateDeviceFromSurface",
    "IDirect3DRM2::CreateFace",
    "IDirect3DRM2::CreateMeshBuilder",
    "IDirect3DRM2::CreateObject",
    "IDirect3DRM2::CreateProgressiveMesh",
    "IDirect3DRM2::CreateShadow",
    "IDirect3DRM2::CreateTexture",
    "IDirect3DRM2::CreateUserVisual",
    "IDirect3DRM2::CreateWrap",
    "IDirect3DRM2::EnumerateObjects",
    "IDirect3DRM2::GetDevices",
    "IDirect3DRM2::GetNamedObject",
    "IDirect3DRM2::Load",
    "IDirect3DRM2::LoadTexture",
    "IDirect3DRM2::LoadTextureFromResource",
    "IDirect3DRM::CreateAnimation",
    "IDirect3DRM::CreateAnimationSet",
    "IDirect3DRM::CreateDevice",
    "IDirect3DRM::CreateDeviceFromClipper",
    "IDirect3DRM::CreateDeviceFromSurface",
    "IDirect3DRM::CreateFace",
    "IDirect3DRM::CreateMeshBuilder",
    "IDirect3DRM::CreateObject",
    "IDirect3DRM::CreateShadow",
    "IDirect3DRM::CreateTexture",
    "IDirect3DRM::CreateUserVisual",
    "IDirect3DRM::CreateWrap",
    "IDirect3DRM::EnumerateObjects",
    "IDirect3DRM::GetDevices",
    "IDirect3DRM::GetNamedObject",
    "IDirect3DRM::Load",
    "IDirect3DRM::LoadTexture",
    "IDirect3DRM::LoadTextureFromResource",
    "IDirect3DRMDevice2::GetTrianglesDrawn",
    "IDirect3DRMDevice2::GetViewports",
    "IDirect3DRMDevice2::GetWireframeOptions",
    "IDirect3DRMDevice2::Init",
    "IDirect3DRMDevice2::InitFromClipper",
    "IDirect3DRMDevice2::InitFromD3D",
    "IDirect3DRMDevice2::InitFromD3D2",
    "IDirect3DRMDevice2::InitFromSurface",
    "IDirect3DRMDevice::GetTrianglesDrawn",
    "IDirect3DRMDevice::GetViewports",
    "IDirect3DRMDevice::GetWireframeOptions",
    "IDirect3DRMDevice::Init",
    "IDirect3DRMDevice::InitFromClipper",
    "IDirect3DRMDevice::InitFromD3D",
    "IDirect3DRMFrame2::AddMoveCallback",
    "IDirect3DRMFrame2::AddMoveCallback2",
    "IDirect3DRMFrame2::DeleteMoveCallback",
    "IDirect3DRMFrame2::GetAxes",
    "IDirect3DRMFrame2::GetBox",
    "IDirect3DRMFrame2::GetBoxEnable",
    "IDirect3DRMFrame2::GetHierarchyBox",
    "IDirect3DRMFrame2::GetInheritAxes",
    "IDirect3DRMFrame2::GetMaterial",
    "IDirect3DRMFrame2::GetRotation",
    "IDirect3DRMFrame2::GetSceneBackgroundDepth",
    "IDirect3DRMFrame2::GetSceneFogParams",
    "IDirect3DRMFrame2::GetVelocity",
    "IDirect3DRMFrame2::Load",
    "IDirect3DRMFrame2::LookAt",
    "IDirect3DRMFrame2::Move",
    "IDirect3DRMFrame2::RayPick",
    "IDirect3DRMFrame2::Save",
    "IDirect3DRMFrame2::SetAxes",
    "IDirect3DRMFrame2::SetBox",
    "IDirect3DRMFrame2::SetBoxEnable",
    "IDirect3DRMFrame2::SetInheritAxes",
    "IDirect3DRMFrame2::SetMaterial",
    "IDirect3DRMFrame2::SetQuaternion",
    "IDirect3DRMFrame2::SetRotation",
    "IDirect3DRMFrame2::SetSceneBackgroundImage",
    "IDirect3DRMFrame2::SetVelocity",
    "IDirect3DRMFrame::AddMoveCallback",
    "IDirect3DRMFrame::DeleteMoveCallback",
    "IDirect3DRMFrame::GetRotation",
    "IDirect3DRMFrame::GetSceneBackgroundDepth",
    "IDirect3DRMFrame::GetSceneFogParams",
    "IDirect3DRMFrame::GetVelocity",
    "IDirect3DRMFrame::Load",
    "IDirect3DRMFrame::LookAt",
    "IDirect3DRMFrame::Move",
    "IDirect3DRMFrame::SetRotation",
    "IDirect3DRMFrame::SetSceneBackgroundImage",
    "IDirect3DRMFrame::SetVelocity",
    "IDirect3DRMTexture2::GenerateMIPMap",
    "IDirect3DRMTexture2::InitFromFile",
    "IDirect3DRMTexture2::InitFromImage",
    "IDirect3DRMTexture2::InitFromResource",
    "IDirect3DRMTexture2::InitFromResource2",
    "IDirect3DRMTexture::InitFromFile",
    "IDirect3DRMTexture::InitFromResource",
    "IDirect3DRMViewport::GetDirect3DViewport",
    "IDirect3DRMViewport::Init",
    "IDirect3DVertexBuffer7::ProcessVertices",
    "IDirect3DVertexBuffer7::ProcessVerticesStrided",
    "IDirect3DViewport2::GetBackgroundDepth",
    "IDirect3DViewport2::LightElements",
    "IDirect3DViewport2::NextLight",
    "IDirect3DViewport2::TransformVertices",
    "IDirect3DViewport::GetBackgroundDepth",
    "IDirect3DViewport::LightElements",
    "IDirect3DViewport::NextLight",
    "IDirect3DViewport::TransformVertices",
    "IDirectDraw2::DuplicateSurface",
    "IDirectDraw2::EnumSurfaces",
    "IDirectDraw2::GetGDISurface",
    "IDirectDraw4::DuplicateSurface",
    "IDirectDraw4::EnumSurfaces",
    "IDirectDraw4::GetGDISurface",
    "IDirectDraw4::GetSurfaceFromDC",
    "IDirectDraw7::DuplicateSurface",
    "IDirectDraw7::EnumSurfaces",
    "IDirectDraw7::EvaluateMode",
    "IDirectDraw7::GetGDISurface",
    "IDirectDraw7::GetSurfaceFromDC",
    "IDirectDraw7::StartModeTest",
    "IDirectDraw::DuplicateSurface",
    "IDirectDraw::EnumSurfaces",
    "IDirectDraw::GetGDISurface",
    "IDirectDrawClipper::GetClipList",
    "IDirectDrawClipper::SetClipList",
    "IDirectDrawPalette::Initialize",
    "IDirectDrawSurface2::AddOverlayDirtyRect",
    "IDirectDrawSurface2::BltBatch",
    "IDirectDrawSurface2::EnumAttachedSurfaces",
    "IDirectDrawSurface2::EnumOverlayZOrders",
    "IDirectDrawSurface2::GetClipper",
    "IDirectDrawSurface2::GetOverlayPosition",
    "IDirectDrawSurface2::Initialize",
    "IDirectDrawSurface2::SetOverlayPosition",
    "IDirectDrawSurface2::UpdateOverlay",
    "IDirectDrawSurface2::UpdateOverlayDisplay",
    "IDirectDrawSurface2::UpdateOverlayZOrder",
    "IDirectDrawSurface3::AddOverlayDirtyRect",
    "IDirectDrawSurface3::BltBatch",
    "IDirectDrawSurface3::EnumAttachedSurfaces",
    "IDirectDrawSurface3::EnumOverlayZOrders",
    "IDirectDrawSurface3::GetClipper",
    "IDirectDrawSurface3::GetOverlayPosition",
    "IDirectDrawSurface3::Initialize",
    "IDirectDrawSurface3::SetOverlayPosition",
    "IDirectDrawSurface3::SetSurfaceDesc",
    "IDirectDrawSurface3::UpdateOverlay",
    "IDirectDrawSurface3::UpdateOverlayDisplay",
    "IDirectDrawSurface3::UpdateOverlayZOrder",
    "IDirectDrawSurface4::AddOverlayDirtyRect",
    "IDirectDrawSurface4::BltBatch",
    "IDirectDrawSurface4::EnumAttachedSurfaces",
    "IDirectDrawSurface4::EnumOverlayZOrders",
    "IDirectDrawSurface4::FreePrivateData",
    "IDirectDrawSurface4::GetClipper",
    "IDirectDrawSurface4::GetOverlayPosition",
    "IDirectDrawSurface4::GetPrivateData",
    "IDirectDrawSurface4::Initialize",
    "IDirectDrawSurface4::SetOverlayPosition",
    "IDirectDrawSurface4::SetPrivateData",
    "IDirectDrawSurface4::SetSurfaceDesc",
    "IDirectDrawSurface4::UpdateOverlay",
    "IDirectDrawSurface4::UpdateOverlayDisplay",
    "IDirectDrawSurface4::UpdateOverlayZOrder",
    "IDirectDrawSurface7::AddOverlayDirtyRect",
    "IDirectDrawSurface7::BltBatch",
    "IDirectDrawSurface7::EnumAttachedSurfaces",
    "IDirectDrawSurface7::EnumOverlayZOrders",
    "IDirectDrawSurface7::FreePrivateData",
    "IDirectDrawSurface7::GetClipper",
    "IDirectDrawSurface7::GetOverlayPosition",
    "IDirectDrawSurface7::GetPrivateData",
    "IDirectDrawSurface7::Initialize",
    "IDirectDrawSurface7::SetOverlayPosition",
    "IDirectDrawSurface7::SetPrivateData",
    "IDirectDrawSurface7::SetSurfaceDesc",
    "IDirectDrawSurface7::UpdateOverlay",
    "IDirectDrawSurface7::UpdateOverlayDisplay",
    "IDirectDrawSurface7::UpdateOverlayZOrder",
    "IDirectDrawSurface::AddOverlayDirtyRect",
    "IDirectDrawSurface::BltBatch",
    "IDirectDrawSurface::EnumAttachedSurfaces",
    "IDirectDrawSurface::EnumOverlayZOrders",
    "IDirectDrawSurface::GetClipper",
    "IDirectDrawSurface::GetOverlayPosition",
    "IDirectDrawSurface::Initialize",
    "IDirectDrawSurface::SetOverlayPosition",
    "IDirectDrawSurface::UpdateOverlay",
    "IDirectDrawSurface::UpdateOverlayDisplay",
    "IDirectDrawSurface::UpdateOverlayZOrder",
    "IDirectInput2A::FindDevice",
    "IDirectInput7A::FindDevice",
    "IDirectInputDevice2A::CreateEffect",
    "IDirectInputDevice2A::EnumCreatedEffectObjects",
    "IDirectInputDevice2A::EnumEffects",
    "IDirectInputDevice2A::EnumObjects",
    "IDirectInputDevice2A::Escape",
    "IDirectInputDevice2A::GetEffectInfo",
    "IDirectInputDevice2A::GetForceFeedbackState",
    "IDirectInputDevice2A::GetObjectInfo",
    "IDirectInputDevice2A::RunControlPanel",
    "IDirectInputDevice2A::SendDeviceData",
    "IDirectInputDevice2A::SendForceFeedbackCommand",
    "IDirectInputDevice7A::CreateEffect",
    "IDirectInputDevice7A::EnumCreatedEffectObjects",
    "IDirectInputDevice7A::EnumEffects",
    "IDirectInputDevice7A::EnumEffectsInFile",
    "IDirectInputDevice7A::EnumObjects",
    "IDirectInputDevice7A::Escape",
    "IDirectInputDevice7A::GetEffectInfo",
    "IDirectInputDevice7A::GetForceFeedbackState",
    "IDirectInputDevice7A::GetObjectInfo",
    "IDirectInputDevice7A::RunControlPanel",
    "IDirectInputDevice7A::SendDeviceData",
    "IDirectInputDevice7A::SendForceFeedbackCommand",
    "IDirectInputDevice7A::WriteEffectToFile",
    "IDirectInputDeviceA::EnumObjects",
    "IDirectInputDeviceA::GetObjectInfo",
    "IDirectInputDeviceA::RunControlPanel",
};

// A program with every library, and one of each object they make.
struct Objects {
    x86::Cpu cpu{48u << 20};
    x86::Win32Process process{cpu};
    x86::MediaLibraries media{process, [] {
                                  x86::MediaLibraries::Machine every;
                                  every.a3d = true;
                                  return every;
                              }()};
    std::map<std::string, uint32_t> pointers; // an interface's name -> a pointer to one
    uint32_t out = memory(4);

    uint32_t memory(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        std::memset(cpu.memory().data() + a, 0, size);
        return a;
    }
    uint32_t guid(const std::string &g) {
        const uint32_t a = memory(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    }
    // A method's name, "Interface::Method"; empty past the vtable's end.
    std::string method(uint32_t pointer, uint32_t index) const {
        const std::string *name = cpu.nativeName(cpu.read32(cpu.read32(pointer) + 4 * index));
        return name ? *name : std::string();
    }
    std::string interfaceOf(uint32_t pointer) const {
        const std::string first = method(pointer, 0);
        return first.substr(0, first.find("::"));
    }
    // Calls a method by its name; its result, or all ones if the call failed.
    uint32_t call(uint32_t pointer, const std::string &name, std::vector<uint32_t> args) {
        args.insert(args.begin(), pointer);
        const std::string in = interfaceOf(pointer);
        uint32_t r = 0xffffffffu;
        for (uint32_t i = 0; method(pointer, i).rfind(in + "::", 0) == 0; ++i)
            if (method(pointer, i) == in + "::" + name) {
                CHECK(!cpu.call(cpu.read32(cpu.read32(pointer) + 4 * i), args, r));
                return r;
            }
        test::fail(in + " has no " + name);
        return r;
    }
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

        makeRetained(d3d2, device2, drawnTo);
        makeSound();
        makeInput();

        const uint32_t play = memory(16);
        x86::ComHost::writeGuid(cpu, play, "{d1eb6d20-8923-11d0-9d97-00a0c90a43cb}");
        function("ole32.dll", "CoCreateInstance", {play, 0, 1, guid("{2b74f7c0-9154-11cf-a9cd-00aa006886e3}"), out});
        function("DPLAYX.dll", "DirectPlayLobbyCreateA", {0, out, 0, 0, 0});

        const uint32_t a3d = function("ole32.dll", "CoCreateInstance",
                                      {guid("{92fa2c24-253c-11d2-90fb-006008a1f441}"), 0, 1,
                                       guid("{9ae07221-8ac4-11d3-b6aa-00600879f3ee}"), out});
        make(a3d, "NewSource", {1}, 1);
        make(pointers.at("IA3dGeom"), "NewMaterial", {}, 0);
    }

    void makeRetained(uint32_t d3d2, uint32_t device2, uint32_t pixels) {
        function("d3drm.dll", "Direct3DRMCreate", {out});
        const uint32_t rm = pointers.at("IDirect3DRM2");
        const uint32_t scene = make(rm, "CreateFrame", {0}, 1);
        make(rm, "CreateFrame", {scene}, 1);
        make(rm, "CreateLight", {0, 0xffffff}, 2);
        make(rm, "CreateMaterial", {0}, 1);
        make(rm, "CreateMesh", {}, 0);
        make(rm, "CreateTextureFromSurface", {pixels}, 1);
        const uint32_t device = make(rm, "CreateDeviceFromD3D", {d3d2, device2}, 2);
        const uint32_t viewport = make(rm, "CreateViewport", {device, scene, 0, 0, 64, 48}, 6);
        make(scene, "GetChildren", {}, 0);
        make(scene, "GetLights", {}, 0);
        make(scene, "GetVisuals", {}, 0);
        make(viewport, "Pick", {32, 24}, 2);
    }

    void makeSound() {
        const uint32_t sound = function("DSOUND.dll", "DirectSoundCreate", {0, out, 0});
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
        cpu.write32(desc + 4, 0x10);
        cpu.write32(desc + 8, 800);
        cpu.write32(desc + 16, format);
        make(sound, "CreateSoundBuffer", {desc, 0}, 1);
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

const test::Suite kSuite("common.unit.media_libraries",
                         {{"missing methods", [](const std::filesystem::path &) { testMissingMethods(); }},
                          {"scanner", [](const std::filesystem::path &) { testScanner(); }}});

} // namespace
