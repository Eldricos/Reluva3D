// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/storm3d/play/mission_scripts.h"

#include "common/text.h"

#include "common/pe.h"

#include <algorithm>
#include <cmath>
#include <bit>
#include <cctype>
#include <cstring>
#include <string_view>

namespace reluva::storm3d {

namespace {

constexpr uint32_t kMemory = 64u << 20;

// Reads Visual C++'s decorated names, as Microsoft's documentation and
// the names themselves show them, as far as the stack's needs go: how many
// bytes a type takes as an argument.
class Decoration {
public:
    explicit Decoration(const std::string &s) : _s(s) {}
    bool done() const { return _at >= _s.size(); }
    char peek() const { return done() ? '\0' : _s[_at]; }
    char next() { return done() ? '\0' : _s[_at++]; }
    bool failed() const { return _failed; }

    // A name's fragments, each ending in '@' or a back reference's digit,
    // the whole ending in '@'.
    std::string qualified() {
        std::vector<std::string> parts;
        while (!done() && peek() != '@') {
            if (std::isdigit(static_cast<unsigned char>(peek()))) {
                next();
                parts.emplace_back("?");
                continue;
            }
            std::string part;
            while (!done() && peek() != '@')
                part += next();
            next();
            parts.push_back(part);
        }
        next();
        std::string out;
        for (auto it = parts.rbegin(); it != parts.rend(); ++it)
            out += (out.empty() ? "" : "::") + *it;
        return out;
    }

    // A type's bytes as an argument.
    uint32_t type() {
        const size_t start = _at;
        uint32_t size = 4;
        switch (const char c = next()) {
        case 'C':
        case 'D':
        case 'E':
        case 'F':
        case 'G':
        case 'H':
        case 'I':
        case 'J':
        case 'K':
        case 'M':
            break;
        case 'N':
        case 'O':
            size = 8;
            break;
        case 'X':
            size = 0;
            break;
        case '_':
            size = (next() == 'N') ? 4 : 8;
            break;
        case 'P':
        case 'Q':
        case 'R':
        case 'S':
        case 'A':
        case 'B':
            if (peek() == '6') {
                next();
                next(); // its calling convention
                type();
                parameters();
            } else {
                next(); // const, volatile
                type();
            }
            break;
        case 'V':
        case 'U':
        case 'T':
            // The game's point, passed whole: three floats.
            if (std::string_view(_s).substr(_at).starts_with("Vector3@@"))
                size = 12;
            qualified();
            break;
        case 'W':
            next(); // the enum's underlying size
            qualified();
            break;
        default:
            if (std::isdigit(static_cast<unsigned char>(c))) {
                const size_t n = size_t(c - '0');
                size = n < _remembered.size() ? _remembered[n] : 4;
                return size;
            }
            _failed = true;
            return 0;
        }
        // Types longer than a letter can be referred to again by number.
        if (_at - start > 1 && _remembered.size() < 10) {
            _remembered.push_back(size);
            _rememberedKinds.push_back(kindAt(start));
        }
        return size;
    }

    // What the next type is: a float, a bool, a string, else a word; a
    // back reference, what the type it repeats is ("PADM0H": a string, a
    // float, a string again, an integer).
    char kind() const {
        if (std::isdigit(static_cast<unsigned char>(peek()))) {
            const size_t n = size_t(peek() - '0');
            return n < _rememberedKinds.size() ? _rememberedKinds[n] : 'i';
        }
        return kindAt(_at);
    }
    char kindAt(size_t at) const {
        const std::string_view rest = std::string_view(_s).substr(at);
        if (rest.starts_with("M"))
            return 'f';
        if (rest.starts_with("_N"))
            return 'b';
        if (rest.starts_with("PAD") || rest.starts_with("PBD"))
            return 's';
        if (rest.starts_with("VVector3@@"))
            return 'v';
        return 'i';
    }

    // A function's parameters, to their 'Z': their bytes in all.
    // With `kinds`, each one's kind as Signature::kinds has it.
    uint32_t parameters(std::string *kinds = nullptr) {
        uint32_t bytes = 0;
        if (peek() == 'X') {
            next();
            next();
            return 0;
        }
        while (!done() && !_failed && peek() != '@' && peek() != 'Z') {
            if (kinds)
                *kinds += kind();
            bytes += type();
        }
        if (peek() == '@')
            next();
        next();
        return bytes;
    }

private:
    const std::string &_s;
    size_t _at = 0;
    bool _failed = false;
    std::vector<uint32_t> _remembered;
    std::vector<char> _rememberedKinds;
};

} // namespace

std::optional<MissionScripts::Signature> MissionScripts::signatureOf(const std::string &decorated) {
    if (decorated.size() < 4 || decorated[0] != '?')
        return std::nullopt;
    Signature sig;
    Decoration d(decorated);
    d.next();
    // Constructors, destructors and operators: "??0" and the like, then the class.
    std::string special;
    if (d.peek() == '?') {
        d.next();
        const char op = d.next();
        special = op == '0'   ? "constructor"
                  : op == '1' ? "destructor"
                  : op == '4' ? "operator="
                  : op == 'B' ? "operator int"
                              : std::string("operator") + op;
    }
    const std::string scope = d.qualified();
    sig.name = special.empty() ? scope : scope + "::" + special;
    const char kind = d.next();
    if (kind == '3') {
        sig.data = true;
        return sig;
    }
    const bool constructs = special == "constructor" || special == "destructor";
    if (kind == 'Y') {
        if (d.next() != 'A')
            return std::nullopt; // only __cdecl is used
    } else {
        // A member: its access, the object's const-ness, __thiscall.
        sig.member = true;
        d.next();
        if (d.next() != 'E')
            return std::nullopt;
    }
    if (constructs && d.peek() == '@') {
        d.next();
    } else {
        // A class returned by value ("?AVVector3@@") comes back in a place
        // the caller passes first, ahead of the arguments.
        bool byValue = false;
        if (d.peek() == '?') {
            d.next();
            d.next();
            byValue = true;
        }
        const char ret = d.peek();
        d.type();
        sig.returnsFloat = !byValue && (ret == 'M' || ret == 'N');
        if (byValue) {
            sig.kinds = "i";
            sig.argBytes = 4;
        }
    }
    std::string kinds;
    sig.argBytes += d.parameters(&kinds);
    sig.kinds += kinds;
    if (d.failed())
        return std::nullopt;
    return sig;
}

std::array<float, 3> MissionScripts::Arguments::point(int n) const {
    const int at = slot(n);
    return {std::bit_cast<float>(cpu.arg(at)), std::bit_cast<float>(cpu.arg(at + 1)),
            std::bit_cast<float>(cpu.arg(at + 2))};
}

float MissionScripts::Arguments::real(int n) const {
    return std::bit_cast<float>(word(n));
}

std::string MissionScripts::Arguments::text(int n) const {
    const uint32_t at = word(n);
    return at ? cpu.string(at) : std::string();
}

MissionScripts::MissionScripts() = default;
MissionScripts::~MissionScripts() = default;

Error MissionScripts::load(const std::string &mission, const std::vector<uint8_t> &script,
                           const std::vector<uint8_t> &rules) {
    _cpu = std::make_unique<x86::Cpu>(kMemory);
    _process = std::make_unique<x86::Win32Process>(*_cpu, "Armada.exe");
    _process->output = [this](const std::string &s) {
        if (trace)
            trace("output: " + s);
    };
    _scratch = _process->memory().alloc(16);
    // Their own C runtime keeps its per-thread data in thread-local
    // storage; they run on one thread, so slots of a table here do.
    _process->provideStdcall("KERNEL32.dll", "TlsAlloc", 0, [this](x86::Cpu &) {
        _tls.push_back(0);
        return uint32_t(_tls.size() - 1);
    });
    _process->provideStdcall("KERNEL32.dll", "TlsFree", 1, [](x86::Cpu &) { return 1u; });
    _process->provideStdcall("KERNEL32.dll", "TlsGetValue", 1,
                             [this](x86::Cpu &c) { return c.arg(0) < _tls.size() ? _tls[c.arg(0)] : 0u; });
    _process->provideStdcall("KERNEL32.dll", "TlsSetValue", 2, [this](x86::Cpu &c) {
        if (c.arg(0) >= _tls.size())
            return 0u;
        _tls[c.arg(0)] = c.arg(1);
        return 1u;
    });
    // A debug build's C runtime checks the heap and breaks into a debugger.
    _process->provideStdcall("KERNEL32.dll", "HeapValidate", 3, [](x86::Cpu &) { return 1u; });
    _process->provideStdcall("KERNEL32.dll", "DebugBreak", 0, [](x86::Cpu &) { return 0u; });
    for (const char *name : {"TlsAlloc", "TlsFree", "TlsGetValue", "TlsSetValue", "HeapValidate", "DebugBreak"})
        _cpu->setWritesTracked(std::string("KERNEL32.dll!") + name);
    provideImports(script);
    provideImports(rules);
    // A DLL the script imports from (Romulan 1's AI script, from AI/),
    // loaded and started before it, as Windows' loader would.
    if (Error e = loadImportsOf(script))
        return e;
    const x86::Win32Process::Module *s = nullptr;
    const x86::Win32Process::Module *r = nullptr;
    if (Error e = _process->load(mission + "S.dsl", script, s))
        return e;
    _script = s;
    if (Error e = _process->attach(*s))
        return Error::fail(mission + "S.dsl: " + e.message);
    if (Error e = _process->load(mission + "R.drl", rules, r))
        return e;
    if (Error e = _process->attach(*r))
        return Error::fail(mission + "R.drl: " + e.message);
    return Error::success();
}

Error MissionScripts::loadImportsOf(const std::vector<uint8_t> &file) {
    PeImage pe;
    if (parsePe(file, pe))
        return Error::success();
    for (const PeImage::ImportedDll &dll : pe.imports) {
        const std::string &name = dll.name;
        if (text::hasSuffixIgnoreCase(name, ".dsl") || text::hasSuffixIgnoreCase(name, ".drl")) {
            uint32_t id = 0;
            if (Error e = loadModule(name, id))
                return e;
        }
    }
    return Error::success();
}

Error MissionScripts::loadModule(const std::string &name, uint32_t &id) {
    for (size_t i = 0; i < _loadedNames.size(); ++i)
        if (text::equalsIgnoreCase(_loadedNames[i], name)) {
            id = uint32_t(i);
            return Error::success();
        }
    std::vector<uint8_t> file;
    if (!readFile || (readFile("missions/" + name, file) && readFile("AI/" + name, file)))
        return Error::fail(name + " isn't in missions/ or AI/");
    provideImports(file);
    if (Error e = loadImportsOf(file))
        return e;
    const x86::Win32Process::Module *m = nullptr;
    if (Error e = _process->load(name, file, m))
        return e;
    // Known by its id before it's started: its start-up may load another
    // that imports from it (Klingon_Medium_Script.dsl's rules).
    id = uint32_t(_loadedNames.size());
    _loadedNames.push_back(name);
    if (Error e = _process->attach(*m))
        return Error::fail(name + ": " + e.message);
    return Error::success();
}

uint32_t MissionScripts::characterOf(int team) {
    auto it = _teams.find(team);
    if (it != _teams.end())
        return it->second;
    const uint32_t at = _process->memory().alloc(0xa0);
    _teams[team] = at;
    return at;
}

std::optional<int> MissionScripts::teamOf(uint32_t character) const {
    for (const auto &[team, at] : _teams)
        if (at == character)
            return team;
    return std::nullopt;
}

void MissionScripts::provideImports(const std::vector<uint8_t> &file) {
    PeImage pe;
    if (parsePe(file, pe))
        return;
    for (const PeImage::ImportedDll &dll : pe.imports) {
        if (dll.name != "Armada.exe")
            continue;
        for (const PeImage::Import &fn : dll.functions) {
            if (_process->provides(dll.name, fn.name))
                continue;
            const std::optional<Signature> sig = signatureOf(fn.name);
            if (!sig) {
                _unknown.push_back(fn.name);
                continue;
            }
            if (sig->data) {
                // The exe's variables: room for each, as big as the largest
                // of the engine's objects *(guessed)*.
                const uint32_t at = _process->memory().alloc(0x100);
                _data[fn.name] = at;
                _process->provideData(dll.name, fn.name, at);
                // isCineractiveDone and the like, set by the program each
                // frame; ALWAYS_EVALUATE, never clean, so its rules are tested
                // every pass (0x404ed0) *(from the code)*.
                if (fn.name.find("@@3Vhot_int@@") != std::string::npos) {
                    _hots[at] = {HotKind::kInt, 0};
                } else if (fn.name.find("@@3Vhot_float@@") != std::string::npos) {
                    _hots[at] = {HotKind::kFloat, std::bit_cast<int32_t>(-1.0f)};
                } else if (fn.name.find("@@3Vdirty_int@@") != std::string::npos) {
                    _hots[at] = {HotKind::kAlways, -1, 0, true};
                    _dirty.push_front(at);
                } else if (sig->name == "WORLD") {
                    _world = at;
                }
                continue;
            }
            _process->provide(dll.name, fn.name, [this, name = fn.name, sig = *sig](x86::Cpu &cpu) {
                const uint32_t result = callGame(name, sig, cpu);
                if (sig.returnsFloat)
                    cpu.fpuPush(double(std::bit_cast<float>(result)));
                else
                    cpu.reg[x86::Cpu::EAX] = result;
                return sig.member ? sig.argBytes : 0u;
            });
            // They write the scripts' memory only through the processor's
            // writes, so its compiled code needn't be checked after each.
            _cpu->setWritesTracked(dll.name + "!" + fn.name);
        }
    }
}

uint32_t MissionScripts::callGame(const std::string &decorated, const Signature &sig, x86::Cpu &cpu) {
    const Arguments args{cpu, sig.member ? cpu.reg[x86::Cpu::ECX] : 0, sig.kinds, _scratch};
    if (std::optional<uint32_t> own = engine(decorated, sig, args))
        return *own;
    std::optional<uint32_t> result;
    if (game)
        result = game(sig.name, args);
    // The game's clock, if the game doesn't give its own.
    if (!result && sig.name == "GetTime")
        result = std::bit_cast<uint32_t>(_clock);
    if (trace) {
        std::string line = sig.name + "(";
        for (size_t i = 0; i < sig.kinds.size(); ++i) {
            line += i ? ", " : "";
            const int n = int(i);
            switch (sig.kinds[i]) {
            case 'f':
                line += std::to_string(args.real(n));
                break;
            case 'b':
                line += args.flag(n) ? "true" : "false";
                break;
            case 's':
                line += '"' + args.text(n) + '"';
                break;
            case 'v': {
                const std::array<float, 3> p = args.point(n);
                line += "(" + std::to_string(p[0]) + ", " + std::to_string(p[1]) + ", " + std::to_string(p[2]) + ")";
                break;
            }
            default:
                line += std::to_string(args.integer(n));
            }
        }
        line += ")";
        if (!result)
            line += " [not known]";
        trace(line);
    }
    return result.value_or(0);
}

std::optional<uint32_t> MissionScripts::engine(const std::string &decorated, const Signature &sig,
                                               const Arguments &args) {
    const std::string &name = sig.name;
    const uint32_t self = args.self;
    x86::Arena &memory = _process->memory();
    if (name == "hot_int::constructor" || name == "dirty_int::constructor") {
        const bool always = name == "dirty_int::constructor";
        _hots[self] = {always ? HotKind::kAlways : HotKind::kInt, -1, 0, always};
        if (always)
            _dirty.push_front(self);
        mirror(self);
        return self;
    }
    if (name == "hot_float::constructor") {
        // From -1, or a copy's value and mark, off the dirty list (0x405110,
        // 0x405000).
        auto from = args.kinds.empty() || args.kinds == "s" ? _hots.end() : _hots.find(args.word(0));
        Hot h{HotKind::kFloat, std::bit_cast<int32_t>(-1.0f)};
        if (from != _hots.end()) {
            h.value = from->second.value;
            h.dirty = from->second.dirty;
        }
        _hots[self] = h;
        mirror(self);
        return self;
    }
    if (name == "timer_int::constructor") {
        _hots[self] = {HotKind::kTimer, 0};
        mirror(self);
        return self;
    }
    if (name == "hot_int::destructor" || name == "timer_int::destructor" || name == "dirty_int::destructor" ||
        name == "hot_float::destructor") {
        _dirty.remove(self);
        _timers.remove(self);
        _hots.erase(self);
        return 0u;
    }
    auto hot = _hots.find(self);
    if (name == "hot_int::operator=" || name == "hot_int::set") {
        set(self, args.integer(0));
        return 0u;
    }
    if (name == "hot_float::set" || (name == "hot_float::operator=" && args.kinds == "f")) {
        setReal(self, args.real(0));
        return 0u;
    }
    if (name == "hot_float::operator=") {
        // A copy: the value and the mark, the dirty list untouched (0x405040).
        auto from = _hots.find(args.word(0));
        if (hot != _hots.end() && from != _hots.end()) {
            hot->second.value = from->second.value;
            hot->second.dirty = from->second.dirty;
            mirror(self);
        }
        return self;
    }
    if (name == "hot_float::operator float")
        return uint32_t(hot == _hots.end() ? std::bit_cast<int32_t>(-1.0f) : hot->second.value);
    if (hot != _hots.end() && name == "hot_float::get") {
        if (!hot->second.dirty)
            return 0u;
        _process->cpu().write32(args.word(0), uint32_t(hot->second.value));
        hot->second.dirty = false;
        mirror(self);
        return 1u;
    }
    if (name == "hot_int::operator int")
        return hot == _hots.end() ? 0u : uint32_t(hot->second.value);
    if (hot != _hots.end() && name == "hot_int::get") {
        // Its value if changed since it was last taken (0x405310).
        if (!hot->second.dirty)
            return 0u;
        _process->cpu().write32(args.word(0), uint32_t(hot->second.value));
        hot->second.dirty = false;
        mirror(self);
        return 1u;
    }
    if (hot != _hots.end() && name == "timer_int::start") {
        // Runs out after its seconds; under a thousandth, at once. Its value
        // isn't put back to 0 (0x406ad0).
        Hot &h = hot->second;
        const float seconds = args.real(0);
        if (seconds < 0.001f) {
            if (h.remaining > 0)
                _timers.remove(self);
            h.remaining = 0;
            set(self, 1);
        } else {
            if (h.remaining < 0.001f)
                _timers.push_front(self);
            h.remaining = seconds;
        }
        mirror(self);
        return 0u;
    }
    if (hot != _hots.end() && name == "timer_int::stop") {
        if (hot->second.remaining > 0)
            _timers.remove(self);
        hot->second.remaining = 0;
        mirror(self);
        return 0u;
    }
    if (name == "timer_int::time")
        return std::bit_cast<uint32_t>(hot == _hots.end() ? 0.0f : hot->second.remaining);
    if (name == "hot_type::add_dependent_rule") {
        if (hot != _hots.end())
            hot->second.rules.insert(hot->second.rules.begin(), args.word(0));
        return 0u;
    }
    if (name == "hot_type::remove_dependent_rule") {
        if (hot != _hots.end()) {
            std::vector<uint32_t> &rules = hot->second.rules;
            if (auto it = std::find(rules.begin(), rules.end(), args.word(0)); it != rules.end())
                rules.erase(it);
        }
        return 0u;
    }
    if (name == "IIIE::create_rule") {
        // A rule on no list yet: its variables add it (0x405c10, 0x405c80).
        const uint32_t at = memory.alloc(0x80);
        Rule &rule = _rules[at];
        rule.condition = args.word(0);
        rule.action = args.word(1);
        rule.name = args.text(2);
        rule.withCharacter = decorated.find("AAVcharacter") != std::string::npos;
        // Its character's: the one whose rule engine it's made on, at 0x38
        // into it (0x405c80); the world's unless it's a player's.
        rule.owner = _world;
        for (const auto &[team, character] : _teams)
            if (self == character + 0x38)
                rule.owner = character;
        return at;
    }
    if (name == "IIIE::trash_rule" && args.kinds == "s") {
        // By its name: the newest of its character's (0x405d40).
        uint32_t owner = _world;
        for (const auto &[team, character] : _teams)
            if (self == character + 0x38)
                owner = character;
        const std::string wanted = args.text(0);
        uint32_t newest = 0;
        for (const auto &[at, rule] : _rules)
            if (rule.owner == owner && rule.name == wanted && at > newest)
                newest = at;
        if (newest) {
            if (auto it = std::find(_satisfied.begin(), _satisfied.end(), newest); it != _satisfied.end())
                _satisfied.erase(it);
            _affected.remove(newest);
            _rules.erase(newest);
        }
        return 0u;
    }
    if (name == "IIIE::trash_rule") {
        // Off the satisfied list by its first place there (0x405d00).
        const uint32_t at = args.word(0);
        if (auto it = std::find(_satisfied.begin(), _satisfied.end(), at); it != _satisfied.end())
            _satisfied.erase(it);
        _rules.erase(at);
        return 0u;
    }
    if (name == "character::new_script") {
        const uint32_t at = memory.alloc(0x94);
        _scripts.push_back({at, {}, 0, args.text(0)});
        return at;
    }
    if (name == "character::clear_scripts") {
        _scripts.clear();
        return 0u;
    }
    if (name == "script::add_character_param") {
        for (Script &script : _scripts)
            if (script.address == self)
                script.params.push_back(args.word(0));
        return 0u;
    }
    if (name == "script::nth_param_ptr") {
        for (const Script &script : _scripts)
            if (script.address == self && args.word(0) < script.params.size())
                return script.params[args.word(0)];
        return 0u;
    }
    if (name == "group::constructor") {
        _groups[self] = Group{};
        return self;
    }
    if (name == "group::destructor") {
        _groups.erase(self);
        return 0u;
    }
    if (name == "group::add_group_entry_function" || name == "group::remove_group_entry_function") {
        // Kept, newest first, and called on each member there is: the entry
        // when it's added, the exit when it's taken away (0x4047f0, 0x404950).
        Group &g = _groups[self];
        const std::pair<uint32_t, uint32_t> functions{args.word(0), args.word(1)};
        const bool adding = name == "group::add_group_entry_function";
        if (adding)
            g.functions.insert(g.functions.begin(), functions);
        else
            std::erase(g.functions, functions);
        const std::vector<uint32_t> members = g.members;
        for (uint32_t member : members) {
            // Called from within the scripts' own call: a fault goes on up
            // through it, failing the pass.
            uint32_t ignored = 0;
            (void)call(adding ? functions.first : functions.second, {member}, ignored);
        }
        return 0u;
    }
    if (name == "Add_Team_To_Group") {
        // The player's character joins, each entry function called on it (0x430310).
        const uint32_t character = characterOf(args.integer(0));
        Group &g = _groups[args.word(1)];
        g.members.push_back(character);
        const std::vector<std::pair<uint32_t, uint32_t>> functions = g.functions;
        for (const auto &[entry, exit] : functions) {
            uint32_t ignored = 0;
            (void)call(entry, {character}, ignored);
        }
        return 0u;
    }
    if (name == "Load_Rules" || name == "Load_Action_Scripts") {
        // From missions/, else AI/; its id, or -1 if it isn't there (0x4068a0).
        uint32_t id = 0;
        if (loadModule(args.text(0), id))
            return uint32_t(-1);
        return id;
    }
    if (name == "script::add_step") {
        for (Script &script : _scripts)
            if (script.address == self)
                script.steps.push_back(args.word(0));
        return 0u;
    }
    if (name == "out" && _saving) {
        // A hot_int its value; a timer its value and seconds left; an array
        // its bytes, its size given in bytes (4 an int, 12 a point), as one
        // field of its type: all binary, no names (0x4b0c20, 0x4b0c50,
        // 0x4b0430).
        auto put = [this](uint8_t type, const void *p, size_t n) {
            const auto *b = static_cast<const uint8_t *>(p);
            _saving->push_back({type, {b, b + n}});
        };
        auto typeOf = [&decorated]() -> uint8_t {
            if (decorated.find("PAVVector3") != std::string::npos)
                return BznMap::kVector;
            if (decorated.find("_iobuf@@PAM") != std::string::npos)
                return BznMap::kFloat;
            if (decorated.find("_iobuf@@PA_N") != std::string::npos)
                return BznMap::kBool;
            return BznMap::kInt;
        };
        x86::Cpu &cpu = _process->cpu();
        const uint32_t at = args.word(1);
        if (decorated.find("PAVhot_int") != std::string::npos || decorated.find("PAVtimer_int") != std::string::npos) {
            auto hot = _hots.find(at);
            const int32_t value = hot == _hots.end() ? 0 : hot->second.value;
            put(BznMap::kInt, &value, 4);
            if (decorated.find("PAVtimer_int") != std::string::npos) {
                const float left = hot == _hots.end() ? 0.0f : hot->second.remaining;
                put(BznMap::kFloat, &left, 4);
            }
        } else {
            std::vector<uint8_t> bytes(args.word(2) & ~3u); // whole words, as in() reads back
            for (uint32_t k = 0; k < bytes.size(); ++k)
                bytes[k] = cpu.read8(at + k);
            put(typeOf(), bytes.data(), bytes.size());
        }
        return 1u;
    }
    if (name == "in" && _loading) {
        x86::Cpu &cpu = _process->cpu();
        auto take = [this]() {
            uint32_t w = 0;
            if (_loadAt + 4 <= _loading->size())
                std::memcpy(&w, _loading->data() + _loadAt, 4);
            _loadAt += 4;
            return w;
        };
        const uint32_t at = args.word(1);
        if (decorated.find("PAVhot_int") != std::string::npos || decorated.find("PAVtimer_int") != std::string::npos) {
            const int32_t value = int32_t(take());
            auto hot = _hots.find(at);
            if (hot != _hots.end()) {
                // Marked changed, even if the same, so its rules are tested.
                hot->second.value = value - 1;
                set(at, value);
            }
            if (decorated.find("PAVtimer_int") != std::string::npos) {
                const float left = std::bit_cast<float>(take());
                if (hot != _hots.end()) {
                    if (hot->second.remaining > 0)
                        _timers.remove(at);
                    hot->second.remaining = left;
                    if (left > 0)
                        _timers.push_front(at);
                    mirror(at);
                }
            }
        } else {
            for (uint32_t k = 0; k + 4 <= args.word(2); k += 4)
                cpu.write32(at + k, take());
        }
        return 1u;
    }
    if (name == "linked_list::Add_Data") {
        std::vector<uint32_t> &list = _lists[self];
        list.insert(list.begin(), args.word(0));
        return memory.alloc(12);
    }
    if (name == "linked_list::Remove_Data") {
        std::vector<uint32_t> &list = _lists[self];
        auto it = std::find(list.begin(), list.end(), args.word(0));
        if (it == list.end())
            return 0u;
        list.erase(it);
        return 1u;
    }
    return std::nullopt;
}

void MissionScripts::set(uint32_t hot, int32_t value) {
    // A change marks it, and puts it on the list the next pass takes its
    // rules from (0x4052d0).
    auto it = _hots.find(hot);
    if (it == _hots.end() || it->second.value == value)
        return;
    Hot &h = it->second;
    h.value = value;
    if (!h.dirty) {
        h.dirty = true;
        _dirty.push_front(hot);
    }
    mirror(hot);
}

void MissionScripts::setReal(uint32_t hot, float value) {
    // As set, but by the processor's compare, which takes a NaN on either
    // side as equal: one is never stored (0x405170).
    auto it = _hots.find(hot);
    if (it == _hots.end())
        return;
    const float was = std::bit_cast<float>(it->second.value);
    if (std::isnan(value) || std::isnan(was) || value == was)
        return;
    set(hot, std::bit_cast<int32_t>(value));
}

void MissionScripts::setFloat(const std::string &name, float value) {
    for (const auto &[decorated, at] : _data) {
        const std::optional<Signature> sig = signatureOf(decorated);
        if (sig && sig->name == name && _hots.count(at))
            setReal(at, value);
    }
}

void MissionScripts::mirror(uint32_t hot) {
    // The program's own places for them, though the scripts read them only
    // through its functions: the mark at 4, the value at 0x20, a timer's
    // seconds at 0x24.
    const Hot &h = _hots.at(hot);
    x86::Cpu &cpu = _process->cpu();
    cpu.write16(hot + 4, h.dirty ? 1 : 0);
    cpu.write32(hot + 0x20, uint32_t(h.value));
    if (h.kind == HotKind::kTimer)
        cpu.write32(hot + 0x24, std::bit_cast<uint32_t>(h.remaining));
}

Error MissionScripts::call(uint32_t function, const std::vector<uint32_t> &args, uint32_t &result) {
    if (Error e = _cpu->call(function, args, result))
        return Error::fail("the mission's scripts faulted: " + e.message);
    return Error::success();
}

Error MissionScripts::tick(float seconds, float clockSeconds) {
    if (!_cpu)
        return Error::success();
    _clock += clockSeconds < 0 ? seconds : clockSeconds;
    // The timers running out: true from then (0x406b70).
    const std::list<uint32_t> timers = _timers;
    for (uint32_t t : timers) {
        Hot &h = _hots.at(t);
        if (h.remaining < 0.001f)
            continue;
        h.remaining -= seconds;
        if (h.remaining < 0.001f) {
            set(t, 1);
            _timers.remove(t);
        }
        mirror(t);
    }
    // Each variable changed queues its rules to be tested, and is taken
    // clean, before they are: a timer run out reads 2, then 0, so its rules
    // see it true for this pass alone (0x406b50).
    for (auto it = _dirty.begin(); it != _dirty.end();) {
        Hot &h = _hots.at(*it);
        for (uint32_t r : h.rules) {
            auto rule = _rules.find(r);
            if (rule == _rules.end() || rule->second.queued)
                continue;
            rule->second.queued = true;
            _affected.push_front(r);
        }
        if (h.kind == HotKind::kInt)
            h.dirty = false;
        else if (h.kind == HotKind::kTimer && h.value == 0)
            h.dirty = false;
        else if (h.kind == HotKind::kTimer)
            h.value = h.value == 1 ? 2 : 0;
        mirror(*it);
        it = h.dirty ? std::next(it) : _dirty.erase(it);
    }
    // Tested, each joining the satisfied list when its result changes to
    // true, leaving when to false; the comparison is of the whole result,
    // so a change from one true to another adds it again (0x405770).
    const std::list<uint32_t> affected = std::move(_affected);
    _affected.clear();
    for (uint32_t r : affected) {
        auto rule = _rules.find(r);
        if (rule == _rules.end())
            continue;
        rule->second.queued = false;
        uint32_t result = 0;
        if (Error e =
                call(rule->second.condition,
                     rule->second.withCharacter ? std::vector{rule->second.owner} : std::vector<uint32_t>{}, result))
            return e;
        rule = _rules.find(r);
        if (rule == _rules.end() || int32_t(result) == rule->second.last)
            continue;
        Rule &now = rule->second;
        now.last = int32_t(result);
        if (result) {
            _satisfied.push_front(r);
            now.cell = _satisfied.begin();
            now.satisfied = true;
        } else if (now.satisfied) {
            _satisfied.erase(now.cell);
            now.satisfied = false;
        }
    }
    // The world fires every satisfied rule, newest first; they stay
    // satisfied, firing each pass, until tested false (0x405ad0).
    const std::list<uint32_t> satisfied = _satisfied;
    for (uint32_t r : satisfied) {
        auto rule = _rules.find(r);
        if (rule == _rules.end())
            continue;
        uint32_t ignored = 0;
        if (Error e =
                call(rule->second.action,
                     rule->second.withCharacter ? std::vector{rule->second.owner} : std::vector<uint32_t>{}, ignored))
            return e;
    }
    // Each script its next step, oldest first, gone after its last
    // (0x403d10); a script started meanwhile waits for the next pass.
    const size_t running = _scripts.size();
    for (size_t i = 0; i < running && i < _scripts.size();) {
        Script &script = _scripts[i];
        if (script.next < script.steps.size()) {
            uint32_t ignored = 0;
            const uint32_t step = script.steps[script.next++];
            const uint32_t at = script.address;
            if (Error e = call(step, {at}, ignored))
                return e;
        }
        if (i < _scripts.size() && _scripts[i].next >= _scripts[i].steps.size())
            _scripts.erase(_scripts.begin() + std::ptrdiff_t(i));
        else
            ++i;
    }
    return Error::success();
}

Error MissionScripts::callList(const std::string &list) {
    // The program's list, by its decorated name, and its functions in turn,
    // each given a stand-in FILE* they only pass back to in() and out().
    for (const auto &[decorated, at] : _data) {
        if (!decorated.starts_with("?" + list + "@@"))
            continue;
        const std::vector<uint32_t> functions = _lists[at];
        for (uint32_t f : functions) {
            uint32_t ignored = 0;
            if (Error e = call(f, {_scratch}, ignored))
                return e;
        }
    }
    return Error::success();
}

Error MissionScripts::saveValues(std::vector<uint8_t> &data) {
    std::vector<BznMap::Field> fields;
    const Error e = saveValues(fields);
    for (const BznMap::Field &f : fields)
        data.insert(data.end(), f.data.begin(), f.data.end());
    return e;
}

Error MissionScripts::saveValues(std::vector<BznMap::Field> &fields) {
    if (!_cpu)
        return Error::success();
    _saving = &fields;
    const Error e = callList("save_scripts");
    _saving = nullptr;
    return e;
}

Error MissionScripts::loadValues(const std::vector<uint8_t> &data, float clock) {
    if (!_cpu)
        return Error::success();
    _loading = &data;
    _loadAt = 0;
    const Error e = callList("load_scripts");
    _loading = nullptr;
    _clock = clock;
    // Loading clears every character's scripts (0x5431d0).
    _scripts.clear();
    return e;
}

void MissionScripts::setCineractive(bool done, bool cancel) {
    for (const auto &[decorated, at] : _data) {
        if (decorated.starts_with("?isCineractiveDone@@"))
            set(at, done ? 1 : 0);
        else if (decorated.starts_with("?isCineractiveCancel@@"))
            set(at, cancel ? 1 : 0);
    }
}

std::optional<int32_t> MissionScripts::variable(const std::string &name) const {
    if (!_script)
        return std::nullopt;
    for (const PeImage::Export &e : _script->image.exports) {
        const std::optional<Signature> sig = signatureOf(e.name);
        if (!sig || !sig->data || sig->name != name)
            continue;
        const uint32_t at = _script->base + e.rva;
        if (auto hot = _hots.find(at); hot != _hots.end())
            return hot->second.value;
        return int32_t(_cpu->read32(at));
    }
    return std::nullopt;
}

} // namespace reluva::storm3d
