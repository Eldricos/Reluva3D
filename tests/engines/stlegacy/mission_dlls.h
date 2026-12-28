// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Missions' DLLs made up for Star Trek: Legacy's tests, in machine code
// assembled by hand: a script and rules built as the game's are, the
// instructions their compiler calls the game with.

#include "common/pe.h"
#include "common/stream.h"
#include "engines/stlegacy/missions/script_interface.h"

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
#include <utility>
#include <vector>

namespace reluva::stlegacy::testing {

using Imports = std::vector<std::pair<std::string, std::vector<test::PeImport>>>;

inline constexpr uint32_t kScriptBase = 0x10000000;
// Not the script's: these DLLs have no relocations to be moved with.
inline constexpr uint32_t kRulesBase = 0x10100000;
inline constexpr uint32_t kData = 0x800; // where a DLL's data starts in its section, after its code

inline uint32_t bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

inline float asFloat(uint32_t v) {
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

/** What the made-up mission does differently. */
struct MadeUp {
    uint32_t answer = kScriptInterfaceVersion; // ScriptExtendInterface's
    bool extend = true;                        // the script exports it
    bool leak = false;                         // an action that leaves ESP and the x87 stack wrong
    bool initScript = false;                   // ScriptInit makes a script too
    bool ruleGoes = false;                     // the rules' action calls the script's Go
    std::string find = "ship";                 // the label ScriptInit looks for (+0x344)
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
inline std::vector<uint8_t> assemble(uint32_t base, const std::string &name, const Imports &imports,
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

inline void put(const std::filesystem::path &file, const std::vector<uint8_t> &bytes) {
    std::filesystem::create_directories(file.parent_path());
    CHECK(writeFile(file, bytes));
}

// A mission as the game's are built: the script keeps the interface and
// its variables, which the rules import; the rules' start-up adds two
// rules and subscribes them to three variables.
inline void writeMission(const std::filesystem::path &game, const std::string &name, const MadeUp &made = {}) {
    const std::string scriptFile = name + "S.dsl";
    const std::string kWorld = "?p_WORLD@@3PAVcharacter@@A";
    const std::string kAlways = "?p_ALWAYS_EVALUATE@@3PAVdirty_int@@A";
    const std::string kInt = "?MY_INT@@3PAVhot_int@@A";
    const std::string kGo = "?Go@@YAXXZ";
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
            c.push(d.text(made.find));
            c.loadEcx(si);
            c.method(0x344);
            if (made.initScript) {
                c.push(d.text("InitScript"));
                c.loadEcx(world);
                c.method(0x004);
            }
            c.ret();

            d.exportHere(kGo); // makes a script of one step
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
        assemble(kRulesBase, name + "R.drl",
                 {{scriptFile, made.ruleGoes ? std::vector<test::PeImport>{{kWorld}, {kAlways}, {kInt}, {kGo}}
                                             : std::vector<test::PeImport>{{kWorld}, {kAlways}, {kInt}}}},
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
                     if (made.ruleGoes)
                         c.call(slots(kGo));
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

} // namespace reluva::stlegacy::testing
