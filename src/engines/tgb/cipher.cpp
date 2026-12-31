// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/cipher.h"

#include "engines/tgb/formats/picture.h"
#include "engines/tgb/script/files.h"

#include <memory>
#include <string_view>
#include <vector>

namespace reluva::tgb {

namespace {

constexpr size_t kBlock = 16;

} // namespace

void addCipher(Machine &machine, std::optional<crypto::Key> key) {
    machine.addClass("Cipher", "SimObject", [](Name name) { return std::make_unique<Object>(name); });
    // Each is given the file, a word that the program takes no notice of, and
    // the file to make.
    machine.addMethod("Cipher", "decryptFile", 3, 3, [key](Machine &m, Object &, const Arguments &a) -> Answer {
        std::optional<std::vector<uint8_t>> data = m.files().read(m.expandPath(a[0]));
        if (!key || !data || !decrypt(*key, *data))
            return false;
        return m.files().write(m.expandPath(a[2]), {reinterpret_cast<const char *>(data->data()), data->size()});
    });
    machine.addMethod("Cipher", "encryptFile", 3, 3, [key](Machine &m, Object &, const Arguments &a) -> Answer {
        std::optional<std::vector<uint8_t>> data = m.files().read(m.expandPath(a[0]));
        if (!key || !data)
            return false;
        // Made up with zeros, which are still there once it's decrypted.
        data->resize((data->size() + kBlock - 1) / kBlock * kBlock);
        if (!crypto::encryptAes256Cbc(*key, {}, data->data(), data->size()))
            return false;
        return m.files().write(m.expandPath(a[2]), {reinterpret_cast<const char *>(data->data()), data->size()});
    });
}

} // namespace reluva::tgb
