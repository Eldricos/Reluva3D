// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The options the game's Options menu sets, as swkotor.ini keeps them.
// See docs/engines/odyssey/games/kotor/systems/options.md.

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey::kotor {

class GameIni;

/** How the program keeps an option it reads. */
enum class OptionStore {
    kBit,  ///< A switch: the number's lowest bit
    kByte, ///< Its lowest 8 bits
    kWhole ///< The whole number
};

/** One of the options: its ini section and key, its default, and what its menu sets it to. */
struct OptionKey {
    std::string_view id; ///< Reluva's name for it, as the menus find it
    std::string_view section;
    std::string_view key;
    OptionStore store;
    int defaultValue; ///< The program's (0x673c20)
    int maxValue;     ///< The most its menu sets: 1 for a switch, 100 for a slider
};

/** The options the program reads and writes as whole numbers, in the order it writes them (0x671a00). */
std::span<const OptionKey> optionKeys();

/** The option of an id, or null. */
const OptionKey *optionKey(std::string_view id);

/** The options' values, by optionKeys()' order. */
class GameOptions {
public:
    /** Each option at the program's default. */
    GameOptions();
    /**
     * The values `ini` holds, read as numbers as the program reads them
     * (0x673d30); an option it doesn't have keeps its default.
     */
    explicit GameOptions(const GameIni &ini);

    /** An option's value; 0 for an id there isn't. */
    int get(std::string_view id) const;
    /** Sets an option as its menu does, held to 0 to its largest. */
    void set(std::string_view id, int value);

    /**
     * `text` with each option that differs from what it holds (or that it
     * doesn't hold) written as a number, every other byte kept.
     */
    std::string writeTo(std::string_view text) const;

    bool operator==(const GameOptions &) const = default;

private:
    std::vector<int> _values;
};

} // namespace reluva::odyssey::kotor
