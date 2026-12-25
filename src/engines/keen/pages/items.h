// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What an episode's files hold, as things to look at and to listen to: for
// the data viewer, and reluva-tool's export.

#include "audio/sound.h"
#include "audio/stream.h"
#include "common/types.h"
#include "engines/keen/picture.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace reluva::keen {

/** A thing to look at. */
struct Shown {
    /** Words over the picture, at a place in it. */
    struct Label {
        int x = 0;
        int y = 0;
        std::string text;
    };
    Picture picture;
    std::vector<Label> labels;
};

/** One thing in the files. */
struct Item {
    std::string name;
    std::string detail; ///< What the files say of it besides.
    /** Makes what it looks like; none for one that's only heard. */
    std::function<Shown()> show;
    /** Makes what it sounds like, whole or, for music, as it plays (`times` over, 0 for ever). */
    ///@{
    std::function<std::shared_ptr<const audio::Sound>()> sound;
    std::function<std::shared_ptr<audio::Stream>(int rate, int times)> music;
    ///@}
};

/** An item to look at. */
Item look(std::string name, std::string detail, std::function<Shown()> show);

/** Things of one kind. */
struct ItemList {
    std::string name;
    std::vector<Item> items;
};

/** Reads an episode's files and lists all that's in them. The items keep what they're made from. */
Error listItems(const std::filesystem::path &dir, int episode, std::vector<ItemList> &out);

/** Pictures side by side, each with its number unless that would hide them. */
Shown contactSheet(const std::vector<Picture> &pictures, int columns, bool numbered = true);

/** What listItems lists for each family of episodes. */
///@{
Error listVorticons(const std::filesystem::path &dir, int episode, std::vector<ItemList> &out);
Error listGalaxy(const std::filesystem::path &dir, int episode, std::vector<ItemList> &out);
///@}

/** A text screen, in the viewer's own letters. */
Shown showDosScreen(std::span<const uint8_t> screen);

} // namespace reluva::keen
