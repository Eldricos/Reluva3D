// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A record's game run: its process made from the record's parts, its
// folder as drive C:, on the shared runner
// (docs/engines/windows/README.md#how-it-runs).

#include "engines/windows/host.h"

#include "audio/mixer.h"
#include "common/local_sockets.h"
#include "common/settings.h"
#include "common/text.h"
#include "emulation/x86/cdaudio.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu_profile.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/glide/voodoo.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/msvcp60.h"
#include "emulation/x86/msvcp71.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/windows_version.h"
#include "emulation/x86/winsock.h"
#include "common/disc_drive.h"

#include <cstdio>
#include <deque>
#include <memory>
#include <string>

namespace reluva::windows {

std::optional<glide::Board> voodooBoard(uint32_t parts, const std::map<std::string, std::string> &settings) {
    if (!(parts & kVoodooOpenGl))
        return std::nullopt;
    glide::Board board = glide::voodoo1Board();
    const auto named = settings.find(settings::kGlideBoard);
    // A board the setting doesn't name rightly is left as the MiniGL's.
    if (named != settings.end() && !named->second.empty() && !glide::boardByName(named->second, board))
        board = glide::voodoo1Board();
    glide::boardOptions(glide::playerOptions(settings), board);
    return board;
}

bool miniGlByPipeline(const std::map<std::string, std::string> &settings) {
    const auto drawing = settings.find(settings::kMiniGlDrawing);
    return drawing != settings.end() && drawing->second == "glide";
}

HostSetup setupFor(const GameRecord &record, std::filesystem::path game, std::filesystem::path saves) {
    HostSetup s;
    s.game = std::move(game);
    s.saves = std::move(saves);
    s.program = record.program;
    s.parts = record.parts;
    s.driveLabel = record.driveLabel;
    s.windowsVersion = record.windowsVersion;
    s.cpu = record.cpu;
    s.memoryMb = record.memoryMb;
    s.natives = record.natives;
    s.registry = record.registry;
    s.exitListCall = record.exitListCall;
    s.replacedFunctions = record.replacedFunctions;
    return s;
}

namespace {

// The exit function's CALL [list] at `at` (6 bytes) becomes a call to a
// native, and a NOP. The first time, it goes on into the list; a second
// time, while the list runs, it goes to ExitProcess with the exit code
// instead, which the exit function has in EDX there.
Error guardExit(x86::Win32Process &process, x86::Cpu &cpu, uint32_t at) {
    if (!cpu.valid(at, 6) || cpu.read8(at) != 0xff || cpu.read8(at + 1) != 0x15)
        return Error::fail("The record's exit list call isn't one at " + std::to_string(at));
    const uint32_t list = cpu.read32(at + 2);
    const uint32_t exitProcess = process.provided("KERNEL32.dll", "ExitProcess");
    auto running = std::make_shared<bool>(false);
    const uint32_t native = cpu.addNative("exit list, once", [list, exitProcess, running](x86::Cpu &c) {
        // The native's return pops [ESP] and goes there; below it is
        // where the native was called from.
        const uint32_t back = c.read32(c.reg[x86::Cpu::ESP]);
        if (*running) { // ExitProcess(code), returning to `back`
            c.reg[x86::Cpu::ESP] -= 8;
            const uint32_t sp = c.reg[x86::Cpu::ESP];
            c.write32(sp, exitProcess);
            c.write32(sp + 4, back);
            c.write32(sp + 8, c.reg[x86::Cpu::EDX]);
            return 0u;
        }
        *running = true;
        c.reg[x86::Cpu::ESP] -= 4; // the list, returning to `back`
        c.write32(c.reg[x86::Cpu::ESP], c.read32(list));
        return 0u;
    });
    cpu.write8(at, 0xe8);
    cpu.write32(at + 1, native - (at + 5));
    cpu.write8(at + 5, 0x90);
    return Error::success();
}

} // namespace

x86::DirectX::TextureDetail textureDetail(const std::map<std::string, std::string> &settings) {
    const GraphicsOptions g = settings::graphics(settings);
    return {g.lodBias, g.trilinear};
}

x86::HostedProgram::Options runnerOptions() {
    x86::HostedProgram::Options o;
    o.pointer = x86::HostedProgram::Pointer::kInWindow;
    // A display of the time showed at most 60 a second.
    o.framesPerSecond = 60;
    o.closeWait = std::chrono::seconds(3);
    return o;
}

namespace {

using ProgramStart = x86::Win32Process::ProgramStart;
using Registry = std::shared_ptr<const x86::Win32Process::RegistryState>;

Error runProgram(x86::HostedProgram &runner, const HostSetup &setup, const ProgramStart *start, Registry &registry,
                 uint32_t &exitCode, std::deque<ProgramStart> &after);

// Runs what it started and didn't wait for, in turn, each with the
// registry the one before left.
Error runAfter(x86::HostedProgram &runner, const HostSetup &setup, Registry &registry,
               std::deque<ProgramStart> &after) {
    while (!after.empty() && !runner.forced()) {
        const ProgramStart next = after.front();
        after.pop_front();
        uint32_t ignored = 0;
        if (Error e = runProgram(runner, setup, &next, registry, ignored, after))
            return e;
    }
    return Error::success();
}

// The record's program, or one a program started (`start`), on the
// registry given, which it leaves as the program left it.
Error runProgram(x86::HostedProgram &runner, const HostSetup &setup, const ProgramStart *start, Registry &registry,
                 uint32_t &exitCode, std::deque<ProgramStart> &after) {
    const HostedMachine &machine = setup.machine;
    x86::Cpu cpu(x86::memorySizeFor(machine.memory, setup.memoryMb << 20), setup.natives);
    std::unique_ptr<std::FILE, int (*)(std::FILE *)> trace(nullptr, std::fclose);
    if (!setup.traceFile.empty()) {
        trace.reset(std::fopen(setup.traceFile.string().c_str(), "a"));
        // On the stack at the call: where it returns to, then its arguments;
        // an argument pointing at text, narrow or UTF-16, with the text.
        const auto textAt = [](x86::Cpu &c, uint32_t at) {
            std::string out;
            for (const uint32_t step : {1u, 2u}) {
                out.clear();
                for (uint32_t i = 0; i < 80 && c.valid(at + i * step, step); ++i) {
                    const uint32_t ch = step == 1 ? c.read8(at + i) : c.read16(at + 2 * i);
                    if (ch == 0 && out.size() >= 3)
                        return out;
                    if (ch < 0x20 || ch > 0x7e)
                        break;
                    out += char(ch);
                }
            }
            return std::string();
        };
        if (trace)
            cpu.nativeTrace = [file = trace.get(), textAt](x86::Cpu &c, const std::string &name) {
                const uint32_t sp = c.reg[x86::Cpu::ESP];
                const auto word = [&](uint32_t i) { return c.valid(sp + 4 * i, 4) ? c.read32(sp + 4 * i) : 0u; };
                std::fprintf(file, "%s from %08x (", name.c_str(), word(0));
                for (uint32_t i = 1; i <= 4; ++i) {
                    const std::string text = textAt(c, word(i));
                    std::fprintf(file, "%s%x%s%s%s", i > 1 ? ", " : "", word(i), text.empty() ? "" : " \"",
                                 text.c_str(), text.empty() ? "" : "\"");
                }
                std::fprintf(file, ")\n");
            };
    }
    x86::Win32Process process(cpu, setup.program, true, true);
    // At once: the version picks how modules are loaded.
    const x86::CpuProfile *profile = machine.cpu ? machine.cpu : x86::findCpuProfile(setup.cpu);
    if (profile || machine.cpuMhz)
        process.setCpuProfile(profile, machine.cpuMhz);
    if (const x86::WindowsVersion *v =
            machine.windows ? machine.windows : x86::findWindowsVersion(setup.windowsVersion))
        process.setWindowsVersion(v);
    if (machine.memory)
        process.setMemoryProfile(machine.memory);
    process.timeStampFromClock();
    process.addDrive({'C', setup.game, setup.saves, 3, setup.driveLabel});
    if (!setup.disc.empty()) {
        if (setup.saves.empty())
            return Error::fail("A disc needs a folder for the game's writes, to lay its files out in.");
        auto disc = std::make_shared<DiscDrive>();
        if (Error e = disc->open(setup.disc, setup.saves / "discs" / "D", IsoImage::Names::kLong))
            return e;
        x86::Win32Process::Drive d{'D', disc->folder(), {}, 5, disc->image().volume()};
        d.disc = std::move(disc);
        process.addDrive(std::move(d));
    }
    const std::string recordProgram = "C:\\" + setup.program;
    std::string program = recordProgram;
    if (start) {
        program = start->program;
        const size_t slash = program.rfind('\\');
        process.setProgram(program.substr(slash + 1), program.substr(0, slash + 1));
        process.setCommandLine(start->commandLine);
        process.setCurrentFolder(start->folder);
    } else {
        process.setProgram(setup.program, "C:\\");
    }
    for (const auto &[key, value] : setup.registry)
        process.setRegistryString(key, value.first, value.second);
    if (registry)
        process.setRegistry(*registry);
    // With the XP-era calls, a program it starts runs as this one does:
    // while it waits for it, in the registry it left; else after it.
    if (setup.parts & kXpCalls)
        process.runProgram = [&](const ProgramStart &s, uint32_t &code) {
            Registry shared = process.registryState();
            std::deque<ProgramStart> its;
            Error e = runProgram(runner, setup, &s, shared, code, its);
            if (!e)
                e = runAfter(runner, setup, shared, its);
            process.setRegistry(*shared);
            return e;
        };
    if (setup.parts & kHostThreads)
        process.useHostThreads();
    if (setup.parts & kEraGdi)
        process.useEraGdi();
    if (setup.parts & kUnicodeWindows)
        process.useUnicodeWindows();
    if (setup.parts & kRaiseFaults)
        process.raiseFaults();
    if (setup.parts & kFineCounter)
        process.useFineCounter();
    if (setup.parts & kXpCalls)
        process.provideXpCalls();
    x86::addMsvcrt(process);
    if (setup.parts & kMsvcr70)
        x86::addMsvcr70(process);
    if (setup.parts & (kMsvcr71 | kMsvcp71))
        x86::addMsvcr71(process);
    if (setup.parts & kMsvcr80)
        x86::addMsvcr80(process);
    if (setup.parts & kMsvcp60) {
        const x86::Win32Process::Module *m = nullptr;
        if (Error e = x86::loadMsvcp60(process, m))
            return e;
    }
    if (setup.parts & kMsvcp71) {
        const x86::Win32Process::Module *m = nullptr;
        if (Error e = x86::loadMsvcp71(process, m))
            return e;
    }
    x86::MediaLibraries::Machine pc;
    pc.waveMixer = setup.mixer;
    pc.midiMixer = setup.mixer;
    pc.midiInstruments = setup.midi;
    pc.directX8 = setup.parts & kDirectX8;
    pc.a3d = setup.parts & kA3d;
    pc.voodoo = setup.voodoo;
    pc.voodooOpenGl = setup.voodoo.has_value();
    pc.voodooOpenGlPipeline = setup.voodooPipeline;
    if (setup.parts & kDirectMusic)
        pc.directMusicMixer = setup.mixer;
    if (setup.parts & kDirectShow)
        pc.directShowMixer = setup.mixer;
    x86::MediaLibraries media(process, pc);
    useHostedCards(media.directX(), machine);
    useHostedSound(media.directSound(), machine, media.a3d());
    media.directX().textureDetail = setup.textures;
    if (setup.parts & kPalettized)
        media.directX().offerPalettized();
    // Without a network, WSAStartup says there's none, but where the
    // record asks for the machine's own.
    x86::Winsock winsock(process, setup.parts & kLocalNetwork ? std::make_shared<net::LocalSockets>() : nullptr);
    if (setup.mixer)
        media.cdAudio().mixer = setup.mixer;

    const x86::HostedProgram::Hosting hosting = runner.host(process, cpu, &media.directX(), &media.joysticks());
    struct Sound {
        audio::Mixer *mixer;
        audio::SoundHandle handle = audio::kNoSound;
        ~Sound() {
            if (mixer)
                mixer->stop(handle);
        }
    } sound{setup.mixer};
    if (setup.mixer && media.directSound())
        sound.handle = setup.mixer->playOutput(media.directSound()->output(), audio::SoundType::kEffects);
    // Those of the program loaded later (LoadLibrary) too.
    if (!setup.replacedFunctions.empty())
        process.moduleLoaded = [&](const x86::Win32Process::Module &m) {
            for (const std::string &note : x86::replaceFunctions(cpu, m, setup.replacedFunctions))
                if (process.output)
                    process.output("not replaced, " + note + "\n");
        };
    const x86::Win32Process::Module *exe = nullptr;
    if (Error e = process.loadProgram(program, exe))
        return e;
    if (setup.exitListCall && text::toLower(program) == text::toLower(recordProgram))
        if (Error e = guardExit(process, cpu, setup.exitListCall))
            return e;
    // With threads of its own, the run is theirs too, and ends as the
    // program ends the process.
    Error e = setup.parts & kHostThreads ? process.run(*exe, exitCode) : process.start(*exe, exitCode);
    // Ending the process is an end like any other.
    if (process.exited) {
        exitCode = *process.exited;
        e = Error::success();
    }
    for (ProgramStart &s : process.programsToRun())
        after.push_back(std::move(s));
    registry = process.registryState();
    return e;
}

} // namespace

Error runHosted(x86::HostedProgram &runner, const HostSetup &setup) {
    Registry registry;
    std::deque<ProgramStart> after;
    uint32_t exitCode = 0;
    if (Error e = runProgram(runner, setup, nullptr, registry, exitCode, after))
        return e;
    return runAfter(runner, setup, registry, after);
}

} // namespace reluva::windows
