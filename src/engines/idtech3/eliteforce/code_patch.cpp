// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/eliteforce/code_patch.h"

#include "common/content_patch.h"
#include "common/sha256.h"

namespace reluva::idtech3::eliteforce {

Error patchModule(x86::Cpu &cpu, const x86::Win32Process::Module &module, std::string_view program,
                  const std::vector<uint8_t> &file, const std::vector<ContentApprovedPatch> &patches,
                  const std::function<void(const std::string &)> &say) {
    Sha256 hash;
    hash.update(file.data(), file.size());
    const std::string digest = hash.hexDigest();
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

} // namespace reluva::idtech3::eliteforce
