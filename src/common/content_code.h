// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_search.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** The capability an engine's ContentGame lists when it can run reviewed mod code. */
inline constexpr std::string_view kContentCodeCapability = "guest-code-load";

/** One file of game code a session's mod supplies, as the player is shown it. */
struct ContentCodeItem {
    std::string localId;
    std::string mod; ///< the mod's name
    std::string version;
    std::string name; ///< the file, as the game asks for it
    /** The logical container it was reviewed in (contentCodeContainer). */
    std::string container;
    std::string digest; ///< SHA-256 of its bytes
    uint64_t size = 0;
};

/**
 * The game code a session's mods supply, each file reviewed
 * (ContentExecutableReview) and waiting for the player's answer. Holds the
 * readers the reviews were captured from until approved or dropped.
 */
class ContentCodeReview {
public:
    const std::vector<ContentCodeItem> &items() const { return _items; }
    /** Code that can't be run, and why (a mod with no version, say); it stays out. */
    const std::vector<std::string> &refused() const { return _refused; }

private:
    friend Error reviewContentCode(const ContentSession &, const ContentLayerOpener &,
                                   const std::function<bool(std::string_view)> &, ContentCodeReview &);
    friend Error approveContentCode(ContentCodeReview &, const ContentSession &, ContentSession &);
    // The reviews, one per item, and the containers they read: in
    // content_code.cpp, so this header doesn't bring in the platform's.
    struct Pending;
    std::vector<ContentCodeItem> _items;
    std::vector<std::string> _refused;
    std::shared_ptr<Pending> _pending;
};

/** The logical container for the archive of `layer` with `rank`: one per archive. */
std::string contentCodeContainer(const ContentSearchLayer &layer, int rank);

/**
 * Find and review the game code in the session's mod layers: every name
 * `isCode` picks (given normalized) in the archives `open` gives, as the
 * engine reads them. Needs kContentCodeCapability in the session's game.
 */
Error reviewContentCode(const ContentSession &session, const ContentLayerOpener &open,
                        const std::function<bool(std::string_view)> &isCode, ContentCodeReview &out);

/**
 * With the player's consent to review.items(), for this session only:
 * confirm every review against the same session and keep the bytes each
 * confirmed in `out`, a copy of `session`. The review is used up. Fails,
 * approving nothing, if any code changed since it was reviewed.
 */
Error approveContentCode(ContentCodeReview &review, const ContentSession &session, ContentSession &out);

/**
 * `archive`, one of a layer's, with its game code gated: names `isCode`
 * picks are hidden unless `session` approved them in `container`, and
 * those are read from the approved bytes, never the file again.
 */
std::unique_ptr<Archive> gateContentCode(std::unique_ptr<Archive> archive, const ContentSession &session,
                                         const std::string &container, std::function<bool(std::string_view)> isCode);

} // namespace reluva
