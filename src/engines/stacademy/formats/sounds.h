// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>

namespace reluva::stacademy {

/**
 * Decodes one of the game's sounds (`.ACM`, `.SCM`), an Interplay ACM
 * sound, most behind a header with its start again unpacked
 * (docs/engines/stacademy/formats/sounds.md).
 */
Error decodeGameSound(const uint8_t *data, size_t size, audio::Sound &out);

} // namespace reluva::stacademy
