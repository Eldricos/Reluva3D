// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <map>
#include <string>
#include <vector>

namespace reluva {

/**
 * A kind of thing a game's mods add one folder at a time, a car or a
 * track: where those folders are, and the file that marks one.
 */
struct ContentLayoutSlots {
    std::string kind;   ///< as shown: "car"
    std::string folder; ///< from the game's top: "GameData/CarModel"
    /** A file each one has: a name, or a pattern (matchGlob), ignoring case. */
    std::string marker;
    /** The ones the game has, which a mod's may replace. */
    std::vector<std::string> existing;
    /** Names in `folder` that aren't one of these, never offered or taken. */
    std::vector<std::string> reserved;
    /** Whether a mod may add one under a new name, not only replace one. */
    bool added = false;
};

/** Where an engine's game keeps its files, as a package's are checked against (P6.9d). */
struct ContentLayout {
    std::string game; ///< as shown
    /** The folders at the game's top that its files are in, as the game names them. */
    std::vector<std::string> folders;
    /**
     * Files the game reads at its top, by pattern (matchGlob, ignoring
     * case): Midtown Madness 2's archives, "*.ar".
     */
    std::vector<std::string> files;
    std::vector<ContentLayoutSlots> slots;
};

enum class ContentLayoutVerdict {
    kAsIs,   ///< its files are where the game's go, from one folder of it
    kChoose, ///< the player chooses: which way to lay it out, or what each car or track is
    kManual, ///< it can't be installed automatically; ContentLayoutCheck::reasons say why
};

/**
 * Files of a package that go in together: one way to lay it out (its
 * game folders under `root`), or one car or track (the folder `root`).
 */
struct ContentLayoutGroup {
    std::string root;  ///< the package's folder, "" for its top
    int slots = -1;    ///< which of ContentLayout::slots it is one of; -1 for the game's own folders
    std::string named; ///< for a slot: `root`'s own name, where it can be one, else empty
    std::vector<std::string> files;
    bool operator==(const ContentLayoutGroup &) const = default;
};

/** What checkContentLayout made of a package. */
struct ContentLayoutCheck {
    ContentLayoutVerdict verdict = ContentLayoutVerdict::kManual;
    /** The groups are other ways to lay it out, of which one is taken; else each goes in. */
    bool alternatives = false;
    std::vector<ContentLayoutGroup> groups;
    /** Text and pictures beside the game's files, kept in the mod's Readme folder. */
    std::vector<std::string> readmes;
    std::vector<std::string> reasons;
    bool operator==(const ContentLayoutCheck &) const = default;
};

/** The player's answer for one group. */
struct ContentLayoutChoice {
    bool take = false;
    /** For a slot: the one it replaces, or a new one's name where the game takes new ones. */
    std::string slot;
};

/** The folder a mod's text and pictures from a package are kept in. */
inline constexpr std::string_view kContentReadmeFolder = "Readme";

/**
 * Where a package's files (ContentPackageInfo::names) go in `layout`'s
 * game, from their names alone. Programs and other packages inside it
 * make it kManual: a mod's programs never run, so what they'd do isn't
 * done. Not for a package with its own manifest, which its author laid
 * out for Reluva, and which is unpacked as it is.
 */
ContentLayoutCheck checkContentLayout(const ContentLayout &layout, const std::vector<std::string> &names);

/**
 * The name in the mod's folder of each file of `check`'s package that goes
 * in, by its name in the package; a file left out (an alternative not
 * taken, a car not wanted) has none. kAsIs needs no `choices`; kChoose
 * one for each group. Fails, with what's wrong, for kManual, a choice
 * the layout doesn't allow, or nothing taken.
 */
Error placeContentPackage(const ContentLayout &layout, const ContentLayoutCheck &check,
                          const std::vector<ContentLayoutChoice> &choices, std::map<std::string, std::string> &out);

} // namespace reluva
