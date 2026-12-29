// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Counting where the instructions go (Cpu::setCounting): which path ran
// them, which the cache runs from their bytes, and which natives are
// called most (docs/common/x86/cpu.md#counting-where-the-instructions-go).

#include "emulation/x86/cpu.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>

namespace reluva::x86 {

namespace {

// The prefixes, in the order fromBytesKey's mask has them (bit i: kPrefixes[i]).
constexpr std::array<uint8_t, 11> kPrefixes = {0x26, 0x2e, 0x36, 0x3e, 0x64, 0x65, 0x66, 0x67, 0xf0, 0xf2, 0xf3};

// Opcodes whose ModRM reg field picks the instruction.
bool isGroup(bool twoByte, uint8_t op) {
    if (twoByte)
        return op == 0x00 || op == 0x01 || op == 0x18 || (op >= 0x71 && op <= 0x73) || op == 0xae || op == 0xba ||
               op == 0xc7;
    return (op >= 0x80 && op <= 0x83) || op == 0x8f || op == 0xc0 || op == 0xc1 || op == 0xc6 || op == 0xc7 ||
           (op >= 0xd0 && op <= 0xd3) || op == 0xf6 || op == 0xf7 || op == 0xfe || op == 0xff;
}

// A key for the instruction whose bytes `byte` reads: the prefixes' mask
// from bit 32, a 0F escape at bit 24, the opcode at bits 16 to 23, and
// below, 0x100 and ModRM's reg field for a group, or 0x200 and the whole
// ModRM for an x87 instruction on registers.
template<class Byte>
uint64_t fromBytesKey(Byte byte) {
    uint64_t prefixes = 0;
    uint32_t i = 0;
    uint8_t op = byte(i);
    for (; i < 15; op = byte(++i)) {
        const auto it = std::find(kPrefixes.begin(), kPrefixes.end(), op);
        if (it == kPrefixes.end())
            break;
        prefixes |= uint64_t(1) << (it - kPrefixes.begin());
    }
    const bool twoByte = op == 0x0f;
    if (twoByte)
        op = byte(++i);
    uint32_t extra = 0;
    if (!twoByte && op >= 0xd8 && op <= 0xdf) {
        const uint8_t modrm = byte(i + 1);
        extra = modrm >= 0xc0 ? 0x200u | modrm : 0x100u | uint32_t((modrm >> 3) & 7);
    } else if (isGroup(twoByte, op)) {
        extra = 0x100u | uint32_t((byte(i + 1) >> 3) & 7);
    }
    return prefixes << 32 | uint64_t(twoByte) << 24 | uint64_t(op) << 16 | extra;
}

std::string keyText(uint64_t key) {
    std::string s;
    char buf[8];
    for (size_t i = 0; i < kPrefixes.size(); ++i)
        if (key >> 32 & (uint64_t(1) << i)) {
            std::snprintf(buf, sizeof buf, "%02x ", kPrefixes[i]);
            s += buf;
        }
    if (key >> 24 & 1)
        s += "0f ";
    std::snprintf(buf, sizeof buf, "%02x", unsigned(key >> 16 & 0xff));
    s += buf;
    const uint32_t extra = uint32_t(key & 0xffff);
    if (extra & 0x200)
        std::snprintf(buf, sizeof buf, " %02x", extra & 0xff);
    else if (extra & 0x100)
        std::snprintf(buf, sizeof buf, " /%u", extra & 7);
    else
        buf[0] = 0;
    return s + buf;
}

std::string share(uint64_t part, uint64_t whole) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.1f%%", whole ? 100.0 * double(part) / double(whole) : 0.0);
    return buf;
}

} // namespace

void Cpu::setCounting(bool on) {
    _tally.reset();
    _sampleAt = 0;
    if (!on)
        return;
    _tally = std::make_unique<Tally>();
    _tally->executedAt = _executed;
    _sampleAt = _executed + 1 + kSampleEvery;
    for (const NativeEntry &n : _natives)
        _tally->nativeCallsAt.push_back(n.calls);
    for (const auto &[address, r] : _replaced)
        _tally->replacedCallsAt[address] = r.calls;
}

void Cpu::countFromBytes(bool ends) {
    auto &[runs, ending] = _tally->fromBytes[fromBytesKey([this](uint32_t i) { return read8(eip + i); })];
    ++runs;
    ending += ends ? 1 : 0;
}

Cpu::Counts Cpu::counts() const {
    Counts c;
    if (!_tally)
        return c;
    const Tally &t = *_tally;
    c.executed = _executed - t.executedAt;
    c.stepped = t.stepped;
    c.looped = t.looped;
    c.stopped = t.stopped;
    c.jitted = c.executed - c.stepped - c.looped - c.stopped;
    std::vector<std::pair<uint64_t, Counts::Opcode>> opcodes;
    for (const auto &[key, n] : t.fromBytes) {
        opcodes.push_back({key, {keyText(key), n.first, n.second}});
        c.fromBytes += n.first;
        c.fromBytesEnding += n.second;
    }
    // By the key where the counts tie, as the map's order is the library's.
    std::stable_sort(opcodes.begin(), opcodes.end(), [](const auto &a, const auto &b) {
        return a.second.runs != b.second.runs ? a.second.runs > b.second.runs : a.first < b.first;
    });
    for (auto &o : opcodes)
        c.opcodes.push_back(std::move(o.second));
    c.blocksByJump = t.blocksByJump;
    c.blocksByFromBytes = t.blocksByFromBytes;
    c.blocksFull = t.blocksFull;
    c.blocksCompiled = t.blocksCompiled;
    for (size_t i = 0; i < _natives.size(); ++i) {
        const uint64_t calls = _natives[i].calls - (i < t.nativeCallsAt.size() ? t.nativeCallsAt[i] : 0);
        if (calls)
            c.natives.emplace_back(_natives[i].name, calls);
        c.nativeCalls += calls;
    }
    // Replaced functions with them, by address, as the map's order is the library's.
    std::vector<std::pair<uint32_t, const Replaced *>> replaced;
    for (const auto &[address, r] : _replaced)
        replaced.emplace_back(address, &r);
    std::stable_sort(replaced.begin(), replaced.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &[address, r] : replaced) {
        const auto at = t.replacedCallsAt.find(address);
        const uint64_t calls = r->calls - (at != t.replacedCallsAt.end() ? at->second : 0);
        if (calls)
            c.natives.emplace_back(r->name + " (replaced)", calls);
        c.nativeCalls += calls;
    }
    std::stable_sort(c.natives.begin(), c.natives.end(),
                     [](const auto &a, const auto &b) { return a.second > b.second; });
    std::vector<std::pair<uint32_t, uint64_t>> sampled(t.samples.begin(), t.samples.end());
    std::stable_sort(sampled.begin(), sampled.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &[address, n] : sampled) {
        if (c.stretches.empty() || address - c.stretches.back().last > kStretchGap)
            c.stretches.push_back({address, address, 0});
        c.stretches.back().last = address;
        c.stretches.back().samples += n;
        c.samples += n;
    }
    std::stable_sort(c.stretches.begin(), c.stretches.end(),
                     [](const auto &a, const auto &b) { return a.samples > b.samples; });
    return c;
}

std::string Cpu::countsReport(std::string_view program, size_t top,
                              const std::function<std::string(uint32_t)> &where) const {
    if (!_tally)
        return {};
    const Counts c = counts();
    std::string s;
    char buf[256];
    auto line = [&](const char *format, auto... values) {
        std::snprintf(buf, sizeof buf, format, values...);
        s += buf;
    };
    using Ull = unsigned long long;
    line("x86 counts for %.*s: %llu instructions\n", int(program.size()), program.data(), Ull(c.executed));
    line("  as native code (JIT) %llu (%s), by the cache's loop %llu (%s), one at a time %llu (%s), stopped at %llu\n",
         Ull(c.jitted), share(c.jitted, c.executed).c_str(), Ull(c.looped), share(c.looped, c.executed).c_str(),
         Ull(c.stepped), share(c.stepped, c.executed).c_str(), Ull(c.stopped));
    line("  in the cache from their bytes %llu (%s), %llu of them ending their block\n", Ull(c.fromBytes),
         share(c.fromBytes, c.executed).c_str(), Ull(c.fromBytesEnding));
    line("  blocks decoded %llu: ended by a jump, call or return %llu, by an instruction from its bytes %llu, full "
         "%llu; made native code %llu\n",
         Ull(c.blocksByJump + c.blocksByFromBytes + c.blocksFull), Ull(c.blocksByJump), Ull(c.blocksByFromBytes),
         Ull(c.blocksFull), Ull(c.blocksCompiled));
    if (!c.opcodes.empty())
        s += "  from their bytes, the most run (runs, ending their block):\n";
    for (size_t i = 0; i < c.opcodes.size() && i < top; ++i)
        line("    %-14s %12llu %12llu\n", c.opcodes[i].bytes.c_str(), Ull(c.opcodes[i].runs), Ull(c.opcodes[i].ending));
    line("  native functions called %llu times%s\n", Ull(c.nativeCalls), c.natives.empty() ? "" : ", the most:");
    for (size_t i = 0; i < c.natives.size() && i < top; ++i)
        line("    %-40.*s %12llu\n", int(std::min<size_t>(c.natives[i].first.size(), 200)), c.natives[i].first.data(),
             Ull(c.natives[i].second));
    line("  sampled every %u instructions, %llu times%s\n", kSampleEvery, Ull(c.samples),
         c.stretches.empty() ? "" : ", the stretches of code most sampled (first and last address, share):");
    for (size_t i = 0; i < c.stretches.size() && i < top; ++i) {
        const Counts::Stretch &r = c.stretches[i];
        std::string name = where ? where(r.first) : std::string();
        line("    %08x-%08x %8s  %.*s\n", r.first, r.last, share(r.samples, c.samples).c_str(),
             int(std::min<size_t>(name.size(), 200)), name.data());
    }
    return s;
}

} // namespace reluva::x86
