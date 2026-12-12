// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/engine.h"

#include <optional>
#include <string>

namespace reluva {

class ContentManager; // common/content_manager.h, which brings in the platform's headers

/**
 * Starting a game with its selected mod profile, the questions it asks
 * the player in order: the profile's warnings (with the add-ons it leaves
 * out), then its mods' game code.
 * The frontend shows what step() asks and answers it; this holds what
 * the answers need in between, so every frontend asks the same way.
 */
class ContentStart {
public:
    enum class Step {
        kIdle,     ///< nothing started, or it was taken or cancelled
        kWarnings, ///< ask about review()'s warnings and addOns(): acceptWarnings() or cancel()
        kCode,     ///< ask about code(): runCode(true or false) or cancel()
        kLaunch,   ///< take() the target, its session (or, with no profile, official layers) set
        kFailed,   ///< error() says why; nothing to launch
    };

    /**
     * Start `target` with the profile `manager` has selected for it, as
     * `meta` applies mods, its save paths under `savesRoot`
     * (setSavePaths). `manager` and `meta` must outlive the start.
     */
    Step begin(ContentManager &manager, const MetaEngine &meta, GameTarget target,
               const std::filesystem::path &savesRoot);
    /** The player agreed to start despite the warnings. */
    Step acceptWarnings();
    /** The player's answer about the mods' code: run it, or start without it. */
    Step runCode(bool run);
    /** The player said no: nothing starts. */
    void cancel();
    /** The target to launch, once step() is kLaunch; then idle again. */
    std::optional<GameTarget> take();

    Step step() const { return _step; }
    /** The profile's review while step() is kWarnings. */
    const ContentSessionReview *review() const { return _review ? &*_review : nullptr; }
    /**
     * While step() is kWarnings, the add-ons in the game's folder that the
     * profile leaves out because no mod is a copy of them yet
     * (ContentManager::takeAddOns).
     */
    const std::vector<std::string> &addOns() const { return _addOns; }
    /** The code to ask about while step() is kCode. */
    const ContentCodeReview *code() const { return _code ? &*_code : nullptr; }
    const std::string &error() const { return _error; }
    /** The target being started, or that failed to (its description, for messages); null when idle. */
    const GameTarget *target() const { return _target ? &*_target : nullptr; }

private:
    Step startSession(bool acceptWarnings);
    Step fail(std::string error);

    Step _step = Step::kIdle;
    ContentManager *_manager = nullptr;
    const MetaEngine *_meta = nullptr;
    std::filesystem::path _savesRoot;
    std::optional<GameTarget> _target;
    std::optional<ContentSessionReview> _review;
    std::optional<ContentCodeReview> _code;
    std::vector<std::string> _addOns;
    std::string _error;
};

} // namespace reluva
