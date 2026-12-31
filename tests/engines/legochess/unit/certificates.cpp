// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Chess's unit tests: keeping its printed certificates as pictures.
//
//   reluva-tests legochess.unit.certificates

#include "common/stream.h"
#include "engines/legochess/host/certificates.h"
#include "image/image.h"

#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <vector>

using namespace reluva;
using namespace reluva::legochess;

namespace {

void testKept(const std::filesystem::path &tmp) {
    const auto folder = tmp / "saves" / "certificates";
    std::filesystem::path file;
    CHECK(!keepCertificate(folder, {0x112233, 0xffffff}, 2, 1, file));
    CHECK(file == folder / "certificate-1.png");
    std::vector<uint8_t> data;
    image::Image picture;
    CHECK(readFile(file, data) && !image::decode(data, picture));
    CHECK(picture.w == 2 && picture.h == 1);
    CHECK(picture.rgba == std::vector<uint8_t>({0x11, 0x22, 0x33, 255, 255, 255, 255, 255}));

    // The next beside it; and a gap filled.
    CHECK(!keepCertificate(folder, {0}, 1, 1, file) && file == folder / "certificate-2.png");
    std::filesystem::remove(folder / "certificate-1.png");
    CHECK(!keepCertificate(folder, {0}, 1, 1, file) && file == folder / "certificate-1.png");

    // A file where the folder should be.
    CHECK(writeFile(tmp / "taken", {1}));
    CHECK(keepCertificate(tmp / "taken", {0}, 1, 1, file));
}

const reluva::test::Suite kSuite("legochess.unit.certificates", {{"kept as pictures", testKept}});

} // namespace
