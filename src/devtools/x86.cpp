// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's shared commands for Windows programs: reading them, and running
// them in the x86 interpreter.

#include "devtools/tool.h"

#include "common/ne.h"
#include "common/pe.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/disasm.h"
#include "common/text.h"
#include "emulation/x86/media_needs.h"
#include "emulation/x86/windows_needs.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;

// What a Windows executable or DLL holds and needs (for working out how
// native game code such as Elite Force's single player DLLs could run):
// its sections, exports, imports and relocations.
int cmdPeInfo(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool pe-info <file.dll|file.exe> [-all]\n");
        return 2;
    }
    Bytes d;
    if (!readFile(argv[2], d))
        return 1;
    const bool all = argc > 3 && std::strcmp(argv[3], "-all") == 0;
    reluva::PeImage pe;
    if (reluva::Error err = reluva::parsePe(d, pe)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    std::printf("machine 0x%x (%s), %s, characteristics 0x%x (%s), linker %s, built %u (unix time)\n", pe.machine,
                pe.machine == 0x14c    ? "x86"
                : pe.machine == 0x8664 ? "x86-64"
                                       : "other",
                pe.pe32Plus ? "PE32+" : "PE32", pe.characteristics,
                (pe.characteristics & 0x2000) ? "DLL" : "executable", pe.linkerVersion.c_str(), pe.timestamp);
    std::printf("image base 0x%llx, size 0x%x, entry point RVA 0x%x, subsystem %u (2 GUI, 3 console)\n",
                static_cast<unsigned long long>(pe.imageBase), pe.imageSize, pe.entryPoint, pe.subsystem);
    std::printf("relocations: %u%s; TLS: %s", pe.relocationCount,
                pe.relocationCount ? " (can load at another address)" : " (fixed address)", pe.hasTls ? "yes" : "no");
    for (const std::string &o : pe.otherDirectories)
        std::printf("; %s", o.c_str());
    if (pe.tls) {
        const reluva::PeImage::Tls &t = *pe.tls;
        std::printf("\nTLS template 0x%llx-0x%llx (%llu bytes), zero fill %u, alignment %u, index at 0x%llx, "
                    "callbacks at 0x%llx:",
                    static_cast<unsigned long long>(t.start), static_cast<unsigned long long>(t.end),
                    static_cast<unsigned long long>(t.end - t.start), t.zeroFill, t.alignment(),
                    static_cast<unsigned long long>(t.index), static_cast<unsigned long long>(t.callbacks));
        for (uint64_t f : t.callbackList)
            std::printf(" 0x%llx", static_cast<unsigned long long>(f));
        if (t.callbackList.empty())
            std::printf(" none");
    }
    std::printf("\n\nsections:\n");
    for (const auto &sec : pe.sections)
        std::printf("  %-8s rva 0x%06x size 0x%06x file 0x%06x+0x%06x %s%s%s%s\n", sec.name.c_str(), sec.virtualAddress,
                    sec.virtualSize, sec.rawOffset, sec.rawSize, (sec.characteristics & 0x20000000) ? "exec " : "",
                    (sec.characteristics & 0x40000000) ? "read " : "",
                    (sec.characteristics & 0x80000000) ? "write " : "",
                    (sec.characteristics & 0x80) ? "(zero-filled)" : "");
    std::printf("\nexports (%s): %zu\n", pe.exportName.c_str(), pe.exports.size());
    for (const auto &x : pe.exports)
        std::printf("  %4u %-40s rva 0x%06x%s%s\n", x.ordinal, x.name.empty() ? "(by ordinal)" : x.name.c_str(), x.rva,
                    x.forwarder.empty() ? "" : " -> ", x.forwarder.c_str());
    size_t total = 0;
    for (const auto &dll : pe.imports)
        total += dll.functions.size();
    std::printf("\nimports: %zu functions from %zu DLLs\n", total, pe.imports.size());
    for (const auto &dll : pe.imports) {
        std::printf("  %s: %zu\n", dll.name.c_str(), dll.functions.size());
        std::string line;
        for (const auto &f : dll.functions) {
            const std::string n = f.name.empty() ? "#" + std::to_string(f.ordinal) : f.name;
            if (line.size() + n.size() > 100) {
                std::printf("    %s\n", line.c_str());
                line.clear();
            }
            line += (line.empty() ? "" : " ") + n;
        }
        if (!line.empty())
            std::printf("    %s\n", line.c_str());
    }
    (void)all;
    return 0;
}

// Instructions of a Windows executable or DLL from an address (as loaded
// at its own base), for studying a game's code.
int cmdPeDisasm(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool pe-disasm <file.dll|file.exe> <address> [count]\n");
        return 2;
    }
    Bytes d;
    if (!readFile(argv[2], d))
        return 1;
    reluva::PeImage pe;
    if (reluva::Error err = reluva::parsePe(d, pe)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    uint32_t address = uint32_t(std::strtoul(argv[3], nullptr, 0));
    const int count = argc > 4 ? std::atoi(argv[4]) : 32;
    for (int n = 0; n < count; ++n) {
        const uint32_t rva = address - uint32_t(pe.imageBase);
        const auto sec = std::find_if(pe.sections.begin(), pe.sections.end(), [&](const auto &s) {
            return rva >= s.virtualAddress && rva < s.virtualAddress + std::max(s.virtualSize, s.rawSize);
        });
        if (sec == pe.sections.end() || rva - sec->virtualAddress >= sec->rawSize) {
            std::fprintf(stderr, "0x%08x isn't in the file's sections\n", address);
            return 1;
        }
        const size_t at = size_t(sec->rawOffset + (rva - sec->virtualAddress));
        const size_t left =
            std::min<size_t>(d.size() - std::min(at, d.size()), sec->rawSize - (rva - sec->virtualAddress));
        const reluva::x86::Instruction i = reluva::x86::disassemble(d.data() + at, left, address);
        std::printf("%08x  %-6s %s\n", address, i.valid ? i.mnemonic.c_str() : "db", i.operands.c_str());
        address += uint32_t(std::max(i.size, 1));
    }
    return 0;
}

// Loads a 32-bit Windows DLL into the x86 interpreter, runs its start-up
// (DllMain, its C runtime's initialisation) and, if asked, one of its
// exports: to see how far emulation gets with a game's DLL and what it
// calls. "table" as an argument passes a table of functions that report
// their calls (an engine's import table, as GetGameAPI takes).
int cmdX86Run(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool x86-run <file.dll> [-call Export [arg|table]...] [-table slots]\n"
                             "                           [-limit instructions] [-trace count] [-memory MB]\n");
        return 2;
    }
    std::string exportName;
    std::vector<std::string> callArgs;
    int tableSlots = 128;
    int traceCount = 16;
    uint64_t limit = 2000000000ull;
    uint32_t memoryMb = 512;
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        if (arg == "-call" && a + 1 < argc) {
            exportName = argv[++a];
            while (a + 1 < argc && argv[a + 1][0] != '-')
                callArgs.push_back(argv[++a]);
        } else if (arg == "-table" && a + 1 < argc)
            tableSlots = std::atoi(argv[++a]);
        else if (arg == "-limit" && a + 1 < argc)
            limit = std::strtoull(argv[++a], nullptr, 0);
        else if (arg == "-trace" && a + 1 < argc)
            traceCount = std::atoi(argv[++a]);
        else if (arg == "-memory" && a + 1 < argc)
            memoryMb = uint32_t(std::atoi(argv[++a]));
    }
    Bytes file;
    if (!readFile(argv[2], file))
        return 1;
    reluva::x86::Cpu cpu(std::min<uint32_t>(memoryMb, 3072) << 20);
    cpu.setInstructionLimit(limit);
    reluva::x86::Win32Process process(cpu);
    process.output = [](const std::string &text) { std::printf("[program] %s\n", text.c_str()); };

    // The last instructions run, to show where a failure happened.
    std::vector<uint32_t> recent(size_t(std::max(traceCount, 1)));
    size_t recentAt = 0;
    cpu.trace = [&](reluva::x86::Cpu &c) { recent[recentAt++ % recent.size()] = c.eip; };
    auto failed = [&](const reluva::Error &e) {
        std::printf("failed: %s\nlast instructions:", e.message.c_str());
        for (size_t i = recentAt > recent.size() ? recentAt - recent.size() : 0; i < recentAt; ++i)
            std::printf(" %08x", recent[i % recent.size()]);
        std::printf("\n");
        return 1;
    };

    const std::string name = std::filesystem::path(argv[2]).filename().string();
    const reluva::x86::Win32Process::Module *m = nullptr;
    if (reluva::Error e = process.load(name, file, m)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    std::printf("%s loaded at 0x%08x (asked for 0x%08x), %u bytes\n", name.c_str(), m->base,
                uint32_t(m->image.imageBase), m->size);
    for (const std::string &missing : process.missingImports())
        std::printf("  not stood in for: %s\n", missing.c_str());
    uint64_t before = cpu.executed();
    if (reluva::Error e = process.attach(*m))
        return failed(e);
    std::printf("start-up (DllMain) done: %llu instructions\n", (unsigned long long)(cpu.executed() - before));
    if (exportName.empty())
        return 0;

    const uint32_t address = m->exportAddress(exportName);
    if (!address) {
        std::fprintf(stderr, "%s has no export %s\n", name.c_str(), exportName.c_str());
        return 1;
    }
    // The table: each slot a function that prints its call.
    int reported = 0;
    const uint32_t table = process.memory().alloc(uint32_t(tableSlots) * 4);
    for (int i = 0; i < tableSlots; ++i) {
        const uint32_t fn = cpu.addNative("table[" + std::to_string(i) + "]", [i, &reported](reluva::x86::Cpu &c) {
            if (reported++ < 500) {
                // Arguments as numbers, or as text where they point at some.
                std::string args;
                for (int n = 0; n < 4; ++n) {
                    const uint32_t v = c.arg(n);
                    const std::string text = c.string(v, 80);
                    const bool printable =
                        text.size() >= 2 && std::all_of(text.begin(), text.end(), [](char ch) {
                            return ch == '\n' || ch == '\t' || (uint8_t(ch) >= 32 && uint8_t(ch) < 127);
                        });
                    char buf[24];
                    std::snprintf(buf, sizeof buf, "0x%x", v);
                    args += (n ? ", " : "") + (printable ? std::string(buf) + " \"" + text + "\"" : std::string(buf));
                }
                std::printf("  table[%d](%s) from 0x%08x\n", i, args.c_str(), c.read32(c.reg[reluva::x86::Cpu::ESP]));
            }
            c.reg[reluva::x86::Cpu::EAX] = 0;
            return 0u;
        });
        cpu.write32(table + 4 * uint32_t(i), fn);
    }
    std::vector<uint32_t> args;
    for (const std::string &a : callArgs)
        args.push_back(a == "table" ? table : uint32_t(std::strtoul(a.c_str(), nullptr, 0)));
    uint32_t result = 0;
    before = cpu.executed();
    if (reluva::Error e = cpu.call(address, args, result))
        return failed(e);
    std::printf("%s returned 0x%08x after %llu instructions\n", exportName.c_str(), result,
                (unsigned long long)(cpu.executed() - before));
    // If it's a pointer, what it points at (a table of the DLL's functions, say).
    if (cpu.valid(result, 4)) {
        for (uint32_t i = 0; i < 64 && cpu.valid(result + 4 * i, 4); ++i) {
            const uint32_t v = cpu.read32(result + 4 * i);
            const bool inModule = v >= m->base && v < m->base + m->size;
            std::printf("  [%2u] 0x%08x%s\n", i, v,
                        inModule ? (" (" + name + "+0x" +
                                    [&] {
                                        char b[16];
                                        std::snprintf(b, sizeof b, "%x", v - m->base);
                                        return std::string(b);
                                    }() +
                                    ")")
                                       .c_str()
                                 : "");
        }
    }
    return 0;
}

const char *haveText(reluva::x86::MediaNeeds::Have have) {
    using Have = reluva::x86::MediaNeeds::Have;
    return have == Have::kYes ? "" : have == Have::kStub ? " (does nothing)" : " (missing)";
}

// Every program in a folder, and in those inside it, with the graphics,
// sound and input libraries it needs and whether Reluva has them: what to
// add for a game, before trying to run it.
int cmdMediaNeeds(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool media-needs <game folder|file.exe|file.dll> [-all]\n");
        return 2;
    }
    const bool all = argc > 3 && std::strcmp(argv[3], "-all") == 0;
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    if (std::filesystem::is_directory(argv[2], ec)) {
        const auto options = std::filesystem::directory_options::skip_permission_denied;
        for (std::filesystem::recursive_directory_iterator it(argv[2], options, ec), end; !ec && it != end;
             it.increment(ec))
            if (it->is_regular_file(ec))
                files.push_back(it->path());
        std::sort(files.begin(), files.end());
    } else {
        files.emplace_back(argv[2]);
    }
    const reluva::x86::MediaScanner scanner;
    using Have = reluva::x86::MediaNeeds::Have;
    int programs = 0;
    for (const std::filesystem::path &path : files) {
        // Read whole only if it starts as a program does.
        std::ifstream in(path, std::ios::binary);
        char magic[2]{};
        if (!in.read(magic, 2) || magic[0] != 'M' || magic[1] != 'Z')
            continue;
        in.seekg(0);
        const Bytes d{std::istreambuf_iterator<char>(in), {}};
        reluva::PeImage pe;
        if (reluva::parsePe(d, pe)) // DOS's or 16-bit Windows'
            continue;
        ++programs;
        const reluva::x86::MediaNeeds needs = scanner.scan(d, pe);
        if (needs.libraries.empty() && needs.ids.empty())
            continue;
        std::printf("%s\n", path.string().c_str());
        for (const auto &library : needs.libraries) {
            std::printf("  %-13s %s%s%s\n", library.dll.c_str(), library.what.c_str(),
                        library.imported ? "" : ", named only", haveText(library.have));
            for (const auto &f : library.functions)
                if (all || f.have != Have::kYes)
                    std::printf("    %s%s\n", f.name.c_str(), haveText(f.have));
        }
        for (const auto &id : needs.ids)
            if (all || id.have != Have::kYes)
                std::printf("  %s%s\n", id.name.c_str(), haveText(id.have));
    }
    std::printf("%d Windows programs looked at\n", programs);
    return 0;
}

const char *sourceText(reluva::x86::WindowsNeeds::Source source) {
    using Source = reluva::x86::WindowsNeeds::Source;
    switch (source) {
    case Source::kAlways:
        return "stood in for";
    case Source::kPart:
        return "stood in for with";
    case Source::kStub:
        return "does nothing";
    case Source::kGame:
        return "the game's";
    case Source::kMissing:
        break;
    }
    return "missing";
}

// What each program needs to run hosted, and whether Reluva has it all:
// the first thing to look at for a Windows game Reluva doesn't list.
int cmdWindowsNeeds(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool windows-needs <game folder|file.exe> [-all]\n");
        return 2;
    }
    const bool all = argc > 3 && std::strcmp(argv[3], "-all") == 0;
    std::error_code ec;
    std::vector<std::filesystem::path> programs;
    if (std::filesystem::is_directory(argv[2], ec)) {
        const auto options = std::filesystem::directory_options::skip_permission_denied;
        for (std::filesystem::recursive_directory_iterator it(argv[2], options, ec), end; !ec && it != end;
             it.increment(ec))
            if (it->is_regular_file(ec) && reluva::text::toLower(it->path().extension().string()) == ".exe")
                programs.push_back(it->path());
        std::sort(programs.begin(), programs.end());
    } else {
        programs.emplace_back(argv[2]);
    }
    const reluva::x86::WindowsScanner scanner;
    using Source = reluva::x86::WindowsNeeds::Source;
    using Verdict = reluva::x86::WindowsNeeds::Verdict;
    for (const std::filesystem::path &path : programs) {
        const reluva::x86::WindowsNeeds needs = scanner.scan(path);
        const Verdict verdict = needs.verdict();
        std::string parts;
        for (const std::string &part : needs.parts)
            parts += (parts.empty() ? ", with " : ", ") + part;
        if (verdict == Verdict::kNotHosted) {
            std::printf("%s: not hosted: %s\n", path.string().c_str(), needs.refusal.c_str());
            continue;
        }
        size_t missing = 0;
        for (const auto &import : needs.imports)
            missing += import.source == Source::kMissing;
        std::printf("%s: %s%s\n", path.string().c_str(),
                    verdict == Verdict::kNothingMissing ? "nothing missing"
                                                        : ("gaps: " + std::to_string(missing) + " functions, " +
                                                           std::to_string(needs.missingDlls.size()) + " DLLs")
                                                              .c_str(),
                    parts.c_str());
        if (!needs.modules.empty()) {
            std::string modules;
            for (const std::string &m : needs.modules)
                modules += (modules.empty() ? "" : ", ") + m;
            std::printf("  the game's DLLs: %s\n", modules.c_str());
        }
        for (const std::string &dll : needs.missingDlls)
            std::printf("  missing DLL: %s\n", dll.c_str());
        for (const std::string &gap : needs.gaps)
            std::printf("  gap: %s\n", gap.c_str());
        for (const auto &import : needs.imports)
            if (all || import.source == Source::kMissing || import.source == Source::kStub)
                std::printf("  %s: %s!%s, %s%s%s\n", import.module.c_str(), import.dll.c_str(), import.name.c_str(),
                            sourceText(import.source), import.part.empty() ? "" : " ", import.part.c_str());
        for (const auto &id : needs.ids)
            if (all || id.source == Source::kMissing)
                std::printf("  ID %s, %s%s%s\n", id.name.c_str(), sourceText(id.source), id.part.empty() ? "" : " ",
                            id.part.c_str());
        if (!needs.devices.empty()) {
            std::string devices;
            for (const std::string &d : needs.devices)
                devices += (devices.empty() ? "" : ", ") + d;
            std::printf("  Direct3D devices named: %s\n", devices.c_str());
        }
        for (const auto &r : needs.renderers)
            std::printf("  renderer: %s (%s), %s %s\n", r.what.c_str(), r.api.c_str(), r.module.c_str(), r.why.c_str());
        for (const auto &library : needs.libraries)
            std::printf("  %s (%s), named only, %s%s%s\n", library.name.c_str(), library.what.c_str(),
                        sourceText(library.source), library.part.empty() ? "" : " ", library.part.c_str());
        for (const auto &[module, scan] : needs.instructions) {
            std::printf("  %s's code: %u instructions followed, %u swept%s\n", module.c_str(), scan.reachedTotal,
                        scan.sweptTotal, scan.stopped ? ", the scan stopped at its limit" : "");
            for (const reluva::x86::InstructionScan::Use &use : scan.uses) {
                if (use.set == reluva::x86::InstructionSet::k386)
                    continue;
                const uint32_t first = use.reached ? use.firstReached : use.firstSwept;
                std::printf("    %s: %u followed, %u swept, the first at 0x%x%s; %s\n",
                            reluva::x86::instructionSetName(use.set), use.reached, use.swept, first,
                            use.reached ? "" : " (only swept)",
                            reluva::x86::processorRuns(use.set) ? "runs" : "not run yet");
            }
        }
    }
    std::printf("%zu programs looked at\n", programs.size());
    return 0;
}

std::string describe(const reluva::NeImage::Id &id) {
    return id.name.empty() ? std::to_string(id.number) : id.name;
}

int cmdNeInfo(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool ne-info <file>\n");
        return 2;
    }
    Bytes d;
    if (!readFile(argv[2], d))
        return 1;
    reluva::NeImage ne;
    if (reluva::Error err = reluva::parseNe(d, ne)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    std::printf("%s \"%s\" (%s), for Windows %u.%u, flags 0x%04x\n", ne.isLibrary() ? "library" : "program",
                ne.name.c_str(), ne.description.c_str(), ne.windowsVersion >> 8, ne.windowsVersion & 0xffu, ne.flags);
    std::printf("imports from:");
    for (const std::string &module : ne.modules)
        std::printf(" %s", module.c_str());
    std::printf("\n\nsegments:\n");
    for (size_t i = 0; i < ne.segments.size(); ++i) {
        const auto &s = ne.segments[i];
        std::printf("  %3zu %s file 0x%06x+0x%05x, 0x%05x in memory, flags 0x%04x\n", i + 1,
                    (s.flags & 1) ? "data" : "code", s.offset, s.size, s.memorySize, s.flags);
    }
    // What it uses, to see what running it would take.
    std::set<std::string> imports;
    for (size_t i = 1; i <= ne.segments.size(); ++i) {
        std::vector<reluva::NeRelocation> relocations;
        if (reluva::Error err = reluva::readNeRelocations(d, ne, uint16_t(i), relocations)) {
            std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
            return 1;
        }
        for (const reluva::NeRelocation &r : relocations)
            if (!r.module.empty())
                imports.insert(r.module + "." + (r.name.empty() ? std::to_string(r.ordinal) : r.name));
    }
    std::printf("\nimports (by ordinal or name):\n");
    for (const std::string &import : imports)
        std::printf("  %s\n", import.c_str());
    std::printf("\nexports:\n");
    for (const auto &[name, ordinal] : ne.exportedAs)
        if (const reluva::NeImage::Entry *e = ne.entry(ordinal))
            std::printf("  %5u %u:%04x %s\n", ordinal, e->segment, e->offset, name.c_str());
    std::printf("\nresources (type, name):\n");
    for (const auto &r : ne.resources)
        std::printf("  %-12s %-16s file 0x%06x+0x%05x\n", describe(r.type).c_str(), describe(r.id).c_str(), r.offset,
                    r.size);
    return 0;
}

// Instructions of one of a 16-bit file's segments, from an offset in it.
int cmdNeDisasm(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool ne-disasm <file> <segment> <offset> [count]\n");
        return 2;
    }
    Bytes d;
    if (!readFile(argv[2], d))
        return 1;
    reluva::NeImage ne;
    if (reluva::Error err = reluva::parseNe(d, ne)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    const size_t number = std::strtoul(argv[3], nullptr, 0);
    if (!number || number > ne.segments.size()) {
        std::fprintf(stderr, "%s has segments 1 to %zu\n", argv[2], ne.segments.size());
        return 1;
    }
    const reluva::NeImage::Segment &segment = ne.segments[number - 1];
    auto offset = uint32_t(std::strtoul(argv[4], nullptr, 0));
    const int count = argc > 5 ? std::atoi(argv[5]) : 32;
    for (int n = 0; n < count && offset < segment.size && segment.offset + offset < d.size(); ++n) {
        const size_t at = segment.offset + offset;
        const size_t left = std::min<size_t>(d.size() - at, segment.size - offset);
        const reluva::x86::Instruction i = reluva::x86::disassemble(d.data() + at, left, offset, 16);
        std::printf("%zu:%04x  %-6s %s\n", number, offset, i.valid ? i.mnemonic.c_str() : "db", i.operands.c_str());
        offset += uint32_t(std::max(i.size, 1));
    }
    return 0;
}

const Commands kCommands(
    "",
    {
        {"pe-info", "<file.dll|file.exe>",
         "what a Windows executable or DLL holds and needs: its sections, exports, imports and relocations", cmdPeInfo},
        {"ne-info", "<file>",
         "what a 16-bit Windows program, DLL or font file (.fon) holds and needs: its segments, imports, exports and resources",
         cmdNeInfo},
        {"ne-disasm", "<file> <segment> <offset> [count]",
         "a 16-bit program's or DLL's instructions, from an offset in one of its segments (from 1)", cmdNeDisasm},
        {"pe-disasm", "<file.dll|file.exe> <address> [count]",
         "a Windows executable's or DLL's instructions from an address (as loaded at its own base)", cmdPeDisasm},
        {"media-needs", "<game folder|file.exe|file.dll> [-all]",
         "the graphics, sound and input libraries each program in a folder needs, and what of them (their "
         "functions, the COM interfaces it holds the IDs of) Reluva doesn't have; -all lists what it has too",
         cmdMediaNeeds},
        {"windows-needs", "<game folder|file.exe> [-all]",
         "whether each program in a folder can run hosted: every function it and the game's DLLs import, the COM "
         "IDs they hold and the libraries they name, each stood in for, stood in for once a host turns a part on "
         "(named), the game's own or missing, and a verdict; -all lists what's there too",
         cmdWindowsNeeds},
        {"x86-run", "<file.dll> [-call Export [arg|table]...]",
         "load a 32-bit Windows DLL into the x86 interpreter, run its start-up and, if asked, one of its "
         "exports (\"table\" passes a table of functions that report their calls)",
         cmdX86Run},
    });

} // namespace
