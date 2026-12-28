// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Every way Need for Speed III's program can name a file, as Reluva's
// Windows gives it (docs/engines/nfs/games/nfs3/systems/files.md): the
// inventory the content system's routing is checked against, and what
// already holds for the CD and for code.

#include "engines/nfs/host/game_host.h"
#include "tests/support/test.h"

#include <fstream>
#include <map>
#include <regex>
#include <string>
#include <vector>

namespace {

namespace stdfs = std::filesystem;

// What a function does with files, which says what the content system
// must do with it (files.md, The inventory).
enum class Access {
    kOpen,       // a name opened to a handle
    kHandle,     // works on a handle already open
    kEnumerate,  // lists a folder
    kAttributes, // reads about a file by name
    kChange,     // changes the files by name: deletes, renames, makes folders
    kMapping,    // a file's bytes mapped to memory
    kNames,      // works on names alone, or the folders the program sees
    kDrives,     // drives, volumes and the CD
    kCode,       // loads or runs code
    kNone,       // has "file" in its name, or such, but touches none
};

const std::map<std::string, Access> &inventory() {
    static const std::map<std::string, Access> kInventory = {
        {"kernel32.dll!CreateFileA", Access::kOpen},
        {"kernel32.dll!OpenFile", Access::kOpen},
        {"kernel32.dll!_lopen", Access::kOpen},
        {"kernel32.dll!GetPrivateProfileStringA", Access::kOpen},
        {"kernel32.dll!ReadFile", Access::kHandle},
        {"kernel32.dll!WriteFile", Access::kHandle},
        {"kernel32.dll!SetFilePointer", Access::kHandle},
        {"kernel32.dll!GetFileSize", Access::kHandle},
        {"kernel32.dll!GetFileTime", Access::kHandle},
        {"kernel32.dll!GetFileType", Access::kHandle},
        {"kernel32.dll!SetEndOfFile", Access::kHandle},
        {"kernel32.dll!FlushFileBuffers", Access::kHandle},
        {"kernel32.dll!GetOverlappedResult", Access::kHandle},
        {"kernel32.dll!_lread", Access::kHandle},
        {"kernel32.dll!_llseek", Access::kHandle},
        {"kernel32.dll!_lclose", Access::kHandle},
        {"kernel32.dll!_hread", Access::kHandle},
        {"kernel32.dll!_hwrite", Access::kHandle},
        {"kernel32.dll!FindFirstFileA", Access::kEnumerate},
        {"kernel32.dll!FindNextFileA", Access::kEnumerate},
        {"kernel32.dll!FindClose", Access::kEnumerate},
        {"kernel32.dll!GetFileAttributesA", Access::kAttributes},
        {"kernel32.dll!SetFileAttributesA", Access::kAttributes},
        {"version.dll!GetFileVersionInfoA", Access::kAttributes},
        {"version.dll!GetFileVersionInfoSizeA", Access::kAttributes},
        {"kernel32.dll!DeleteFileA", Access::kChange},
        {"kernel32.dll!MoveFileA", Access::kChange},
        {"kernel32.dll!CreateDirectoryA", Access::kChange},
        {"kernel32.dll!RemoveDirectoryA", Access::kChange},
        {"kernel32.dll!CreateFileMappingA", Access::kMapping},
        {"kernel32.dll!OpenFileMappingA", Access::kMapping},
        {"kernel32.dll!MapViewOfFile", Access::kMapping},
        {"kernel32.dll!MapViewOfFileEx", Access::kMapping},
        {"kernel32.dll!FlushViewOfFile", Access::kMapping},
        {"kernel32.dll!UnmapViewOfFile", Access::kMapping},
        {"kernel32.dll!GetCurrentDirectoryA", Access::kNames},
        {"kernel32.dll!SetCurrentDirectoryA", Access::kNames},
        {"kernel32.dll!GetFullPathNameA", Access::kNames},
        {"kernel32.dll!GetWindowsDirectoryA", Access::kNames},
        {"kernel32.dll!GetSystemDirectoryA", Access::kNames},
        {"kernel32.dll!GetModuleFileNameA", Access::kNames},
        {"kernel32.dll!GetModuleFileNameW", Access::kNames},
        {"kernel32.dll!GetShortPathNameA", Access::kNames},
        {"kernel32.dll!GetTempPathA", Access::kNames},
        {"shell32.dll!SHGetFolderPathA", Access::kNames},
        {"shell32.dll!SHGetPathFromIDListA", Access::kNames},
        {"shfolder.dll!SHGetFolderPathA", Access::kNames},
        {"kernel32.dll!GetLogicalDrives", Access::kDrives},
        {"kernel32.dll!GetLogicalDriveStringsA", Access::kDrives},
        {"kernel32.dll!GetDriveTypeA", Access::kDrives},
        {"kernel32.dll!GetVolumeInformationA", Access::kDrives},
        {"kernel32.dll!GetDiskFreeSpaceA", Access::kDrives},
        {"kernel32.dll!SetErrorMode", Access::kDrives},
        {"kernel32.dll!LoadLibraryA", Access::kCode},
        {"kernel32.dll!FreeLibrary", Access::kCode},
        {"kernel32.dll!GetModuleHandleA", Access::kCode},
        {"kernel32.dll!GetProcAddress", Access::kCode},
        {"kernel32.dll!LoadModule", Access::kCode},
        {"kernel32.dll!WinExec", Access::kCode},
        {"kernel32.dll!CreateProcessA", Access::kCode},
        {"shell32.dll!ShellExecuteA", Access::kCode},
        {"kernel32.dll!CompareFileTime", Access::kNone},
        {"kernel32.dll!DisableThreadLibraryCalls", Access::kNone},
        {"kernel32.dll!FileTimeToLocalFileTime", Access::kNone},
        {"kernel32.dll!FileTimeToSystemTime", Access::kNone},
        {"kernel32.dll!FileTimeToDosDateTime", Access::kNone},
        {"kernel32.dll!GlobalFindAtomA", Access::kNone},
        {"kernel32.dll!FindResourceA", Access::kNone},
        {"kernel32.dll!GetProfileStringA", Access::kNone},
        {"kernel32.dll!GetVersion", Access::kNone},
        {"kernel32.dll!GetVersionExA", Access::kNone},
        {"version.dll!VerQueryValueA", Access::kNone},
        {"user32.dll!FindWindowA", Access::kNone},
    };
    return kInventory;
}

// A name that may well have to do with files: what the inventory must
// say something about.
bool fileLike(const std::string &name) {
    static const std::regex kPattern(
        "[^!]+!(.*(File|Director|Drive|VolumeInformation|Disk|Path|Library|Mapping|ViewOf|Module|Profile|Exec|CreateProcess|Find|Version)"
        ".*|_[lh][a-z]+)$");
    return std::regex_match(name, kPattern);
}

reluva::nfs::GameHost::Options nfs3Options(const stdfs::path &tmp) {
    reluva::nfs::GameHost::Options options;
    options.program = "nfs3.exe";
    options.saveFolder = tmp / "saves";
    return options;
}

reluva::nfs::GameFolders nfs3Folders(const stdfs::path &tmp) {
    reluva::nfs::GameFolders folders;
    folders.install = tmp / "install";
    folders.cd = tmp / "cd";
    stdfs::create_directories(folders.install);
    stdfs::create_directories(folders.cd);
    return folders;
}

void writeFile(const stdfs::path &path, const std::string &text) {
    stdfs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string fileText(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Calls of the host's functions, as the program makes them.
struct Caller {
    reluva::nfs::GameHost &host;
    uint32_t operator()(const char *dll, const char *name, const std::vector<uint32_t> &args) const {
        uint32_t result = 0;
        CHECK(!host.cpu().call(host.process().provided(dll, name), args, result));
        return result;
    }
    uint32_t text(const std::string &s) const {
        const uint32_t at = host.process().memory().alloc(uint32_t(s.size() + 1));
        host.cpu().writeString(at, s, uint32_t(s.size() + 1));
        return at;
    }
};

void testInventory(const stdfs::path &tmp) {
    reluva::nfs::GameHost host(nfs3Folders(tmp), nfs3Options(tmp));
    const std::vector<std::string> provided = host.process().providedNames();
    for (const std::string &name : provided)
        if (fileLike(name) && !inventory().count(name))
            reluva::test::fail("not in the inventory: " + name);
    for (const auto &[name, access] : inventory())
        if (std::find(provided.begin(), provided.end(), name) == provided.end())
            reluva::test::fail("in the inventory, not provided: " + name);
}

// D: is the player's copy of the CD: nothing the program does writes it.
void testCdNeverWritten(const stdfs::path &tmp) {
    const auto folders = nfs3Folders(tmp);
    writeFile(folders.cd / "GameData" / "Audio" / "pc" / "track.mus", "music");
    reluva::nfs::GameHost host(folders, nfs3Options(tmp));
    const Caller call{host};
    constexpr uint32_t kFailed = 0xffffffffu;
    const uint32_t music = call.text("D:\\GameData\\Audio\\pc\\track.mus");
    // CreateFileA(GENERIC_WRITE, OPEN_EXISTING) and OpenFile(OF_READWRITE).
    CHECK(call("KERNEL32.dll", "CreateFileA", {music, 0x40000000u, 0, 0, 3, 0, 0}) == kFailed);
    const uint32_t ofstruct = host.process().memory().alloc(136);
    CHECK(call("KERNEL32.dll", "OpenFile", {music, ofstruct, 2}) == kFailed);
    CHECK(call("KERNEL32.dll", "DeleteFileA", {music}) == 0);
    CHECK(call("KERNEL32.dll", "MoveFileA", {music, call.text("D:\\moved.mus")}) == 0);
    CHECK(call("KERNEL32.dll", "CreateDirectoryA", {call.text("D:\\new"), 0}) == 0);
    // Read, it opens.
    const uint32_t read = call("KERNEL32.dll", "OpenFile", {music, ofstruct, 0});
    CHECK(read != kFailed && read != 0);
    CHECK(fileText(folders.cd / "GameData" / "Audio" / "pc" / "track.mus") == "music");
    CHECK(!stdfs::exists(folders.cd / "moved.mus") && !stdfs::exists(folders.cd / "new"));
}

// Code comes from the install alone, never from what the game wrote.
void testCodeFromInstall(const stdfs::path &tmp) {
    const auto folders = nfs3Folders(tmp);
    const auto options = nfs3Options(tmp);
    writeFile(folders.install / "own.dll", "not a program");
    writeFile(options.saveFolder / "written.dll", "not a program");
    reluva::nfs::GameHost host(folders, options);
    std::vector<std::string> lines;
    host.log = [&](const std::string &line) { lines.push_back(line); };
    const Caller call{host};
    CHECK(call("KERNEL32.dll", "LoadLibraryA", {call.text("own.dll")}) == 0);
    CHECK(call("KERNEL32.dll", "LoadLibraryA", {call.text("written.dll")}) == 0);
    // The install's was read (and refused as no program); the written one
    // wasn't looked at.
    const auto said = [&](const std::string &what) {
        return std::any_of(lines.begin(), lines.end(), [&](const std::string &l) { return l.find(what) != l.npos; });
    };
    CHECK(said("LoadLibraryA(\"own.dll\"): ") && !said("LoadLibraryA(\"own.dll\"): not there"));
    CHECK(said("LoadLibraryA(\"written.dll\"): not there"));
    // The game still reads its own files there, as data.
    CHECK(host.process().hostPath("C:\\written.dll", false) == options.saveFolder / "written.dll");
    CHECK(host.process().ownPath("C:\\Own.DLL") == folders.install / "own.dll");
}

} // namespace

static const reluva::test::Suite kSuite("nfs.unit.files", {
                                                              {"inventory", testInventory},
                                                              {"cd never written", testCdNeverWritten},
                                                              {"code from install", testCodeFromInstall},
                                                          });
