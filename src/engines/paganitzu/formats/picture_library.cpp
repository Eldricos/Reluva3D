// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/formats/picture_library.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "image/image.h"
#include "image/pcx.h"

#include <algorithm>
#include <utility>

namespace reluva::paganitzu {

namespace {

constexpr std::string_view kMark = "pcxLib";
constexpr size_t kHeaderSize = 122;
constexpr size_t kEntrySize = 84;
constexpr size_t kNameAt = 1; // in an entry, "SKULLE  .PCC" and a 0
constexpr size_t kNameSize = 13;
constexpr size_t kSizeAt = 14;
constexpr size_t kPcxBitsAt = 3; // a pixel, in each plane

} // namespace

Error PictureLibrary::open(std::vector<uint8_t> file) {
    _file = std::move(file);
    _entries.clear();
    if (_file.size() < kHeaderSize || !std::equal(kMark.begin(), kMark.end(), _file.begin()))
        return Error::fail("isn't a picture library");
    for (size_t at = kHeaderSize; at < _file.size();) {
        if (_file.size() - at < kEntrySize)
            return Error::fail("ends inside picture " + std::to_string(_entries.size()));
        Entry entry;
        for (size_t i = 0; i < kNameSize && _file[at + kNameAt + i]; ++i)
            if (_file[at + kNameAt + i] != ' ')
                entry.name += char(_file[at + kNameAt + i]);
        entry.offset = at + kEntrySize;
        entry.size = readLE32(&_file[at + kSizeAt]);
        if (entry.size > _file.size() - entry.offset)
            return Error::fail("ends inside " + entry.name);
        at = entry.offset + entry.size;
        _entries.push_back(std::move(entry));
    }
    return Error::success();
}

const PictureLibrary::Entry *PictureLibrary::find(std::string_view name) const {
    const auto entry =
        std::ranges::find_if(_entries, [&](const Entry &e) { return fs::toLower(e.name) == fs::toLower(name); });
    return entry == _entries.end() ? nullptr : &*entry;
}

Error PictureLibrary::read(const Entry &entry, Surface &out) const {
    out = {};
    image::Image picture;
    std::vector<uint8_t> indices;
    if (Error err = image::decodePcx(_file.data() + entry.offset, entry.size, picture, &indices))
        return Error::fail(entry.name + ": " + err.message);
    if (indices.empty())
        return Error::fail(entry.name + ": a picture of too many colours");
    out.create(picture.w, picture.h, PixelFormat::kCLUT8);
    out.pixels = std::move(indices);
    return Error::success();
}

bool PictureLibrary::isCga(const Entry &entry) const {
    return entry.size > kPcxBitsAt && _file[entry.offset + kPcxBitsAt] == 2;
}

} // namespace reluva::paganitzu
