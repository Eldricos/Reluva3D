// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/crypto.h"
#include "engines/tgb/script/machine.h"

#include <optional>

namespace reluva::tgb {

/** Gives the scripts `Cipher`, which encrypts and decrypts their saves. Without a key it does neither. */
void addCipher(Machine &machine, std::optional<crypto::Key> key);

} // namespace reluva::tgb
