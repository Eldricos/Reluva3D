// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/instruction_scan.h"

#include "common/pe.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>

namespace reluva::x86 {

namespace {

constexpr size_t kSets = size_t(InstructionSet::kSse3) + 1;

constexpr uint32_t kExecutable = 0x20000000;
constexpr uint32_t kCode = 0x20;

// The image as loaded: each section's data at its RVA.
struct Image {
    std::vector<uint8_t> bytes;
    std::vector<bool> code; // by RVA: in an executable section
    uint32_t base = 0;

    bool isCode(uint32_t rva) const { return rva < code.size() && code[rva]; }
};

Image load(const PeImage &pe, const std::vector<uint8_t> &file) {
    Image image;
    image.base = uint32_t(pe.imageBase);
    image.bytes.assign(pe.imageSize, 0);
    image.code.assign(pe.imageSize, false);
    for (const PeImage::Section &s : pe.sections) {
        if (s.virtualAddress >= pe.imageSize)
            continue;
        const size_t room = pe.imageSize - s.virtualAddress;
        const size_t raw =
            s.rawOffset < file.size() ? std::min<size_t>({s.rawSize, file.size() - s.rawOffset, room}) : 0;
        if (raw)
            std::memcpy(image.bytes.data() + s.virtualAddress, file.data() + s.rawOffset, raw);
        if (s.characteristics & (kExecutable | kCode)) {
            const size_t span = std::min<size_t>(std::max(s.virtualSize, s.rawSize), room);
            std::fill_n(image.code.begin() + s.virtualAddress, span, true);
        }
    }
    return image;
}

// Where a path through the code ends: nothing follows these.
bool endsPath(std::string_view m) {
    return m == "ret" || m == "retf" || m == "jmp" || m == "ljmp" || m == "iretd" || m == "iret" || m == "hlt" ||
           m == "ud2" || m == "int3";
}

uint32_t read32(const Image &image, uint32_t rva) {
    uint32_t v = 0;
    if (rva + 4 <= image.bytes.size())
        std::memcpy(&v, image.bytes.data() + rva, 4);
    return v;
}

} // namespace

bool processorRuns(InstructionSet set) {
    return set <= InstructionSet::kMmx;
}

InstructionScan scanInstructions(const PeImage &pe, const std::vector<uint8_t> &file) {
    InstructionScan scan;
    if (pe.pe32Plus || pe.machine != 0x14c || !pe.imageSize)
        return scan;
    const Image image = load(pe, file);
    std::array<InstructionScan::Use, kSets> uses{};
    for (size_t i = 0; i < kSets; ++i)
        uses[i].set = InstructionSet(i);
    auto decode = [&](uint32_t rva) {
        const size_t room = std::min<size_t>(image.bytes.size() - rva, 16);
        return disassemble(image.bytes.data() + rva, room, image.base + rva);
    };

    // Followed from where it's entered.
    std::vector<uint32_t> work;
    auto seed = [&](uint32_t rva) {
        if (image.isCode(rva))
            work.push_back(rva);
    };
    std::vector<bool> seen(image.bytes.size(), false);
    std::vector<bool> relocated(image.bytes.size(), false);
    for (const uint32_t at : pe.relocations)
        if (at < relocated.size())
            relocated[at] = true;
    // A switch's table, by the jump through it (`jmp dword ptr [eax*4 +
    // 0x401230]`): its entries while each points at code, and, in an image
    // with relocations, is one.
    auto jumpTable = [&](const Instruction &in) {
        const size_t at = in.operands.find("*4 + 0x");
        if (in.mnemonic != "jmp" || at == std::string::npos)
            return;
        const uint32_t table = uint32_t(std::strtoul(in.operands.c_str() + at + 5, nullptr, 16)) - image.base;
        for (uint32_t entry = table; entry + 4 <= image.bytes.size() && entry - table < 4 * 4096; entry += 4) {
            const uint32_t target = read32(image, entry) - image.base;
            if (!image.isCode(target) || (!pe.relocations.empty() && !relocated[entry]))
                break;
            seed(target);
        }
    };
    // The instruction followed that holds each byte, as its start + 1 (0: none).
    std::vector<uint32_t> holder(image.bytes.size(), 0);
    auto follow = [&] {
        while (!work.empty() && !scan.stopped) {
            uint32_t rva = work.back();
            work.pop_back();
            while (image.isCode(rva) && !seen[rva]) {
                if (scan.reachedTotal >= InstructionScan::kMostInstructions) {
                    scan.stopped = true;
                    break;
                }
                seen[rva] = true;
                const Instruction in = decode(rva);
                if (!in.valid)
                    break;
                ++scan.reachedTotal;
                for (int i = 0; i < in.size && rva + uint32_t(i) < holder.size(); ++i)
                    holder[rva + uint32_t(i)] = rva + 1;
                InstructionScan::Use &use = uses[size_t(in.set)];
                if (!use.reached++)
                    use.firstReached = in.address;
                if (in.hasTarget)
                    seed(in.target - image.base);
                jumpTable(in);
                if (endsPath(in.mnemonic))
                    break;
                rva += uint32_t(in.size);
            }
        }
    };
    seed(pe.entryPoint);
    for (const PeImage::Export &e : pe.exports)
        if (e.forwarder.empty())
            seed(e.rva);
    // A relocation in data (a vtable, a table of callbacks) points at code
    // to enter. One in code is an instruction's immediate (`push offset
    // WndProc`), which is too, or its memory operand (constants kept beside
    // a function), which isn't; one no instruction followed holds is left
    // to the sweep, as it may be in code never reached or in a table.
    std::vector<uint32_t> inCode;
    for (const uint32_t at : pe.relocations)
        if (image.isCode(at))
            inCode.push_back(at);
        else
            seed(read32(image, at) - image.base);
    follow();
    while (!scan.stopped && !inCode.empty()) {
        std::vector<uint32_t> left;
        for (const uint32_t at : inCode) {
            if (!holder[at]) {
                left.push_back(at);
                continue;
            }
            const uint32_t target = read32(image, at);
            const Instruction in = decode(holder[at] - 1);
            char operand[16];
            std::snprintf(operand, sizeof operand, "0x%x]", target);
            if (in.operands.find(operand) == std::string::npos)
                seed(target - image.base);
        }
        if (work.empty())
            break;
        inCode = std::move(left);
        follow();
    }

    // Swept from end to end, a byte on after anything that isn't an instruction.
    for (uint32_t rva = 0; rva < image.bytes.size() && !scan.stopped;) {
        if (!image.isCode(rva)) {
            ++rva;
            continue;
        }
        if (scan.sweptTotal >= InstructionScan::kMostInstructions) {
            scan.stopped = true;
            break;
        }
        const Instruction in = decode(rva);
        if (in.valid) {
            ++scan.sweptTotal;
            InstructionScan::Use &use = uses[size_t(in.set)];
            if (!use.swept++)
                use.firstSwept = in.address;
        }
        rva += uint32_t(in.size);
    }
    for (const InstructionScan::Use &use : uses)
        if (use.reached || use.swept)
            scan.uses.push_back(use);
    return scan;
}

} // namespace reluva::x86
