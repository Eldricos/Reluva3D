// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/crypto.h"
#include "common/types.h"
#include "image/image.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

// The game's encrypted pictures (.xpng), and the key they and its saves
// are encrypted with
// (docs/engines/tgb/games/majestymanor/formats/xpng.md).

namespace reluva::tgb {

/** The key, made from the text the game's program has it as. */
Error readCipherKey(const std::vector<uint8_t> &program, crypto::Key &key);
/** The same, from the program in the game's folder. */
Error findCipherKey(const std::filesystem::path &game, crypto::Key &key);

/** Decrypts a file; false, `data` untouched, if its size isn't one an encrypted file can have. */
bool decrypt(const crypto::Key &key, std::vector<uint8_t> &data);

/** Decodes a picture, encrypted or plain, told apart by its contents. */
Error decodePicture(std::vector<uint8_t> file, const std::optional<crypto::Key> &key, image::Image &out);

} // namespace reluva::tgb
