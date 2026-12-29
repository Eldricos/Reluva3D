// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/content_patch.h"

#include "common/content_patch.h"
#include "common/sha256.h"

#include <algorithm>

namespace reluva::x86 {

namespace {

Error applyEach(const std::vector<ContentApprovedPatch> &patches, std::string_view program,
                const std::vector<uint8_t> &file, const ContentPatchMemory &memory,
                const std::function<void(const std::string &)> &say) {
    Sha256 hash;
    hash.update(file.data(), file.size());
    const std::string digest = hash.hexDigest();
    for (const ContentApprovedPatch &approved : patches) {
        if (approved.program != program)
            continue;
        if (Error e = applyContentCodePatch(approved.patch, digest, memory))
            return Error::fail(approved.mod + ", " + approved.name + ": " + e.message);
        if (say)
            say("patched by " + approved.mod + ": " + approved.name + "\n");
    }
    return Error::success();
}

} // namespace

Error applyContentPatches(Cpu &cpu, const Win32Process::Module &module, std::string_view program,
                          const std::vector<uint8_t> &file, const std::vector<ContentApprovedPatch> &patches,
                          const std::function<void(const std::string &)> &say) {
    // Wrapping, so an address below the base it asks for stays out of the image.
    const uint32_t moved = module.base - uint32_t(module.image.imageBase);
    const auto inImage = [&](uint32_t address, size_t size) {
        const uint64_t offset = uint32_t(address + moved - module.base);
        return offset + size <= module.size;
    };
    // Through write8, so the cached and translated code of those bytes is
    // checked again before it next runs.
    const ContentPatchMemory memory{[&](uint32_t address, size_t size, std::vector<uint8_t> &out) {
                                        if (!inImage(address, size))
                                            return false;
                                        out.resize(size);
                                        for (size_t i = 0; i < size; ++i)
                                            out[i] = cpu.read8(address + moved + uint32_t(i));
                                        return true;
                                    },
                                    [&](uint32_t address, std::span<const uint8_t> bytes) {
                                        for (size_t i = 0; i < bytes.size(); ++i)
                                            cpu.write8(address + moved + uint32_t(i), bytes[i]);
                                    }};
    return applyEach(patches, program, file, memory, say);
}

Error applyContentPatches(Cpu16 &cpu, const NeLoader::Module &module, std::string_view program,
                          const std::vector<uint8_t> &file, const std::vector<ContentApprovedPatch> &patches,
                          const std::function<void(const std::string &)> &say) {
    // Its bytes in memory, if all of them are in one segment as loaded.
    const auto bytes = [&](uint32_t address, size_t size) -> uint8_t * {
        const uint32_t number = address >> 16;
        const uint32_t offset = address & 0xffff;
        if (number == 0 || number > module.selectors.size() || number > module.image.segments.size())
            return nullptr;
        const NeImage::Segment &segment = module.image.segments[number - 1];
        if (offset + size > std::max(segment.size, segment.memorySize))
            return nullptr;
        return cpu.at(farPointer(module.selectors[number - 1], uint16_t(offset)), uint32_t(size));
    };
    const ContentPatchMemory memory{[&](uint32_t address, size_t size, std::vector<uint8_t> &out) {
                                        const uint8_t *at = bytes(address, size);
                                        if (!at)
                                            return false;
                                        out.assign(at, at + size);
                                        return true;
                                    },
                                    [&](uint32_t address, std::span<const uint8_t> written) {
                                        // The interpreter keeps no decoded code, so this is all.
                                        std::ranges::copy(written, bytes(address, written.size()));
                                    }};
    return applyEach(patches, program, file, memory, say);
}

} // namespace reluva::x86
