// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: the missions' interface as the game has
// it, the game's objects made up to stand for it (FakeGame), and the probe
// of a mission (reluva-tool stlegacy mission) on a script and rules made
// up here, in machine code assembled by hand.

#include "engines/stlegacy/missions/fake_game.h"
#include "engines/stlegacy/missions/mission_probe.h"
#include "engines/stlegacy/missions/script_interface.h"

#include "common/pe.h"
#include "common/stream.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"

#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stlegacy;

namespace {

using Imports = std::vector<std::pair<std::string, std::vector<test::PeImport>>>;

constexpr uint32_t kScriptBase = 0x10000000;
// Not the script's: these DLLs have no relocations to be moved with.
constexpr uint32_t kRulesBase = 0x10100000;
constexpr uint32_t kData = 0x800; // where a DLL's data starts in its section, after its code

uint32_t bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

float asFloat(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

// The instructions the missions' compiler uses to call the game, and a few more.
class Code {
public:
    explicit Code(uint32_t at) : _at(at) {}
    uint32_t here() const { return _at + uint32_t(_bytes.size()); }
    const std::vector<uint8_t> &bytes() const { return _bytes; }

    void push(uint32_t v) {
        raw({0x68});
        word(v);
    }
    void pushAt(uint32_t address) { // push dword [address]
        raw({0xff, 0x35});
        word(address);
    }
    void pushEax() { raw({0x50}); }
    void movEax(uint32_t v) {
        raw({0xb8});
        word(v);
    }
    void loadEax(uint32_t address) { // mov eax, [address]
        raw({0xa1});
        word(address);
    }
    void storeEax(uint32_t address) { // mov [address], eax
        raw({0xa3});
        word(address);
    }
    void loadEcx(uint32_t address) { // mov ecx, [address]
        raw({0x8b, 0x0d});
        word(address);
    }
    void storeEsp(uint32_t address) { // mov [address], esp
        raw({0x89, 0x25});
        word(address);
    }
    void movEcxEax() { raw({0x8b, 0xc8}); }
    void ecxFromEax() { raw({0x8b, 0x08}); }                                // mov ecx, [eax]: a pointer imported
    void eaxArg(uint8_t n) { raw({0x8b, 0x44, 0x24, uint8_t(4 + 4 * n)}); } // mov eax, [esp+4+4n]
    // A virtual method of the object in ECX: mov edx, [ecx]; call [edx+offset].
    void method(uint32_t offset) {
        raw({0x8b, 0x11, 0xff, 0x92});
        word(offset);
    }
    // A variadic one, `this` (in EAX) pushed: push eax; mov edx, [eax]; call [edx+offset].
    void variadic(uint32_t offset) {
        raw({0x50, 0x8b, 0x10, 0xff, 0x92});
        word(offset);
    }
    void call(uint32_t iat) { // call [iat]
        raw({0xff, 0x15});
        word(iat);
    }
    void dropArgs(uint8_t n) { raw({0x83, 0xc4, n}); } // add esp, n
    void fstp(uint32_t address) {                      // fstp dword [address]
        raw({0xd9, 0x1d});
        word(address);
    }
    void xorEax() { raw({0x31, 0xc0}); }
    // Unless the reason (DllMain's second argument) is DLL_PROCESS_ATTACH,
    // return 1 at once: cmp dword [esp+8], 1; je +8; mov eax, 1; ret 12.
    void onlyOnAttach() { raw({0x83, 0x7c, 0x24, 0x08, 0x01, 0x74, 0x08, 0xb8, 1, 0, 0, 0, 0xc2, 12, 0}); }
    void ret(uint16_t pop = 0) {
        if (pop)
            raw({0xc2, uint8_t(pop), uint8_t(pop >> 8)});
        else
            raw({0xc3});
    }

private:
    uint32_t _at;
    std::vector<uint8_t> _bytes;
    void raw(std::initializer_list<uint8_t> b) { _bytes.insert(_bytes.end(), b); }
    void word(uint32_t v) {
        for (int i = 0; i < 4; ++i)
            _bytes.push_back(uint8_t(v >> (8 * i)));
    }
};

// The game's objects in a process, and code run against them.
struct Machine {
    x86::Cpu cpu{64u << 20};
    x86::Win32Process process{cpu, "Legacy.exe"};
    FakeGame game{process};
    std::vector<FakeGame::Call> calls;
    uint32_t si = 0;   // where the interface's pointer is kept, as a mission's g_pSI
    uint32_t vars = 0; // room for the code's own variables

    Machine() {
        game.called = [this](const FakeGame::Call &c) { calls.push_back(c); };
        si = process.memory().alloc(4);
        cpu.write32(si, game.scriptInterface());
        vars = process.memory().alloc(0x40);
    }
    uint32_t text(const std::string &s) {
        const auto at = process.memory().alloc(uint32_t(s.size()) + 1);
        cpu.writeString(at, s, uint32_t(s.size()) + 1);
        return at;
    }
    // Runs the code `write` assembles, ESP noted before and after: whether
    // it came back where it was.
    Error run(const std::function<void(Code &)> &write, uint32_t &result, bool &balanced) {
        const uint32_t marks = process.memory().alloc(8);
        const uint32_t at = process.memory().alloc(0x200);
        Code c(at);
        c.storeEsp(marks);
        write(c);
        c.storeEsp(marks + 4);
        c.ret();
        std::memcpy(cpu.toWrite(at, uint32_t(c.bytes().size())), c.bytes().data(), c.bytes().size());
        const Error e = cpu.call(at, {}, result);
        balanced = cpu.read32(marks) == cpu.read32(marks + 4);
        return e;
    }
    uint32_t run(const std::function<void(Code &)> &write) {
        uint32_t result = 0;
        bool balanced = false;
        CHECK(!run(write, result, balanced));
        CHECK(balanced);
        CHECK(cpu.fpu.top == 0 && cpu.fpu.tags == 0xff);
        return result;
    }
};

// The table as Legacy.exe 1.0, 1.1 and 1.2 have it: how many bytes its
// slots pop, which return on the x87 stack, and the getters.
void testTable(const std::filesystem::path &) {
    std::map<int, int> pops;
    std::vector<int> unknown;
    std::vector<int> x87;
    std::vector<int> variadic;
    for (int slot = 0; slot < kScriptInterfaceSlots; ++slot) {
        const MethodAbi m = scriptInterfaceMethod(slot);
        ++pops[m.pops];
        if (m.pops < 0)
            unknown.push_back(4 * slot);
        if (m.x87)
            x87.push_back(4 * slot);
        if (m.variadic)
            variadic.push_back(4 * slot);
    }
    CHECK(pops == (std::map<int, int>{
                      {-1, 2}, {0, 66}, {4, 138}, {8, 126}, {12, 33}, {16, 29}, {20, 16}, {24, 5}, {28, 4}, {32, 1}}));
    CHECK(unknown == (std::vector<int>{0x2f0, 0x2fc}));
    CHECK(x87.size() == 25 && x87.front() == 0x094 && x87.back() == 0x5e8);
    CHECK(variadic == (std::vector<int>{0x334, 0x338}));
    CHECK(scriptInterfaceMethod(-1).pops == -1 && scriptInterfaceMethod(kScriptInterfaceSlots).pops == -1);
    // A few known by their code: a variable made by name, the extend's
    // first two, a position returned in a buffer.
    CHECK(scriptInterfaceMethod(0x000 / 4).pops == 4 && scriptInterfaceMethod(0x1d8 / 4).pops == 8);
    CHECK(scriptInterfaceMethod(0x530 / 4).pops == 4 && scriptInterfaceMethod(0x3b0 / 4).pops == 8);

    const std::vector<GameObjectGetter> &getters = gameObjectGetters();
    CHECK(getters.size() == 29);
    CHECK(getters.front().offset == 0x020 && getters.front().type == GameClass::kCharacter);
    CHECK(getters[1].name == "ALWAYS_EVALUATE" && getters[1].type == GameClass::kDirtyInt);
    CHECK(getters.back().offset == 0x090 && getters.back().name == "band_selected");
    for (size_t i = 0; i < getters.size(); ++i)
        CHECK(getters[i].offset == int(0x020 + 4 * i));

    CHECK(methodsOf(GameClass::kHotInt).size() == 9 && methodsOf(GameClass::kTimerInt).size() == 13);
    CHECK(methodsOf(GameClass::kHotFloat).back().x87 && !methodsOf(GameClass::kHotInt).back().x87);
    CHECK(methodsOf(GameClass::kTimerInt).back().x87 && methodsOf(GameClass::kIIIE)[1].pops == 12);
    CHECK(methodsOf(GameClass::kScriptInterface).empty());
    CHECK(std::string(className(GameClass::kIIIE)) == "IIIE");
}

// The fakes pop what the game's methods pop, so the caller's ESP comes
// back where it was, and return on the x87 stack what the game's do.
void testStack(const std::filesystem::path &) {
    Machine m;
    const uint32_t made = m.vars;
    const uint32_t got = m.vars + 4;
    const uint32_t real = m.vars + 8;

    // A hot_int by name, its value set and got.
    const uint32_t name = m.text("MY_INT");
    m.run([&](Code &c) {
        c.push(name);
        c.loadEcx(m.si);
        c.method(0x000);
        c.storeEax(made);
        c.push(7);
        c.movEcxEax();
        c.method(0x01c);
        c.loadEcx(made);
        c.method(0x020);
        c.storeEax(got);
    });
    const uint32_t variable = m.cpu.read32(made);
    CHECK(m.game.nameOf(variable) == "hot_int MY_INT");
    CHECK(m.cpu.read32(got) == 7);
    CHECK(m.calls.size() == 3 && m.calls[0].args == std::vector<uint32_t>{name} && m.calls[0].result == variable);
    CHECK(m.calls[1].self == variable && m.calls[1].type == GameClass::kHotInt && m.calls[1].offset == 0x01c);
    CHECK(m.game.counts().made.at(GameClass::kHotInt) == 1);

    // A dirty_int, dirty from the start; a hot_int not.
    m.run([&](Code &c) {
        c.push(name);
        c.loadEcx(m.si);
        c.method(0x008);
        c.movEcxEax();
        c.method(0x010);
        c.storeEax(got);
    });
    CHECK(m.cpu.read32(got) == 1);
    CHECK(m.calls[3].result && m.game.nameOf(m.calls[3].result) == "dirty_int MY_INT");
    m.run([&](Code &c) {
        c.loadEcx(made);
        c.method(0x010);
        c.storeEax(got);
    });
    CHECK(m.cpu.read32(got) == 0);

    // Floats on the x87 stack, taken off by the caller: a new hot_float's
    // -1.0, a game's one set to 2.5, a timer's time; an interface's x87
    // slot, 0.
    const auto x87 = [&](const std::function<void(Code &)> &write) {
        m.run([&](Code &c) {
            write(c);
            c.fstp(real);
        });
        CHECK(m.calls.back().x87);
        return asFloat(m.cpu.read32(real));
    };
    CHECK(x87([&](Code &c) {
              c.push(name);
              c.loadEcx(m.si);
              c.method(0x018);
              c.movEcxEax();
              c.method(0x020);
          }) == -1.0f);
    CHECK(x87([&](Code &c) {
              c.loadEcx(m.si);
              c.method(0x050);
              c.storeEax(made);
              c.push(bits(2.5f));
              c.movEcxEax();
              c.method(0x01c);
              c.loadEcx(made);
              c.method(0x020);
          }) == 2.5f);
    CHECK(m.game.nameOf(m.cpu.read32(made)) == "hot_float strength_team_1");
    CHECK(m.game.counts().taken.at(GameClass::kHotFloat) == 1);
    CHECK(x87([&](Code &c) {
              c.push(name);
              c.loadEcx(m.si);
              c.method(0x010);
              c.storeEax(made);
              c.push(bits(4.0f));
              c.movEcxEax();
              c.method(0x024);
              c.loadEcx(made);
              c.method(0x030);
          }) == 4.0f);
    CHECK(x87([&](Code &c) {
              c.loadEcx(m.si);
              c.method(0x094);
          }) == 0.0f);

    // The variadic ones, cdecl: the caller takes off `this`, the fixed
    // arguments and the rest; the text formatted as the game would.
    const uint32_t ships = m.text("%d ships at %s");
    const uint32_t where = m.text("Vulcan");
    m.run([&](Code &c) {
        c.push(where);
        c.push(42);
        c.push(ships);
        c.push(1);
        c.loadEax(m.si);
        c.variadic(0x334);
        c.dropArgs(20);
    });
    CHECK(m.calls.back().text == "42 ships at Vulcan");
    CHECK(m.calls.back().self == m.game.scriptInterface() && m.calls.back().args == (std::vector<uint32_t>{1, ships}));
    const uint32_t number = m.text("STL_TEXT_%02d");
    m.run([&](Code &c) {
        c.push(9);
        c.push(number);
        c.push(bits(3.0f));
        c.push(bits(2.0f));
        c.push(bits(1.0f));
        c.loadEax(m.si);
        c.variadic(0x338);
        c.dropArgs(24);
    });
    CHECK(m.calls.back().text == "STL_TEXT_09" && m.calls.back().args.size() == 4 &&
          m.calls.back().args[0] == bits(1.0f));

    // A Vector3 returned in the caller's buffer, which it pops with its
    // argument (ret 8).
    const uint32_t buffer = m.process.memory().alloc(12);
    for (uint32_t i = 0; i < 12; i += 4)
        m.cpu.write32(buffer + i, 0xffffffffu);
    CHECK(m.run([&](Code &c) {
        c.push(5);
        c.push(buffer);
        c.loadEcx(m.si);
        c.method(0x3b0);
    }) == buffer);
    CHECK(m.cpu.read32(buffer) == 0 && m.cpu.read32(buffer + 8) == 0);
    CHECK(m.game.counts().slots.count(0x3b0) && m.game.counts().calls == m.calls.size());
}

// The world, its rules' engine and scripts, as the rules' start-up and
// the actions use them, and the callbacks.
void testObjects(const std::filesystem::path &) {
    Machine m;
    const uint32_t world = m.vars;
    const uint32_t rule = m.vars + 4;
    const uint32_t script = m.vars + 8;
    const uint32_t variable = m.vars + 12;
    const uint32_t ruleName = m.text("MadeUpRule");
    const uint32_t scriptName = m.text("MadeUpScript");
    m.run([&](Code &c) {
        c.loadEcx(m.si);
        c.method(0x020);
        c.storeEax(world);
        c.movEcxEax();
        c.method(0x000);
        c.push(ruleName);
        c.push(0x1234);
        c.push(0x5678);
        c.movEcxEax();
        c.method(0x004);
        c.storeEax(rule);
        c.loadEcx(m.si);
        c.method(0x024);
        c.storeEax(variable);
        c.loadEax(rule);
        c.pushEax();
        c.loadEcx(variable);
        c.method(0x004);
        c.push(scriptName);
        c.loadEcx(world);
        c.method(0x004);
        c.storeEax(script);
        c.push(0x9abc);
        c.movEcxEax();
        c.method(0x000);
        c.push(0x4444);
        c.loadEcx(m.si);
        c.method(0x530);
    });
    const FakeGame &g = m.game;
    CHECK(g.nameOf(m.cpu.read32(world)) == "character WORLD");
    CHECK(g.nameOf(m.calls[1].result) == "IIIE of WORLD");
    CHECK(g.rules().size() == 1 && g.rules()[0].condition == 0x5678 && g.rules()[0].action == 0x1234 &&
          g.rules()[0].name == "MadeUpRule" && g.rules()[0].object == m.cpu.read32(rule));
    // Where the game keeps them, for its evaluator.
    CHECK(m.cpu.read32(m.cpu.read32(rule) + 0x10) == 0x5678 && m.cpu.read32(m.cpu.read32(rule) + 0x14) == 0x1234);
    CHECK(g.nameOf(m.cpu.read32(rule)) == "rule MadeUpRule");
    CHECK(g.counts().subscribed.at(GameClass::kDirtyInt) == 1 && g.counts().rules == 1);
    CHECK(g.nameOf(m.cpu.read32(script)) == "script MadeUpScript");
    CHECK(m.cpu.string(m.cpu.read32(script) + 4) == "MadeUpScript");
    CHECK(g.steps().size() == 1 && g.steps()[0].script == m.cpu.read32(script) && g.steps()[0].function == 0x9abc);
    CHECK(g.saveCallback() == 0x4444 && g.loadCallback() == 0 && g.counts().callbacks == 1);
    CHECK(g.counts().taken.at(GameClass::kCharacter) == 1 && g.counts().scripts == 1 && g.counts().steps == 1);
}

// A call refused by `allow` stops the run there, not answered; one whose
// pops aren't known stops it too, rather than guess.
void testStops(const std::filesystem::path &) {
    Machine m;
    m.game.allow = [](const FakeGame::Call &c) { return c.offset != 0x1d8; };
    uint32_t result = 0;
    bool balanced = false;
    Error e = m.run(
        [&](Code &c) {
            c.push(0);
            c.push(1);
            c.loadEcx(m.si);
            c.method(0x1d8);
        },
        result, balanced);
    CHECK(e && e.message.find("stopped by the host") != std::string::npos);
    CHECK(m.calls.empty() && m.game.counts().calls == 0);
    m.game.allow = nullptr;
    e = m.run(
        [&](Code &c) {
            c.loadEcx(m.si);
            c.method(0x2f0);
        },
        result, balanced);
    CHECK(e && e.message.find("+0x2f0: how many bytes it pops isn't known") != std::string::npos);
    CHECK(m.calls.empty());
    // Nor is a rule made whose condition takes a team, which isn't made up.
    e = m.run(
        [&](Code &c) {
            c.loadEcx(m.si);
            c.method(0x020);
            c.movEcxEax();
            c.method(0x000);
            c.push(0);
            c.push(0x1234);
            c.push(0x5678);
            c.movEcxEax();
            c.method(0x000);
        },
        result, balanced);
    CHECK(e && e.message.find("IIIE+0x000: not made up") != std::string::npos);
    CHECK(m.calls.size() == 2 && m.game.rules().empty());
}

/** What the made-up mission does differently. */
struct MadeUp {
    uint32_t answer = kScriptInterfaceVersion; // ScriptExtendInterface's
    bool extend = true;                        // the script exports it
    bool leak = false;                         // an action that leaves ESP and the x87 stack wrong
    bool initScript = false;                   // ScriptInit makes a script too
};

// A DLL's section: its code, then from kData its data.
class Dll {
public:
    explicit Dll(uint32_t base) : code(base + 0x1000), _base(base) {}
    Code code;
    uint32_t room(size_t n) {
        const uint32_t at = _base + 0x1000 + kData + uint32_t(_data.size());
        _data.resize(_data.size() + n);
        return at;
    }
    uint32_t text(const std::string &s) {
        const uint32_t at = room(s.size() + 1);
        std::copy(s.begin(), s.end(), _data.end() - std::ptrdiff_t(s.size() + 1));
        return at;
    }
    void exportHere(const std::string &name) { exportAt(name, code.here()); }
    void exportAt(const std::string &name, uint32_t address) { exports.emplace_back(name, address - _base); }
    void entryHere() { entry = code.here() - _base; }
    std::vector<uint8_t> section() const {
        std::vector<uint8_t> out = code.bytes();
        CHECK(out.size() <= kData);
        out.resize(kData);
        out.insert(out.end(), _data.begin(), _data.end());
        return out;
    }
    std::vector<std::pair<std::string, uint32_t>> exports;
    uint32_t entry = 0;

private:
    uint32_t _base;
    std::vector<uint8_t> _data;
};

using Slots = std::function<uint32_t(const std::string &function)>;

// The DLL `write` makes, given where its imports' slots are: built twice,
// the first time to find them, which the code's length doesn't move.
std::vector<uint8_t> assemble(uint32_t base, const std::string &name, const Imports &imports,
                              const std::function<void(Dll &, const Slots &)> &write) {
    const auto build = [&](const Slots &slots) {
        Dll dll(base);
        write(dll, slots);
        test::TestPe pe;
        pe.base = base;
        pe.entry = dll.entry;
        pe.imports = imports;
        pe.exportName = name;
        pe.exports = dll.exports;
        pe.code = dll.section();
        return test::buildPe(pe);
    };
    PeImage image;
    CHECK(!parsePe(build([](const std::string &) { return 0u; }), image));
    std::map<std::string, uint32_t> slots;
    for (const PeImage::ImportedDll &d : image.imports)
        for (const PeImage::Import &f : d.functions)
            slots[f.name] = base + f.iatRva;
    return build([&slots](const std::string &f) { return slots.at(f); });
}

void put(const std::filesystem::path &file, const std::vector<uint8_t> &bytes) {
    std::filesystem::create_directories(file.parent_path());
    CHECK(writeFile(file, bytes));
}

// A mission as the game's are built: the script keeps the interface and
// its variables, which the rules import; the rules' start-up adds two
// rules and subscribes them to three variables.
void writeMission(const std::filesystem::path &game, const std::string &name, const MadeUp &made = {}) {
    const std::string scriptFile = name + "S.dsl";
    const std::string kWorld = "?p_WORLD@@3PAVcharacter@@A";
    const std::string kAlways = "?p_ALWAYS_EVALUATE@@3PAVdirty_int@@A";
    const std::string kInt = "?MY_INT@@3PAVhot_int@@A";
    put(game / "missions" / scriptFile,
        assemble(kScriptBase, scriptFile, {{"KERNEL32.dll", {{"TlsAlloc"}}}}, [&](Dll &d, const Slots &slots) {
            const uint32_t si = d.room(4);
            const uint32_t world = d.room(4);
            const uint32_t always = d.room(4);
            const uint32_t myInt = d.room(4);
            d.exportAt("?g_pSI@@3PAVScriptInterface@@A", si);
            d.exportAt(kWorld, world);
            d.exportAt(kAlways, always);
            d.exportAt(kInt, myInt);
            Code &c = d.code;

            // The C runtime's start-up asks for thread-local storage.
            d.entryHere();
            c.call(slots("TlsAlloc"));
            c.movEax(1);
            c.ret(12);

            const uint32_t save = c.here(); // writes one value: +0x564(stream, 7)
            c.push(7);
            c.eaxArg(1); // the stream, past the 7 and the return address
            c.pushEax();
            c.loadEcx(si);
            c.method(0x564);
            c.ret();

            const uint32_t step = c.here();
            c.movEax(1);
            c.ret();

            if (made.extend)
                d.exportHere("ScriptExtendInterface");
            c.eaxArg(0);
            c.storeEax(si);
            c.push(save);
            c.loadEcx(si);
            c.method(0x530);
            c.loadEcx(si);
            c.method(0x020);
            c.storeEax(world);
            c.loadEcx(si);
            c.method(0x024);
            c.storeEax(always);
            c.push(d.text("MY_INT"));
            c.loadEcx(si);
            c.method(0x000);
            c.storeEax(myInt);
            c.movEax(made.answer);
            c.ret();

            d.exportHere("ScriptInit");
            c.push(0);
            c.push(1);
            c.loadEcx(si);
            c.method(0x1d8);
            c.push(d.text("ship"));
            c.loadEcx(si);
            c.method(0x344);
            if (made.initScript) {
                c.push(d.text("InitScript"));
                c.loadEcx(world);
                c.method(0x004);
            }
            c.ret();

            d.exportHere("?Go@@YAXXZ"); // makes a script of one step
            c.push(d.text("GoScript"));
            c.loadEcx(world);
            c.method(0x004);
            c.push(step);
            c.movEcxEax();
            c.method(0x000);
            c.ret();

            if (made.leak) {
                d.exportHere("?Leak@@YAXXZ");
                c.loadEcx(si);
                c.method(0x094);
                c.ret(4);
            }
        }));

    put(game / "missions" / (name + "R.drl"),
        assemble(kRulesBase, name + "R.drl", {{scriptFile, {{kWorld}, {kAlways}, {kInt}}}},
                 [&](Dll &d, const Slots &slots) {
                     Code &c = d.code;
                     const uint32_t first = d.room(4);
                     const uint32_t second = d.room(4);

                     const uint32_t whenSet = c.here(); // MY_INT's value
                     c.loadEax(slots(kInt));
                     c.ecxFromEax();
                     c.method(0x020);
                     c.ret();
                     const uint32_t never = c.here();
                     c.xorEax();
                     c.ret();
                     const uint32_t action = c.here();
                     c.ret();

                     d.entryHere();
                     c.onlyOnAttach();
                     const auto add = [&](uint32_t condition, const std::string &ruleName, uint32_t kept) {
                         c.loadEax(slots(kWorld));
                         c.ecxFromEax();
                         c.method(0x000);
                         c.push(d.text(ruleName));
                         c.push(action);
                         c.push(condition);
                         c.movEcxEax();
                         c.method(0x004);
                         c.storeEax(kept);
                     };
                     const auto subscribe = [&](uint32_t kept, const std::string &variable) {
                         c.loadEax(kept);
                         c.pushEax();
                         c.loadEax(slots(variable));
                         c.ecxFromEax();
                         c.method(0x004);
                     };
                     add(whenSet, "WhenSetRule", first);
                     add(never, "NeverRule", second);
                     subscribe(first, kInt);
                     subscribe(first, kAlways);
                     subscribe(second, kInt);
                     c.movEax(1);
                     c.ret(12);
                 }));
}

bool has(const std::vector<std::string> &lines, const std::string &part) {
    return std::any_of(lines.begin(), lines.end(),
                       [&](const std::string &line) { return line.find(part) != std::string::npos; });
}

const MissionReport::Stage *stage(const MissionReport &r, const std::string &name) {
    for (const MissionReport::Stage &s : r.stages)
        if (s.name == name)
            return &s;
    return nullptr;
}

// The probe as the game loads a mission: the handshake, the rules
// registering, and ScriptInit stopped at its first call into the game.
void testMission(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeMission(game, "Made");
    std::vector<std::string> logged;
    MissionOptions options;
    options.log = [&](const std::string &stageName, const std::string &call) {
        logged.push_back(stageName + ": " + call);
    };
    const MissionReport r = probeMission(game, "Made", options);
    CHECK(r.failure.empty() && r.ok());
    CHECK(r.release == "an unknown release");
    CHECK(r.missing.empty()); // TlsAlloc stood in for
    CHECK(r.script.file == "missions/MadeS.dsl" && r.script.base == kScriptBase);
    CHECK(r.rules.file == "missions/MadeR.drl" && r.rules.base == kRulesBase);
    CHECK(r.hasExtend && r.handshake == 0x54);

    const FakeGame::Counts &c = r.loaded;
    CHECK(c.made == (std::map<GameClass, int>{{GameClass::kHotInt, 1}}));
    CHECK(c.taken == (std::map<GameClass, int>{{GameClass::kCharacter, 1}, {GameClass::kDirtyInt, 1}}));
    CHECK(c.callbacks == 1 && c.rules == 2);
    CHECK(c.subscribed == (std::map<GameClass, int>{{GameClass::kDirtyInt, 1}, {GameClass::kHotInt, 2}}));

    CHECK(r.initRun && r.initStopped && !r.initReturned && r.initCalls == 0);
    CHECK(r.initStopAt == "ScriptInterface +0x1d8(1, 0), from MadeS.dsl 0x100010a5");
    const MissionReport::Stage *extend = stage(r, "extend");
    const MissionReport::Stage *rules = stage(r, "rules");
    const MissionReport::Stage *init = stage(r, "init");
    CHECK(extend && extend->count == 4 && rules && rules->count == 7 && init && init->count == 1);
    CHECK(extend && extend->calls[0] == "ScriptInterface +0x530(MadeS.dsl 0x1000100e) = 1, from MadeS.dsl 0x10001049");
    CHECK(extend &&
          extend->calls[3] == "ScriptInterface +0x000(\"MY_INT\") = hot_int MY_INT, from MadeS.dsl 0x10001082");
    CHECK(rules && has(rules->calls, "IIIE of WORLD +0x004(MadeR.drl 0x10101000, MadeR.drl 0x10101013, "
                                     "\"WhenSetRule\") = rule WhenSetRule, from MadeR.drl"));
    CHECK(rules && has(rules->calls, "dirty_int ALWAYS_EVALUATE +0x004(rule WhenSetRule) = 0"));
    CHECK(logged.size() == 12 && logged[0].rfind("extend: ScriptInterface +0x530(", 0) == 0);
    CHECK(logged.back() == "init: " + r.initStopAt + " (stopped here)");

    const std::string line = summary(r);
    CHECK(line == "Made: handshake 0x54, made 1 (hot_int 1), game objects 2 (character 1, dirty_int 1), callbacks 1, "
                  "rules 2, subscriptions 3 (dirty_int 1, hot_int 2), ScriptInit stopped at its first call: " +
                      r.initStopAt);
    const std::string text = describe(r, 1);
    CHECK(text.find("the interface as Legacy.exe 1.0, 1.1 and 1.2 have it") != std::string::npos);
    CHECK(text.find("ScriptInit, stopped at its first call into the game: 1 call, ") != std::string::npos);
    CHECK(text.find("the rules' start-up: 7 calls, ") != std::string::npos);
    CHECK(text.find("  and 6 more\n") != std::string::npos);
    CHECK(text.size() > line.size() && text.compare(text.size() - line.size() - 1, line.size(), line) == 0);

    // ScriptInit answered once, then to its end.
    options.log = nullptr;
    options.initCalls = 1;
    MissionReport once = probeMission(game, "Made", options);
    CHECK(once.ok() && once.initStopped && once.initCalls == 1);
    CHECK(once.initStopAt.rfind("ScriptInterface +0x344(\"ship\"), from MadeS.dsl", 0) == 0);
    CHECK(summary(once).find("ScriptInit stopped after 1 call, at ScriptInterface +0x344") != std::string::npos);
    options.initCalls = -1;
    MissionReport all = probeMission(game, "Made", options);
    CHECK(all.ok() && all.initReturned && !all.initStopped && all.initCalls == 2);
    CHECK(summary(all).find("ScriptInit returned after 2 calls, the first ScriptInterface +0x1d8(1, 0)") !=
          std::string::npos);
}

// Each condition, action and step called once, the save callback, and
// the DLLs unloaded; an action that leaves the stack wrong is caught.
void testTrial(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeMission(game, "Made");
    MissionOptions options;
    options.initCalls = -1;
    options.trial = true;
    options.unload = true;
    const MissionReport r = probeMission(game, "Made", options);
    CHECK(r.ok() && r.unbalanced.empty());
    const MissionReport::Trial &t = r.trial;
    CHECK(t.run && t.conditions == 2 && t.conditionsTrue == 1 && t.actions == 1);
    CHECK(t.actionScripts == 1 && t.actionSteps == 1 && t.steps == 1 && t.stepScripts == 0 && t.failed == 0);
    CHECK(t.saveStreamCalls == 1 && t.loadStreamCalls == -1);
    CHECK(r.unloaded && r.end.scripts == 1 && r.end.steps == 1 && r.end.streamCalls == 1);
    CHECK(summary(r).find(", trial: conditions 2 (1 true), actions 1, which made 1 script and 1 step, steps run "
                          "1, which made 0 scripts and 0 steps, saved in 1 call, interface slots called 7, "
                          "unloaded: rules 0, subscriptions 0, variables 0, callbacks 0") != std::string::npos);
    // The true condition: MY_INT as it was made, -1.
    const MissionReport::Stage *trial = stage(r, "trial");
    CHECK(trial && has(trial->calls, "hot_int MY_INT +0x020() = -1, from MadeR.drl 0x1010100f"));
    CHECK(trial && has(trial->calls, "script GoScript +0x000(MadeS.dsl 0x10001027) = 0, from MadeS.dsl"));

    // What ScriptInit makes isn't counted as the actions'.
    MadeUp init;
    init.initScript = true;
    writeMission(game, "Init", init);
    const MissionReport early = probeMission(game, "Init", options);
    CHECK(early.ok() && early.end.scripts == 2 && early.trial.actionScripts == 1 && early.trial.stepScripts == 0);

    writeMission(game, "Leaky", {kScriptInterfaceVersion, true, true});
    const MissionReport leaky = probeMission(game, "Leaky", options);
    CHECK(!leaky.ok() && leaky.failure.empty() && leaky.trial.actions == 2);
    CHECK(leaky.unbalanced == (std::vector<std::string>{"action Leak: ESP moved by 4 bytes",
                                                        "action Leak: the x87 stack left with 1 register in use, "
                                                        "its top 7"}));
    CHECK(summary(leaky).find(", unbalanced 2") != std::string::npos);
}

// What the game wouldn't run, and what isn't there.
void testFailures(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeMission(game, "Wrong", {0x53});
    const MissionReport wrong = probeMission(game, "Wrong", {});
    CHECK(!wrong.ok() && wrong.hasExtend && wrong.handshake == 0x53);
    CHECK(wrong.failure == "ScriptExtendInterface answered 0x53, not 0x54: the game refuses the mission");
    CHECK(wrong.rules.file.empty() && wrong.loaded.rules == 0);
    CHECK(summary(wrong).rfind("Wrong: handshake 0x53, made 1", 0) == 0);

    // Without ScriptExtendInterface the game goes on, but p_WORLD isn't
    // set, and the rules' start-up reads through it.
    writeMission(game, "Old", {kScriptInterfaceVersion, false});
    const MissionReport old = probeMission(game, "Old", {});
    CHECK(!old.ok() && !old.hasExtend && !old.failure.empty());
    CHECK(old.failure.rfind("OldR.drl's start-up failed: ", 0) == 0);
    CHECK(summary(old).rfind("Old: no handshake, made 0, game objects 0, callbacks 0, rules 0", 0) == 0);

    const MissionReport none = probeMission(game, "Absent", {});
    CHECK(!none.ok() && none.failure.rfind("No missions/AbsentS.dsl in ", 0) == 0);
    CHECK(summary(none).rfind("Absent: not run: No missions/AbsentS.dsl", 0) == 0);
    put(game / "missions" / "HalfS.dsl", {'M', 'Z'});
    CHECK(probeMission(game, "Half", {}).failure.rfind("missions/HalfS.dsl: ", 0) == 0);

    // A pair each: Windows' order, a script without its rules left out.
    std::vector<std::string> names;
    CHECK(!missionNames(game, names));
    CHECK(names == (std::vector<std::string>{"Old", "Wrong"}));
    writeMission(game, "able");
    CHECK(!missionNames(game, names) && names == (std::vector<std::string>{"able", "Old", "Wrong"}));
    CHECK(missionNames(tmp / "nowhere", names) && names.empty());

    MissionReport ok = probeMission(game, "able", {});
    std::vector<MissionReport> reports;
    reports.push_back(ok);
    reports.push_back(wrong);
    CHECK(totals(reports) == "2 missions: handshake 0x54 in 1, made 2 (hot_int 2), game objects 4, callbacks 2, "
                             "rules 2, subscriptions 3 (dirty_int 1, hot_int 2), interface slots called 4, 1 of 2 "
                             "without a fault");
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.unit.missions", {
                                                                      {"the interface's table", testTable},
                                                                      {"the fakes' stack", testStack},
                                                                      {"the game's objects", testObjects},
                                                                      {"stopping a run", testStops},
                                                                      {"a mission", testMission},
                                                                      {"the trial", testTrial},
                                                                      {"failures", testFailures},
                                                                  });
