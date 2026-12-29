// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Programs a program starts: launchers that start the game, games that
// start themselves again, and ShellExecute (docs/common/x86/windows.md).
// One process runs at a time. A program started runs when the program
// waits for it, or asks how it ended, on the program's thread, through the
// engine's runProgram; else the engine runs it once the program has ended,
// as a launcher that starts its game and quits expects. Where Windows looks
// for a program, and what the calls give, are from Microsoft's pages on
// CreateProcess, WinExec and ShellExecute.

#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include "common/text.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {

struct Win32Process::ChildProcess : KernelObject {
    ProgramStart start;
    bool ran = false;        // run, or handed to the engine to run
    uint32_t exitCode = 259; // STILL_ACTIVE, till it has run
    uint32_t id = 0;
    // A handle of its main thread: waiting for it is waiting for the program.
    struct Thread : KernelObject {
        std::shared_ptr<ChildProcess> of;
    };
};

namespace {

constexpr uint32_t kErrorFileNotFound = 2;
constexpr uint32_t kNoAssociation = 31; // SE_ERR_NOASSOC
constexpr uint32_t kErrorNoAssociation = 1155;
constexpr uint32_t kShellStarted = 42; // above 32, as a success is

std::string withBackslash(std::string folder) {
    if (folder.empty() || folder.back() != '\\')
        folder += '\\';
    return folder;
}

// The last part of a path has an extension.
bool hasExtension(const std::string &path) {
    const size_t slash = path.find_last_of("\\/:");
    const size_t dot = path.rfind('.');
    return dot != std::string::npos && (slash == std::string::npos || dot > slash);
}

} // namespace

std::optional<Win32Process::ProgramStart> Win32Process::findProgram(const std::string &application,
                                                                    const std::string &commandLine,
                                                                    const std::string &folder) const {
    // The names to try. Without the application's, the command line's first
    // word, or, unquoted, it up to each space in turn: "C:\Program Files\x"
    // is "C:\Program" first.
    std::vector<std::string> names;
    if (!application.empty()) {
        names.push_back(application);
    } else {
        size_t start = commandLine.find_first_not_of(" \t");
        if (start == std::string::npos)
            return std::nullopt;
        if (commandLine[start] == '"') {
            const size_t end = commandLine.find('"', start + 1);
            names.push_back(commandLine.substr(start + 1, end == std::string::npos ? end : end - start - 1));
        } else {
            for (size_t space = commandLine.find(' ', start);; space = commandLine.find(' ', space + 1)) {
                names.push_back(commandLine.substr(start, space == std::string::npos ? space : space - start));
                if (space == std::string::npos)
                    break;
            }
        }
    }
    const auto there = [this](const std::string &path) {
        std::error_code e;
        return std::filesystem::is_regular_file(hostPath(path, false), e);
    };
    for (std::string name : names) {
        if (name.empty())
            continue;
        // An application's name is taken as it is; a command line's gets
        // ".exe" if it has no extension.
        if (application.empty() && !hasExtension(name))
            name += ".exe";
        std::vector<std::string> places;
        if (name.find_first_of("\\/:") != std::string::npos)
            places.push_back(drivePath(name));
        else // the program's own folder, then the current one
            places = {_programFolder + name, withBackslash(_currentFolder) + name};
        for (const std::string &place : places)
            if (there(place)) {
                ProgramStart s;
                s.program = place;
                s.commandLine = commandLine.empty() ? "\"" + place + "\"" : commandLine;
                s.folder = folder.empty() ? withBackslash(_currentFolder) : withBackslash(drivePath(folder));
                return s;
            }
    }
    return std::nullopt;
}

uint32_t Win32Process::startProgram(ProgramStart start, uint32_t &thread) {
    auto p = std::make_shared<ChildProcess>();
    p->start = std::move(start);
    p->id = 0x200 + 4 * uint32_t(_children.size());
    _children.push_back(p);
    if (output)
        output("started: " + p->start.commandLine + "\n");
    auto t = std::make_shared<ChildProcess::Thread>();
    t->of = p;
    thread = addHandle(t);
    return addHandle(p);
}

std::shared_ptr<Win32Process::ChildProcess> Win32Process::child(uint32_t handle) const {
    if (auto p = object<ChildProcess>(handle))
        return p;
    if (auto t = object<ChildProcess::Thread>(handle))
        return t->of;
    return nullptr;
}

// NOLINTNEXTLINE(readability-make-member-function-const): runProgram gives this process the registry it left
void Win32Process::finishChild(ChildProcess &p) {
    if (p.ran)
        return;
    p.ran = true;
    uint32_t code = 0;
    if (Error e = runProgram ? runProgram(p.start, code) : Error::fail("no program can be run")) {
        if (output)
            output("couldn't run " + p.start.program + ": " + e.message + "\n");
        code = 1;
    }
    p.exitCode = code;
}

std::vector<Win32Process::ProgramStart> Win32Process::programsToRun() {
    std::vector<ProgramStart> out;
    for (const auto &p : _children)
        if (!p->ran) {
            p->ran = true;
            out.push_back(p->start);
        }
    return out;
}

uint32_t Win32Process::createProcess(Cpu &c, bool wide) {
    const auto text = [&c, wide](uint32_t at) {
        return !at ? std::string() : wide ? wideString(c, at, 32768) : c.string(at);
    };
    // CreateProcess(application, command line, process and thread
    // security, inherit, flags, environment, folder, STARTUPINFO,
    // PROCESS_INFORMATION*)
    std::optional<ProgramStart> found =
        runProgram ? findProgram(text(c.arg(0)), text(c.arg(1)), text(c.arg(7))) : std::nullopt;
    if (!found) {
        if (output && runProgram)
            output("not found to run: " + text(c.arg(0)) + " " + text(c.arg(1)) + "\n");
        _lastError = kErrorFileNotFound;
        return 0u;
    }
    uint32_t thread = 0;
    const uint32_t id = 0x200 + 4 * uint32_t(_children.size());
    const uint32_t process = startProgram(std::move(*found), thread);
    if (c.valid(c.arg(9), 16)) {
        c.write32(c.arg(9), process);
        c.write32(c.arg(9) + 4, thread);
        c.write32(c.arg(9) + 8, id);
        c.write32(c.arg(9) + 12, id + 4);
    }
    return 1u;
}

uint32_t Win32Process::winExec(const std::string &commandLine) {
    std::optional<ProgramStart> found = runProgram ? findProgram("", commandLine, "") : std::nullopt;
    if (!found) {
        if (output)
            output("not run (no other program can be): " + commandLine + "\n");
        _lastError = kErrorFileNotFound;
        return kErrorFileNotFound;
    }
    uint32_t thread = 0;
    startProgram(std::move(*found), thread);
    return 33; // above 31: started
}

uint32_t Win32Process::childExitCode(uint32_t handle, bool &known) {
    const auto p = child(handle);
    known = p != nullptr;
    if (!p)
        return 0;
    finishChild(*p);
    return p->exitCode;
}

bool Win32Process::endChild(uint32_t handle, uint32_t exitCode) {
    const auto p = child(handle);
    if (!p)
        return false;
    if (!p->ran) {
        p->ran = true;
        p->exitCode = exitCode;
    }
    return true;
}

bool Win32Process::waitForChild(uint32_t handle) {
    const auto p = child(handle);
    if (p)
        finishChild(*p);
    return p != nullptr;
}

struct Win32Process::RegistryState {
    std::map<std::string, RegistryKey> registry;
    std::map<std::string, std::string> programKeys;
    std::map<ValueKey, ValueKey> programValues;
    std::map<std::string, std::string> programDeletedKeys;
    std::map<ValueKey, ValueKey> programDeletedValues;
    std::filesystem::path kept;
};

std::shared_ptr<const Win32Process::RegistryState> Win32Process::registryState() const {
    auto s = std::make_shared<RegistryState>();
    s->registry = _registry;
    s->programKeys = _programKeys;
    s->programValues = _programValues;
    s->programDeletedKeys = _programDeletedKeys;
    s->programDeletedValues = _programDeletedValues;
    s->kept = _keptRegistry;
    return s;
}

void Win32Process::setRegistry(const RegistryState &state) {
    _registry = state.registry;
    _programKeys = state.programKeys;
    _programValues = state.programValues;
    _programDeletedKeys = state.programDeletedKeys;
    _programDeletedValues = state.programDeletedValues;
    _keptRegistry = state.kept;
}

void Win32Process::addXpProgramCalls() {
    addWhenImported("KERNEL32.dll", "CreateProcessW", 10, [this](Cpu &c) { return createProcess(c, true); });
    // The program started waits to run till the program waits for it.
    addWhenImported("USER32.dll", "WaitForInputIdle", 2, [](Cpu &) { return 0u; });

    // ShellExecute(window, verb, file, parameters, folder, show): a
    // program is started; anything else is opened by openDocument, if
    // the engine can. The handle of the process started, for ShellExecuteEx.
    const auto shell = [this](const std::string &verb, const std::string &file, const std::string &parameters,
                              const std::string &folder, uint32_t &process) -> uint32_t {
        process = 0;
        const std::string how = text::toLower(verb);
        if (file.empty())
            return kErrorFileNotFound;
        const std::string lower = text::toLower(file);
        const bool address = lower.find("://") != std::string::npos || lower.rfind("mailto:", 0) == 0;
        const bool program = !address && (!hasExtension(lower) || lower.ends_with(".exe"));
        if (program && (how.empty() || how == "open")) {
            std::optional<ProgramStart> found = findProgram("", "\"" + file + "\"", folder);
            if (!found)
                return kErrorFileNotFound;
            if (!runProgram)
                return kNoAssociation;
            found->commandLine = "\"" + found->program + "\"" + (parameters.empty() ? "" : " " + parameters);
            uint32_t thread = 0;
            process = startProgram(std::move(*found), thread);
            closeHandle(thread);
            return kShellStarted;
        }
        std::string what = file;
        if (!address) {
            what = drivePath(folder.empty() || file.find_first_of("\\/:") != std::string::npos
                                 ? file
                                 : withBackslash(folder) + file);
            std::error_code e;
            if (!std::filesystem::exists(hostPath(what, false), e))
                return kErrorFileNotFound;
        }
        if (openDocument && openDocument(what))
            return kShellStarted;
        if (output)
            output("not opened (nothing to open it with): " + what + "\n");
        return kNoAssociation;
    };
    const auto shellText = [](Cpu &c, uint32_t at, bool wide) {
        return !at ? std::string() : wide ? wideString(c, at, 32768) : c.string(at);
    };
    const auto shellExecute = [shell, shellText](Cpu &c, bool wide) {
        uint32_t process = 0;
        return shell(shellText(c, c.arg(1), wide), shellText(c, c.arg(2), wide), shellText(c, c.arg(3), wide),
                     shellText(c, c.arg(4), wide), process);
    };
    const char *s = "SHELL32.dll";
    addWhenImported(s, "ShellExecuteA", 6, [shellExecute](Cpu &c) { return shellExecute(c, false); });
    addWhenImported(s, "ShellExecuteW", 6, [shellExecute](Cpu &c) { return shellExecute(c, true); });
    // ShellExecuteEx(SHELLEXECUTEINFO*): its verb, file, parameters and
    // folder at 12 to 24; the result in hInstApp (32), and with
    // SEE_MASK_NOCLOSEPROCESS (0x40) the process in hProcess (56).
    const auto shellExecuteEx = [this, shell, shellText](Cpu &c, bool wide) {
        const uint32_t info = c.arg(0);
        if (!c.valid(info, 60) || c.read32(info) < 60) {
            _lastError = 87; // ERROR_INVALID_PARAMETER
            return 0u;
        }
        uint32_t process = 0;
        const uint32_t result =
            shell(shellText(c, c.read32(info + 12), wide), shellText(c, c.read32(info + 16), wide),
                  shellText(c, c.read32(info + 20), wide), shellText(c, c.read32(info + 24), wide), process);
        c.write32(info + 32, result);
        if (c.read32(info + 4) & 0x40)
            c.write32(info + 56, process);
        else if (process)
            closeHandle(process);
        if (result <= 32) {
            _lastError = result == kNoAssociation ? kErrorNoAssociation : result;
            return 0u;
        }
        return 1u;
    };
    addWhenImported(s, "ShellExecuteExA", 1, [shellExecuteEx](Cpu &c) { return shellExecuteEx(c, false); });
    addWhenImported(s, "ShellExecuteExW", 1, [shellExecuteEx](Cpu &c) { return shellExecuteEx(c, true); });
}

} // namespace reluva::x86
