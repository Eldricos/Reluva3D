// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/formats/files.h"

#include "engines/paganitzu/formats/font.h"
#include "engines/paganitzu/formats/messages.h"
#include "engines/paganitzu/formats/picture_library.h"
#include "engines/paganitzu/formats/pictures.h"
#include "engines/paganitzu/formats/rooms.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace reluva::paganitzu {

namespace {

// By number, from .001 on.
///@{
using enum Content;
constexpr std::array kPart1{kProgram,     kProgram,     kFont,           kPictureLibrary, kMessages,    kPictureLibrary,
                            kRooms,       kCgaPictures, kPictureLibrary, kEgaPictures,    kCgaPictures, kEgaPictures,
                            kCgaPictures, kEgaPictures, kCgaPictures,    kEgaPictures};
constexpr std::array kPart2{kProgram,     kProgram,        kFont,        kPictureLibrary, kMessages,    kPictureLibrary,
                            kRooms,       kPictureLibrary, kEgaPictures, kEgaPictures,    kCgaPictures, kEgaPictures,
                            kCgaPictures, kEgaPictures,    kCgaPictures, kEgaPictures,    kCgaPictures, kEgaPictures,
                            kCgaPictures, kEgaPictures,    kCgaPictures};
constexpr std::array kPart3{kProgram,        kProgram,     kFont,           kPictureLibrary, kMessages,
                            kPictureLibrary, kRooms,       kPictureLibrary, kPictureLibrary, kEgaPictures,
                            kCgaPictures,    kEgaPictures, kCgaPictures,    kEgaPictures,    kCgaPictures,
                            kEgaPictures,    kCgaPictures, kProgram};
///@}

std::span<const Content> contents(int part) {
    if (part == 1)
        return kPart1;
    if (part == 2)
        return kPart2;
    return part == 3 ? std::span<const Content>(kPart3) : std::span<const Content>();
}

} // namespace

std::optional<Content> contentOf(int part, std::string_view extension) {
    constexpr size_t kLength = 4;
    if (extension.size() != kLength || extension[0] != '.')
        return std::nullopt;
    size_t number = 0;
    for (const char digit : extension.substr(1)) {
        if (digit < '0' || digit > '9')
            return std::nullopt;
        number = number * 10 + size_t(digit - '0');
    }
    const std::span<const Content> files = contents(part);
    return number >= 1 && number <= files.size() ? std::optional(files[number - 1]) : std::nullopt;
}

Error checkFile(Content content, std::span<const uint8_t> file) {
    switch (content) {
    case kProgram:
        return file.size() > 2 && file[0] == 'M' && file[1] == 'Z' ? Error::success() : Error::fail("isn't a program");
    case kFont:
        return Font().read(file);
    case kMessages:
        return Messages().read(file);
    case kRooms:
        return Rooms().read(file);
    case kEgaPictures:
    case kCgaPictures: {
        std::vector<Surface> pictures;
        return readPictures(file, content == kEgaPictures ? Display::kEga : Display::kCga, pictures);
    }
    case kPictureLibrary: {
        PictureLibrary library;
        if (Error err = library.open({file.begin(), file.end()}))
            return err;
        for (const PictureLibrary::Entry &entry : library.entries()) {
            Surface picture;
            if (Error err = library.read(entry, picture))
                return err;
        }
        return Error::success();
    }
    }
    return Error::success();
}

} // namespace reluva::paganitzu
