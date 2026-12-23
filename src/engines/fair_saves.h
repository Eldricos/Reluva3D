// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>

namespace reluva {

/** A game's folder for what only fair sessions wrote, in its GameTarget::savePath for casual ones. */
inline constexpr const char *kFairPlayFolder = "fair-play";

/**
 * Keeps what fair sessions save apart from the rest, so that nothing saved
 * after cheating is ever loaded in one:
 *
 *     <game's folder>/fair-play/saves    the fair session's savePath
 *     <game's folder>/fair-play/before   a copy from when fair play ended
 *     <game's folder>/from-fair-play-N   what was saved after that
 *
 * A session that ends fair play leaves enough on disk for the next start
 * to finish the job, should this one be cut short. No save is deleted.
 * One session at a time may use a game's folder.
 */
class FairSaves {
public:
    /** @param gameFolder The game's own folder, which may not exist yet. */
    explicit FairSaves(const std::filesystem::path &gameFolder);

    /** The fair session's savePath. */
    std::filesystem::path saves() const { return _root / "saves"; }

    /** Finishes what a session that was cut short left. Call it before looking at the saves. */
    Error recover();
    /** Makes the folder ready for a fair session, after recover(). */
    Error open();
    /**
     * Fair play has ended: keeps a copy of the saves as they are, with the
     * game held still. If that fails, none of this session's saves will
     * count as fair, nor those from before it.
     */
    Error drop();
    /**
     * The session is over, and the game has closed its files.
     * @param moved Where what it saved after drop() now is; empty when it stayed fair.
     */
    Error close(std::filesystem::path &moved);

private:
    Error settle(std::filesystem::path &moved);

    std::filesystem::path _game;
    std::filesystem::path _root;
    bool _dropped = false;
};

} // namespace reluva
