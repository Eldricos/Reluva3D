// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::idtech3 {

class Qvm;

/**
 * Console variables: named strings the engine and the game code share
 * (settings, game state), their names matched ignoring case. See
 * docs/engines/idtech3/formats/qvm.md.
 */
class CvarStore {
public:
    /** Flags as the game code passes them (the Quake III values). */
    enum Flags : int32_t {
        kArchive = 1, // saved in the config file
        kUserInfo = 2,
        kServerInfo = 4,
        kSystemInfo = 8,
        kInit = 16,  // only settable from the command line
        kLatch = 32, // takes effect on restart
        kReadOnly = 64,
        kUserCreated = 128,
        kTemp = 256,
        kCheat = 512,
        kNoRestart = 1024,
    };

    /** One variable. */
    struct Cvar {
        std::string name;
        std::string value;
        std::string defaultValue;
        int32_t flags = 0;
        int32_t modificationCount = 0;
        int32_t handle = 0; // index + 1 in registration order, for the game's vmCvar_t
        // A Latch variable's value set since the level started, which it
        // takes when the next starts (applyLatched).
        bool hasLatched = false;
        std::string latched;
    };

    /**
     * Creates the variable with `defaultValue` if it doesn't exist; an
     * existing one keeps its value and gains the flags (and, if the user
     * made it, becomes the code's, with the code's default).
     */
    Cvar &create(std::string_view name, std::string_view defaultValue, int32_t flags);
    /**
     * Sets (creating it, flagged UserCreated, if needed). A ReadOnly or
     * Init variable is only changed with `force`; a Latch one keeps its
     * value until the next level starts, unless forced (Quake III's: the
     * console's sets wait, the game code's are forced).
     */
    void set(std::string_view name, std::string_view value, bool force = false);
    /** The values Latch variables were set to, taken: as a level starts. */
    void applyLatched();
    /**
     * Whether `name` waits for a new level to take a value set, and the
     * value it will have then (its value if none waits).
     */
    ///@{
    bool hasLatched(std::string_view name) const;
    std::string pending(std::string_view name) const;
    ///@}

    /** A variable by name, or by its handle (index + 1); null if there's none. */
    ///@{
    const Cvar *find(std::string_view name) const;
    const Cvar *byHandle(int32_t handle) const;
    ///@}
    /**
     * A variable's value as text, a float or an integer: "" or 0 if unset,
     * the number its text starts with (or 0) otherwise.
     */
    ///@{
    std::string string(std::string_view name) const;
    float value(std::string_view name) const;
    int32_t integer(std::string_view name) const;
    ///@}
    /** Every variable, in the order they were made. */
    const std::vector<Cvar> &all() const { return _cvars; }
    /**
     * Counts every variable made and every value changed: whether anything
     * changed since it was last looked at.
     */
    uint64_t changes() const { return _changes; }

    /**
     * The game code's view of a variable, a vmCvar_t: handle,
     * modificationCount, value (float), integer, then the string, 256
     * bytes.
     */
    static constexpr int32_t kVmCvarSize = 16 + 256;
    /** Writes the variable `handle` into the vmCvar_t at `address`; nothing if either isn't valid. */
    void writeVmCvar(Qvm &vm, int32_t address, int32_t handle) const;
    /** Rewrites the vmCvar_t at `address` if its variable changed since. */
    void updateVmCvar(Qvm &vm, int32_t address) const;

private:
    Cvar *findMutable(std::string_view name);

    // Names compared ignoring case, without making a lower-case copy to
    // look one up (variables are looked up by name all the time).
    struct NoCase {
        using is_transparent = void;
        bool operator()(std::string_view a, std::string_view b) const;
    };
    std::vector<Cvar> _cvars;
    std::map<std::string, size_t, NoCase> _byName; // name -> index
    uint64_t _changes = 0;
};

/**
 * Jedi Outcast's console with a variable's name first (Cvar_Command,
 * jk2sp.exe 0x4167c0, jk2mp.exe's print at 0x42aef0). Alone, what it prints:
 * `"name" is:"value^7" default:"default^7"`, then `latched: "value"` if a
 * new value waits for the next level.
 */
std::string describeJediCvar(const CvarStore &cvars, const CvarStore::Cvar &cv);
/**
 * With an argument, the value it sets: the argument, or with `!` first,
 * 1 if the value is 0 and 0 otherwise (Raven's toggle).
 */
std::string jediCvarArgument(const CvarStore::Cvar &cv, const std::string &argument);
/**
 * Sets a variable from the console as Jedi Outcast's Cvar_Set2 does, and
 * what it says: a ReadOnly one "is read only.", an Init one "is write
 * protected." (neither changed), a Latch one "will be changed upon
 * restarting.".
 */
std::string setFromJediConsole(CvarStore &cvars, const std::string &name, const std::string &value);

} // namespace reluva::idtech3
