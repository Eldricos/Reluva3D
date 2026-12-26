// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace reluva::terraglyph {

/** The unit the art file is laid out in. */
constexpr uint32_t kArtBlock = 0x800;

/** What a name in the art file's directory is of: its key's top four bits. */
enum class ArtKind : uint8_t {
    kRoom = 1,
    kObject = 2,
    kAnimation = 3,
};

/** A name in the directory (docs/engines/terraglyph/formats/art.md, The directory). */
struct ArtName {
    uint32_t key = 0;
    std::string name;

    ArtKind kind() const { return ArtKind(key >> 28); }
    /** A room's or an object's number: the block it's in. */
    uint32_t index() const { return key & 0x0fffffff; }
    /**
     * An animation's object's number, but for its ninth bit: that is ORed
     * into the kind's, so objects n and n + 256 give the same key.
     * ArtFile::ownerOf settles which.
     */
    uint32_t ownerLow() const { return (key >> 20) & 0xff; }
    /** An animation's number in its object. */
    uint32_t number() const { return key & 0xfffff; }
};

/** A picture: 16-bit 5-6-5 pixels, rows top to bottom; 0 is see-through. */
struct ArtFrame {
    uint16_t width = 0;
    uint16_t height = 0;
    std::vector<uint16_t> pixels;

    /** As RGBA; with `keyed`, pixel 0 see-through, else black. */
    image::Image toImage(bool keyed = true) const;
};

/** A picture placed: where it goes from the object's point, and which frame. */
struct ArtCel {
    bool blank = false; // an 8-byte record: nothing shown
    int16_t x = 0;
    int16_t y = 0;
    uint32_t frame = 0; // the frame's offset in the block
};

/** One step of an animation. */
struct ArtStep {
    uint32_t cel = 0;  // the record it shows, from the object's
    uint32_t area = 0; // the offset of its hit area, or 0
};

struct ArtAnimation {
    uint16_t flags = 0;
    std::vector<ArtStep> steps;
};

/** A hit area: a box, and the points of its outline, from the object's point. */
struct ArtArea {
    int16_t left = 0;
    int16_t top = 0;
    int16_t width = 0;
    int16_t height = 0;
    std::vector<std::pair<int16_t, int16_t>> points;
};

/** An object's block, its parts read; its frames decoded when asked. */
struct ArtObject {
    std::vector<ArtAnimation> animations;
    std::vector<ArtCel> cels;
    std::vector<ArtArea> areas;
    std::vector<uint32_t> frames; // offsets in the block
    std::vector<uint8_t> data;    // the block

    /** The frame at `offset` in the block, decoded. */
    Error frame(uint32_t offset, ArtFrame &out) const;
};

/** An object as a room places it. */
struct ArtPlacement {
    std::string object;
    std::string animation; // what it shows first
    int16_t x = 0;
    int16_t y = 0;
    uint32_t layer = 0;
};

/** A room's block: its size, what's in it, and its background. */
struct ArtRoom {
    uint16_t width = 0;
    uint16_t height = 0;
    std::vector<ArtPlacement> placements;
    uint32_t background = 0; // the frame's offset in the block
    std::vector<uint8_t> data;

    Error backgroundFrame(ArtFrame &out) const;
};

/**
 * `TGIFILE.ART`: a 128 KB header with the rooms' and the objects' blocks
 * and a directory of names, then the blocks. The file is kept by its
 * path; blocks are read when asked.
 */
class ArtFile {
public:
    /** Reads the header, and checks its blocks against the file's size. */
    Error open(const std::filesystem::path &path);

    /** Where each room's or object's block is, and how long, in kArtBlock. */
    struct Block {
        uint32_t start = 0;
        uint32_t length = 0;
    };
    const std::vector<Block> &rooms() const { return _rooms; }
    const std::vector<Block> &objects() const { return _objects; }
    const std::vector<ArtName> &names() const { return _names; }
    /** The directory's name for a room's or an object's number, or "". */
    std::string nameOf(ArtKind kind, uint32_t index) const;
    /** The name in the directory, in any case, or nullptr. */
    const ArtName *find(const std::string &name) const;
    /**
     * An animation's object: of the two its key allows, the one whose name
     * begins the animation's, as `OBJ_KST_KNIGHT1`'s `ANIM_KST_KNIGHT1WALKS`.
     * @return Its number, or -1 if neither's does.
     */
    int ownerOf(const ArtName &animation) const;
    /** The directory's name for an object's animation, or "". */
    std::string animationName(uint32_t object, uint32_t number) const;

    Error readRoom(size_t index, ArtRoom &out) const;
    Error readObject(size_t index, ArtObject &out) const;

private:
    Error readBlock(const Block &block, std::vector<uint8_t> &out) const;

    std::filesystem::path _path;
    std::vector<Block> _rooms;
    std::vector<Block> _objects;
    std::vector<ArtName> _names;
};

/** Decodes the frame at `offset` in a block (formats/art.md, The frames). */
Error decodeArtFrame(const std::vector<uint8_t> &block, uint32_t offset, ArtFrame &out);

} // namespace reluva::terraglyph
