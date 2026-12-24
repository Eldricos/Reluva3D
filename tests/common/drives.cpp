// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Windows emulator's drives (Win32Process::addDrive): folders of this
// machine as drive letters, with writes kept apart; what a program reads of
// them besides plain files; and a serial port the host provides, read
// plainly and overlapped.
//
//   reluva-tests common.unit.drives

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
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
// What a program reads of its drives besides plain files: temporary
// files, copies, .INI files, RIFF files through mmio, the version a file
// carries and the fonts it brings.
void testWin32FileOddsAndEnds() {
    namespace stdfs = std::filesystem;
    const stdfs::path root = stdfs::temp_directory_path() / "reluva_win32_file_odds";
    stdfs::remove_all(root);
    stdfs::create_directories(root / "game" / "fonts");
    std::ofstream(root / "game" / "fonts" / "Face.ttf") << "x";
    std::ofstream(root / "game" / "game.ini") << "; set up\n[Video]\nMode = 640x480\nDepth=8 bits\n"
                                              << "Name=\"quoted\"\n\n[other]\nMode=no\n";
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::Win32Process::Drive c;
    c.root = root / "game";
    c.writable = root / "save";
    process.addDrive(c);
    process.addDrive({'D', root / "game", {}, 5, "CD", 1});
    auto call = [&](const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.standIn(dll, name), args, r));
        return r;
    };
    const char *k = "KERNEL32.dll";
    auto text = [&](const std::string &value) {
        const uint32_t a = process.memory().alloc(uint32_t(value.size() + 1));
        cpu.writeString(a, value, uint32_t(value.size() + 1));
        return a;
    };
    const uint32_t buffer = process.memory().alloc(512);

    // The temporary folder, and a file made in it with the first free name.
    CHECK(call(k, "GetTempPathA", {4, buffer}) == 17);
    CHECK(call(k, "GetTempPathA", {260, buffer}) == 16 && cpu.string(buffer) == "C:\\WINDOWS\\TEMP\\");
    CHECK(call(k, "GetTempFileNameA", {text("C:\\"), text("PFIX"), 0, buffer}) == 1 &&
          cpu.string(buffer) == "C:\\PFI1.TMP" && stdfs::exists(root / "save" / "PFI1.TMP"));
    CHECK(call(k, "GetTempFileNameA", {text("C:\\"), text("PFI"), 0, buffer}) == 2);
    CHECK(call(k, "GetTempFileNameA", {text("C:\\"), text("A"), 0x1f, buffer}) == 0x1f &&
          cpu.string(buffer) == "C:\\A1F.TMP" && !stdfs::exists(root / "save" / "A1F.TMP"));
    CHECK(call(k, "GetTempFileNameA", {text("D:\\"), text("A"), 0, buffer}) == 0);

    // A copy: onto the writable drive only, over a file only if allowed.
    CHECK(call(k, "CopyFileA", {text("C:\\game.ini"), text("C:\\copy.ini"), 1}) == 1 &&
          stdfs::exists(root / "save" / "copy.ini"));
    CHECK(call(k, "CopyFileA", {text("C:\\game.ini"), text("C:\\copy.ini"), 1}) == 0 &&
          call(k, "GetLastError", {}) == 80);
    CHECK(call(k, "CopyFileA", {text("C:\\game.ini"), text("C:\\copy.ini"), 0}) == 1);
    CHECK(call(k, "CopyFileA", {text("C:\\none.ini"), text("C:\\x.ini"), 0}) == 0);
    CHECK(call(k, "CopyFileA", {text("C:\\game.ini"), text("D:\\x.ini"), 0}) == 0);

    // A temporary file (FILE_FLAG_DELETE_ON_CLOSE): gone once it's closed.
    const uint32_t temporary = call(k, "CreateFileA", {text("C:\\t80.1"), 0xc0000000, 0, 0, 2, 0x04000080, 0});
    CHECK(temporary != 0xffffffff && stdfs::exists(root / "save" / "t80.1"));
    CHECK(call(k, "CloseHandle", {temporary}) == 1 && !stdfs::exists(root / "save" / "t80.1"));

    // The Open dialog: the files its name's wildcard shows, put to the
    // host; the answer written back as Windows writes it.
    stdfs::create_directories(root / "game" / "cities");
    for (const char *name : {"A.sc2", "B.SC2", "c.txt"})
        std::ofstream(root / "game" / "cities" / name) << "x";
    x86::Win32Process::FileDialog asked;
    std::optional<std::string> answer = "B.SC2";
    process.fileDialog = [&](const x86::Win32Process::FileDialog &d) {
        asked = d;
        return answer;
    };
    const char *dlg = "comdlg32.dll";
    const uint32_t ofn = process.memory().alloc(76);
    const uint32_t name = process.memory().alloc(260);
    const uint32_t title = process.memory().alloc(64);
    cpu.write32(ofn, 76);
    cpu.write32(ofn + 28, name);
    cpu.write32(ofn + 32, 260);
    cpu.write32(ofn + 36, title);
    cpu.write32(ofn + 40, 64);
    cpu.writeString(name, "C:\\cities\\*.sc2", 260);
    CHECK(call(dlg, "GetOpenFileNameA", {ofn}) == 1 && !asked.save && asked.folder == "C:\\cities\\" &&
          (asked.files == std::vector<std::string>{"A.sc2", "B.SC2"}) && asked.name.empty());
    CHECK(cpu.string(name) == "C:\\cities\\B.SC2" && cpu.read16(ofn + 56) == 10 && cpu.read16(ofn + 58) == 12 &&
          cpu.string(title) == "B.SC2");
    // A title's buffer with no size given still gets the title, as
    // Streets of SimCity's dialog needs.
    cpu.write32(ofn + 40, 0);
    cpu.writeString(title, "*.sc2", 64);
    cpu.writeString(name, "C:\\cities\\*.sc2", 260);
    answer = "A.sc2";
    CHECK(call(dlg, "GetOpenFileNameA", {ofn}) == 1 && cpu.string(title) == "A.sc2");
    cpu.write32(ofn + 40, 64);
    // Saving: the filter's patterns, in lpstrInitialDir, and lpstrDefExt.
    const uint32_t filter = process.memory().alloc(32);
    cpu.writeString(filter, "Text", 32);
    cpu.writeString(filter + 5, "*.txt", 27);
    cpu.write8(filter + 11, 0);
    cpu.write32(ofn + 12, filter);
    cpu.write32(ofn + 44, text("C:\\cities"));
    cpu.write32(ofn + 60, text("txt"));
    cpu.write8(name, 0);
    answer = "notes";
    CHECK(call(dlg, "GetSaveFileNameA", {ofn}) == 1 && asked.save &&
          (asked.files == std::vector<std::string>{"c.txt"}) && cpu.string(name) == "C:\\cities\\notes.txt");
    // Cancel; a name too long for the program's buffer.
    answer.reset();
    CHECK(call(dlg, "GetOpenFileNameA", {ofn}) == 0 && call(dlg, "CommDlgExtendedError", {}) == 0);
    answer = "notes";
    cpu.write32(ofn + 32, 8);
    CHECK(call(dlg, "GetOpenFileNameA", {ofn}) == 0 && call(dlg, "CommDlgExtendedError", {}) == 0x3003);

    // .INI files: names in any case, quotes taken off, a default where
    // there's no key; a section's keys, nul after each.
    const uint32_t ini = text("C:\\GAME.INI");
    CHECK(call(k, "GetPrivateProfileStringA", {text("video"), text("MODE"), text("-"), buffer, 64, ini}) == 7 &&
          cpu.string(buffer) == "640x480");
    CHECK(call(k, "GetPrivateProfileStringA", {text("Video"), text("Name"), 0, buffer, 64, ini}) == 6 &&
          cpu.string(buffer) == "quoted");
    CHECK(call(k, "GetPrivateProfileStringA", {text("Video"), text("Mode"), 0, buffer, 4, ini}) == 3 &&
          cpu.string(buffer) == "640");
    CHECK(call(k, "GetPrivateProfileStringA", {text("Video"), text("Size"), text("big"), buffer, 64, ini}) == 3 &&
          cpu.string(buffer) == "big");
    CHECK(call(k, "GetPrivateProfileStringA", {text("Video"), 0, 0, buffer, 64, ini}) == 16 &&
          cpu.string(buffer) == "Mode" && cpu.string(buffer + 5) == "Depth" && cpu.string(buffer + 11) == "Name" &&
          cpu.read8(buffer + 16) == 0);
    CHECK(call(k, "GetPrivateProfileIntA", {text("Video"), text("Depth"), 16, ini}) == 8);
    CHECK(call(k, "GetPrivateProfileIntA", {text("Video"), text("Mode"), 16, ini}) == 640);
    CHECK(call(k, "GetPrivateProfileIntA", {text("Video"), text("Name"), 16, ini}) == 16);
    CHECK(call(k, "GetPrivateProfileIntA", {text("Video"), text("Rate"), 60, text("C:\\none.ini")}) == 60);

    // A RIFF WAVE file through mmio: into the form, to its chunks, read
    // with mmioRead and through the buffer the program reads itself.
    {
        std::ofstream wave(root / "game" / "beep.wav", std::ios::binary);
        auto u32 = [&](uint32_t v) { wave.write(reinterpret_cast<const char *>(&v), 4); };
        wave << "RIFF";
        u32(4 + 8 + 4 + 8 + 3 + 1);
        wave << "WAVEfmt ";
        u32(4);
        wave << "abcd" << "data";
        u32(3);
        wave << "xyz" << '\0';
    }
    const char *w = "WINMM.dll";
    const uint32_t info = process.memory().alloc(72);
    std::fill_n(cpu.memory().data() + info, 72, uint8_t(0));
    const uint32_t mmio = call(w, "mmioOpenA", {text("C:\\beep.wav"), info, 0x10000}); // MMIO_ALLOCBUF
    CHECK(mmio != 0);
    CHECK(call(w, "mmioOpenA", {text("C:\\none.wav"), 0, 0}) == 0);
    const uint32_t riff = process.memory().alloc(20);
    const uint32_t chunk = process.memory().alloc(20);
    cpu.write32(riff + 8, 0x45564157); // "WAVE"
    CHECK(call(w, "mmioDescend", {mmio, riff, 0, 0x20}) == 0 && cpu.read32(riff + 4) == 28 &&
          cpu.read32(riff + 12) == 8);
    cpu.write32(chunk, 0x61746164); // "data", past "fmt "
    CHECK(call(w, "mmioDescend", {mmio, chunk, riff, 0x10}) == 0 && cpu.read32(chunk + 4) == 3 &&
          cpu.read32(chunk + 12) == 32);
    CHECK(call(w, "mmioRead", {mmio, buffer, 3}) == 3 && cpu.string(buffer, 3) == "xyz");
    CHECK(call(w, "mmioAscend", {mmio, chunk, 0}) == 0 && call(w, "mmioSeek", {mmio, 0, 1}) == 36);
    cpu.write32(chunk, 0x20746d66); // "fmt ": behind, so not found from here
    CHECK(call(w, "mmioDescend", {mmio, chunk, riff, 0x10}) == 265);
    CHECK(call(w, "mmioSeek", {mmio, 12, 0}) == 12);
    CHECK(call(w, "mmioDescend", {mmio, chunk, riff, 0x10}) == 0);
    // The buffer the program reads itself: from the chunk's data to the
    // file's end, then on from where it read to.
    CHECK(call(w, "mmioGetInfo", {mmio, info, 0}) == 0);
    const uint32_t next = cpu.read32(info + 28);
    CHECK(cpu.string(next, 4) == "abcd" && cpu.read32(info + 32) == cpu.read32(info + 24) + 16);
    cpu.write32(info + 28, next + 4);
    CHECK(call(w, "mmioAdvance", {mmio, info, 0}) == 0 && cpu.read32(info + 28) == cpu.read32(info + 24) &&
          cpu.read32(info + 40) == 24 && cpu.string(cpu.read32(info + 28), 4) == "data");
    CHECK(call(w, "mmioClose", {mmio, 0}) == 0 && call(w, "mmioClose", {mmio, 0}) == 5);

    // No version in a file that isn't a program; a font file counted.
    CHECK(call("VERSION.dll", "GetFileVersionInfoSizeA", {text("C:\\game.ini"), buffer}) == 0);
    CHECK(call("GDI32.dll", "AddFontResourceA", {text("C:\\fonts\\face.ttf")}) == 1);
    CHECK(call("GDI32.dll", "AddFontResourceA", {text("C:\\fonts\\none.ttf")}) == 0);
    stdfs::remove_all(root);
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
    kSuite("common.unit.drives",
           {
               {"files", [](const std::filesystem::path &) { testWin32Files(); }},
               {"file odds and ends", [](const std::filesystem::path &) { testWin32FileOddsAndEnds(); }},
               {"serial port", [](const std::filesystem::path &) { testWin32SerialPort(); }},
           });
