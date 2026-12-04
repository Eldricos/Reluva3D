// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::sfc {

/**
 * The interface's pictures, `Assets/Sprites/sprites.q3`
 * (docs/engines/sfc/games/sfc2/formats/sprites-q3.md): images packed back
 * to back, each run-length coded in 16-bit RGB555 or with a palette of
 * its own, then a section of the interface's objects (screens, buttons,
 * lists, animations...), which refers to each image by its size and
 * offset. Every kind of object's fields are read, as the program reads
 * them; those whose use isn't known are checked and passed over.
 */
class SpriteArchive {
public:
    /** One image: where it is, and what its header says. */
    struct Image {
        uint32_t offset = 0; // of its header, from the file's start
        uint32_t size = 0;   // the header and all that follows it
        uint16_t width = 0;
        uint16_t height = 0;
        int16_t hotX = 0; // from its top left; the centre in most (what it's for is guessed)
        int16_t hotY = 0;
        uint8_t bits = 0; // 16 (RGB555) or 8 (its own palette)
        std::string name; // empty when no object names it
    };
    /** A group's child, placed from the group's origin. */
    struct Child {
        uint32_t id = 0; // the child's record
        int32_t x = 0;   // where its image's hot spot goes, or its own origin
        int32_t y = 0;
        uint32_t depth = 0; // higher is further back
    };
    /**
     * The text an object shows: a button's label, or a text field the
     * program fills in.
     */
    struct Text {
        std::string key;     // a label's key in the game's text tables, or the connection that fills a text field
        uint8_t size = 0;    // the font's height in pixels; 0 for the default
        uint8_t align = 0;   // 1, 2 or 3: left, centre, right (guessed); 0 for the default
        uint16_t colour = 0; // RGB555; 0 for the default
    };
    /** One record of the objects' section. */
    struct Object {
        uint16_t kind = 0;           // kKind...
        uint32_t id = 0;             // 1, 2, 3... in the file's order
        std::string name;            // may be empty
        std::string className;       // the program's class for it ("SFCPushBtn"); empty for an image's and many others
        uint32_t offset = 0;         // of the record, from the file's start
        uint32_t size = 0;           // to the next record, or the file's end
        bool read = false;           // its fields read to its end; if not, only those above are set
        int32_t image = -1;          // kKindImage: its index in images()
        std::vector<Child> children; // kKindScreen and kKindButtonGroup
        /**
         * kKindButton and kKindPicture: image records (kind 1) for its
         * states, its pressed look and its disabled look (the last two
         * often empty; what the states are depends on its class).
         */
        std::vector<uint32_t> frames[3];
        /**
         * Every kind but an image, a text field and a rectangle: named
         * values (only `player` in the 1.0 files), and a script for the
         * program's interpreter, big-endian, run when a screen opens
         * (guessed).
         */
        std::vector<std::pair<std::string, uint32_t>> properties;
        std::vector<uint8_t> script;
        /** Its size, where the record gives one (kinds 9, 11, 15, 21 and 25). */
        uint16_t width = 0;
        uint16_t height = 0;
        /**
         * What the program connects it to (`Starfleet.mapup`), where it has
         * one; a text field's is its text's key.
         */
        std::string connection;
        Text text;          // kKindButton, kKindEdit, kKindPicture and kKindText
        uint16_t flags = 0; // kKindButton and kKindPicture; what each bit does isn't known
        uint32_t thumb = 0; // kKindScrollBar: an image's record, the next one in every file (its handle's, perhaps)
    };
    /** The kinds of record in the files. */
    ///@{
    static constexpr uint16_t kKindImage = 1;
    static constexpr uint16_t kKindScreen = 3; // a group: a screen, a panel, a set of icons
    static constexpr uint16_t kKindButton = 8;
    static constexpr uint16_t kKindEdit = 9;     // a box that's typed in: chat, a password
    static constexpr uint16_t kKindPicture = 10; // a picture, toggle or multi-state indicator
    static constexpr uint16_t kKindScrollBar = 11;
    static constexpr uint16_t kKindListBox = 15;
    static constexpr uint16_t kKindButtonGroup = 17;
    static constexpr uint16_t kKindText = 21;      // text the program fills in, or a label
    static constexpr uint16_t kKindRectangle = 25; // a place kept for something drawn there
    ///@}

    /** Reads the whole file and lists its images. */
    Error open(const std::filesystem::path &path);
    /** The same, from the file's bytes. */
    Error open(std::vector<uint8_t> data);

    /** The images, in the file's order. */
    const std::vector<Image> &images() const { return _images; }
    /** Where the objects' section starts. */
    uint32_t objectsOffset() const { return _objects; }
    /** The objects' records, in the file's order. */
    const std::vector<Object> &objects() const { return _records; }
    /** A record by its number; nullptr if there's none. */
    const Object *object(uint32_t id) const { return id >= 1 && id <= _records.size() ? &_records[id - 1] : nullptr; }

    /**
     * Draws an object as the interface would at rest, onto RGBA32 `out`
     * with its origin at (x, y): an image at its hot spot, a group's
     * children at their places, furthest first, a button or picture by
     * its first state's first image. Text the program fills in isn't
     * drawn. Fails only if an image it draws doesn't decode.
     */
    Error compose(uint32_t id, Surface &out, int x, int y) const;

    /**
     * An image as RGBA32: transparent where its runs skip pixels, opaque
     * elsewhere.
     */
    Error decode(const Image &image, Surface &out) const;

private:
    Error readObjects();
    void readFields(Object &o);
    Error compose(uint32_t id, Surface &out, int x, int y, int depth) const;

    std::vector<uint8_t> _data;
    std::vector<Image> _images;
    std::vector<Object> _records;
    uint32_t _objects = 0;
};

} // namespace reluva::sfc
