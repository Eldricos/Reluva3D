// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/sound.h"

#include "audio/voc.h"
#include "common/bytes.h"

namespace reluva::jedi {

namespace {

// iMUSE sets a Sound Blaster to the rate code 165 and mixes every sound as
// it comes, whatever rate its file gives (SB16.WDR 0xd8e).
constexpr int kRate = 1000000 / (256 - 165);

} // namespace

Error parseSound(const std::vector<uint8_t> &data, audio::Sound &out) {
    // DEFV0000.VOC, which has no bytes.
    if (data.empty()) {
        out = {};
        return Error::success();
    }
    if (!audio::isVoc(data))
        return Error::fail("not a Creative Voice file");
    // decodeVoc plays what there is of a file cut short; the game's own all
    // go on to the block that ends them.
    constexpr size_t kFirstBlockAt = 20;
    constexpr size_t kBlockHeaderSize = 4;
    for (size_t at = readLE16(&data[kFirstBlockAt]);;) {
        if (at >= data.size())
            return Error::fail("it ends before its last block");
        if (data[at] == 0)
            break;
        if (data.size() - at < kBlockHeaderSize)
            return Error::fail("it ends before its last block");
        at += kBlockHeaderSize + (readLE32(&data[at]) >> 8);
    }
    if (Error err = audio::decodeVoc(data, out))
        return err;
    out.rate = kRate;
    return Error::success();
}

} // namespace reluva::jedi
