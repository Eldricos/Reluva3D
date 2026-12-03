// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A mission's rules as a list to read: what each one's condition and action
// call of the game, found by reading their code (x86 disassembly), so its
// triggers and what follows them are known before the mission is played.

#include "common/text.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/disasm.h"
#include "emulation/x86/win32.h"
#include "engines/storm3d/play/mission_scripts.h"

#include <bit>
#include <cctype>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::storm3d {

namespace {

// How deep the walk follows calls within the scripts' code: a rule's test
// calls helpers, which call the game.
constexpr int kDepth = 4;
// The most instructions read of one function, against runaway code.
constexpr int kMostInstructions = 4000;

// A NUL-ended string of printable characters at `at`, or empty.
std::string textAt(const x86::Cpu &cpu, uint32_t at) {
    std::string s;
    for (uint32_t i = 0; i < 128 && cpu.valid(at + i, 1); ++i) {
        const auto c = char(cpu.read8(at + i));
        if (c == 0)
            return s.size() >= 2 ? s : std::string();
        if (!std::isprint(static_cast<unsigned char>(c)))
            return {};
        s += c;
    }
    return {};
}

// The address in an operand such as "dword ptr [0x10012345]", if that's all
// it holds.
std::optional<uint32_t> absoluteOf(const std::string &operand) {
    const size_t open = operand.find('[');
    const size_t close = operand.find(']');
    if (open == std::string::npos || close == std::string::npos || close < open + 3)
        return std::nullopt;
    const std::string inside = operand.substr(open + 1, close - open - 1);
    if (!inside.starts_with("0x") || inside.find_first_of(" +-*") != std::string::npos)
        return std::nullopt;
    return uint32_t(std::strtoul(inside.c_str(), nullptr, 16));
}

} // namespace

std::vector<MissionScripts::RuleListing> MissionScripts::rules() const {
    std::vector<RuleListing> out;
    if (!_cpu || !_process)
        return out;
    // Where the loader wrote each import's address: a call through that
    // slot is a call of that function.
    std::map<uint32_t, std::string> slots;
    std::set<uint32_t> fromScripts; // slots of the scripts' own exports: followed, not just named
    for (const x86::Win32Process::Module *m : _process->modules())
        for (const PeImage::ImportedDll &dll : m->image.imports)
            for (const PeImage::Import &fn : dll.functions) {
                const std::optional<Signature> sig = signatureOf(fn.name);
                slots[m->base + fn.iatRva] = sig ? sig->name : fn.name;
                if (text::hasSuffixIgnoreCase(dll.name, ".dsl") || text::hasSuffixIgnoreCase(dll.name, ".drl"))
                    fromScripts.insert(m->base + fn.iatRva);
            }
    // The scripts' own exports by address: their variables, named when
    // pushed (a unit's handle, given to GetDistance).
    std::map<uint32_t, std::string> exported;
    for (const x86::Win32Process::Module *m : _process->modules())
        if (text::hasSuffixIgnoreCase(m->name, ".dsl") || text::hasSuffixIgnoreCase(m->name, ".drl"))
            for (const PeImage::Export &e : m->image.exports) {
                const std::optional<Signature> sig = signatureOf(e.name);
                exported[m->base + e.rva] = sig ? sig->name : e.name;
            }
    // Whether an address is in one of a module's code sections.
    auto inCode = [&](uint32_t at) {
        const x86::Win32Process::Module *m = _process->moduleContaining(at);
        if (!m)
            return false;
        for (const PeImage::Section &sec : m->image.sections)
            if ((sec.characteristics & 0x20) && at >= m->base + sec.virtualAddress &&
                at < m->base + sec.virtualAddress + sec.virtualSize)
                return true;
        return false;
    };
    // The scripts' modules, whose code the walk goes on into.
    auto ours = [&](uint32_t at) {
        const x86::Win32Process::Module *m = _process->moduleContaining(at);
        return m && (text::hasSuffixIgnoreCase(m->name, ".dsl") || text::hasSuffixIgnoreCase(m->name, ".drl"));
    };
    const x86::Cpu &cpu = *_cpu;
    auto walk = [&](uint32_t function) {
        std::vector<std::string> found;
        std::set<uint32_t> seen;
        // Breadth first over the function's branches, and into the
        // functions it calls in the scripts' own modules.
        std::vector<std::pair<uint32_t, int>> todo{{function, 0}};
        int read = 0;
        while (!todo.empty() && read < kMostInstructions) {
            auto [at, depth] = todo.back();
            todo.pop_back();
            // The variable a hot_int's member is called on: the last address
            // put in ecx, through an import's slot or of the scripts' own.
            std::string self;
            // A function's address held in a register, called through it
            // over and over: its slot, and where it was listed as read.
            std::map<std::string, std::pair<uint32_t, size_t>> held;
            while (ours(at) && seen.insert(at).second && read++ < kMostInstructions && cpu.valid(at, 16)) {
                uint8_t bytes[16];
                for (uint32_t k = 0; k < 16; ++k)
                    bytes[k] = cpu.read8(at + k);
                const x86::Instruction in = x86::disassemble(bytes, sizeof bytes, at);
                if (!in.valid)
                    break;
                if (in.mnemonic == "push" && in.operands.starts_with("0x")) {
                    const auto pushed = uint32_t(std::strtoul(in.operands.c_str(), nullptr, 16));
                    const std::string s = textAt(cpu, pushed);
                    if (exported.count(pushed) && !inCode(pushed)) {
                        found.push_back("&" + exported.at(pushed));
                    } else if (!s.empty()) {
                        found.push_back("\"" + s + "\"");
                    } else if (pushed >= 0x3f000000 && pushed < 0x47800000) {
                        // A float, between a half and 65,536: a timer's
                        // seconds, a distance. The scripts' addresses are
                        // far from these.
                        found.push_back(text::format("%g", double(std::bit_cast<float>(pushed))));
                    } else if (depth < kDepth && ours(pushed) && inCode(pushed) && !seen.count(pushed)) {
                        // A function of the scripts' given as a value: a
                        // script's step, gone into.
                        found.push_back("step:");
                        todo.push_back({pushed, depth + 1});
                    }
                }
                // A script variable read for a call (a unit's handle, a
                // flag), named by its import.
                if (in.mnemonic == "push" || (in.mnemonic == "mov" && !in.operands.starts_with("ecx, "))) {
                    auto slot = absoluteOf(in.operands);
                    if (slot && slots.count(*slot) && !fromScripts.count(*slot)) {
                        found.push_back("&" + slots.at(*slot));
                        const size_t comma = in.operands.find(',');
                        if (in.mnemonic == "mov" && comma != std::string::npos)
                            held[in.operands.substr(0, comma)] = {*slot, found.size() - 1};
                    }
                }
                if (in.mnemonic == "mov" && in.operands.starts_with("ecx, ")) {
                    auto slot = absoluteOf(in.operands);
                    const std::string value = in.operands.substr(5);
                    const uint32_t at =
                        value.starts_with("0x") ? uint32_t(std::strtoul(value.c_str(), nullptr, 16)) : 0;
                    self = slot && slots.count(*slot) ? slots.at(*slot)
                           : exported.count(at)       ? exported.at(at)
                                                      : std::string();
                }
                // Through a register holding a slot's function: that
                // function, no longer listed as a value read.
                if (in.mnemonic == "call" && held.count(in.operands)) {
                    auto &[slot, listed] = held.at(in.operands);
                    if (listed < found.size() && found[listed] == "&" + slots.at(slot))
                        found[listed].clear();
                    const std::string &name = slots.at(slot);
                    found.push_back(name.find("::") != std::string::npos && !self.empty() ? self + "." + name : name);
                }
                // Through an import's slot: a game function named (with the
                // variable it's a member of), or one of the scripts' own
                // gone into.
                auto through = [&](uint32_t slot) {
                    if (fromScripts.count(slot)) {
                        found.push_back(slots.at(slot) + "()");
                        if (depth < kDepth)
                            todo.push_back({cpu.read32(slot), depth + 1});
                        return;
                    }
                    const std::string &name = slots.at(slot);
                    found.push_back(name.find("::") != std::string::npos && !self.empty() ? self + "." + name : name);
                };
                if (in.mnemonic == "call" || in.mnemonic == "jmp") {
                    if (auto slot = absoluteOf(in.operands); slot && slots.count(*slot)) {
                        through(*slot);
                    } else if (in.hasTarget && in.mnemonic == "call") {
                        // A thunk (jmp through a slot) or a helper of its own.
                        if (cpu.valid(in.target, 6) && cpu.read8(in.target) == 0xff &&
                            cpu.read8(in.target + 1) == 0x25 && slots.count(cpu.read32(in.target + 2)))
                            through(cpu.read32(in.target + 2));
                        else if (depth < kDepth && ours(in.target))
                            todo.push_back({in.target, depth + 1});
                    }
                }
                if (in.hasTarget && in.mnemonic != "call" && ours(in.target))
                    todo.push_back({in.target, depth});
                if (in.mnemonic == "ret" || in.mnemonic == "jmp")
                    break;
                at += uint32_t(in.size);
            }
        }
        std::erase(found, std::string());
        return found;
    };
    for (const auto &[at, rule] : _rules) {
        RuleListing r;
        r.name = rule.name;
        r.team = teamOf(rule.owner);
        r.condition = walk(rule.condition);
        r.action = walk(rule.action);
        out.push_back(std::move(r));
    }
    return out;
}

} // namespace reluva::storm3d
