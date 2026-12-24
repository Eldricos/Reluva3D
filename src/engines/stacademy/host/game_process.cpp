// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/host/game_process.h"

#include "engines/stacademy/detection.h"
#include "engines/stacademy/host/program_code.h"

#include "common/fs.h"
#include "common/log.h"
#include "common/stream.h"

#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace reluva::stacademy {

namespace {

constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED
constexpr uint32_t kCdDrive = 5;    // DRIVE_CDROM
constexpr uint32_t kMemory = 256u << 20;

// What the installer writes in the game's folder: its films and voices are
// on the CD.
constexpr const char *kSettingsFile = "sfa.cfg";
constexpr std::string_view kSettings = "moviePath=D:\nvoicePath=D:\n";

// Functions of the program's, by their first bytes: its two programs have
// them at different places (each named by where sfa.exe has it).

// Asks for the CD whose number is in ECX, and waits for it (0x43d980).
constexpr std::string_view kDiscRequest = "81 ec 50 04 00 00 89 54 24 0c 53 56 8b d9 57 55 e8";
constexpr uint32_t kDiscRequestReplaced = 6; // its sub esp
constexpr uint8_t kDiscRequestArguments = 8; // bytes it pops

// Runs the command of a joystick's button, held, once a frame in play for
// each of the four: 0x100 on in ECX; the typed key's code in EDX; the
// button's own as a typed key, and whether held commands are due, on the
// stack (0x42efa0).
constexpr std::string_view kButtonCommand = "53 56 57 8b f2 8b d9 33 ff e8 ?? ?? ?? ?? 85 c0 74 ?? a1";
constexpr uint32_t kButtonCommandReplaced = 5; // up to the mov esi, edx
constexpr uint32_t kButtonCommandSize = 0x6a;
constexpr uint32_t kFirstButton = 0x100;
// Its call of the function that runs the command in ECX, or none for -1
// (0x42ea60), and that one's start: cmp ecx, -1; je.
constexpr uint32_t kRunCommandCall = 0x30;
constexpr std::string_view kRunCommand = "83 f9 ff 74 ?? c1 e1 04 8b 81";
constexpr uint32_t kRunCommandReplaced = 5;

// Where the typed key's command is looked up (0x42eda1): how many key
// tables are open, and where the list of them is, are in it.
constexpr std::string_view kTypedCommand = "a1 ?? ?? ?? ?? 85 c0 7e ?? 8b 0c 85 ?? ?? ?? ?? 8b 54 24 10 85 d2";
constexpr uint32_t kTablesOpenAt = 1;
constexpr uint32_t kTablesAt = 12;
constexpr uint32_t kTypedCodes = 0x215;

// Where, running the held keys' commands, it puts off the next time for
// 100 ms (0x42eb29): the time now, and that next time, are in it. While
// they're put off the ship keeps its turn, which otherwise dies away.
constexpr std::string_view kHeldCommands = "a1 ?? ?? ?? ?? 33 ff 83 c0 64 33 db a3";
constexpr uint32_t kTimeNowAt = 1;
constexpr uint32_t kHeldNextAt = 13;
constexpr uint32_t kHeldEveryMs = 100;

// Shows the main menu for the script in ECX (0x4456a0); its Load button
// calls the script's procedure in EDX with the slot chosen.
constexpr std::string_view kMainMenu = "8b 44 24 08 56 8b 74 24 14 57 8b 7c 24 0c 89 0d";
constexpr uint32_t kMainMenuReplaced = 5;
constexpr uint8_t kMainMenuArguments = 0x18;
// Calls the procedure in EDX of the script in ECX with one argument, and
// how it's given: 3 for a number (0x442270).
constexpr std::string_view kCallProcedure = "83 ec 08 85 d2 53 74 ?? 8b 44 24 14 89 44 24 04 83 f8 01 74";
constexpr uint8_t kNumberArgument = 3;

// Writes a message out with the function whose place is kept at the
// address in it, if there is one (0x53cba0); the game has set none. That
// function gets the text in ECX.
constexpr std::string_view kPrintMessage = "81 ec 00 01 00 00 a1 ?? ?? ?? ?? 85 c0 90 53 74 2f";
constexpr uint32_t kMessageOutputAt = 7;

constexpr uint32_t kEax = 0;
constexpr uint32_t kEcx = 1;

} // namespace

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, std::string program,
                         x86::Winsock::Options network)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _program(std::move(program)) {
    _cpu = std::make_unique<x86::Cpu>(kMemory);
    _process = std::make_unique<x86::Win32Process>(*_cpu, _program, true, true);
    _process->useHostThreads();
    _process->setProgram(_program, "C:\\");
    if (!_saveDir.empty()) {
        std::error_code ec;
        // The installer makes savegame, and the program doesn't.
        std::filesystem::create_directories(_saveDir / "savegame", ec);
    }
    _process->addDrive({'C', _dir, _saveDir, kFixedDrive, "SFA", 0x12345678});
    insertDisc(1);
    _directX = std::make_unique<x86::DirectX>(*_process);
    _directX->modes.insert(_directX->modes.begin(), {{640, 480, 8}, {800, 600, 8}});
    _directInput = std::make_unique<x86::DirectInput>(*_process);
    _joysticks = std::make_unique<x86::Joysticks>(*_process);
    _directSound = std::make_unique<x86::DirectSound>(*_process);
    _winsock = std::make_unique<x86::Winsock>(*_process, std::move(network));
}

bool GameProcess::insertDisc(int disc) {
    if (disc < 1 || disc > kDiscCount)
        return false;
    if (disc == _disc)
        return true;
    std::string folder = discPrefix(disc);
    folder.pop_back();
    const auto path = fs::findDirectory(_dir, folder);
    if (!path)
        return false;
    _process->addDrive({'D', *path, {}, kCdDrive, "SFACD_" + std::to_string(disc), 0x0ced0u + uint32_t(disc)});
    _disc = disc;
    return true;
}

Error GameProcess::load() {
    const auto path = fs::findFile(_dir, _program);
    if (!path)
        return Error::fail("No " + _program + " in " + _dir.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("Cannot read " + path->string());
    if (Error e = writeSettings())
        return e;
    if (Error e = _process->load(_program, file, _exe))
        return Error::fail(_program + ": " + e.message);
    const ProgramCode code(*_cpu, _exe->base, _exe->size);
    if (Error e = answerDiscRequests(code))
        return e;
    _commandsHooked = hookCommands(code);
    if (!_commandsHooked)
        log::warning("%s's commands weren't found: only its own keys work", _program.c_str());
    if (message) {
        if (Error e = hookMessages(code))
            return e;
    }
    return _resumeSlot >= 0 ? hookMainMenu(code) : Error::success();
}

Error GameProcess::writeSettings() const {
    if (_saveDir.empty() || fs::findFile(_saveDir, kSettingsFile))
        return Error::success();
    const std::vector<uint8_t> text(kSettings.begin(), kSettings.end());
    if (!writeFile(_saveDir / kSettingsFile, text))
        return Error::fail("Cannot write " + (_saveDir / kSettingsFile).string());
    return Error::success();
}

Error GameProcess::answerDiscRequests(const ProgramCode &code) {
    const uint32_t request = code.find(kDiscRequest);
    if (!request)
        return Error::fail(_program + " isn't a release Reluva knows how to change CDs for.");
    const uint32_t native = _cpu->addNative("disc request", [this](x86::Cpu &cpu) {
        cpu.reg[kEax] = insertDisc(int(cpu.reg[kEcx])) ? 1 : 0;
        return 0u;
    });
    // With the CD put in, it returns 1, as it does once the player has;
    // else it goes on to ask.
    const uint32_t at = CodeWriter()
                            .bytes({0x51, 0x52}) // push ecx; push edx
                            .call(native)
                            .bytes({0x5a, 0x59})                     // pop edx; pop ecx
                            .bytes({0x85, 0xc0, 0x74, 3})            // test eax, eax; jz past the ret
                            .bytes({0xc2, kDiscRequestArguments, 0}) // ret 8
                            .copy(*_cpu, request, kDiscRequestReplaced)
                            .jump(request + kDiscRequestReplaced)
                            .place(*_process);
    if (!native || !at)
        return Error::fail("No memory for " + _program + "'s changes of CD");
    divert(*_cpu, request, at, kDiscRequestReplaced);
    return Error::success();
}

bool GameProcess::hookCommands(const ProgramCode &code) {
    x86::Cpu &c = *_cpu;
    const uint32_t button = code.find(kButtonCommand);
    const uint32_t run = code.find(kRunCommand);
    const uint32_t typed = code.find(kTypedCommand);
    const uint32_t held = code.find(kHeldCommands);
    const uint32_t call = button + kRunCommandCall;
    if (!button || !run || !typed || !held || c.read8(call) != 0xe8 || call + 5 + c.read32(call + 1) != run)
        return false;
    _tablesOpen = c.read32(typed + kTablesOpenAt);
    _tables = c.read32(typed + kTablesAt);
    _timeNow = c.read32(held + kTimeNowAt);
    _heldNext = c.read32(held + kHeldNextAt);

    // A command taken over does nothing for the game's own keys, but still
    // for its joystick buttons.
    const uint32_t taken = c.addNative("command taken", [this, button](x86::Cpu &cpu) {
        const uint32_t caller = cpu.arg(0);
        const bool byButton = caller >= button && caller < button + kButtonCommandSize;
        cpu.reg[kEax] = !byButton && commandTaken && commandTaken(int(cpu.reg[kEcx])) ? 1 : 0;
        return 0u;
    });
    const uint32_t runOurs = CodeWriter()
                                 .bytes({0x83, 0xf9, 0xff}) // cmp ecx, -1
                                 .jumpIfEqual(run + kRunCommandReplaced + c.read8(run + kRunCommandReplaced - 1))
                                 .jump(run + kRunCommandReplaced)
                                 .place(*_process);
    const uint32_t runGames = CodeWriter()
                                  .call(taken)
                                  .bytes({0x85, 0xc0, 0x74, 1, 0xc3}) // test eax, eax; jz past the ret; ret
                                  .jump(runOurs)
                                  .place(*_process);

    const uint32_t next = c.addNative("next command", [this](x86::Cpu &cpu) {
        // On the stack: EDX and ECX as kept, the way back, and the arguments.
        cpu.reg[kEax] = cpu.arg(1) == kFirstButton ? uint32_t(nextCommand(cpu.arg(4) != 0)) : ~0u;
        return 0u;
    });
    CodeWriter commands;
    commands
        .bytes({0x51, 0x52}) // push ecx; push edx
        .call(next)
        .bytes({0x85, 0xc0, 0x78, 9}) // test eax, eax; js past the jump back
        .bytes({0x8b, 0xc8})          // mov ecx, eax
        .call(runOurs);
    commands
        .bytes({0xeb, uint8_t(2 - int(commands.size() + 2))}) // jmp to the call of next
        .bytes({0x5a, 0x59})                                  // pop edx; pop ecx
        .copy(c, button, kButtonCommandReplaced)
        .jump(button + kButtonCommandReplaced);
    const uint32_t at = commands.place(*_process);
    if (!taken || !next || !runOurs || !runGames || !at)
        return false;
    divert(c, run, runGames, kRunCommandReplaced);
    divert(c, button, at, kButtonCommandReplaced);
    return true;
}

int GameProcess::nextCommand(bool heldDue) {
    if (!_commandsTaken && takeCommands) {
        CommandTurn turn = takeCommands(heldDue);
        _commands = std::move(turn.commands);
        if (turn.held)
            _cpu->write32(_heldNext, _cpu->read32(_timeNow) + kHeldEveryMs);
        _commandsTaken = true;
    }
    if (_commands.empty()) {
        _commandsTaken = false;
        return -1;
    }
    const int command = _commands.front();
    _commands.pop_front();
    return command;
}

bool GameProcess::submenuOpen() const {
    return _tablesOpen && int32_t(_cpu->read32(_tablesOpen)) > 1;
}

int GameProcess::submenuCommand(int code) const {
    if (!submenuOpen() || code < 0 || uint32_t(code) >= kTypedCodes)
        return -1;
    const uint32_t table = _cpu->read32(_tables + 4 * _cpu->read32(_tablesOpen));
    const uint32_t at = table + 4 * uint32_t(code);
    return _cpu->valid(at, 4) ? int(_cpu->read32(at)) : -1;
}

Error GameProcess::hookMainMenu(const ProgramCode &code) {
    const uint32_t menu = code.find(kMainMenu);
    const uint32_t callProcedure = code.find(kCallProcedure);
    const uint32_t slot = _cpu->addNative("saved game to load", [this](x86::Cpu &cpu) {
        const int chosen = std::exchange(_resumeSlot, -1);
        if (chosen >= 0 && resumed)
            resumed();
        cpu.reg[kEax] = uint32_t(chosen);
        return 0u;
    });
    const uint32_t at = CodeWriter()
                            .bytes({0x51, 0x52}) // push ecx; push edx
                            .call(slot)
                            .bytes({0x5a, 0x59})                  // pop edx; pop ecx
                            .bytes({0x85, 0xc0, 0x78, 11})        // test eax, eax; js past the ret
                            .bytes({0x6a, kNumberArgument, 0x50}) // push 3; push eax
                            .call(callProcedure)                  // which pops both
                            .bytes({0xc2, kMainMenuArguments, 0}) // ret 0x18
                            .copy(*_cpu, menu, menu ? kMainMenuReplaced : 0)
                            .jump(menu + kMainMenuReplaced)
                            .place(*_process);
    if (!menu || !callProcedure || !slot || !at)
        return Error::fail(_program + " isn't a release Reluva can continue a saved game in.");
    divert(*_cpu, menu, at, kMainMenuReplaced);
    return Error::success();
}

Error GameProcess::hookMessages(const ProgramCode &code) {
    const uint32_t print = code.find(kPrintMessage);
    const uint32_t output = _cpu->addNative("message", [this](x86::Cpu &cpu) {
        message(cpu.string(cpu.reg[kEcx]));
        return 0u;
    });
    if (!print || !output)
        return Error::fail(_program + " isn't a release whose messages Reluva can show.");
    _cpu->write32(_cpu->read32(print + kMessageOutputAt), output);
    return Error::success();
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(_program + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::stacademy
