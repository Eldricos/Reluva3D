// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The compatibility scan (docs/common/x86/windows-needs.md), on small PE
// images made here in a folder of their own: where each import is found,
// the parts a host turns on, the game's own DLLs, the hints from IDs and
// named libraries, and the verdicts.
//
//   reluva-tests common.unit.windows_needs

#include "emulation/x86/media_needs.h"
#include "emulation/x86/windows_needs.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using Needs = x86::WindowsNeeds;
using Source = Needs::Source;

struct Folder {
    std::filesystem::path root = std::filesystem::temp_directory_path() / "reluva-windows-needs";
    Folder() {
        std::filesystem::remove_all(root);
        std::filesystem::create_directories(root);
    }
    ~Folder() {
        std::error_code e;
        std::filesystem::remove_all(root, e);
    }
    std::filesystem::path put(const std::string &name, const std::vector<uint8_t> &bytes) const {
        std::ofstream(root / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        return root / name;
    }
};

std::vector<uint8_t> program(const std::vector<std::pair<std::string, std::vector<std::string>>> &imports,
                             const std::vector<uint8_t> &data = {}) {
    test::TestPe pe;
    pe.dll = false;
    pe.base = 0x400000;
    pe.imports = imports;
    pe.code = data;
    return test::writePe(pe);
}

const Needs::Import *imported(const Needs &needs, const std::string &name) {
    for (const Needs::Import &i : needs.imports)
        if (i.name == name)
            return &i;
    return nullptr;
}

bool found(const Needs &needs, const std::string &name, Source source, const std::string &part = "") {
    const Needs::Import *i = imported(needs, name);
    return i && i->source == source && i->part == part;
}

// Every place an import can be found.
void testImports() {
    Folder folder;
    test::TestPe game;
    game.code = {0xb8, 7, 0, 0, 0, 0xc3};
    game.exports = {{"Seven", 1, 0, ""}};
    game.exportName = "GAME.dll";
    game.imports = {{"KERNEL32.dll", {"GetVersion"}}};
    folder.put("GAME.dll", test::writePe(game));
    const auto exe = folder.put("game.exe", program({{"KERNEL32.dll", {"GetTickCount", "CreateThread"}},
                                                     {"d3d8.dll", {"Direct3DCreate8"}},
                                                     {"GAME.dll", {"Seven", "Eight"}},
                                                     {"NOWHERE.dll", {"Anything"}},
                                                     {"USER32.dll", {"NoSuchFunction"}}}));
    const x86::WindowsScanner scanner;
    const Needs needs = scanner.scan(exe);
    CHECK(needs.refusal.empty());
    CHECK(found(needs, "GetTickCount", Source::kAlways));
    CHECK(found(needs, "CreateThread", Source::kPart, "useHostThreads()"));
    CHECK(found(needs, "Direct3DCreate8", Source::kPart, "Machine::directX8"));
    CHECK(found(needs, "Seven", Source::kGame, "GAME.dll"));
    CHECK(found(needs, "Eight", Source::kMissing, "GAME.dll"));
    CHECK(found(needs, "NoSuchFunction", Source::kMissing));
    CHECK(found(needs, "GetVersion", Source::kAlways));
    CHECK(imported(needs, "GetVersion")->module == "GAME.dll");
    CHECK(needs.modules == std::vector<std::string>{"GAME.dll"});
    CHECK(needs.missingDlls == std::vector<std::string>{"NOWHERE.dll"});
    // In the scanner's order.
    CHECK(needs.parts == std::vector<std::string>({"useHostThreads()", "Machine::directX8"}));
    CHECK(needs.verdict() == Needs::Verdict::kGaps);
    const std::vector<std::string> parts = scanner.partNames();
    CHECK(std::find(parts.begin(), parts.end(), "provideXpCalls()") != parts.end());
}

// The hints: IDs, Direct3D's device types, libraries named in data. The
// verdict goes by the imports alone.
void testHints() {
    Folder folder;
    std::vector<uint8_t> data;
    for (const char *guid : {"{f5049e77-4861-11d2-a407-00a0c90629a8}",    // IDirect3D7
                             "{84e63de0-46aa-11cf-816f-0000c020156e}",    // IDirect3DHALDevice
                             "{00000000-0000-0000-0000-00000000beef}"}) { // nothing known
        const std::string bytes = x86::guidBytes(guid);
        data.insert(data.end(), bytes.begin(), bytes.end());
    }
    for (const std::string text : {"glide2x.dll", "a3d.dll", "notglide2x.dll"})
        data.insert(data.end(), text.begin(), text.end() + 1);
    const auto exe = folder.put("game.exe", program({{"KERNEL32.dll", {"GetTickCount"}}}, data));
    const Needs needs = x86::WindowsScanner().scan(exe);
    CHECK(needs.ids.size() == 1 && needs.ids[0].name == "IDirect3D7" && needs.ids[0].source == Source::kAlways);
    CHECK(needs.devices == std::vector<std::string>{"IDirect3DHALDevice"});
    CHECK(needs.libraries.size() == 2);
    const auto library = [&](const std::string &dll) {
        return std::find_if(needs.libraries.begin(), needs.libraries.end(),
                            [&](const Needs::Named &n) { return n.name == dll; });
    };
    CHECK(library("glide2x.dll") != needs.libraries.end() && library("glide2x.dll")->source == Source::kPart &&
          library("glide2x.dll")->part == "Machine::voodoo");
    CHECK(library("a3d.dll") != needs.libraries.end());
    CHECK(needs.parts.empty()); // the hints name their parts, and don't add to these
    CHECK(needs.verdict() == Needs::Verdict::kNothingMissing);
}

std::vector<uint8_t> holding(const std::vector<std::string> &guids, const std::vector<std::string> &texts) {
    std::vector<uint8_t> data;
    for (const std::string &guid : guids) {
        const std::string bytes = x86::guidBytes(guid);
        data.insert(data.end(), bytes.begin(), bytes.end());
    }
    for (const std::string &text : texts)
        data.insert(data.end(), text.begin(), text.end() + 1);
    return data;
}

std::vector<uint8_t> library(const std::string &name,
                             const std::vector<std::pair<std::string, std::vector<std::string>>> &imports,
                             const std::vector<uint8_t> &data = {}) {
    test::TestPe pe;
    pe.exportName = name;
    pe.imports = imports;
    pe.code = data.empty() ? std::vector<uint8_t>{0xc3} : data;
    return test::writePe(pe);
}

// The renderers a program offers: its own, by the newest Direct3D it
// holds; and those of the DLLs beside it that it names in its data or an
// .ini file names. Its own DirectDraw is software only where nothing
// offers 3D; a DLL nothing names, or one stood in for, isn't looked at.
void testRenderers() {
    const x86::WindowsScanner scanner;
    {
        Folder folder;
        folder.put("glided.dll",
                   library("glided.dll", {{"KERNEL32.dll", {"GetTickCount"}}}, holding({}, {"glide2x.dll"})));
        folder.put("gldrv.dll",
                   library("gldrv.dll", {{"KERNEL32.dll", {"GetTickCount"}}}, holding({}, {"OPENGL32.DLL"})));
        folder.put("soft.dll", library("soft.dll", {{"DDRAW.dll", {"DirectDrawCreate"}}}));
        folder.put("unnamed.dll", library("unnamed.dll", {{"d3d8.dll", {"Direct3DCreate8"}}}));
        folder.put("glide2x.dll", library("glide2x.dll", {{"KERNEL32.dll", {"GetTickCount"}}}));
        const std::string ini = "[Engine]\nRenderDevice=GLDrv.GLRenderDevice\n";
        folder.put("game.ini", std::vector<uint8_t>(ini.begin(), ini.end()));
        const auto exe =
            folder.put("game.exe", program({{"DDRAW.dll", {"DirectDrawCreate"}}},
                                           holding({"{6aae1ec1-662a-11d0-889d-00aa00bbb76a}",  // IDirect3D2
                                                    "{bb223240-e72b-11d0-a9b4-00aa00c0993e}"}, // IDirect3D3
                                                   {"glided.dll", "soft.dll", "glide2x.dll"})));
        const Needs needs = scanner.scan(exe);
        const auto r = [&](size_t i) {
            const Needs::Renderer &x = needs.renderers[i];
            return x.api + "/" + x.what + "/" + x.module + "/" + x.why;
        };
        CHECK(needs.renderers.size() == 5);
        if (needs.renderers.size() == 5) {
            CHECK(r(0) == "glide/Glide 2/game.exe/names glide2x.dll");
            CHECK(r(1) == "direct3d/Direct3D 6/game.exe/holds IDirect3D3");
            CHECK(r(2) == "opengl/OpenGL/gldrv.dll/names opengl32.dll");
            CHECK(r(3) == "glide/Glide 2/glided.dll/names glide2x.dll");
            CHECK(r(4) == "software/DirectDraw/soft.dll/imports ddraw.dll");
        }
    }
    {
        Folder folder;
        const auto exe =
            folder.put("flight.exe", program({{"DDRAW.dll", {"DirectDrawCreate"}}}, holding({}, {"wing32.dll"})));
        const Needs needs = scanner.scan(exe);
        CHECK(needs.renderers.size() == 2 && needs.renderers[0].what == "DirectDraw" &&
              needs.renderers[0].api == "software" && needs.renderers[0].why == "imports ddraw.dll" &&
              needs.renderers[1].what == "WinG" && needs.renderers[1].why == "names wing32.dll");
    }
    {
        Folder folder;
        const auto exe =
            folder.put("ut.exe", program({{"d3d8.dll", {"Direct3DCreate8"}}},
                                         holding({"{1dd9e8da-1c77-4d40-b0cf-98fefdff9512}"}, {}))); // IDirect3D8
        const Needs needs = scanner.scan(exe);
        CHECK(needs.renderers.size() == 1 && needs.renderers[0].what == "Direct3D 8" &&
              needs.renderers[0].why == "imports d3d8.dll");
    }
}

// What isn't a missing function: a loop of the game's DLLs, delay-loaded
// imports aren't made here; and what isn't hosted at all.
void testGapsAndRefusals() {
    Folder folder;
    test::TestPe ping;
    ping.exportName = "PING.dll";
    ping.imports = {{"PONG.dll", {"Pong"}}};
    folder.put("PING.dll", test::writePe(ping));
    test::TestPe pong;
    pong.exportName = "PONG.dll";
    pong.imports = {{"PING.dll", {"Ping"}}};
    folder.put("PONG.dll", test::writePe(pong));
    const x86::WindowsScanner scanner;
    const Needs loop = scanner.scan(folder.put("game.exe", program({{"PING.dll", {"Ping"}}})));
    CHECK(loop.gaps.size() == 1 && loop.gaps[0].find("loop") != std::string::npos);
    CHECK(loop.verdict() == Needs::Verdict::kGaps);

    const Needs dll = scanner.scan(folder.root / "PING.dll");
    CHECK(dll.verdict() == Needs::Verdict::kNotHosted && dll.refusal == "a DLL, not a program");
    std::vector<uint8_t> dos(64, 0);
    dos[0] = 'M';
    dos[1] = 'Z';
    const Needs dosProgram = scanner.scan(folder.put("dos.exe", dos));
    CHECK(dosProgram.verdict() == Needs::Verdict::kNotHosted && dosProgram.refusal.find("DOS") != std::string::npos);
    const Needs text = scanner.scan(folder.put("readme.exe", {'h', 'i'}));
    CHECK(text.refusal == "it isn't a program");
    CHECK(scanner.scan(folder.root / "none.exe").refusal == "it can't be read");
}

// The instruction sets in a program's code: what its paths reach, by a
// call, a callback pushed, a jump table; not what only the sweep finds (code
// nothing reaches, constants after a function read by FLD).
void testInstructions() {
    // At 0x401000, padded with NOPs so the sweep keeps its place.
    std::vector<uint8_t> code(0x85, 0x90);
    auto put = [&](size_t at, std::vector<uint8_t> bytes) {
        std::copy(bytes.begin(), bytes.end(), code.begin() + long(at));
    };
    put(0x00, {0xe8, 0x1b, 0, 0, 0});                   // call 0x401020
    put(0x05, {0x68, 0x30, 0x10, 0x40, 0});             // push 0x401030, a callback
    put(0x0a, {0xff, 0x24, 0x85, 0x70, 0x10, 0x40, 0}); // jmp dword ptr [eax*4 + 0x401070]
    put(0x11, {0x0f, 0x28, 0xc1, 0xc3});                // movaps xmm0, xmm1, which nothing reaches
    put(0x20, {0xdd, 0x05, 0x80, 0x10, 0x40, 0});       // fld qword ptr [0x401080]
    put(0x26, {0x0f, 0x6f, 0xc1, 0xc3});                // movq mm0, mm1
    put(0x30, {0x66, 0x0f, 0x6f, 0xc1, 0xc3});          // movdqa xmm0, xmm1
    put(0x40, {0x0f, 0x0f, 0xc1, 0x9e, 0xc3});          // pfadd mm0, mm1
    put(0x70, {0x40, 0x10, 0x40, 0});                   // the jump table: 0x401040, then not code
    put(0x80, {0xf2, 0x0f, 0x7c, 0xc1, 0xc3});          // the constant, as haddps
    test::TestPe pe;
    pe.dll = false;
    pe.base = 0x400000;
    pe.entry = 0;
    pe.code = code;
    pe.relocations = {0x06, 0x0d, 0x22, 0x70};
    using S = x86::InstructionSet;
    auto use = [](const x86::InstructionScan &scan, S set) {
        for (const x86::InstructionScan::Use &u : scan.uses)
            if (u.set == set)
                return u;
        return x86::InstructionScan::Use{set};
    };
    Folder folder;
    const x86::WindowsScanner scanner;
    const Needs needs = scanner.scan(folder.put("scan.exe", test::writePe(pe)));
    CHECK(needs.instructions.size() == 1 && needs.instructions[0].module == "scan.exe");
    const x86::InstructionScan &scan = needs.instructions[0].scan;
    CHECK(use(scan, S::kMmx).reached == 1 && use(scan, S::kMmx).firstReached == 0x401026);
    CHECK(use(scan, S::kSse2).reached == 1);
    CHECK(use(scan, S::k3dNow).reached == 1);
    CHECK(use(scan, S::kSse).reached == 0 && use(scan, S::kSse).swept == 1 &&
          use(scan, S::kSse).firstSwept == 0x401011);
    CHECK(use(scan, S::kSse3).reached == 0 && use(scan, S::kSse3).swept == 1);
    CHECK(!scan.stopped && scan.reachedTotal < scan.sweptTotal);
    CHECK(x86::processorRuns(S::kMmx) && !x86::processorRuns(S::kSse));

    // Without relocations, the jump table is still read by its jump, but
    // the callback pushed isn't known for an address.
    pe.relocations.clear();
    const Needs bare = scanner.scan(folder.put("bare.exe", test::writePe(pe)));
    CHECK(use(bare.instructions[0].scan, S::k3dNow).reached == 1);
    CHECK(use(bare.instructions[0].scan, S::kSse2).reached == 0 && use(bare.instructions[0].scan, S::kSse2).swept == 1);
}

const test::Suite kSuite("common.unit.windows_needs",
                         {
                             {"imports", [](const std::filesystem::path &) { testImports(); }},
                             {"hints", [](const std::filesystem::path &) { testHints(); }},
                             {"renderers", [](const std::filesystem::path &) { testRenderers(); }},
                             {"gaps and refusals", [](const std::filesystem::path &) { testGapsAndRefusals(); }},
                             {"instructions", [](const std::filesystem::path &) { testInstructions(); }},
                         });

} // namespace
