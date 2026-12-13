// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_script.h"
#include "common/content_search.h"
#include "common/content_stack.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** The capability an engine's ContentGame lists when it can run reviewed mod code. */
inline constexpr std::string_view kContentCodeCapability = "guest-code-load";

/** One file of game code for a session, as the player is shown it. */
struct ContentCodeItem {
    std::string localId; ///< the mod's; empty for code from no mod (reviewLocalCode)
    std::string mod;     ///< the mod's name, or where the code came from
    std::string version; ///< the mod's; empty for code from no mod
    std::string name;    ///< the file, as the game asks for it
    /** The container it was reviewed in (contentCodeContainer, or reviewLocalCode's). */
    std::string container;
    std::string digest; ///< SHA-256 of its bytes
    uint64_t size = 0;
    /** For a patch (reviewContentPatches): the program it changes, and that file's SHA-256; else empty. */
    ///@{
    std::string target = {};
    std::string targetDigest = {};
    ///@}
    /** For a mod's script (reviewContentScripts): the level it wants; else kNone. */
    ContentScriptLevel wants = ContentScriptLevel::kNone;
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
    /**
     * The level the player lets a script among items() have: what it
     * wants until told otherwise, never more; kNone leaves it out.
     */
    ///@{
    ContentScriptLevel allowed(size_t item) const {
        return item < _allowed.size() ? _allowed[item] : ContentScriptLevel::kNone;
    }
    void allow(size_t item, ContentScriptLevel level);
    ///@}

private:
    friend Error reviewContentCode(const ContentSession &, const ContentLayerOpener &,
                                   const std::function<bool(std::string_view)> &, ContentCodeReview &);
    friend Error approveContentCode(ContentCodeReview &, const ContentSession &, ContentSession &);
    friend void reviewLocalCode(const Archive &, const std::string &, const std::string &,
                                const std::function<bool(std::string_view)> &, ContentCodeReview &);
    friend Error reviewContentPatches(const ContentSession &, ContentStack,
                                      const std::function<bool(std::string_view)> &, ContentCodeReview &);
    friend Error reviewContentScripts(const ContentSession &, size_t, ContentCodeReview &);
    void add(ContentCodeItem item);
    // The reviews, one per item, and the containers they read: in
    // content_code.cpp, so this header doesn't bring in the platform's.
    struct Pending;
    std::vector<ContentCodeItem> _items;
    std::vector<std::string> _refused;
    std::vector<ContentScriptLevel> _allowed; // one per item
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
 * Add to `review` the game code in `archive`, one that comes from no mod
 * (paks a game downloaded into its save folder, say): every name `isCode`
 * picks, read now, its bytes what the player is shown and, if they agree,
 * what runs. `container` names the archive for gateContentCode; `origin`
 * says where it came from, shown in place of a mod's name.
 */
void reviewLocalCode(const Archive &archive, const std::string &container, const std::string &origin,
                     const std::function<bool(std::string_view)> &isCode, ContentCodeReview &review);

/**
 * Add to `review` the patches to the game's program in the session's mod
 * layers: each file named `<program>.rpatch` (kContentPatchSuffix) whose
 * program `isProgram` takes (given normalized), as `stack` shows them, a
 * mount of the session's plan (mountLooseContent) whose base has the
 * program. Each is reviewed as a guest modification of the program
 * (ContentExecutableReview), which needs kContentPatchCapability; one
 * that can't be, or isn't a patch (parseContentCodePatch), or was made for
 * another program than the one there, is refused and stays out. Fails
 * only if `review` was given patches to review already.
 */
Error reviewContentPatches(const ContentSession &session, ContentStack stack,
                           const std::function<bool(std::string_view)> &isProgram, ContentCodeReview &review);

/**
 * Add to `review` the scripts of the session's mods (kContentScriptName at
 * the top of a mod's folder, G5), each reviewed as one
 * (ContentExecutableReview), which needs kContentScriptCapability, and
 * its header read for the level it wants. One that can't be, is larger
 * than `limit` bytes or has no header is refused and stays out. Fails
 * only if `review` was given scripts to review already.
 */
Error reviewContentScripts(const ContentSession &session, size_t limit, ContentCodeReview &review);

/**
 * With the player's consent to review.items(), for this session only:
 * confirm every review against the same session and keep the bytes each
 * confirmed in `out`, a copy of `session`: code by its container and name
 * (approvedCode), patches with the program's digest (approvedPatches),
 * scripts at the level allowed (approvedScripts; none at kNone).
 * The review is used up. Fails, approving nothing, if any code, patch or
 * patched program changed since it was reviewed.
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
