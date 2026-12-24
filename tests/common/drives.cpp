// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Windows emulator's drives (Win32Process::addDrive): folders of this
// machine as drive letters, with writes kept apart, and a serial port the
// host provides, read plainly and overlapped.
//
//   reluva-tests common.unit.drives

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;

namespace {

void testWin32Files() {
    // Drives on folders: names matched ignoring case, writes kept apart.
    namespace stdfs = std::filesystem;
    const stdfs::path root = stdfs::temp_directory_path() / "reluva_win32_files";
    stdfs::remove_all(root);
    stdfs::create_directories(root / "game" / "GameData");
    std::ofstream(root / "game" / "GameData" / "Config.TXT") << "x";
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::Win32Process::Drive c;
    c.root = root / "game";
    c.writable = root / "save";
    process.addDrive(c);
    process.setCurrentFolder("C:\\GameData");
    CHECK(process.fullPath("..\\x\\.\\y") == "C:\\x\\y");
    CHECK(process.fullPath("a/b") == "C:\\GameData\\a\\b");
    CHECK(process.fullPath("\\top") == "C:\\top");
    CHECK(process.hostPath("config.txt", false) == root / "game" / "GameData" / "Config.TXT");
    CHECK(process.hostPath("C:\\GAMEDATA\\CONFIG.TXT", true) == root / "save" / "GameData" / "Config.TXT");
    CHECK(process.hostPath("D:\\x", false).empty());
    // A new file goes into a folder only if the folder is there, in the
    // game's files or in the writes (NFS III tests folders so).
    auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.standIn("KERNEL32.dll", name), args, r));
        return r;
    };
    const uint32_t mem = process.memory().alloc(256);
    cpu.writeString(mem, "C:\\NoSuchDir\\exist.nam", 64);
    CHECK(call("CreateFileA", {mem, 0xc0000000u, 0, 0, 2, 0x80, 0}) == 0xffffffffu);
    CHECK(call("GetLastError", {}) == 3); // ERROR_PATH_NOT_FOUND
    CHECK(!stdfs::exists(root / "save" / "NoSuchDir"));
    cpu.writeString(mem, "C:\\GameData\\exist.nam", 64);
    const uint32_t h = call("CreateFileA", {mem, 0xc0000000u, 0, 0, 2, 0x80, 0});
    CHECK(h != 0xffffffffu);
    call("CloseHandle", {h});
    CHECK(stdfs::exists(root / "save" / "GameData" / "exist.nam"));
    // A file of the game's opened for writing is read from where it is
    // until it's written; then it's copied, with what was read kept.
    cpu.writeString(mem, "C:\\GameData\\Config.txt", 64);
    const uint32_t config = call("CreateFileA", {mem, 0xc0000000u, 0, 0, 3, 0x80, 0}); // OPEN_EXISTING
    const uint32_t buffer = mem + 128;
    const uint32_t done = mem + 192;
    CHECK(config != 0xffffffffu && call("ReadFile", {config, buffer, 1, done, 0}) == 1 && cpu.read8(buffer) == 'x');
    CHECK(!stdfs::exists(root / "save" / "GameData" / "Config.TXT"));
    cpu.write8(buffer, 'y');
    CHECK(call("WriteFile", {config, buffer, 1, done, 0}) == 1);
    call("CloseHandle", {config});
    std::string copied;
    std::ifstream(root / "save" / "GameData" / "Config.TXT") >> copied;
    CHECK(copied == "xy");
    std::string original;
    std::ifstream(root / "game" / "GameData" / "Config.TXT") >> original;
    CHECK(original == "x");
    // A search lists the drive's own files with the copies, each name once,
    // though the folder has a writable copy.
    std::ofstream(root / "game" / "GameData" / "standard.snp") << "x";
    std::vector<std::string> names;
    const uint32_t found = process.memory().alloc(320);
    cpu.writeString(mem, "C:\\GameData\\*", 64);
    const uint32_t search = call("FindFirstFileA", {mem, found});
    for (uint32_t more = search != 0xffffffffu; more; more = call("FindNextFileA", {search, found}))
        names.push_back(cpu.string(found + 44));
    call("FindClose", {search});
    CHECK(names == std::vector<std::string>({"Config.TXT", "exist.nam", "standard.snp"}));
    // A view mapped for writing goes back into its file when let go, the
    // file made as long as the mapping (Mummy's grid, pieces.tga); a view
    // only read doesn't.
    cpu.writeString(mem, "C:\\GameData\\mapped.bin", 64);
    const uint32_t file = call("CreateFileA", {mem, 0xc0000000u, 0, 0, 2, 0x80, 0});
    const uint32_t mapping = call("CreateFileMappingA", {file, 0, 4, 0, 4, 0}); // PAGE_READWRITE
    const uint32_t view = call("MapViewOfFile", {mapping, 2, 0, 0, 0});         // FILE_MAP_WRITE
    CHECK(stdfs::file_size(root / "save" / "GameData" / "mapped.bin") == 4);
    cpu.write32(view, 0x64636261); // "abcd"
    CHECK(call("UnmapViewOfFile", {view}) == 1);
    const uint32_t read = call("MapViewOfFile", {mapping, 4, 0, 0, 0}); // FILE_MAP_READ
    cpu.write8(read, 'z');
    call("UnmapViewOfFile", {read});
    call("CloseHandle", {mapping});
    call("CloseHandle", {file});
    std::string mapped;
    std::ifstream(root / "save" / "GameData" / "mapped.bin") >> mapped;
    CHECK(mapped == "abcd");
    // The shell's folders: My Documents made among the writes when asked
    // to, and by SHFOLDER.DLL as by SHELL32 (Scooby.exe asks so).
    const uint32_t path = process.memory().alloc(260);
    cpu.writeString(mem, "shfolder.dll", 64);
    const uint32_t shfolder = call("LoadLibraryA", {mem});
    cpu.writeString(mem, "SHGetFolderPathA", 64);
    const uint32_t folderPath = call("GetProcAddress", {shfolder, mem});
    CHECK(shfolder != 0 && folderPath != 0);
    uint32_t r = 0;
    CHECK(!cpu.call(folderPath, {0, 5, 0, 0, path}, r) && r == 1); // S_FALSE: not there, not made
    CHECK(!cpu.call(folderPath, {0, 0x8005, 0, 0, path}, r) && r == 0);
    CHECK(cpu.string(path) == "C:\\My Documents" && stdfs::is_directory(root / "save" / "My Documents"));
    CHECK(!cpu.call(folderPath, {0, 0x7f, 0, 0, path}, r) && r == 0x80070057u); // E_INVALIDARG
    stdfs::remove_all(root);
}

// A CD-ROM's volume and size, in its own sectors, by a hard disk's.
void testWin32Disc() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::Win32Process::Drive drive;
    drive.root = std::filesystem::temp_directory_path();
    process.addDrive(drive);
    drive.letter = 'D';
    drive.type = 5;
    drive.label = "DISC";
    process.addDrive(drive);
    drive.letter = 'E';
    drive.unicodeNames = false;
    process.addDrive(drive);
    const uint32_t mem = process.memory().alloc(64);
    const auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.standIn("KERNEL32.dll", name), args, r));
        return r;
    };
    const auto flags = [&](const char *root) {
        cpu.writeString(mem, root, 8);
        CHECK(call("GetVolumeInformationA", {mem, mem + 16, 16, 0, 0, mem + 8, 0, 0}) == 1);
        return cpu.read32(mem + 8);
    };
    CHECK(flags("C:\\") == 6 && flags("D:\\") == 4 && flags("E:\\") == 0 && cpu.string(mem + 16) == "DISC");
    // Sectors to a cluster, bytes to a sector, clusters free and in all.
    CHECK(call("GetDiskFreeSpaceA", {mem, mem + 32, mem + 36, mem + 40, mem + 44}) == 1);
    CHECK(cpu.read32(mem + 32) == 1 && cpu.read32(mem + 36) == 2048 && cpu.read32(mem + 40) == 0);
    cpu.writeString(mem, "C:\\", 8);
    CHECK(call("GetDiskFreeSpaceA", {mem, mem + 32, mem + 36, mem + 40, mem + 44}) == 1);
    CHECK(cpu.read32(mem + 36) == 512 && cpu.read32(mem + 40) != 0);
}

// A serial port the host provides (Win32Process::openSerialPort): plain
// reads, and overlapped ones left pending until there are bytes.
void testWin32SerialPort() {
    struct Port : x86::DeviceObject {
        std::string incoming;
        std::string written;
        bool read(x86::Cpu &c, uint32_t buffer, uint32_t size, bool, uint32_t &done, uint32_t &) override {
            done = uint32_t(std::min<size_t>(size, incoming.size()));
            for (uint32_t i = 0; i < done; ++i)
                c.write8(buffer + i, uint8_t(incoming[i]));
            incoming.erase(0, done);
            return true;
        }
        bool write(x86::Cpu &c, uint32_t buffer, uint32_t size, uint32_t &done, uint32_t &) override {
            for (uint32_t i = 0; i < size; ++i)
                written += char(c.read8(buffer + i));
            done = size;
            return true;
        }
        bool readable() override { return !incoming.empty(); }
    };
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    // A drive, as devices are opened by the drives' stand-ins (CreateFileA),
    // and host threads, which signal the overlapped reads' events.
    x86::Win32Process::Drive c;
    c.root = std::filesystem::temp_directory_path();
    process.addDrive(c);
    process.useHostThreads();
    auto port = std::make_shared<Port>();
    int opened = 0;
    process.openSerialPort = [&](int n) -> std::shared_ptr<x86::DeviceObject> {
        opened = n;
        return n == 2 ? port : nullptr;
    };
    auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.standIn("KERNEL32.dll", name), args, r));
        return r;
    };
    const uint32_t mem = process.memory().alloc(256);
    cpu.writeString(mem, "\\\\.\\COM2", 16);
    const uint32_t h = call("CreateFileA", {mem, 0xc0000000u, 0, 0, 3, 0x40000080u, 0});
    CHECK(opened == 2 && h != 0xffffffffu && call("GetFileType", {h}) == 2);
    cpu.writeString(mem, "COM1", 16);
    CHECK(call("CreateFileA", {mem, 0xc0000000u, 0, 0, 3, 0, 0}) == 0xffffffffu && opened == 1);
    // Written and read plainly.
    cpu.writeString(mem + 16, "hi", 3);
    const uint32_t done = mem + 32;
    const uint32_t buffer = mem + 64;
    const uint32_t overlapped = mem + 128;
    CHECK(call("WriteFile", {h, mem + 16, 2, done, 0}) == 1 && port->written == "hi" && cpu.read32(done) == 2);
    port->incoming = "abc";
    CHECK(call("ReadFile", {h, buffer, 2, done, 0}) == 1 && cpu.read32(done) == 2 && cpu.read8(buffer + 1) == 'b');
    // Overlapped: what's there at once; then nothing, pending, its event
    // signalled when bytes come, which GetOverlappedResult takes.
    const uint32_t event = call("CreateEventA", {0, 1, 0, 0});
    cpu.write32(overlapped + 16, event);
    CHECK(call("ReadFile", {h, buffer, 8, done, overlapped}) == 1 && cpu.read32(done) == 1 && cpu.read8(buffer) == 'c');
    CHECK(call("ReadFile", {h, buffer, 8, done, overlapped}) == 0 && process.lastError() == 997);
    CHECK(call("WaitForSingleObject", {event, 0}) == 0x102); // WAIT_TIMEOUT
    CHECK(call("GetOverlappedResult", {h, overlapped, done, 0}) == 0 && process.lastError() == 996);
    port->incoming = "xyz";
    CHECK(call("WaitForSingleObject", {event, 0}) == 0);
    CHECK(call("GetOverlappedResult", {h, overlapped, done, 0}) == 1 && cpu.read32(done) == 3 &&
          cpu.read8(buffer + 2) == 'z');
    CHECK(call("CloseHandle", {h}) == 1);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.drives", {
                                     {"files", [](const std::filesystem::path &) { testWin32Files(); }},
                                     {"disc", [](const std::filesystem::path &) { testWin32Disc(); }},
                                     {"serial port", [](const std::filesystem::path &) { testWin32SerialPort(); }},
                                 });
