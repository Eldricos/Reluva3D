// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/formats/picture.h"

#include "common/fs.h"
#include "common/pe.h"
#include "common/stream.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace reluva::tgb {

namespace {

constexpr std::array<uint8_t, 8> kPngSignature = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};

bool isPng(const std::vector<uint8_t> &file) {
    return file.size() >= kPngSignature.size() && std::equal(kPngSignature.begin(), kPngSignature.end(), file.begin());
}

} // namespace

Error readCipherKey(const std::vector<uint8_t> &program, crypto::Key &key) {
    PeImage image;
    if (Error err = parsePe(program, image))
        return err;
    constexpr uint32_t kKeyText = 0x283344; // from the image's base (0x683344)
    constexpr size_t kLongest = 256;
    const int64_t offset = image.fileOffset(kKeyText);
    if (offset < 0 || uint64_t(offset) >= program.size())
        return Error::fail("The program isn't one whose pictures' key is known");
    const uint8_t *text = program.data() + offset;
    const size_t room = std::min(program.size() - size_t(offset), kLongest);
    const auto *end = static_cast<const uint8_t *>(std::memchr(text, 0, room));
    if (!end || end == text || !std::all_of(text, end, [](uint8_t c) { return c >= ' ' && c < 0x7f; }))
        return Error::fail("The program isn't one whose pictures' key is known");
    key = crypto::sha256(text, size_t(end - text));
    return Error::success();
}

Error findCipherKey(const std::filesystem::path &game, crypto::Key &key) {
    const auto path = fs::findFile(game, "GHOST Hunters.exe");
    std::vector<uint8_t> program;
    if (!path || !readFile(*path, program))
        return Error::fail("GHOST Hunters.exe, which has the pictures' key, can't be read");
    return readCipherKey(program, key);
}

bool decrypt(const crypto::Key &key, std::vector<uint8_t> &data) {
    return !data.empty() && crypto::decryptAes256Cbc(key, {}, data.data(), data.size());
}

Error decodePicture(std::vector<uint8_t> file, const std::optional<crypto::Key> &key, image::Image &out) {
    out = {};
    if (!isPng(file)) {
        if (!key)
            return Error::fail("The picture is encrypted, and there's no key for it");
        if (!decrypt(*key, file) || !isPng(file))
            return Error::fail("Not a picture, or not one with this game's key");
    }
    return image::decode(file, out);
}

} // namespace reluva::tgb
