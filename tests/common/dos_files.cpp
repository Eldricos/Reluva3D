// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DOS's files (src/emulation/dos/): the file layer on a folder of the
// host's as drive C, and interrupt 21h as a 32-bit program calls it, by
// x86 code on each of the processor's paths and by its registers.
//
//   reluva-tests common.unit.dos_files

#include "emulation/dos/files.h"
#include "emulation/dos/interrupt21.h"
#include "emulation/x86/cpu.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;
using Cpu = x86::Cpu;
using dos::Files;

constexpr uint32_t kCode = 0x2000;
constexpr uint32_t kData = 0x5000;

enum class Path { kStepped, kLooped, kJitted };
const Path kPaths[] = {Path::kStepped, Path::kLooped, Path::kJitted};

stdfs::path freshFolder(const std::string &name) {
    const stdfs::path folder = stdfs::temp_directory_path() / ("reluva-dos-" + name);
    std::error_code ec;
    stdfs::remove_all(folder, ec);
    stdfs::create_directories(folder / "GAME" / "SAVES");
    return folder;
}

void writeHost(const stdfs::path &file, const std::string &text) {
    std::ofstream(file, std::ios::binary) << text;
}

std::string readHost(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// Drive C as `root`, names in any case as the host's.
Files filesOn(const stdfs::path &root) {
    Files files;
    files.mapPath = [root](const std::string &path, bool) -> std::optional<stdfs::path> {
        if (!path.starts_with("C:\\"))
            return std::nullopt;
        stdfs::path host = root;
        std::string rest = path.substr(3);
        size_t at = 0;
        while (at < rest.size()) {
            const size_t end = std::min(rest.find('\\', at), rest.size());
            host /= rest.substr(at, end - at);
            at = end + 1;
        }
        return host;
    };
    files.setCurrent("C:\\GAME\\");
    return files;
}

void testPaths() {
    const stdfs::path root = freshFolder("paths");
    Files files = filesOn(root);
    CHECK(files.fullPath("data.dat") == "C:\\GAME\\DATA.DAT");
    CHECK(files.fullPath("saves/../x.y") == "C:\\GAME\\X.Y");
    CHECK(files.fullPath("\\") == "C:\\");
    CHECK(files.fullPath("..\\..\\..") == "C:\\");
    CHECK(files.fullPath("d:file") == "D:\\FILE"); // another drive's current folder is its top
    CHECK(files.setFolder("SAVES") && files.folder() == "C:\\GAME\\SAVES\\");
    CHECK(!files.setFolder("NOWHERE") && files.folder() == "C:\\GAME\\SAVES\\");
    CHECK(files.setFolder("..") && files.folder() == "C:\\GAME\\");
    files.setDrive('D');
    CHECK(files.folder() == "D:\\" && files.drive() == 'D');
    files.setDrive('C');
    CHECK(files.folder() == "C:\\");

    CHECK(Files::matches("GAME.EXE", "*.*"));
    CHECK(Files::matches("README", "*.*"));
    CHECK(Files::matches("SAVE1.DAT", "SAVE?.DAT"));
    CHECK(!Files::matches("SAVE10.DAT", "SAVE?.DAT"));
    CHECK(Files::matches("SAVE10.DAT", "SAVE*.DAT"));
    // A pattern with no extension matches only names with none.
    CHECK(!Files::matches("SAVE.DAT", "S*"));
    CHECK(!Files::matches("SAVE.DAT", "S*."));
    CHECK(Files::matches("SAVE", "S*") && Files::matches("SAVE", "S*."));
    CHECK(Files::matches("SAVE.DAT", "save.dat"));
}

void testHandles() {
    const stdfs::path root = freshFolder("handles");
    Files files = filesOn(root);
    const uint8_t text[] = {'h', 'e', 'l', 'l', 'o', ' ', 'd', 'o', 's'};
    const int a = files.open("SAVE.DAT", Files::kReadWrite, true);
    CHECK(a == Files::kFirstHandle);
    CHECK(files.write(a, text) == 9);
    CHECK(readHost(root / "GAME" / "SAVE.DAT") == "hello dos"); // there before it's closed
    // A duplicate shares the position.
    const int b = files.duplicate(a);
    CHECK(b == a + 1);
    CHECK(files.seek(b, 6, 0) == 6);
    uint8_t got[16] = {};
    CHECK(files.read(a, got) == 3 && std::memcmp(got, "dos", 3) == 0);
    CHECK(files.seek(a, -3, 2) == 6);
    // Writing nothing cuts the file to here, and lengthens it too.
    CHECK(files.write(a, {}) == 0 && readHost(root / "GAME" / "SAVE.DAT") == "hello ");
    CHECK(files.seek(a, 10, 0) == 10 && files.write(a, {}) == 0);
    CHECK(stdfs::file_size(root / "GAME" / "SAVE.DAT") == 10);
    CHECK(files.close(a) == 0 && files.close(a) == -dos::kBadHandle);
    CHECK(files.read(b, got) == 0); // at the end; the duplicate still open
    CHECK(files.close(b) == 0);

    CHECK(files.open("NONE.DAT", Files::kRead, false) == -dos::kFileNotFound);
    CHECK(files.open("NOWHERE\\NONE.DAT", Files::kReadWrite, true) == -dos::kPathNotFound);
    CHECK(files.open("D:\\NONE.DAT", Files::kReadWrite, true) == -dos::kAccessDenied); // not given
    CHECK(files.open("SAVES", Files::kRead, false) == -dos::kAccessDenied);
    CHECK(files.open("SAVE.DAT", 3, false) == -dos::kInvalidAccess);
    CHECK(files.createNew("SAVE.DAT") == -dos::kFileExists);
    const int r = files.open("SAVE.DAT", Files::kRead, false);
    CHECK(files.write(r, text) == -dos::kAccessDenied);
    CHECK(files.duplicateTo(r, 20) == 0 && files.isOpen(20));
    uint16_t time = 0;
    uint16_t date = 0;
    CHECK(files.setFileTime(20, 13 << 11 | 45 << 5 | 29, 16 << 9 | 3 << 5 | 4) == 0);
    CHECK(files.fileTime(r, time, date) == 0);
    CHECK(time == (13 << 11 | 45 << 5 | 29) && date == (16 << 9 | 3 << 5 | 4)); // 4 March 1996, 13:45:58
    files.closeAll();
    CHECK(!files.isOpen(r) && !files.isOpen(20));

    uint8_t attributes = 0;
    CHECK(files.attributes("SAVE.DAT", attributes) == 0 && attributes == Files::kArchive);
    CHECK(files.attributes("SAVES", attributes) == 0 && attributes == Files::kFolder);
    CHECK(files.rename("SAVE.DAT", "SAVES\\ONE.DAT") == 0 && stdfs::exists(root / "GAME" / "SAVES" / "ONE.DAT"));
    CHECK(files.rename("SAVE.DAT", "X.DAT") == -dos::kFileNotFound);
    CHECK(files.remove("SAVES\\ONE.DAT") == 0 && files.remove("SAVES\\ONE.DAT") == -dos::kFileNotFound);
    CHECK(files.makeFolder("NEW") == 0 && files.makeFolder("NEW") == -dos::kAccessDenied);
    CHECK(files.setFolder("NEW") && files.removeFolder("C:\\GAME\\NEW") == -dos::kCurrentFolder);
    CHECK(files.setFolder("..") && files.removeFolder("NEW") == 0 && !stdfs::exists(root / "GAME" / "NEW"));
}

void testListing() {
    const stdfs::path root = freshFolder("listing");
    for (const char *name : {"b.txt", "A.TXT", "c.dat", "long name.txt", ".hidden"})
        writeHost(root / "GAME" / name, "12345");
    Files files = filesOn(root);
    std::vector<Files::Found> found = files.list("*.TXT", 0);
    CHECK(found.size() == 2 && found[0].name == "A.TXT" && found[1].name == "B.TXT");
    CHECK(found[0].size == 5 && found[0].attributes == Files::kArchive && found[0].date >= (16 << 9));
    found = files.list("*.*", Files::kFolder);
    std::string names;
    for (const Files::Found &f : found)
        names += f.name + ' ';
    CHECK(names == ". .. A.TXT B.TXT C.DAT SAVES ");
    CHECK(found[5].attributes == Files::kFolder && found[5].size == 0);
    CHECK(files.list("C:\\*.*", Files::kFolder).size() == 1); // the top folder has no "." or ".."
    CHECK(files.list("NOWHERE\\*.*", Files::kFolder).empty());
}

// A 32-bit program, assembled here: just what the tests use.
struct Program {
    std::vector<uint8_t> code;
    void imm(uint32_t v) {
        for (int i = 0; i < 4; ++i)
            code.push_back(uint8_t(v >> (8 * i)));
    }
    void mov(Cpu::Reg r, uint32_t v) { // mov r32, imm32
        code.push_back(uint8_t(0xb8 + r));
        imm(v);
    }
    void dos() { code.insert(code.end(), {0xcd, 0x21}); }
    void storeEax(uint32_t at) { // mov [at], eax
        code.push_back(0xa3);
        imm(at);
    }
    void storeCarry(uint32_t at) { // setc al; mov [at], al
        code.insert(code.end(), {0x0f, 0x92, 0xc0, 0xa2});
        imm(at);
    }
    void handleFromEax() { code.insert(code.end(), {0x89, 0xc3}); } // mov ebx, eax
};

struct Machine {
    Cpu cpu{16u << 20};
    Files files;
    dos::Interrupt21 dos{files};
    std::string console;

    Machine(const stdfs::path &root, Path path) : files(filesOn(root)) {
        cpu.cacheOn = path != Path::kStepped;
        cpu.jitOn = path == Path::kJitted;
        cpu.setStack(0x100000);
        Cpu::Dos d;
        d.interrupt = [this](Cpu &c, uint8_t vector) { return dos.interrupt(c, vector); };
        cpu.setDos(std::move(d));
        dos.output = [this](std::string_view text) { console += text; };
    }
    void put(uint32_t at, std::string_view bytes) { std::memcpy(cpu.memory().data() + at, bytes.data(), bytes.size()); }
    std::string text(uint32_t at, size_t size) { return {reinterpret_cast<char *>(cpu.memory().data() + at), size}; }
    uint32_t word(uint32_t at) {
        uint32_t v = 0;
        std::memcpy(&v, cpu.memory().data() + at, 4);
        return v;
    }
    Cpu::RunEnd run(const Program &p) {
        std::copy(p.code.begin(), p.code.end(), cpu.memory().begin() + kCode);
        cpu.noteWrite(kCode, uint32_t(p.code.size()));
        cpu.eip = kCode;
        Cpu::RunEnd end = Cpu::RunEnd::kSlice;
        const Error e = cpu.run(100000, end);
        if (e)
            std::fprintf(stderr, "dos: %s\n", e.message.c_str());
        CHECK(!e);
        return end;
    }
    // A function called by the registers, as INT 21h does.
    bool call(uint32_t eax, uint32_t ebx = 0, uint32_t ecx = 0, uint32_t edx = 0) {
        cpu.reg[Cpu::EAX] = eax;
        cpu.reg[Cpu::EBX] = ebx;
        cpu.reg[Cpu::ECX] = ecx;
        cpu.reg[Cpu::EDX] = edx;
        cpu.eflags &= ~Cpu::CF; // DOS leaves it as it was where nothing can fail
        CHECK(dos.interrupt(cpu, 0x21));
        return !(cpu.eflags & Cpu::CF);
    }
    uint16_t ax() const { return uint16_t(cpu.reg[Cpu::EAX]); }
};

// The names and buffers the program uses, in its data.
constexpr uint32_t kName = kData;
constexpr uint32_t kMissing = kData + 0x20;
constexpr uint32_t kText = kData + 0x40;
constexpr uint32_t kMessage = kData + 0x60;
constexpr uint32_t kBuffer = kData + 0x100;
constexpr uint32_t kResults = kData + 0x400;
constexpr std::string_view kWritten = "a line of the game's";

void testProgram() {
    for (const Path path : kPaths) {
        const stdfs::path root = freshFolder("program");
        Machine m(root, path);
        m.put(kName, std::string_view("SAVES\\GAME.SAV\0", 15));
        m.put(kMissing, std::string_view("NONE.DAT\0", 9));
        m.put(kText, kWritten);
        m.put(kMessage, "ready$");
        Program p;
        p.mov(Cpu::EAX, 0x3c00); // make SAVES\GAME.SAV
        p.mov(Cpu::ECX, 0);
        p.mov(Cpu::EDX, kName);
        p.dos();
        p.storeEax(kResults);
        p.handleFromEax();
        p.mov(Cpu::EAX, 0x4000); // write its text: ECX's 32 bits
        p.mov(Cpu::ECX, uint32_t(kWritten.size()));
        p.mov(Cpu::EDX, kText);
        p.dos();
        p.storeEax(kResults + 4);
        p.mov(Cpu::EAX, 0x4200); // back to the start
        p.mov(Cpu::ECX, 0);
        p.mov(Cpu::EDX, 0);
        p.dos();
        p.mov(Cpu::EAX, 0x3f00); // read it back, asking for more than there is
        p.mov(Cpu::ECX, 0x80);
        p.mov(Cpu::EDX, kBuffer);
        p.dos();
        p.storeEax(kResults + 8);
        p.mov(Cpu::EAX, 0x3e00);
        p.dos();
        p.mov(Cpu::EAX, 0x3d00); // open one that isn't there
        p.mov(Cpu::EDX, kMissing);
        p.dos();
        p.storeEax(kResults + 16);
        p.storeCarry(kResults + 12);
        p.mov(Cpu::EAX, 0x0900);
        p.mov(Cpu::EDX, kMessage);
        p.dos();
        p.mov(Cpu::EAX, 0x4c07);
        p.dos();
        p.mov(Cpu::EAX, 1); // never reached
        p.storeEax(kResults + 20);
        const Cpu::RunEnd end = m.run(p);
        CHECK(end == Cpu::RunEnd::kYield);
        CHECK(m.dos.exitCode() == 7);
        CHECK(m.word(kResults) == uint32_t(Files::kFirstHandle));
        CHECK(m.word(kResults + 4) == kWritten.size());
        CHECK(m.word(kResults + 8) == kWritten.size());
        CHECK(m.text(kBuffer, kWritten.size()) == kWritten);
        CHECK(readHost(root / "GAME" / "SAVES" / "GAME.SAV") == kWritten);
        CHECK((m.word(kResults + 12) & 0xff) == 1 && uint16_t(m.word(kResults + 16)) == dos::kFileNotFound);
        CHECK(m.console == "ready");
        CHECK(m.word(kResults + 20) == 0);
    }
}

void testFunctions() {
    const stdfs::path root = freshFolder("functions");
    writeHost(root / "GAME" / "ONE.TXT", "1");
    writeHost(root / "GAME" / "TWO.TXT", "22");
    Machine m(root, Path::kLooped);
    m.dos.clock = [] { return pc::Cmos::DateTime{1996, 3, 4, 13, 45, 58}; };
    std::vector<std::pair<int, int>> unsupported;
    m.dos.onUnsupported = [&](uint8_t ah, uint8_t al) { unsupported.emplace_back(ah, al); };

    CHECK(m.call(0x3000) && m.ax() == 0x0005); // DOS 5.0
    CHECK(m.call(0x2a00));
    CHECK(uint16_t(m.cpu.reg[Cpu::ECX]) == 1996 && uint16_t(m.cpu.reg[Cpu::EDX]) == 0x0304 && (m.ax() & 0xff) == 1);
    CHECK(m.call(0x2c00) && uint16_t(m.cpu.reg[Cpu::ECX]) == 0x0d2d && uint16_t(m.cpu.reg[Cpu::EDX]) == 0x3a00);
    CHECK(m.call(0x1900) && (m.ax() & 0xff) == 2); // drive C
    // The true version, 5.0 as 30h's, and no flags.
    CHECK(m.call(0x3306, 0xffff, 0, 0xffff) && uint16_t(m.cpu.reg[Cpu::EBX]) == 0x0005 &&
          uint16_t(m.cpu.reg[Cpu::EDX]) == 0);
    // TRUENAME: a path made whole, in capitals, to ES:EDI.
    m.put(kName, std::string_view("saves/../one.txt\0", 17));
    m.cpu.reg[Cpu::ESI] = kName;
    m.cpu.reg[Cpu::EDI] = kBuffer;
    CHECK(m.call(0x6000) && m.text(kBuffer, 17) == std::string_view("C:\\GAME\\ONE.TXT\0", 17));

    // The current folder, with 3Bh and 47h.
    m.put(kName, std::string_view("SAVES\0", 6));
    CHECK(m.call(0x3b00, 0, 0, kName));
    m.cpu.reg[Cpu::ESI] = kBuffer;
    CHECK(m.call(0x4700) && m.text(kBuffer, 11) == std::string_view("GAME\\SAVES\0", 11));
    m.put(kName, std::string_view("..\0", 3));
    CHECK(m.call(0x3b00, 0, 0, kName));
    m.put(kName, std::string_view("NOWHERE\0", 8));
    CHECK(!m.call(0x3b00, 0, 0, kName) && m.ax() == dos::kPathNotFound);

    // A search through the DTA: 4Eh, then 4Fh to the end.
    CHECK(m.call(0x1a00, 0, 0, kBuffer));
    m.put(kName, std::string_view("*.TXT\0", 6));
    CHECK(m.call(0x4e00, 0, 0, kName));
    CHECK(m.text(kBuffer + 0x1e, 8) == std::string_view("ONE.TXT\0", 8) && m.word(kBuffer + 0x1a) == 1);
    CHECK(m.call(0x4f00));
    CHECK(m.text(kBuffer + 0x1e, 8) == std::string_view("TWO.TXT\0", 8) && m.word(kBuffer + 0x1a) == 2);
    CHECK(!m.call(0x4f00) && m.ax() == dos::kNoMoreFiles);
    m.put(kName, std::string_view("*.BAK\0", 6));
    CHECK(!m.call(0x4e00, 0, 0, kName) && m.ax() == dos::kNoMoreFiles);
    m.put(kName, std::string_view("NOWHERE\\*.*\0", 12));
    CHECK(!m.call(0x4e00, 0, 0, kName) && m.ax() == dos::kPathNotFound);
    CHECK(m.call(0x2f00) && m.cpu.reg[Cpu::EBX] == kBuffer);

    // 6Ch: open what's there, make what isn't.
    m.cpu.reg[Cpu::ESI] = kName;
    m.put(kName, std::string_view("ONE.TXT\0", 8));
    CHECK(m.call(0x6c00, 0, 0, 0x01) && uint16_t(m.cpu.reg[Cpu::ECX]) == 1);
    const uint16_t one = m.ax();
    m.put(kName, std::string_view("NEW.TXT\0", 8));
    m.cpu.reg[Cpu::ESI] = kName;
    CHECK(!m.call(0x6c00, 2, 0, 0x01) && m.ax() == dos::kFileNotFound);
    m.cpu.reg[Cpu::ESI] = kName;
    CHECK(m.call(0x6c00, 2, 0, 0x10) && uint16_t(m.cpu.reg[Cpu::ECX]) == 2 && stdfs::exists(root / "GAME" / "NEW.TXT"));

    // IOCTL: the console is a device, a file is on drive C.
    CHECK(m.call(0x4400, 1) && (uint16_t(m.cpu.reg[Cpu::EDX]) & 0x80));
    CHECK(m.call(0x4400, one) && uint16_t(m.cpu.reg[Cpu::EDX]) == 2);
    CHECK(!m.call(0x4400, 99) && m.ax() == dos::kBadHandle);
    // 42h gives where the file is in DX:AX.
    CHECK(m.call(0x4202, one, 0, 0) && m.ax() == 1 && uint16_t(m.cpu.reg[Cpu::EDX]) == 0);
    // Writing to handle 1 is the console's.
    m.put(kText, "hi");
    CHECK(m.call(0x4000, 1, 2, kText) && m.ax() == 2 && m.console == "hi");

    // A vector set through 25h, read back through 35h, and its gate used.
    m.cpu.sreg[Cpu::kDs] = 0x23;
    CHECK(m.call(0x2560, 0, 0, 0x9000));
    CHECK(m.call(0x3560) && m.cpu.reg[Cpu::EBX] == 0x9000 && m.cpu.sreg[Cpu::kEs] == 0x23);

    CHECK(!m.call(0x7300) && m.ax() == dos::kInvalidFunction);
    CHECK(!m.call(0x4410) && m.ax() == dos::kInvalidFunction);
    const std::vector<std::pair<int, int>> asked = {{0x73, 0}, {0x44, 0x10}};
    CHECK(unsupported == asked);
    CHECK(m.call(0x5900) && m.ax() == dos::kInvalidFunction); // the last error
    // The multiplex has nothing on it; other vectors go through their gates.
    m.cpu.reg[Cpu::EAX] = 0x1687;
    CHECK(m.dos.interrupt(m.cpu, 0x2f) && m.ax() == 0x1687);
    CHECK(!m.dos.interrupt(m.cpu, 0x10));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.dos_files",
                                        {
                                            {"paths", [](const std::filesystem::path &) { testPaths(); }},
                                            {"handles", [](const std::filesystem::path &) { testHandles(); }},
                                            {"listing", [](const std::filesystem::path &) { testListing(); }},
                                            {"program", [](const std::filesystem::path &) { testProgram(); }},
                                            {"functions", [](const std::filesystem::path &) { testFunctions(); }},
                                        });
