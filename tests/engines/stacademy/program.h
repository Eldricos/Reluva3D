// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Programs made up for the tests of what runs the game's own (host/).

#pragma once

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::stacademy::test {

inline constexpr uint32_t kBase = 0x400000;
inline constexpr uint32_t kCode = 0x1000; // from the base
inline constexpr uint32_t kHeaders = 0x200;
/** Where a program keeps what it writes. */
inline constexpr uint32_t kData = kBase + 0x2000;

/** Code made here, whose calls are to functions put in it before or after. */
class Code {
public:
    std::vector<uint8_t> bytes;

    Code &add(std::initializer_list<int> more) {
        for (const int byte : more)
            bytes.push_back(uint8_t(byte));
        return *this;
    }
    Code &u32(uint32_t value) {
        for (int i = 0; i < 4; ++i)
            bytes.push_back(uint8_t(value >> (8 * i)));
        return *this;
    }
    Code &call(const std::string &function) {
        add({0xe8});
        _calls.emplace_back(bytes.size(), function);
        return u32(0);
    }
    /** What follows is `name`'s. */
    Code &function(const std::string &name) {
        _functions[name] = bytes.size();
        return *this;
    }
    /** Fills with nops up to `size` bytes from where function `name` starts. */
    Code &pad(const std::string &name, size_t size) {
        while (bytes.size() < _functions.at(name) + size)
            add({0x90});
        return *this;
    }
    /** A program file of the code, run from its start. */
    std::vector<uint8_t> program() const;

private:
    std::vector<std::pair<size_t, std::string>> _calls;
    std::map<std::string, size_t> _functions;
};

inline std::vector<uint8_t> Code::program() const {
    constexpr uint32_t kRaw = 0x400;
    std::vector<uint8_t> exe(kHeaders + kRaw, 0);
    auto put = [&](size_t at, uint32_t value, int size = 4) {
        for (int i = 0; i < size; ++i)
            exe[at + size_t(i)] = uint8_t(value >> (8 * i));
    };
    put(0, 0x5a4d, 2); // MZ
    put(0x3c, 0x40);
    put(0x40, 0x4550);   // PE
    put(0x44, 0x14c, 2); // 386
    put(0x46, 1, 2);     // sections
    put(0x54, 0xe0, 2);  // the optional header's size
    put(0x56, 0x102, 2);
    const size_t optional = 0x58;
    put(optional, 0x10b, 2);
    put(optional + 16, kCode); // the entry
    put(optional + 28, kBase);
    put(optional + 32, 0x1000); // sections' alignment, in memory and the file
    put(optional + 36, 0x200);
    put(optional + 56, 0x3000); // its size, and its headers'
    put(optional + 60, kHeaders);
    put(optional + 68, 2, 2);
    put(optional + 72, 0x100000);
    put(optional + 76, 0x1000);
    put(optional + 92, 16);
    const size_t section = optional + 0xe0;
    put(section, 0x7865742e); // .tex
    put(section + 8, 0x2000);
    put(section + 12, kCode);
    put(section + 16, kRaw);
    put(section + 20, kHeaders);
    put(section + 36, 0xe0000020);
    std::copy(bytes.begin(), bytes.end(), exe.begin() + kHeaders);
    for (const auto &[at, name] : _calls)
        put(kHeaders + at, uint32_t(_functions.at(name) - (at + 4)));
    return exe;
}

/** What the made-up request for a CD returns when it's left to ask by itself. */
inline constexpr uint8_t kAsked = 7;

/** Adds the function "request", which starts as the game's request for a CD. */
inline void addRequest(Code &code) {
    code.function("request")
        .add({0x81, 0xec, 0x50, 0x04, 0, 0})                  // sub esp, 0x450
        .add({0x89, 0x54, 0x24, 0x0c})                        // mov [esp + 0xc], edx
        .add({0x53, 0x56, 0x8b, 0xd9, 0x57, 0x55})            // push ebx; push esi; mov ebx, ecx; push edi; push ebp
        .add({0xe8, 0, 0, 0, 0, 0x58})                        // call the next; pop eax
        .add({0xb8, kAsked, 0, 0, 0, 0x5d, 0x5f, 0x5e, 0x5b}) // mov eax, kAsked; pop the four
        .add({0x81, 0xc4, 0x50, 0x04, 0, 0, 0xc2, 8, 0});     // add esp, 0x450; ret 8
}

} // namespace reluva::stacademy::test
