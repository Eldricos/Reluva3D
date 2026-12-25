// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/talk_table.h"

#include "common/bytes.h"
#include "common/stream.h"

#include <bit>
#include <cstring>

namespace reluva::odyssey {

namespace {

constexpr size_t kHeaderSize = 20;
constexpr size_t kEntrySize = 40;
constexpr size_t kResRefSize = 16;
constexpr uint32_t kIndexMask = 0x00ffffff; // the program drops a reference's top 8 bits (0x41dea9)

} // namespace

void TalkTable::clear() {
    _bytes.clear();
    _language = 0;
    _count = 0;
    _textAt = 0;
}

Error TalkTable::load(std::vector<uint8_t> bytes) {
    clear();
    if (bytes.size() < kHeaderSize || std::memcmp(bytes.data(), "TLK ", 4) != 0)
        return Error::fail("not a talk table: no TLK signature");
    // The program checks only the signature (0x41d516), and reads 36-byte
    // entries, with no sound length, for any version but this one (0x41dea1).
    // No such table is known.
    if (std::memcmp(bytes.data() + 4, "V3.0", 4) != 0)
        return Error::fail("not a talk table Reluva reads: version " +
                           std::string(reinterpret_cast<const char *>(bytes.data()) + 4, 4) + ", not V3.0");

    auto bad = [](const std::string &why) { return Error::fail("bad talk table: " + why); };
    const uint32_t count = readLE32(&bytes[12]);
    const uint32_t textAt = readLE32(&bytes[16]);
    if (uint64_t(count) * kEntrySize > bytes.size() - kHeaderSize)
        return bad(std::to_string(count) + " entries run past the end");
    if (textAt > bytes.size())
        return bad("its text starts past the end");
    // Every entry's, with text or not: in dialog.tlk those without have none.
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *entry = &bytes[kHeaderSize + size_t(i) * kEntrySize];
        if (uint64_t(textAt) + readLE32(entry + 28) + readLE32(entry + 32) > bytes.size())
            return bad("string " + std::to_string(i) + "'s text runs past the end");
    }
    _bytes = std::move(bytes);
    _language = readLE32(&_bytes[8]);
    _count = count;
    _textAt = textAt;
    return Error::success();
}

Error TalkTable::open(const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes)) {
        clear();
        return Error::fail("Can't read " + path.string());
    }
    if (Error err = load(std::move(bytes)))
        return Error::fail(path.string() + ": " + err.message);
    return Error::success();
}

TalkTable::Entry TalkTable::entry(uint32_t index) const {
    const uint8_t *e = &_bytes[kHeaderSize + size_t(index) * kEntrySize];
    Entry out;
    out.flags = readLE32(e);
    const char *sound = reinterpret_cast<const char *>(e + 4);
    out.sound.assign(sound, strnlen(sound, kResRefSize));
    out.volumeVariance = readLE32(e + 20);
    out.pitchVariance = readLE32(e + 24);
    out.text =
        std::string_view(reinterpret_cast<const char *>(_bytes.data()) + _textAt + readLE32(e + 28), readLE32(e + 32));
    out.soundLength = std::bit_cast<float>(readLE32(e + 36));
    return out;
}

// The program looks a reference up in each talk table it has loaded in turn,
// passing over one that hasn't it (0x41ddf0); this is the one table's part.
TalkTable::String TalkTable::fetch(uint32_t strref) const {
    String out;
    if (strref == kNoStrRef) {
        out.found = true; // as the program reports it (0x41e135)
        return out;
    }
    const uint32_t index = strref & kIndexMask;
    if (index >= _count)
        return out;
    const Entry e = entry(index);
    if (e.flags & kTLKMissing)
        return out; // passed over, as if the table hadn't it (0x41defc)
    out.found = true;
    if (e.flags & kTLKTextPresent)
        out.text = e.text;
    if (e.flags & kTLKSoundPresent)
        out.sound = e.sound;
    if (e.flags & kTLKSoundLengthPresent)
        out.soundLength = e.soundLength;
    return out;
}

} // namespace reluva::odyssey
