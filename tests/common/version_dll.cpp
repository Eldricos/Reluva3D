// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// VERSION.dll's stand-ins (docs/common/x86/windows.md#files-versions-versiondll),
// called through the import table of a small program made here: they take
// no native address till a program imports them, where a missing import
// would have taken one, and under the default loader VERSION.dll stays
// unloadable by name, as the engine tests' records rest on. Then files found as Windows' loader finds
// a DLL, their values, and the languages' names.
//
//   reluva-tests common.unit.version_dll

#include "common/version_resource.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/windows_version.h"
#include "tests/support/ne_writer.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;
using x86::Cpu;
using Module = x86::Win32Process::Module;

constexpr const char *kVersion = "VERSION.dll";
constexpr uint32_t kSomeError = 0x1234;
constexpr uint8_t kFill = 0xaa;

// What the stand-ins are, and the forms left out: Vista's and the installer's.
const std::vector<std::string> kStoodIn = {"GetFileVersionInfoSizeA", "GetFileVersionInfoSizeW", "GetFileVersionInfoA",
                                           "GetFileVersionInfoW",     "VerQueryValueA",          "VerQueryValueW",
                                           "VerLanguageNameA",        "VerLanguageNameW"};
const std::vector<std::string> kLeftOut = {"GetFileVersionInfoSizeExW", "GetFileVersionInfoExW", "VerFindFileA",
                                           "VerInstallFileA"};

// UTF-8: a trademark sign, e with an acute accent and the euro sign, which
// code page 1252 has at 0x99, 0xe9 and 0x80.
constexpr const char *kProduct = "Need\xe2\x84\xa2 \xc3\xa9 \xe2\x82\xac";

std::vector<uint8_t> versionResource(uint32_t fileVersionMs, const std::string &fileVersion) {
    FixedFileInfo fixed;
    fixed.fileVersionMs = fileVersionMs;
    fixed.fileType = 2; // VFT_DLL
    return makeVersionResource(fixed, 0x0409, 0x04b0,
                               {{"FileVersion", fileVersion}, {"ProductName", kProduct}, {"Comments", ""}});
}

std::vector<uint8_t> dll(const std::vector<uint8_t> &version) {
    test::TestPe pe;
    pe.version = version;
    return test::writePe(pe);
}

void write(const stdfs::path &file, const std::vector<uint8_t> &bytes) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

uint16_t word(const std::vector<uint8_t> &b, size_t at) {
    return uint16_t(b[at] | b[at + 1] << 8);
}

// A process with a program importing VERSION.dll's functions, which tests
// call through its import table.
struct Machine {
    Cpu cpu{32u << 20};
    x86::Win32Process process{cpu};
    const Module *program = nullptr;
    std::map<std::string, uint32_t> imported; // by name, what the loader bound

    // The program, importing `functions` from `from`.
    void load(const std::string &from = kVersion, const std::vector<std::string> &functions = kStoodIn) {
        test::TestPe pe;
        pe.dll = false;
        pe.base = 0x400000;
        pe.imports = {{from, functions}};
        CHECK(!process.load("game.exe", test::writePe(pe), program) && program);
        if (!program)
            return;
        for (const PeImage::Import &f : program->image.imports[0].functions)
            imported[f.name] = cpu.read32(program->base + f.iatRva);
    }
    uint32_t call(const std::string &name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(imported.count(name) && !cpu.call(imported[name], args, r));
        return r;
    }
    uint32_t kernel(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("KERNEL32.dll", name), args, r));
        return r;
    }
    uint32_t text(const std::string &s) {
        const uint32_t at = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(at, s, uint32_t(s.size() + 1));
        return at;
    }
    uint32_t wide(const std::u16string &s) {
        const uint32_t at = process.memory().alloc(uint32_t(2 * s.size() + 2));
        for (size_t i = 0; i <= s.size(); ++i)
            cpu.write16(at + 2 * uint32_t(i), i < s.size() ? s[i] : 0);
        return at;
    }
    uint32_t filled(uint32_t size) {
        const uint32_t at = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(at + i, kFill);
        return at;
    }
    std::u16string wideAt(uint32_t at, uint32_t count) const {
        std::u16string s;
        for (uint32_t i = 0; i < count; ++i)
            s.push_back(char16_t(cpu.read16(at + 2 * i)));
        return s;
    }
    // GetFileVersionInfoSizeA's answer for `name`, and the last error (kSomeError before).
    std::pair<uint32_t, uint32_t> size(const std::string &name) {
        process.setLastError(kSomeError);
        const uint32_t r = call("GetFileVersionInfoSizeA", {text(name), 0});
        return {r, process.lastError()};
    }
    // The block GetFileVersionInfoA fills for `name`, as big as its size says; 0 if none.
    uint32_t block(const std::string &name) {
        const uint32_t n = size(name).first;
        if (!n)
            return 0;
        const uint32_t at = filled(n);
        CHECK(call("GetFileVersionInfoA", {text(name), 0, n, at}) == 1);
        return at;
    }
    // VerQueryValueA's or W's answer, its pointer and length.
    struct Query {
        uint32_t result = 0;
        uint32_t at = 0;
        uint32_t length = 0;
    };
    Query query(uint32_t block, const std::string &sub, bool wideForm = false) {
        const uint32_t out = process.memory().alloc(8);
        cpu.write32(out, 0);
        cpu.write32(out + 4, kSomeError);
        Query q;
        q.result = wideForm
                       ? call("VerQueryValueW", {block, wide(std::u16string(sub.begin(), sub.end())), out, out + 4})
                       : call("VerQueryValueA", {block, text(sub), out, out + 4});
        q.at = cpu.read32(out);
        q.length = cpu.read32(out + 4);
        return q;
    }
};

// A process on drive C:, the program's folder C:\GAME.
struct DriveMachine : Machine {
    explicit DriveMachine(const stdfs::path &root) {
        x86::Win32Process::Drive c;
        c.root = root;
        process.addDrive(c);
        process.setProgram("game.exe", "C:\\GAME\\");
    }
};

// Nothing is there till a program imports it; then each takes the native
// address a missing import would, and isn't listed as missing. VERSION.dll
// isn't found by name, as Scooby-Doo's program asks for it (files.md).
void testLazy(const stdfs::path &tmp) {
    {
        DriveMachine m(tmp);
        for (const std::string &name : kStoodIn)
            CHECK(!m.process.provides(kVersion, name));
        CHECK(!m.process.providesAny(kVersion));
        m.process.setLastError(0);
        CHECK(m.kernel("LoadLibraryA", {m.text("version.dll")}) == 0 && m.process.lastError() == 126);
        CHECK(m.kernel("GetModuleHandleA", {m.text("VERSION.dll")}) == 0);
    }
    const std::vector<std::string> functions = [] {
        std::vector<std::string> all = kStoodIn;
        all.insert(all.end(), kLeftOut.begin(), kLeftOut.end());
        return all;
    }();
    auto probe = [](Machine &m) { return m.process.provide("PROBE.dll", "Probe", [](Cpu &) { return 0u; }); };
    Machine version;
    Machine missing;
    const uint32_t probed = probe(version);
    CHECK(probe(missing) == probed);
    version.load(kVersion, functions);
    missing.load("NOSUCH.dll", functions);
    for (size_t i = 0; i < functions.size(); ++i) {
        const uint32_t at = version.imported[functions[i]];
        CHECK(at == probed + 16 * uint32_t(i + 1) && missing.imported[functions[i]] == at);
        const std::string *name = version.cpu.nativeName(at);
        CHECK(name && *name == std::string(kVersion) + "!" + functions[i]);
    }
    std::vector<std::string> left;
    for (const std::string &name : kLeftOut)
        left.push_back(std::string(kVersion) + "!" + name);
    CHECK(version.process.missingImports() == left);
    CHECK(missing.process.missingImports().size() == functions.size());
    // The next function provided comes after them all, in both.
    CHECK(probe(version) == probe(missing));
    // Once imported, VERSION.dll is found by name, with the functions
    // imported, as a missing import's DLL is.
    const uint32_t handle = version.kernel("LoadLibraryA", {version.text("VERSION.dll")});
    CHECK(handle != 0);
    CHECK(version.kernel("GetProcAddress", {handle, version.text("VerQueryValueA")}) ==
          version.imported["VerQueryValueA"]);
}

// What a file's block holds, and what VerQueryValue finds in it.
void testQuery(const stdfs::path &tmp) {
    const std::vector<uint8_t> resource = versionResource(0x00020000, "27, 2.0");
    write(tmp / "GAME" / "ver.dll", dll(resource));
    DriveMachine m(tmp);
    m.load();
    const uint32_t handle = m.filled(4);
    const uint32_t name = m.text("ver.dll");
    const uint32_t size = m.call("GetFileVersionInfoSizeA", {name, handle});
    CHECK(size == 2 * resource.size() && m.cpu.read32(handle) == 0);
    const uint32_t block = m.filled(size);
    CHECK(m.call("GetFileVersionInfoA", {name, 0, size, block}) == 1);
    bool same = true;
    for (uint32_t i = 0; i < size; ++i)
        same &= m.cpu.read8(block + i) == (i < resource.size() ? resource[i] : kFill);
    CHECK(same);

    Machine::Query q = m.query(block, "\\");
    CHECK(q.result == 1 && q.at == block + 40 && q.length == FixedFileInfo::kSize);
    CHECK(m.cpu.read32(q.at) == FixedFileInfo::kSignature && m.cpu.read32(q.at + 8) == 0x00020000);
    CHECK(m.cpu.read32(q.at + 36) == 2);
    q = m.query(block, "");
    CHECK(q.result == 1 && q.at == block + 40);
    const auto translation = findVersionValue(resource, "\\VarFileInfo\\Translation");
    q = m.query(block, "\\VarFileInfo\\Translation");
    CHECK(translation && q.result == 1 && q.at == block + translation->offset && q.length == 4);
    CHECK(m.cpu.read32(q.at) == 0x04b00409);

    // Text: the A form's copy in code page 1252, at the root's length past
    // its String, with its NUL counted.
    const uint32_t rootLength = word(resource, 0);
    const auto product = findVersionValue(resource, "\\StringFileInfo\\040904b0\\ProductName");
    q = m.query(block, "\\StringFileInfo\\040904B0\\productname");
    CHECK(product && q.result == 1 && q.at == block + rootLength + product->node && q.length == 10);
    CHECK(m.cpu.string(q.at) == "Need\x99 \xe9 \x80");
    q = m.query(block, "\\\\StringFileInfo\\040904b0\\\\FileVersion\\");
    CHECK(q.result == 1 && m.cpu.string(q.at) == "27, 2.0" && q.length == 8);
    q = m.query(block, "\\StringFileInfo\\040904b0\\ProductName", true);
    CHECK(product && q.result == 1 && q.at == block + product->offset && q.length == 10);
    CHECK(m.wideAt(q.at, 10) == std::u16string(u"Need\u2122 \u00e9 \u20ac") + u'\0');
    q = m.query(block, "\\", true);
    CHECK(q.result == 1 && q.at == block + 40 && q.length == FixedFileInfo::kSize);
    // An empty value is its NUL; a structure with no value gives 0, its place and 0.
    q = m.query(block, "\\StringFileInfo\\040904b0\\Comments");
    CHECK(q.result == 1 && q.length == 1 && m.cpu.string(q.at).empty());
    const auto table = findVersionValue(resource, "\\StringFileInfo\\040904b0");
    q = m.query(block, "\\StringFileInfo\\040904b0");
    CHECK(table && q.result == 0 && q.at == block + table->offset && q.length == 0);
    // Names that aren't there, or past a value.
    for (const char *sub : {"\\StringFileInfo\\040904b0\\LegalTrademarks", "\\StringFileInfo\\04090000",
                            "\\VarFileInfo\\Translation\\x", "VS_VERSION_INFO"}) {
        q = m.query(block, sub);
        CHECK(q.result == 0 && q.at == 0 && q.length == kSomeError);
    }
    CHECK(m.call("VerQueryValueA", {block, 0, m.filled(4), m.filled(4)}) == 0);
    CHECK(m.call("VerQueryValueA", {0, m.text("\\"), m.filled(4), m.filled(4)}) == 0);

    // A buffer shorter than the resource holds what fits, and values past it aren't found.
    const uint32_t shortBlock = m.filled(size);
    CHECK(m.call("GetFileVersionInfoA", {name, 0, 60, shortBlock}) == 1);
    same = true;
    for (uint32_t i = 0; i < size; ++i)
        same &= m.cpu.read8(shortBlock + i) == (i < 60 ? resource[i] : kFill);
    CHECK(same);
    CHECK(m.query(shortBlock, "\\").result == 0);
    CHECK(m.query(shortBlock, "\\VarFileInfo\\Translation").result == 0);
    const uint32_t exact = m.filled(size);
    CHECK(m.call("GetFileVersionInfoA", {name, 0, uint32_t(resource.size()), exact}) == 1);
    CHECK(m.query(exact, "\\").result == 1);
    CHECK(m.query(exact, "\\StringFileInfo\\040904b0\\FileVersion", true).result == 1);
    // Room for the copy is what GetFileVersionInfoA was given.
    CHECK(m.query(exact, "\\StringFileInfo\\040904b0\\FileVersion").result == 0);

    // The W forms take UTF-16 names, and give the same.
    const uint32_t wideName = m.wide(u"VER.DLL");
    CHECK(m.call("GetFileVersionInfoSizeW", {wideName, 0}) == size);
    const uint32_t wideBlock = m.filled(size);
    CHECK(m.call("GetFileVersionInfoW", {wideName, 0, size, wideBlock}) == 1);
    same = true;
    for (uint32_t i = 0; i < resource.size(); ++i)
        same &= m.cpu.read8(wideBlock + i) == resource[i];
    CHECK(same);

    // A filled buffer another block is put in later is read as that block.
    const std::vector<uint8_t> other = versionResource(0x00030000, "a longer version, 3.0");
    const uint32_t reused = m.filled(uint32_t(2 * other.size()));
    CHECK(m.call("GetFileVersionInfoA", {name, 0, uint32_t(resource.size()), reused}) == 1);
    for (uint32_t i = 0; i < other.size(); ++i)
        m.cpu.write8(reused + i, other[i]);
    q = m.query(reused, "\\StringFileInfo\\040904b0\\FileVersion");
    CHECK(q.result == 1 && m.cpu.string(q.at) == "a longer version, 3.0");
    // One filled over is forgotten: a copy put where it was is whole.
    const uint32_t over = m.filled(4 * size);
    CHECK(m.call("GetFileVersionInfoA", {name, 0, 60, over + size}) == 1);
    CHECK(m.call("GetFileVersionInfoA", {name, 0, 4 * size, over}) == 1);
    for (uint32_t i = 0; i < resource.size(); ++i)
        m.cpu.write8(over + size + i, resource[i]);
    CHECK(m.query(over + size, "\\").result == 1);

    // A resource in a module's resources, as LockResource gives it, has no
    // room past it for the A form's copies, and what follows it is left alone.
    test::TestPe own;
    own.base = 0x01000000;
    own.version = resource;
    const Module *module = nullptr;
    CHECK(!m.process.load("own.dll", test::writePe(own), module) && module);
    uint32_t inImage = 0;
    for (uint32_t at = module ? module->base : 0;
         module && !inImage && at + resource.size() <= module->base + module->size; ++at) {
        bool here = true;
        for (uint32_t i = 0; here && i < resource.size(); ++i)
            here = m.cpu.read8(at + i) == resource[i];
        if (here)
            inImage = at;
    }
    CHECK(inImage != 0);
    if (inImage) {
        const auto around = [&] {
            const uint8_t *at = m.cpu.memory().data() + inImage;
            return std::vector<uint8_t>(at, at + 2 * resource.size());
        };
        const std::vector<uint8_t> before = around();
        CHECK(m.query(inImage, "\\").result == 1);
        CHECK(m.query(inImage, "\\StringFileInfo\\040904b0\\FileVersion", true).result == 1);
        CHECK(m.query(inImage, "\\StringFileInfo\\040904b0\\FileVersion").result == 0);
        CHECK(around() == before);
    }
    // A filled buffer copied into the image outside its resources, as into
    // a static array in a data section, is a copy, with its room.
    const uint32_t inData = module ? module->base + 0x400 : 0;
    CHECK(module && module->image.resourceRva >= 0x400 + size);
    if (module && module->image.resourceRva >= 0x400 + size) {
        for (uint32_t i = 0; i < size; ++i)
            m.cpu.write8(inData + i, m.cpu.read8(block + i));
        q = m.query(inData, "\\StringFileInfo\\040904b0\\FileVersion");
        CHECK(q.result == 1 && m.cpu.string(q.at) == "27, 2.0" && q.length == 8);
    }
}

// Where a file is looked for, and the errors.
void testSearch(const stdfs::path &tmp) {
    const auto resource = [](int n) { return versionResource(uint32_t(n), std::to_string(n)); };
    write(tmp / "GAME" / "both.dll", dll(resource(1)));
    write(tmp / "WINDOWS" / "SYSTEM" / "both.dll", dll(resource(2)));
    write(tmp / "WINDOWS" / "SYSTEM" / "sys.dll", dll(resource(3)));
    write(tmp / "WINDOWS" / "sys.dll", dll(resource(4)));
    write(tmp / "WINDOWS" / "win.dll", dll(resource(5)));
    write(tmp / "WORK" / "win.dll", dll(resource(6)));
    write(tmp / "WORK" / "cur.dll", dll(resource(7)));
    write(tmp / "WORK" / "sub" / "deep.dll", dll(resource(8)));
    write(tmp / "GAME" / "bin" / "engine.dll", dll(resource(12)));
    write(tmp / "WORK" / "bin" / "engine.dll", dll(resource(13)));
    write(tmp / "GAME" / "only" / "here.dll", dll(resource(14)));
    write(tmp / "GAME" / "plain.dll", dll({}));
    write(tmp / "GAME" / "readme.txt", {'h', 'i'});
    test::TestModule old;
    old.name = "OLD";
    old.resources = {{16, 1, resource(9)}};
    write(tmp / "GAME" / "old.dll", test::buildNe(old));
    DriveMachine m(tmp);
    m.load();
    m.process.setCurrentFolder("C:\\WORK\\");
    int read = 0;
    int opened = 0;
    m.process.fileRead = [&](uint32_t) { ++read; };
    m.process.fileOpened = [&](const std::string &, bool) { ++opened; };
    const auto version = [&](const std::string &name) -> uint32_t {
        const uint32_t block = m.block(name);
        return block ? m.cpu.read32(block + 40 + 8) : 0;
    };
    CHECK(version("both.dll") == 1); // the program's folder before the system's
    CHECK(version("sys.dll") == 3);  // the system folder before Windows'
    CHECK(version("win.dll") == 5);  // the Windows folder before the current one
    CHECK(version("cur.dll") == 7);  // the current folder
    CHECK(version("BOTH.DLL") == 1); // names ignoring case
    CHECK(version("C:\\WINDOWS\\SYSTEM\\both.dll") == 2);
    CHECK(version("sub\\deep.dll") == 8); // a relative path, from the current folder
    CHECK(version("..\\WINDOWS\\sys.dll") == 4);
    CHECK(version("bin\\engine.dll") == 12);   // from the program's folder before the current one
    CHECK(version("only/here.dll") == 14);     // from the program's folder alone
    CHECK(version("\\WINDOWS\\sys.dll") == 4); // the current drive's
    CHECK(read == 0 && opened == 0);

    // A module loaded already, by its name or the path GetModuleFileNameA gives.
    test::TestPe loaded;
    loaded.base = 0x01000000;
    loaded.version = resource(10);
    const Module *module = nullptr;
    CHECK(!m.process.load("both.dll", test::writePe(loaded), module) && module);
    CHECK(version("BOTH.DLL") == 10 && version("both") == 0); // no extension added
    CHECK(version("C:\\GAME\\both.dll") == 1);                // a path is the file's
    const Module *inMemory = nullptr;
    loaded.version = resource(11);
    CHECK(!m.process.load("memory.dll", test::writePe(loaded), inMemory) && inMemory);
    CHECK(version("C:\\GAME\\memory.dll") == 11 && version("memory.dll") == 11);
    CHECK(version("C:\\WORK\\memory.dll") == 0);

    // What isn't found, or has no version: 0 and the error, the handle set to 0.
    CHECK(m.size("none.dll") == std::make_pair(0u, 2u));
    CHECK(m.size("C:\\NOWHERE\\none.dll") == std::make_pair(0u, 2u));
    CHECK(m.size("") == std::make_pair(0u, 2u));
    CHECK(m.size("plain.dll") == std::make_pair(0u, 1813u));
    CHECK(m.size("readme.txt") == std::make_pair(0u, 1813u));
    CHECK(m.size("old.dll") == std::make_pair(0u, 1813u));  // a 16-bit image's isn't read
    CHECK(m.size("game.exe") == std::make_pair(0u, 1813u)); // the program, which has none
    const uint32_t handle = m.filled(4);
    m.process.setLastError(kSomeError);
    CHECK(m.call("GetFileVersionInfoSizeA", {0, handle}) == 0 && m.process.lastError() == 87);
    CHECK(m.cpu.read32(handle) == 0);
    const uint32_t buffer = m.filled(64);
    m.process.setLastError(kSomeError);
    CHECK(m.call("GetFileVersionInfoA", {m.text("none.dll"), 0, 64, buffer}) == 0 && m.process.lastError() == 2);
    CHECK(m.cpu.read32(buffer) == 0xaaaaaaaau);
    for (const std::vector<uint32_t> &args : std::vector<std::vector<uint32_t>>{
             {m.text("both.dll"), 0, 64, 0}, {m.text("both.dll"), 0, 0, buffer}, {0, 0, 64, buffer}}) {
        m.process.setLastError(kSomeError);
        CHECK(m.call("GetFileVersionInfoA", args) == 0 && m.process.lastError() == 87);
    }
    CHECK(m.cpu.read32(buffer) == 0xaaaaaaaau);

    // Without drives, files are found through the engine's mapPath; with
    // neither, only the modules loaded.
    Machine mapped;
    mapped.process.setProgram("game.exe", "C:\\GAME\\");
    mapped.process.mapPath = [&](const std::string &path, bool) -> std::optional<stdfs::path> {
        if (path == "C:\\GAME\\cur.dll")
            return tmp / "WORK" / "cur.dll";
        return std::nullopt;
    };
    mapped.load();
    CHECK(mapped.size("cur.dll").first != 0 && mapped.size("sys.dll") == std::make_pair(0u, 2u));
    Machine bare;
    bare.load();
    CHECK(bare.size("cur.dll") == std::make_pair(0u, 2u));
    loaded.version = resource(12);
    CHECK(!bare.process.load("mine.dll", test::writePe(loaded), module) && module);
    CHECK(bare.size("mine.dll").first == 2 * resource(12).size());
}

// The system's own DLLs, which Reluva stands in for and has no file of,
// have no version under any Windows version.
void testSystemFiles(const stdfs::path &tmp) {
    DriveMachine m(tmp);
    m.process.provide("DDRAW.dll", "DirectDrawCreate", [](Cpu &) { return 0u; });
    m.load();
    CHECK(m.size("ddraw.dll") == std::make_pair(0u, 2u));
    for (const x86::WindowsVersion &version : x86::windowsVersions()) {
        m.process.setWindowsVersion(&version);
        CHECK(m.size("ddraw.dll") == std::make_pair(0u, 2u));
        CHECK(m.size("C:\\WINDOWS\\SYSTEM\\DDRAW.DLL") == std::make_pair(0u, 2u));
    }
    m.process.setWindowsVersion(nullptr);
}

// VerLanguageName: the name cut to the room, its length without the NUL.
void testLanguage() {
    Machine m;
    m.load();
    const uint32_t buffer = m.filled(64);
    CHECK(m.call("VerLanguageNameA", {0x0409, buffer, 64}) == 23 && m.cpu.string(buffer) == "English (United States)");
    CHECK(m.call("VerLanguageNameA", {0x040a, buffer, 64}) == 26 &&
          m.cpu.string(buffer) == "Spanish (Traditional Sort)");
    CHECK(m.call("VerLanguageNameA", {0x1234, buffer, 64}) == 16 && m.cpu.string(buffer) == "Language Neutral");
    CHECK(m.call("VerLanguageNameA", {0, buffer, 64}) == 16 && m.cpu.string(buffer) == "Language Neutral");
    CHECK(m.call("VerLanguageNameA", {0x10409, buffer, 64}) == 16);
    CHECK(m.call("VerLanguageNameA", {0x0409, buffer, 8}) == 7 && m.cpu.string(buffer) == "English");
    CHECK(m.call("VerLanguageNameA", {0x0409, buffer, 0}) == 0 && m.cpu.string(buffer) == "English");
    CHECK(m.call("VerLanguageNameA", {0x0409, 0, 64}) == 0);
    CHECK(m.call("VerLanguageNameW", {0x0809, buffer, 32}) == 24);
    CHECK(m.wideAt(buffer, 25) == std::u16string(u"English (United Kingdom)") + u'\0');
    CHECK(m.call("VerLanguageNameW", {0x0407, buffer, 7}) == 6 &&
          m.wideAt(buffer, 7) == std::u16string(u"German\0", 7));
}

// The parser and the builder alone: lengths checked against the block and
// each structure, names matched ignoring ASCII case.
void testResource() {
    FixedFileInfo fixed;
    fixed.fileVersionMs = 0x00010002;
    fixed.fileVersionLs = 0x00030004;
    fixed.fileOs = 0x10004;
    const std::vector<uint8_t> r = makeVersionResource(fixed, 0x0407, 0x04e4,
                                                       {{"FileVersion", "1.2.3.4"},
                                                        {"Gr\xc3\xb6\xc3\x9f"
                                                         "e",
                                                         "x"}});
    CHECK(!r.empty() && word(r, 0) == r.size());
    CHECK(readFixedFileInfo(r) == fixed);
    auto root = findVersionValue(r, "\\");
    CHECK(root && root->node == 0 && root->offset == 40 && root->bytes == 52 && !root->text);
    CHECK(word(r, 2) == 52 && word(r, 4) == 0);
    auto value = findVersionValue(r, "\\StringFileInfo\\040704e4\\FileVersion");
    CHECK(value && value->text && value->bytes == 16 && word(r, value->node + 2) == 8);
    CHECK(value && word(r, value->offset) == '1' && word(r, value->offset + 14) == 0);
    CHECK(findVersionValue(r, "\\stringfileinfo\\040704E4\\FILEVERSION"));
    CHECK(findVersionValue(r, "\\StringFileInfo\\040704e4\\Gr\xf6\xdf"
                              "e"));
    CHECK(!findVersionValue(r, "\\StringFileInfo\\040704e4\\GR\xd6\xdf"
                               "E")); // ASCII's case alone
    auto var = findVersionValue(r, "\\VarFileInfo\\Translation");
    CHECK(var && !var->text && var->bytes == 4 && r[var->offset] == 0x07 && word(r, var->offset + 2) == 0x04e4);
    CHECK(!findVersionValue(r, "\\StringFileInfo\\040904b0") && !findVersionValue(r, "\\Translation"));
    // Cut short anywhere, a value found lies within what's left.
    for (size_t n = 0; n < r.size(); ++n) {
        const std::vector<uint8_t> cut(r.begin(), r.begin() + std::ptrdiff_t(n));
        for (const char *sub : {"\\", "\\VarFileInfo\\Translation", "\\StringFileInfo\\040704e4\\FileVersion"})
            if (const auto v = findVersionValue(cut, sub))
                CHECK(v->offset + v->bytes <= n);
        CHECK(!readFixedFileInfo(cut) == (n < 92));
    }
    CHECK(!findVersionValue({}, "\\"));
    // A child of length 0 ends its parent's list; one running past its parent is cut to it.
    std::vector<uint8_t> broken = r;
    const uint32_t strings = findVersionValue(r, "\\StringFileInfo")->node;
    broken[strings] = broken[strings + 1] = 0;
    CHECK(!findVersionValue(broken, "\\StringFileInfo") && !findVersionValue(broken, "\\VarFileInfo"));
    broken = r;
    broken[var->node] = broken[var->node + 1] = 0xff;
    const auto cutVar = findVersionValue(broken, "\\VarFileInfo\\Translation");
    CHECK(cutVar && cutVar->bytes == 4);
    broken = r;
    broken[0] = 10; // the root cut short in its key
    broken[1] = 0;
    CHECK(!findVersionValue(broken, "\\"));
    // A WORD's 64 KB is the most there can be.
    CHECK(makeVersionResource(fixed, 0x0409, 0x04b0, {{"Comments", std::string(40000, 'x')}}).empty());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.version_dll",
                                        {
                                            {"resource", [](const stdfs::path &) { testResource(); }},
                                            {"lazy", testLazy},
                                            {"query", testQuery},
                                            {"search", testSearch},
                                            {"system files", testSystemFiles},
                                            {"language", [](const stdfs::path &) { testLanguage(); }},
                                        });
