// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/paganitzu/detection.h"
#include "engines/paganitzu/formats/font.h"
#include "engines/paganitzu/formats/messages.h"
#include "engines/paganitzu/formats/pictures.h"
#include "engines/paganitzu/formats/rooms.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

// The Paganitzu engine's data viewer, in reluva-viewer. Each page draws
// into the viewer's RGBA32 screen, its keys on the bottom line.

namespace reluva::paganitzu {

/** How large the game's pixels are shown. */
constexpr int kViewerScale = 2;
/** The viewer's screen, in pixels: the game's own, and a line above and below it. */
///@{
constexpr int kViewerWidth = 320 * kViewerScale;
constexpr int kLineHeight = 16;
constexpr int kViewerHeight = 200 * kViewerScale + 2 * kLineHeight;
///@}

/** One page of the viewer: a list of things, one shown at a time (Left/Right, PageUp/PageDown, Home/End). */
class ViewerPage {
public:
    virtual ~ViewerPage() = default;

    /** How many things it has; the viewer skips a page with none. */
    virtual size_t count() const = 0;
    /** Shows one. */
    virtual void select(size_t index) = 0;
    /** A key of its own. */
    virtual void handleKey(uint32_t /*key*/) {}
    virtual void draw(Surface &screen) const = 0;
    /** The page is left: what plays stops. */
    virtual void leave() {}
};

/** The rooms as they start. C: for CGA or EGA; N: each cell's number, over it. */
class RoomPage : public ViewerPage {
public:
    /** Those of `part` in `dir`. */
    RoomPage(const Part &part, const std::filesystem::path &dir);
    size_t count() const override { return _numbers.size(); }
    void select(size_t index) override { _current = index; }
    void handleKey(uint32_t key) override;
    void draw(Surface &screen) const override;

private:
    int _part;
    Rooms _rooms;
    std::vector<size_t> _numbers; // of the rooms there are
    std::vector<Surface> _egaTiles;
    std::vector<Surface> _cgaTiles;
    size_t _current = 0;
    Display _display = Display::kEga;
    bool _showsKinds = false;
};

/** The files of tiles, each on one sheet, and every picture in the libraries. */
class PicturePage : public ViewerPage {
public:
    /** Those of `part` in `dir`. */
    PicturePage(const Part &part, const std::filesystem::path &dir);
    size_t count() const override { return _pictures.size(); }
    void select(size_t index) override { _current = index; }
    void draw(Surface &screen) const override;

private:
    struct Picture {
        std::string name; ///< "paga1.012", or "paga1.006 CARDSE.PCC".
        Surface picture;  ///< In its display's colours.
        Display display;
    };
    std::vector<Picture> _pictures;
    size_t _current = 0;
};

/** The messages, where the game writes them. C: in CGA's or EGA's colours. */
class TextPage : public ViewerPage {
public:
    /** Those of `part` in `dir`. */
    TextPage(const Part &part, const std::filesystem::path &dir);
    size_t count() const override { return _numbers.size(); }
    void select(size_t index) override { _current = index; }
    void handleKey(uint32_t key) override;
    void draw(Surface &screen) const override;

private:
    Messages _messages;
    Font _font;
    std::vector<size_t> _numbers; // of each message's first line
    size_t _current = 0;
    Display _display = Display::kEga;
};

/** The sounds, each played as it's shown. Space: play again. */
class SoundPage : public ViewerPage {
public:
    /** Without `mixer` (no audio device) it's silent. */
    SoundPage(const Part &part, audio::Mixer *mixer);
    size_t count() const override;
    void select(size_t index) override;
    void handleKey(uint32_t key) override;
    void draw(Surface &screen) const override;
    void leave() override;

private:
    int _part;
    audio::Mixer *_mixer;
    size_t _current = 0;
    std::shared_ptr<const audio::Sound> _sound;
    audio::SoundHandle _playing = audio::kNoSound;
};

/** Puts a picture of the game's colours in the middle, or as much of it as fits. */
void drawPicture(Surface &screen, const Surface &picture, Display display);
/** The line at the top, and the one at the bottom. */
///@{
void drawHeading(Surface &screen, const std::string &text);
void drawKeys(Surface &screen, const std::string &text);
///@}

} // namespace reluva::paganitzu
