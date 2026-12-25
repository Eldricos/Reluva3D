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

/** A picture as the game's files hold it: `colors` row by row, `w` a row. */
inline std::vector<uint8_t> makeNoidPicture(int w, const std::vector<uint8_t> &colors) {
    MemoryWriteStream out;
    const int h = int(colors.size()) / w;
    out.writeUint16LE(uint16_t(w - 1));
    out.writeUint16LE(uint16_t(h - 1));
    for (int y = 0; y < h; ++y)
        for (int bit = 8; bit; bit >>= 1)
            for (int x = 0; x < w; x += 8) {
                uint8_t eight = 0;
                for (int i = 0; i < 8 && x + i < w; ++i)
                    eight = uint8_t(eight | (colors[size_t(y * w + x + i)] & bit ? 0x80 >> i : 0));
                out.writeByte(eight);
            }
    out.writeUint16LE(0);
    return out.data();
}

/** A sprite's mask: `clear` as its pixels are, `w` a row, in the room its height asks for. */
inline std::vector<uint8_t> makeNoidMask(int w, const std::vector<uint8_t> &clear) {
    const int rowSize = (w + 7) / 8;
    const int h = int(clear.size()) / w;
    const int blockH = (h + 3) / 4;
    MemoryWriteStream out;
    out.writeUint16LE(uint16_t(w - 1));
    out.writeUint16LE(uint16_t(blockH - 1));
    std::vector<uint8_t> rows(size_t(rowSize * 4 * blockH));
    for (size_t i = 0; i < clear.size(); ++i)
        if (clear[i])
            rows[i / size_t(w) * size_t(rowSize) + i % size_t(w) / 8] |= uint8_t(0x80 >> (i % size_t(w) % 8));
    out.write(rows.data(), uint32_t(rows.size()));
    out.writeUint16LE(0);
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
