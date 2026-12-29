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

const test::Suite kSuite("common.unit.windows_needs",
                         {
                             {"imports", [](const std::filesystem::path &) { testImports(); }},
                             {"hints", [](const std::filesystem::path &) { testHints(); }},
                             {"gaps and refusals", [](const std::filesystem::path &) { testGapsAndRefusals(); }},
                         });

} // namespace
