// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/transition.h"

#include "engines/director/formats/chunk_reader.h"

namespace reluva::director {

Error readTransition(std::span<const uint8_t> details, Transition &out) {
    ChunkReader reader(details);
    reader.skip(1);
    out.chunk = reader.byte();
    out.kind = reader.byte();
    reader.skip(1);
    out.milliseconds = reader.u16();
    return reader.failed() ? Error::fail("is damaged") : Error::success();
}

} // namespace reluva::director
