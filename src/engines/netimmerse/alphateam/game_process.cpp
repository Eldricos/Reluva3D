// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/netimmerse/alphateam/game_process.h"

#include "common/archive.h"
#include "common/content_folders.h"
#include "common/fs.h"
#include "common/pe.h"
#include "emulation/x86/content_patch.h"
#include "engines/netimmerse/alphateam/content.h"
#include "engines/netimmerse/formats/pac_archive.h"
#include "emulation/x86/msvcp60.h"
#include "emulation/x86/msvcrt.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>

namespace reluva::netimmerse::alphateam {

namespace {

constexpr const char *kProgram = "LEGOATeam.exe";

Error readFile(const std::filesystem::path &path, std::vector<uint8_t> &out) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return Error::fail("Cannot read " + path.string());
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return Error::success();
}

} // namespace

GameProcess::GameProcess(std::filesystem::path gameDir, uint32_t memoryMb) : _dir(std::move(gameDir)) {
    _cpu = std::make_unique<x86::Cpu>(memoryMb << 20);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    _process->setProgram(kProgram, kInstallFolder);
    _process->timeStampFromClock();
    // Its files: the install folder is the game folder, a mod profile's
    // layers over it; the CD's label is the retail CD's, so its check
    // passes. What the program writes there (Game.txt: its settings and
    // progress) goes to the save folder, and is read back from there
    // first; names at its top starting ".reluva-" are Reluva's. Nothing
    // else may be written. Code is the game folder's alone: LoadLibraryA
    // finds DLLs here, and the game's own loader runs Bhvr.pac's.
    _process->mapPath = [this](const std::string &windowsPath,
                               bool forWriting) -> std::optional<std::filesystem::path> {
        const std::string folder = fs::toLower(kInstallFolder);
        const std::string path = fs::toLower(windowsPath);
        if (path.rfind(folder, 0) != 0)
            return std::nullopt;
        std::string rest = windowsPath.substr(folder.size());
        std::replace(rest.begin(), rest.end(), '\\', '/');
        while (!rest.empty() && rest.back() == '/')
            rest.pop_back();
        const std::string key = normalizeArchiveName(rest);
        const bool reluvas = fs::toLower(rest.substr(0, rest.find('/'))).starts_with(".reluva-");
        if (forWriting) {
            if (_saveDir.empty() || rest.empty() || reluvas)
                return std::nullopt;
            if (auto file = fs::findFile(_saveDir, rest))
                return file;
            const auto to = fs::pathInside(_saveDir, rest);
            std::error_code ec;
            if (to)
                std::filesystem::create_directories(to->parent_path(), ec);
            return ec ? std::nullopt : to;
        }
        if (rest.empty())
            return _dir;
        if (isCode(key))
            return fs::findFile(_dir, rest);
        if (!_saveDir.empty() && !reluvas)
            if (auto file = fs::findFile(_saveDir, rest))
                return file;
        if (_members.contains(key))
            return fs::findFile(_dir, rest);
        return findLayeredPath(_dir, _layers, rest);
    };
    _process->cdLabel = "LEGOATEN";
    x86::addMsvcrt(*_process);
    // Its sound is A3D's; what it would do on finding DirectSound too isn't
    // known.
    x86::MediaLibraries::Machine machine;
    machine.directSound = false;
    machine.a3d = true;
    _media = std::make_unique<x86::MediaLibraries>(*_process, machine);
    // Checked with these alone; what it would choose among them all isn't known.
    directX().formats = x86::DirectX::Formats::kPlain;
}

void GameProcess::setLayers(std::vector<ContentFolderLayer> layers) {
    _layers = std::move(layers);
    _members = _layers.empty() ? std::set<std::string>{} : releaseMembers(_dir);
}

Error GameProcess::load() {
    // The program and every DLL it needs that's in the game folder, found
    // by following imports; the others (Windows', the C runtime's) are
    // stood in for.
    struct Pending {
        std::string name;
        std::vector<uint8_t> file;
        std::vector<std::string> needs; // lower-case names of game modules it imports from
    };
    std::map<std::string, Pending> found; // by lower-case name
    std::function<Error(const std::string &)> find = [&](const std::string &name) -> Error {
        const std::string key = fs::toLower(name);
        if (found.count(key))
            return Error::success();
        const auto path = fs::findFile(_dir, name);
        if (!path)
            return Error::success(); // not the game's
        Pending p;
        p.name = path->filename().string();
        if (Error e = readFile(*path, p.file))
            return e;
        PeImage pe;
        if (Error e = parsePe(p.file, pe))
            return Error::fail(p.name + ": " + e.message);
        found[key] = std::move(p);
        for (const PeImage::ImportedDll &dll : pe.imports) {
            if (fs::findFile(_dir, dll.name)) {
                found[key].needs.push_back(fs::toLower(dll.name));
                if (Error e = find(dll.name))
                    return e;
            }
        }
        return Error::success();
    };
    if (!fs::findFile(_dir, kProgram))
        return Error::fail(std::string("No ") + kProgram + " in " + _dir.string());
    if (Error e = find(kProgram))
        return e;

    // Our C++ library first (the game's DLLs import Visual C++ 6's), then
    // each module after those it imports from.
    const x86::Win32Process::Module *library = nullptr;
    if (Error e = x86::loadMsvcp60(*_process, library))
        return e;
    _order.push_back(library->name);
    _modules.push_back(library);
    std::set<std::string> done;
    std::function<Error(const std::string &, int)> place = [&](const std::string &key, int depth) -> Error {
        if (done.count(key))
            return Error::success();
        if (depth > 64)
            return Error::fail("The modules import from each other in a loop");
        Pending &p = found.at(key);
        for (const std::string &need : p.needs)
            if (Error e = place(need, depth + 1))
                return e;
        done.insert(key);
        const x86::Win32Process::Module *m = nullptr;
        if (Error e = _process->load(p.name, p.file, m))
            return e;
        // Agreed to with the release's bytes; before its start-up runs.
        if (Error e = x86::applyContentPatches(*_cpu, *m, normalizeArchiveName(p.name), p.file, _patches,
                                               [this](const std::string &line) {
                                                   if (_process->output)
                                                       _process->output(line);
                                               }))
            return e;
        _order.push_back(p.name);
        _modules.push_back(m);
        return Error::success();
    };
    // The program is loaded after its DLLs, so the loader is told its place
    // (NiDirect3d.dll asks for 0x6f0000, clear of LEGOATeam.exe's).
    PeImage program;
    if (Error e = parsePe(found.at(fs::toLower(kProgram)).file, program))
        return e;
    _process->setProgramArea(uint32_t(program.imageBase), program.imageSize);
    if (Error e = place(fs::toLower(kProgram), 0))
        return e;
    // DDCycleCounter (DDPackedDirFileLib) times the program's work with
    // RDTSC around a great many of its functions, for a profile it shows
    // only when asked (the interface behaviour's, PE0300). Interpreted,
    // its Start and Stop were over a quarter of the instructions run while
    // playing. They're made to return at once (both cdecl, void); the
    // profile then reads zero.
    if (const auto *lib = _process->module("DDPackedDirFileLib.dll")) {
        for (const char *name : {"?Start@DDCycleCounter@@SAXH@Z", "?Stop@DDCycleCounter@@SAXXZ"})
            if (const uint32_t at = lib->exportAddress(name))
                _cpu->write8(at, 0xc3); // RET
        if (Error e = patchBehaviours(*lib))
            return e;
    }
    return Error::success();
}

Error GameProcess::patchBehaviours(const x86::Win32Process::Module &library) {
    struct Behaviour {
        std::string name; // normalized, as a patch names it
        std::vector<uint8_t> file;
        PeImage image;
    };
    // A patch to a program the host loads itself was applied as it loaded.
    std::set<std::string> wanted;
    for (const ContentApprovedPatch &patch : _patches)
        if (!_process->module(patch.program))
            wanted.insert(patch.program);
    const auto pac = fs::findFile(_dir, "Bhvr.pac");
    std::vector<Behaviour> behaviours;
    PacArchive archive;
    if (wanted.empty() || !pac || archive.open(*pac))
        return Error::success();
    for (const std::string &name : wanted) {
        Behaviour behaviour{name, {}, {}};
        if (!archive.has(name))
            continue;
        if (Error e = archive.read(name, behaviour.file); e || (e = parsePe(behaviour.file, behaviour.image)))
            return Error::fail("Bhvr.pac/" + name + ": " + e.message);
        behaviours.push_back(std::move(behaviour));
    }
    if (behaviours.empty())
        return Error::success();
    // The loader (the constructor at 0x10004c20) maps a member itself: its
    // memory (VirtualAlloc, 0x10004d72), the headers and sections
    // (0x10004ddc, 0x10005230), imports and relocations (0x10005320); then
    // it calls the start-up. That call, `mov edx, [ecx+28h]; push 0;
    // push 1; push eax; add edx, eax; call edx` (0x10004e27), goes through
    // Reluva, which patches the member before it starts.
    static constexpr uint32_t kCall = 0x10004e27 - 0x10000000;
    static constexpr std::array<uint8_t, 12> kLoaderCall = {0x8b, 0x51, 0x28, 0x6a, 0x00, 0x6a,
                                                            0x01, 0x50, 0x03, 0xd0, 0xff, 0xd2};
    const uint32_t at = library.base + kCall;
    for (size_t i = 0; i < kLoaderCall.size(); ++i)
        if (!_cpu->valid(at + uint32_t(i), 1) || _cpu->read8(at + uint32_t(i)) != kLoaderCall[i])
            return Error::fail("This DDPackedDirFileLib.dll isn't the one whose loader Reluva knows, so the patches "
                               "to Bhvr.pac's DLLs can't be applied");
    x86::Win32Process &process = *_process;
    const uint32_t start = _cpu->addNative("Bhvr.pac start-up", [behaviours, this, &process](x86::Cpu &cpu) {
        const uint32_t base = cpu.arg(0);
        // The headers are the file's, copied whole (0x10004ddc, 0x10004ded): they say which member it is.
        const auto same = [&cpu, base](const std::vector<uint8_t> &file, uint32_t offset, uint32_t size) {
            if (offset + uint64_t(size) > file.size() || !cpu.valid(base + offset, size))
                return false;
            for (uint32_t i = 0; i < size; ++i)
                if (cpu.read8(base + offset + i) != file[offset + i])
                    return false;
            return true;
        };
        for (const Behaviour &behaviour : behaviours) {
            const uint32_t header = cpu.read32(base + 0x3c);
            if (!same(behaviour.file, 0, 0x40) || !same(behaviour.file, header, 0xf8))
                continue;
            x86::Win32Process::Module module;
            module.name = behaviour.name;
            module.base = base;
            module.size = behaviour.image.imageSize;
            module.image = behaviour.image;
            if (Error e = x86::applyContentPatches(cpu, module, behaviour.name, behaviour.file, _patches,
                                                   [&process](const std::string &line) {
                                                       if (process.output)
                                                           process.output(line);
                                                   })) {
                cpu.abort("Bhvr.pac/" + behaviour.name + ": " + e.message);
                return 12u;
            }
            break;
        }
        const uint32_t header = base + cpu.read32(base + 0x3c);
        uint32_t result = 0;
        if (Error e = cpu.call(base + cpu.read32(header + 0x28), {base, cpu.arg(1), cpu.arg(2)}, result))
            cpu.abort(e.message);
        cpu.reg[x86::Cpu::EAX] = result;
        return 12u; // stdcall, as the start-up it stands for
    });
    if (!start)
        return Error::fail("No room for the hook that patches Bhvr.pac's DLLs");
    // push 0; push 1; push eax; call start; two NOPs, to the call's end.
    std::array<uint8_t, 12> call = {0x6a, 0x00, 0x6a, 0x01, 0x50, 0xe8, 0, 0, 0, 0, 0x90, 0x90};
    const uint32_t relative = start - (at + 10);
    for (int i = 0; i < 4; ++i)
        call[size_t(6 + i)] = uint8_t(relative >> (8 * i));
    for (size_t i = 0; i < call.size(); ++i)
        _cpu->write8(at + uint32_t(i), call[i]);
    return Error::success();
}

Error GameProcess::attach() {
    for (const x86::Win32Process::Module *m : _modules)
        if (fs::toLower(m->name) != fs::toLower(kProgram))
            if (Error e = _process->attach(*m))
                return e;
    return Error::success();
}

Error GameProcess::run(uint32_t &exitCode) {
    const x86::Win32Process::Module *exe = _process->module(kProgram);
    if (!exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    return _process->start(*exe, exitCode);
}

} // namespace reluva::netimmerse::alphateam
