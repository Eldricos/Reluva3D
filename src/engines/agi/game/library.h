// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/agi/formats/code.h"
#include "engines/agi/formats/logic.h"
#include "engines/agi/formats/picture.h"
#include "engines/agi/formats/resources.h"
#include "engines/agi/formats/sound.h"
#include "engines/agi/formats/view.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <vector>

namespace reluva::agi {

/** A logic ready to be run. */
struct Script {
    Logic logic;
    std::vector<Instruction> code;
    std::vector<size_t> targets; ///< For each instruction, where in `code` its target is.
};

/**
 * A game's resources, read as the scripts load them. One that was loaded
 * once is kept, but which count as loaded is as in the original: a view that
 * isn't can't be used.
 */
class Library {
public:
    /** Reads the game's files. @return An error naming one that isn't there or can't be read. */
    Error open(const std::filesystem::path &dir) { return _resources.open(dir); }

    /** Loads a resource, if it isn't. @return An error if the game has none of that number, or it's damaged. */
    Error load(ResourceType type, uint8_t number);
    /** Whether a resource counts as loaded. */
    bool loaded(ResourceType type, uint8_t number) const { return _loaded[size_t(type)][number]; }
    /** The numbers of all of a kind that do. */
    std::vector<uint8_t> loadedOf(ResourceType type) const;
    /** Makes a resource count as not loaded. */
    void unload(ResourceType type, uint8_t number) { _loaded[size_t(type)][number] = false; }
    /** The same for them all but logic 0, as for a new room. */
    void unloadAll();

    /** A resource that has been loaded; null if it never was. */
    ///@{
    std::shared_ptr<const Script> script(uint8_t number) const { return find(_scripts, number); }
    std::shared_ptr<const Picture> picture(uint8_t number) const { return find(_pictures, number); }
    std::shared_ptr<const View> view(uint8_t number) const { return find(_views, number); }
    std::shared_ptr<const Sound> sound(uint8_t number) const { return find(_sounds, number); }
    ///@}

private:
    template<typename T>
    using Shelf = std::map<uint8_t, std::shared_ptr<const T>>;

    template<typename T>
    static std::shared_ptr<const T> find(const Shelf<T> &shelf, uint8_t number) {
        const auto it = shelf.find(number);
        return it == shelf.end() ? nullptr : it->second;
    }
    template<typename T, typename Parse>
    static Error put(Shelf<T> &shelf, uint8_t number, std::span<const uint8_t> data, Parse parse);

    Resources _resources;
    std::array<std::array<bool, 256>, kResourceTypes.size()> _loaded{};
    Shelf<Script> _scripts;
    Shelf<Picture> _pictures;
    Shelf<View> _views;
    Shelf<Sound> _sounds;
};

/** Reads a logic resource into a script. @return An error if it's damaged, or has a command that isn't known. */
Error parseScript(std::span<const uint8_t> resource, Script &out);

} // namespace reluva::agi
