// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Windows emulator's drives (Win32Process::addDrive): folders of this
// machine as drive letters, with writes kept apart, and a serial port the
// host provides, read plainly and overlapped; and the folders read for
// names spelled another way, kept while they don't change.
//
//   reluva-tests common.unit.drives

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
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
    // A folder with a writable copy lists the drive's own files too
    // (Nightfire's engine looks for Audio.dll so, at the drive's root).
    std::vector<std::string> found;
    cpu.writeString(mem, "C:\\GameData\\*.*", 64);
    const uint32_t data = process.memory().alloc(320); // WIN32_FIND_DATAA, its name at +44
    for (uint32_t find = call("FindFirstFileA", {mem, data}), more = find != 0xffffffffu; more;
         more = call("FindNextFileA", {find, data}))
        found.push_back(cpu.string(data + 44));
    CHECK((found == std::vector<std::string>{"Config.TXT", "exist.nam"}));
    cpu.writeString(mem, "config.txt", 64);
    CHECK(call("FindFirstFileA", {mem, data}) != 0xffffffffu && cpu.string(data + 44) == "Config.TXT");
    CHECK(cpu.read32(data) == 0x20 && cpu.read32(data + 32) == 1); // FILE_ATTRIBUTE_ARCHIVE, its size
    // A search in a folder that isn't there reads no folder (Nightfire
    // looks for sounds in folders it hasn't, over and over).
    const uint64_t searched = x86::Win32Process::fileWork().foldersSearched;
    cpu.writeString(mem, "C:\\GameData\\Sounds\\*.wav", 64);
    CHECK(call("FindFirstFileA", {mem, data}) == 0xffffffffu && call("GetLastError", {}) == 2);
    CHECK(x86::Win32Process::fileWork().foldersSearched == searched);
    // A file of the game's opened for writing is read from where it is
    // until it's written; then it's copied, with what was read kept.
    cpu.writeString(mem, "C:\\GameData\\Config.txt", 64);
    const uint32_t config = call("CreateFileA", {mem, 0xc0000000u, 0, 0, 3, 0x80, 0}); // OPEN_EXISTING
    const uint32_t buffer = mem + 128;
    const uint32_t done = mem + 192;
    CHECK(config != 0xffffffffu && call("ReadFile", {config, buffer, 1, done, 0}) == 1 && cpu.read8(buffer) == 'x');
    CHECK(!stdfs::exists(root / "save" / "GameData" / "Config.TXT"));
    // A read has cached code checked again only where it lands on code's
    // pages, not after every read (Nightfire reads its sounds as it plays).
    const auto epochMoves = [&](const char *name, const std::vector<uint32_t> &args) {
        const uint32_t before = cpu.codeEpoch();
        call(name, args);
        return cpu.codeEpoch() - before;
    };
    const uint32_t plain = epochMoves("GetLastError", {});
    call("SetFilePointer", {config, 0, 0, 0});
    CHECK(epochMoves("ReadFile", {config, buffer, 1, done, 0}) == plain);
    // On a page of its own, with the page before it (code too) free.
    const uint32_t ret = ((process.memory().alloc(3 * 4096) + 4095) & ~4095u) + 4096;
    cpu.write8(ret, 0xc3);
    uint32_t unused = 0;
    CHECK(!cpu.call(ret, {}, unused));
    call("SetFilePointer", {config, 0, 0, 0});
    CHECK(epochMoves("ReadFile", {config, ret + 64, 1, done, 0}) == plain + 1 && cpu.read8(ret + 64) == 'x');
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

// A folder read for a name spelled another way is read once while it
// doesn't change (Nightfire looks for sounds that aren't there, in the
// same folders, over and over), and again once it has.
void testFolderNames() {
    namespace stdfs = std::filesystem;
    const stdfs::path root = stdfs::temp_directory_path() / "reluva_folder_names";
    stdfs::remove_all(root);
    stdfs::create_directories(root / "game" / "Sound");
    std::ofstream(root / "game" / "Sound" / "Shot.WAV") << "x";
    const auto longAgo = stdfs::file_time_type::clock::now() - std::chrono::hours(1);
    const auto settle = [&] {
        stdfs::last_write_time(root / "game", longAgo);
        stdfs::last_write_time(root / "game" / "Sound", longAgo);
    };
    settle();
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::Win32Process::Drive c;
    c.root = root / "game";
    process.addDrive(c);
    const uint64_t before = x86::Win32Process::foldersRead();
    CHECK(process.hostPath("C:\\SOUND\\SHOT.wav", false) == root / "game" / "Sound" / "Shot.WAV");
    CHECK(process.hostPath("C:\\SOUND\\gone.wav", false) == root / "game" / "Sound" / "gone.wav");
    const uint64_t once = x86::Win32Process::foldersRead();
    CHECK(once > before);
    for (int i = 0; i < 3; ++i)
        CHECK(process.hostPath("C:\\SOUND\\gone.wav", false) == root / "game" / "Sound" / "gone.wav");
    CHECK(process.hostPath("C:\\SOUND\\SHOT.wav", false) == root / "game" / "Sound" / "Shot.WAV");
    CHECK(x86::Win32Process::foldersRead() == once);
#if defined(_WIN32) || defined(__APPLE__)
    // Where the system ignores case, a name kept is taken without asking
    // it, and one not kept with a question, not a folder read.
    const uint64_t asked = x86::Win32Process::fileWork().queries;
    CHECK(process.hostPath("C:\\SOUND\\SHOT.wav", false) == root / "game" / "Sound" / "Shot.WAV");
    CHECK(x86::Win32Process::fileWork().queries == asked);
    CHECK(process.hostPath("C:\\SOUND\\gone.wav", false) == root / "game" / "Sound" / "gone.wav");
    CHECK(x86::Win32Process::fileWork().queries == asked + 1);
    CHECK(x86::Win32Process::foldersRead() == once);
#endif
    // A file made there: the folder has changed, so it's read again.
    std::ofstream(root / "game" / "Sound" / "Gone.Wav") << "y";
    CHECK(process.hostPath("C:\\SOUND\\gone.wav", false) == root / "game" / "Sound" / "Gone.Wav");
    // Changed again at a time a coarse file system gives as the same: as
    // it changed a moment ago, it wasn't kept.
    const auto changed = stdfs::last_write_time(root / "game" / "Sound");
    CHECK(process.hostPath("C:\\SOUND\\late.wav", false) == root / "game" / "Sound" / "late.wav");
    std::ofstream(root / "game" / "Sound" / "Late.WAV") << "z";
    stdfs::last_write_time(root / "game" / "Sound", changed);
    CHECK(process.hostPath("C:\\SOUND\\late.wav", false) == root / "game" / "Sound" / "Late.WAV");
    // And kept once it's settled.
    settle();
    CHECK(process.hostPath("C:\\SOUND\\GONE.wav", false) == root / "game" / "Sound" / "Gone.Wav");
    const uint64_t again = x86::Win32Process::foldersRead();
    CHECK(process.hostPath("C:\\SOUND\\GONE.wav", false) == root / "game" / "Sound" / "Gone.Wav");
    CHECK(x86::Win32Process::foldersRead() == again);
    stdfs::remove_all(root);
}

// A serial port the host provides (Win32Process::openSerialPort): plain
// reads, and overlapped ones left pending until there are bytes.
// Files written closed on a thread of their own (closeFilesBehind): the
// program told at once, what it wrote there to read meanwhile; moving,
// removing or writing one waits for its close, and so does a folder's
// removal; another file doesn't.
void testClosesBehind() {
    namespace stdfs = std::filesystem;
    const stdfs::path root = stdfs::temp_directory_path() / "reluva_closes_behind";
    stdfs::remove_all(root);
    stdfs::create_directories(root / "game" / "Save");
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::Win32Process::Drive c;
    c.root = root / "game";
    c.writable = root / "save";
    process.addDrive(c);
    // Each close held back until let go.
    std::mutex mutex;
    std::condition_variable changed;
    int letGo = 0;
    int closed = 0;
    process.closeFilesBehind([&](std::FILE *f) {
        std::unique_lock<std::mutex> lock(mutex);
        changed.wait(lock, [&] { return letGo > closed; });
        std::fclose(f);
        ++closed;
        changed.notify_all();
    });
    const auto release = [&] {
        const std::lock_guard<std::mutex> lock(mutex);
        ++letGo;
        changed.notify_all();
    };
    auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.standIn("KERNEL32.dll", name), args, r));
        return r;
    };
    const uint32_t mem = process.memory().alloc(256);
    const uint32_t other = process.memory().alloc(256);
    const uint32_t buf = process.memory().alloc(16);
    const x86::Win32Process::FileWork before = x86::Win32Process::fileWork();
    const auto write = [&](const char *name, const char *text) {
        cpu.writeString(mem, name, 64);
        const uint32_t h = call("CreateFileA", {mem, 0x40000000u, 0, 0, 2, 0x80, 0}); // CREATE_ALWAYS
        CHECK(h != 0xffffffffu);
        cpu.writeString(buf, text, 16);
        CHECK(call("WriteFile", {h, buf, uint32_t(std::strlen(text)), 0, 0}) == 1);
        CHECK(call("CloseHandle", {h}) == 1); // at once
    };
    write("C:\\Save\\a.sav", "saved");
    write("C:\\Save\\b.sav", "other");
    CHECK(x86::Win32Process::fileWork().closedBehind == before.closedBehind + 2);
    // Read back, not waiting.
    cpu.writeString(mem, "C:\\Save\\a.sav", 64);
    const uint32_t h = call("CreateFileA", {mem, 0x80000000u, 0, 0, 3, 0x80, 0});
    CHECK(h != 0xffffffffu && call("ReadFile", {h, buf, 16, 0, 0}) == 1 && cpu.string(buf) == "saved");
    CHECK(call("CloseHandle", {h}) == 1);
    CHECK(x86::Win32Process::fileWork().closedBehind == before.closedBehind + 2); // not written: closed here
    CHECK(x86::Win32Process::fileWork().waits == before.waits);
    // a.sav moved, once its close (the first) is let go; b.sav still held.
    std::thread letting([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        release();
    });
    cpu.writeString(other, "C:\\Save\\c.sav", 64);
    CHECK(call("MoveFileA", {mem, other}) == 1);
    letting.join();
    {
        const std::lock_guard<std::mutex> lock(mutex);
        CHECK(closed == 1);
    }
    const x86::Win32Process::FileWork moved = x86::Win32Process::fileWork();
    CHECK(moved.waits == before.waits + 1 && moved.waitedNs - before.waitedNs >= 40'000'000);
    CHECK(stdfs::exists(root / "save" / "Save" / "c.sav") && !stdfs::exists(root / "save" / "Save" / "a.sav"));
    // Writing a new file doesn't wait for b.sav; removing its folder does.
    write("C:\\Save\\d.sav", "new");
    CHECK(x86::Win32Process::fileWork().waits == moved.waits);
    letting = std::thread([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        release(); // b.sav
        release(); // d.sav
    });
    cpu.writeString(mem, "C:\\Save", 64);
    call("RemoveDirectoryA", {mem});
    letting.join();
    {
        const std::lock_guard<std::mutex> lock(mutex);
        CHECK(closed == 3);
    }
    CHECK(x86::Win32Process::fileWork().waits == moved.waits + 1);
    std::ifstream in(root / "save" / "Save" / "b.sav");
    std::string text;
    in >> text;
    CHECK(text == "other");
    in.close();
    stdfs::remove_all(root);
}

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
                                     {"folder names", [](const std::filesystem::path &) { testFolderNames(); }},
                                     {"closes behind", [](const std::filesystem::path &) { testClosesBehind(); }},
                                     {"serial port", [](const std::filesystem::path &) { testWin32SerialPort(); }},
                                 });
