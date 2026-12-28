// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "engines/ishell/formats/document.h"
#include "engines/ishell/formats/region.h"
#include "engines/ishell/game/clip.h"
#include "image/image.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reluva::ishell {

class Panorama;
struct Element;

/** What an element is, by its class; one of any other class is a box. */
enum class ElementKind {
    kBox,
    kImage,
    kField,
    kMovie, ///< A sound too: a movie without a picture.
    kDocument,
    kList,
    kListItem,
    kTextFile,
    kTable,
    kDiskChange,
    kPanorama,
};

/** How far an element has got towards being shown; each display takes it a step on. */
enum class ElementStatus {
    kNone,      ///< Its file isn't loaded.
    kReady,     ///< Loaded, and not shown yet.
    kOffscreen, ///< About to be shown: cOffscreenEvent has run.
    kOnscreen,  ///< Shown: cOnscreenEvent has run.
};

/** An element's own time, in milliseconds: a movie's, or a box's with a duration. */
struct ElementClock {
    double duration = -1; ///< Below 0: it has none, and never runs.
    double rate = 100;    ///< Percent of normal; below 0 it runs backwards.
    bool looping = false;
    bool running = false;

    /** Its time as of `now`, the runtime's milliseconds. */
    double at(double now) const;
    /** Moves it, within its length, running or not. */
    void goTo(double time, double now);
    /** Starts and stops it where it is. */
    void run(bool on, double now);

private:
    double _time = 0; // as of _since
    double _since = 0;
};

/** The elements of one document as loaded, by the names its commands call them. */
struct Scope {
    std::shared_ptr<const Document> document;
    std::vector<std::pair<std::string, std::weak_ptr<Element>>> elements;
};

/** A text file a script reads (Kromo's cKR_TextFile). */
struct OpenText {
    bool open = false;
    std::string data;
    size_t at = 0;
};

/** A table kept in a file (cASTable): its columns' names and types, and its rows' cells in the same order. */
struct Table {
    std::vector<std::string> columns;
    std::vector<std::string> types; ///< INTEGER, STRING...
    std::vector<std::vector<std::string>> rows;
    int selection = 0; ///< A row, from 1; 0 for none.

    /** Reads a file's text and writes it; false if it isn't a table's. */
    ///@{
    bool parse(const std::string &text);
    std::string text() const;
    ///@}
};

/** Something of a document on the screen, or doing a job for it, with what its commands change. */
struct Element : std::enable_shared_from_this<Element> {
    std::shared_ptr<const Object> object;
    std::shared_ptr<Scope> scope;
    ElementKind kind = ElementKind::kBox;
    Element *parent = nullptr;
    std::vector<std::shared_ptr<Element>> children;
    /** Whether it's in the runtime's tree: one taken out runs no more commands. */
    bool alive = false;
    ElementStatus status = ElementStatus::kNone;

    /** In its parent's pixels. */
    ///@{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    ///@}
    /** Where it's put in its parent at each display, for one that isn't left at x and y: AlignToCenter... */
    ///@{
    std::string adjustX;
    std::string adjustY;
    ///@}
    bool enabled = true;
    bool shown = true;
    bool clipping = false;
    bool mouseInside = false;
    std::string cursor;
    bool hasRegion = false;
    Region region;
    ElementClock clock;
    double lastTime = 0; ///< Its clock's when its time events were last looked at.

    /** Its file, and what the name is from: GetRootURL, GetSiteURL or GetDiskURL. */
    ///@{
    std::string url;
    std::string urlOption = "GetRootURL";
    ///@}
    std::shared_ptr<const image::Image> picture;
    int cell = 1; ///< Of a picture in cells, from 1.

    std::unique_ptr<Clip> clip;
    audio::SoundHandle sound = audio::kNoSound;
    int shownFrame = -1;

    std::string boxKind;
    double brightness = 1; ///< Of what's behind a box that filters it.

    std::string text;
    std::vector<std::string> backUrls;
    OpenText file;
    Table table;
    std::shared_ptr<Panorama> panorama;
};

} // namespace reluva::ishell
