// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/missions/mission_probe.h"

#include "engines/stlegacy/detection.h"

#include "common/detection.h"
#include "common/fs.h"
#include "common/pe.h"
#include "common/stream.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <bitset>
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <string_view>
#include <system_error>
#include <utility>

namespace reluva::stlegacy {

namespace {

using x86::Cpu;
using Module = x86::Win32Process::Module;

// Room for the script at its base, 0x10000000, below the natives: with 256
// MB it would be moved.
constexpr uint32_t kMemory = 512u << 20;
// The clock's rate, arbitrary, so that a run goes the same way each time.
constexpr uint64_t kInstructionsPerMs = 50000;
constexpr const char *kMissions = "missions";
// The actions, `void f(void)`, cdecl, as the compiler names them: ?Name@@YAXXZ.
constexpr std::string_view kActionSuffix = "@@YAXXZ";
constexpr const char *kStopped = "stopped by the host";
constexpr uint32_t kStubSize = 64; // room for Probe::call's code: 42 bytes with three arguments

std::string hex(uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "0x%x", v);
    return buf;
}

std::string hex8(uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "0x%08x", v);
    return buf;
}

// "1 call", "2 calls".
std::string count(size_t n, const std::string &word) {
    return std::to_string(n) + " " + word + (n == 1 ? "" : "s");
}

bool endsWith(std::string_view s, std::string_view end) {
    return s.size() >= end.size() && s.substr(s.size() - end.size()) == end;
}

// The name a C++ export was declared with: "?p_WORLD@@3PAVcharacter@@A" is p_WORLD.
std::string plainName(const std::string &exported) {
    if (exported.empty() || exported[0] != '?')
        return exported;
    return exported.substr(1, exported.find('@') - 1);
}

// A float's bits, if they look like one a mission would write: a power of
// two from 2^-15 to 2^30 times a few bits (10.0, 0.5, -1.0), which no
// address in the process or small integer is.
bool looksLikeFloat(uint32_t v) {
    const uint32_t exponent = (v >> 23) & 0xff;
    return (v & 0x7fff) == 0 && exponent >= 0x70 && exponent <= 0x9d;
}

std::string floatText(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.7g", double(f));
    std::string s = buf;
    if (s.find_first_of(".e") == std::string::npos)
        s += ".0";
    return s + "f";
}

// The process, the game's objects, and what's told of each call.
class Probe {
public:
    Probe(const MissionOptions &options, MissionReport &report)
        : _options(options), _report(report), _cpu(kMemory), _process(_cpu, "Legacy.exe") {
        // The missions' C runtime asks for thread-local storage and the
        // time as a FILETIME as it starts.
        _process.useHostThreads();
        _process.provideXpCalls();
        _process.setProgram("Legacy.exe", "C:\\");
        _process.milliseconds = [this] { return uint32_t(_cpu.executed() / kInstructionsPerMs); };
        _process.fixedDate = x86::Win32Process::kTestDate;
        _process.timeStampFromClock();
        _game = std::make_unique<FakeGame>(_process);
        _game->allow = [this](const FakeGame::Call &call) { return allow(call); };
        _game->called = [this](const FakeGame::Call &call) { told(call); };
        _stub = _process.memory().alloc(kStubSize);
        _marks = _process.memory().alloc(16);
    }
    ~Probe() {
        _game->allow = nullptr;
        _game->called = nullptr;
    }
    Probe(const Probe &) = delete;
    Probe &operator=(const Probe &) = delete;

    Cpu &cpu() { return _cpu; }
    x86::Win32Process &process() { return _process; }
    FakeGame &game() { return *_game; }

    void stage(const std::string &name) {
        _report.stages.push_back({name, {}, 0, 0});
        _stage = &_report.stages.back();
    }

    /** How a call into the mission's code ended. */
    enum class Ended { kReturned, kStopped, kFailed };

    /**
     * Calls `function` as the game would, cdecl unless `stdcall`, through
     * a stub that notes ESP before and after, then puts it back to return
     * (Cpu::call puts it back itself, so can't tell); the x87 stack is to
     * be empty after, as Visual C++'s code keeps it between calls.
     */
    Ended call(const std::string &what, uint32_t function, const std::vector<uint32_t> &args, bool stdcall,
               uint32_t &result, std::string &why) {
        std::vector<uint8_t> code;
        const auto word = [&code](uint32_t v) {
            for (int i = 0; i < 4; ++i)
                code.push_back(uint8_t(v >> (8 * i)));
        };
        code.insert(code.end(), {0x89, 0x25}); // mov [before], esp
        word(_marks);
        for (auto it = args.rbegin(); it != args.rend(); ++it) {
            code.push_back(0x68); // push imm32
            word(*it);
        }
        code.push_back(0xe8); // call rel32
        word(function - (_stub + uint32_t(code.size()) + 4));
        if (!stdcall && !args.empty())
            code.insert(code.end(), {0x83, 0xc4, uint8_t(4 * args.size())}); // add esp, n
        code.insert(code.end(), {0x89, 0x25});                               // mov [after], esp
        word(_marks + 4);
        code.insert(code.end(), {0x8b, 0x25}); // mov esp, [before]
        word(_marks);
        code.push_back(0xc3);
        std::memcpy(_cpu.toWrite(_stub, uint32_t(code.size())), code.data(), code.size());
        _cpu.write32(_marks, 0);
        _cpu.write32(_marks + 4, 1);
        _cpu.fpu.top = 0;
        _cpu.fpu.tags = 0xff;
        _cpu.setInstructionLimit(_options.instructionLimit);
        _stopping = false;
        const uint64_t before = _cpu.executed();
        const Error e = _cpu.call(_stub, {}, result);
        if (_stage)
            _stage->instructions += _cpu.executed() - before;
        if (e) {
            why = e.message;
            return _stopping && e.message.find(kStopped) != std::string::npos ? Ended::kStopped : Ended::kFailed;
        }
        const auto moved = int32_t(_cpu.read32(_marks + 4) - _cpu.read32(_marks));
        if (moved)
            _report.unbalanced.push_back(what + ": ESP moved by " + std::to_string(moved) + " bytes");
        if (_cpu.fpu.top != 0 || _cpu.fpu.tags != 0xff)
            _report.unbalanced.push_back(what + ": the x87 stack left with " +
                                         count(8 - std::bitset<8>(_cpu.fpu.tags).count(), "register") +
                                         " in use, its top " + std::to_string(_cpu.fpu.top));
        return Ended::kReturned;
    }

    // ScriptInit is stopped at the call after the `count`'th; -1, never.
    void stopInitAfter(int count) { _initLimit = count; }

    /** An address as the DLL's file has it, its module's name before it. */
    std::string where(uint32_t address) const {
        // A condition that is only a get jumps to it, which returns to the
        // host (jmp [edx+0x20], STL13R.drl 0x10001009).
        if (address - _stub < kStubSize)
            return "the host";
        if (const Module *m = _process.moduleContaining(address))
            return m->name + " " + hex8(uint32_t(m->image.imageBase) + (address - m->base));
        if (const std::string *native = _cpu.nativeName(address))
            return *native;
        return hex8(address);
    }

    /** A value as a call's argument or result. */
    std::string value(uint32_t v) const {
        if (const std::string name = _game->nameOf(v); !name.empty())
            return name;
        const Module *m = _process.moduleContaining(v);
        if (const std::string t = text(v, m ? 1 : 2); !t.empty())
            return t;
        if (m) {
            std::string out = where(v);
            for (const PeImage::Export &e : m->image.exports)
                if (m->base + e.rva == v && e.forwarder.empty() && !e.name.empty())
                    return out + " (" + plainName(e.name) + ")";
            return out;
        }
        if (looksLikeFloat(v))
            return floatText(v);
        const auto s = int32_t(v);
        if (s > -0x10000 && s < 0x10000)
            return std::to_string(s);
        return hex(v);
    }

    std::string callText(const FakeGame::Call &call, bool withResult) const {
        std::string self = _game->nameOf(call.self);
        if (self.empty())
            self = std::string(className(call.type)) + " " + hex(call.self);
        char offset[16];
        std::snprintf(offset, sizeof offset, " +0x%03x(", unsigned(call.offset));
        std::string out = self + offset;
        for (size_t i = 0; i < call.args.size(); ++i)
            out += (i ? ", " : "") + value(call.args[i]);
        if (scriptInterfaceMethod(call.offset / 4).variadic && call.type == GameClass::kScriptInterface)
            out += ", ...";
        out += ")";
        if (withResult) {
            if (call.x87) {
                char buf[32];
                std::snprintf(buf, sizeof buf, "%g", call.real);
                out += std::string(" = ") + buf + " (st0)";
            } else {
                out += " = " + value(call.result);
            }
        }
        out += ", from " + where(call.from);
        if (!call.text.empty() ||
            (call.type == GameClass::kScriptInterface && scriptInterfaceMethod(call.offset / 4).variadic))
            out += ": " + quoted(call.text);
        return out;
    }

private:
    const MissionOptions &_options;
    MissionReport &_report;
    Cpu _cpu;
    x86::Win32Process _process;
    std::unique_ptr<FakeGame> _game;
    MissionReport::Stage *_stage = nullptr;
    uint32_t _stub = 0;
    uint32_t _marks = 0;
    int _initLimit = -1;
    bool _stopping = false;

    static std::string quoted(const std::string &s) {
        std::string out = "\"";
        for (char c : s) {
            if (c == '"' || c == '\\')
                out += '\\';
            if (c == '\n')
                out += "\\n";
            else
                out += c;
        }
        return out + "\"";
    }

    // Text at an address: at least `least` printable characters ending in
    // a NUL, cut at 100.
    std::string text(uint32_t address, size_t least) const {
        if (!_cpu.valid(address, 1) || address >= _cpu.nativeBase())
            return {};
        const std::string s = _cpu.string(address, 256);
        if (s.size() < least || s.size() >= 256)
            return {};
        for (char c : s)
            if (uint8_t(c) < 0x20 || uint8_t(c) > 0x7e)
                return {};
        return quoted(s.size() > 100 ? s.substr(0, 100) + "..." : s);
    }

    bool allow(const FakeGame::Call &call) {
        if (!_stage || _stage->name != "init")
            return true;
        if (_report.initFirst.empty())
            _report.initFirst = callText(call, false);
        if (_initLimit >= 0 && _report.initCalls >= size_t(_initLimit)) {
            _report.initStopAt = callText(call, false);
            ++_stage->count;
            if (_stage->calls.size() < _options.keptCalls)
                _stage->calls.push_back(_report.initStopAt + " (stopped here)");
            if (_options.log)
                _options.log(_stage->name, _report.initStopAt + " (stopped here)");
            _stopping = true;
            return false;
        }
        ++_report.initCalls;
        return true;
    }

    void told(const FakeGame::Call &call) {
        const std::string line = callText(call, true);
        if (_stage) {
            ++_stage->count;
            if (_stage->calls.size() < _options.keptCalls)
                _stage->calls.push_back(line);
        }
        if (_options.log)
            _options.log(_stage ? _stage->name : "", line);
    }
};

Error readDll(const std::filesystem::path &gameDir, const std::string &relative, std::filesystem::path &path,
              std::vector<uint8_t> &file) {
    const auto found = fs::findFile(gameDir, relative);
    if (!found)
        return Error::fail("No " + relative + " in " + gameDir.string());
    path = *found;
    if (!readFile(path, file))
        return Error::fail("Cannot read " + path.string());
    PeImage pe;
    if (Error e = parsePe(file, pe))
        return Error::fail(relative + ": " + e.message);
    if (pe.machine != 0x14c || pe.pe32Plus || !(pe.characteristics & 0x2000))
        return Error::fail(relative + " isn't a 32-bit x86 DLL");
    return Error::success();
}

std::string countsText(const std::map<GameClass, int> &counts) {
    std::string out;
    for (GameClass c : {GameClass::kCharacter, GameClass::kDirtyInt, GameClass::kHotInt, GameClass::kTimerInt,
                        GameClass::kHotFloat}) {
        const auto it = counts.find(c);
        if (it != counts.end() && it->second)
            out += (out.empty() ? "" : ", ") + std::string(className(c)) + " " + std::to_string(it->second);
    }
    return out;
}

int sum(const std::map<GameClass, int> &counts) {
    int n = 0;
    for (const auto &[c, count] : counts)
        n += count;
    return n;
}

} // namespace

Error missionNames(const std::filesystem::path &gameDir, std::vector<std::string> &names) {
    names.clear();
    const auto dir = fs::findDirectory(gameDir, kMissions);
    if (!dir)
        return Error::fail("No missions folder in " + gameDir.string());
    std::error_code ec;
    std::vector<std::string> scripts;
    std::set<std::string> rules;
    for (const auto &entry : std::filesystem::directory_iterator(*dir, ec)) {
        if (!entry.is_regular_file(ec))
            continue;
        const std::string file = entry.path().filename().string();
        const std::string lower = fs::toLower(file);
        if (endsWith(lower, "s.dsl"))
            scripts.push_back(file.substr(0, file.size() - 5));
        else if (endsWith(lower, "r.drl"))
            rules.insert(fs::toLower(file.substr(0, file.size() - 5)));
    }
    if (ec)
        return Error::fail(dir->string() + ": " + ec.message());
    for (const std::string &name : scripts)
        if (rules.count(fs::toLower(name)))
            names.push_back(name);
    std::stable_sort(names.begin(), names.end(),
                     [](const std::string &a, const std::string &b) { return fs::windowsNameLess(a, b); });
    return Error::success();
}

MissionReport probeMission(const std::filesystem::path &gameDir, const std::string &name,
                           const MissionOptions &options) {
    MissionReport report;
    report.name = name;
    const std::string version = knownVersion(folderLookup(gameDir));
    report.release = version.empty() ? "an unknown release" : "English " + version;

    std::filesystem::path scriptPath;
    std::filesystem::path rulesPath;
    std::vector<uint8_t> scriptFile;
    std::vector<uint8_t> rulesFile;
    const std::string missions = std::string(kMissions) + "/";
    if (Error e = readDll(gameDir, missions + name + "S.dsl", scriptPath, scriptFile)) {
        report.failure = e.message;
        return report;
    }
    if (Error e = readDll(gameDir, missions + name + "R.drl", rulesPath, rulesFile)) {
        report.failure = e.message;
        return report;
    }

    Probe probe(options, report);
    x86::Win32Process &process = probe.process();
    FakeGame &game = probe.game();
    const auto missing = [&] { report.missing = process.missingImports(); };
    const auto dll = [&](const Module &m, const std::filesystem::path &path) {
        return MissionReport::Dll{path.lexically_relative(gameDir).generic_string(), m.base,
                                  uint32_t(m.image.imageBase)};
    };
    bool rulesLoaded = false;
    const auto finish = [&] {
        report.end = game.counts();
        if (!rulesLoaded)
            report.loaded = report.end;
        return report;
    };
    uint32_t result = 0;
    std::string why;

    // The script, then its ScriptExtendInterface (0x41b0b0): the rules'
    // start-up reads p_WORLD, which only that sets.
    const Module *script = nullptr;
    if (Error e = process.load(scriptPath.filename().string(), scriptFile, script)) {
        report.failure = e.message;
        return finish();
    }
    report.script = dll(*script, scriptPath);
    missing();
    probe.stage("start-up");
    if (script->entry) {
        const auto ended =
            probe.call(script->name + "'s DllMain", script->entry, {script->base, 1, 0}, true, result, why);
        if (ended != Probe::Ended::kReturned || !result) {
            report.failure = script->name + "'s start-up " + (why.empty() ? "refused to load" : "failed: " + why);
            return finish();
        }
    }
    probe.stage("extend");
    if (const uint32_t extend = script->exportAddress("ScriptExtendInterface")) {
        report.hasExtend = true;
        if (probe.call("ScriptExtendInterface", extend, {game.scriptInterface(), kScriptInterfaceVersion}, false,
                       result, why) != Probe::Ended::kReturned) {
            report.failure = "ScriptExtendInterface failed: " + why;
            return finish();
        }
        report.handshake = result;
        // The game shows a message box and goes no further with the mission (0x41b0cf).
        if (result != kScriptInterfaceVersion) {
            report.failure = "ScriptExtendInterface answered " + hex(result) + ", not " + hex(kScriptInterfaceVersion) +
                             ": the game refuses the mission";
            return finish();
        }
    }

    // The rules, whose imports from the script bind to its exports, and
    // which register in their DllMain (0x41ad24).
    const Module *rules = nullptr;
    if (Error e = process.load(rulesPath.filename().string(), rulesFile, rules)) {
        report.failure = e.message;
        return finish();
    }
    report.rules = dll(*rules, rulesPath);
    missing();
    probe.stage("rules");
    if (rules->entry) {
        const auto ended = probe.call(rules->name + "'s DllMain", rules->entry, {rules->base, 1, 0}, true, result, why);
        if (ended != Probe::Ended::kReturned || !result) {
            report.failure = rules->name + "'s start-up " + (why.empty() ? "refused to load" : "failed: " + why);
            return finish();
        }
    }
    report.loaded = game.counts();
    rulesLoaded = true;

    // ScriptInit, with no arguments; the game calls nothing if it's missing (0x41aebd).
    probe.stage("init");
    if (const uint32_t init = script->exportAddress("ScriptInit")) {
        report.initRun = true;
        probe.stopInitAfter(options.initCalls);
        const auto ended = probe.call("ScriptInit", init, {}, false, result, why);
        probe.stopInitAfter(-1);
        report.initReturned = ended == Probe::Ended::kReturned;
        report.initStopped = ended == Probe::Ended::kStopped;
        if (ended == Probe::Ended::kFailed) {
            report.failure = "ScriptInit failed: " + why;
            return finish();
        }
    }

    if (options.trial) {
        probe.stage("trial");
        MissionReport::Trial &trial = report.trial;
        trial.run = true;
        const auto attempt = [&](const std::string &what, uint32_t function, const std::vector<uint32_t> &args) {
            if (probe.call(what, function, args, false, result, why) == Probe::Ended::kReturned)
                return true;
            ++trial.failed;
            trial.failures.push_back(what + ": " + why);
            return false;
        };
        const std::vector<FakeGame::Rule> registered = game.rules();
        for (const FakeGame::Rule &rule : registered) {
            ++trial.conditions;
            if (attempt("the condition of rule " + rule.name, rule.condition, {}) && result)
                ++trial.conditionsTrue;
        }
        // Counted from here, not from loading, as ScriptInit may make some.
        const int scripts = game.counts().scripts;
        const int steps = game.counts().steps;
        for (const PeImage::Export &e : script->image.exports)
            if (e.forwarder.empty() && endsWith(e.name, kActionSuffix)) {
                ++trial.actions;
                attempt("action " + plainName(e.name), script->base + e.rva, {});
            }
        trial.actionScripts = game.counts().scripts - scripts;
        trial.actionSteps = game.counts().steps - steps;
        const std::vector<FakeGame::Step> added = game.steps();
        for (const FakeGame::Step &step : added) {
            ++trial.steps;
            attempt("a step of " + game.nameOf(step.script), step.function, {step.script});
        }
        trial.stepScripts = game.counts().scripts - scripts - trial.actionScripts;
        trial.stepSteps = game.counts().steps - steps - trial.actionSteps;
        for (const bool save : {true, false}) {
            const uint32_t callback = save ? game.saveCallback() : game.loadCallback();
            if (!callback)
                continue;
            const int before = game.counts().streamCalls;
            attempt(save ? "the save callback" : "the load callback", callback, {game.stream()});
            (save ? trial.saveStreamCalls : trial.loadStreamCalls) = game.counts().streamCalls - before;
        }
    }

    if (options.unload) {
        // DLL_PROCESS_DETACH, the rules first, as they import from the script.
        probe.stage("unload");
        report.unloaded = true;
        for (const Module *m : {rules, script}) {
            if (!m->entry)
                continue;
            if (probe.call(m->name + "'s DllMain", m->entry, {m->base, 0, 0}, true, result, why) !=
                Probe::Ended::kReturned) {
                report.failure = m->name + "'s DllMain, to unload, failed: " + why;
                report.unloaded = false;
                break;
            }
            report.unloaded = report.unloaded && result;
        }
    }
    return finish();
}

std::string describe(const MissionReport &report, size_t shown) {
    std::string out = "Star Trek: Legacy, " + report.release;
    out += report.release.rfind("English", 0) == 0
               ? ": the interface as its Legacy.exe has it (version 0x54, 420 slots, the same in 1.0, 1.1 and 1.2)\n"
               : ": the interface as Legacy.exe 1.0, 1.1 and 1.2 have it (version 0x54, 420 slots), which this "
                 "release's may not be\n";
    const auto dll = [](const MissionReport::Dll &d) {
        std::string s = d.file + " at " + hex8(d.base);
        if (d.base != d.imageBase)
            s += ", moved from " + hex8(d.imageBase);
        return s;
    };
    if (!report.script.file.empty()) {
        out += report.name + ": " + dll(report.script);
        if (!report.rules.file.empty())
            out += "; " + dll(report.rules);
        out += "\n";
    }
    if (!report.script.file.empty()) {
        out += "not stood in for: ";
        if (report.missing.empty())
            out += "nothing\n";
        for (size_t i = 0; i < report.missing.size(); ++i)
            out += report.missing[i] + (i + 1 < report.missing.size() ? ", " : "\n");
    }

    for (const MissionReport::Stage &stage : report.stages) {
        std::string title;
        if (stage.name == "start-up")
            title = "the script's start-up";
        else if (stage.name == "extend")
            title = report.hasExtend ? "ScriptExtendInterface(ScriptInterface, 0x54) = " + hex(report.handshake)
                                     : "no ScriptExtendInterface: the game takes the script as it is";
        else if (stage.name == "rules")
            title = "the rules' start-up";
        else if (stage.name == "init")
            title =
                !report.initRun                               ? "no ScriptInit"
                : report.initStopped && report.initCalls == 0 ? "ScriptInit, stopped at its first call into the game"
                : report.initStopped ? "ScriptInit, stopped after " + count(report.initCalls, "call") + " into the game"
                : report.initReturned ? "ScriptInit, which returned"
                                      : "ScriptInit";
        else
            title = stage.name;
        out += title + ": " + count(stage.count, "call") + ", " + count(stage.instructions, "instruction") + "\n";
        const size_t n = std::min(shown, stage.calls.size());
        for (size_t i = 0; i < n; ++i)
            out += "  " + stage.calls[i] + "\n";
        if (n && stage.count > n)
            out += "  and " + std::to_string(stage.count - n) + " more\n";
    }
    if (report.trial.run)
        for (const std::string &f : report.trial.failures)
            out += "failed in the trial: " + f + "\n";
    for (const std::string &u : report.unbalanced)
        out += "unbalanced: " + u + "\n";
    if (!report.failure.empty())
        out += "failed: " + report.failure + "\n";
    out += summary(report) + "\n";
    return out;
}

std::string summary(const MissionReport &report) {
    std::string out = report.name + ":";
    if (report.script.file.empty())
        return out + " not run: " + report.failure;
    const bool extended = std::any_of(report.stages.begin(), report.stages.end(),
                                      [](const MissionReport::Stage &s) { return s.name == "extend"; });
    if (!extended)
        return out + " failed before the handshake: " + report.failure;
    const FakeGame::Counts &c = report.loaded;
    out += report.hasExtend ? " handshake " + hex(report.handshake) : " no handshake";
    out += ", made " + std::to_string(sum(c.made));
    if (const std::string made = countsText(c.made); !made.empty())
        out += " (" + made + ")";
    out += ", game objects " + std::to_string(sum(c.taken));
    if (const std::string taken = countsText(c.taken); !taken.empty())
        out += " (" + taken + ")";
    out += ", callbacks " + std::to_string(c.callbacks) + ", rules " + std::to_string(c.rules) + ", subscriptions " +
           std::to_string(sum(c.subscribed));
    if (const std::string subscribed = countsText(c.subscribed); !subscribed.empty())
        out += " (" + subscribed + ")";
    if (report.initRun) {
        if (report.initStopped && report.initCalls == 0)
            out += ", ScriptInit stopped at its first call: " + report.initStopAt;
        else if (report.initStopped)
            out += ", ScriptInit stopped after " + count(report.initCalls, "call") + ", at " + report.initStopAt;
        else if (report.initReturned)
            out += ", ScriptInit returned after " + count(report.initCalls, "call") +
                   (report.initFirst.empty() ? "" : ", the first " + report.initFirst);
    }
    if (report.trial.run) {
        const MissionReport::Trial &t = report.trial;
        out += ", trial: conditions " + std::to_string(t.conditions) + " (" + std::to_string(t.conditionsTrue) +
               " true), actions " + std::to_string(t.actions) + ", which made " +
               count(size_t(t.actionScripts), "script") + " and " + count(size_t(t.actionSteps), "step") +
               ", steps run " + std::to_string(t.steps) + ", which made " + count(size_t(t.stepScripts), "script") +
               " and " + count(size_t(t.stepSteps), "step");
        if (t.saveStreamCalls >= 0)
            out += ", saved in " + count(size_t(t.saveStreamCalls), "call");
        if (t.loadStreamCalls >= 0)
            out += ", loaded in " + std::to_string(t.loadStreamCalls);
        out += ", interface slots called " + std::to_string(report.end.slots.size());
        if (t.failed)
            out += ", " + std::to_string(t.failed) + " failed";
    }
    if (report.unloaded) {
        const FakeGame::Counts &e = report.end;
        out += ", unloaded: rules " + std::to_string(e.rulesRemoved) + ", subscriptions " +
               std::to_string(sum(e.unsubscribed)) + ", variables " + std::to_string(sum(e.deleted)) + ", callbacks " +
               std::to_string(e.callbacksRemoved);
    }
    if (!report.unbalanced.empty())
        out += ", unbalanced " + std::to_string(report.unbalanced.size());
    if (!report.failure.empty())
        out += ", failed: " + report.failure;
    return out;
}

std::string totals(const std::vector<MissionReport> &reports) {
    size_t right = 0;
    size_t ok = 0;
    FakeGame::Counts all;
    int conditions = 0;
    int actions = 0;
    int scripts = 0;
    int steps = 0;
    bool trial = false;
    std::set<int> slots;
    for (const MissionReport &r : reports) {
        right += r.hasExtend && r.handshake == kScriptInterfaceVersion;
        ok += r.ok();
        for (const auto &[k, v] : r.loaded.made)
            all.made[k] += v;
        for (const auto &[k, v] : r.loaded.taken)
            all.taken[k] += v;
        for (const auto &[k, v] : r.loaded.subscribed)
            all.subscribed[k] += v;
        all.rules += r.loaded.rules;
        all.callbacks += r.loaded.callbacks;
        trial = trial || r.trial.run;
        conditions += r.trial.conditions;
        actions += r.trial.actions;
        scripts += r.trial.actionScripts;
        steps += r.trial.actionSteps;
        slots.insert(r.end.slots.begin(), r.end.slots.end());
    }
    std::string out = std::to_string(reports.size()) + " missions: handshake 0x54 in " + std::to_string(right) +
                      ", made " + std::to_string(sum(all.made)) + " (" + countsText(all.made) + "), game objects " +
                      std::to_string(sum(all.taken)) + ", callbacks " + std::to_string(all.callbacks) + ", rules " +
                      std::to_string(all.rules) + ", subscriptions " + std::to_string(sum(all.subscribed)) + " (" +
                      countsText(all.subscribed) + ")";
    if (trial)
        out += ", trial: conditions " + std::to_string(conditions) + ", actions " + std::to_string(actions) +
               ", which made " + count(size_t(scripts), "script") + " and " + count(size_t(steps), "step");
    out += ", interface slots called " + std::to_string(slots.size()) + ", " + std::to_string(ok) + " of " +
           std::to_string(reports.size()) + " without a fault";
    return out;
}

} // namespace reluva::stlegacy
