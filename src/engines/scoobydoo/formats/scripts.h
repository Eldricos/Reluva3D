// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/formats/mmfw.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::scoobydoo {

/** One of the script file's classes: the kind of object an entry is. */
struct ScriptClass {
    std::string name;        // "LogicStatement", "Sequence", ...
    uint16_t recordSize = 0; // in bytes
};

/** One entry of the script file. */
struct ScriptEntry {
    std::string name;        // "theDigSiteScene"
    uint16_t classIndex = 0; // into ScriptFile::classes()
    uint32_t records = 0;    // how many of its class's records it holds
    uint32_t offset = 0;     // in the file
    uint32_t size = 0;       // in bytes: records × the record size, or more in an animation
};

/**
 * A picture or a sound in the resource files: its number, and its file by
 * the number at 0x18 in that file's header (10000 the hard disk's
 * `HD.MMP` and `HD.MMA`, 0 the CD's `Mummy.MMP` and `Mummy.MMA`).
 */
struct ResourceRef {
    uint16_t index = 0;
    uint16_t file = 0;
};

/** What one of an animation's layers shows from a frame on. */
struct AnimationLayerChange {
    uint16_t layer = 0;
    bool shown = false; // false: the layer is emptied
    int16_t x = 0;      // its point on the 640 by 480 screen, or from a character's own point in theirs
    int16_t y = 0;
    bool newPicture = false; // else it keeps the picture it had
    ResourceRef picture;
};

/**
 * Something an animation does at a frame besides drawing: kind 9 is a
 * sound, `value` its number and `extra` its file; 8 picks the channel the
 * next sound plays on, `value`, and how it is stopped first (0x407254);
 * 10 is a cue, `value`, told to what waits on the animation (0x4072e0);
 * 11 goes on to the frame with `value`'s mark, not the next (0x406c00).
 */
struct AnimationEvent {
    uint16_t kind = 0;
    uint16_t value = 0;
    uint16_t extra = 0;
};

/** One of an animation's frames. */
struct AnimationFrame {
    /** 0, or a numbered point a part of the animation starts at; kAnimationEnd on the last frame. */
    uint16_t mark = 0;
    /** How long it shows, in milliseconds, or kAnimationHold to wait until it's moved on. */
    uint16_t duration = 0;
    std::vector<AnimationLayerChange> layers;
    std::vector<AnimationEvent> events;
};

constexpr uint16_t kAnimationEnd = 32767;
constexpr uint16_t kAnimationHold = 0xffff;

/** An `Animation` entry, its records read as frames. */
struct ScriptAnimation {
    std::string name;    // as the entry's bytes after its records hold it
    uint16_t layers = 0; // layer numbers run from 0 to this, less 1
    uint16_t field2 = 0; // 0 to 4, its meaning not known
    std::vector<AnimationFrame> frames;
};

/**
 * `Mummy.mms`, the game's scripts: an MMFW resource file whose own table
 * names its classes and entries, and gives each entry's class and number
 * of records (docs/engines/scoobydoo/games/jinx/formats/mms.md). An entry is read as raw records; what their fields
 * mean is in docs/engines/scoobydoo/games/jinx/systems/scripts.md.
 */
class ScriptFile {
public:
    /** Opens the file and reads its table, checking it against the entries. */
    Error open(const std::filesystem::path &path);

    const std::vector<ScriptClass> &classes() const { return _classes; }
    const std::vector<ScriptEntry> &entries() const { return _entries; }
    /** The class of entry `index`. */
    const ScriptClass &classOf(size_t index) const { return _classes[_entries[index].classIndex]; }
    /** The index of the entry named `name` (in any case), or -1. */
    int find(const std::string &name) const;
    /**
     * Whether entry `index` is just its records: all are but the
     * animations and one splash screen, which hold more.
     */
    bool wholeRecords(size_t index) const;

    /** Entry `index`'s bytes. */
    Error read(size_t index, std::vector<uint8_t> &out) const { return _file.read(index, out); }
    /**
     * Entry `index`'s bytes after its records: an animation's name, or
     * the splash screen's films' names, each ending in a zero byte.
     */
    Error readExtra(size_t index, std::vector<uint8_t> &out) const;
    /** Entry `index`, which must be an `Animation`, as frames. */
    Error readAnimation(size_t index, ScriptAnimation &out) const;

    /**
     * The entry a record's 32-bit field names, or -1: references are
     * minus the entry's number. For a field that may not be a reference
     * at all: -1 fills many fields that aren't, so it's taken for none,
     * and entry 1 is never taken to be named.
     */
    int reference(uint32_t value) const;
    /**
     * The same for a field known to name an entry: -1 there is entry 1,
     * `Daphne_A`, as `daphneAAvatar` names her animation.
     */
    int entryNamed(uint32_t value) const { return value == 0xffffffffu && _entries.size() > 1 ? 1 : reference(value); }
    /**
     * The same for a 16-bit field, as the boat puzzle's piles of fish and
     * barrels name the gang's animations: minus the number in 16 bits.
     */
    int reference16(uint16_t value) const { return reference(uint32_t(int32_t(int16_t(value)))); }
    /**
     * Record `record` of entry `index`, whose bytes are `data`, as 16-bit
     * numbers, with the references written as "@" and the entries they
     * name: a 32-bit one where it fits, else a 16-bit one.
     */
    std::string recordText(size_t index, const std::vector<uint8_t> &data, uint32_t record) const;

private:
    ResourceFile _file;
    std::vector<ScriptClass> _classes;
    std::vector<ScriptEntry> _entries;
};

} // namespace reluva::scoobydoo
