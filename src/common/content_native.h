// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_session.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** A native mod the game's own mod list may show and its mod switch may pick. */
struct NativeContentChoice {
    std::string localId;
    /** What the game's switch calls it (an id Tech 3 fs_game value, say). */
    std::string nativeName;
    /** What the game's list shows: the mod's name, or its native name. */
    std::string title;
    std::filesystem::path folder;
};

/**
 * Names a native mod as its game's switch does. An error refuses the
 * session: a mod the game can't name can't be switched to.
 */
using NativeContentNamer =
    std::function<Error(const ModInfo &mod, const std::filesystem::path &folder, std::string &name)>;

/** The default namer: the mod folder's own name. */
Error nativeContentFolderName(const ModInfo &mod, const std::filesystem::path &folder, std::string &name);

/**
 * Stands between a game's own mod mechanism and a launch session. While
 * bound, the game lists only the session's native alternatives and can
 * switch only among them, by the names it uses; while unbound (no
 * session) the engine uses its own discovery as it always did.
 *
 * Names are compared ignoring ASCII case, as the Windows games here do.
 */
class NativeContentBridge {
public:
    /**
     * Bind to `session`. Refused if two alternatives would get the same
     * name or the namer refuses one. Out of a failure, the bridge is as it
     * was.
     */
    Error bind(std::shared_ptr<const ContentSession> session,
               const NativeContentNamer &namer = nativeContentFolderName);

    /** Whether a session governs the game's mods. */
    bool active() const { return _session != nullptr; }
    /** The current session; null while unbound. */
    const std::shared_ptr<const ContentSession> &session() const { return _session; }
    /** What the game's own mod list may show, in the plan's order; empty while unbound. */
    const std::vector<NativeContentChoice> &choices() const { return _choices; }
    /** The selected native mod's name; empty for the base game or while unbound. */
    std::string current() const;
    /** Whether the session lets the game switch to `nativeName` (empty: the base game); false while unbound. */
    bool allows(std::string_view nativeName) const;
    /** The alternative the game calls `nativeName`, or null. */
    const NativeContentChoice *find(std::string_view nativeName) const;

    /**
     * Switch to `nativeName` (empty for the base game) through the
     * session's frozen choices, for the game's own mod switch or restart.
     * The engine then remounts from session(). Refused, leaving the
     * current session, for any name the session doesn't allow; never
     * changes the saved profile.
     */
    Error select(std::string_view nativeName, ReviewFailure *failure = nullptr);

private:
    std::shared_ptr<const ContentSession> _session;
    std::vector<NativeContentChoice> _choices;
};

} // namespace reluva
