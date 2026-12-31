// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "common/input_actions.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include <utility>

namespace reluva {

/**
 * Reluva's INI-style settings file (reluva.ini). The `[reluva]` section holds
 * global settings, and the settings for every game; `[engine:<id>]` sections
 * hold the settings for one engine's games; every other section is a game
 * target (one installed game the user added), with its own settings. A
 * game's settings are all three merged, the most specific one set winning
 * (settingsFor).
 */
class Config {
public:
    static constexpr const char *kGlobalSection = "reluva";
    /** The section of an engine's settings, for all its games. */
    static std::string engineSection(const std::string &engineId) { return "engine:" + engineId; }
    /** Whether a section is one engineSection() names. */
    static bool isEngineSection(const std::string &section) { return section.rfind("engine:", 0) == 0; }

    /**
     * Reads the file, and remembers it for save(). A file that isn't there
     * isn't an error: it's a first run, with nothing set.
     */
    Error load(const std::filesystem::path &path);
    /**
     * Reads settings from `bytes` as load() reads a file's: for settings
     * that aren't a file of their own (one inside an archive). There's no
     * file for save() to write back to.
     */
    Error loadText(const std::string &bytes);
    /**
     * Writes the settings back to the file load() read, sections and keys
     * sorted. Comments and lines that weren't settings aren't kept.
     */
    Error save() const;
    /** Whether the file still matches the last successful load or save. */
    bool fileUnchanged() const;
    /**
     * Makes save() fail with `reason` until thaw(): while the settings
     * file is being copied elsewhere, or is no longer the one in use.
     */
    void freeze(std::string reason) { _frozen = std::move(reason); }
    void thaw() { _frozen.clear(); }

    /** A key's value, or `fallback` if the section or key isn't there. */
    std::string get(const std::string &section, const std::string &key, const std::string &fallback = {}) const;
    /** Sets a key, making the section if needed. */
    void set(const std::string &section, const std::string &key, const std::string &value);
    /** Removes a key (a setting goes back to what's set above it). */
    void unset(const std::string &section, const std::string &key);
    /** Whether a key is set in this section itself (not above it). */
    bool has(const std::string &section, const std::string &key) const;

    /** Whether there's such a section, and removing one with its keys. */
    ///@{
    bool hasSection(const std::string &section) const;
    void removeSection(const std::string &section);
    ///@}
    /** The game targets' sections, sorted: every section but the global and engine ones. */
    std::vector<std::string> targets() const;
    /** Every key and value of a section (none if there's no such section). */
    std::map<std::string, std::string> values(const std::string &section) const;
    /**
     * A game's settings: the global section's, then its engine's (named by
     * its "engine" key), then its own, each replacing the one before.
     */
    std::map<std::string, std::string> settingsFor(const std::string &target) const;

    /** Session-only native control synchronization outcome, never serialized. */
    void setBindingSyncOutcome(const std::string &target, const std::string &outcome) {
        _bindingSyncOutcomes[target] = outcome;
    }
    /** Last outcome for this target in the current frontend process. */
    std::string bindingSyncOutcome(const std::string &target) const {
        const auto it = _bindingSyncOutcomes.find(target);
        return it == _bindingSyncOutcomes.end() ? std::string() : it->second;
    }

    /** Reviewed conflicts and pending choices are process-local, like outcomes. */
    std::map<std::string, input::BindingConflictResolution> bindingConflictReviews;

    /** Consume a confirmed review once, leaving unconfirmed drafts untouched. */
    bool takeBindingConflictReview(const std::string &target, input::BindingConflictResolution &review) {
        const auto it = bindingConflictReviews.find(target);
        if (it == bindingConflictReviews.end() || !it->second.confirmed)
            return false;
        review = std::move(it->second);
        bindingConflictReviews.erase(it);
        return true;
    }

    /** Queue an explicitly confirmed whole-store authority for this process only. */
    void queueBindingAuthority(const std::string &target, const std::string &authority) {
        if (authority == "native" || authority == "launcher")
            _bindingAuthorities[target] = {authority, bindingAuthoritySettings(target)};
    }
    /** Inspect the pending authority without consuming it. */
    std::string bindingAuthority(const std::string &target) const {
        const auto it = _bindingAuthorities.find(target);
        return it == _bindingAuthorities.end() || it->second.second != bindingAuthoritySettings(target)
                   ? std::string()
                   : it->second.first;
    }
    /** Consume or cancel the pending authority. */
    std::string takeBindingAuthority(const std::string &target) {
        const auto authority = bindingAuthority(target);
        _bindingAuthorities.erase(target);
        return authority;
    }

private:
    std::string _frozen; ///< Why save() refuses; empty when it doesn't.
    /** Exclude frontend launch bookkeeping, which changes before engine entry. */
    std::map<std::string, std::string> bindingAuthoritySettings(const std::string &target) const {
        auto settings = settingsFor(target);
        settings.erase("launch_count");
        return settings;
    }

    std::map<std::string, std::pair<std::string, std::map<std::string, std::string>>> _bindingAuthorities;
    std::map<std::string, std::string> _bindingSyncOutcomes;
    std::filesystem::path _path;
    mutable bool _fileExists = false;
    mutable std::string _fileBytes;
    std::map<std::string, std::map<std::string, std::string>> _sections;

    /** The sections of `bytes`, as an ini file's lines give them; false if they can't be read. */
    static bool parseSections(const std::string &bytes, decltype(_sections) &sections);
};

} // namespace reluva
