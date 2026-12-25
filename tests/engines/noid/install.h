// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid's files made up for tests: none of what's in them is the
// game's.

#pragma once

#include "common/bytes.h"
#include "common/stream.h"
#include "tests/support/implode.h"
#include "tests/support/zip_writer.h"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace reluva::test {

/** `data` packed as the game's files are, with `flags` in its header. */
inline std::vector<uint8_t> packForNoid(const std::vector<uint8_t> &data, uint16_t flags = 0) {
    const std::vector<uint8_t> packed = implode(data, {(flags & 2) != 0, (flags & 4) != 0});
    MemoryWriteStream out;
    out.writeUint16LE(6);
    out.writeUint16LE(flags);
    out.writeUint32LE(uint32_t(packed.size()));
    out.writeUint32LE(uint32_t(data.size()));
    out.writeUint32LE(crc32(data.data(), data.size()));
    out.write(packed.data(), uint32_t(packed.size()));
    return out.data();
}

/** A bank of parts, as `MDIDF.BIN` is. */
inline std::vector<uint8_t> makeNoidBank(const std::vector<std::vector<uint8_t>> &parts) {
    MemoryWriteStream out;
    MemoryWriteStream body;
    out.writeUint16LE(uint16_t(parts.size()));
    for (const auto &part : parts) {
        out.writeUint16LE(uint16_t(2 + parts.size() * 2 + body.size()));
        const std::vector<uint8_t> packed = packForNoid(part);
        body.write(packed.data(), uint32_t(packed.size()));
    }
    out.write(body.data().data(), body.size());
    return out.data();
}

/** A DOS program that's only a header and zeros, `size` bytes long. */
inline std::vector<uint8_t> makeDosProgram(size_t size) {
    std::vector<uint8_t> program(size, 0);
    program[0] = 'M';
    program[1] = 'Z';
    writeLE16(&program[2], uint16_t(size % 512));
    writeLE16(&program[4], uint16_t((size + 511) / 512));
    return program;
}

/** An install Reluva takes for an unknown release of the game. */
inline void makeNoid(const std::filesystem::path &dir) {
    writeFile(dir / "NOID.EXE", makeDosProgram(1300));
    writeFile(dir / "man.xxz", packForNoid(toBytes("a man, a man, a man with a pizza"), 0x8000));
    writeFile(dir / "NOID.XXZ", packForNoid(toBytes("a noid, a noid, a noid with none")));
    writeFile(dir / "FONT.XYZ", packForNoid(toBytes("0123456789 0123456789")));
    writeFile(dir / "MDIDF.BIN", makeNoidBank({toBytes("instruments"), toBytes("la la la la la la")}));
}

} // namespace reluva::test
