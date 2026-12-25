// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/system.h"
#include "common/types.h"
#include "engines/agi/formats/picture.h"
#include "engines/agi/formats/resources.h"
#include "engines/agi/formats/sound.h"
#include "engines/agi/formats/view.h"
#include "engines/agi/game/sound_output.h"
#include "graphics/draw.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// The pages of the AGI engine's data viewer (viewer.cpp). Each draws on an
// RGBA32 screen, over two lines of information at its foot.

namespace reluva::agi {

/** The viewer's screen; a picture is shown at twice its size on the original's. */
///@{
constexpr int kViewerWidth = 640;
constexpr int kInfoHeight = 28;
constexpr int kViewerHeight = 2 * kPictureHeight + kInfoHeight;
///@}

/** A filled rectangle on an RGBA32 surface, clipped to it. */
void fill(Surface &screen, Rect area, Color colour);
/** The information at the foot of the screen. */
void drawInfo(Surface &screen, std::string_view first, std::string_view second);

/** Part of the viewer, one shown at a time. */
class Page {
public:
    virtual ~Page() = default;

    /** What the window's title calls it. */
    virtual const char *name() const = 0;
    /** Whether the game has anything for it. */
    virtual bool empty() const = 0;
    /** Draws all of it. */
    virtual void draw(Surface &screen) = 0;
    /** A key pressed; whether it's to be drawn again. */
    virtual bool handleKey(uint32_t key) = 0;
    /** Lets time go by; whether it's to be drawn again. */
    virtual bool update(uint64_t /*nowMs*/) { return false; }
    /** Another page is to be shown. */
    virtual void leave() {}
};

/**
 * Which of a kind's resources a page shows.
 *   Left/Right: the one before or after   Page Up/Down: ten along
 *   Home/End: the first and the last
 */
class ResourceChoice {
public:
    /** Starts at the kind's first; `resources` must outlive it. */
    ResourceChoice(const Resources &resources, ResourceType type) : _resources(resources), _type(type) {}

    /** Whether there are none. */
    bool empty() const { return _resources.places(_type).empty(); }
    /** Goes to another if it's a key for that; whether it was. */
    bool handleKey(uint32_t key);
    /** Its bytes. */
    Error find(std::span<const uint8_t> &out) const;
    /** "picture 12 (3 of 49)". */
    std::string text() const;

private:
    const Resources &_resources;
    ResourceType _type;
    size_t _at = 0;
};

/**
 * The pictures, as the original draws them.
 *   P: the priorities, as colours   Up/Down: a step of the drawing less or more
 *   Space: draws it step by step
 */
class PicturePage : public Page {
public:
    /** Starts at the first picture. `resources` must outlive it, as for every page. */
    explicit PicturePage(const Resources &resources);
    const char *name() const override { return "Pictures"; }
    bool empty() const override { return _choice.empty(); }
    void draw(Surface &screen) override;
    bool handleKey(uint32_t key) override;
    bool update(uint64_t nowMs) override;

private:
    void load();

    ResourceChoice _choice;
    Picture _picture;
    Error _error;
    size_t _steps = 0; // how many are drawn
    bool _priorities = false;
    bool _playing = false;
    uint64_t _nextStep = 0;
};

/**
 * The views: a loop's cels, large.
 *   Up/Down: the loop   , and .: the cel   Space: plays the loop
 */
class ViewPage : public Page {
public:
    /** Starts at the first view. */
    explicit ViewPage(const Resources &resources);
    const char *name() const override { return "Views"; }
    bool empty() const override { return _choice.empty(); }
    void draw(Surface &screen) override;
    bool handleKey(uint32_t key) override;
    bool update(uint64_t nowMs) override;

private:
    void load();

    ResourceChoice _choice;
    View _view;
    Error _error;
    size_t _loop = 0;
    size_t _cel = 0;
    bool _playing = true;
    uint64_t _nextCel = 0;
};

/**
 * The sounds, as a chart: time across, each tone's pitch upwards, and the
 * noise at the foot. Louder is brighter.
 *   Space: plays it, or stops it   P: on a Tandy's chip, or a PC's speaker
 */
class SoundPage : public Page {
public:
    /** Starts at the first sound. @param mixer What to play them with, which must outlive it; null for silence. */
    SoundPage(const Resources &resources, audio::Mixer *mixer);
    const char *name() const override { return "Sounds"; }
    bool empty() const override { return _choice.empty(); }
    void draw(Surface &screen) override;
    bool handleKey(uint32_t key) override;
    bool update(uint64_t nowMs) override;
    void leave() override { stop(); }

private:
    void play();
    void stop();
    std::string playingText() const;

    ResourceChoice _choice;
    audio::Mixer *_mixer;
    bool _speaker = false;
    std::shared_ptr<SoundOutput> _output; // null when nothing is playing
    audio::SoundHandle _handle = audio::kNoSound;
};

/**
 * Lines of text, longer than the screen.
 *   Up/Down: scroll   Page Up/Down, Home, End: further
 */
class TextLines {
public:
    /** Shows other lines, from the first. Those too wide go on in the next, further in. */
    void set(const std::vector<std::string> &lines);
    /** Draws them, all but the information. */
    void draw(Surface &screen) const;
    /** Scrolls if it's a key for that; whether it was. */
    bool handleKey(uint32_t key);
    /** "lines 1-31 of 240". */
    std::string text() const;

private:
    std::vector<std::string> _lines;
    size_t _top = 0;
};

/** The scripts' instructions and messages. Left/Right: the script. */
class ScriptPage : public Page {
public:
    /** Starts at the first script, logic 0 in a whole game. */
    explicit ScriptPage(const Resources &resources);
    const char *name() const override { return "Scripts"; }
    bool empty() const override { return _choice.empty(); }
    void draw(Surface &screen) override;
    bool handleKey(uint32_t key) override;

private:
    void load();

    ResourceChoice _choice;
    TextLines _lines;
};

/** The words the player can type, by group, and the inventory. */
class WordPage : public Page {
public:
    /** Reads both from the game's folder; what can't be read is said in its place. */
    explicit WordPage(const std::filesystem::path &dir);
    const char *name() const override { return "Words and Items"; }
    bool empty() const override { return false; }
    void draw(Surface &screen) override;
    bool handleKey(uint32_t key) override { return _lines.handleKey(key); }

private:
    TextLines _lines;
    std::string _found;
};

} // namespace reluva::agi
