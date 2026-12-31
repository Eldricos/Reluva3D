// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/formats/font.h"

#include "common/bytes.h"
#include "common/stream.h"
#include "common/zip.h"

#include <algorithm>
#include <utility>

namespace reluva::tgb {

namespace {

constexpr uint32_t kVersion = 3;
constexpr uint32_t kLetterSize = 30;
constexpr uint32_t kMostPictures = 256;

uint32_t left(const SeekableReadStream &in) {
    return uint32_t(in.size() - in.pos());
}

// How long the PNG file at `data` is: up to the end of its last chunk. 0 if it's cut short.
uint32_t pngSize(const uint8_t *data, uint32_t size) {
    constexpr uint32_t kSignature = 8;
    constexpr uint32_t kAroundChunk = 12; // its size, its name and its checksum
    for (uint32_t at = kSignature; at <= size && size - at >= kAroundChunk;) {
        const uint32_t length = readBE32(data + at);
        if (length > size - at - kAroundChunk)
            return 0;
        const bool last = readBE32(data + at + 4) == tagBE('I', 'E', 'N', 'D');
        at += kAroundChunk + length;
        if (last)
            return at;
    }
    return 0;
}

bool inside(const Font::Letter &letter, const std::vector<image::Image> &pictures) {
    if (letter.picture < 0 || size_t(letter.picture) >= pictures.size())
        return false;
    const image::Image &picture = pictures[size_t(letter.picture)];
    return letter.x >= 0 && letter.y >= 0 && letter.width >= 0 && letter.height >= 0 && letter.x <= picture.w &&
           letter.y <= picture.h && letter.width <= picture.w - letter.x && letter.height <= picture.h - letter.y;
}

} // namespace

Error Font::read(const std::vector<uint8_t> &file) {
    *this = {};
    const Error result = readParts(file);
    if (result)
        *this = {};
    return result;
}

Error Font::readParts(const std::vector<uint8_t> &file) {
    MemoryReadStream in(file);
    if (in.readUint32LE() != kVersion || in.err())
        return Error::fail("Not a font of version " + std::to_string(kVersion));
    name = in.readFixedString(in.readByte());
    size = in.readSint32LE();
    in.readUint32LE(); // the character set: 0 in every file
    lineHeight = in.readSint32LE();
    foot = in.readSint32LE();
    in.readUint32LE(); // the height above the foot: the same as the one before
    depth = in.readSint32LE();
    const uint32_t letterCount = in.readUint32LE();
    if (in.err() || letterCount > left(in) / kLetterSize)
        return Error::fail("The font's letters are cut short");
    for (uint32_t n = 0; n < letterCount; n++) {
        Letter &letter = letters.emplace_back();
        letter.picture = in.readSint16LE();
        for (int *value :
             {&letter.x, &letter.y, &letter.width, &letter.height, &letter.across, &letter.up, &letter.advance})
            *value = in.readSint32LE();
    }

    const uint32_t pictureCount = in.readUint32LE();
    if (in.err() || pictureCount > kMostPictures)
        return Error::fail("The font's pictures are damaged");
    for (uint32_t n = 0; n < pictureCount; n++) {
        const auto start = file.begin() + in.pos();
        const uint32_t length = pngSize(file.data() + in.pos(), left(in));
        if (!length)
            return Error::fail("The font's pictures are cut short");
        if (Error err = image::decode({start, start + length}, pictures.emplace_back()))
            return err;
        in.skip(length);
    }
    for (const Letter &letter : letters)
        if (!inside(letter, pictures))
            return Error::fail("A letter of the font is outside its picture");

    in.skip(12); // where the next letter would be drawn: across, down, and in which picture
    firstCharacter = in.readUint32LE();
    const uint32_t lastCharacter = in.readUint32LE();
    const uint32_t packed = in.readUint32LE();
    constexpr uint32_t kMostCharacters = 0x10000;
    if (in.err() || packed != left(in) || lastCharacter < firstCharacter ||
        lastCharacter - firstCharacter >= kMostCharacters)
        return Error::fail("The font's characters are damaged");
    const uint32_t characters = lastCharacter - firstCharacter + 1;
    std::vector<uint8_t> bytes;
    if (Error err = inflateZlib(file.data() + in.pos(), packed, size_t(characters) * 4, bytes))
        return err;
    for (uint32_t n = 0; n < characters; n++) {
        const auto letter = int32_t(readBE32(bytes.data() + size_t(n) * 4));
        if (letter < -1 || letter >= int64_t(letters.size()))
            return Error::fail("A character of the font has a letter that isn't there");
        map.push_back(letter);
    }
    return Error::success();
}

void Font::addMissing(const Font &other) {
    constexpr uint32_t kCharacters = 256;
    if (!firstCharacter && map.size() >= kCharacters && std::find(map.begin(), map.end(), -1) == map.end())
        return;
    std::vector<int32_t> all(kCharacters, -1);
    const auto firstPicture = int(pictures.size());
    bool isPictureKept = false;
    for (uint32_t character = 0; character < kCharacters; character++) {
        if (const Letter *const own = letter(character)) {
            all[character] = int32_t(own - letters.data());
        } else if (const Letter *const found = other.letter(character)) {
            all[character] = -2 - int32_t(found - other.letters.data());
            isPictureKept = true;
        }
    }
    if (!isPictureKept)
        return;
    for (int32_t &place : all)
        if (place < -1) {
            letters.push_back(other.letters[size_t(-2 - place)]);
            letters.back().picture += firstPicture;
            place = int32_t(letters.size()) - 1;
        }
    pictures.insert(pictures.end(), other.pictures.begin(), other.pictures.end());
    firstCharacter = 0;
    map = std::move(all);
}

const Font::Letter *Font::letter(uint32_t character) const {
    if (character < firstCharacter || character - firstCharacter >= map.size())
        return nullptr;
    const int32_t found = map[character - firstCharacter];
    return found < 0 ? nullptr : &letters[size_t(found)];
}

} // namespace reluva::tgb
