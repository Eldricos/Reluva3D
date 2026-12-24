// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::nfs::nfs3 {

/** One of the 13 keys NFS III's Controls menu sets, in config.dat's order. */
struct KeyControl {
    const char *id;
    const char *label;
    uint8_t scan; ///< the game's default, a DirectInput scan code
};
const std::vector<KeyControl> &keyControls();

/** The 13 as launcher actions ("keyboard" context), the game's keys their defaults. */
std::vector<input::Action> keyboardActions();

/** The launcher's names for the key with this scan code; empty if it has none or the game can't be given it. */
std::vector<std::string> scanTokens(uint8_t scan);
/**
 * The scan code the Controls menu would record for a launcher list: one
 * key, or either or both of a pair the game takes as one (Ctrl's sides,
 * an arrow and its keypad digit); -1 for none, or for a key the menu
 * refuses.
 */
int tokensScan(const std::vector<std::string> &tokens);
/** GameHost's name for the key with this scan code (GameHost::queueKey); empty if it has none. */
std::string scanKeyName(uint8_t scan);
/** The scan code the game knows one of Reluva's keys by, or -1. */
int keyScan(uint32_t key);

/** config.dat: the settings the game keeps at 0x6fbb40, written whole (docs/engines/nfs/games/nfs3/formats/frd.md). */
constexpr size_t kConfigSize = 0x20F0;
/** Where its 13 key records start: 4 bytes each (docs/engines/nfs/games/nfs3/systems/net.md). */
constexpr size_t kKeysAt = 0x16CC;

/**
 * The config.dat the game reads: the copy in `overlay` (what it writes,
 * kept apart from the install) if there is one, else the install's. Names
 * are matched ignoring case, as the emulator's drive does. For writing,
 * always the overlay's.
 */
std::filesystem::path configFile(const std::filesystem::path &install, const std::filesystem::path &overlay,
                                 bool forWriting);
/**
 * The game's keys, by action id, from config.dat's bytes: a scan code, or
 * -1 where the binding isn't a keyboard key the launcher can name. False
 * if the bytes aren't a config.dat.
 */
bool readKeys(const std::string &bytes, std::map<std::string, int> &keys);

/** Keeps the 13 keys in step with the game's config.dat, one key an action. */
class KeyBindingAdapter : public input::NativeBindingAdapter {
public:
    /** @param overlay The folder the game's writes go to (GameHost::Options::saveFolder). */
    KeyBindingAdapter(const std::filesystem::path &install, const std::filesystem::path &overlay);
    /** The launcher's names for its keys: a key named by one of its pair reads back so. */
    void preferBindings(const input::BindingSnapshot &names) { _preferred = names; }
    input::BindingSnapshot readBindings() const override;
    bool storageUnchanged() const override;
    bool canApplyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) const override;
    bool applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) override;

private:
    bool prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                 std::string &bytes) const;

    std::filesystem::path _install;
    std::filesystem::path _overlay;
    std::filesystem::path _file; // as last read
    std::string _bytes;          // as last read or written
    input::BindingSnapshot _preferred;
};

/**
 * Game Controls' keyboard actions bound to a mouse button or a controller:
 * while one of those inputs is held, the game's key for the action is
 * pressed. The actions' keys go through input::NativeKeyTranslation.
 */
class KeyActions {
public:
    /**
     * From the game's settings (binding.keyboard.<id>).
     * @param actions the game's keyboard actions: NFS III's, or NFS II SE's
     *        (nfs2se::keyboardActions)
     * @return the mouse and controller inputs bound, which the game's mouse
     *         and joysticks shouldn't also get
     */
    std::vector<std::string> configure(const std::map<std::string, std::string> &settings,
                                       std::vector<input::Action> actions = keyboardActions());
    bool empty() const { return _held.empty(); }
    /** The inputs' state: give it events and controller samples. */
    input::Resolver &input() { return _input; }
    /**
     * The game's keys to press (true) or let go (false), as scan codes, for
     * the inputs now; then the next frame begins.
     * @param native the game's key for each action, from its config.dat
     * @param focused false lets go of every key held
     */
    std::vector<std::pair<uint8_t, bool>> update(const std::map<std::string, int> &native, bool focused);
    /** Every key held, let go: the scan codes to release. */
    std::vector<uint8_t> releaseAll();

private:
    input::Resolver _input;
    std::map<std::string, int> _held; // by action: the scan code held, or -1
};

} // namespace reluva::nfs::nfs3
