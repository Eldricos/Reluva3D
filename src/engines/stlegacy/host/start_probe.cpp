// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/host/start_probe.h"

#include "engines/stlegacy/detection.h"
#include "engines/stlegacy/host/game_process.h"

#include "common/detection.h"
#include "common/fs.h"
#include "emulation/x86/input_script.h"
#include "emulation/x86/time_profile.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <deque>
#include <map>
#include <optional>
#include <memory>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <utility>

namespace reluva::stlegacy {

namespace {

using Module = x86::Win32Process::Module;

constexpr uint32_t kMainThread = 0x104; // GetCurrentThreadId's, before the program's thread runs
constexpr size_t kRecentCalls = 64;
constexpr const char *kUnboundText = ", which isn't stood in for";
constexpr const char *kLimitText = "instruction limit reached";
constexpr const char *kExitText = "the program called exit(";
constexpr const char *kDrawnIn = "Direct3DWindowClass";

std::string hex(uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "0x%08x", v);
    return buf;
}

// An address as module+offset and in full; a stand-in by its name.
std::string where(x86::Win32Process &p, uint32_t address) {
    if (const std::string *name = p.cpu().nativeName(address))
        return *name;
    if (const Module *m = p.moduleContaining(address)) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "+0x%x (", address - m->base);
        return m->name + buf + hex(address) + ")";
    }
    return hex(address);
}

// Lines in order, one repeated at once counted.
class Lines {
public:
    void add(const std::string &line) {
        if (!_lines.empty() && _lines.back().first == line)
            ++_lines.back().second;
        else
            _lines.emplace_back(line, 1);
    }
    std::vector<std::string> take() const {
        std::vector<std::string> out;
        for (const auto &[line, count] : _lines)
            out.push_back(count == 1 ? line : line + " (" + std::to_string(count) + " times)");
        return out;
    }

private:
    std::vector<std::pair<std::string, uint64_t>> _lines;
};

// The calls the report follows, and how each one's arguments read.
enum class Topic { kLibraries, kThreads, kLookedFor, kWindows, kVariables };
using Arguments = std::string (*)(x86::Win32Process &, x86::Cpu &);

std::string text(x86::Cpu &c, uint32_t at) {
    if (!at)
        return "null";
    if (at < 0x10000) // an atom, or an ordinal
        return "#" + std::to_string(at);
    return "\"" + c.string(at, 260) + "\"";
}

std::string wide(x86::Cpu &c, uint32_t at) {
    if (!at)
        return "null";
    if (at < 0x10000)
        return "#" + std::to_string(at);
    std::string s;
    for (uint32_t i = 0; i < 260; ++i) {
        const uint16_t ch = c.read16(at + 2 * i);
        if (!ch)
            break;
        s += ch < 0x80 ? char(ch) : '?';
    }
    return "L\"" + s + "\"";
}

template<int N>
std::string textArg(x86::Win32Process &, x86::Cpu &c) {
    return text(c, c.arg(N));
}
template<int N>
std::string wideArg(x86::Win32Process &, x86::Cpu &c) {
    return wide(c, c.arg(N));
}
template<int A, int B>
std::string twoTexts(x86::Win32Process &, x86::Cpu &c) {
    return text(c, c.arg(A)) + ", " + text(c, c.arg(B));
}
template<int A, int B>
std::string twoWides(x86::Win32Process &, x86::Cpu &c) {
    return wide(c, c.arg(A)) + ", " + wide(c, c.arg(B));
}
template<int N>
std::string startArg(x86::Win32Process &p, x86::Cpu &c) {
    return "start " + where(p, c.arg(N));
}
std::string procedure(x86::Win32Process &p, x86::Cpu &c) {
    const Module *m = p.moduleAt(c.arg(0));
    return (m ? m->name : hex(c.arg(0))) + ", " + text(c, c.arg(1));
}
std::string folder(x86::Win32Process &, x86::Cpu &c) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "CSIDL 0x%x", c.arg(1));
    return buf;
}

const std::map<std::string, std::pair<Topic, Arguments>, std::less<>> &watched() {
    static const std::map<std::string, std::pair<Topic, Arguments>, std::less<>> kWatched = {
        {"LoadLibraryA", {Topic::kLibraries, textArg<0>}},
        {"LoadLibraryW", {Topic::kLibraries, wideArg<0>}},
        {"LoadLibraryExA", {Topic::kLibraries, textArg<0>}},
        {"LoadLibraryExW", {Topic::kLibraries, wideArg<0>}},
        {"GetModuleHandleA", {Topic::kLibraries, textArg<0>}},
        {"GetModuleHandleW", {Topic::kLibraries, wideArg<0>}},
        {"GetProcAddress", {Topic::kLibraries, procedure}},
        {"CreateThread", {Topic::kThreads, startArg<2>}},
        {"_beginthreadex", {Topic::kThreads, startArg<2>}},
        {"_beginthread", {Topic::kThreads, startArg<0>}},
        {"GetFileAttributesA", {Topic::kLookedFor, textArg<0>}},
        {"GetFileAttributesW", {Topic::kLookedFor, wideArg<0>}},
        {"FindFirstFileA", {Topic::kLookedFor, textArg<0>}},
        {"FindFirstFileW", {Topic::kLookedFor, wideArg<0>}},
        {"FindFirstFileExA", {Topic::kLookedFor, textArg<0>}},
        {"FindFirstFileExW", {Topic::kLookedFor, wideArg<0>}},
        {"CreateDirectoryA", {Topic::kLookedFor, textArg<0>}},
        {"CreateDirectoryW", {Topic::kLookedFor, wideArg<0>}},
        {"SHGetFolderPathA", {Topic::kLookedFor, folder}},
        {"SHGetFolderPathW", {Topic::kLookedFor, folder}},
        {"CreateWindowExA", {Topic::kWindows, twoTexts<1, 2>}},
        {"CreateWindowExW", {Topic::kWindows, twoWides<1, 2>}},
        {"FindWindowA", {Topic::kWindows, twoTexts<0, 1>}},
        {"FindWindowW", {Topic::kWindows, twoWides<0, 1>}},
        {"SetEnvironmentVariableA", {Topic::kVariables, twoTexts<0, 1>}},
        {"SetEnvironmentVariableW", {Topic::kVariables, twoWides<0, 1>}},
        {"_putenv", {Topic::kVariables, textArg<0>}},
    };
    return kWatched;
}

// "KERNEL32.dll!LoadLibraryA" as the key it's matched by, the DLL's name in lower case.
std::string importKey(std::string_view dll, std::string_view function) {
    return fs::toLower(dll) + "!" + std::string(function);
}

// Each module's imports by DLL, those nothing stands in for named, and
// the module that has the rest if one's loaded (else they're stand-ins).
std::vector<std::string> listImports(x86::Win32Process &p, const GameProcess &game) {
    std::unordered_set<std::string> missing;
    for (const std::string &m : p.missingImports()) {
        const size_t bang = m.find('!');
        missing.insert(importKey(m.substr(0, bang), m.substr(bang + 1)));
    }
    std::vector<std::string> lines;
    for (const Module *m : p.modules()) {
        lines.push_back(m->name + ":");
        for (const PeImage::ImportedDll &dll : m->image.imports) {
            std::vector<std::string> unbound;
            for (const PeImage::Import &f : dll.functions) {
                const std::string name = f.name.empty() ? "#" + std::to_string(f.ordinal) : f.name;
                if (missing.count(importKey(dll.name, name)))
                    unbound.push_back(name);
            }
            std::string line = "  " + dll.name + ": " + std::to_string(dll.functions.size()) + " imported, " +
                               std::to_string(unbound.size()) + " not stood in for";
            if (const Module *loaded = p.module(dll.name)) {
                const std::string file = game.fileOf(*loaded);
                line += game.isReluvas(*loaded) ? "; Reluva's own is loaded"
                        : file.empty()          ? "; loaded by the program"
                                                : "; the game's " + file + " is loaded";
            }
            lines.push_back(line);
            for (const std::string &name : unbound)
                lines.push_back("    " + name);
        }
    }
    return lines;
}

std::string between(const std::string &s, const std::string &before, const std::string &after) {
    const size_t from = s.find(before);
    if (from == std::string::npos)
        return {};
    const size_t start = from + before.size();
    const size_t end = s.find(after, start);
    return end == std::string::npos ? std::string() : s.substr(start, end - start);
}

} // namespace

namespace {

// A frame as the report tells it: its draws and clears, and the effects'
// passes it began, each once, in order.
std::string describeFrame(const x86::Direct3d9::Frame &frame) {
    std::vector<std::string> passes;
    for (const x86::Direct3d9::Call &call : frame.calls)
        if (call.method == "ID3DXEffect::BeginPass" &&
            std::find(passes.begin(), passes.end(), call.text) == passes.end())
            passes.push_back(call.text);
    std::string out = "calls " + std::to_string(frame.calls.size()) + ", draws " + std::to_string(frame.draws) +
                      " (primitives " + std::to_string(frame.primitives) + "), clears " + std::to_string(frame.clears);
    for (size_t i = 0; i < passes.size(); ++i)
        out += (i ? ", " : "; passes begun: ") + passes[i];
    return out;
}

std::vector<std::string> graphics(GameProcess &game, const x86::Direct3d9::Frame *first, uint64_t firstAt) {
    const x86::Direct3d9::Totals &d = game.direct3d().totals();
    const x86::D3dx9::Totals &x = game.d3dx().totals();
    std::vector<std::string> out;
    if (!d.devices)
        return out;
    out.push_back("frames presented: " + std::to_string(d.frames) +
                  (first ? ", the first after " + std::to_string(firstAt) + " instructions" : "") + "; draws " +
                  std::to_string(d.draws) + " (primitives " + std::to_string(d.primitives) + ")" +
                  (d.frames ? ", " + std::to_string(d.draws / d.frames) + " a frame" : ""));
    if (first)
        out.push_back("the first frame: " + describeFrame(*first));
    if (d.frames > 1)
        out.push_back("the last frame: " + describeFrame(game.direct3d().lastFrame()));
    out.push_back("made: devices " + std::to_string(d.devices) + ", textures " + std::to_string(d.textures) +
                  ", cube textures " + std::to_string(d.cubeTextures) + ", volume textures " +
                  std::to_string(d.volumeTextures) + " (bytes " + std::to_string(d.textureBytes) + "), surfaces " +
                  std::to_string(d.surfaces) + ", vertex buffers " + std::to_string(d.vertexBuffers) +
                  ", index buffers " + std::to_string(d.indexBuffers) + ", declarations " +
                  std::to_string(d.declarations) + ", vertex shaders " + std::to_string(d.vertexShaders) +
                  ", pixel shaders " + std::to_string(d.pixelShaders) + ", state blocks " +
                  std::to_string(d.stateBlocks) + ", queries " + std::to_string(d.queries));
    out.push_back("D3DX: textures from files " + std::to_string(x.texturesFromFiles) + ", filled " +
                  std::to_string(x.fills) + ", saved " + std::to_string(x.texturesSaved) + "; effects " +
                  std::to_string(x.effects) + " (not read " + std::to_string(x.effectsFailed) + "), passes begun " +
                  std::to_string(x.passesBegun));
    return out;
}

// Where the samples' time went: shares of it, and the stand-ins that took
// most (`names` of them).
std::string describeSplit(const x86::TimeProfile::Split &split, size_t names) {
    const auto share = [&](uint64_t n) {
        char buf[16];
        std::snprintf(buf, sizeof buf, "%.1f%%", 100.0 * double(n) / double(std::max<uint64_t>(split.total, 1)));
        return std::string(buf);
    };
    std::string out = "own code " + share(split.emulated) + ", stand-ins " + share(split.standIns) + ", waiting " +
                      share(split.waiting) + " (" + std::to_string(split.total) + " samples)";
    size_t named = 0;
    for (const auto &[name, count] : split.byName) {
        if (named == names)
            break;
        out += (named++ ? ", " : "; most: ") + name + " " + share(count);
    }
    return out;
}

} // namespace

StartReport probeStart(const std::filesystem::path &gameDir, const StartOptions &options) {
    StartReport report;
    const std::string version = knownVersion(folderLookup(gameDir));
    report.release = version.empty() ? "an unknown release" : "English " + version;
    GameProcess::Options setUp;
    setUp.ownDlls = options.ownDlls;
    setUp.hostClock = options.hostClock;
    GameProcess game(gameDir, options.saveDir, setUp);
    x86::Cpu &cpu = game.cpu();
    x86::Win32Process &process = game.process();

    // What happened, as it happened.
    std::vector<const Module *> loaded;
    std::unordered_set<std::string> missing; // as the functions that fail the run are named
    process.moduleLoaded = [&](const Module &m) {
        loaded.push_back(&m);
        missing = {process.missingImports().begin(), process.missingImports().end()};
    };
    // The program's time, and the frames presented by then, to begin a line.
    auto atNow = [&] {
        char at[64];
        std::snprintf(at, sizeof at, "%.3f s, frame %llu: ", double(process.milliseconds()) / 1000,
                      static_cast<unsigned long long>(game.direct3d().totals().frames));
        return std::string(at);
    };
    Lines libraries;
    Lines threads;
    Lines files;
    Lines lookedFor;
    Lines registry;
    Lines windows;
    Lines variables;
    Lines output;
    process.fileOpened = [&](const std::string &path, bool found) {
        files.add(path + (found ? "" : " (not found)"));
        if (options.input && found)
            options.input->fileOpened(path);
        if (options.fileLog)
            options.fileLog(atNow() + path + (found ? "" : " (not found)"));
    };
    process.registryRead = [&](const std::string &key, const std::string &name, bool found) {
        registry.add("read " + key + " " + name + (found ? "" : " (not there)"));
    };
    process.registryWritten = [&](const std::string &key, const std::string &name) {
        registry.add("written " + key + " " + name);
    };
    process.output = [&](const std::string &said) {
        std::string line = said;
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
            line.pop_back();
        output.add(line);
    };
    process.messageBox = [&](const std::string &caption, const std::string &said) {
        output.add("message box \"" + caption + "\": " + said);
    };

    // The first frame presented, and when; and the mark whose next frame
    // StartOptions::drawsAtMark is told of.
    std::optional<x86::Direct3d9::Frame> firstFrame;
    uint64_t firstFrameAt = 0;
    std::string drawsFor;
    bool drawsDue = false;
    game.direct3d().presented = [&](const x86::Direct3d9::Frame &frame) {
        if (options.input)
            options.input->framePresented();
        if (drawsDue) {
            drawsDue = false;
            options.drawsAtMark(drawsFor,
                                describeDraws(frame, uint32_t(process.screenWidth), uint32_t(process.screenHeight)));
        }
        if (!firstFrame) {
            firstFrame = frame;
            firstFrameAt = cpu.executed();
        }
    };

    // A native by its number (Cpu::nativeRunning, which is the one being
    // called), so that each call costs a look in a table rather than its
    // name's: run's profile counts this as the stand-ins' time.
    struct Call {
        uint32_t native = 0;
        uint32_t from = 0;
        uint32_t thread = 0;
        uint64_t instructions = 0;
    };
    std::optional<Call> firstUnbound;
    std::string threadStates;
    std::deque<Call> recent;   // every native called, for a stand-in's caller
    std::deque<uint32_t> last; // the stand-ins
    auto threadId = [&process] {
        const x86::Win32Process::Thread *t = process.currentThread();
        return t ? t->id : kMainThread;
    };
    // What each native is to the report, worked out from its name when it's
    // first called: -1 not yet, 0 nothing, 1 unbound, 2 a watched one.
    std::vector<int8_t> kinds;
    std::vector<const std::pair<Topic, Arguments> *> topics;
    cpu.nativeTrace = [&](x86::Cpu &c, const std::string &name) {
        const uint32_t native = c.nativeRunning();
        if (native >= kinds.size()) {
            kinds.resize(size_t(native) + 1, -1);
            topics.resize(kinds.size(), nullptr);
        }
        if (kinds[native] < 0) {
            const size_t bang = name.find('!');
            const auto it = watched().find(std::string_view(name).substr(bang == std::string::npos ? 0 : bang + 1));
            topics[native] = it == watched().end() ? nullptr : &it->second;
            kinds[native] = missing.count(name) ? 1 : topics[native] ? 2 : 0;
        }
        // Called before the function runs, so the return address is on top.
        const uint32_t from = c.read32(c.reg[x86::Cpu::ESP]);
        Call call{native, from, threadId(), c.executed()};
        if (options.log)
            options.log(name + " from " + where(process, from));
        if (kinds[native] == 1) {
            if (!firstUnbound) {
                firstUnbound = call;
                threadStates = process.describeThreads();
            }
        } else {
            ++report.standIns;
            last.push_back(native);
            if (last.size() > options.lastCalls)
                last.pop_front();
        }
        recent.push_back(call);
        if (recent.size() > kRecentCalls)
            recent.pop_front();
        // A call a stand-in makes of another (a UTF-16 form of its narrow
        // twin) isn't the program's.
        if (kinds[native] != 2 || !process.moduleContaining(from))
            return;
        const size_t bang = name.find('!');
        const auto it = topics[native];
        const std::string line =
            name.substr(bang + 1) + "(" + it->second(process, c) + ") from " + where(process, from);
        switch (it->first) {
        case Topic::kLibraries:
            libraries.add(line);
            break;
        case Topic::kThreads:
            threads.add(line);
            break;
        case Topic::kLookedFor:
            lookedFor.add(line);
            break;
        case Topic::kWindows:
            windows.add(line);
            break;
        case Topic::kVariables:
            variables.add(line);
            break;
        }
    };

    auto finish = [&] {
        for (const Module *m : loaded)
            report.modules.push_back({m->name, m->base, m->size, game.fileOf(*m), game.isReluvas(*m)});
        for (const uint32_t native : last)
            report.calls.push_back(cpu.nativeNameOf(native));
        report.libraries = libraries.take();
        report.threads = threads.take();
        report.files = files.take();
        report.lookedFor = lookedFor.take();
        report.registry = registry.take();
        report.windows = windows.take();
        report.windows.push_back("at the end, the screen " + std::to_string(process.screenWidth) + "x" +
                                 std::to_string(process.screenHeight) + " in " + std::to_string(process.screenBits) +
                                 " bits");
        for (const uint32_t handle : process.windowHandles()) {
            const x86::Win32Process::Window *w = process.window(handle);
            const auto area = process.clientArea(handle);
            char line[160];
            std::snprintf(line, sizeof line, "at the end, %s \"%s\": client area %dx%d at %d,%d, %s",
                          hex(handle).c_str(), w->className.c_str(), area ? (*area)[2] : 0, area ? (*area)[3] : 0,
                          area ? (*area)[0] : 0, area ? (*area)[1] : 0, w->visible ? "shown" : "hidden");
            report.windows.emplace_back(line);
        }
        report.variables = variables.take();
        report.output = output.take();
        report.graphics = graphics(game, firstFrame ? &*firstFrame : nullptr, firstFrameAt);
        game.direct3d().presented = nullptr;
        // The hooks hold what's declared after the process, and gone before it.
        cpu.nativeTrace = nullptr;
        cpu.transferTrace = nullptr;
        process.moduleLoaded = nullptr;
        process.fileOpened = nullptr;
        process.registryRead = nullptr;
        process.registryWritten = nullptr;
        process.output = nullptr;
        process.messageBox = nullptr;
        process.onSlice = nullptr;
        process.idleTick = nullptr;
        if (options.input) {
            options.input->onStep = nullptr;
            options.input->window = nullptr;
        }
        return report;
    };

    if (Error e = game.load()) {
        report.end = StartReport::End::kSetUp;
        report.message = e.message;
        return finish();
    }
    if (options.imports)
        report.imports = listImports(process, game);
    if (options.watch) {
        if (Error e = options.watch(game, version)) {
            report.end = StartReport::End::kSetUp;
            report.message = e.message;
            return finish();
        }
    }

    // The limits: on instructions exactly for each start-up and the
    // program's thread (Cpu's limit counts from each), and on all of them
    // and the time at each change of thread.
    const auto began = std::chrono::steady_clock::now();
    bool overLimit = false;
    bool overTime = false;
    auto within = [&](x86::Cpu &c) {
        if (options.instructionLimit && c.executed() >= options.instructionLimit)
            overLimit = true;
        if (options.seconds > 0 &&
            std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() >= options.seconds)
            overTime = true;
        return !overLimit && !overTime;
    };
    auto limitFromHere = [&] {
        if (!options.instructionLimit)
            return true;
        if (cpu.executed() >= options.instructionLimit) {
            overLimit = true;
            return false;
        }
        cpu.setInstructionLimit(options.instructionLimit - cpu.executed());
        return true;
    };
    // Whether StartOptions::hostClockAt's mark has been reached, and whether
    // the speed lines have begun again from it.
    bool clockSwitched = false;
    bool windowsSwitched = false;
    // The input script, by the program's clock; and when it's had all
    // threads waiting, too, as the clock still moves.
    bool scriptStop = false;
    bool watchStop = false;
    auto input = [&] {
        if (options.watchDone && !watchStop && options.watchDone()) {
            watchStop = true;
            process.requestExit();
        }
        if (!options.input || scriptStop)
            return;
        options.input->tick(process, process.milliseconds());
        if (options.input->stopped()) {
            scriptStop = true;
            process.requestExit();
        }
    };
    if (options.input) {
        // Its points are in the window the program draws in, which its
        // Direct3D framework makes (0x65bfe4), not the splash before it.
        options.input->window = [&process] {
            for (const uint32_t handle : process.windowHandles())
                if (process.window(handle)->className == kDrawnIn)
                    return handle;
            return process.mainWindow();
        };
        options.input->onStep = [&](uint64_t, const std::string &step) {
            report.steps.push_back(atNow() + step);
            if (step.rfind("mark ", 0) != 0)
                return;
            const std::string mark = step.substr(5);
            if (options.drawsAtMark) {
                drawsFor = mark;
                drawsDue = true;
            }
            if (!options.hostClockAt.empty() && mark == options.hostClockAt && !clockSwitched) {
                game.hostClockFromNow();
                clockSwitched = true;
            }
        };
        process.idleTick = [&, kept = process.idleTick] {
            if (kept)
                kept();
            else
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            input();
        };
    }
    // The speed, a line each StartOptions::window of this machine's time.
    std::unique_ptr<x86::TimeProfile> profile;
    if (options.profile)
        profile = std::make_unique<x86::TimeProfile>(cpu);
    x86::TimeProfile::Samples allSamples;
    struct Mark {
        double at = 0;
        uint64_t frames = 0;
        uint64_t draws = 0;
        uint64_t instructions = 0;
    };
    auto markNow = [&](double at) {
        const x86::Direct3d9::Totals &d = game.direct3d().totals();
        return Mark{at, d.frames, d.draws, cpu.executed()};
    };
    Mark windowFrom = markNow(0);
    Mark switchedAt;
    x86::TimeProfile::Samples sinceSwitch;
    auto speedLine = [&](const Mark &from, const Mark &to, const x86::TimeProfile::Samples *samples, size_t names) {
        const double seconds = std::max(to.at - from.at, 1e-9);
        const uint64_t frames = to.frames - from.frames;
        char buf[256];
        std::snprintf(buf, sizeof buf,
                      "%.1f to %.1f s: %llu frames, %.1f a second, %llu draws a frame; %.1f million instructions a "
                      "second",
                      from.at, to.at, static_cast<unsigned long long>(frames), double(frames) / seconds,
                      static_cast<unsigned long long>(frames ? (to.draws - from.draws) / frames : 0),
                      double(to.instructions - from.instructions) / 1e6 / seconds);
        std::string line = buf;
        if (samples && samples->total)
            line += "; " + describeSplit(x86::TimeProfile::split(cpu, *samples), names);
        report.speed.push_back(line);
    };
    auto window = [&] {
        if (options.window <= 0)
            return;
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        if (clockSwitched && !windowsSwitched) {
            // What ran by the instruction clock is left out of the windows
            // from here.
            windowsSwitched = true;
            if (profile)
                allSamples += profile->take();
            windowFrom = switchedAt = markNow(now);
            char line[96];
            std::snprintf(line, sizeof line, "%.1f s: the program's clock goes by this machine's from here", now);
            report.speed.emplace_back(line);
            return;
        }
        if (now - windowFrom.at < options.window)
            return;
        const Mark to = markNow(now);
        x86::TimeProfile::Samples samples;
        if (profile) {
            samples = profile->take();
            allSamples += samples;
            if (windowsSwitched)
                sinceSwitch += samples;
        }
        speedLine(windowFrom, to, profile ? &samples : nullptr, 3);
        windowFrom = to;
    };
    process.onSlice = [&](x86::Cpu &c) {
        if (!within(c))
            process.requestExit();
        input();
        window();
    };
    Error stopped = Error::success();
    for (const Module *dll : game.dlls()) {
        report.stage = dll->name + "'s start-up";
        if (!limitFromHere())
            break;
        cpu.setSlice(process.slice, within);
        stopped = process.attach(*dll);
        cpu.setSlice(0, nullptr);
        if (stopped)
            break;
    }
    if (!stopped && !overLimit) {
        report.stage = game.program()->name;
        if (limitFromHere())
            stopped = process.run(*game.program(), report.exitCode);
    }
    process.onSlice = nullptr;
    cpu.setInstructionLimit(0);
    report.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    if (options.window > 0 || profile) {
        if (profile) {
            profile->stop();
            const x86::TimeProfile::Samples last = profile->take();
            allSamples += last;
            if (windowsSwitched)
                sinceSwitch += last;
        }
        report.speed.push_back("in all, " + std::to_string(cpu.executed()) + " instructions:");
        speedLine(Mark{}, markNow(report.seconds), profile ? &allSamples : nullptr, 12);
        report.speed.back().insert(0, "  ");
        if (windowsSwitched) {
            report.speed.push_back("by this machine's clock, " +
                                   std::to_string(cpu.executed() - switchedAt.instructions) + " instructions:");
            speedLine(switchedAt, markNow(report.seconds), profile ? &sinceSwitch : nullptr, 12);
            report.speed.back().insert(0, "  ");
        }
        report.speed.push_back("  every thread waiting: " + std::to_string(process.idleWaits) + " times, " +
                               std::to_string(process.idleMicros / 1000) + " ms");
    }

    report.instructions = cpu.executed();
    report.message = stopped.message;
    const std::string called = between(stopped.message, "call to ", kUnboundText);
    if (watchStop) {
        report.end = StartReport::End::kWatched;
    } else if (scriptStop) {
        report.end = StartReport::End::kScript;
    } else if (overTime) {
        report.end = StartReport::End::kTime;
    } else if (overLimit || stopped.message.find(kLimitText) != std::string::npos) {
        report.end = StartReport::End::kLimit;
        // The processor counts the instruction its limit stopped it at, which didn't run.
        if (stopped.message.find(kLimitText) != std::string::npos)
            --report.instructions;
    } else if (stopped.message.rfind(kExitText, 0) == 0) {
        // The C runtime's exit ends the run as an error, though the program
        // chose to end (msvcrt.cpp).
        report.end = StartReport::End::kExited;
        report.exitCode = uint32_t(std::strtol(stopped.message.c_str() + std::strlen(kExitText), nullptr, 10));
    } else if (firstUnbound) {
        report.end = StartReport::End::kUnbound;
        report.function = cpu.nativeNameOf(firstUnbound->native);
        report.caller = firstUnbound->from;
        report.thread = firstUnbound->thread;
        report.instructions = firstUnbound->instructions;
    } else if (!called.empty()) {
        // A stand-in calling one of its own kind that isn't there: the
        // caller is the stand-in's, the last call to it.
        report.end = StartReport::End::kUnbound;
        report.function = called;
        report.by = between(stopped.message, kUnboundText + std::string(" (in "), ")");
        for (auto it = recent.rbegin(); it != recent.rend(); ++it)
            if (cpu.nativeNameOf(it->native) == report.by) {
                report.caller = it->from;
                report.thread = it->thread;
                break;
            }
    } else if (stopped) {
        report.end = StartReport::End::kFault;
        if (cpu.faultEip)
            report.faultAt = where(process, cpu.faultEip);
    } else {
        report.end = StartReport::End::kExited;
    }
    if (report.caller)
        report.callerAt = where(process, report.caller);
    if (report.end == StartReport::End::kUnbound)
        for (size_t at = 0; at < threadStates.size();) {
            const size_t end = threadStates.find('\n', at);
            report.threadStates.push_back(threadStates.substr(at, end - at));
            at = end == std::string::npos ? threadStates.size() : end + 1;
        }
    return finish();
}

std::string describeDraws(const x86::Direct3d9::Frame &frame, uint32_t width, uint32_t height) {
    // The interface lays itself out in 1600 by 1200 whatever the display
    // (its files' regions), so its places are given so.
    constexpr double kWide = 1600;
    constexpr double kHigh = 1200;
    std::array<uint32_t, 4> viewport{0, 0, width, height};
    std::string pass;
    std::string out;
    int drawn = 0;
    for (const x86::Direct3d9::Call &call : frame.calls) {
        if (call.method == "SetViewport" && call.data.size() >= 16) {
            std::memcpy(viewport.data(), call.data.data(), 16);
        } else if (call.method == "ID3DXEffect::BeginPass") {
            pass = call.text;
        } else if (call.method.rfind("Draw", 0) == 0) {
            char line[200];
            // The primitives' count: DrawPrimitive's third word, the
            // indexed ones' sixth and fourth, DrawPrimitiveUP's second.
            const size_t countAt = call.method == "DrawPrimitive"            ? 2
                                   : call.method == "DrawIndexedPrimitive"   ? 5
                                   : call.method == "DrawIndexedPrimitiveUP" ? 3
                                                                             : 1;
            std::snprintf(line, sizeof line, "%d %s, %u primitives", drawn++, call.method.c_str(),
                          countAt < call.args.size() ? call.args[countAt] : 0);
            out += line;
            const uint32_t stride = call.method == "DrawPrimitiveUP" && call.args.size() >= 4 ? call.args[3] : 0;
            if (stride >= 20 && width && height && call.data.size() >= stride) {
                double x0 = 1e9;
                double y0 = 1e9;
                double x1 = -1e9;
                double y1 = -1e9;
                for (size_t at = 0; at + stride <= call.data.size(); at += stride) {
                    float x = 0;
                    float y = 0;
                    std::memcpy(&x, call.data.data() + at, 4);
                    std::memcpy(&y, call.data.data() + at + 4, 4);
                    const double sx = (viewport[0] + (double(x) + 1) / 2 * viewport[2]) * kWide / width;
                    const double sy = (viewport[1] + (1 - double(y)) / 2 * viewport[3]) * kHigh / height;
                    x0 = std::min(x0, sx);
                    x1 = std::max(x1, sx);
                    y0 = std::min(y0, sy);
                    y1 = std::max(y1, sy);
                }
                uint32_t colour = 0;
                std::memcpy(&colour, call.data.data() + 16, 4);
                std::snprintf(line, sizeof line, ": %.0f,%.0f to %.0f,%.0f, colour %08x", x0, y0, x1, y1, colour);
                out += line;
            }
            out += (pass.empty() ? "" : "; " + pass) + "\n";
        }
    }
    return out;
}

std::string describe(const StartReport &report, bool brief) {
    std::string out = "Star Trek: Legacy, " + report.release + "\n";
    auto list = [&out](const std::string &title, const std::vector<std::string> &lines, const char *none = "none") {
        if (lines.empty()) {
            out += title + ": " + none + "\n";
            return;
        }
        out += title + ":\n";
        for (const std::string &line : lines)
            out += "  " + line + "\n";
    };
    std::vector<std::string> modules;
    for (const StartReport::Module &m : report.modules)
        modules.push_back(m.name + " at " + hex(m.base) + ", " + std::to_string(m.size) + " bytes: " +
                          (m.reluvas        ? "Reluva's own"
                           : m.file.empty() ? "loaded by the program"
                                            : "the game's " + m.file));
    list("modules", modules);
    if (report.end == StartReport::End::kSetUp) {
        out += "not started: " + report.message + "\n";
        return out;
    }

    const std::string after = std::to_string(report.instructions) + " instructions";
    switch (report.end) {
    case StartReport::End::kUnbound:
        out += "stopped in " + report.stage + ", after " + after +
               ", at a call nothing stands in for: " + report.function +
               (report.by.empty() ? "" : ", made by " + report.by) + " from " +
               (report.callerAt.empty() ? "where isn't known" : report.callerAt) + ", on thread " +
               std::to_string(report.thread) + "\n";
        break;
    case StartReport::End::kLimit:
        out += "stopped in " + report.stage + ", after " + after + ", at the limit on instructions\n";
        break;
    case StartReport::End::kTime:
        out += "stopped in " + report.stage + ", after " + after + ", at the limit on seconds\n";
        break;
    case StartReport::End::kScript:
        out += "stopped in " + report.stage + ", after " + after + ", at the input script's stop\n";
        break;
    case StartReport::End::kWatched:
        out += "stopped in " + report.stage + ", after " + after + ", at the watch's end\n";
        break;
    case StartReport::End::kFault:
        out += "stopped in " + report.stage + ", after " + after + ", by a failure" +
               (report.faultAt.empty() ? "" : " at " + report.faultAt) + ": " + report.message + "\n";
        break;
    case StartReport::End::kExited:
        out += report.stage + " ended the process after " + after + ", with exit code " +
               std::to_string(report.exitCode) + "\n";
        break;
    case StartReport::End::kSetUp:
        break;
    }
    std::string calls = "stand-ins called: " + std::to_string(report.standIns);
    for (size_t i = 0; i < report.calls.size(); ++i)
        calls += (i ? ", " : "; the last: ") + report.calls[i];
    out += calls + "\n";
    list("libraries asked for", report.libraries);
    list("threads started", report.threads);
    if (!brief) {
        list("files opened", report.files);
        list("files and folders asked about", report.lookedFor);
        list("registry", report.registry);
        list("windows", report.windows);
        list("environment set", report.variables);
    }
    list("output", report.output);
    list("graphics", report.graphics, "no device made");
    if (report.end == StartReport::End::kUnbound)
        list("threads at that call", report.threadStates, "the main thread only");
    if (!report.imports.empty())
        list("imports", report.imports);
    if (!report.steps.empty())
        list("input given", report.steps);
    if (!report.speed.empty())
        list("speed, by this machine's clock", report.speed);
    return out;
}

} // namespace reluva::stlegacy
