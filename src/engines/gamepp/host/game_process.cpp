// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/host/game_process.h"

#include "engines/gamepp/detection.h"

#include "common/fs.h"
#include "common/stream.h"

#include <string>
#include <system_error>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kMemoryMb = 512;
constexpr const char *kProgramName = "focom.exe";
constexpr const char *kFolder = "C:\\Resource\\";

// What the program does as it starts, as setup writes it, with the
// folders as the drives here have them.
constexpr const char *kSettings = "CheckAppMutex     FORCE\r\n"
                                  "CheckCD           D:\\\r\n"
                                  "LoadAppFileName   C:\\Resource\\appname.ini\r\n"
                                  "ShowLoadingPanel\r\n"
                                  "InitBase\r\n"
                                  "RPKDir            C:\\Resource\\forcecommand\r\n"
                                  "RPKDir            D:\\\\Resource\\forcecommand\r\n"
                                  "Workspace         C:\\Resource\\forcecommand\\forcecommand.gpl\r\n"
                                  "Movies            D:\\\\Resource\\Movies\r\n"
                                  "Music             C:\\Resource\\Music\r\n"
                                  "GameFiles         C:\\Resource\\GameFiles\r\n"
                                  "Players           C:\\Resource\\Players\r\n"
                                  "Run               2 1 6\r\n"
                                  "HideLoadingPanel\r\n";
// What the 1.1 update puts before them (0x404f73 in it).
constexpr const char *kPatchSetting = "RPKFile           C:\\Resource\\forcecommand\\fcv1p1.rpk\r\n";

} // namespace

GameProcess::GameProcess(const std::filesystem::path &gameFolder, const std::filesystem::path &saveFolder,
                         audio::Mixer &mixer)
    : _gameFolder(gameFolder), _cpu(std::make_unique<x86::Cpu>(kMemoryMb << 20)) {
    std::error_code ec;
    for (const char *folder : {"GameFiles", "Players", "Options"})
        std::filesystem::create_directories(saveFolder / "Resource" / folder, ec);
    std::string settings = kSettings;
    if (fs::findFile(gameFolder, kPatchArchive))
        settings.insert(0, kPatchSetting);
    writeFile(saveFolder / "Resource" / "Focom.ini", std::vector<uint8_t>(settings.begin(), settings.end()));

    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgramName, true, true);
    x86::Win32Process &p = *_process;
    p.setProgram(kProgramName, kFolder);
    p.addDrive({'C', gameFolder, saveFolder, 3, "FORCE", 0x12345678});
    p.addDrive({'D', gameFolder, {}, 5, "FOCOM_2", 0x0ced0002});
    p.timeStampFromClock();
    p.useHostThreads();
    p.inputByWindow = true; // the loading panel is a window too, made first
    p.useEraGdi();
    p.provideXpCalls();
    x86::MediaLibraries::Machine machine;
    machine.directMusicMixer = &mixer;
    _media = std::make_unique<x86::MediaLibraries>(p, machine);
    directX().formats = x86::DirectX::Formats::kPlain;
}

GameProcess::~GameProcess() = default;

Error GameProcess::load() {
    // The libraries first: the program imports from them.
    std::vector<const x86::Win32Process::Module *> libraries;
    for (const char *name : {"MSVCRT.DLL", "MSVCP60.DLL", "mss32.dll", "Smush.dll", kProgramName}) {
        const auto path = fs::findFile(_gameFolder, std::string("Resource/") + name);
        if (!path)
            return Error::fail(std::string("No ") + name + " in " + (_gameFolder / "Resource").string());
        std::vector<uint8_t> file;
        if (!readFile(*path, file))
            return Error::fail("can't read " + path->string());
        const x86::Win32Process::Module *m = nullptr;
        if (Error e = _process->load(name, file, m))
            return Error::fail(std::string(name) + ": " + e.message);
        libraries.push_back(m);
    }
    _exe = libraries.back();
    libraries.pop_back();
    for (const x86::Win32Process::Module *m : libraries)
        if (Error e = _process->attach(*m))
            return Error::fail(m->name + ": " + e.message);
    return Error::success();
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgramName) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::gamepp
