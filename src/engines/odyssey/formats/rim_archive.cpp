// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/rim_archive.h"

#include "common/bytes.h"
#include "engines/odyssey/formats/resource_type.h"

#include <cstring>

namespace reluva::odyssey {

Error RIMArchive::open(const std::filesystem::path &path) {
    Error err = load(path);
    if (err) {
        reset(path);
        _word20 = 0;
    }
    return err;
}

Error RIMArchive::load(const std::filesystem::path &path) {
    reset(path);
    auto bad = [&](const std::string &why) { return Error::fail(path.generic_string() + ": " + why); };

    uint64_t fileBytes = 0;
    if (Error err = fileSize(path, fileBytes))
        return err;
    if (fileBytes < kRIMHeaderSize)
        return bad("too short for a RIM archive's header: " + std::to_string(fileBytes) + " bytes of " +
                   std::to_string(kRIMHeaderSize));
    std::vector<uint8_t> header;
    if (Error err = readFileRange(path, 0, kRIMHeaderSize, header))
        return err;
    const uint8_t *h = header.data();
    if (std::memcmp(h, "RIM ", 4) != 0)
        return bad("not a RIM archive: its signature is " + signatureText(h));
    if (std::memcmp(h + 4, "V1.0", 4) != 0)
        return bad("its version is " + signatureText(h + 4) + ", not \"V1.0\"");
    const uint32_t count = readLE32(h + 12);
    const uint32_t tableAt = readLE32(h + 16);
    _word20 = readLE32(h + 20);

    if (uint64_t(tableAt) + uint64_t(count) * kRIMEntrySize > fileBytes)
        return bad("its resource table runs past the end");
    std::vector<uint8_t> table;
    if (Error err = readFileRange(path, tableAt, size_t(count) * kRIMEntrySize, table))
        return err;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *p = &table[size_t(i) * kRIMEntrySize];
        Entry e;
        e.resref = readResRef(p);
        // A type is 16 bits elsewhere; the word's top half is 0 in every file.
        e.type = readLE16(p + 16);
        e.id = readLE32(p + 20);
        e.offset = readLE32(p + 24);
        e.size = readLE32(p + 28);
        if (uint64_t(e.offset) + e.size > fileBytes)
            return bad(resourceName(e.resref, e.type) + " runs past the end");
        add(std::move(e));
    }
    return Error::success();
}

} // namespace reluva::odyssey
