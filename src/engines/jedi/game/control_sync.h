// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"
#include "engines/jedi/formats/settings.h"
#include "engines/jedi/game/player_files.h"

#include <filesystem>
#include <optional>

namespace reluva::jedi {

/**
 * Keeps the launcher's keys and mouse buttons in step with JEDI.CFG's, which
 * INSTALL.EXE sets: one key and one button to a control. It's written where
 * PlayerFiles writes it, never in the install.
 */
class SettingsBindingAdapter : public input::NativeBindingAdapter {
public:
    SettingsBindingAdapter(std::filesystem::path install, std::filesystem::path folder);

    /** The launcher's names for the keys, for those that have two. */
    void preferBindings(const input::BindingSnapshot &names) { _preferred = names; }

    input::BindingSnapshot readBindings() const override;
    bool storageUnchanged() const override;
    bool canApplyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) const override;
    bool applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) override;

private:
    /** The settings with the changes, if all can be made. */
    std::optional<GameSettings> prepare(const input::BindingSnapshot &expected,
                                        const input::BindingSnapshot &changes) const;

    std::filesystem::path _install;
    std::filesystem::path _folder;
    PlayerFiles _files; // as last read or written
    input::BindingSnapshot _preferred;
};

} // namespace reluva::jedi
