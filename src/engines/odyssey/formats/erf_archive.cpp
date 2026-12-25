// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/erf_archive.h"

#include "common/bytes.h"
#include "engines/odyssey/formats/resource_type.h"

#include <cstring>

namespace reluva::odyssey {

Error ERFArchive::open(const std::filesystem::path &path) {
    Error err = load(path);
    if (err) {
        reset(path);
        _signature.clear();
        _strings.clear();
        _buildYear = _buildDay = _descriptionStrRef = 0;
    }
    return err;
}

Error ERFArchive::load(const std::filesystem::path &path) {
    reset(path);
    _strings.clear();
    auto bad = [&](const std::string &why) { return Error::fail(path.generic_string() + ": " + why); };

    uint64_t fileBytes = 0;
    if (Error err = fileSize(path, fileBytes))
        return err;
    if (fileBytes < kERFHeaderSize)
        return bad("too short for an ERF archive's header: " + std::to_string(fileBytes) + " bytes of " +
                   std::to_string(kERFHeaderSize));
    std::vector<uint8_t> header;
    if (Error err = readFileRange(path, 0, kERFHeaderSize, header))
        return err;
    const uint8_t *h = header.data();
    // Any of the three in any file. The program wants each only in the kind
    // of file it opens the name as (0x40e2a4): ERF for the texture packs,
    // MOD for the lip-sync files.
    if (std::memcmp(h, "ERF ", 4) != 0 && std::memcmp(h, "MOD ", 4) != 0 && std::memcmp(h, "HAK ", 4) != 0)
        return bad("not an ERF archive: its signature is " + signatureText(h));
    if (std::memcmp(h + 4, "V1.0", 4) != 0)
        return bad("its version is " + signatureText(h + 4) + ", not \"V1.0\"");
    _signature.assign(reinterpret_cast<const char *>(h), 4);

    const uint32_t stringCount = readLE32(h + 8);
    const uint32_t stringBytes = readLE32(h + 12);
    const uint32_t count = readLE32(h + 16);
    const uint32_t stringsAt = readLE32(h + 20);
    const uint32_t keysAt = readLE32(h + 24);
    const uint32_t resourcesAt = readLE32(h + 28);
    _buildYear = readLE32(h + 32);
    _buildDay = readLE32(h + 36);
    _descriptionStrRef = readLE32(h + 40);

    if (uint64_t(stringsAt) + stringBytes > fileBytes)
        return bad("its descriptions run past the end");
    if (uint64_t(keysAt) + uint64_t(count) * kERFKeySize > fileBytes)
        return bad("its key list runs past the end");
    if (uint64_t(resourcesAt) + uint64_t(count) * kERFResourceSize > fileBytes)
        return bad("its resource list runs past the end");

    // As the program reads them (0x40e334): a language, a length, the text.
    std::vector<uint8_t> strings;
    if (Error err = readFileRange(path, stringsAt, stringBytes, strings))
        return err;
    for (size_t i = 0, at = 0; i < stringCount; ++i) {
        if (at + 8 > strings.size() || readLE32(&strings[at + 4]) > strings.size() - at - 8)
            return bad("its descriptions run past their " + std::to_string(stringBytes) + " bytes");
        const uint32_t length = readLE32(&strings[at + 4]);
        // data(), not [], as an empty last text starts at the block's end.
        _strings.push_back(
            {readLE32(&strings[at]), std::string(reinterpret_cast<const char *>(strings.data() + at + 8), length)});
        at += 8 + size_t(length);
    }

    std::vector<uint8_t> keys;
    std::vector<uint8_t> resources;
    if (Error err = readFileRange(path, keysAt, size_t(count) * kERFKeySize, keys))
        return err;
    if (Error err = readFileRange(path, resourcesAt, size_t(count) * kERFResourceSize, resources))
        return err;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *k = &keys[size_t(i) * kERFKeySize];
        Entry e;
        e.resref = readResRef(k);
        e.id = readLE32(k + 16);
        e.type = readLE16(k + 20);
        // The program finds a resource's offset and size by its id, not by
        // its place in the key list (0x40e49e); they're the same in every file.
        if (e.id >= count)
            return bad(resourceName(e.resref, e.type) + "'s id, " + std::to_string(e.id) +
                       ", is past the resource list's " + std::to_string(count));
        const uint8_t *r = &resources[size_t(e.id) * kERFResourceSize];
        e.offset = readLE32(r);
        e.size = readLE32(r + 4);
        if (uint64_t(e.offset) + e.size > fileBytes)
            return bad(resourceName(e.resref, e.type) + " runs past the end");
        add(std::move(e));
    }
    return Error::success();
}

} // namespace reluva::odyssey
