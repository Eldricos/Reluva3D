// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid's packed files, whole and damaged.

#include "engines/noid/formats/packed.h"
#include "tests/engines/noid/install.h"
#include "tests/support/test.h"

#include <initializer_list>

using namespace reluva;
using namespace reluva::noid;

namespace {

void testUnpack(const std::filesystem::path &) {
    const std::vector<uint8_t> data = test::toBytes("pizza, pizza, pizza, and one more pizza");
    std::vector<uint8_t> out;
    // The kinds a zip's flags name; the game has only the first, once with bit 15.
    for (const uint16_t flags : std::initializer_list<uint16_t>{0, 0x8000, 2, 4, 6}) {
        std::vector<uint8_t> packed = test::packForNoid(data, flags);
        PackedHeader header;
        CHECK(readPackedHeader(packed, header) && header.flags == flags && header.size == data.size());
        CHECK(header.packedSize + PackedHeader::kSize == packed.size());
        packed.push_back(1); // what follows isn't its own
        CHECK(!unpack(packed, out) && out == data);
    }

    const std::vector<uint8_t> packed = test::packForNoid(data);
    CHECK(unpack(std::span(packed).first(packed.size() - 1), out).message == "cut short");
    CHECK(unpack(std::span(packed).first(15), out) && unpack({}, out));
    std::vector<uint8_t> damaged = packed;
    damaged[12] ^= 1; // the CRC-32
    CHECK(unpack(damaged, out).message == "damaged");
    damaged = packed;
    damaged[0] = 8;
    PackedHeader header;
    CHECK(unpack(damaged, out) && !readPackedHeader(damaged, header));
}

void testBank(const std::filesystem::path &) {
    const std::vector<std::vector<uint8_t>> parts = {test::toBytes("one"), test::toBytes("two two two two")};
    std::vector<uint8_t> bank = test::makeNoidBank(parts);
    std::vector<std::vector<uint8_t>> out;
    CHECK(!unpackBank(bank, out) && out == parts);
    CHECK(unpackBank(std::span(bank).first(bank.size() - 1), out).message == "part 1 is cut short");
    bank[5] = 0xff; // the second part, past the end
    CHECK(unpackBank(bank, out));
    CHECK(unpackBank({}, out) && unpackBank(std::vector<uint8_t>{0, 0}, out) &&
          unpackBank(std::vector<uint8_t>{9, 0, 1}, out));
}

} // namespace

static const test::Suite kSuite("noid.unit.packed", {{"unpack", testUnpack}, {"bank", testBank}});
