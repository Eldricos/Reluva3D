// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The Fallen's [Engine.Input] as launcher bindings, both ways: which keys
// each action has, and those keys written back. See
// docs/engines/unreal/games/ds9fallen/systems/playing.md.

#include "common/input_actions.h"
#include "engines/unreal/vm/vm.h"

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::unreal {

/** A launcher key token and the EInputKey code the game knows that key by. */
struct InputKeyToken {
    const char *token;
    int code;
};

/**
 * The keyboard keys both the launcher and the game can name: letters,
 * digits, F1-F12 and the named keys. Left and right Shift, Ctrl and Alt
 * share the game's one code. Escape (the game's menu) is left out.
 */
const std::vector<InputKeyToken> &inputKeyTokens();

/** A launcher token and the game's EInputKey name for that key or button, less `IK_`. */
struct InputButtonToken {
    std::string token;
    std::string name;
};

/**
 * The keypad, the mouse's buttons and wheel, and the joystick's buttons
 * (Joy1 the first, `joybutton:0`) and hat, by the game's own names for
 * them (DefUser.ini's). The keypad's Enter is the game's Enter, so it has
 * no token of its own here.
 */
const std::vector<InputButtonToken> &inputButtonTokens();

/** A token's game name from inputButtonTokens ("Joy1" for `joybutton:0`); empty if it has none. */
std::string inputButtonName(const std::string &token);

/** Keys between launcher tokens and the names [Engine.Input] gives them. */
class InputKeyCodec {
public:
    /**
     * Names each key as `nameOf` gives its code (the game's Console), and
     * each of inputButtonTokens' by its name, if one of codes 1-255 has it:
     * a name the game lacks leaves its token out.
     * @return False, the codec left empty, if a keyboard key has no name or two codes share one.
     */
    bool configure(const std::function<std::string(int code)> &nameOf);
    /** The tokens a lowercase name stands for (two for "ctrl"); none for a key the launcher can't name. */
    const std::vector<std::string> &tokens(const std::string &name) const;
    /** A token's lowercase name; empty if it has none. */
    std::string name(const std::string &token) const;

private:
    std::map<std::string, std::vector<std::string>> _tokens;
    std::map<std::string, std::string> _names;
};

/** The keys of one [Engine.Input], by action, and the keys taken by other bindings. */
struct NativeKeyInventory {
    input::BindingSnapshot actions;                ///< by binding key, in inputKeyTokens' then inputButtonTokens' order
    std::set<std::string> occupied;                ///< key names bound to something no action is
    std::map<std::string, std::string> keyActions; ///< key name to its action's binding key
};

/**
 * Sorts a section's entries into actions. A key's binding is an action's
 * when it is that action's expression (case and outer spaces aside) or,
 * for movement, jump, duck and fire, when it does what that action does
 * (read through the aliases). Keys the codec can't name are left out.
 * @param expressions An action's binding key to the expression a key is
 *                    given for it ("MoveForward", "Rifle").
 */
bool nativeKeyInventory(const std::map<std::string, Vm::InputEntry> &entries, const InputKeyCodec &codec,
                        const std::map<std::string, std::string> &expressions, NativeKeyInventory &out);

/**
 * Two-way synchronization's native side for The Fallen. The keys and
 * buttons the codec names take part; one bound to anything else is kept
 * and can't be given an action, and the mouse and joystick axes are kept
 * as they are. Writes go to the player's own User.ini
 * as one reversible transaction (Vm::beginInputTransaction).
 */
class FallenBindingAdapter : public input::NativeBindingAdapter {
public:
    /**
     * @param nameOf A key's name by its EInputKey code, as the game's Console gives it.
     * @param expressions Each action's binding key (input::bindingKey) to its expression.
     */
    FallenBindingAdapter(Vm &vm, const std::function<std::string(int code)> &nameOf,
                         std::map<std::string, std::string> expressions);
    /** Lists holding the same keys as these are read back in their order (the launcher's). */
    void preferOrder(const input::BindingSnapshot &order);
    input::BindingSnapshot readBindings() const override;
    bool storageUnchanged() const override;
    bool canApplyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) const override;
    bool applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) override;
    bool rollbackBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &previous) override;
    void finishTransaction() override;

private:
    bool read(std::map<std::string, Vm::InputEntry> &entries, NativeKeyInventory &inventory) const;
    bool stage(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
               std::map<std::string, Vm::InputEntry> &entries, std::map<std::string, std::string> &writes) const;
    input::BindingSnapshot ordered(input::BindingSnapshot snapshot) const;

    Vm &_vm;
    InputKeyCodec _codec;
    bool _valid = false;
    std::map<std::string, std::string> _expressions;
    input::BindingSnapshot _order;
    input::BindingSnapshot _before;
    bool _recoveryRequired = false;
};

} // namespace reluva::unreal
