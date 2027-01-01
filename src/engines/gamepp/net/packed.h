// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/net/link.h"
#include "engines/gamepp/snapshot.h"

#include "common/stream.h"

namespace reluva::gamepp {

/** What another copy of the game is told, as bytes: anything a Snapshot can keep. */
template<typename T>
Bytes packed(const T &value) {
    MemoryWriteStream out;
    Serializer to(nullptr, &out);
    Snapshot s(to);
    T copy = value;
    s(copy);
    return out.data();
}

/** @return False, for bytes that aren't one of these, whole and with nothing after it: anyone can send them. */
template<typename T>
bool unpack(const Bytes &bytes, T &value) {
    MemoryReadStream in(bytes);
    Serializer from(&in, nullptr);
    Snapshot s(from);
    s(value);
    return !s.failed() && in.pos() == in.size();
}

} // namespace reluva::gamepp
