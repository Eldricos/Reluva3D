// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The loading screen shown as a module loads: its area's picture, a hint
// and the progress (docs/engines/odyssey/games/kotor/systems/loading.md).

#include "common/types.h"
#include "engines/odyssey/formats/gui.h"

#include <cstdint>
#include <string>

namespace reluva::odyssey {

namespace kotor {
class Resources;
}
class GUIPainter;

/** The new game's first module (0x67798b). */
constexpr const char *kFirstModule = "end_m01aa";

/** Which of loadscreenhints.2da's columns a loading screen's hint is from. */
enum class HintKind { kGameplay, kStory };

/**
 * The rows of loadscreenhints.2da the next hints are, one for each column,
 * each shown in turn and starting over past the last (0x5f0a30). Kept
 * across loading screens, as the program keeps them: the gameplay hint's
 * at +0x490 and the story hint's at +0x491 of its loading object.
 */
struct LoadingHints {
    int gameplay = 0;
    int story = 0;
};

/** A loading screen, its layout centred in the window as a 640 x 480 one. */
class LoadingScreen {
public:
    /**
     * Reads loadscreen.gui, the area's picture of `resources`' loaded
     * module (its IFO's first area's LoadScreenID, a row of
     * loadscreens.2da) and the next hint of `kind`, moving `hints` on.
     */
    Error open(const kotor::Resources &resources, GUIPainter &painter, HintKind kind, LoadingHints &hints);

    /** Sets the progress, 0 to 100. */
    void setProgress(int percent) { _progress = percent; }

    /** Draws it into `overlay`. */
    void draw(Surface &overlay) const;

    /** The picture drawn behind it, loadscreens.2da's bmpresref. */
    const std::string &picture() const { return _picture; }

    /** The music loadscreens.2da gives it. */
    const std::string &music() const { return _music; }

    /** The hint's strref, or 0xffffffff for none. */
    uint32_t hint() const { return _hint; }

private:
    GUIPainter *_painter = nullptr;
    GUILayout _layout;
    std::string _picture;
    std::string _music;
    uint32_t _hint = 0xffffffff;
    int _progress = 0;
};

} // namespace reluva::odyssey
